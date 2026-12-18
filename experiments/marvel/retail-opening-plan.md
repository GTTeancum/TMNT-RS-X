# Native opening: integration ledger

The old diagnostic is deliberately separate. It does not become the port
by replacing only the enemy chooser or pan. These are the required
composition boundaries for an original-behavior solo opening:

1. **Owned scene and authored objects.** Load the chosen active hero,
   reserve object, original camera, intro, authored Bug instances, props
   and cutscene objects as separate identities in their verified order.
   Use same object on repeated addressed messages. Unresolved data rejects
   the route rather than rendering or colliding against invented state.
2. **World scheduling.** A native fixed clock dispatches actual device
   snapshots, actions and context; it gives the serialized actor snapshot
   PreTick and Tick passes. Scene freeze samples player buffers but does
   not run an ordinary frame. Actual body/world, attack cache and fresh
   PostTick must retain source ordering. Do not reuse the former fixed
   hero-first/admission-order runner.
3. **Live camera and waves.** Intro can reach Done before camera in the
   same actor pass. Camera releases and returns without claiming the
   next block that same observer. Intro camera asset, physical camera
   position, waypoint progress and view/actor collision rectangles are
   distinct. The ordinary follow path uses the authored linear route.
   Camera admission dispatches the real group, keeps old valid blockers,
   samples the new group force-delay latch, and releases only after
   exhausted eligible rows.
4. **Real enemy actions.** Wall/NoWait/bounce/hop paths must pass actual
   body and clip observations. Second-block actor comes through explicit
   trigger and the same identity if the garbage breaks; five RunIns use
   actual frame bounds, live screen geometry, measured seek completion,
   and exact fixed attack only where authored. Ambient/cutscene playback
   is separate from an enemy wave blocker.
5. **Shared game state.** All original RNG consumers use one stream in
   authored execution order, including resets, crowd frames, AI delays
   and slot selection, not per-object seeds. Enemy slot reservation,
   token lifetime, per-entry cooldown and global attack cooldown are
   separate. Distinct ordinary, combo and jump choices keep their own
   source-driven animation, attack effects and physics.
6. **Live player and contact.** Use original current animation frames,
   cancel/attack buffer, damage and body flags, coordinate transforms,
   link/cache registration, event order and locally sourced settings.
   Actual projected contacts and motion own hitstun, shove and KO; zero
   HP does not itself clear a wave. No test tape forces gameplay events.
7. **Real presentation.** Camera render origin floors physical positions
   while actor sprite positions remain fractional. Pass authored cast
   lifecycle, palette, layer/registration ordering and composited
   shadows. Flat opaque Ground01 is a recoverable layer, not a substitute
   for the intro pan, on-screen crowd, Beetle, player clips, HUD or VFX.

Source components can be saved independently, but a module is not a
completed encounter. Remaining open integration dependencies include
canonical native entity registration/attack collision caches, the hero's
full normal action/animation path, accurate general Stage01 collision
and display compositing. Nothing here asserts behavioral or timing
parity from the old diagnostic tape. Current source-only work is unbuilt.

The first player admission seam is now source-backed: ShouldAttack
requires authority, not-KO status, no room exit and actual control,
checks TeamSwap buffer (action 5) without consuming it, then consumes
only the positive normal attack buffer (action 0). TryStartAttack later
checks the resolved candidate and spawn-drop state, then calls the live
energy path even when authored cost is zero. These are separate decisions
and do not replace the caller FSM priority or actor order.

For CamBlock_01 the authored garbage PreDeath event synchronously
targets the same eating Bug from inside actual accepted attack-effect
processing. Camera row-0 spawn feeds that same object, not another
enemy. With camera and attack contact in one ordinary actor frame, the
camera's regular actor Tick arrives before the hitbox collision route;
the later trigger may restart the pending behavior. With destruction
in an earlier frame, a later camera request may arrive after combat
entry and be ignored. The source seam holds these independent triggers
and leaves the hit result and contact observations to the real callbacks.

Actual grounded movement writes the chosen walk/run acceleration to both
XY axes (keeps Z), gates controller direction by actual control, and
uses the source walk-speed getter for the requested XY velocity caps.
Getting the turn/facing right requires the live animator: an idle-facing
change calls the turn-to-position path, while a non-turning case updates
flip directly. Reversal follows the cap write and checks X first, else Y;
it never reverses both components in that callback. The grounded helper
does not invent a flying branch, a controller deadzone, or a body step.

The normal local direction path no longer treats D-pad as a replacement
for the stick. GamePlayerController adds analogue and digital action
vectors, both built as right-minus-left and up-minus-down. A digital
action type applies signed ceiling to its two resulting axes. The
Player routine then flips Y and normalizes the combined result using
the source FNA float sum / double square root / float reciprocal.
Control suppression and the specific local MainHUD pause branch precede
device lookup. Hardware axis/deadzone/smoothing still need the real
upstream action lookup; the source helper does not invent them.

The recovered unit-scale hitbox path is not the sprite path.
Animator2d.TransformBox flips integer local extents, then adds each
runtime animator anchor truncated toward zero; a nonpositive-width
record is returned unchanged by the stock raw transform. The genuine
3D overlap uses each actor's world Y minus its transformed rectangle
Y for vertical heights, strict X and height overlap, and strict
overlap of actual offset depth ranges. This is shape geometry only:
current boxes, authority, cache traversal, box tags and damage are
still live actor/CollisionManager work.

The owned default local pad bindings are X normal attack, A jump, B
dodge/block/parry, left-stick axes 13–16 and independent D-pad directions
21–24. Movement's actual analogue binding requires a strict 0.5
component threshold after the SDL2 FNA circular stick path. FNA's left
stick converts signed axes using 32767 and -32767, applies the actual
0.239532470703125 radial deadzone and circular cap. The scoped C adapter
preserves both stages and accepts only real SDL samples and D-pad
snapshots under the original mapping. It does not replace remapping,
Steam Input, disconnected/focus state, action reset/priority gates
or the real native device timing.

