# Prep-only native spawn recipe records

`marvel_extension_records.h` now defines the independently tagged recipe/action/color-step tables. `marvel_spawn_recipe_project.[ch]` projects the original bounded SpawnSequence visitor into these tables and interns strings to owned native text storage. Original reader and runtime Enemy/Scene behavior are unchanged. All 26 currently decoded wire tags have a neutral shape; that does **not** mean all tags occurred in content, all variants are gameplay-supported, or any were launched.

| Action | Exact retained fields |
| --- | --- |
| SpawnTrigger, DisablePhysics, EnablePhysics, RandomFrame, FallFromDropPosition, PlayCustomSpawnAnimation, PauseAnimation, ResumeAnimation, WaitAnimation, FacePlayers, WaitForJumpToFinish | Distinct no-payload discriminators; no merging or fabricated parameters. Trigger stays structural at its serialized ordinal, including duplicate markers. |
| OverrideRenderPriority; PlayAnimation | Exact length-delimited render-priority or animation key. |
| Invulnerability; SetAnimationSpeed; WaitTime; SetPosition | One independent original scalar per first three types; full 3-vector for position. |
| Attack | Additional offset, AlignWithTarget, signed PositionMode, full 3-vector offset. |
| SetVisibility; SetShadowVisibility | ApplyToShadow and Visible for the former; separate typed Visible flag for latter. |
| Jump | Horizontal, vertical, speed and EndAtPeak. |
| RunIn | AnimationOverride, FlyInFromTop, ForceWalkSpeed, IsFlyIn, IsLanding, IsWalk, GravityAcceleration, GravityMaxSpeed, OffscreenDistance and Distance. |
| CameraShake | CanRumble, PlaybackDuration, DelayInitial, DelayRepeat, Duration, two Intensity scalars. |
| ColorShift | FireAndForget, FrameInterval, signed Mode, contiguous ordered step range: actual RGBA bytes and Duration for each. Zero steps preserved. |
| DropAttackAntic | Duration, FXDuration, GroundFX key and both TargetArea scalars. |
| DropAttack | DespawnOnImpact, Actor key, original ordered GUID pair in each DropAttack and ImpactAttack reference, ImpactRadius and Speed. |

Preserve binary32 field bits (including signed zero, unhandled ranges/values) rather than performing float arithmetic. Preserve every recipe GUID/name, including zero-action recipes, in original ordinal order; preserve duplicate GUID rows because runtime source selection is first actual match. Loader/owner later decides which exact variant and authored values may be used, never a fallback chosen by prep. Native runtime owns per-recipe add/removal of markers and boundary lifecycle; prep doesn't remove markers, merge recipes or synthesize cursor/clock.

Projection is a complete transactional pass through the decoder with caller-owned table capacities. Separate failure for capacity, callback order, undefined already-decoded kind and string interner; prep counters are committed only on success. Raw unknown tag reports the upstream byte cursor/tag and is never skipped; recipe/action/step diagnostics are *last emitted* visitor coordinates, not an extrapolated source ordinal for an undecoded tag. Malformed resource and exact EOF checks remain with original reader. Do not retain borrowed raw tag/text after input lifetime.

**Remaining loader work:** choose the optional container attachment described in `MARVEL-EXTENSION-RECORD-PROJECTION.md`; implement per-tag encoder/decoder, no C union dumps, validated text/row lengths/offsets, extension/source compatibility and typed value guards, binding of immutable recipe catalog, first-match lookup and true missing-versus-empty semantics, then migrate existing action adapters to neutral runtime fields without losing support-state and runtime observations. Do not link this prep visitor or old raw readers into the target to bypass that migration. No build, test, binary conversion/export, fixture change, core edit, or push.
