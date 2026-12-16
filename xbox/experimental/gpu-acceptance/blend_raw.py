"""Independent arithmetic control for same-device captured ARGB and D24S8.

These inputs are slab bytes, not GPU acquisition. A signed source/medium/
state/row swizzle/fence receipt is a separate requirement.
SPDX-License-Identifier: GPL-3.0-or-later
"""
from dataclasses import dataclass

from charge import check, integer
from blend_serial import W, H, SLAB

HIGHD24 = 0x593190


@dataclass(frozen=True)
class Slab:
    seed_argb_le: bytes
    shaded_argb_le: bytes
    before_d24s8_le: bytes
    after_d24s8_le: bytes


def dest_seed(half, decor):
    return b"".join(bytes((y+half*H) ^ (lane*19 if decor else 0)
                          for lane in range(4)) * W for y in range(H))


def independent_reference(mode, alpha, source, dest):
    # Integer nearest rounding with a divisor of 255. Independently written
    # without the port's add/shift implementation. Mode 1 has SFACTOR=ONE.
    return min(255, (source * (255 if mode == 1 else alpha) + dest * (255-alpha) + 127) // 255)


def map_case(mode, alpha, observations):
    integer(mode, 0, 1)
    integer(alpha, 1, 254)
    required = {(0, False), (0, True), (1, False), (1, True)}
    check(type(observations) is dict and set(observations) == required and
          all(type(k) is tuple and type(k[0]) is int and type(k[1]) is bool for k in observations),
          "must capture both ramps and both halves")
    raw_z = None
    for key, s in observations.items():
        check(type(s) is Slab, "missing slab")
        for plane in (s.seed_argb_le, s.shaded_argb_le, s.before_d24s8_le, s.after_d24s8_le):
            check(type(plane) is bytes and len(plane) == SLAB, "missing or incorrectly pitched slab")
        check(s.seed_argb_le == dest_seed(*key), "destination seed not byte-identical including alpha")
        z = s.before_d24s8_le[:4]
        check(int.from_bytes(z, "little") >> 8 == HIGHD24 and (raw_z is None or z == raw_z),
              "wrong or changing raw D24S8 sentinel")
        check(s.before_d24s8_le == z * (W * H) == s.after_d24s8_le,
              "source draw did not preserve D24S8")
        raw_z = z
    normals = b"".join(observations[(h, False)].shaded_argb_le for h in range(2))
    decor = b"".join(observations[(h, True)].shaded_argb_le for h in range(2))
    ref = [bytes(independent_reference(mode, alpha, s, d) for d in range(2*H)) for s in range(W)]
    homogeneous_alpha = ref[alpha]
    diffs, coupling, columns = [], [], []
    for lane in range(4):
        n = normals[lane::4]
        t = decor[lane::4]
        blocks = tuple(n[s::W] for s in range(W))
        if lane == 3:
            # Source A is constant over x in both experiments.
            check(all(z == blocks[0] for z in blocks), "normal alpha changed with the source color")
        cols = ref if lane < 3 else [homogeneous_alpha] * W
        diffs.append(sum(a != b for x,y in zip(blocks, cols) for a,b in zip(x,y)))
        shift = lane*53 if lane < 3 else 0
        mask = lane*19
        coupling.append(sum(t[y*W+x] != n[(y^mask)*W+(x+shift)%W]
                            for y in range(2*H) for x in range(W)))
        columns.append(blocks)
    maps = []
    if not (diffs[3] or any(coupling)):
        for found in columns[:3]:
            same = {}
            for k, b in enumerate(found):
                same.setdefault(b, []).append(k)
            # Choose the original value where possible; otherwise the same
            # deterministic cyclic tie-break as the native calibration.
            maps.append(tuple(min(same.get(b, (W,)), key=lambda i: (i-s) % W)
                              for s, b in enumerate(ref)))
    return {"mode": mode, "alpha": alpha, "probe_checks_ok": bool(maps),
            "diff_bgra": tuple(diffs), "cross_bgra": tuple(coupling), "map": tuple(maps),
            "raw_depth_stencil_le": raw_z.hex(), "native_acquisition_verified": False}


def agree(raw_math, reported):
    for key in ("mode", "alpha", "probe_checks_ok", "diff_bgra", "cross_bgra", "map"):
        check(raw_math[key] == reported[key], "independent slab reconstruction disagrees at "+key)
    # Exact math match is not a proof of independent acquisition or presented
    # game output: the slabs could be another/untimed calibration capture.
    return True
