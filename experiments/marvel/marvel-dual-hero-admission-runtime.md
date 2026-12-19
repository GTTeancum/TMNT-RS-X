# Dual-hero admission and the non-start spawn rule

Static original-game comparison. No build, tests, or runtime verification.

The existing dormant SpawnIn adapter starts the dropping flag false and writes its intended value only when spawning at the start. In the original, non-start admission instead writes the inverse of forced admission. Start admission compares the live actor Z to the already sampled terrain height, then suppresses dropping if forced. Preserve the unconditional terrain query and its order; do not copy that height comparison into the non-start branch. The flag can affect the selected hero's authored spawn sound, so this is not merely an internal bookkeeping difference.

In source order, the Game/player-session owner admits the first hero and runs that actor's SpawnIn. It then admits the partner and runs that actor's SpawnIn. Those calls perform work before the final pass sets Active on the selected member. Do not build a dormant second actor that skips that initialization, atomically commit the pair before their callbacks, or assume a partially admitted first actor is rolled back. The underlying iteration uses the actual live seat list, not a preconstructed pair with fixed physical scene indexes. Role and source authority remain prerequisites in the actual runtime caller.

The Game owner may issue a room/seat/hero actor receipt only from actual membership. A provider needing both members must check them both, but its readiness check must not reorder the original admission calls. The current hero is separate from raw active/visible: the outgoing hero remains in the scene long enough to finish its swap action. Do not put hero placement into enemy wave tables or change every generic native actor predicate.

Input is a seat-owned snapshot. The source consumes a released action level, not a just-released edge. The newly selected hero can read that already-sampled direction synchronously during activation. Do not repoll the pad, defer all routing to the next frame, or treat the existing native pause buffer as a compatible swap slot.

Across rooms the seat persists but the actors do not carry as live bindings. Both old hero rows are deactivated on seat removal, with pooled disposal/removal deferred to the old layer's actual removal phase. Destination admission obtains fresh bindings for both slots unless that seat already exists there. An entrance cutscene lock suppresses ordinary admission and can use the same typed pair path later, not a second allocator. Do not assume native and original focus callbacks change the global active-room pointer in the same order.

The final activation pass captures the selected hero index once. It then rereads live seat-list length before each visit and resolves that specific member separately before invoking its virtual Active operation. Selection changes made during a callback do not alter the captured index, but list changes affect later visits. Do not replace it with a fixed two-element loop or a direct Active field write.

The inherited Active operation includes body enable/disable and cache work. Disabling also clears the playfield collision vector and runs linked-child cleanup. It is not safe to skip the operation simply because the raw Boolean already matches.

Room exit uses a single source-owned seed to prepare seat delay samples before listeners. Both hero actors for the same seat receive its delay sample; each actor still owns its own egress clock and any separate movement-position draws. Do not share a clock or deduplicate those other draws. The delay data can flow into native actor initialization without replacing its ticker; exact session random-stream parity remains unverified.

The owned controller metadata confirms that Marvel maps TeamSwap to left trigger or left shoulder on a gamepad. Xbox polls both physical controls, but the existing TMNT action bits have other meanings. The trigger bit also discards analog information at a different cutoff; it cannot reproduce the original trigger action on its own. Bind the Marvel action through an opt-in input map rather than stacking it onto stock TMNT controls. Treat just-down per button rather than deriving it from the aggregate hold; the ordinary released-level query remains separate.

The opt-in path is not enabled, and the identified SpawnIn discrepancy has not been patched on the branch.
