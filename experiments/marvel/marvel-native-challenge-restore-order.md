# Exact Story restore ordering; smallest native seam

Static comparison against the owned Game/ParisEngine methods and native TMNT shared `source/game.c`. The verified seam orders the **objective reset/restore within the existing stage load**, not a claim that every managed Stage.Reset side effect is already ported.

## Owned source boundary

1. `StageList.SwitchToStage` commits actual `CurrentStageData` before optional illustrated intro/Stage context. `Stage.Init` takes that typed data, creates/registers each Scene and exact StageRoom path, invokes room Init and loses focus. `GameStageData.Init` is a separate data-lifetime path: initializes each authored objective's ordinal and may check already-saved/cube there if CurrentStageData and a typed local-host save are available. Do not fold that into reset or invoke it twice.
2. `Stage.Reset` calls `Context.Reset`, then virtual `GameInfoBase.OnBeforeResetStage` (0x0012–0x0017). Only **after** that callback does it clear the pending room/entrance/fade delay/exit fields (0x001c–0x0042), switch through and Reset/LoseFocus each actual room (0x006c–0x008c), then regain room zero (0x00b7). No current room, artwork, visible hero or UI callback authorizes the save lookup.
3. Derived `GameInfo.OnBeforeResetStage` calls the base at 0x0115. Base resets TimeInStage and invokes all registered PlayerInfo.StartLevel; the real GamePlayerInfo override resets hero and per-level bookkeeping. The derived method then clears aggregate enemies-defeated / level-result (0x011b–0x0123), and only with selected GameStageData and Story performs all authored virtual Challenge Reset (0x0134). It then finds the **first registered IsLocalPlayer** (`PlayerManager.get_LocalHostPlayer`), requires that player's typed SaveGame if present, and looks up each authored GUID in order within current stage name (0x0158–0x016f). Saved completion directly restores terminal/remaining, then calls the existing cube provider; no normal completion event. Absence of a real host/save skips only the saved loop; unavailable provenance is not evidence of absence. Do not equate the local host with first runtime `Scene.players` element or the primary spawned hero.
4. Normal message routing is independent of that restore: `Stage.ProcessMessage` first sends to StageData (0x0026), then the active Scene (0x003a), then applies RoomExit state. `GameStageData.ProcessMessage` forwards authored objective rows in order after its base. `ChallengeInfo.ShouldProcessMessage` checks **only** Story and not completed/not failed: neither Ready nor Started is an ordinary event-processing guard. Ready is used separately by terminal reward effects. This static audit does not establish whether any qualifying receiver event is emitted/delivered in native loader reset/focus callbacks; do not assume none, pretend early stages are ready, or globally gate counters until title/HUD as a substitute for matching the real event order.

## Proposed opt-in native control seam, not applied

`game.c:1579–1589` gives the smallest source-backed position: after all first-pass native room Reset/LoseFocus (the load/Init counterpart), **once immediately before pass 1**, where pass 1 is the existing second, Stage.Reset-like room loop. Do not insert once per room, inside Scene reset, after room-zero regain, at the later `challengesStart`/HUD publication (5657+), or after first scene tick. A single optional per-call hook, not a global hook, is sufficient to insert this relative boundary:

```c
/* Inside the current ordinary-stage arm only; pass number unchanged. */
for (int pass = 0; pass < 2; ++pass) {
    if (pass == 1 && before_stage_reset &&
        !before_stage_reset(owner_context, /* actual bound Stage and native owner */)) {
        /* Return through existing level-load failure handling, without publishing. */
        return false;
    }
    for (int rm = 0; rm < L->roomCount; ++rm) {
        sceneReset(&scenes[rm]);
        sceneLoseFocus(&scenes[rm]);
    }
}
/* Existing last LoseFocus, room-zero RegainFocus and all later phases stay. */
```

Keep the shared native `levelLoad` callers default-null (including the separate Tutorial caller at game.c:6802 and Survival in game_survival.inl:459). An optional product entry would pass only prevalidated real Story selection/resources, stable actual owner, and knowledge of the preexisting registered local profile and base stage-bookkeeping phase; no `#ifdef` that changes default ordering, no extra scene reset, no new loader. Use existing failure reason/cleanup so the half-bound owner is never published or left stale. Do not read asset files at this seam; the exact stage/resources were already selected and verified. No duplicate legacy `challengesStart` saved loop for the selected product.

**Current compatibility gap:** native `stageRoomsReset` happens earlier in game.c:5577, and native `playerInit` and legacy Story owner construction occur later (5588/5658+). A real player-profile owner can be known before spawning in the original, but the native Marvel connector isn't present yet. Do not move or repeat native phase work until its actual owner exists, and do not mark the example enabled. Exact product StageData identity, valid Challenge slots, true profile/cube bindings, the base Story per-level phase, and routing of real qualifying reset/focus-time events remain separate prerequisites. Later publication is suitable for tooling to observe the owner but is not parity for the source restore boundary. Raw readers stay prep-side. No native source edits, builds, tests, runs, or pushes.
