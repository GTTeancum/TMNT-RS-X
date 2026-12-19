# Status admission and room packaging: native integration boundaries

Static findings only. No build, test, asset export, or runtime hookup.

## Status admission and lifetime

Marvel rejects status addition while the owner is in the KO state unless it is exiting that state. During the exit, a dead owner still rejects additions other than Burning. Outside the KO state this entry point does not check death. Existing entries are matched by status type in forward list order. Refresh updates the same object and does not call the start hook again.

| Existing duration | Incoming duration | Result |
| --- | --- | --- |
| Present | Present | Managed single-precision maximum, existing value first |
| Present | Absent | Clear duration |
| Absent | Present | Set incoming duration |
| Absent | Absent | Leave unchanged |

Absent and zero are distinct. A native implementation must account for the managed maximum's floating-point edge cases; do not substitute C fmaxf without checking the semantics. For a new status, initialize it and insert it before the virtual start hook. The hook executes inline and can start a clip whose frame events also dispatch inline. The animation argument controlling frame retention is not a nonloop flag. HealthRegen does not start a special visual in this hook; pulse presentation is separate. No concrete recursive status mutation from an authored start event was established. Reuse native Character ownership and the established update path, with stable status identity across callbacks; do not attach another clock.

## One package owner for both room outputs

The existing native `tools/build_romfs.py` driver already coordinates gameplay export and both writers. Use that owner for a future opt-in paired package rather than inferring identity inside the loader. Carry the real accepted StageData key and ordered room ordinal through gameplay and art export. Both projections must name the actual source room. The art writer's output name and the gameplay writer's room paths are not independent proof.

Require the complete planned room set and all referenced outputs before issuing an artifact pairing. A pack may complete with missing art input or write a stage before dependencies; neither edge is package completion. Preserve repeated room keys by ordinal and reject ambiguous output-key collisions. There is still no verified Marvel projection pair consumed by these native writers, so no loader attachment follows from this audit.
