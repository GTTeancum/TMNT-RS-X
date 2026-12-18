# Arcade Freeplay is a virtual continue count, not a reset

Game.exe GameInfo ctor initializes actual raw _arcadeContinuesLeft=1. GameInfo.get_ArcadeContinuesLeft checks CustomGameConfig.IsActive(Freeplay=1); actual Arcade plus positive ActiveProfile value returns literal 99, other modes/settings return the raw backing. set_ArcadeContinuesLeft performs the same gate and **ignores** writes when active rather than storing 99, 98, negative, or authored reset value. Outside the gate it writes the requested signed Int32 unmodified. Turning Freeplay off reveals the unchanged previous raw value; this is not a zero/reset/default count. No transport, persistence, timer or backup-credit stock change.

Actual existing ownership:
- GameInfo.ResetArcade invokes the setter with the real authored starting continue count; Freeplay suppresses the entire write, including this reset seed. Fresh Freeplay can retain ctor raw 1. Don't initialize the retained slot with apparent 99 just because a UI/continue read returned it.
- EndResultHUD.DoContinueAction selection 0 reads effective count, requests minus one through setter, then uses existing current-stage switch with playIntro/resetArcade true. In-stage CharacterSelectionPanel.UseContinue does its authority/host-only decrement through that same getter/setter before score transfer and clearing selected hero handles; source keeps ordinary use/score/room effects while credits remain 99. Player.IncreaseArcadeContinues with authority likewise requests plus one through setter and re-reads effective count. No invented extra-lives grant or skipped continue logic.
- The authoritative HUD and panel gates/credits text read effective value. Source's actual in-stage continue panel still runs its own countdown and controller/nodes, even in Freeplay; do not remove countdown or portray a separate Infinite UI. Lifetime is real Arcade GameInfo session, not per actor, seat, stage or SaveGame. Read local eligibility from actual effective mode and ActiveProfile at each property use, not stale LocalProfile/display state.

Current native main source/game.c gContinuesLeft is a raw -1 pre-load sentinel initialized later from authored stage settings, and carried by its native session. source/frontend.c frontendGameOver currently receives an int pointer, gates and formats it directly, and decrements through that pointer. Useful shared continuation/fade/loader machinery stays in place; a future optional real Marvel owner should route those real read/write edges and authored reset/earn edges through this exact policy on its own retained backing, without treating the native sentinel as Marvel ctor state or adding early reset clamping. No actual typed Arcade session exists to bind this today. Default TMNT owner untouched, no new UI, mode, network or save code.

Neutral staged marvel_arcade_freeplay_continues.[ch] implements only effective read/retained write policy; it neither spends a credit nor invokes a stage.

No tests, builds, exports, playback or push.

The [group Game Over admission](marvel-native-arcade-gameover-admission.md)
is a separate consumer of the true registered participants, live panels,
and scene spawn result. The continue count alone does not decide it.
