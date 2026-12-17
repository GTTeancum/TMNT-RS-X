# Optional same-ticket GPU phase receiver

Synthetic-testable observer helpers only. They do not enable GPU admission, replace the renderer, issue a device command, choose a scanout page, arm a proof, record pixels, launch a guest or write out a normal frame. No game files, inputs or console results are included. A producer and permissions have to be arranged separately.

## What the three streams mean

- **Guest clock:** raw QPC brackets for submit, CPU packing, observed publication, poll, confirmed terminal-word/engine-idle readiness, HAL flip and committed owner. Pack includes the publication call and is nested in submit. Ready is the first *observed* successful retirement check, not the exact instant the device finished. Omitted work remains in the original commit-series denominator. Do not sum nested spans.
- **Emulator clock:** optional passive device events for the actual DMA PUT and the terminal write to the correct physical semaphore word, matched to a preexisting independent request and selected-swap ledger. PUT→terminal includes emulator dispatch/processing and can overlap display/other host work. The emulator's marker does **not** certify the end of asynchronous host GL work or measure original-console execution.
- **Independently selected display:** require the exact device request generation and actual backing selected by a successful compositor swap, not the latest PCRTC register, a reused address or a vblank-only timestamp. A missed or ambiguous selection is unknown. Host request→swap stays in the host domain. Guest QPC and host time are never subtracted, even if both have a numeric nanosecond representation. A held endpoint requires two consecutive selected samples and a separate proof-of-endpoint ceremony from the existing observer.

The guest writer accepts one bounded window of at most 512 commits (112 bytes/row), including CPU and abandoned work, with consecutive application ordinals. It preserves 32-bit guest IRQ wrap, rejects ambiguous/backward edge movement and never permits ticket wrap or circular overwrite. Buffers, failed tickets, missed events and unresolved attempts do not grant render admission or page/texture reuse. A separately joined host stream can hold 2,048 entries per one-writer lane. Its controller must guarantee producer quiescence for the handoff; the helpers are not a concurrent export protocol. CRC/pixel parity or display latency on real Xbox remains a separate proof, not implied by the metadata.

## Use

In this tree the existing receiver is the adjacent `commit_join.py` and `charge.py`. With Python 3 and a C compiler:

    python3 -B xbox/experimental/gpu-acceptance/gpu-phase/test-phase.py

The host-only controls exercise a generated binary row stream, malformed clocks, pauses, missing and duplicate stamps, CPU fallback and reused addresses with stale generations. No real gameplay draw, RGB data or software-compositor timing is used.

`phase_join.py` supplements, never replaces, the original observer. Use the existing captured window and preregistered plan, the bound guest-sidecar file and either both host-device and host-display sidecars or neither. Exact phased timing requires both; an independently verified original request/swap ledger cannot replace one. The CLI requires a SHA-256 for every input. Establish the host events' same monotonic source with the real producer before setting `--same-monotonic-verified`; the flag cannot establish that fact. Never synthesize an absent host stamp from guest time. Preserve the existing positive begin/end holds and missing/unknown generations. If either sidecar is missing, guest observations and the original observer's useful evidence remain separate. The exact device/selection join is unknown, and no device phase timing is credited.

The binary guest tape begins with `TMNPHAS1`, followed by header and fixed records in little-endian fields, encoded by `tp_emit`; `TMNDEV1` device and `TMNDSP1` display tapes use the bounded host encoder. The parser re-checks the original observer's consecutive-request order and anchors, then records independent device/selection details per application commit. It requires a real same-run binding and a sealed export; checksum identities alone do not establish provenance. Do not use proof/readback, load, interval-boundary neighbors, CPU-only or missed/mismatched frames as a fast GPU subset.

A comparison must charge the observer's own work and memory. Samples without known headroom, at/below the conservative 8 MiB warm floor plus 80 KiB guard band, or with uploads, fallback or proof are flagged incomparable as a timing pair. Warm sampled headroom is not an allocator peak guarantee. Keep reserve thresholds unchanged; disable or charge the measurement if its storage changes admission or fallback. Neither a new benchmark nor a speed claim comes with the source.
