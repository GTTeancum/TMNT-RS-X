# Group Game Over: the real panel and spawn-latch ingress

Existing Arcade credit/read/write/commit stays with the real
[Freeplay continue owner](marvel-arcade-freeplay-continues.md). This is the
distinct admission to the global terminal result, not a replacement continue
FSM or a new timer. It describes what a future opt-in Marvel run needs;
the current TMNT solo/legacy behavior is not being called a bug or changed.

## Exact title ownership

MainHUD.Tick runs CharacterSelectionContainer.Tick first, then shared GameHUD
and dialog/audio, before ShouldGameOver. Admission short-circuits if its own
_calledGameOver is already set, this is not actual host, or the **global
PlayerManager.Players.Count is zero**. It then checks every authored current
panel in array order, short-circuiting on the first failing
DoPanelGameOverCheck. There is no same-call mode or actor HP/lives fallback.
Do not replace the callback with the similarly named IsGameOverOrInContinue.
CharacterSelectionPanel.AddStates supplies these real states:

| Actual live panel condition | Counts as clear for global terminal admission |
| --- | --- |
| Off (IsValidPlayerForMode actually false; current implementation checks PlayerInfo non-null) | Yes, before inspecting state |
| WaitForPlayerSpawn (2), Ready (3), WaitForContinueApproval (6) | No |
| SelectCharacter (1) | Only if _usedContinue is false, **global registered count > 1**, and actual active scene exists with AttemptedToSpawnPlayer set |
| Continue (5) | No, even if displayed credits are zero; its own Tick owns transition |
| GameOver (4), ContinueIgnored (7), other remaining states | Yes; source reads and discards IsContinueIgnored on the other-state branch |

UseContinue already owns its post-debit transfer/removal/selection path:
it records the score, clears the original score and both selected IDs, removes
the scene pair without unregistering the participant, marks selection dirty
and sets _usedContinue before entering SelectCharacter. Do not clear
_usedContinue to pass admission or use visibility/missing actor as Off.

On admission MainHUD sets the existing delay to 2, then the called latch,
then DismissRemainingContinueHuds (visits all panels in order; DismissContinue
changes to 7 only if not already 7). It subtracts the *same HUD tick's dt*
if the real remaining delay is positive, including the admission tick. Once
the new value is ordered <=0, invokes virtual OnGameOver; in GameInfo that
publishes the original typed failed-stage result. No readiness recheck,
separate render clock, extra native hudState==0 result gate, or direct
GameOverMenu fade at this product point. Scene's normal freeze/pause/tick
ownership remains upstream; never execute this in a second loop.

## Native insertion and the required live provider

1. `source/scene.c:spawnPlayers` after the real optional product spawn loop,
   before CleanupRemovedPlayers, is the missing **writer** of the actual
   per-scene attempt latch. Original Scene2d.SpawnPlayers visits global
   participants and ORs successful SpawnPlayer; then sets (does not clear)
   _attemptedToSpawnPlayersOnce only when the scene is initialized **and**
   spawner enabled **and** (at least one real success **or** this scene's
   participant-key dictionary is nonempty). Nonempty is pre-cleanup; it is
   not an active-body count, representative count or late post-cleanup view.
   Original Scene2d.Reset clears the latch. The native current writer at
   scene.c:243–244 simply sets it when spawnerEnabled. Do not read that
   unqualified native value on a product panel. The exact opted-in writer
   can share the same field and lifecycle once given verified product
   scene initialization, spawn result and registered scene key view. Leave
   existing TMNT branch unchanged.
2. `source/game.c:6225–6240` is the existing terminal-owner family:
   called-latch, delay and admitted nonfrozen stage update already exist.
   A product branch at the authoritative MainHUD phase would consume the
   original live panel predicates above, dismiss panels once and reuse the
   existing timer fields/update; at expiry call the existing product result
   bridge instead of the old direct fade. Do not run both native solo HP/
   lives admission and product panel admission or both terminal dispatches.
   Native frontend's join/character/palette/ready states and native HUD
   combat actor lists do not supply these actual continue panel states.
3. No enable on main: actual product panels + global registered list read,
   true stage spawner and pre-cleanup scene keys, and actual result delivery
   must be bound. Do not emulate that with synthetic panels, playerCount,
   registered count == spawner count, or native attempted-latch presets.

Source-only; no builds, tests, export, game execution, patch application or push.

[Continue and respawn edges](marvel-arcade-continue-respawn-edges.md)
separate ordinary reserve takeover, paid in-place reselection and
same-stage restart, and trace the shared earned-credit producer.
