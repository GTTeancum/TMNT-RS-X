# Live Scene2d actor records

The ordered list retains stable GameObjectData records, separate from the GUID
map and from the active rigid-body cache. Scene2d.AddGameObject appends, then
sets the actor's Scene, then its base-scene flag. These calls are inside the
source list mutex. The adapter requires serialized ownership; it does not
model the editor naming/cache branch.

GameObjectData.ShouldBeRemoved first checks MarkForRemove. Only a pooled,
inactive actor not marked KeepFromPoolRemoval also qualifies by inactivity.
ProcessRemoval also honors its explicit remove-nonsaveable parameter, visits
from the tail to index zero, and calls virtual Disposed(true) on a pooled
actor or virtual Uninit on a nonpooled actor before erasing that row. This
pass does not independently remove the name as the explicit remove path does.

Explicit removal looks up the first *live row* with the current GUID, not
the distinct object GUID map. Immediate removal writes Active false and
invokes virtual Uninit, then drops the current name and erases the same
record. A missing GUID has no effect. Non-immediate removal still drops the
row/name but does not perform those two virtual calls. The final resize
notification remains a named hook; its stock retail implementation may do
nothing.

Native class callbacks still own precise cleanup, clock, scene detachment,
message links, and object identity. Failed or reentrant callbacks are
explicitly unsupported at this stage; do not advance the scene after failure.
Derived cleanup and actor construction still require their real class
providers. Source-only; not compiled or executed.

The list/layer bridge passes the native context to virtual actor and world
operations; count, lookup and removal share the same mutable records. The
bridge is an input to the existing scene scheduler, not a second actor loop.

The companion cleanup port preserves the retail order for GameObject2d,
AnimatedGameObject, Actor2d, Character, NonPlayerCharacter, Enemy, Breakable
and Player layers. In particular virtual Disposed(true) unregisters with
the original ID intact, after message unlink; clearing a rigid body happens
*after* the base cleanup and actor FSM, with collision invalidation before
owner null. An attachment detach or body destroy hook must not discard the
still-active collision cache entry prematurely. Character components
uninitialize in live authored order before overlay/shadow cleanup. Enemy
releases the flying count before base cleanup; its source states/lists
release after that cleanup. Breakable and Player preserve their different
tails. The explicit class path does not stand in for unknown overrides.