Collision registration retains the owner's actual ordered unique caches.
An eligible entry is appended only if absent. Category sublists are
not automatically rebuilt when a valid defender changes masks; full
invalidations remove it. The actual attack pass snapshots each attack
count on visiting that object, then resolves the live box/damage at each
index, routes exact target flag 132 to enemy cache and 2 to friendly,
filters the candidate, and collects the victim's hit indices in order.
Attacker and defender hooks run before application. The normal
application rereads the indexed live hurtbox/tag; a dodge takes its
own path. This replaces neither an earlier real game state change nor
the original invalidation enumerator with an assumed actor sort.

The scoped body bridge keeps the previously published ground history
separate from this frame's simulated contacts. The actor phase checks the
prior negative vertical collision and descending/allowed-fallthrough
gates. In the body phase a strict undershoot of the authored real ground
records a negative collision.Z and clamps position without forcibly
zeroing speed. After camera and both terrain passes, RigidBody.PostTick
refreshes actual floor history. Ordinary player/Bug and Bug/Bug masks
do not generate invented peer pushes. Terrain or materials outside the
authenticated collision stripe remain unsupported.

Shield filtering is a live victim hook, not a second collision hit. For
the ordinary ShieldBlocker it retains the first directional/unconditional
valid shield index and overwrites other positions with -1 without
compacting. WeakSpots instead removes its last valid shield when a
non-shield also hit; PerfectDodger detects the actual dodge-box tag.
Directional shield uses incoming X velocity for a moving projectile or
airborne character; ordinary grounded actors use both actual IsFacing
calls, including the source's equal-X rule. Block commit remains
separate from pass-through and consumes the matching actual attack
receipt only when the shield outcome calls for it.

Ordinary single-hit history belongs to the victim and persists until its
source Reset; it is not cleared on each attacker animation. The engine
issues positive attack IDs from a shared DamageInfo constructor stream
(initial 1, wraps before issuing 2147483646). Blocking can consume that
same ID. A new victim must also satisfy the live owner CanHitNewVictim
predicate, which depends on actual actor freeze status. The source-only
single-hit helper takes the real ID/readback and fails when caller
capacity is exhausted, rather than dropping older contacts or
substituting fake per-enemy namespaces. Multi-hit and thrown/grab paths
still need their distinct source callbacks.

For ordinary extended melee damage, the real defender first evaluates
its ignored-hit rules, reads the indexed box, prepares the result and
sets LastAttacker. It checks parry, successful block, and the general
shield-handled/pass-through path in that order. A normal accepted
contact is recorded before effective damage and invincibility decide
whether InternalHurt runs. The live result later reaches attacker
OnAttackOutcome. The callback bridge intentionally excludes thrown,
grab, projectile and multi-hit routes; no fixed damage or KO is
injected at the collision stage.

The effective-damage source uses the authored player-target override
when present, remembers raw damage before multipliers, computes enemy
elemental weakness and resistance in source order, and applies difficulty
only when the live target is a player. Stagger/team-up then select the
critical category, with the original element-4 and player immunity
exceptions to the actual multiplier. It keeps category distinct from the
floating damage and leaves integer application, hit result, knockback
and KO to the original live damage callbacks. No damage proof or build
during the source-only window.

### Ordinary hit health and reinforcement (source only)
`stock_hurt_health` covers the numeric portion of `Character.InternalHurt`, followed by the ordinary base extended-damage subtype's `Hurt` overloads. `InternalHurt` stores HP before the virtual call and uses the original **float** effective damage in its armor/no-KO guard. When that guard matches, its **local clone** replaces damage with HP−1; otherwise the instant-KO box replaces it with HP and separately hides the original attack-result's damage display. The virtual Hurt path computes effective damage **again** on the clone, then does the signed truncating conversion. Do not force HP to 1 or 0 after multipliers.

Flag 4 zeroes the integer amount for the base subtype, whose immediate-damage virtual returns false. A positive reinforcement pool intercepts the amount before the ordinary HP/invulnerability gate, even on amount zero; damage does not spill through on a break. The damage taker can accept a zero hit and start configured hurt invulnerability. Its normal setter clamps HP in the underlying health stat. For a player the stat belongs to the selected hero, uses a one-HP floor in a prologue, and on an accepted hit updates that hero's recoverable previous-HP field and only resets the recovery timer if that field changes. The C seam does not replace player outer virtual behavior, subclass overrides, enemy combo/rewards, actual KO classification, reaction FSM, or the renderer. Engine/game sources: `DamageInfoEx.GetEffectiveDamage/SetDamage`, `Character.InternalHurt/Hurt/HurtReinforcedArmor/HealReinforcedArmor`, engine `DamageTaker.Hurt/StartInvulnerability`, `HealthStat.HP`, game `PlayerHealthStat.HP/HPToRecover`. Unbuilt and unwired.

The ordinary virtual wrapper in `stock_hurt_virtual` keeps the stock extended-damage order around this segment. Player's authority-only invulnerability cheat returns at entry. Otherwise extended energy drain is applied **after** base Hurt even when its accepted flag is false. An accepted result uses the real combo setter (which can ignore a dead hero), writes stock state packet 21/flag 8, and invokes a connected controller with strength 2 if already knocked down or dead, 1 otherwise, for 0.3 seconds. In the ordinary direct-owner Enemy route, an accepted hit can increase player combo from positive **base Damage**, even if integer HP loss is zero. A fresh death is rewarded and emits challenge message #34 after the nonplayer callback but before outer InternalHurt result/reaction. The wrapper rejects other ownership/attack routes instead of approximating them. Native network, achievement, combo, KO-reward and controller effects must be supplied by actual services. These source-only wrappers are not wired or built.

