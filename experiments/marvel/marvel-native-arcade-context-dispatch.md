# Arcade typed transition consumers on the existing native fade

The [Arcade end-stage policy](marvel-native-arcade-end-stage.md) has exact
source decisions, not an enabled destination. The native/context clocks,
audio and render services can be reused. Neither the native numeric
stage router nor its complete credits/ending front end is a Marvel
provider.

| Existing native cut | Reuse and limit |
| --- | --- |
| `game.c:stageSwitchToContext` 2949 + `stageContextTick` 2970 | Existing 1-second black fade/audio request matches the admitted product common tail and real StageList request (black, add=false, fadeOutMusic=true). Arm it **only** when the typed owner actually requests a transition. Leave the active context intact until the fade reports switched. In particular an actual null StageList target has no fade. The legacy unconditional post-credit state5→6 must not also arm it for a product route. |
| `game.c:tickLevelEnd` states 6/8/9; `frontendGameSwitched` / `frontendTakeSwitch` / `frontendFinishSwitch` | Existing faded-out stage loop can hand one final black update and deferred audio tick to the actual destination after it initializes. Carry the already selected typed destination in the real product context owner from request through that handoff. Consume it once; a pending black frame is not itself a destination. Keep stage/camera teardown and the existing black/audio order. Do not reuse `readStageEnd`, `nextEnding`, or the 7/10/11/16 choice expression for product dispatch: those flatten stages.txt to one numeric successor and may add character-specific endings or TMNT PizzaParty. |
| `game.c:needLoad` / `levelLoad` | Use the verified native resource associated with the committed typed StageData and its exact ordered room paths; do not form Stage_NN, take a loose native substring match or fallback to index zero/fallback settings-only room. Existing load/fail/teardown machinery stays the owner. Borrowed stage/config/registration lease is available after sceneInit and before room resets; no actor count proxy. |
| `ending.c:endingCreate` and existing cutscene advance | Optional reuse only after exact product ending identity is mapped to a compatible prepared timeline. Native endingCreate makes cutscene/<name>.txt and cannot read arbitrary authored ending ID. Missing mapped content is not absent/empty GeneralEnding and does not dispatch invented Credits. The actual CutsceneContext retains its next context, cinematic completion publication, and its own fadeOutMusicEnd flag on its exit; do not assume the second fade's music flag from the first fade. |
| `game.c:playCredits` and `frontend.c:frontendRun` | Existing credit render/fade helpers and character-select entry phase can be reused as primitives. The whole legacy credits loop uses native Credits.txt, 2-second stop timer, and state11 sends the application to title. The existing frontend `characterSelect` re-entry flag leads to the old native one-hero menu; it proves the handoff phase, not a typed Marvel CharacterSelect provider. Never substitute that flag alone, title, old Story world map or TMNT character list for actual product context. |

## Credits return is not the legacy title return

Owned `CreditsMenu.Reset` resets the actual authored display, sets
MultiDash visibility from genuine InGame, stores a 1-second terminal
timer and starts its own authored music. The real visible/always-render
hold-to-skip control is host-gated and the existing tick owns the
scroll/stop/skip decision. Once admitted, stock host GoNext requests its
own 1-second black fade (false,true). With live InGame and actual Arcade
it returns to **CharacterSelect**, not title, not MissionSelect and
not a new stage. A non-game view instead selects configured main menu
and sets MainMenuSaveState 5; out-of-scope in-game Story returns
MissionSelect. Carry registered profiles and live context ownership
through the handoff, not a promise to keep old lives or credits:
the actual CharacterSelect.Init, if reached, calls ResetArcade in its own
order, and CharacterSelect.Reset owns its actual stage/save/modifier
setup. Do not pre-reset from credits, re-register participants, or
reuse legacy playCredits' direct toTitle assignment.

## When the stage provider is genuine

`Paris.StartInit` loads Stages\\StageData via real ContentManager (the
StageList singleton also ensures Load when absent). StageList.Setup
removes IsDebugOnly rows before exposing the runtime catalog; that
property is actual Name.StartsWith("Test") from the title, not an extra
serialized flag. It initializes **all** surviving typed rows in list
order, then sets up **all** surviving rows in list order. Init rebuilds
NextStageIDs and prerequisites from authored text using comma split
without trimming/drop-empty; an absent or empty string builds a real
empty list. Respect the runtime's exact type/string operations, not a
build-specific debug filter or silently parsed numbers.

Successor StageID resolution is particularly distinct from the direct
name finder used by some menus. For nonempty StageID, when its index
cache is -1 it resolves first exact StageData.Name to that row's
**authored Index**; then resolves the first runtime row matching the
cached Index. An index can alias a different earlier row; do not reduce
this to a direct name return, catalog ordinal, asset-path suffix, or
guess at missing IDs. Empty ID returns null before index lookup;
the actual result of the second lookup decides resolved-null. The
existing private cooked reader understands the whole typed stream and
can stage the fields, but its exact-name-only find is deliberately not
this live filter/init/setup/cache or an installed CurrentStageData.

A concrete provider must carry that initialized live catalog and one
real committed StageData identity, with exact native scene/resource
association, typed registered profile owner and existing save/teardown
callbacks. Keep it live across normal context handoff, detach old room
bindings before free, and apply it before room reset at the actual new
stage. Two-choice MissionSelect still requires the real ordered Arcade
panels, registered-vote owner and Ready/Launch; no second chooser or
native world map shortcut. Current native main supplies neither the
product lease nor these actual consumers.

Source checked against native main game.c 8878547, frontend.c 7d88ca9,
ending.c 0d4b4b1 and credits.c fb83186, and the owned managed methods.
No native edits, builds, tests, playback or exports.
