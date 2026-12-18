# New York mission: integration trace

Scope: static inspection of the owned Windows retail build, version 1.0.0.12208. The record counts below describe this build, not a universal game rule. No executable, extracted game data, or disassembly is included here.

## Route and encounters

- The authored campaign routes Prologue to Stage01 (New York), then offers Stage02 and Stage03. Stage01 itself has no prerequisite entry. Both successors require Stage01. Preserve that distinction instead of modeling a linear level index.
- The wave data has a difficulty mask, next-wave delay, enemy threshold, group reference and start-active flag. Of the 175 records decoded in this scene, 109 apply to all tiers, 52 to the higher two tiers, 12 to the one-player tier and 2 to the highest tier only (classified by mask). Mask eligibility is not the whole rule: start-active waves can bypass it, while a disabled wave is excluded.
- The boss camera block, intro, boss actor and introductory cleanup are linked by authored object references. Beetle also has separate reinforcement groups of two, four and six flying melee enemies. Do not treat these as the camera block's own waves.
- Beetle's electro-beam behavior includes an airborne, untargetable entry, its own timer-driven reroute, and recovery. The boss also specializes a ranged multishot. A generic shoot-and-die actor would not match this mission.

## Completion and save boundaries

1. Beetle is a terminal boss, not a midboss. A defeat enters the death sequence before the outro state. The outro gate waits for an optional in-world cutscene; the authority emits the mission-clear result once. New York has no Beetle outro object and carries a distinct post-credits scene reference.
2. The result message packages the run. On the Story mission-clear path, the receiving HUD updates unlocks and requests saves for unique players if stage time is positive. This call site passes zero to the stage-progress score field; do not substitute the results-screen score without verifying a separate write path.
3. New York starts its configured two-second delay at the mission-clear handoff, not at the KO. After the results panel leaves the screen, a separate post-results cutscene plays. The host waits for that scene to finish or become inactive, requests the last-stage save writes, and returns to Mission Select with a configured one-second black transition. These are separate configured timers, not a measured KO-to-menu time.
4. The first runtime proof should capture the last regular wave, boss intro, defeat, a single completion event, result/save handoff, and a cold reload showing both successors unlocked. Validate solo first, then compare the wave and reinforcement sets at other player counts.

Still open: live behavior, measured post-results presentation timing, full Beetle attack selection and input-level combat parity. Nothing in this note is proof of a working Xbox mission.
