# Optional host QA: targeting inside the playable camera area

This experimental helper is for a test operator, not part of the game or the Xbox build. It never sends inputs, accesses a process, or changes gameplay.

A broad enemy sensor can report an opponent beyond the player's movement bounds. Prefer an actually observed opponent with a usable normal attack stance. An opponent near the camera edge can still be valid if there is room to stand within ordinary attack range. If no usable contact is current, a landmark alone is not a reason to retreat: the helper waits for a stable grounded actor, a stalled approach and real outward inputs already accepted by the game. It can then suggest a bounded inward step only if the caller verifies a safe walkable path. A fresh reachable contact, damage, camera/scene change or lost observations cancels the retreat. Unknown camera axes do not become assumed walls.

Run `python3 -B test_combat_target.py` with Python 3.10+ for synthetic host controls. The helper does not start or benchmark the game. Media-specific adapters, snapshots, live records, game data and launch tools are excluded from public WIP staging.
