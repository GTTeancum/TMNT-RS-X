# Rusher rider: exact local caller, unbound native pool

This is a caller on an actual, positively typed EnemyRusher, not a new pool or
a mapping to TMNT FootMotorcycle. The optional caller remains unwired.

* EnemyRusher.AnimationCustomMessageReceived +0x04/+0x0a/+0x13: call the
  inherited Enemy handler first; only a nonnull custom message of type 4
  reaches spawn. +0x15..0x2d adds RiderSpawnOffset directly to the current
  live Position (all XYZ; **no** flip mirroring) and then reads current
  HorizontalFlipped. No named animation, render coordinate or scene origin
  is the anchor. Disconnected StateSliding Start calls the same anchor
  after playing KO, then independently dispatches targeted #76 if it has
  authority. Connected sliding and replicated #58 are excluded. The latter
  uses payload Position and Direction.X < 0 verbatim, no extra offset;
  payload ID is not used to select the child.
* EnemyRusher.SpawnRider +0x0d..0x57: no path or exhausted owner key list
  returns immediately. Otherwise the SpawnObject(actorTemplate, position,
  forceGuid) overload forwards sendToNetwork=false, reliable=false,
  global=true, indexAuthority=-1. The result is cast to Enemy, not merely
  checked for broad scene kind. A true null result skips cursor advancement
  but still clears parent delay and camera bit. Missing provider is not a
  true null. Unexpected type is a cast failure, not successful empty dispatch.
* ParisEngine SpawnObject +0x2f..0x279: select exact typed path first. Prefer
  first current requested non-empty ID match irrespective of Disposed; if
  no match select oldest DisposedTime among disposed slots, retaining first
  listed tie. In active scene, rebind Scene, adopt requested non-empty new
  Id, append actual row, clear Disposed, set InitialPosition/StartActive,
  clear Creator, optional Init/rebind, Reset, PostReset, Load, JustSpawned.
  An exhausted existing path grows and preserves requested ID. Entirely
  missing path creates five then uses shorter overload with **empty ID**:
  never substitute key for actual returned child ID. This is not a
  reservation. The recovery-only stock_actor_pool records the algorithm
  but is not a second runtime pool to ship.
* On Enemy return, increment cursor before SetupRider. Set child flip and
  child Camera bit; speed (-child.HorizontalValue * parent authored
  horizontal speed, 0, parent authored vertical speed), max speed
  (speed.X,0,child virtual GravityMaxSpeed), acceleration
  (0,0,child virtual GravityAcceleration); then play child's
  KnockdownAscendingAnim at 1.0/no restart. RepositionOutsideWalls(null,
  false) uses actual child body/active playfield and original Z. Its
  default direction +Y uses step 4 and 32 candidates with actual room
  AllowSpawningOverPits, retained Z and invalid-result fallback.
* Authority-only #58 is self-targeted and carries **current** child ID
  and position after reposition, UnitX times **current parent**
  HorizontalValue, payload flag=false, delivery true,true. After the
  synchronous local send, query active Scene's current camera and actual
  BeatEmUp controller/block, append that same child. AddToWave also sends
  #73 with its own block authority gate; receiver appends for RemoteRole 1,
  not a second local authority insert. Finally clear parent timer and
  Camera bit. Unattempted rows (empty path or keys exhausted) skip cleanup.

## Existing TMNT hooks and missing ownership

* source/scene.c:322 already owns rebind/insertion, reset/PostReset and
  visibility. First-free choice and count growth are TMNT's policy and lack
  typed Marvel path/current GUID/DisposalTime/checked child materialization.
  No native provider installed; preserve shared pool, don't pre-reserve or
  duplicate. Future exact selection should call already-owned attachment
  only once active-ID reuse/scene list semantics are verified.
* source/character.c:2124 is the native preserved-Z +Y relocation reuse
  point under genuine room/body geometry. Existing character body speeds,
  camera bit and child animator are reusable by the actual typed owner.
  The native moto.inl rider policy is not equivalent.
* source/camblock.c:253 is existing retained-list insertion, bounded by its
  native capacity, not a complete source-aware #73 or owner-lifetime binding.

Source audit only. Nothing built, run, exported or published.
