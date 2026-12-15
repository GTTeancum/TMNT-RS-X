# Host QA: native-verified turn search

This optional module proposes routes for a test controller. It never starts or
changes the Xbox game, sends keys, or loads content. The caller supplies fresh
grounded position, an ordinary walk intent and a qualified same-floor native
collision oracle for the current camera. A paired controller can try the
proposal using ordinary pad presses only.

Use small, symmetric candidates from the captured position, including turns
shorter than a map tile. A broad external grid estimate
is not allowed to reject a candidate the original physics accepts. Before
accepting a lane, check a bounded lateral/backward path, forward travel and a
small band around the stance; advancing then requires a fresh actual position
to pass the same oracle. If the floor, camera, live observation or safe width
cannot be verified, abstain. A dynamic obstruction or invalid witness cancels
the plan. This is not a movement change in the game.

Run `python3 -B test_ground_search.py` for synthetic host tests (Python 3.10+).
The private oracle binding, original map, controller data/media, launch tools
and test transcripts are not part of the public source checkpoint. Neither
these tests nor detached authored geometry establish a hardware frame rate or
a complete playthrough.
