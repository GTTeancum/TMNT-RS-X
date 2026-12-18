# CameraBlockTrigger flight occupancy

Retail uses the hash of the live managed GUID, not a generation handle or
an ordered wave slot. A zero hash is ignored; repeats do not kick the
delay again. Native fly entry gates on timer <= 0 and the exact current
in-flight count (nonpositive cap is unlimited). The real trigger Tick calls
base Tick, subtracts dt only when positive (without clamping), then ticks
its FSM. Fly start uses fixed maximum for max<=min; otherwise it creates
a fresh System.Random and multiplies first NextDouble by float(max-min).
There is intentionally no addition of min. The hash and RNG providers
must be genuine platform semantics; no substitutes or guessed seeds.

Enemy.GetCamBlockTrigger uses the live Scene's typed trigger enumeration,
waves in record order and actual group-member GUID keys. It does not pick
the current trigger or cached trigger by position. Enemy.Uninit queries
that path and removes a found hash before base cleanup; it does not
decrement a generic wave enemy counter. This adapter supports that exact
cleanup hook. An absent trigger is harmless. A provider that cannot
resolve actual scene/groups/identities returns failure. Source only: no
build or runtime checks.
