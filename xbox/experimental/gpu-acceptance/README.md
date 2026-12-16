# GPU A/B acceptance scaffolding (host only)

This source stages no renderer, clocks no Xbox code and opens no emulator.
The ordinary packed CPU renderer remains the reference. Do not rerun the
existing CPU performance baseline: archive the qualified original fights
and opened/censored denominators from the existing evidence. One future
GPU performance run can be compared descriptively to those cohorts; without
the same complete ordered workload this is not an exact A/B or causal speed claim.

## First milestone

Compare the 95th percentiles of each frame's full present-to-present interval
**minus that frame's intentional scheduled idle**. The target is 10 ms less
charged work, not a higher presentation rate than the existing original 60 Hz
schedule. Keep GPU retirement/join, upload, CPU fallback and CRTC commit
charged. The older GPU pace bracket includes the CRTC flip and is not sufficient
to subtract as scheduled idle. Count submitted work deliberately abandoned on
CPU fallback separately. Copy, inclusive retirement and other phase times
may overlap; never add percentile columns. Keep fallback in all distributions,
and separate actual GPU-only draws, mixed GPU/CPU draws, CPU-only draws and
final display owner. No attribution for an apparent win on the CPU path.

The measured native producer and capture/allocator admission are still absent.
The charge.py model validates normalized records with commit ordinals and explicit
nonoverlapping idle ranges. An independent native adapter must authenticate
the same original source, game/asset/input and display identities and verify
that only renderer-related objects differ. It must bind output to the same
successful present; selection must be fixed beforehand and missing,
overflowed or unresolved opportunities disclosed, not replaced with the next
good frame. Keep gate/wave, enemy, camera, and stage boundary receipts separate.
The archive.py model labels the different-workload observational comparison only.

## Output/memory witnesses

Prove raw 400×240 RGBA and canonical D24 against the unchanged ordered CPU
oracle from exactly the same authenticated commands and input state, then
compare every 640×480 independently displayed pixel against the centered
reference. The host-only byte model does not prove what a native device showed.
A separate untimed physical view must bind actual display ownership, commit
and origin. Do not substitute a GPU readback, screenshots from older builds,
or an unpresented framebuffer. Raw ARGB checks happen before opacity forcing.

Require 64 MiB stock configuration and measure every overlapping allocation
ownership window, including upload staging, pending retirement, fallback,
title/room transition and return/teardown. Sparse low-water samples alone are
not a true peak; the ledger model requires independently verified native
allocator coverage before making that claim. No assets, firmware, profiles,
optical receipts, binary or gameplay footage are included.

    python3 -B test_host.py
    python3 -B test_archive.py

No stock performance, calibration pass, or native acceptance is asserted by
these tests.

## Standalone blend diagnostic and material provenance

    python3 -B blend_serial.py CLOSED_SERIAL --sha256 RECEIPT_SHA256
    python3 -B -m unittest discover -s . -p 'test_*.py'

`blend_serial.py` validates the bounded fourteen-case `TMNXBLEND|v1|`
record sequence, exact channel ordering, every transmitted entry, rejected
states, exit status and reported unchanged scanout owner. Pin the digest
from the closed device acquisition, not from the file being judged. Confirm
the exact disc, XBE, emulator, 64 MiB physical map and origin separately.
No runtime map is exported and archived counters alone do not substitute
for independently acquired raw planes. `blend_raw.py` computes the exact
map from unfiltered raw ARGB (including alpha), seed, before/after D24S8,
both halves and two lane patterns, and can compare it to the serial
diagnostic. It does not read a guest or acquire those planes.

`admission.py` records the first reported cause per preregistered frame.
Keep sampled-but-unmeasured alpha, measured alpha/channel divergence,
sampled RGB nonfit, and entries only present in a conservative sheet mask
distinct. Without independently complete post-alpha-test sampling proof,
never convert “unknown” to “not sampled.” A failed palette fit says nothing
about the subsequent allocation, queue, or presentation. A submitted plan
is not a display commit. Keep the eventual owner and separately bound
external capture; older aggregate code 8 remains unclassified. Report
missing or unobserved frames as such, not as passes.

`ownership.py` models a sequential physical page ledger: allocated backing
vs aliases, upload overlap, fence retirement before object reuse, independent
scanout ownership, monotonic generations, bounded in-flight state, and
physical-page reconciliation at each lifecycle phase. Use actual committed
pages, not asset size. Failed reservations remain explicit. The ledger
continues across return/re-entry so retained allocations do not disappear
between scenes. No single snapshot or normalized result proves native
allocator completeness, and this host model never asserts a native peak.
