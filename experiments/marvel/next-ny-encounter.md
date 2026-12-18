# New York: handoff from Intro to CamBlock_01

This is a source-backed camera gate and expanded owned-file residency, not a
playable second fight. Camera movement, encounter actions and wave occupancy
must connect in the same runtime before a two-encounter claim.

- The waypoint segment is horizontal from (560,672) to (5400,672).
  The first block after Intro in waypoint order is CamBlock_01, a default
  full-view rectangle from (570,536) to (1050,806).
- The Intro wave object runs before the camera. The camera can see its Done in
  that same layer pass, updates the group target while ownership still exists,
  then releases and returns without requesting the next block. The older
  bounded intro fixture reports its camera observer on the following tick;
  the fixture timing is not evidence for exact retail frame ordering.
- CamBlock_01 requires camera path ratio strictly above 0.03479339555
  (near x=728.4), not a check of player X. It then separately waits until the
  active camera reaches the activation inset or the exact midpoint ratio
  (near x=810). Mode flags, authority and lock ownership matter at different
  steps. The gate takes actual camera state; there is no synthetic pan.
- MVQ4 optionally validates the undistorted 110×12 collision crop from x=320
  through x<1200 and y=720 through y<816. Underlying shape is one wall row
  followed by flat floor; unknown tile/effect and out-of-bounds reject. The
  three narrower profiles remain byte-compatible. Do not generalize this
  rectangular flat adapter to the rest of the level.
- The Ground01 recovery accepts an explicit world rectangle and refuses
  unsupported transparency, transforms, or bounds. Both combat views share
  one opaque source rectangle; recovery does not include the full camera or
  retail parallax compositor.

```sh
cc -std=c99 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
  camera_handoff.c camera_handoff_test.c -lm -o /tmp/mci-camera-handoff-check
/tmp/mci-camera-handoff-check
python3 -B pack_opening_terrain.py OWNED.7z /tmp/new-private.mvq --next-route
```

Keep all owner-derived outputs out of Git. A solo run-in, its authored
spawn attack, the prop/blocking dialogue behavior and the full second clear
are not yet implemented and tested end to end.

## Recovered source awaiting integration

`camera_follow` captures the separate waypoint-ratio and physical
camera movement paths for the authored horizontal route: acceleration,
owner range, reversal speed, and viewport from measured physical position.
It rejects unsupported network/multiple-target/custom control paths.
Stock RunIn uses the full viewport, not the trimmed actor collision area.

`next_camera_wave` implements the bounded six-row solo sequencer with
ordered activation, deferred post-reset and spawn messages, independent
garbage trigger routing, and no inference of blocker state from HP.
The force-delay latch is sampled from the new group after synchronous
dispatch. Retained blockers still count. The final eligible row forces
a zero-blocker threshold. The camera separately owns release.

These source modules are not wired into a playable route. Current
versions were not compiled or executed during the testing pause.

The second-encounter composition adapter now binds one set of scene
objects. The preactive Bug, five deferred run-in Bugs, optional voice
cutscene, garbage prop, camera owner and four inactive alternate
members remain separate actual objects/roles. Admit each member before
its own reset, preserving synchronous effects. Reset includes the late
non-enemy dialogue object through its virtual object reset, not only
the admitted Bugs. Camera activation routes #36 to the already bound
eating Bug, and prop #11 reaches that same instance at the source
collision-event point. No synthetic extra regular Tick is issued for
actors absent from the captured PreTick/Tick list.

The terminal index is 10 authored records, not 6 solo picks. The source
sends the end event to all 11 listed members, including four inactive
multiplayer alternates. Actual camera authority/owner observes and
releases separately. The composition still depends on real scene
callbacks, native physics, audio readiness, registered actors and
animator state. It has not been built or run.

The authored Enviro controller is now a separate native source seam.
It first waits for actual audio initialization. When its already
registered actor receives its next eligible Idle Tick, it starts and
exhausts the single optional voice action. On its following scheduled
Playing Tick it becomes Finished. Voice playback duration is not a
wave timer; with a valid matching Silver Surfer voice it still routes
the real shared random call and actual indexed playback callback.
The composition no longer accepts an invented Finished boolean from
external audio timing. This code is unbuilt and unwired to devices.

Outer spawn completion correction: ordinary no-attack RunIn and the garbage actor's ordinary sequence exit request **Enemy Idle (state 7)**. Hidden0, wait-camera1, wait-visibility2, Spawning3, Pending4, Roaming5, Move6 and Idle7 are distinct engine registrations. Idle may then switch to Pending4 on a later real Tick if it lacks a target; the source seam must not preselect Pending from the spawn completion. No earlier pinned diagnostic run proves this behavior.
