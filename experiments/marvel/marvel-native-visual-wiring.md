# Opt-in Marvel Web/death render wiring at native TMNT callsites

Pinned baseline TMNT main f9c48820a0e655d14800647e3165ed97195a81b6. Current isolated Marvel private tree contains source definitions for web geometry and death policy, but searching its C/header sources finds no product consumer of either (definitions only); the scope ledger explicitly says no active Marvel profile or TMNT build use. Do not report these visuals as enabled. This handoff is exact callsite mapping and provider gaps, not a patch pretending to bind inactive providers. No compile, tests, rendering, pixels, assets or push.

## Web: attach only where actual profile/provider is bound

1. **Collect native render state**, not gameplay new logic. `source/game.c:3438–3451,3480–3511` owns actor collection and Player case. For an admitted Marvel Player, visit once at the real Player render ownership, before the branch being dropped for failed `characterActor()`, then hand off at most three bounded payloads (swing line, pull slice draw with authored arguments, pull tip). For stock swing source use `MarvelWebArcEntryState.start_position` from the already owner-retained actual entry, current active Swing versus Kick FSM state, actual World Position/facing, renderer rank and typed authored visual offsets. `include/anim_format.h:91–94` already preserves named frame anchor XY; existing Animator/frame lookup can resolve `SwingPoint` and `ShootOffset` by source-equivalent name/transform. Runtime provider must retain actual 2D/3D TransformPoint semantics and the owner frame/offset, not first anchor or synthesized high point. Typical body snapshot path bails for hidden/blinking/no sheet at 3146–3152 and stage bails for !set/body reach at `source/stage.c:825–842,941–944`; an independent valid line/tip cannot be lost there. For the rope component, unlike the line or tip, preserve actual ShouldRenderAnimator && actor IsVisibleOnScreen && primary VisibleAndRendered and its own Visible && !IsCustomRendered gates, not just physical proximity.
2. **Swing line**, actor's FSM Render: `source/stage.c:1027–1132` is the existing world actor pass, exactly after normal body submission (1078–1097), before Character post-body flash/custom/front-equipment/components. Native TMNT currently either tints its one body submit or starts effect mode before drawing it (1062–1068) and also draws rank overlay inside the body switch (1098–1100); that means a simple unconditional insertion in this block would inherit the wrong stock shader/order on coincident effects. For an admitted supported Marvel actor with no overlapping owner effect, the exact insertion seam is after plain body and before rank/front overlay; for complete compatibility, use existing owner phase semantics with separate item/commands for visible swing even when body hidden and with shader/target state recovered from the actual world pass. Common stage projection/shake is `source/game.c:6294–6301` / `source/stage.c:991–992`; give line geometry the actual *negative current view offset* once, and don't offset a second time on the centered/pivot-aware draw call. Existing `xbox/render/render.c:455–470` is sufficient for affine sprite submission if bound Global/pixel dimensions/pivot are known; do not push to `gFlatHook` (stage.c:985–987 and 1140–1142 is shadow/flat order), HUD overlay, `C2D_DrawRectSolid` (no rotation), or arbitrary depth 0.5. Both endpoints can extend outside body reach; clip using actual line rectangle (its covered extent) or renderer scissor; don't reuse body-only reach.
3. **WebPull slices**, real Character component call after body/flash/custom/front equipment and before regular late overlay. Existing native general overlay tuple `StageActor.vfxSet` at `stage.h:87–90` / `game.c:3503–3509` has one unsliced animator frame, inherits body X/Y/Z, and no independent rank/source rectangle/cached displacement. It is **not** compatible with the distortion payload. Reuse the existing stage-owned actor item and generic subtexture/affine/point/palette submission when a real ordered list of verified source slices is provided; `stage.c:1112–1131` after native actor effect scopes close is closest, but actual product component order and restoration must be proven before enabling with overlapping effects. Never call `animDrawFrameRect` expecting it to reproduce dynamic atlas slice UV, pivot and stock rotation. Need actual packed/native sheet geometry and exact current frame rect, texture variant, palette (including proven GhostRider owner palette behavior), phase, displacement array after owner active/break updates, wrapping, flip, intensity, and actual valid inherited rank. The private position header only projects the tip, does not provide these slices. No stock shader composition claim.
4. **WebPull tip**, after inherited Player.Render (including late overlay), using its own actual committed tip animator world XY/flip/palette and optional cached target-relative rank −0.0001. It can be visible despite skipped body, independent of body destination/cull. The native analogous ranked independent draw is `StageActor.charOverlaySet` separate item `stage.c:936–975, 1143–1161`; reuse its same stable DrawItem queue ordering rules, not its particular hardcoded −0.00001 offset, inherited body position, or character-tint assumptions. Use exact admitted rank and owner tie order in world. Sorting is stable at `stage.c:271–292`, 24-bit comparison approximation at 301–321; special listOrder at 324–329 / 969–975. A bounded separate item class/slot would need legitimate rank interpretation and count admitted before sort (`allocation:871` assumes actorCount*4 today). Don't encode rank by fake render Y or infer from proximity with grab target. In an overlapping vertical different actor, cached Min(owner,target) can have genuinely different order from owner. Reject unsupported ordering instead of guessing one of these lanes.
 