`stock_generate_damage` is the source bridge from a real authored AttackStats to a current attack damage record for a direct Player or Enemy. `Character.StartAttack` constructs it on damage authority before applying the attack phase or issuing playback. The owner-taking engine constructor consumes a global ID **even when** Setup overrides it with the infinite-multihit sentinel. A positive authored DamagePlayer gets its own override; a positive base Damage is eligible for direct player's team-assist addition without rewriting that override. Setup resolves type and knockdown separately, copies impulse/bounce values only on the knockdown branch with a resolved knockdown type, and picks the hurt duration by the owner implementing IPlayer. Attack-box kinds 8 (body) and 16 (grab detection) resolve their dedicated damage record, not the normal one; actual overlap applies live world depth separately. The source carrier does not claim multihit behavior, projectile ownership, body/grab runtime resolution, or integration.

`stock_hit_freeze` translates the actor-local Freezable clock and Character ApplyHitFreeze routing separately from scene pause. Start sets JustStarted even if the double-length ignore timer denies a non-forced re-hit. An accepted start immediately disables body displacement but can delay animation pause until the animator enters a freezable frame. The ordinary Character Tick visits this clock after Actor2d animation/FSM and DamageTaker, before Pushback and Shakable; a scene-wide freeze uses the separate FreezeFrame pass instead. ApplyHitFreeze chooses the resolved parry duration for result 5, attempts victim/forced current reaction target first, then still attempts an eligible instigator/forced synchronized throw instigator, and skips non-positive duration. This does not wire animation, body, scene clock, or network endpoints into the app.

The original effect pool placement and Light emitter draw-order seams are `opening_neutral_hitfx.h` and `opening_light_emitter_rng.h`. Accepted ordinary neutral melee chooses two inclusive integer samples from the real overlap, attaches the emitter to its hit-effect system rather than the victim, and uses the current pooled world position. Six authored entries use one due attempt per Tick in source order, preserving debt, consuming an interval draw even after rejection or terminal attempt. The shared raw Mersenne-Twister counts for this specific Light project are 11 words for the single central success, 2 for failed accent chance, 12 for an accent's first success, and 39 for its later successes (zero XY scatter takes all ten sphere attempts after an offset exists). Those counts are source-derived and exclude initial placement. The prepared-particle callback must use already-sampled fields without redrawing them. Particle pool lifetime/animation/backend and gameplay consumption are not wired by these headers. No captures or runtime proof.

`stock_attack_outcome` translates the ordinary local-opponent instigator side after CollisionManager synchronously calls victim ApplyAttack then attacker OnAttackOutcome. Engine base DidDamage is result 0; the actual Game AttackResultEx virtual adds result 2 (knockdown) and 3 (armored), **not** positive HP loss. Character emits extended HitFX before its result gate, then for DidDamage or result 4/5 and a real victim marks current attack damage HasHit, optionally stops only X speed/cap, applies a positive authored Z impulse, then scales XY speed/caps from that live attack. Player's override refreshes its combat timer unless result 1; actual Enemy/range decides swap target; air impact-list and aerial Z stop use distinct source predicates. Enemy's override may stagger on results 5/6 independently of the base gate. Airborne GrabAntic, ally interactions and grab result 8 are outside this ordinary route. The code neither predicts a hit outcome from HP nor fabricates a rendering/physics service.

The same seam's local VictimDispatch sets PendingHitReceivedResult, measures both HP losses before ProcessAttackResult, and then sends global message 33 with the *post*-reaction HP/dead/position/flip and pre-reaction losses. Connected non-authority result rewriting and relay 54 are outside the local path. Player's actual IsOnGround virtual (including flying) is used for the block recoil rather than inferring it only from body contacts.

`opening_hitfx_rng_bridge` connects the overlap integer draws and each emitter's raw draw to the exact same native `MarvelGameRng` used for enemy selection, not per-actor or presentation reseeds. It accepts the runtime's existing shared state and prepared particle service. Ordinary small inclusive ranges follow ParisMath endpoint ordering and RandomSource.Next(min,maxExclusive)'s truncation of the scaled sample before adding min (even for equal endpoints). Unsupported overflowing bounds are rejected, not approximated. Emitter float ranges explicitly round multiplication before addition, as the stock operations are separated. This is C composition only; the larger scene still has to route all other RNG-consuming processes to this state.

`stock_displacement` is the native source translation of ordinary local `RigidBody.Tick` and `Vector3Displacement.Tick/UpdateSpeed`, for the full-scene all-body phase. It owns the stock snapshot and must not be combined with a second synthetic displacement or snapshot. Acceleration/deceleration factors are applied before the signed per-axis target logic. Only the resulting motion uses the MaxSpeedFactor (the raw MaxSpeed is still the speed target). A zero step does not clamp an over-target speed; position advances with the newly computed speed. Passive playfield speed is a later one-shot addition even when actor-local freeze disables normal displacement. The terminal gravity reset restores the pre-override factors, not guessed defaults. Network-prediction and later linked-body/collision phases are outside this method. No build or test.

### Pending attacks and stable traversal
The retail Windows managed binaries reference .NET Framework and the CollisionManager metadata specifies default `HashSet<GameObject2d>` for incoming pending invalidations. Its pending set is constructed empty, only added to by InvalidateGameObject, enumerated then cleared under the manager lock, and cleared on teardown. There is no per-object pending removal or free-slot reuse in this route. The scoped actor classes do not override Equals or GetHashCode; native handles represent live object identity, not GUID or transform equivalence. Microsoft's [.NET Framework HashSet reference](https://github.com/microsoft/referencesource/blob/main/System.Core/System/Collections/Generic/HashSet.cs) appends empty-slot entries, keeps that order on resize and enumerates by slot index, not hash bucket. This supports bounded first-add order **for this add/clear route**, not a general HashSet ordering guarantee, nor an observed retail frame trace.

