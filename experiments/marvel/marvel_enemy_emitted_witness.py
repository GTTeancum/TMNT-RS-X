"""Optional in-process output proof for already emitted, real Enemy rows.

This object isn't an extractor or packer. It writes no file and lends
no runtime proof to unverified source rows, pooled paths, or new classes.
See marvel-enemy-emitted-witness-seam.md for proposed insertion points.
"""

from dataclasses import dataclass
from hashlib import sha256
from hmac import compare_digest


@dataclass(frozen=True)
class AuthenticatedEnemyOrigin:
    # Supplied only by the trusted source owner: exact accepted managed
    # row identity + profile/type lineage, not recovered from a JSON name.
    token: bytes
    source_class: str


@dataclass(frozen=True)
class EnemyEmission:
    token: bytes
    object_ordinal: int
    enemy_ordinal: int


@dataclass(frozen=True)
class EnemyEmittedProof:
    compressed_sha256: bytes
    uncompressed_sha256: bytes
    rows: tuple[EnemyEmission, ...]


class EnemyEmissionWitness:
    """Caller owns verified correspondence from exporter to JSON loader.

    Requested locators are (input-document index, exported ordinary
    object ordinal BEFORE without_spawned). A locator isn't the identity.
    `prove_origin` is mandatory and must authenticate these exact loaded
    inputs against its actual previously accepted typed export visit,
    including archive/content epoch; a callback that only checks the
    provided ordinal/class does not meet this contract.
    """

    def __init__(self, requested, prove_origin):
        locators = tuple(requested)
        if not locators or len(set(locators)) != len(locators) or not callable(prove_origin):
            raise ValueError("Expected unique requested Enemy source locators and a real proof owner")
        if any(not isinstance(loc, tuple) or len(loc) != 2 or
               any(type(n) is not int or n < 0 for n in loc) for loc in locators):
            raise ValueError("Invalid Enemy source locator")
        self._requested = frozenset(locators)
        self._pending = set(locators)
        self._prove = prove_origin
        self._observed = {}
        self._tokens = set()
        self._emitted_tokens = set()
        self._object_rows = set()
        self._enemy_rows = set()
        self._rows = []
        self._sealed = False

    def observe_input(self, document, ordinal, obj, exact_input_digest):
        """Before mutation/filtering, only real exported ordinary rows."""
        if self._sealed:
            raise ValueError("Cannot extend sealed Enemy witness")
        loc = document, ordinal
        if loc not in self._requested:
            return
        if loc not in self._pending or obj.get("pool") or id(obj) in self._observed:
            raise ValueError("Requested Enemy source is pooled or ambiguous")
        if type(exact_input_digest) is not bytes or len(exact_input_digest) != 32:
            raise ValueError("Enemy export occurrence lacks exact input digest")
        origin = self._prove(loc, exact_input_digest)
        if (type(origin) is not AuthenticatedEnemyOrigin or
            type(origin.token) is not bytes or len(origin.token) != 32 or
            origin.token in self._tokens or
            not origin.source_class or origin.source_class != obj.get("type")):
            raise ValueError("Missing or ambiguous authenticated typed Enemy source occurrence")
        self._pending.remove(loc)
        self._tokens.add(origin.token)
        # Retain dictionary identity for this pack call so reassignment,
        # copying and object-id reuse can never impersonate provenance.
        self._observed[id(obj)] = obj, origin

    def observe_emission(self, obj, object_ordinal, kind, data,
                         actual_enemy_count, is_pool_member):
        """At actual LvlObject append, AFTER its selected Enemy row append."""
        if self._sealed:
            raise ValueError("Cannot extend sealed Enemy witness")
        item = self._observed.get(id(obj))
        if item is None:
            return
        original, origin = item
        if (obj is not original or origin.token in self._emitted_tokens or
            is_pool_member or kind != 1 or
            origin.source_class != obj.get("type") or data != actual_enemy_count - 1 or
            data < 0 or object_ordinal < 0 or
            data in self._enemy_rows or object_ordinal in self._object_rows):
            raise ValueError("Requested typed source did not emit one exact ordinary Enemy row")
        self._rows.append(EnemyEmission(origin.token, object_ordinal, data))
        self._emitted_tokens.add(origin.token)
        self._object_rows.add(object_ordinal)
        self._enemy_rows.add(data)

    def seal(self, compressed_sha256, uncompressed_sha256):
        """Stage privately before file writes; return only after pack succeeds."""
        if (self._sealed or self._pending or not self._rows or
            len(self._observed) != len(self._rows) or
            any(type(d) is not bytes or len(d) != 32
                for d in (compressed_sha256, uncompressed_sha256))):
            raise ValueError("Incomplete Enemy emission provenance")
        self._sealed = True
        self._observed.clear()  # only metadata and digests outlive this pack visit
        self._prove = None
        return EnemyEmittedProof(compressed_sha256, uncompressed_sha256, tuple(self._rows))


def verify_enemy_mounted(proof, authenticated_source_token,
                         accepted_level_bytes, actual_object_ordinal,
                         actual_kind, actual_enemy_data_index):
    """Check the exact already accepted native parser view, not raw parsing.

    Caller must also prove that the concrete registered Enemy is the actual
    result of this loader visit, and must avoid cached proof across mounts.
    This verifies the source-to-emitted-row relation only; it does not
    authenticate an untrusted proof or authorize actor construction.
    """
    if (type(proof) is not EnemyEmittedProof or not authenticated_source_token or
        actual_kind != 1 or actual_object_ordinal < 0 or actual_enemy_data_index < 0 or
        not compare_digest(proof.uncompressed_sha256, sha256(accepted_level_bytes).digest())):
        return False
    matches = tuple(row for row in proof.rows
                    if row.object_ordinal == actual_object_ordinal or
                       row.enemy_ordinal == actual_enemy_data_index or
                       row.token == authenticated_source_token)
    return (len(matches) == 1 and matches[0] ==
            EnemyEmission(authenticated_source_token, actual_object_ordinal, actual_enemy_data_index))
