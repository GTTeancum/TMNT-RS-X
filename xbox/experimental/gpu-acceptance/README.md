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
