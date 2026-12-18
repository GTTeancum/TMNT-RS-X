# Arcade authority before native room reset: no enable

- The accepted managed `CharacterSelect.StartLevel` resolves actual typed
  StageData, copies Local into the existing singleton ActiveProfile, and for
  real Arcade calls `GameInfo.ResetArcade` (uninit the previous stage, seed
  continues, reset globally registered PlayerInfos), then requests
  `StageList.SwitchToStage(stage,true,false)`. That next owner updates the
  registered unique saves, assigns actual stage, and queues the context. This
  is not a synchronous room load and not authority to manufacture either
  roster or profile from the resulting stage. CharacterSelect/scene lifetime
  is independent: CustomGameConfig owns two profile objects and CopyFrom
  retains Active identity; PlayerManager owns live registration independently
  of any scene actor. Continue and room changes must not re-copy Local.
- Native main (main.c blobs fcf5b4a, game.c 8878547, scene.c 92adc0e)
  does not carry those owners: `play` passes selected anim folder/palette/
  difficulty and null GameStory; `gameRun` derives gStory locally. It populates
  actor-derived `sessionCharacterCount` only after `levelLoad` completed all
  room Reset/LoseFocus/RegainFocus work. Even subsequently this is neither a
  registration source nor a substitute for real PlayerManager.Players.Count.
- Once the accepted **product** stage dispatch really supplies the borrowed
  live authority, hand it down to the existing stage run, bind that same
  authority to every successfully initialized room **after** `sceneInit`
  zeroes it and **before** `levelLoad`. Preserve normal `gRoomsLoaded`
  cleanup accounting: validate the product entry before starting room
  construction; a partial load failure must not leave an initialized room
  outside `freeRooms`. Use a fresh live read when a source hook samples; room
  switches/reset/regain do not take snapshots, publish the mode, copy the
  profile, or rebuild registration. The product owner outlives the last
  room teardown, including failures and replay/continue of a stage; reacquire
  per stage dispatch if ownership changes.
- No actual product stage dispatch with all those authorities exists on main.
  Do not enable the leaf through native gStory, a title save, selected flags,
  or the scene seat/body compatibility view. This adds no second carrier,
  callbacks, stock edits, execution, exports, tests or build.