Destination caches are the game's ListOfUnique (list plus set, retain once; append only when missing). If current cache is [S] and dirty calls are B, S, A, B, with all eligible at drain time, current survivor S does not move and new entries append B then A. If S is made ineligible, it is removed instead; drained operations read live state, not old flags from the invalidation call. The stock cache loop enqueues an available actual rigid body before reading live attack/vulnerability flags. Invalidations raised by a resolved contact after this drain are pending for a subsequent drain; later attacks this same visit use existing membership and still read live boxes/attack state. Do not process them by sorting or re-draining the pending set during hits. The source-only adapters are in `stock_attack_pass`, scoped to non-reentrant local authoritative actors, with unfinished foreign/runtime routes rejected.

The Light particle runtime now carries authored frame/age/motion state separately for each pool slot, ticks entries including newborns newest-first, and removes finished slots during that owner pass. It passes only source animation identity and transform to a native atlas backend. The 128-slot shared pool grows by half when there is no free slot; allocation failure is unsupported and poisons the in-progress run rather than rewinding shared RNG. This is source only, not rendered or run.

`stage01_live` is separate from the boot module and replaces a diagnostic ordering assumption: on fresh local audio-ready startup, the real camera can claim the intro block before the later in-room cinematic sends takeover. The already acquired block can continue its row schedule under camera takeover; the first wall Bug can begin during the intro. Normal camera follow resumes on #16 independently of the player's later real cutscene-state timer. `native_player_knockdown` adds the ordinary scoped Player30 descent/bounce continuation and real 33/38/40 paths with shared freeze state, native gates and authored animator pulses, not a fixed get-up deadline.

`stock_character_clock` joins original shared clocks to Character's actor visit without substituting a frozen state machine. The ordinary visit drains delayed messages and snapshots old grounded status before refreshing ground detection, runs the current animator (and real Finished hook) before the actor FSM, then advances damage/invulnerability and local Freezable timers before pushback or presentation components. State PostTick uses this frame's physics before actor sync and the base Character downward-speed clamp. Scene-wide FreezeFrame is still a separate dispatch. Player/Enemy-specific calls around base, layer-selected actors and native animator/component implementations are the caller's real services.

`stock_actor_fsm` gives the shared executable dispatch transaction behind those actor components: a valid request first exposes NextState, synchronously calls old state's Exit (including same-state changes), copies the then-current state into PreviousState, installs the requested state and immediately invokes Enter. HasChanged and next-state clear happen only after Enter returns. PreTick clears HasChanged only without the inter-tick flag; current-state PostTick invokes on that frame and then clears inter-tick permission. This preserves nested spawn→attack transitions and repeated hurt-state reentry without a deferred state queue or timed fallback. It does not supply missing registered state bodies.

The local grounded Bug visit in `stock_opening_enemy_clock` composes the Character clock with the independent nested spawn FSM. Seek failure, selection polling and each authored attack instance advance before the outer FSM; an attack instance that crosses cooldown zero does not start accumulating priority until its next Tick. Deferred ring release occurs before that outer actor visit. The nested spawn FSM follows Character Tick (and likewise follows Character PostTick). Consequently the normal outer spawn action sequence cannot observe the nested arrival until its next eligible call. Authority attack/reaction timers occur later in Enemy.Tick, so must not substitute for the earlier cooldown/choice gates. Camera-owner cleanup is dead plus this actual block Done, not merely offscreen or result KO. Non-grounded/ranged/proximity variants remain outside this ordinary module.

Actual local DamageDisplay receives message 33 before the instigator's later HitFX. The scoped number adds exactly one shared random word at receipt (after real number setting, victim, HideValue and positive actual HP loss gates). That draw belongs to gameplay's global stream even if the visible HUD is suppressed, not to a renderer's random seed. The C bridge reuses the exact same RNG as AI and HitFX and the repeat draw does not occur at rendering. The display's .875 second ordinary-scene lifetime and stock fade/movement are independent of the PlayerPanel HP and combo widgets, which observe live player data rather than reconstruct their values from receipts. No text rendering/pixel capture or runtime claim.

`stage01_arrival` now supplies the local received-36/typed spawn and first-offense boundary without a stand-in target or invented hero. It retains the authored wall Bug, subsequent Dropin_NoWait and later RunIn as distinct branches. It separates the scene-level intro unlock from actor-control eligibility; actual new press edges can accumulate after message 16 while Player remains in the Cutscene state. A request consumes the actual light buffer before consulting the live hero attack, and successful reserve may reset combo step before StateAttack reads its own attack record. These are source-only rules; native content, real input, and renderer services still have to call them.

The non-flying local Player visit first runs source hero/regen/swap side effects, camera-bit eligibility, then UpdateBackBuffers → CombatRing.Tick → base Character clock. Therefore a late authored Player slot does not retroactively alter earlier Bug visits. It uses the actual BeatEmUpCamera and current state: 1/38/39 disable camera collision; 9 or 30 do so only while below zero and still descending (room-exit route outside this module). Current and inactive reserve recovery have separate stock gates; combo expiry runs after Character Tick only with a current player-info timer and without the cutscene pointer. Actual grounding determines cutscene/celebrate and spawn-drop cleanup. Player PostTick calls base first and then honors a live scene freeze before clearing JustSwapped and doing ordinary special/interrupt/HUD updates. The adapter relies on actual action, hero and camera services; no room-exit or flight/bot variant was substituted.

