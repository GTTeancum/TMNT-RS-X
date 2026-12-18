# Original solo world order and RunIn entry

These are executable-derived source modules, not wired to the old
diagnostic opening replay and not compiled or tested during the hold.

- The engine caps elapsed time before the fixed-step loop. Each fixed
  iteration separately updates devices, action state and context. Input
  snapshots and context ticks are not synced to the number of renders.
- A scene-wide freeze taken at frame entry remains a freeze-only frame
  even if it expires during that frame. The player can still sample
  controller backbuffers. Ordinary actor hitstop is a different clock,
  applied along with the source displacement and animation pause rules.
- Measured normal layer order: take the eligible actor snapshot, run all
  PreTicks, then all Ticks. Collision uses the live active body caches and
  distinct hitbox collision pass. The PostTick list is fresh and camera
  motion updates afterward. Newly activated entities cannot be given an
  extra ordinary actor Tick just to match an old replay.
- In the serialized opener, the Intro block runs before the camera,
  and several Bugs later run before the dynamically appended player.
  A same-frame camera release remains possible after wave Done, but that
  observer does not try the next block. A player’s later synchronous
  attack notification can still put a Bug into Block before hitboxes
  collide. Neither hero-first collision nor admission order is canonical.
- For the next whole encounter, RunIn puts the actual animated frame just
  outside the current camera edge, preserving live Y/Z. Its destination
  lies an authored distance inside that edge, separate from its initial
  placement. It uses actual seek distance/sign behavior, not elapsed time.
  Arrival is observed in the nested actor callback; the next outer
  action starts the configured attack at the live actor position. Natural
  arrival and interrupted RunIn do not necessarily clear the same fields.

The implementation needs actual controller/frame order, authored roster and
asset resolution, camera/physics, and real attack observers. It supplies
neither fake runtime state nor replacement encounter outcomes.
