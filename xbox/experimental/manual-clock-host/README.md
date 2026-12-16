# Native literal clock experiment

This is a Linux host diagnostic, not an Xbox input feature or a release
build default. The original entry point, menus, stage progression, actors
and drawing are not patched. The diagnostic replaces only the host
compatibility layer's pad polling and freezes its clock between explicit
operator grants. It does not run a playback, route or gameplay policy, set
game state, or attach to a process. Host audio may continue to drain while
the simulation waits; captures from this mode prove ordered rendering only,
not pacing, continuous audio or hardware performance.

At each boundary the private native process prints a new token along with
the number of consumed pad polls, actual presentation calls and the
original native frame counter. Enter exactly one line with that token,
1–120 polls and one literal held controller chord (for example
`<token> 4 Right+A`), or `None` for neutral. The next boundary
flushes commands typed before it. Stale tokens, pipes, invalid input,
opposing directions and commands beyond the short bound are rejected.
`Quit` closes at the input boundary without one extra poll.

To test only the controller device, compile a detached synthetic fixture:

    cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -pthread \
       -I../../include manual.c fixture.c -o manual-unit
    python3 test_manual.py ./manual-unit

The tests launch only that fixture, never the game. The fixture accepted
seven literal polls and emitted seven presents, rejected sixteen invalid or
stale inputs without advancing, and omitted more than 600ms of operator
waiting from game-side time. A separate no-data run from the authentic
native main confirmed that three neutral polls and one Start press were
consumed exactly, including its normal missing-data prompt and return to
the stock fallback menu. It did not reach an authored title, stage, fight,
or renderer capture. No results from this experimental clock describe
frame pacing.

To stage the diagnostic runtime from the exact public host platform file,
pass the pinned source path, a new output file and that source's SHA-256 to
`stage.py`. The generated runtime and `manual.c` must be compiled into a
separate Linux SDL build. Do not substitute them in the ordinary build,
publish local captures, or link them for Xbox (guarded by the source).
