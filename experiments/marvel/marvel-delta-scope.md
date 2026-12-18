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