`cooked_scene_read` adds a native no-marker-search reader for the owned Scene2d stream itself: source-ordered row list, typed reader and ParisObject record bounds, instance-scope metadata, native identity/position, typed render priority, activation flag, trailing template path, and authored groups/camera/HUD/music/Playfield request. The stock writer's data size is measured from the position *before* its int field; the length includes those four bytes and excludes the surrounding GameObjectData template. The flattened Stage01 shape is bounded to no children and no unflattened template; a real type decoder must consume the remainder, not silently skip or create a dummy actor. Texture actor metadata is implemented without reading pixels. The source takes caller-owned raw-DEFLATE-decoded bytes and returns lifetime-bound views; readers for other native types and live runtime binding are still separate. No existing converted JSON or fixture is a substitute for this path.

`cooked_playfield_read` follows stock Playfield/TileLayer version-3 readers from the owned bytes, including the actual first collision tileset gate, layer metadata and byte/short/int tile-word plus Effect encodings; version 3 never reads an embedded version-1 heightmap. Its 3D rebuild ports FindHeight and GenHeightMapColumn: independent bottom-up screen-row and projected-world-row counters, wall runs, flipped slopes, exact pit sentinel and pit-detection height, and floor/void values. It requires the real resolved Tile mask service and preserves decoded layers rather than using the previous flat diagnostic corridor. It does not load tileset images or pretend remaining typed layer readers are present. Source only.

The owned Stage01 Playfield has two native TileLayers and one native GameObjectLayer. The latter has the actual base description/hidden fields and no independently embedded actors; the Scene2d reader supplies its real authored actors separately. The whole Collision layer uses only IDs 0, 4, 5, 14/22 (one slope flag), and 15/23 (the other slope flag); that bounded resolver uses stock bit-1 horizontal swap for only these masks and rejects other IDs. The visible Ground tiles retain their real IDs and Effect bytes and are not a collision substitute. Static content/header inspection only.

Native Playfield world queries and screen-space queries are separate. World lookup inverts Y against logical layer height then truncates and clamps to the authored rows; it chooses this cell or the next row across the actual flipped slope diagonal, preserving the entire HeightmapInfo including pit/sentinel flags. Screen-space draw lookup divides screen coordinates directly and returns zero out of range. Do not use the latter for collision or hardcode flat ring-height samples in the port.

The source-only opening audio bridge checks actual AudioManager initialization, not audibility. Retail no-output can still be initialized. None of the scoped Intro, Crowd, Trouble or City audio cue actions create their own voice-length gameplay wait; authored Waits and the City actor's independent blocker still own progression. Indexed FMOD events advance on the outer host/frame-change path; scene freeze's sustain flag belongs to the separate legacy SFX keepalive behavior, not an invented global FMOD pause. The menu has a different real PauseAll/ResumeAll path. Cue resolution, event length when needed for speech UI, and backend behavior remain real services rather than hardcoded timers or default success.

`cooked_animation_read` now reads actual Animator2dData in serializer order: authentic anchor and hit/vulnerability box lists, frame duration and freezable bits, typed per-frame sound/custom messages with only-once flags, local art offset and atlas lookup IDs, clip loop/freeze semantics, palette and texture references. Source callbacks keep ordered lists keyed by original clip/frame indices. Unknown animation message subtypes require their real reader or explicitly fail; they do not disappear. Atlas pixels, native action ownership of messages and other asset readers remain separate. No compile, rendering or runtime verification.

The corresponding `stock_animator_clock` is the source path rather than the earlier diagnostic forward-only step. Each Tick advances at most one frame and reloads the next frame's real duration. Last-frame CycleOnLastFrame holds and reports Finished; the other branch pulses Finished before looping on a later Tick (the difference matters for the real Down→Downgetup state). Changing clips and replaying the same clip differ in when frame-zero events fire and which loop flags reset. Typed sound/custom/string messages retain source order and only-once behavior; events can synchronously change the live current clip before delay is read again. Paused animation can still blink, and an existing visible looping cue is renewed at the source clock point. Actual receiver/art/cue data and services remain required.

`stage01_roster` delegates actual menu-selected CharacterInfo/palette and runtime pool API, not course recommendations as defaults. The two existing native hero actor identities share one PlayerInfo/seat; only the selected current hero is left active at initial spawn. Direct swap checks the released button state (not a manufactured release edge) and the real reserve eligibility; the authored direct-swap energy cost is zero. Source changes current slot before activating the already-mapped incoming actor; no replacement player spawn or camera target reorder. Actual camera eligibility and HUD callback follow the new slot. Inactive reserve body, swap actions and art remain native providers. Only static coverage.

`stock_animation_catalog` materializes the typed stream into stable clip/frame ranges for actual outgoing and vulnerability hitboxes, anchors, sprite frame refs, palette refs and ordered animation messages. Those same frame records drive the native clock; there is no duplicate guessed duration list. Animator2dData.Init writes names in serialized order to an OrdinalIgnoreCase index, so the last duplicate wins; the scoped native lookup supports authored ASCII identifiers and flags Unicode as unsupported rather than applying locale conversion. Palette and texture entries remain references to caller-owned data, not bytes embedded in this project.

`stock_animation_boxes` feeds collision from the catalog's live frame, with actual animator coordinates and the authored main-then-equipment visit order. HitBox.Setup's exact-case named tags are not the default role CollisionFlags: the latter choose the victim cache, while named ShieldBox/BodyShieldBox/DodgeBox/InstantKO/BodyAttackBox/GrabBox affect contact or which live damage record is retrieved. No ordinary attack gets body or grab damage only because its geometry overlaps. The bridge keeps local attack depth separate from actual world-Y offset and checks the real eligibility rules. Non-unit scale/rotation still require the missing full TransformBox path rather than reuse the unit-transform seam.

The native Ground draw bridge reads the actual decoded visible Ground layer cells, not the hidden Collision map or the separately authored Ground01 texture actor. It preserves the engine's layer submission and computes source-ordered camera/parallax truncation, clipping, one-based tile atlas UVs and authored Effect; the backend only resolves the actual preloaded 176×104 atlas and submits with active world renderer state. Stage01's actual Ground tileset contains no TileAnimation definitions, which is a checked metadata condition of this narrow adapter, not a portable default. The visible Ground shares a priority with Ground01; stable queue insertion orders the tile layer before that separate texture actor. No art pixels, screenshots or check runs.

