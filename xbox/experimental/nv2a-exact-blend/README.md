# Exact NV2A blending research, host/source stage

This is an optional first-party source experiment. No native profile or game
data ships with it. The guarded material path has not passed a native optical game check
or measured hardware speed. See NATIVE-CALIBRATION.md for a separate
offscreen synthetic diagnostic. The ordinary renderer remains unchanged.

`./check-host.sh` verifies 33,554,432 scalar arithmetic cases against an
independent divide-by-255 reference, plus synthetic identity, compensated
RGB, unsupported modes, missing profile/alpha, D24 sentinel, and channel
coupling. These are synthetic proof controls, **not** NV2A calibration.

The hypothesis is narrowly scoped to exact straight or premultiplied blend
over the original 8-bit destination. Each channel's native blend output must
equal the original for **all 256 destination values**. RGB may be remapped
in the borrowed palette; alpha cannot change because the source alpha
selects blend coefficients, fragment admission and the alpha output. Any
uncovered sampled source fails closed; no guess is made from scene names,
similar colors, menu images or a small set of destination samples. A
bounded exact profile returns one 16-bit result per accepted RGB input
(including the unrepresentable sentinel), grouped by blend mode and alpha.
No raw test ramp is used in the ordinary draw loop.

A future separately reviewed standalone native calibration draws two
nearest/unfiltered ramps into its own raw ARGB target, the first with
blending disabled, the second with the actual admitted blend method and
all other ordinary state pinned. Observe both 128-row halves, independent
decorrelated lanes and exact depth sentinel outside timed production play.
Raw alpha must be read before the CRTC path forces it opaque. Emulator
results qualify that exact renderer configuration only, not the physical
GPU. The native ramp program remains a separate diagnostic, not a runtime
measurement provider. Host synthetic results must never be compiled
into the required native provider.

`python3 stage.py PINNED_EXISTING_WHOLE_INL FRESH_OUTPUT_DIR` produces an
isolated copy, pins the input code and fails if the expected changes do
not apply exactly. With `TMNX_GPU_CERTIFIED_BLEND` absent, selection is
unchanged. This opt-in requires a separately linked, immutable native
provider `tmnxQualifiedBlendMap`; no positive stub is included. An
eligible complete frame does not run the CPU patch painter. For an
unqualified frame, retain the ordinary whole CPU route in unchanged draw
order. A GPU palette already queued remains intact until the existing
retirement fence. Build syntax verified both ways with pinned NXDK, no
link, guest or hardware speed claim. Separate deferred submission/retirement
and new queue memory admission are not implemented in this source stage.
