# Closed status producer domain and membership size

Static scan of the restored game assembly. This is a scoped membership result, not a fixed pool design or runtime hookup.

| Direct producer | Fixed status | Duration |
| --- | --- | --- |
| Character reset | HealthRegen | Absent |
| Damage-result handling | Slowed | Present, from the original authored damage type, without a new positivity guard |
| Damage-result handling | Cosmic Hold | Absent |
| Damage-result handling | Burning | Absent |
| Energy pickup | Infinite Energy | Present, only for a positive authored duration on the eligible recipient |

The five direct Add sites use literal status keys. No direct Add for Shocked or caller-provided arbitrary status key was found in the game assembly. The Energy Pickup's local energy-grant gate is distinct from its status-application gate. Its optional inactive-hero energy grant does not attach the status to that hero.

A new row gets its type and parent before append. Same-type refresh preserves the existing object and order; no callback comes between a failed type lookup and append. Start callbacks run after insertion. Given only the five verified producers, the list can contain at most five **attached** entries. An ordered list of five row addresses can be sufficient for that explicitly closed binding; a keyed enum array alone would lose insertion order. The verified callers preserve each key's nullable duration class. That observation does not delete the generic Add rules for presence changes.

The attached count is not a bound on stable row objects. A detached row can still be referenced by an active callback; no fixed total pool size follows from the enum or membership bound. No assumption that additional reentry occurs, only the requirement not to invalidate a row still in use. A general or extensible provider needs a separate capacity decision. No build or test.
