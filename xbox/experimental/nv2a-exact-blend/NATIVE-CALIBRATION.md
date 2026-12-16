# Native blend discriminator (xemu, not physical stock hardware)

A synthetic 64 MiB instrumented run completed all 14 predeclared cases:
straight alpha and premultiplied, each at 1, 127, 128, 143, 199, 246 and 254.
Each case used every RGB source and destination value, two complete 128-row
halves, fixed exact fragment alpha, and independently decorrelated lanes.
The two ramps are drawn in order by the original pressure-window driver on
one offscreen Kelvin target. The seed (ARGB with blending off) matched all
bytes, and the second draw (nearest P8 with native blend) kept all raw D24
sentinels unchanged. The normal CRTC owner never changed. Only bounded
serial results, no guest data dumps or commercial content.

Results for those emulator conditions:
- Premultiplied: all seven cases matched all raw color and alpha bytes.
  No lane coupling and all computed palette mappings were identities.
- Straight alpha: all seven cases rejected. RGB differences per lane
  16,256, 16,256, 16,256, 16,256, 16,256, 16,254, 16,256.
  Alpha differences: 256, 16,384, 16,384, 12,544, 19,456, 20,736, 256.
- The arithmetic model in `rounding-bound.py` independently predicts all
  28 counts with *separate rounding of the two products*. Counts are
  strong discrimination, not a byte-exact identification of the underlying
  native arithmetic. A source RGB correction cannot fix those alpha
  errors without changing the blend contract. Making an ordinary RGBA8
  texture premultiplied ahead of time is not generically lossless.

`build-native-probe.sh` takes a pinned SDK parent, exact pressure-window
driver directory, separately audited offscreen PBKit translation unit,
matching assembled vertex program, and a fresh private output directory.
It only builds a tiny standalone diagnostic, never launches an emulator.
Do not copy binaries, SDK, firmware, media or calibration tables into a
release or source archive. The certified material opt-in still does
not have an ordinary production device profile or a demonstrated speedup.

`stage-retire.py` stages a separately guarded one-pending alternative
from the exact pressure-window driver. Default runs remain synchronous.
The testable lease blocks stale tickets, premature frees/reuse, write to
scanout, false completion and timeout recovery; HAL remains sole CRTC
owner. Target syntax and host state tests passed. No living game caller
uses this interface: actual engine invalidation and allocation/deletion
debt must be bound to the lease before use, and no alternate driver
timings are claimed. A submitted texture must remain alive and immutable
until completion; a timeout quarantines rather than freeing storage.
