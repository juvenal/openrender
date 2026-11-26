# T104 PAUSE: the replacement of `AreaLight_EmitterMotion_GridTime` (NQ8). Proposal; NOTHING APPLIED.

`AreaLight_EmitterMotion_GridTime` (tests/arealight/CMakeLists.txt:322-325, spec 057) pins that on reyes and zbuffer the moving emitter's image equals the static `t = 0`
one (a receiver's grid is shaded once, at time 0). Phase 5 makes that false for reyes with `cells`: `AreaLight_EmitterMotion_ShutterIntegrated` (already registered,
tests/cellshading/emittermotion.cmake, red until T100, green now) asserts the opposite for reyes with `cells`.

**Which of the two the diff does: pin to `hits`, not delete.** With `hits` (the default until the flip) the old expectation stays true for reyes and zbuffer, today and after
Phase 5; zbuffer's half is true under both values. Deleting it would lose the `hits` pin that guards "with `hits` every hider keeps the starting tree's model", which
FR-050 and the `-L cellshading` byte-identity tests rely on. But 057's `al_render_pair_test` has no way to put an Option in a scene, and the cellshading render-pair
function (`cell_render_pair_test`) has `PREPEND_A`/`PREPEND_B`. So the test MOVES, name unchanged, to `tests/cellshading/emittermotion.cmake`, next to
its `cells` counterpart, with the Option `hits` prepended to both scenes of the reyes pair (so it stays true after the flip, when `hits` is no longer the default).

## tests/arealight/CMakeLists.txt (spec 057's file): remove the registration, keep the comment pointing at the new place

```diff
@@ -313,9 +313,8 @@
 # AreaLight_EmitterMotion (T095, assumption A8): a MotionBegin translating emitter under Shutter 0 1. The raytrace probes pin the time average of the
 # closed forms of the emitter's pose (AreaLightProbe_EmitterMotion-raytrace_*: not the t = 0 pose's value), the raytrace image differs from the static
 # t = 0 image, and the image does not depend on the thread count (-t:1 against -t:4, 128 x 128, every hider). Reyes and zbuffer shade a static receiver's
 # grid once, at time 0 (the grid's shading time is a property of the receiver, not of the pixel sample), so on them the moving emitter acts at its t = 0 pose:
-# AreaLight_EmitterMotion_GridTime records that as the current behaviour (images equal the static t = 0 ones); GitHub #196, validation.md section 40.
+# AreaLight_EmitterMotion_GridTime records that as the behaviour with Option "shadingrate" "camerahits" "hits" (images equal the static t = 0 ones; GitHub #196,
+# validation.md section 40). Spec 054 moved the registration to tests/cellshading/emittermotion.cmake, where the Option can be set; with "cells" reyes shades
+# the receiver over the shutter (AreaLight_EmitterMotion_ShutterIntegrated).
@@ -322,5 +321,0 @@
-al_render_pair_test(AreaLight_EmitterMotion_GridTime
-    PAIRS ${_c}/arealight-emittermotion-moving-reyes.rib|${_c}/arealight-emittermotion-static0-reyes.rib
-          ${_c}/arealight-emittermotion-moving-zbuffer.rib|${_c}/arealight-emittermotion-static0-zbuffer.rib
-    EXPECT_EQUAL LABELS "arealight")
```

## tests/cellshading/emittermotion.cmake: the same pairs, `hits` pinned

```cmake
# AreaLight_EmitterMotion_GridTime (spec 057's test, moved here by spec 054 T104): with Option "shadingrate" "camerahits" "hits" reyes and zbuffer shade a receiver's
# grid once, at time 0, so a moving emitter acts at its t = 0 pose: the moving and the static0 images are byte-identical (GitHub #196). Pinned to hits so that it stays
# true after the default flips; zbuffer's pair is equal under both values (RQ5), and the cells counterpart for reyes is AreaLight_EmitterMotion_ShutterIntegrated.
cell_render_pair_test(AreaLight_EmitterMotion_GridTime
    PAIRS ${_c}/arealight-emittermotion-moving-reyes.rib|${_c}/arealight-emittermotion-static0-reyes.rib
          ${_c}/arealight-emittermotion-moving-zbuffer.rib|${_c}/arealight-emittermotion-static0-zbuffer.rib
    PREPEND_A "Option \"shadingrate\" \"string camerahits\" [\"hits\"]" PREPEND_B "Option \"shadingrate\" \"string camerahits\" [\"hits\"]"
    EXPECT_EQUAL LABELS "arealight;state;visual")
```

Effects: the test name and its assertion are unchanged (equal images with `hits`); it gains the `cellshading` label and loses nothing (`-L arealight` still selects it);
`tests/visual/arealight-probes.cmake` does not name it. 057's directory, scenes and generator are unchanged. If the maintainer prefers to leave 057's file untouched,
the alternative is to keep `_GridTime` where it is (true until the flip) and move it at the flip task (Q14's pins); say so.
