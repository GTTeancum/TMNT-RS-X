"""First reported admission rejection vs actual selected-frame presentation.

No pixel/counter is inferred from another frame, from historical code 8, or
from a candidate GPU plan. Only an independent native acquisition adapter
may attest the input to this bounded normalized model.
SPDX-License-Identifier: GPL-3.0-or-later
"""
from charge import check, integer, seal

MAX_DRAWS = 65_536
STATES = {"material", "filter", "geometry", "memory", "reserve", "queue", "retire", "submit"}
PRESENTERS = {"packed-cpu", "nv2a"}
RAMP_SAMPLES = 65_536


def attempt(mode, effective_entries, positively_sampled, native_cases):
    """Classify baked post-tint/post-alpha-test candidates from one draw.

    Entries are indexed accepted-for-consideration BGRA words, not all raw
    sheet colors. positively_sampled=None means no exact crop/coverage proof;
    [] means a proved empty intersection for these entries.
    """
    integer(mode, 0, 1)
    check(type(effective_entries) is list and 0 < len(effective_entries) <= 256, "invalid palette evidence")
    entries = {}
    for item in effective_entries:
        check(type(item) in (list, tuple) and len(item) == 2, "invalid effective entry")
        index, bgra = integer(item[0], 0, 255), integer(item[1], 0, 0xffffffff)
        check((not entries or index > max(entries)) and 0 < bgra >> 24 < 255, "unordered index or binary alpha")
        entries[index] = bgra
    tests = None
    if positively_sampled is not None:
        check(type(positively_sampled) is list, "missing ordered sample list")
        samples = [integer(i, 0, 255) for i in positively_sampled]
        check(samples == sorted(set(samples)) and set(samples) <= entries.keys(), "bad coverage mask")
        tests = set(samples)
    check(type(native_cases) is list and len(native_cases) <= 508, "invalid native case bank")
    maps = {}
    for p in native_cases:
        key = (integer(p["mode"], 0, 1), integer(p["alpha"], 1, 254))
        check(key not in maps, "duplicated measured alpha")
        check(type(p["probe_checks_ok"]) is bool, "no measured structural verdict")
        for name in ("diff_bgra", "cross_bgra"):
            seq = p[name]
            check(type(seq) in (list, tuple) and len(seq) == 4, "missing per-lane measurement")
            for n in seq:
                integer(n, 0, RAMP_SAMPLES)
        r = p["map"]
        check(type(r) in (list, tuple), "no explicit map result")
        if p["probe_checks_ok"]:
            check(len(r) == 3 and not p["diff_bgra"][3] and not any(p["cross_bgra"]), "invalid measured map")
            for lane in r:
                check(type(lane) in (list, tuple) and len(lane) == 256, "missing native lane")
                for x in lane:
                    integer(x, 0, 256)
        else:
            check(not r and (p["diff_bgra"][3] or any(p["cross_bgra"])), "ambiguous structural failure")
        maps[key] = p
    rejected = []
    for index, color in entries.items():
        alpha = color >> 24
        native = maps.get((mode, alpha))
        lanes = []
        if native is None:
            reason = "unknown-alpha"
        elif native["diff_bgra"][3]:
            reason = "measured-alpha-mismatch"
        elif any(native["cross_bgra"]):
            reason = "measured-cross-lane-mismatch"
        else:
            lanes = [i for i in range(3) if native["map"][i][(color >> (8*i)) & 255] == 256]
            reason = "measured-rgb-nonfit" if lanes else None
        if reason:
            rejected.append({"index": index, "alpha": alpha, "material_reason": reason,
                             "nonfit_bgr_lanes": lanes,
                             "sampling": "unknown" if tests is None else
                             "sampled" if index in tests else "conservative-only"})
    sampled = [r for r in rejected if r["sampling"] == "sampled"]
    broad = [r for r in rejected if r["sampling"] == "conservative-only"]
    return {"first_conservative_entry": rejected[0] if rejected else None,
            "first_positively_sampled_entry": sampled[0] if sampled else None,
            "rejected_entries": rejected,
            "only_conservative_unsampled_blocked": bool(broad) and len(broad) == len(rejected)}


