# TMNT-RS-X: start stereo effects together

Source-only patch for standard Xbox PR #1 head `6b5c7be7e89d6bbf9f1b069cc395645aa601bc85`. The shipped data is unchanged. This is a fix for a verified stereo sound-effect scheduling race, not a verified fix for the reported Windows/Remote Play garble.

The old implementation made the left voice visible to the Xbox mixer while it was still preparing the right voice. A callback in that gap could render up to 1,024 frames (21.33 ms) of one side alone. The patch prepares both voices first and submits the two buffers under the same SDL device lock. It preserves mono, the existing one-voice fallback, and the dedicated stereo music path.

Apply to a clean checkout of the pinned head with the normal pinned Xbox toolchain:

```sh
git apply --check --whitespace=nowarn /path/to/stereo-sfx-atomic.patch
git apply --whitespace=nowarn /path/to/stereo-sfx-atomic.patch
make -C xbox all
```

The outer patch contains an inner unified diff. Its literal context markers are why the apply commands use `--whitespace=nowarn`. Prepare still validates the source manifest and applies the inner patch with zero fuzz.

Verification: the production mixer regression reproduces the legacy one-sided block and verifies paired output after the fix. The regression suite passed under ASan/UBSan, both stage profiles validated, and a standard solo CPU/AC97 XBE linked. A disposable xemu 0.8.140 audio-only workload used the real Episode 1 soundtrack, the Stage_01 and Donatello banks, and the normal Xbox mixer and device code. The first two seconds of music-only output matched bit-for-bit before and after; the phased music-plus-effects probe produced audio without clipping or gaps of at least 4 ms. This did not play a real fight or use Remote Play, and is not stock hardware evidence.

The next release check is a normal full-data build with this patch only and a comparable Episode 1 run. Preserve existing saves and paused sessions. Do not publish game data, XBE, XISO, or captures.
