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
