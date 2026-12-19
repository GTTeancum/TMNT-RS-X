# Player status ownership and update permission

Static evidence, not an enabled native adapter.

- **Per Character, not per player seat.** A materialized Character owns its own list. Current hero selection is not a status-row update gate. An outgoing but still active Player can reach the ordinary Character update. Once the actor actually becomes inactive, scene dispatch excludes it; disabling an animation is not equivalent.
- **Player's own current Cutscene state blocks the whole row tick.** Check this live at the established Character phase for a positively typed Player. If it does not apply, Character uses base nonvirtual KO through the actor's real IHealthStat HP (at or below zero). Enemy inherits that base status-update check. Do not use the virtual reaction-state inquiry from status Add, native broad KO helpers, hero selection, or animation pause as substitutes. There is no status-type exception in CanUpdate.
- **A denied row does not count down.** It skips both the update callback and the duration reads, decrement, and expiry. Do not age it silently or catch up when eligibility resumes. Explicit removal and StartDeath are separate operations and do not consult this tick gate.
- **Swap-out is a specific status removal.** It explicitly removes Cosmic Hold through normal callback-first removal. It is not a general list clear. Later deactivation cleans up retained Slow and Cosmic Hold presentation and enters the inactive state. Activation may restore Slowed presentation for that same actor's retained row; no transfer between heroes follows from these paths.

Reuse the native Character dispatch only under a verified product binding, with the actual typed state and health owner. This supplements the clock and admission notes without adding another scheduler or changing TMNT.
