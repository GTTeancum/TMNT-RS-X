# Audio timing and optional extra AC97 period

Base: exact PR #1 `6b5c7be7e89d6bbf9f1b069cc395645aa601bc85`, then the
stereo-SFX patch in checkpoint `b6b18a316a6501ff6d7fb5a697a523b9acfd0d66`.
Apply `audio-timing-and-queue3.patch` after it. These switches are opt-in. Neither
a larger queue nor diagnostics are enabled by default.

```sh
git apply --check --whitespace=error /path/to/audio-timing-and-queue3.patch
git apply --whitespace=error /path/to/audio-timing-and-queue3.patch
make -C xbox AUDIO_DIAGNOSTICS=1 all
make -C xbox AUDIO_DIAGNOSTICS=1 AUDIO_QUEUE_DEPTH=3 all
```

Use the same normal AC97/xemu playback path for both test arms, with a fresh or
backed-up test HDD. Same 1,024-frame periods and mix format. The optional third
period consumes 4,096 PCM bytes (one extra contiguous allocation) and adds up
to one nominal 21.33 ms period of queued latency. It keeps a bounded ownership
guard across physical rotation, AC97 descriptor wrap, shutdown, and prefetch.
It does not change audio content, save behavior, or the IRQ backend.

For serial capture in stock xemu 0.8.140 add
`-device lpc47m157 -serial file:tmnt-audio.log` to a normal launch. In the log
`gap_us` is the last window’s callback start-to-start high water;
`render_peak_us` measures mixer compute time across the current audio
initialization; `late` counts callback intervals over 27 ms; `drain` counts
observed end-of-list states immediately before publication. Reaching the end
of the list, or a long interval on its own, does not prove dropped audio.
`empty` also includes intentional silence; do not read it as music starvation
without continuous expected music. The report is on the game thread every
two seconds and may itself perturb timing. No per-callback logging or game
data is written by this instrumentation.

## Verification and limits

A 64 MiB direct xemu file-capture control held its music alignment without
observed drain despite numerous intervals over 27 ms. In a separate, private
positive control, the same intentional 42 ms producer delay was injected
once during the opening music in each arm. The two-period arm inserted 1,314
silent stereo frames (27.375 ms), and its subsequent waveform shifted by
exactly that many frames. The three-period arm reached end-of-list in that
window but had no measurable insertion: its waveform offset stayed exact
on both sides of the event. Neither published switch injects any delay.
The private test changed guest queue depth, not the emulator, audio data,
callback size, or mixer. Actual Episode 1 gameplay on the reporter’s Windows
playback path and Original Xbox hardware remain unverified. This is a candidate
for short refill stalls, not a demonstrated cure for the reported stutter.

The test included here checks 2,097,152 sampled ownership states, 524,288 drain
states, and 1,024 simulated publications across both wraps. Run from the
patched checkout with:
```sh
cc -O2 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -Ixbox/sound /path/to/test-aci-depth-and-drain.c -o /tmp/tmnx-aci-test
/tmp/tmnx-aci-test
```

No game data, captured audio, executable, or XISO belongs on GitHub.

The non-injected diagnostic depth-three XBE also booted and produced audio in
stock xemu. The default build’s 71 other object payloads matched excluding COFF
timestamps; video HAL disassembly matched excluding its checkout-specific
assertion path. The fault-control binaries are separate and are not included.