`cooked_deflate` is the native input boundary for an owned loose cooked stream. The original manager uses a raw DEFLATE stream before BinaryContentManager reads the typed identifier. The adapter uses ordinary zlib raw mode and caller-provided buffers, enforces an explicit decompressed capacity, and distinguishes malformed input, unsupported decoder/stream and output limit. It yields bytes only to subsequent typed readers; it contains no media, private filesystem dependency, executable protection bypass or install packaging.

The native cooked file adapter anchors the original explicit or extensionless .zpbn route to an injected owned-content root. It rejects absolute host paths, traversal, other extensions/raw-editor or DLC paths rather than silently substitute them; normalization to the callback's path separators is transport only. Missing file, invalid stream, and decompression-budget exhaustion are distinguishable without staging game content in GitHub. The bounded filename API currently supports ordinary ASCII logical names. No I/O trial or build under the hold.

`cooked_stage01_content` composes the owned loose stream, typed scene and complete Stage01 Playfield markup: native row callbacks receive canonical identities and source order; the loader follows the Scene's authored Playfield field, ignores the flattened editor BaseScene, retains both private buffers for existing references, and builds a budgeted real full collision heightmap. Distinct errors identify file, typed scene, typed layer, capacity or mask gaps. This removes synthetic terrain/fixture input from this C seam, but callbacks still have to create the real typed native objects and use them in the original load/init phases. No compile or runtime validation.

The bounded `cooked_stage01_roles` reader now describes every reader family identified in the owned scene inventory, with a separate root TextureGameObject parser. It walks the actual inherited and nested typed role fields, including real camera, cinematic, Enemy, Beetle, crowd visual and breakable/pickup/spawner records. `cooked_scene_role_bind` stages each native row with its authenticated type, rejects unknown tags, dispatches each ordered typed field, and commits the row only after exact payload consumption; a failed row is discarded. This is schema and handoff coverage, not proof that the runtime constructor/asset cache already implements all fields or that decoding has executed successfully.

The source-only catalog sprite adapter uses the exact current Animator frame, resolves the live typed atlas/palette state at the same scene epoch, and passes authored origin/flips/rotation to the actual Simple or Indexed renderer backend. It uses the already committed link/animator transform (no application of a parent offset a second time), preserves physical Y vs normalized depth, and does not mistake the separate cached visibility rectangle for normal render culling. Blob shadows remain a separate role/pass. This remains metadata/command work, without loaded texels or captures.

The native Bug offense bridge uses real offered ring slots, native distance/visibility checks, cooldowns and the existing shared chooser. It can seek first, release an acquired token without cooldown when the actual gate fails, or retain a token without launching, as the executable does. None of these six ordinary authored Bugs has positive counter/grudge offensive weight; a real defensive block is not proof of a counterattack. The attack core gives an actual combo step a fresh DamageInfo/ID, reads real animation-group data, and drives the existing animator's synchronous frame receipt rather than a fixture's hit tick. First phase argument denotes native enum 1, not a boolean that skips to delivery. Jump delivery/fall is state/physics driven. Buzz navigation remains open.

`cooked_stage01_actions` reads real authored CutscenePlayer action data and the whole scoped build's SpawnSequence table forward from byte zero. It retains serialized casts, chapters, ordered actions, WaitUntilPlayersReady, raw cast/target references, nested VO requests, and action payload types. A spawn sequence's GUID/name follows its action list on the wire, so a native receiver must stage by sequence index and bind the confirmed ID at its end. Unknown typed action reports its offset instead of assuming its length. The original JumpToPositionSpawnAction serializer reads horizontal angle, then vertical (the older diagnostic naming sometimes reversed them). These are original typed readers, not extracted game data or a runtime playback claim.

The real GameObjectLayer dispatcher now preserves three different populations. Ordinary Tick initializes/loads uninitialized layer rows in order, captures one ordered eligible list, then calls all PreTick and all Tick from that same snapshot. New actors and late activation don't backfill it. After physics, PostTick removes marked rows then independently traverses current live active/initialized actors, disables an ineligible actual body when appropriate, and updates visibility in a later forward pass. FreezeFrame clears the ordinary scratch snapshot and dispatches on the current live list with the native readiness/CanTick gate, rather than reusing or running the ordinary tick. Actual row storage, registries and actor virtual bodies remain underlying services.

Stage01 now has a bounded native registry indexed by validated source GUID and actual runtime actor handle; hash placement is lookup only, never actor order or an RNG source. It supports the observed unique local actors, retained identical registration, removal and rebind through clear. GUID.Empty and conflicting identity regeneration require the stock platform/old-disposal path and are explicitly excluded rather than generating a guessed handle or reordering entries. The source layer dispatcher separately owns actual order, and group/member lookups still need the real actor registration call site.

`opening_scene_submit` is the source scene renderer composition: one ordered world visit for typed Ground, current sprite bodies, individual particles and a distinct sorted blob mask; then camera Overlay/HUD, damage numbers, separate wipe and final composite. Real queue/texture/shader/view/projection handles and target lifetime callbacks are mandatory. Scene+shake renderer offsets stay live through the correct intermediate operations, shadow pop restores the world layer without clearing, and wipe composites only with its actual live mask. The stock final output batch remains open on successful return. No render or pixel inspection under the hold.

The typed catalog is a concrete C sink for the owned room rows, not an unimplemented visitor placeholder: it stores actual prefixes, class-specific typed fields and their original list-path indices, separate Texture rows and source-ordered group/member GUIDs in caller-budgeted memory. It makes real 1:1 construction inputs available by GUID and name, without synthesizing actor types, merging BaseScene or losing nested fields. Unsupported/partial rows roll back staged fields. The scene load result must still succeed before using the catalog; actual runtime class initialization and registry attachment are separate phases.

