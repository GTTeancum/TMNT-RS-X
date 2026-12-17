# Experimental CPU present clock

This is a standalone, host-testable prototype for measuring time between
successful software framebuffer publishes. It is not part of the normal
Xbox build and has no input, view, capture, logging or transport code.
Nothing here changes the game loop, renderer, timing, save or sound.

A future integrator supplies the original scheduler's monotonic counter in
raw ticks, its known frequency, and the software publish boundary after an
existing successful framebuffer flush. A software publish is not a
hardware display flip. On a single producer thread, pass the existing
entry, first loop observation, requested deadline and end observation to
`tmnxPcPace`. Use `after_copy` only for the original pace call after that
publish; a standalone pace call is tagged without advancing the publish
ordinal. The only scheduler status inputs are `TMNX_PC_RESET` and
`TMNX_PC_LATE`; no intentional delay is claimed unless the original delay
loop actually ran. No additional clock query is made by this header.

Each row describes the interval from the prior publish to the row's publish.
The delayed portion through the deadline is attributed to that interval;
known delay beyond the deadline remains charged. The ring retains a
maximum of 1,024 rows. Validate consecutive ordinals, usable clock/range
flags, and increasing timestamps before summarizing. In ordinary active
windows with no standalone pace calls, subtract only that row's
`after_copy_ticks` from its inclusive duration. Keep invalid/missing
intervals and overwritten history explicit. The metadata is not an
asynchronous read interface; inspect only quiescent state. These are
timing calculations, not a video, emulator, or hardware benchmark.

To run the deterministic host controls with a C11 compiler, from this
directory:

```sh
tmp=$(mktemp -d)
cc -std=c11 -O2 -Wall -Wextra -Werror test-state.c -o "$tmp/check"
"$tmp/check"
rm -f "$tmp/check"
rmdir "$tmp"
```

Only fixed synthetic counter events are used. The test covers publish and
wait order, deadline overshoot, no-wait/reset handling, clock regressions,
frequency changes, counter saturation and ring wrap.
