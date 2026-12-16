"""Host-only 64 MiB ownership ledger for ordinary rendered frames.

Count physical committed pages once. Queue release and scanout ownership are
distinct. This module does not attest that a runtime emitted all events.
SPDX-License-Identifier: GPL-3.0-or-later
"""
from collections import Counter
from dataclasses import dataclass
import re

from charge import check, integer

PAGE = 4096
PAGES = (64 * 1024 * 1024) // PAGE
MAX_EVENTS = 500_000
MAX_HANDLES = 4096
MAX_IN_FLIGHT = 64

# These are ownership families, never content identities or game stages.
# Pool owners count their committed pages once; sub-allocations are views.
BUCKETS = frozenset({
    "kernel", "heap", "authored", "decoded", "upload", "gpu-texture", "gpu-palette",
    "gpu-color", "gpu-depth", "push-buffer", "scanout", "cpu-fallback", "observer",
})
EXPECTED = {
    "phase": {"seq", "op", "name"},
    "allocate": {"seq", "op", "id", "bucket", "pages", "requested"},
    "alias": {"seq", "op", "id", "backing"},
    "unalias": {"seq", "op", "id"},
    "submit": {"seq", "op", "fence", "objects"},
    "retire": {"seq", "op", "fence"},
    "present": {"seq", "op", "ordinal", "scanout"},
    "free": {"seq", "op", "id"},
    "fail": {"seq", "op", "bucket", "requested"},
    "pages": {"seq", "op", "available"},
}
NAME = re.compile(r"[a-z][a-z0-9_-]{0,31}\Z")

@dataclass(frozen=True)
class Backing:
    bucket: str
    pages: int
    requested: int

def _phase(name):
    check(type(name) is str and NAME.fullmatch(name) is not None, "invalid lifecycle phase")
    return name

