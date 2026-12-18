# Marvel delta on top of TMNT-RS-X

**Current scope:** the existing native TMNT-RS-X runtime owns shared Paris
systems. Port only behavior the Marvel executable adds or changes, or a
necessary format adapter for a proven difference. Do not build a second
engine or route by encounter name. Earlier experimental opening sources
remain evidence and recovery history, not inputs to this port's build.

Baseline: TMNT-RS-X main `f9c48820a0e655d14800647e3165ed97195a81b6`
(native `source/` tree `5a50e18ce84b49180dad8484f5853788dfe2e0a0`).
For each change, name the base owner and the specific divergent retail
condition. Content that differs only in authored values goes through the
existing data pipeline, not hardcoded C. Do not route raw numeric Marvel
message IDs over TMNT's symbolic event bus.

| System | Reuse | Marvel candidate or confirmed delta |
|---|---|---|
| Stage loader, contexts, and cutscenes | Native `source/scene.c`, `source/story.c`, `source/cutscene.c`; `tools/TMNTExtract` already reads raw-deflate .zpbn using the source game's managed serializers. | Compare schema fields and unsupported typed actions. A new scene or illustrated intro is not itself a different engine. Do not add a second stage/clock/cutscene scheduler. |
| Actor lifecycle, physics, messaging and spawning | Existing `source/scene.c`, `source/physics.c`, `source/enemy.c` and associated lifecycle. | Keep game-specific choices in small authored policy hooks. The previously reconstructed generic registry, actor pool and playfield are not port dependencies. |
| Waves | Existing `source/camblock.c` owns phase, queue, current camera, delays, retained blockers, and pooled duplicate groups. | Registered-wave activation, event order and reset/threshold/entry policies differ. Keep the same event bus and object ownership. |
| Combat and controls | Existing `source/character.c`, `source/combat.c`, `source/player.c` own shared timing, input and effects. | Marvel's multiple actual hero objects per seat, on-release swap, handoff and display ownership; narrow divergence in shared attack call order only if needed. |
| Renderer and platform | Existing native texture/cache/renderer and `source/tintedflash.c`. | Marvel death flash sequence policy. An FX sampling difference is a compatibility gap against native main, not yet proof it is Marvel-exclusive versus the original TMNT executable. |
| Profile and progression | Existing native file I/O, CRC/ownership patterns, SaveGuid, and pickup runtime. Do not reuse TMNT-specific persistent fields as Marvel data. | `marvel_delta_vault.c`: Marvel Cosmic Cube collection, rank currency and Vault unlock rules. Separate title data; no change to the TMNT TSAV layout. |

New product source stays explicitly allowlisted by future Marvel integration.
Nothing in this change activates a Marvel profile or modifies a TMNT target.
No test, build, replay, or proprietary material included.

The explicit-seed RNG core is another confirmed reuse point:
`source/random.c:randomSeed/randomU32/randomDouble` has the same
624-word state transition, tempering and 2^-32 unit draw as the recovered
Marvel Mersenne Twister. Reuse native Random storage and low-level draws.
Retain Marvel's original session seeding and when it draws; do not assume
TMNT's unseeded global fallback or special integer-range wrapper is
Marvel behavior. No PRNG duplicate is listed among the product units.

## Integration boundary

The [explicit source list](marvel-delta-sources.txt) identifies additive
Marvel units and deliberately omits prior opening experiments. It is not
connected to a default make target. The following are source interfaces,
not completed runtime features:

| Native owner | Additive Marvel behavior | Remaining native connection |
|---|---|---|
| Existing Player/Character, actor slots and scene message bus | Fixed hero binding, own/reserve swaps and energy, inline attack notification, team-special readiness and overlay | Attach real PlayerInfo/hero slot state to the same native Actor instances. Bind live focus, lifetime and typed local messages; no network transport is claimed. |
| Existing Character/RigidBody, authored settings and animator | Vertical flight and the WebSwing/WebPull entry/arc/contact policies | Connect actual controller and animator state hooks. The native body must support the true FallThru flag; the direct-attack boundary must surface the real result, not a Boolean surrogate. |
| Existing CamBlock and Enemy | Wave admission/order differences, true camera midpoint, typed spawn installation/operations | Bind to one current native state and real authored records; keep the existing actor snapshot and body clocks. |
| Existing Challenge/story/save services | Marvel event attribution, prerequisites, objective reward hooks, fixed hero XP and Vault | Supply actual title profile storage, stage identities, and published typed events. Do not snapshot the save before inline XP recipients finish. No TMNT save layout change. |
| Existing actor overlay, animation, texture and draw services | Team-special prompt, Arc rope endpoint and draw geometry, death flash policy | Bind actual resolved assets/native draw rank, death state, player focus and authored settings. No in-engine or hardware proof. |