def frame_key(data):
    check(type(data) in (list, tuple) and len(data) == 6, "bad selected source game-frame key")
    return tuple(integer(j, -1 if i in (2, 3) else int(i in (0, 1, 4))) for i, j in enumerate(data))


def selected(plan, attempts, native_cases):
    """Join preregistered frame opportunities and keep explicit absent reports.

    Each nonempty opportunity includes first actual runtime rejection (or
    null) and separately a native commit with optional external binding.
    Both are *normalized claims*; these checks are not acquisition evidence.
    """
    check(type(plan) is list and 0 < len(plan) <= 32_768, "bounded plan required")
    keys = [frame_key(d) for d in plan]
    check(len(set(keys)) == len(keys), "duplicate planned opportunity")
    check(type(attempts) is list and len(attempts) == len(keys), "omitted opportunity")
    report, last_commit = [], 0
    for k, row in zip(keys, attempts):
        check(type(row) is dict and set(row) == {"key", "work_id", "origin_draws", "first", "present"},
              "invalid frame evidence envelope")
        check(frame_key(row["key"]) == k, "different opportunity or out-of-order row")
        rec = {"key": k, "first": None, "observed_owner": None, "independent_owner_bound": False}
        if row["work_id"] is None:
            check(all(row[x] is None for x in ("origin_draws", "first", "present")), "unbound partial record")
            report.append(rec)
            continue
        work = seal(row["work_id"])
        count = integer(row["origin_draws"], 0, MAX_DRAWS)
        f = row["first"]
        if f is not None:
            check(type(f) is dict and set(f) == {"kind", "code", "draw", "blend"}, "bad first rejection metadata")
            kind = f["kind"]
            check(type(kind) is str and (kind in STATES or kind in {"blend", "unclassified"}),
                  "unknown original admission reason family")
            desc = None
            if kind == "blend":
                b = f["blend"]
                check(type(b) is dict and set(b) == {"mode", "effective", "positively_sampled"},
                      "no exact/conservative palette scope")
                desc = attempt(b["mode"], b["effective"], b["positively_sampled"], native_cases)
                check(desc["first_conservative_entry"] is not None, "no model evidence for declared blend rejection")
                integer(f["draw"], 0, count-1)
            elif f["draw"] is not None:
                integer(f["draw"], 0, count-1)
            if kind != "blend":
                check(f["blend"] is None, "non-blend rejection has palette evidence")
            rec["first"] = {"kind": kind, "raw_code": integer(f["code"], 1, 65535), "draw": f["draw"],
                            "palette_evidence": desc}
        commit = row["present"]
        if commit is not None:
            check(type(commit) is dict and set(commit) == {"ordinal", "owner", "external"}, "bad commit record")
            last_commit = integer(commit["ordinal"], last_commit + 1)
            owner = commit["owner"]
            check(type(owner) is str and owner in PRESENTERS, "not an actual committed owner")
            readback = commit["external"]
            if readback is not None:
                check(type(readback) is dict and set(readback) ==
                      {"ordinal", "owner", "key", "work_id", "capture_sha256"}, "bad independent binding")
                check((integer(readback["ordinal"], 1), readback["owner"],
                       frame_key(readback["key"]), seal(readback["work_id"])) == (last_commit, owner, k, work),
                       "different external displayed frame")
                seal(readback["capture_sha256"])
                rec["independent_owner_bound"] = True
            rec["observed_owner"] = owner
        report.append(rec)
    return {"scope": "normalized selected-frame model; native acquisition and exact output separate",
            "selected": len(keys), "rows": report,
            "unobserved_commit_count": sum(r["observed_owner"] is None for r in report),
            "unbound_display_count": sum(not r["independent_owner_bound"] for r in report),
            "actual_native_proof_verified": False}
