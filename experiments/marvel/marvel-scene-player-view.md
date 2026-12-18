# Two hero bodies, one native controlling-seat view

The optional product bridge now fills the existing Scene.players array
from the actual sorted Marvel participant registry using the verified
Scene2d.GetPlayer predicate: first IsActivePlayerObject, then first raw
active, then the first body. An opaque handle resolves to the actual live
native SceneObject using the same independently verified lifetime token.
No actor is added or removed here. No body availability or fallback may
be inferred from CurrentHeroIndex alone.

For an existing native consumer that is actually seat/presentation based,
publish this checked view before the read (or query the exact registry on
the spot when same-tick swaps can change it). Legacy Scene.players must
not be used as the whole hero population in the opted-in profile.
Homing/attack-radius, actor focus and pause-backbuffer operations may
need the separate checked all-body path, then their own retail filters.
Neither path polls input, ticks actors, runs saves or changes native
default TMNT. The obvious native hook site is documented but not
automatically loaded or active; do not select this view without binding
all required consumers. No compilation or testing.
