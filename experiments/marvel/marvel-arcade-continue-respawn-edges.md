# Arcade credit, local continuation, and respawn edges

[Freeplay](marvel-arcade-freeplay-continues.md) still owns the virtual count
access. The one GameInfo session counter is not lives, not a per-player
field, and not a spawn permission. One real cap/threshold splice and three
distinct existing state owners are relevant.

## Earn exactly one credit at the existing score write

Game.exe `Player.set_Score` first requires this actor's actual CurrentSave,
then reads its retained GamePlayerInfo's **old stored** score. It writes the
new score clamped to [0,999999] through that seat's score setter. Only for
actual Arcade does it then compare truncation-toward-zero of two float32
quotients: old stored score divided by authored ArcadeScoreForContinue,
and the **original raw proposed value** divided by a second read of the
same authored setting. Do not re-read or use the clamped new score in
that second quotient. Strict increase calls IncreaseArcadeContinues **once**,
regardless of how many buckets were crossed. Equal/decreased bucket does
nothing; no loop, proportional award, hardcoded interval or synthesized
achievement. Restrict a native ingress to verified representable arithmetic
with the real authored denominator; out-of-scope malformed data is not
evidence for a native zero-denominator fallback.

IncreaseArcadeContinues separately checks actual actor HasAuthority; then
reads, adds 1, writes and re-reads through the same GameInfo accessors (the
Freeplay path therefore sends its actual visible count even though the
hidden count did not change). It emits the original count publication, same
sender and typed absolute value. The GameInfo receiver only assigns the
incoming absolute count via that same setter when different from currently
visible, never awards again or spawns a player. Do not introduce a second
counter or turn a notification into a delta. No connected transport
implementation is proposed here.

`source/player.c:playerIncrementScore` (~9541, native main blob 3346e69) is
the shared score update family. Its legacy branch computes similar old/raw
buckets to award a native per-Player life capped at 99 and a one-up HUD timer.
Opted-in Marvel must use the existing scoring ingress only with the real
typed seat/save and locally owned product session bound. Preserve raw
argument and prior seat value, and bypass only the legacy life/one-up reward
inside this branch. Do not repurpose lifeCount or NinjaPower, bypass the
actual score setter, publish from generic enemy count, or award on direct
reset writes to GamePlayerInfo.Score. The default native branch is unchanged.

`marvel_arcade_score_credit.[ch]` implements only that opted-in score path.
It materializes the single-precision conversion and division before
bounded signed truncate, retaining one authored divisor read per quotient.
Zero divisor or unsupported quotient conversion returns unavailable
without pretending an earned credit; score was already written in the
original order. The live GameInfo accessor and existing semantic sender
are callbacks, not another counter/receive path. Do not compile this
arithmetic with assumptions that discard proper float comparisons.
There is no encoding of the retail message ID and no transport added.

## Outcome owners (not interchangeable)

| Source landing point | Exact consequence |
| --- | --- |
| `Player.StateKO` authoritative completion after real timer, once per entry | Compute next fixed hero index from CurrentHeroIndex and Heroes.Count, resolve real SecondaryPlayer; if that body exists and is not IsDead, invoke its genuine TakeOverDeadPlayer then SwitchHero reason7 (no player creation, counter read or charge). A living reserve prevents the actual `GamePlayerInfo.FullyDead` predicate (all retained HeroInfo rows checked for HP>0, not a filtered set of active/visible bodies). The actor can also return to its normal successor if its own HP was restored before completing KO; that is not a Continue. |
| `CharacterSelectionPanel.StateReady`, live HUD mode, FullyDead after existing panel guards | Arcade reads the live shared credit: positive -> Continue; otherwise -> GameOver. Story has its separate state. StateContinue owns its literal 10-second prompt, actual accepted local input and expiry. At its Tick terminal, timer <= 0 or **count == 0** transitions to GameOver using that owner's existing clock; input admission separately requires count >0. A result/transport notification alone never respawns anybody. |
| `CharacterSelectionPanel.UseContinue`, admitted in-place | Existing authority spends against the shared accessor and publishes its re-read. Preserve the panel score-transfer write and clear real seat score. Remove the **scene** pair through existing actor/seat cleanup, not the global PlayerInfo registration; then set both selected character properties to literal 255, set selection dirty and usedContinue, enter SelectCharacter. Do not equate 255 with the other duplicate-picker Int32.MaxValue path. No raw HP refill, call to the new-stage ResetArcade, or spawn here. |
| Existing accepted reselection and spawner following in-place Continue | Real SelectCharacter writes the chosen fixed HeroInfo.CharacterIndex. When that index resolves to an actual authored character, the indexed setter sets its MaximumAmmo from that data and HP to its actual MaxHP. Final partner confirmation calls the seat's existing StartGame if not started, otherwise StartLevel, then HUD mode enters WaitForPlayerSpawn. Reuse fixed roster and genuine paired scene factory. IsReadyForSpawning counts genuine SlotUsed (typed catalog range) with valid nonnegative palette versus real HeroLimit; no positive-HP guard in that predicate. GetActorTemplate first checks this ready state. Only the actual enabled scene spawner, participant key absence, source spawner/join gates and real template/factory produce the typed PlayerSpawned message. WaitForPlayerSpawn polls the actual registered participant/readiness and scene HasPlayer before Ready, whose entry clears usedContinue; the message is not itself the Ready transition. |
| `EndResultHUD.Start/DoContinueAction`, failed Arcade result | Existing terminal tail offers Continue only for a genuine non-clear result, actual Arcade and live credit >0. Once that action 0 is admitted, it reads/debits shared count then calls SwitchToStage with same real CurrentStageData and (true,true). For nonnull stage the StageList owner calls registered participants' virtual ResetArcade in order before updating the genuine unique saves/last-played markers and dispatching the stage/intro context. Does not re-run the global fresh-session reset and seed away the debit; neither pair is respawned directly by the result UI. |

Current native `game.c:gameSpawnPlayer` is a legacy single global-body
admission, not the in-place continuation factory. Native game-over restart
carries legacy score/lives into a stage load (game.c ~6058), and is not
evidence for product reselection state, profile restore, or two-body spawn.
Future product integration reuses real score, scene lifecycle, stage
transition and timing services at those edges, and requires truthful
providers from the [Arcade session boundary](marvel-native-arcade-session-bind.md)
and [group terminal gate](marvel-native-arcade-gameover-admission.md).
No native/default change, new FSM, test/build/export, or push.
