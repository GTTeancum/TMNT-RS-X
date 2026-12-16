"""Strict host consumer for the standalone TMNXBLEND v1 serial diagnostic.

This is a diagnostic envelope, not independent GPU output or game evidence.
No decoded table is made available to the runtime from this command.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

from charge import Guard, check, seal

MARK = b"TMNXBLEND|"
PREFIX = MARK + b"v1|"
ALPHA = (1, 127, 128, 143, 199, 246, 254)
SCHEDULE = tuple((m, a) for m in (0, 1) for a in ALPHA)
W, H = 256, 128
SLAB = W * H * 4
SCRATCH = 10 * SLAB + (W * H)
LOGICAL = 786432
MAX_SERIAL = 512 * 1024
CAPACITY = 64 * 1024 * 1024
MIN_FREE = 8 * 1024 * 1024
NUM = rb"(0|[1-9][0-9]{0,9})"
V3 = rb"(" + rb",".join((rb"(?:0|[1-9][0-9]{0,9})",) * 3) + rb")"
V4 = rb"(" + rb",".join((rb"(?:0|[1-9][0-9]{0,9})",) * 4) + rb")"
B = re.compile(rb"begin\|cases=" + NUM + rb"\|logical_bytes=" + NUM + rb"\|scratch=" + NUM + rb"\|free=" + NUM)
C = re.compile(rb"case\|mode=" + NUM + rb"\|alpha=" + NUM + rb"\|valid=([01])\|diff=" + V4 +
               rb"\|cross=" + V4 + rb"\|fit=" + V3 + rb"\|corrected=" + V3)
R = re.compile(rb"row\|mode=" + NUM + rb"\|alpha=" + NUM + rb"\|lane=" + NUM + rb"\|offset=" + NUM +
               rb"\|rgb=([0-9a-f]{48})")
E = re.compile(rb"end\|completed=" + NUM + rb"\|valid=" + NUM + rb"\|rows=" + NUM + rb"\|owner_unchanged=([01])")
X = re.compile(rb"exit\|status=" + NUM)
F = re.compile(rb"fault\|mode=" + NUM + rb"\|alpha=" + NUM + rb"\|half=([01])\|seed_diff=" + NUM + rb"\|depth_diff=" + NUM)


def records(data, expected_sha):
    check(type(data) is bytes and 0 < len(data) <= MAX_SERIAL, "serial size outside diagnostic bound")
    seal(expected_sha)
    check(hashlib.sha256(data).hexdigest() == expected_sha, "serial does not match independent readback SHA")
    lines = []
    for q, line in enumerate(data.split(b"\n"), 1):
        if MARK not in line:
            continue
        check(line.startswith(PREFIX) and line.count(MARK) == 1, f"wrong/spliced wire record at line {q}")
        lines.append((q, line.removesuffix(b"\r")[len(PREFIX):]))
    check(lines, "no native calibration envelope")
    # The last wire record is trusted only once its newline is observed.
    check(data.endswith(b"\n") or MARK not in data.rsplit(b"\n", 1)[-1], "incomplete terminal serial line")
    return lines


def parse(data, expected_sha):
    lines = records(data, expected_sha)
    i = 0

    def match(pattern, need):
        nonlocal i
        check(i < len(lines), f"missing {need} record")
        q, row = lines[i]
        m = pattern.fullmatch(row)
        check(m is not None, f"wrong {need} record at line {q}")
        i += 1
        return m.groups()

    def int_fields(pattern, label):
        return tuple(map(int, match(pattern, label)))

    # Preserve useful native fault evidence, never output a table. The root
    # can still verify build, medium, emulator and device identity separately.
    endings = [(j, X.fullmatch(line)) for j, (_, line) in enumerate(lines) if X.fullmatch(line)]
    check(len(endings) == 1 and endings[0][0] == len(lines) - 1, "missing or duplicate final exit")
    status = int(endings[0][1].group(1))
    if status:
        fs = [F.fullmatch(line) for _, line in lines if line.startswith(b"fault|")]
        if len(fs) == 1 and fs[0] is not None and status == 4:
            m, a, h, seed, depth = map(int, fs[0].groups())
            check((m, a) in SCHEDULE and 0 <= seed <= SLAB // 4 and 0 <= depth <= SLAB // 4,
                  "out-of-bounds failing case")
            raise Guard(f"native fault (no table), mode={m} alpha={a} half={h} seed_diff={seed} depth_diff={depth}")
        raise Guard(f"native exit {status} (no table)")

    cases, logical, scratch, available = int_fields(B, "begin")
    check((cases, logical, scratch) == (len(SCHEDULE), LOGICAL, SCRATCH), "not the pressure04 400x240 probe footprint")
    check(MIN_FREE <= available <= CAPACITY - logical and available % 4096 == 0, "bad sampled 64 MiB free bytes")
    tables = []
    for intended in SCHEDULE:
        m, a, valid, dl, xl, fl, cl = match(C, "case")
        mode, alpha, yes = map(int, (m, a, valid))
        check((mode, alpha) == intended, "duplicate, missing or reordered mode/alpha case")
        diff, cross, fit, corrected = [tuple(map(int, v.split(b","))) for v in (dl, xl, fl, cl)]
        check(max(diff+cross) <= 65536 and diff[3] % W == 0, "impossible discrepancy totals")
        check(bool(yes) == (diff[3] == 0 and not any(cross)), "structural native check disagrees with counters")
        maps = []
        if yes:
            for lane in range(3):
                values = []
                for offset in range(0, W, 16):
                    m, a, l, o, encoded = match(R, "map row")
                    check(tuple(map(int, (m, a, l, o))) == (mode, alpha, lane, offset),
                          "duplicate, missing or reordered map row")
                    values.extend(int(encoded[k : k+3], 16) for k in range(0, len(encoded), 3))
                check(len(values) == W and max(values) <= W, "invalid native component/truncated LUT")
                n = sum(v < W for v in values)
                fixed = sum(v != k and v < W for k, v in enumerate(values))
                non_identity = W - n + fixed
                check((n, fixed) == (fit[lane], corrected[lane]), "lane summary and table disagree")
                check(non_identity <= diff[lane] <= W * non_identity,
                      "identity LUT contradicts source mismatch counts")
                maps.append(tuple(values))
        else:
            check(not any(fit+corrected), "rejected case reports a qualified palette")
        sig = hashlib.sha256()
        for v in maps:
            sig.update(b"".join(p.to_bytes(2, "little") for p in v))
        tables.append({"mode": mode, "alpha": alpha, "probe_checks_ok": bool(yes),
                       "diff_bgra": diff, "cross_bgra": cross, "fit_bgr": fit, "corrected_bgr": corrected,
                       "unsupported_bgr": tuple(W - n for n in fit), "map": tuple(maps),
                       "map_sha256": sig.hexdigest() if maps else None})
    passed = sum(c["probe_checks_ok"] for c in tables)
    check(int_fields(E, "summary") == (len(SCHEDULE), passed, passed * 48, 1),
          "invalid final totals or changed scanout owner")
    check(int_fields(X, "exit") == (0,) and i == len(lines), "unexpected additional diagnostic")
    report = {"scope": "synthetic offscreen device serial diagnostic; no independent raw/physical/frame-time proof",
              "serial_sha256": expected_sha, "case_count": len(SCHEDULE),
              "structurally_accepted_cases": passed, "logical_contiguous_bytes": logical,
              "scratch_payload_bytes": scratch, "free_bytes_at_probe_start": available,
              "reported_scanout_unchanged": True, "native_raw_output_independently_verified": False,
              "runtime_provider_authorized": False, "stock_speed": None}
    return report, tables


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("serial", type=Path)
    p.add_argument("--sha256", required=True, help="closed serial digest from the acquisition receipt")
    a = p.parse_args()
    try:
        check(a.serial.is_file() and not a.serial.is_symlink(), "need a regular sealed serial file")
        with a.serial.open("rb") as f:
            data = f.read(MAX_SERIAL + 1)
        report, cases = parse(data, a.sha256)
        report["cases"] = [{k: v for k, v in r.items() if k != "map"} for r in cases]
        print(json.dumps(report, sort_keys=True, indent=2))
    except (Guard, OSError) as e:
        print(f"BLEND DIAGNOSTIC NOT ADMITTED: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
