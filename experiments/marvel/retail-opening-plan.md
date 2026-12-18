# Native opening: integration ledger

The old diagnostic is deliberately separate. It does not become the port
by replacing only the enemy chooser or pan. These are the required
composition boundaries for an original-behavior solo opening:

1. **Owned scene and authored objects.** Load the chosen active hero,
   reserve object, original camera, intro, authored Bug instances, props
   and cutscene objects as separate identities in their verified order.
   Use same object on repeated addressed messages. Unresolved data rejects
   the route rather than rendering or colliding against invented state.
2. **World scheduling.** A native fixed clock dispatches actual device
   snapshots, actions and context; it gives the serialized actor snapshot
   PreTick and Tick passes. Scene freeze samples player buffers but does
   not run an ordinary frame. Actual body/world, attack cache and fresh
   PostTick must retain source ordering. Do not reuse the former fixed
   hero-first/admission-order runner.
3. **Live camera and waves.** Intro can reach Done before camera in the
   same actor pass. Camera releases and returns without claiming the
   next block that same observer. Intro camera asset, physical camera
   position, waypoint progress and view/actor collision rectangles are
   distinct. The ordinary follow path uses the authored linear route.
   Camera admission dispatches the real group, keeps old valid blockers,
   samples the new group force-delay latch, and releases only after
   exhausted eligible rows.
4. **Real enemy actions.** Wall/NoWait/bounce/hop paths must pass actual
   body and clip observations. Second-block actor comes through explicit
   trigger and the same identity if the garbage breaks; five RunIns use
   actual frame bounds, live screen geometry, measured seek completion,
   and exact fixed attack only where authored. Ambient/cutscene playback
   is separate from an enemy wave blocker.
5. **Shared game state.** All original RNG consumers use one stream in
   authored execution order, including resets, crowd frames, AI delays
   and slot selection, not per-object seeds. Enemy slot reservation,
   token lifetime, per-entry cooldown and global attack cooldown are
   separate. Distinct ordinary, combo and jump choices keep their own
   source-driven animation, attack effects and physics.
6. **Live player and contact.** Use original current animation frames,
   cancel/attack buffer, damage and body flags, coordinate transforms,
   link/cache registration, event order and locally sourced settings.
   Actual projected contacts and motion own hitstun, shove and KO; zero
   HP does not itself clear a wave. No test tape forces gameplay events.
7. **Real presentation.** Camera render origin floors physical positions
   while actor sprite positions remain fractional. Pass authored cast
   lifecycle, palette, layer/registration ordering and composited
   shadows. Flat opaque Ground01 is a recoverable layer, not a substitute
   for the intro pan, on-screen crowd, Beetle, player clips, HUD or VFX.

Source components can be saved independently, but a module is not a
completed encounter. Remaining open integration dependencies include
canonical native entity registration/attack collision caches, the hero's
full normal action/animation path, accurate general Stage01 collision
and display compositing. Nothing here asserts behavioral or timing
parity from the old diagnostic tape. Current source-only work is unbuilt.

The first player admission seam is now source-backed: ShouldAttack
requires authority, not-KO status, no room exit and actual control,
checks TeamSwap buffer (action 5) without consuming it, then consumes
only the positive normal attack buffer (action 0). TryStartAttack later
checks the resolved candidate and spawn-drop state, then calls the live
energy path even when authored cost is zero. These are separate decisions
and do not replace the caller FSM priority or actor order.

For CamBlock_01 the authored garbage PreDeath event synchronously
targets the same eating Bug from inside actual accepted attack-effect
processing. Camera row-0 spawn feeds that same object, not another
enemy. With camera and attack contact in one ordinary actor frame, the
camera's regular actor Tick arrives before the hitbox collision route;
the later trigger may restart the pending behavior. With destruction
in an earlier frame, a later camera request may arrive after combat
entry and be ignored. The source seam holds these independent triggers
and leaves the hit result and contact observations to the real callbacks.

Actual grounded movement writes the chosen walk/run acceleration to both
XY axes (keeps Z), gates controller direction by actual control, and
uses the source walk-speed getter for the requested XY velocity caps.
Getting the turn/facing right requires the live animator: an idle-facing
change calls the turn-to-position path, while a non-turning case updates
flip directly. Reversal follows the cap write and checks X first, else Y;
it never reverses both components in that callback. The grounded helper
does not invent a flying branch, a controller deadzone, or a body step.
