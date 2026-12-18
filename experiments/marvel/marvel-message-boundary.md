# Marvel message IDs at the native scene edge

A raw byte from Marvel is never an existing TMNT message or a C pointer.
This preparation/dispatch boundary classifies only audited source events
from the actual typed enum families. Retained object identity, message
timing, target vs broadcast, and typed payload construction still belong
to the actual native owner. Unknown IDs are not passed through.

The recorded values were read from the game and engine managed enum
constant tables, not inferred from neighboring values. For example
Marvel CharacterAttacked 33 would mean WaveStart in TMNT; Marvel
CameraTriggerInit 35 and CameraTriggerWaveStart 36 mean native WaveReset
and WaveStart only after semantic translation. Marvel PlayerSpawned
carries PlayerInfo whereas the existing native 16 path expects Player,
and Marvel LevelCompleted carries a result rather than granting default
TMNT completion/score. TeamSpecial stays an explicit local-product
protocol; marking its family NetworkGame does not make transport
available. Existing TMNT Scene broadcast remains the dispatch engine.

Native DamageOutcome is unchanged. The managed base/extended DidDamage
method uses precisely Hit 0, Knockdown 2, Armored 3; it is independent
of the raw HP decrement. Apply that predicate at the opted-in Marvel
typed producer boundary; never send those raw numbers as native
DamageOutcome. No program execution or build.