The base actor binder materializes native state from typed Actor2d/AnimatedGameObject fields and an actual runtime handle. It creates a body only for a source nonempty collision rectangle, retaining native position/offsets/default masks; Init resets the FSM before its real state registration and sets up animator message hooks. Reset restores StartActive/initial position and face/animation/refill seeds at their original class boundaries, clears live histories, preserves actual body collision ownership, and separately enables body from StartActive (not visibility-driven active). True virtual child initialization, asset refs, overlays, links and collision-invalidation receivers still occur through real backend callbacks. No serial field fallback or fake runtime identity.

The owned combat data no longer has to be supplied as guessed scalars. The exact ordered GameSettings reader supplies difficulty modes, shared timing/physics, and typed damage/knockdown records; the AttackList reader consumes all five concrete record classes and exact neighboring typed children before accepting authored GUIDs. `cooked_gameplay_rules` binds those real scene settings to existing native damage generation: the final on-wire name selects the last exact matching DamageType/KnockdownType, not an implicit Normal/KO fallback; speed/deceleration both zero is the source empty override. It copies only scoped direct-melee inputs and retains real live target/owner flags and shared difficulty from the source caller. A bound attack owns its nested type members, so use it in place rather than copying the struct and keeping stale self-references. Native source only, not an executed gameplay path.

`stock_stage01_scene_runtime` now composes real native stage/load guards with the stock local scheduler: layer capture/PreTick/Tick, live post-layer and distinct freeze pass, ordered real body displacement, attack invalidation drain plus live boxes, and actual DamageDisplay clock all run from one source scene visit. This requires the constructed, focused room and genuine backend for remaining collision/link/camera/resource operations; it has no fixture callback bypass or synthetic readiness. A partial failed visit poisons the seam rather than retrying side effects or advancing a different clock. It is not yet a runnable build; no compilation or testing occurred.

The ordinary Spider-Man light path now resolves its actual ordered CharacterInfo AttackID list into the complete cooked AttackList rather than a pinned test attack. The current roster chooses the real actor; explicit finisher/rising fields are not silently appended. The opening Bug bridge gets its attack references and AI ranges directly from the typed actor catalog, not a byte offset supplied by a caller. MoveList/swap subtype tails and nonordinary attack families remain separate.

The original Xbox rendering substrate is source-only. It binds independent validated NV097 color and zeta targets, exact stock premultiplied blend factors and depth modes, point/clamp, and bounded inline SpriteBatch-order vertices. Using pbkit's standard extra buffers would switch color while sharing depth; a shadow pass would clear the remaining world depth, which does not match stock. The native substrate refuses missing program/texture/layout/coherency capabilities. Exact Simple alpha cutoff, indexed palette math and target-to-texture coherency still require real platform implementations. No GPU command was executed.

`stock_terrain_contacts` now follows the actual generated full map for RigidBody.PostTick and FindFloorHeight3D, including stock Inflate(-1,-1), optional integer rectangle center first, four corner order and strict > (ties retain the earlier full height record). It also translates native per-axis wall permission against the adjacent raw height cells and Tile.GetIntersectionDepth's actual directional overlap and flipped slope diagonal. These are prerequisites to the full swept DoPlayfieldCollision3D path; they do not silently use the old flat corridor or claim that unresolved wall/slope correction branches are already wired. Source only.

For the owned Stage01 tile-mask subset, `stock_stage01_terrain_sweep` translates the source swept-body pass over the full authored map: previous/intermediate displacement, fractional motion, X/Y/Z visitation, ordered per-scan footprint and edge samples, height and adjacent-tile gates, corrected slope depth, double adjustment on the original failed slope retry, real edge clamps, and genuine owner-position callback. Stage01 collision tile IDs are the verified zero-passive-speed subset with no pits; other IDs/effects/pit/network modes stay rejected rather than guessed. Run twice in CollisionManager's real phase order, not after actor PostTick. Both source terrain and pair wiring still require original body-cache and owner operations; this code has not been compiled or executed.

The Stage01 scene composition now calls that real terrain C in **both** native CollisionManager playfield passes and reads the full typed floor map in the later all-body PostTick. The active body cache and actual owner callbacks remain mandatory. No synthetic terrain callback is left enabled in this scoped scene composition. Dynamic pair solving, camera clamp configuration and hardware output are distinct unresolved backend areas, not implied by wall/terrain source coverage.

The source boot data reader consumes the real StageData rows and challenge subtypes, EngineSettings and MenuSettings in their authored order. Exact story stage name yields the associated illustration and room references, not a coded hero recommendation or direct-room fallback. Story's current GameInfo difficulty is independent of Arcade profile options and authored wave masks. The selected actual roster and native frontend/context transition remain explicit responsibilities of the caller.

NV2A shader admission remains fail-closed. A native byte alpha comparison is unable to preserve the authored Simple/Indexed cutoff for all sampled×tint alpha pairs, and ordinary dependent-stage coordinate routes don't provide the required indexed palette lookup. The source header separates exact reference math and potential P8 palette identity from unqualified GPU cutoff, color/depth, and target-texture behavior. The port does not enable an approximate native shader. Nothing was compiled or rendered.

Physical camera collision is now a separate source operation inside the native body scheduler, between displacement and the first terrain pass. GameCamera.GetScreenZone truncates X/Y and logical size divided by zoom; live BeatEmUpCamera restricts the bottom navigable extent and gates collisions by actual takeover and permit state. If the phase is disabled no individual body camera collision is cleared; if it runs each body clears its collision before checking bit 1024. Eligible bodies use actual optional owner CameraFollowPosition, previous floor and live offsets through the source clamp and final native body-position hook. This is neither the drawable viewport nor fixed camera bounds from old screenshots.

