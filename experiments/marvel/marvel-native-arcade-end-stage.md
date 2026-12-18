# Arcade success: typed stage continuation after the actual result

`marvel_arcade_end_stage.[ch]` owns only the Arcade branch of
GameInfo.OnEndStage. Locally this originates at MainHUD.StatePostCreditCutscene,
not initial KO/clear or result publication. The real state ticks EndResultHUD
and returns while its screen is visible. It resolves the authored
CutscenePlayer and, if not yet started and present, activates and returns.
When absent, finished or inactive, only the host's not-yet-sent edge issues
the original context request, calls OnEndStage, then sets the sent latch.
The source has a separate context receive route; this leaf supplies no
transport, timer, scheduler or new success/host decision.

| Real content state | Arcade OnEndStage route |
| --- | --- |
| No CurrentStageData | Common CharacterSelect tail. |
| Current IsLastLevel | Final precedence regardless of successors. Set CreditsMenu.InGame=true. With genuine nonempty GeneralEnding, write the one actual cutscene and its next context from a fresh IsLastLevel read (normally CreditsMenu), then dispatch CutsceneContext. With absent ending keep CharacterSelect; no fabricated Credits transition. |
| Nonfinal null/empty actual NextStageIDs | Common CharacterSelect tail. Neither nonfinal ending nor saved progress is a fallback. |
| Nonfinal exactly one typed StageID | Actual StageID.GetStage (existing cached typed StageList lookup), then SwitchToStage(resolved,false,false), then immediate return. An actual null resolution reaches StageList's no-op and still early-returns. Missing provider is not resolved null. |
| Nonfinal count >1 | Dispatch actual MissionSelect's Arcade chooser. Do not auto-select. |

The common tail updates existing StoryProgressionAchievementInfo then
StageChallengesAchievement, then requests the 1-second black fade
(add=false, fadeOutMusic=true). The names are not permission for a Story
completion write. The singleton path omits this tail entirely. For that
path, actual StageList.SwitchToStage writes LastStagePlayed through the
genuine unique registered PlayerSave owners in their enumeration order,
sets SaveDisabled=false and RequestSave=true, sets CurrentStageData through
the real teardown setter, then requests the existing stage context.
False,false means no intro request and no registered ResetArcade/full
refill; there is no fresh credit seed. The upstream actual result publisher/
receivers retain completion count, XP, score and result state. Neither
entering the vote menu nor this leaf awards or re-emits the result.

**Dispatch is >1; the chooser is not N-way.** MissionSelect.Reset Arcade
branch asserts exactly two successors, initializes vote slots to 255 and
binds/resets its two actual ArcadeVotePanels in ordered typed StageID order.
Do not advertise 3+ UI support or fabricate a candidate. The original vote
owner uses real registered PlayerIDs and admitted local input, distinguishes
cursor from committed vote, and counts actual committed choices at
StateVoteEnded; tie honors the host's committed vote (first if absent).
It sets the current StageData from the actual winning panel, then after
both panels report Ready the host Launch/StartStage calls actual
SwitchToStage(current,false,false). Leave vote, controls and context
transport under those owners; no new Story map choice or numeric fallback.

**Native insertion.** Current main game.c (8878547) already owns success
continuation in `tickLevelEnd` and the `hudState==10` branch (~6071–6089).
That branch carries native solo score/lives and formats Stage_%02d from
gNextStage. Keep it unchanged for TMNT. For an opted-in Marvel run use the
true admitted post-credit result edge and typed route instead of that
numeric/native decision, reusing actual transition/load underneath.
Current native main does not supply the ordered typed owners, Arcade
two-panel vote, registered profiles, real post-credit/result witness or
session needed to enable this. Do not substitute a hero count, legacy
save markers or a TMNT stage index.

Not linked to the native build. No builds, tests, export or media.

See the [native context handoff](marvel-native-arcade-context-dispatch.md) for the actual stage catalog, fade and credits ownership.