## Death: same native animation clock, actual Marvel policy hook

- **Settings load**: native `source/game.c:1158–1170` loads shared `gSettings` then `flashBuildSettingsAnims()`; `source/tintedflash.c:123–136` builds native TMNT's four legacy objects. For explicit Marvel profile, the actual typed GameLoaded provider should build one separate, retained canonical FlashAnim before actors tick using real settings and recovered Marvel quantization; reuse the same existing constructor/clock selection where concrete. Do not swap shared globals/LvlSettings or reuse native coarse round to claim source parity. No caller workspace should die during runtime this object's identity is compared by address.
- **Enemy tick**: stocks differ in order. Native `source/character.c:3087–3095` already ticks c.flash once; native `source/enemy.c:4947–4950` charTick→Dizzy FX→legacy death sequencer, then attack cooldown at 4955–4958, boss/blimp early returns 4967–4972, spawn FSM 4974 and some archetype motion after. Marvel Game.exe Enemy.Tick @00df,00eb,0155,015a–0186,018c is Character.Tick→spawn FSM→conditional real flying motion→Character.IsDead && virtual Enemy.DarkenOnDeath and canonical-object identity check→HasAuthority branch. Do not simply insert at line4950 or after arbitrary native tick end. In the admitted typed Marvel Enemy phase splice, after its real spawn/optional flying phase and before authority/AI cooldown, call existing `marvel_enemy_death_visual_at_native_tick` with C owner flash, real actual dead/virtual policy and early source-captured 64-bit owner binding; delegate to existing Character force start with **verified** actual gear/component fanout. Real Boss override false, ordinary Enemy !armedDeathExplosion; don't infer from isKO or local HP alone. Existing native Character helper `source/character.c:2948–2978` syncs primary and TMNT mutation only; it is not a general Marvel gear fanout. Do not add another Flash tick.
- **Disable the legacy policy for true Marvel only**, across its three helper entry points `source/enemy.c:1120–1161`, not only native tick. Other native call sites include KO entry 1387 and thrown/bounce/knockdown/wall/slam 2565, 2575, 3175, 3485, 3754. Leave all their unrelated KO/physics/FX/sound/actor teardown behavior alone. Reset at 1420/4810 is native state bookkeeping; no fake legacy fallback for Marvel policy when its provider is missing. No asserted ordering for a projected Marvel actor completely running native TMNT Enemy FSM unmodified.
- **Draw dispatch**: existing `source/game.c:3123–3141, 3146–3184, 3513–3515` carries c.flash into StageActor; `source/stage.c:847–857,1062–1108,1143–1161` consumes ordinary tint, weapon and later overlay. These are reusable plumbing, not evidence of exact Marvel sprite Flash/dim: retail Character.Render @0089–00a7 does replay after body, also actual palette index red +.0015 sampling/cutout; current native packer loses raw index identity (see /agent_notes/mci-tmnt-native-render-delta.md). Keep visual release behind exact effected palette/material carrier and actual gear compatibility. Mark timeline/provider recovery separately from sprite raster; no permissive shader approximation added.