Use one product selection boundary for the narrow hooks, not a branch per
encounter. A missing body/actor/data provider remains unsupported. Where
native TMNT still owns mechanics, the Marvel source carries the differing
decision or typed adapter, not the foreign implementation.

The candidate runtime units now reference only neutral Marvel records and
existing native TMNT headers, not the original Stage01 or managed cooked
readers. [Prep-only sources](marvel-delta-prep-sources.txt) project owned
data to the neutral records and retain atlas/animation provenance; they
are not part of the native runtime allowlist. The optional Scene
admission and DataSet identity patches remain unapplied under this folder.

The optional [Player Active adapter](marvel-native-player-active-integration.md)
keeps raw actor activity and physical collision in sync at the managed setter
boundary. The reserve’s [pool-retention adapter](marvel-native-player-pool-integration.md) still needs the real
PlayerInfo binding. [Live stage lifetime](marvel-native-stage-lifetime.md)
keeps exact stage/room identity through focus loss and switches before focus
gain, without reinitializing Challenge state. The Team Special overlay now
requires live pack provenance and verified clip ordinals, not a first-match
runtime name lookup. These are source seams, not enabled features.

The optional [Story ownership hook](marvel-native-story-owner-integration.md)
marks where the existing outer Story loop can borrow a verified persistent
roster without tying it to one stage. It does not create the roster or
establish parity for TMNT's stage-number, secrets, or world-map policies.
No stock Story source is changed on this branch.

The [global factory plan](marvel-global-player-factory-plan.md) places
Marvel's ordered CharacterManager readiness before title, not at Story or
room entry. It reuses native asset loading and provenance where verified,
but native per-stage Player assets and generic scene pool growth do not
constitute a detached global Player factory. No global pinning or fallback
factory is enabled.

The [optional Story launch commit](marvel-story-launch-commit.md) records
only what the real launch owner does: request each genuine profile's save,
select the authored stage and dispatch the original intro/context. It
does not establish readiness, persistence, or network support. The
[base reaction armor query](marvel-attack-effect-armor-seams.md) separates
live actor armor from current-attack protection and does not implement
grab, lethal cap or invincibility checks.

[Story Continue selection](marvel-story-continue-resolution.md) consumes
the saved key and the actual authored menu graph, not the native TMNT map's
stage number. It does not construct the map or grant launch permission.
The [Story writer boundary](marvel-story-save-lease-boundary.md) separates
the original request-to-save from the later eligible serialization, and
keeps the existing TMNT save file untouched.

The [native hit ownership map](marvel-native-damage-producer-map.md) follows
where the existing engine creates, copies, and reuses hits. A typed
attack-row reference is not enough to recover a live hit's current damage
type after a mutation. The narrow proposed adapter borrows that type for
the original synchronous Hurt call only; persistent hits and hit results
require their own proven ownership.

The [Story node materialization audit](marvel-story-map-node-materialization.md)
identifies the real authored control and StageData inputs needed by
Continue. The [typed melee scope decision](marvel-melee-damage-scope.md)
keeps generic collision out of the port: provide live typed data to
Marvel-specific readers such as Cosmic Hold instead of replacing the
shared hit path.

The [hero unlock rule](marvel-result-hero-unlock.md) is separate from
TMNT's generic unlock scanner. On a successful result, the original
callback updates each actual, unique registered profile before the later
progress and XP handlers. No unlocked character is shown or saved by
this rule itself.

The [profile hero rows](marvel-profile-hero-rows.md) keep the saved
catalog-aligned progression separate from each live participant's two
selected bodies. The native TMNT file backend can be reused where suitable;
its TSAV hero records are not equivalent. This adapter consumes decoded
logical rows, not a file or a replacement save format.

The [Vault portal and layout](marvel-vault-portal-binding.md) use the
actual Extras and Vault context ownership and the ordered typed catalog.
Menu controls and profile progress are not materialized by the layout.
[Enemy flight prep](marvel-enemy-flight-prep-binding.md) projects authored
fields through the existing bounded type reader, independently of any
selected Player or level name. No native actor activation is enabled.