def audit(seed_available, events, phase_plan, *, blank_origin):
    """Return per-phase derived physical occupancy, not native coverage.

    Seed is the same-launch free page reading before any tracked allocation.
    Every allocation includes its actual committed page count, not a guess
    from payload/bin. Adjacent repeated phase names are legal separate visits.
    Scanout ordinal is the real committed presentation sequence (not submits).
    Blank must be independently witnessed before this ledger starts.
    """
    check(blank_origin is True, "missing blank display origin")
    available = integer(seed_available, 1, PAGES)
    used = peak = PAGES - available
    check(type(events) is list and 0 < len(events) <= MAX_EVENTS, "event list out of bounds")
    check(type(phase_plan) is list and 0 < len(phase_plan) <= 64, "missing bounded phase plan")
    phases = [_phase(s) for s in phase_plan]
    own, aliases, dependent = {}, {}, Counter()
    by_class = Counter()
    pending, read_counts = {}, Counter()
    shown, prior_show, last_fence, last_retired = None, 0, 0, 0
    current, visit = None, -1
    reports = []
    observations = []
    failed = []
    newest_handle = 0

    def root(handle):
        h = integer(handle, 1)
        if h in aliases:
            return aliases[h]
        check(h in own, "object has no live physical backing")
        return h

    for expected, event in enumerate(events, 1):
        check(type(event) is dict and type(event.get("op")) is str, "invalid event")
        op = event["op"]
        check(set(event) == EXPECTED.get(op), "unknown event or incomplete record")
        check(integer(event["seq"], 1) == expected, "missing or duplicated ledger event")
        if op == "phase":
            if current is not None:
                check(current["end_sample"] == expected - 1, "phase ends without physical reconciliation")
            visit += 1
            check(visit < len(phases) and _phase(event["name"]) == phases[visit], "unplanned phase")
            current = {"phase": phases[visit], "ordinal": visit + 1, "begin": expected,
                       "end_sample": None, "start_pages": used, "peak_pages": used,
                       "peak_live_classes": dict(by_class), "observations": 0}
            reports.append(current)
        else:
            check(current is not None, "missing initial lifecycle phase")
        if op == "allocate":
            handle = integer(event["id"], 1)
            check(handle not in own and handle not in aliases, "duplicate live handle")
            check(handle > newest_handle, "old handle generation reused")
            newest_handle = handle
            check(len(own) + len(aliases) < MAX_HANDLES, "ownership instrumentation capacity exceeded")
            bucket = event["bucket"]
            check(type(bucket) is str and bucket in BUCKETS, "unclassified physical allocation")
            pages = integer(event["pages"], 1, PAGES)
            requested = integer(event["requested"], 1, pages * PAGE)
            used += pages
            check(used <= PAGES, "64 MiB physical overlap exceeded")
            own[handle] = Backing(bucket, pages, requested)
            by_class[bucket] += pages
        elif op == "alias":
            handle = integer(event["id"], 1)
            owner = integer(event["backing"], 1)
            check(owner in own, "alias must point to an actual live backing")
            check(handle not in own and handle not in aliases, "duplicate live alias")
            check(handle > newest_handle, "old handle generation reused")
            newest_handle = handle
            check(len(own) + len(aliases) < MAX_HANDLES, "alias instrumentation capacity exceeded")
            aliases[handle] = owner
            dependent[owner] += 1
        elif op == "unalias":
            handle = integer(event["id"], 1)
            check(handle in aliases, "unknown alias")
            owner = aliases.pop(handle)
            dependent[owner] -= 1
        elif op == "submit":
            fence = integer(event["fence"], 1)
            check(fence > last_fence and len(pending) < MAX_IN_FLIGHT, "GPU fence reuse or trace capacity exceeded")
            objects = event["objects"]
            check(type(objects) is list and 0 < len(objects) <= MAX_HANDLES, "missing submitted object coverage")
            handles = tuple(integer(x, 1) for x in objects)
            check(len(handles) == len(set(handles)), "duplicate object in submission")
            backings = set(map(root, handles))
            pending[fence] = backings
            read_counts.update(backings)
            last_fence = fence
        elif op == "retire":
            fence = integer(event["fence"], 1)
            check(fence in pending and fence > last_retired, "retirement does not match a live fence")
            # This witness asserts all earlier work on this single ordered
            # queue retired. A multi-queue backend needs a different schema.
            for old in [f for f in pending if f <= fence]:
                read_counts.subtract(pending.pop(old))
            last_retired = fence
        elif op == "present":
            stamp = integer(event["ordinal"], 1)
            check(stamp == prior_show + 1, "missing physical presentation commit")
            h = event["scanout"]
            if h is not None:
                owner = root(h)
                check(own[owner].bucket in ("scanout", "gpu-color"), "invalid display backing family")
                check(read_counts[owner] == 0, "scanout before GPU writes are retired")
                shown = owner
            else:
                shown = None
            prior_show = stamp
        elif op == "free":
            owner = integer(event["id"], 1)
            check(owner in own, "free of unowned backing")
            check(not dependent[owner], "backing still has live views")
            check(not read_counts[owner], "backing still in GPU use")
            check(owner != shown, "backing still in physical scanout")
            old = own.pop(owner)
            by_class[old.bucket] -= old.pages
            if not by_class[old.bucket]:
                del by_class[old.bucket]
            used -= old.pages
        elif op == "fail":
            bucket = event["bucket"]
            check(type(bucket) is str and bucket in BUCKETS, "unclassified failed physical allocation")
            failed.append({"seq": expected, "phase": visit + 1, "bucket": bucket,
                           "requested": integer(event["requested"], 1)})
        elif op == "pages":
            real = integer(event["available"], 0, PAGES)
            if real != PAGES - used:
                # Report both: can be unobserved allocation, preallocated
                # pool alias charged as new, or asynchronous OS bookkeeping.
                observations.append({"seq": expected, "observed_available_pages": real,
                                     "derived_available_pages": PAGES - used})
            current["end_sample"] = expected
            current["observations"] += 1
        if used > current["peak_pages"]:
            current["peak_pages"] = used
            current["peak_live_classes"] = dict(by_class)
        peak = max(peak, used)
    check(visit + 1 == len(phases), "planned lifecycle phase missing")
    check(current["end_sample"] == len(events), "capture stopped without end reconciliation")
    check(not pending, "unretired GPU work at measurement close")
    return {"scope": "normalized single-queue ownership/observed page model only",
            "configured_bytes": PAGES * PAGE, "derived_peak_bytes": peak * PAGE,
            "physical_samples_reconciled": not observations,
            "inconsistent_page_samples": observations, "phase_reports": reports,
            "failed_allocations": failed,
            "remaining_physically_owned_pages_by_family": dict(by_class),
            "last_scanout": shown, "last_present": prior_show,
            "native_allocator_coverage_verified": False}
