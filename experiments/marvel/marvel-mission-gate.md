# Marvel mission availability policy

TMNT main f9c48820's `source/worldmap.c:canUnlock` applies native
directional map-link policies. The existing `source/story.c` dispatches
the selected stage and still owns its native save and run/retry flow.
Marvel's mission menu is not gated by a simulated TMNT map drive.

Marvel `Game.exe`, `SaveGame.IsStageUnlocked`: check the actual unlock
cheat; otherwise walk authored StageData.PreRequisitesStageIDs in order.
An unresolved StageID is ignored by the source. A resolved prerequisite
must itself be eligible before its completion is read, and must have been
completed. No requirement is inferred from stage index, display name,
position or a known campaign route. Malformed cycles/insufficient scratch
are unsupported, not considered unlocked. Source `IsStageCompleted`
treats exact "All" as every non-debug authored stage, using the authored
stage Name on that branch; ordinary per-ID completion requires count >0.

The existing native stage picker and profile store can supply the actual
catalog IDs and completion counts. This source adds only the decision
policy, not a replacement UI, story loop, map implementation or save
format. No execution or build.
