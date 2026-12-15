# Optional host QA: walking around authored terrain

This is a helper for an ordinary-controller playthrough, not game code. It is not imported by the Xbox build. It never reads or writes game state, sends inputs, launches an emulator, or changes an authored scene.

When a playthrough confirms a stationary grounded player after normal forward input, an unlocked camera and an empty lane, try a sideways path that genuinely clears the terrain. If there is no direct path, check a bounded step backward and then try again. A caller supplies the geometry oracle, which must include the actual character bounds, current camera, normal floor, and clearance. The helper declines uncertain or unsafe routes. Always cancel on an enemy arrival, a camera lock, a room or lifecycle change, or stale observation. It never assumes that two different encounters have the same terrain.

Use `python3 -B test_ground_route.py` for the synthetic host controls. These do not run or benchmark the game. The media-specific harness, game data, executable, native trace and launch tools are not part of this checkpoint.
