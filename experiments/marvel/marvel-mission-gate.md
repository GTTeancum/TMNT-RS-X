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

The catalog attachment in `marvel_mission_catalog_gate.c` reads the
authored comma-separated StagePrerequisites field unchanged. The source
`StageData.GetListStages` preserves token order, whitespace and empty
entries; empty StageIDs do not resolve. `StageID.GetStage` otherwise
resolves the **first exact Name to its authored Index**, then the first
record with that Index; it never interprets the index as a dense offset.
The adaptor expects the identical immutable list after source
`StageList.Setup` debug removal and uses the existing native stage objects
and save owner. No separate mission loader or hand-authored campaign graph.
