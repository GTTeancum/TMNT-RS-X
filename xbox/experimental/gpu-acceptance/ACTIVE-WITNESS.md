# Ordinary native commit and actual display attribution (experimental, offline)

This adds a fixed-capacity timing record helper and strict offline join to the
optional renderer QA. It cannot launch a guest, play the game, acquire pictures,
force a flip, or measure a physical console. The renderer, title and emulator
must each provide their own independently reviewed observations. No default path
uses these files.

**Prerequisites.** Seal the exact game, content manifest, existing audio,
emulator, actual 64 MiB setup, normal control contract and preregistered window
before play. Surround one bounded timed series with two separately witnessed
quiescent native/host anchors. At both anchors, independently see two successful
host swaps of the held source. The host must capture every actually applied
CRTC request and every display swap in the intervening span, using only small
fixed-size metadata (no external file flush or pixel read during the window).
The game records only post-commit ordinal and native QPC, actual scheduled idle
intervals, and integrated renderer work in preallocated memory. With separate
actual start/end receipts, join the mutually identical order of every native
request and emulator request; do not assume synchronized host and guest clocks.
A write ordinal is not itself a presented frame. Display attribution requires
the worker-selected physical backing and its exact request generation in an
actual successful swap. An already-displayed CPU backing can receive a new
application commit without any new physical flip; do not double count it.

**Timing.** Use consecutive successful application commits, subtract only each
specific frame's intentional idle, and keep CPU fallback, discarded GPU work,
IO/upload, fences/join, flip wait and owner transitions charged. Cover all
eligible intervals, excluding declared loads, pause/operator holds, proof
readback, flush and the first interval across each boundary. Never drop slow
or unexpected normal frames. If the renderer can only report elapsed present
pacing including required work, do not subtract that whole metric. Mandatory
renderer e.g. upload/retire subcolumns may overlap and are not added to
wall-minus-idle. The parser reports all clean intervals and the visible GPU
subset distinctly; one unshown physical epoch is not credited as a GPU gain.

**Independent parity and real memory.** Verify logical RGBA and D24 against the
same unmodified ordered CPU oracle separately from the timing path, then the
full actual selected 640×480 output in held proof apertures. An old replay or
a known physical address cannot prove same-draw parity or timing in this game
run. Sample actual free pages before/after loads, steady fights, room change,
and releases, with simultaneous upload/fallback/scanout traffic. The reader
reports sampled minimum, not total allocator high-water. Missing phases are
explicit. Only the existing physical ledger in ownership.py with qualified
allocator completeness can be used for a stronger memory assertion.

**Archive.** Compare only to existing CPU summaries/observations. Same-authored
scene/wave with different inputs or original draw ordering stays observational;
if the source clock, asset profile or raw archive cannot be sealed, say so.
The sample neither authorizes another CPU benchmark nor proves the 10 ms target.

Run synthetic checks with Python 3.10+ and a standard C11 compiler:

    python3 -B test_commit_join.py
    cc -std=c11 -Wall -Wextra -Werror -I. test-present-meter.c -o /tmp/tmn-present-test
    /tmp/tmn-present-test

All captures, actual data, console packages and physical identifiers are private.

