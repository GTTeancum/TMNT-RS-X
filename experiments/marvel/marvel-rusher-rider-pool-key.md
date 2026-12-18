# EnemyRusher mechanical delta: exact keys for its actual rider pool

The new source-only leaf `marvel_rusher_rider_key.[ch]` closes one actual
piece that stock TMNT cannot supply: deterministic **per-rider requested
GUIDs** for the true EnemyRusher. It uses the existing shared native
Mersenne Twister and exact [0,256) range call, not session entropy,
FootMotorcycle identity, stock first-free spawning or a replacement pool.

- Concrete authority: EnemyRusher.Reset calls Enemy.Reset, clears deferred
  rider timing and drop cursor, tests actual authored RiderPath. With no
  path it does not construct a key list. Otherwise it constructs a fresh
  list. Moving rider drops iterate 0..RiderDropMaxCount-1 and call
  GetUniqueGuidForSpawn with unchecked signed ordinal × 10
  (Reset 0x006b–0x00bf). Nonmoving uses only the no-offset overload even if
  max count is zero. An empty configured moving list stays empty.
- GetUniqueGuidForSpawn reads the **live actor's** GameObject2d.Id,
  calls Guid.ToString (36 lowercase D text), hashes with
  ParisMath.GetDeterministicHashCode (alternating even/odd unsigned
  32-bit accumulators, seeds 352654597, multiply by 33 then xor char,
  combine even + odd × 1566083941, map hash zero to 1 before optional
  offset). The called MersenneTwister constructor has signature Int32,
  passes its bits directly to init_genrand(UInt32), not the default
  robust entropy constructor. It generates 16 inclusive [0,255]
  values through bounded RandomSource.Next/DoSample; that is its own new
  **source-defined keyed stream**, not the shared gameplay stream.
  Guid(byte[]) uses mixed endian first fields; leaf returns text field
  order, consistent with existing typed GUIDs. This is not a nonce/
  position string, Guid.GetHashCode, asset template ID or pointer cast.
- SpawnRider passes actual RiderPath, position, the next real ordered key
  to managed SpawnObject (0x000c–0x004b) and only advances cursor when a
  typed Enemy is returned (0x0059–0x006a). If path missing or exhausted it
  returns before clearing anything. A genuine attempted pool call that
  returns null still reaches deferred-timer reset and clears the rusher's
  camera collision bit (0x00cb–0x00e8). Never substitute native
  sceneSpawnPooled's first-free lease for the explicit GUID request.
- Native reuse is body/pool/animation/camera **mechanics**, not class
  aliases. Native FootMotorcycle spawnRider/riderSetup (moto.inl:88–119)
  binds first free, uses rider's own authored speeds, sets stock
  knockdown-in-place strategy and inherited rank, and can kill rider on
  autoscroll. Managed Rusher.SetupRider instead uses **rusher's**
  authored X/Z speeds, flips actual child before reading child
  HorizontalValue, uses child's virtual gravity and typed ascending clip,
  then real RepositionOutsideWalls(null,false). No source strategy/rank/
  HP injection here. Existing flip/body/anim/camera AddToWave primitives
  are usable once these scoped inputs are bound; the complete native
  rider helper is not the source call.
- Authority sends **targeted self #58**, with actual child ID,
  post-reposition Position and unit X × **rusher** horizontal value,
  after setup and before real camera-wave addition. This is independent
  of Slide's later targeted #76. Actual #58 receiver calls base then
  checks RemoteRole; connected path/peer behavior needs its own owner.
  No fake broadcast, no message repack, no alias based on stock number,
  and no assumed synchronous child success.

The helper only yields genuine per-ordinal keys at typed Reset. Live
Rusher, configured pool, retained cursor, requested-GUID-aware
materialization, and successful wave/subtype bindings remain unmounted.
No generic allocator, collision or RNG change, builds, tests, asset
exports, or push.

The [actual rider caller and pool rules](marvel-rusher-rider-pool-anchor.md)
show that the requested GUID is a preference on existing path members,
not a reservation. Missing-path creation deliberately recurses without
the preferred ID. Use the actual returned child identity, not the key
this helper produced, for subsequent notifications.
