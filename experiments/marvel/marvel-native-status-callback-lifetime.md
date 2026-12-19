# Status callbacks need stable rows and owners

Static integration boundary, not an enabled adapter.

- Burning can remove its own row during the update callback. The row being updated survives that removal: duration processing returns to it, not to its former slot. Expiry then asks the parent list to remove by type, looking up current membership afresh. This differs from ordinary Remove, which retains the selected row across the end callback and then removes that original object.
- Tick walks a live reverse positional cursor and checks current count before each lookup. Removing an earlier entry can move an already visited row under the next cursor. A snapshot, deduplication, or reinitializing the cursor would change the result. The bulk Clear route is not this traversal: it does not insert Tick's current-count guard before its ordinary indexed read.
- The existing native Player status array compacts in place; retaining the Player's address does not retain the original row. Copying a row to the stack does not preserve the identity that nested callbacks see. Scene tick snapshots are raw pointers, and pending message unlink only manages subscriptions. The native pooled-removal guard also does not prevent other retirement, reuse or scene free paths. None implements a callback lifetime hold for the original row, parent list and actor incarnation.
- Keep the planned Character hook off until the actual product owner provides that hold through synchronous callbacks, plus retirement at the verified room/stage boundaries. Reuse the engine's ordinary actor dispatch, not a second scheduler or a global status registry. No row-pointer or actor-address fallback.

No native source, build, or test changed.
