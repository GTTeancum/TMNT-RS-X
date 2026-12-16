# Final scanout ownership handback for the private proof

This is an isolated proof-ticket amendment, not a platform renderer change,
default promotion, or an independent presentation result.

The previous proof could return after a PCRTC register write/read and free
the outgoing GPU display page before the next image was visibly selected.
Pinned nxdk `848bc0e9b4cfbc07905b95acd63d7a08f82f89dc` contains the relevant
ownership rule: do not retire displayed backing for a VBlank event alone.
Our HAL remains the only true CRTC writer; the stock PBKit automatic queue
stays disabled. A completed render ticket permits the ownership handback
attempt, but does not establish display retirement.

The private proof confirms an idle GPU and last GPU owner, issues the CPU
selection on a valid vblank, then checks the physical register after each
of two separately awaited later IRQ-gated events. Two strict increasing
QPC stamps attest separate observations (the underlying PBKit call also
requires a native counter change). Until the independently observable CPU
composition aperture has ended unchanged, the outgoing GPU display backing
and associated resident resources remain allocated. An early, stale,
wrong-owner or missed event quarantines rather than freeing. Even after
register selection there is no already-owner fast path to close: the
driver's callback only verifies the completed handback state.

The `cpu_ready` / `cpu_end` proof event uses observer ordinal 9, not a
ninth GPU ticket. The RGB24 zlib CRC expectation comes from the actual
untouched HAL CPU framebuffer, tied by physical address and checked XRGB8888
640×480 mode (2560-byte pitch). It's an expected-image oracle, not an
external receipt. Independent emulated display capture must verify stable
post-edge composition, including this CPU return. Proof-only waits and
observation holds are separate from the submitted GPU timing rows.

Build against the independently reviewed prior clip/texture-ID proof and
identical capsules. This directory's changes are only `native-ticket.c`,
`cpu-handoff.h`, and the host test. Example:

```
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined test-cpu-handoff.c -o /tmp/cpu-handoff
/tmp/cpu-handoff
```

The corrected link ran the actual target clip/ARGB preprocessor tests
and the independent input-capsule oracle. Driver, offscreen PBKit and
automount were byte-identical after normalized COFF timestamps. Only the
proof ticket changed. Both original-data capsules and the placement of
the three ISO files were verified against their exact physical bytes.
No target application files, compiled artifacts, existing game source,
SDK, authored data or draw tape should enter this source-only checkpoint.