Native link source is separate from collision and render offset. RigidBody.TickLinks moves actual children forward by the parent's real previous displacement, then prunes reverse using the original inflated XY parent rectangle or network-link nullness. Native type-8 fall-through flag suppresses child motion and clears its link displacement through the real callback. The later linked-owner sync only applies to enabled linked bodies without playfield mask bit 1 and whose owner still has that body. Visual GameObject2d links instead add the actual active+dirty parent's changed child attachment to existing position once. No guessed link interpolation or repeated render-time offsets.

The optional CPU reference raster now accepts the same authorized queued quads, actual atlas/palette handles and authored target state. It provides a mathematical CPU reference for custom Simple/Indexed paths with viewport/scissor, cutoff before depth/color writes, stock LEQUAL and premultiplied blend. Strict qualification refuses to run without real backend sample-position, interpolation, point tie, shader-float and raster-operation providers; analytic reference output is not an exact stock proof or an Xbox performance claim. No pixels loaded and no render/build/test.

The Story startup join now consumes the real adopted seat/hero choices, resolves the exact authored stage and separate chapter illustration, and opens New York through the active Stage context's native LOAD step. The content parser covers the illustration's actual additional typed animation/fade/music actions. On illustration exit or genuine hold-to-skip, callbacks preserve the original completion and #20 sequence; no hardcoded cutscene duration, guessed hero, or direct in-room menu bypass. Real context manager/input/pool services must still be bound before use.

The normal scene now owns stock `CAPTURE_CACHE`/`TEST_PAIRS` passes, including ordered actual body invalidations, per-tile-mask bucket membership, and Y-before-X pair evaluation on shared native body/motion handles. Terrain, physical camera, pair and linked-child position writes mark the corresponding cached spatial quadrant dirty through the original Position setter semantics rather than using permanently fresh or stale broadphase coordinates. Player, Bug and normal Garbage_002 are not obstructing pair targets merely because their boxes touch; the engine uses directed masks and an authored solid playfield prop is distinct. The topology/body invalidation providers and true host controls remain necessary. No runtime exercises happened.

The concrete ordinary contact adapter now joins the live animation catalog and source depth geometry to the stock cached strike pass. It separates cached source attack rect and original DamageInfo handle from live Get3DAttackBoxDepth (including zero base range after interruption) and from the mandatory re-read of defender boxes on Apply. Its actual filter keeps shield/dodge sentinels and role masks distinct; a dodged contact invokes only native DodgeAttack, whereas normal ApplyAttack feeds the actual outcome to the attacker synchronously. Real per-class state/HP/FX callbacks remain required. The port does not infer a hit or reaction solely from a sprite overlap, and no build or run occurred.

The scene loop calls this contact adapter directly after stock body/cache work. Its attack-cache drain reads the real default or present frame-role masks and explicitly enqueues any actual main body (even disabled) through UpdateAttackCache's own Add route into the next physical invalidation set; it does not substitute the warning/disable-gated InvalidateRigidBody path or immediately re-run physics. Live owner/box/action selectors still come from the real scoped runtime.

Actual actor position publication now has a direct local base-chain C path: GameObject2d dirties only on world vector change and writes InitialPosition until initialized, AnimatedGameObject still updates the animator from the incoming position plus live AnimationOffset (Y minus Z), then Actor2d copies its committed position into the same RigidBody through the real quadrant-dirty setter. This avoids publishing corrected physics to the screen without updating the actor, or adding link/offset motion a second time during draw. Reset also keeps the animation coordinates and real body position consistent; derived virtual owner effects remain explicit.

Scoped owned Xbox resource metadata has a real limit: the original logical target is 480×270, and the solo path's six independent color/depth target pairs total 6,220,800 bytes before padding/reservations. The two full original primary damage-font pages are each 4096×4096 RGBA8, 64 MiB per uncompressed page; loading even one whole consumes the nominal console budget before any other data. The source residency manager stages distinct GPU roles, rejects aliasing while references are live, and waits for verified completion/scanout release before reuse. The original Windows XNB v5 Texture2D metadata decoder validates header and declared mip sizes without reading pixel samples; the separate body walk cannot claim payload validation from a prefix. Font demand needs actual authored glyph-window streaming or a qualified compact storage path, not wholesale upload or fallback art. No hardware allocation/test.

### Native actor lifecycle and authored Intro action bindings

The retail actor list now has explicit append/scene attach and both removal
paths, with the scene Tick/PostTick/FreezeFrame binding using one retained
ordered object list rather than the physical cache or GUID map for iteration.
Scheduled removal checks live MarkForRemove first, then pooled actor
inactivity and KeepFromPoolRemoval, and handles non-saveable cleanup only at
the source call that asks for it. Explicit removal finds the first retained
row by current ID before the native Active/Uninit and name-removal path.
Actor cleanup preserves base→derived ordering, synchronous virtual
Disposed, message/scene unlink, and late body invalidation/owner clearing.

The authored illustrated and in-room Intro inner C scheduler is now separate
from the outer Story/CutscenePlayer state. Live cast resolution uses the
first exact name in scene list order and actual PlayerInfo for PlayerCast.
It reads live anchors rather than embedded alternate actor positions; the
Beetle path is resolved to the real typed CurveObject and evaluated through
the same FNA curve logic. No camera and actor setter shortcut. Hardware and
audio service owners remain separate; no XBE or play test.

Receiver hit source wraps the actual cooked rule and current defender HP,
does not subtract twice, and preserves distinct Player/Bug/Breakable
dispatch. New damage presentation sources use the actual Paris glyph page
metadata and signed numeric layout. For the two used fonts, only 24,708
bytes of tight necessary glyph RGBA are needed, prior to pitch/halo; both
source pages are independently 64 MiB expanded. This is a metadata-derived
bounded resource plan, not proof of native texture behavior or memory fit.
