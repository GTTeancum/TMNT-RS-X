# Native Playfield and GameObjectLayer setup

Answers the Playfield.Init and Playfield.Reset calls from native Stage01
boot. Playfield construction must create the real ColorOverlayGameObject
instances and bind the names OVERLAY_BackgroundColorOverlay /
OVERLAY_ForegroundColorOverlay to their original BackgroundFlash /
AboveForegroundVFX priorities. No fallback overlays are constructed here.

On first Init the stock shadow target is allocated only if missing and bound
to the render list. The native actor list uses Scene2d.InsertGameObject:
background first, foreground second, both inserted at index zero, so the
foreground row ends up first. Both attach to Scene and receive the normal
base-scene flag. Only then does the actual forward Layer.Init pass run.
GameObjectLayer.Init calls virtual Init for actors not yet initialized; it
does not call Load in that phase. After init of the actual collision tile
layer it is hidden from rendering. Tile sets populate, unfreeze and update
at zero before the 3D height-map generation and shadow enable.

Playfield.Reset clears tile freeze and overlay hide, then resets actual
layers forward. GameObjectLayer.Reset clears names, records the unmodified
collision-layer bounds (the offset in managed code is applied only to a
discarded local copy), clears the bounds override and dirty flag, and then:
1. removes non-saveable rows backwards using virtual Unspawn for pooled
   objects or virtual Uninit otherwise;
2. makes a distinct reverse pass reattaching and resetting saveable actors;
3. makes a fresh reverse PostReset pass;
4. makes a forward visibility pass, using actual virtual gates.

This is not PostTick removal: that path uses virtual Disposed(true) for pool
objects. This module is for the original non-editor, cooked playfield and
does not claim complete virtual actor/device providers. No builds, runs, or
emulator checks.