**Why no live patch yet:** there is presently no admitted global Marvel profile with these actual owner providers attached, no closed slice/atlas transport preserving indexed/rotation semantics, and no exact admitted draw rank mapping for independent hidden-owner overlay/rope effects. Persist narrowly verified geometry and death policy source in the private evidence tree, then wire these exact callsites only when the named callbacks/live state exist. The next patch does not need a second scene, draw pass family, platform-specific command backend or test harness.

### Opt-in base attack animation

The [resolved attack playback leaf](marvel_attack_native_anim.h) uses the actual
cache lease and verified physical animation row. The managed base Play
compares the old and new **resolved IDs**, not the two input strings. A
proven lookup miss can replay the current row; a stale or unverified binding
cannot. Loop-round duration requires separately verified authored frame
timing for that same row; the authored seconds case never queries it.
This is isolated from the Team Special overlay's different restart rule.

Use only after genuine virtual attack animation/flip selection on the
native owner's stable live animator. The leaf delegates native frame events
and does not establish managed event-gate or callback parity. No hooks are
enabled and no compilation or runtime testing was performed.

TMNT's current TANM prep flattens authored custom messages to string events
and drops their once-only flag. An opt-in [prep projection](marvel_attack_first_frame_project.h)
retains the authored first-frame CombatReaction Type 1 entries, their
original ordinals and once-only flags. Only the actual same-pack native row,
frame and slot-count witness admits projection. Mixed frames remain
incomplete; opaque message values are not decoded or treated as generic
string markers, and even complete first-frame coverage does not authorize
runtime dispatch without the actual owner and message gates.

The [prep-only Type 1 value leaf](MarvelCombatReactionValue.cs) uses the
original colon split and managed enum parser on an already trusted decoded
string. It preserves original fallback state zero, successfully parsed signed
numeric values, and absence versus empty anchor. It does not decode opaque
bytes or guess the native handler; that remains a separate proof.

Typed CombatReaction state 5 reaches Player after inherited handling and
means the authored move landed; it does not check physical grounding. The
[optional Dodge latch](marvel_native_dodge_latch.h) stores it per live actor
and writes native MaxSpeed.X, and authored acceleration only in the actual
Marvel Dodge state. A genuine successful Tackle input sets the other latch;
the real Dodge owner reads both after synchronous attack-arming callbacks.
It owns any speed/direction changes and actual state transition. Numeric
managed Dodge/Tackle IDs cannot substitute for the native PlayerState enum.
Unlike a floor-contact approximation this leaves native collisions, animation
dispatch, and ordinary move-end owners unchanged.

[Typed projectile planning](marvel_native_projectile_step.h) retains the
generic base attack's authored ordered step, signed shot index, authoritative
typed projectile and distinct anchor branches. A confirmed named anchor miss
is zero with no fallback; absent/empty name uses the actual attack Animator's
first anchor, or its transformed frame height. Neither the raw packed
rectangle nor a native string Shoot is an equivalent substitute. The plan
records the native pool call's true position and direction; it does not
spawn, adjust the projectile outside walls, commit damage ID reuse, advance
the shot index, or claim any derived character override is bound.

The optional [wall-placement](marvel_native_projectile_wall_placement.h) leaf
reuses the real native floor sampler only when the active map preserves
the original cell semantics. It preserves the distinct invalid/empty
branches and retries from the original origin in the default direction.
Only after that real position write can the [damage-ID leaf](marvel_native_projectile_reuse_id.h)
address the spawned projectile's genuine mutable box-zero record. Prior ID
zero is meaningful. Neither leaf supplies native projectile construction,
virtual damage-object selection, or the real shot-completion side effects.

[Projectile template mapping](marvel-projectile-template-materialization-fields.md)
identifies the supported scalar intersection and the unsupported class and
pool identities. Directional aliases come from the actual ShotProjectile
serializer and owner, not the base Projectile. The optional scalar check is
not an object constructor or a materialization proof.
