# Physical combat ring for the original solo opening

The actual shared ring has six attack slots and four wait slots. The
world scans physical slot IDs in order, asks live projected camera and
height questions before type/layer filtering, then picks by source
priority, XY distance and actual contender/token state. Layer selection
and token grants do not create a physical reservation. The slot stores
a physical occupant separately from each actor's own back-reference.
A displaced actor can keep its stale back-reference and later clear
the replacement's occupant; the original does not repair that quirk.

The original availability gate counts slots whose stored action means
Attacking even if Occupant is empty. The ring's late player tick refreshes
its actual camera-derived bounds and ages token cooldowns after earlier
authored enemy slot checks. Normal capacity for attack actions is four;
normal has three independent attack tokens. At this opening's starting
HP, the normal base token cooldown is 1.5 seconds, with actual HP bands
adding time. This is not a wave-clear or grounded-KO signal.

The older body-only local crop misses legitimate wait-slot height probes
above Y=720. The owned Stage01 collision stripe independently establishes
an uninterrupted wall above the floor. The original HeightmapInfo
generation yields literal height 32767 (floor flag still set) above the
boundary, rather than treating the wall as valid floor zero. At Y=720
the original integer conversion is still the sentinel row; a sample
at Y=722.9 is the floor row. The provider is bounded to authenticated
columns and rejects unmeasured terrain; it is not a generic collision
map. The author-file reader outputs no reusable game assets.

These C seams have not been compiled or run. They need the real actor
order, native camera/Playfield observers and attack ownership before
they can be called from a canonical route.
