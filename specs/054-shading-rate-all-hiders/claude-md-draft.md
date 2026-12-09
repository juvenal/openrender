# Draft of the CLAUDE.md edit for spec 054 (ShadingRate in every hider)

Written for the maintainer to apply (tasks.md T117; NQ9, FR-052: no task edits `CLAUDE.md`). Facts come from `specs/054-shading-rate-all-hiders/validation.md`.
Master has gotcha 48 (#236) and spec 035 takes 49, so this spec's gotcha is **50**; the final number is fixed at the merge. Sentences marked **[flip]** (none left since the flip was applied on 2026-11-28) were true only once the
default of the Option is flipped to `cells` (tasks.md T129, after the line-up is approved): if the maintainer keeps `hits` as the default, edit those sentences. The text below is five edits.

## 1. New gotcha 50, after gotcha 49

50. **The raytrace hider shades a camera hit on a REYES grid (a cell), and a frame is "static for shading" or shaded at 17 time strata (spec 054, GitHub #94, #196).**
   `Option "shadingrate" "string camerahits" ["cells"|"hits"]` (`RI_SHADINGRATE_OPTION`, `COptions::cameraHits` and `FrameParams::cameraHits`, a `CameraHitShading` of `state/stateVocabulary.h`, read at `RiWorldBegin`; the
   declared set grew by `camerahits`, `declared_set.txt` `variables 125`) chooses how the raytrace hider shades a **camera** hit: `cells` (the default) shades it on the REYES grid of its surface and interpolates at the hit's
   parameters, `hits` is the legacy value kept for one release (one shading per hit, footprint one pixel, `ShadingRate` ignored); the reyes and zbuffer hiders never read it. Secondary hits (reflection, shadow, gather) are
   never cell-shaded and keep their ray footprints. **`ShadingRate` is the same control on every hider now** (the side length is stored as `attributes->shadingRate`, the square root of the RIB rate).
   - *The layout and its capture dicer.* `CCellShader` (`hiders/cellShading.{h,cpp}`) is one per frame, shared by every raytrace thread (`CRaytracer::attachCellShader`; `CHider::cellBundle`/`cellShader`), with a sharded map from a surface to its
     `SurfaceCells`. A surface's layout (`CCellLayout`, `geometry/cellMap.{h,cpp}`: the leaves REYES would dice, each with its surface, parametric range and divisions, built by `finish()`) is built once, under `std::call_once`, by the
     surface's own `dice()` against a capture dicer (`CCellDicer`, an `IDicer`) in an isolated shading state; a hit finds its cell with `CSurface::hitParameters()` (every kind answers the (u, v) of a ray's hit) and
     `CCellLayout::locate()`, and interpolates bilinearly (the first corner under `ShadingInterpolation "constant"`, gotcha 47). The layout equals what REYES dices (`CellMap_LayoutEqualsReyes`).
   - *One shading per (leaf, time).* Each (leaf, time stratum) is shaded once, under a lock of its own with an acquire load first and a release store after (`CCellShader::ensure`, the pattern of #127), through **`CHider::shadeGridStratum`**
     (`hiders/gridShading.cpp`), which REYES's own strata call as well, over `CHider::shadeGridVertices` (the one function that writes a grid's vertex parameters, shades or displaces, and calls the grid-shade observer). Stratum 0 takes
     the start-of-shutter sample and the cell rule's point keys (`fillPointKeys`); a stratum `k >= 1` takes the keys `cellKey(id, u, v, k, frame, seed)` and the batch key `mix(cellKey(id, u0, v0, k, ...).full, 0xBA7C4, k)` set by the hider through
     `pointKeysFromRays`; stratum 16 takes the end-of-shutter sample only when the surface moves (an END_SAMPLE on a static polygon crashes: its second key frame is null). A hit at time `t` blends strata `k = min(floor(16 t), 15)` and `k + 1`.
   - *The footprint rule.* A camera-hit cell and a camera hit that falls back to per-hit shading both have the filter width `sqrt(ShadingRate)` pixels (`da`/`db` scaled by `attributes->shadingRate` around the shade call and restored exactly); a secondary hit keeps
     its ray differentials. A hit no cell serves is shaded per hit and counted (`stats.numCellFallbackHits`; also `numCellGridsShaded`, `numCellLayouts`, printed as `Cell grids:` in the end-of-frame statistics): an implicit surface (#119) and a DSO object
     have no two-dimensional parameter space (since #234 a DSO ray hit is shaded 0-D with u, v, du, dv, dPdu and dPdv zero and the ray's time), and a hit outside the grids the frustum keeps (a lens ray at the border) has no leaf.
   - *Static for shading.* `openrender::frameShadingTime()` (`state/frameShadingTime.h`: `{staticForShading, numTimes}`, default `{true, 1}`, `kFrameTimeStrata = 16`) is decided **once**, by the renderer core in `CRenderer::renderFrame()` on the main thread after the world
     block is read and before any render thread starts, and uninstalled when they are joined; nothing decides it during rendering. It is static when the shutter is closed or motion sampling is off (`OPTIONS_FLAGS_SAMPLEMOTION`), or when the frame has no camera
     motion, no moving object or transform, no bound shader (displacement, surface, atmosphere, interior, exterior, any bound light) whose `usedParameters` include `PARAMETER_TIME`, `DTIME` or `DPDTIME` (so a shader that calls `shadow()`, `environment()`,
     `visibility()` or `transmission()` counts: the test over-approximates) and no unexpanded procedural. The facts are `rendererFrame.cpp`'s: `noteShadingTimeObject()` from `CRendererContext::addObject` for every world-block object and solid leaf (an instance is
     looked at through its recorded definition), cleared at each frame's begin. A classic light has no motion in this tree (it reads only `xform->from`); a bound area light moves with its emitter. On a `-P:N` server the value stays the default: its facts are gathered on the client.
   - *REYES strata.* In a frame that is not static, with `cells`, on a rasterizer that shades over the shutter (`CReyes::shadesOverShutter()`: reyes and stochastic yes, `CZbuffer` no), `CReyes::prepareToRender()` (a `CHider` virtual the core calls after
     installing the value) widens every vertex record by 15 compact slots of `6 + E` floats (Ci, Oi, extra samples; `CRasterGrid::hasStrata`), every 2-D grid takes `RASTER_MOVING` (a grid that does not move copies its positions to the second stage instead of shading
     at time 1), and `shadeStrata()` shades strata 1 to 15 into the slots and stratum 16 into the second stage; the rasterizer's moving macros (`stochasticQuad.h`, `strataSetup()`) blend strata `k` and `k + 1`, and a grid without strata keeps the old expression bit for bit.
     The strata apply to every surface of a non-static frame, a static one included (a moving emitter lights it). **zbuffer shades at time 0 in every frame (RQ5)**, because RISpec 3.2 section 6 uses the start-of-shutter values where motion blur is not supported; it still
     shades a moving grid's second stage at time 1 and ignores it (a possible later performance fix).
   - *What stays.* With `hits`, or in a frame static for shading, every image is byte-identical to the tree before the spec (the inertness oracle: `tools/oracle.py`, 925 scenes; `CellShade_ReyesByteIdentical`, `CellOption_ReyesStaticFrames`, `ReyesStrata_StaticFramesByteIdentical`).
     The default became `cells` (T129). Every reference test but one kept its reference and passes at its threshold; `Visual_teapot-motion-reyes` was re-rendered (`rerendered-references.md`: the lighting over the shutter is #196's fix, the unblurred pattern is #278), and `Parity_hifreq-cells` was lowered to 2. The probe scenes, the `sit_row3_raytrace_*` situations, the trace replay and `CellShade_ReyesByteIdentical` pin `hits`.
   - *Test seams (null in production).* `setGridShadeObserver()`/`CGridShadeReport` (every full grid shading, from reyes and from the cells), `setCellFallbackScaleObserver()`, Shading's `CShadingContext::pointKeyObserver`. `ctest -L cellshading` (84 tests), the sweep's `cell-` entries.
   Still open: #279 (a cell's grid includes vertices no camera ray sees, the far side at a silhouette and back-facing ones; a shader that traces from every point traces inward from them to the ray-depth limit; REYES shades the same vertices), #278 (a point shaded at time t reads the "object", "shader", "light" and named spaces, and its parameter spaces, at shutter open: a pattern in object space does not blur with the motion on raytrace or on the cells strata; reyes with `hits` shades at time 0 only and blurs it), #195 (the raytrace hider does not intersect points and curves), #210 (a static micropolygon's extra samples read the wrong corner: the floor of `Parity_aov-cells`, 6.98), #119 (#234 is fixed on master). With spec 035 merged, `closuremode` and `Bxdf` shade a cell like any grid: the consumer receives the trees of the grid's vertices (ray type `None`, no ray identity, once per (cell, time stratum)), not one tree per camera hit; see gotcha 49 and #267.

## 2. The "Motion" paragraph of gotcha 46, rewritten (gotcha 46 is spec 057's)

   **Motion:** an emitter in `MotionBegin` is sampled at the shading point's shutter time. The raytrace hider gives every pixel sample its own time (blurred). A frame with a moving emitter is not static for shading (gotcha 50), so with
   `cells` reyes and the raytrace cells shade every surface of the frame at 17 time strata and a static receiver sees the emitter over the whole shutter (GitHub #196; `AreaLight_EmitterMotion_ShutterIntegrated`, `AreaLightProbe_EmitterMotion-reyes-cells_*`, which
   agree with the raytrace probes). With `hits` reyes shades a static receiver's grid once, at time 0, so the emitter acts at its shutter-open pose (`AreaLight_EmitterMotion_GridTime`, pinned to `hits`); **zbuffer always shades at time 0 (RQ5)**.

## 3. Gotcha 47, last sentence

   "...and the raytrace hider does not flatten yet (spec 054 maps "constant" to the same corner once raytrace hits are shaded per cell)." becomes: "The raytrace hider flattens the camera hits it cell-shades (`camerahits` `cells`, gotcha 50) to the same corner; a hit that falls back to per-hit shading and every hit under `hits` are not flattened (`ShadingInterpolation_*`, `CellMap_ConstantInterpolation`)."

## 4. The "REYES shading vs. sampling trap" paragraph (Testing section)

**REYES shading vs. sampling trap:** `ShadingRate` controls micropolygon grid dicing; `PixelSamples` controls visibility sampling *only*. Cranking `PixelSamples` alone does not supersample shading on a REYES/stochastic render: a shading pattern aliases into the
coarse grid before pixel sampling ever sees it. Since spec 054 the same is true of the raytrace hider (its camera hits are cell-shaded on the same grids): the cure on every hider is a smaller `ShadingRate`. The raytrace hider is no longer the
shading ground truth for a pattern finer than the rate; `Option "shadingrate" "string camerahits" ["hits"]` restores the old per-hit shading (for one release) where per-hit supersampling is wanted.

And two lines in the Testing code block: the sweep line's `(785 entries` becomes `(847 entries`, and `ctest --test-dir build -L cellshading -j4   # spec 054: the cell-shaded camera hits (CellSet_*, CellMap_*, CellTime_*, CellFoot_*, ReyesStrata_*, ZbufferTime0_Unchanged, ShadingTime_StaticDecision, AreaLightProbe_EmitterMotion-*-cells_*, Parity_*-cells, Cell_DocPaths)`.

## 5. Active Technologies and Recent Changes

- C++20, CMake >=3.19, `-Werror`; no new dependencies: the raytrace hider shades its camera hits on REYES grids (`CCellShader`, `CCellLayout`, `CCellDicer`; one shading per (cell, time stratum) through `CHider::shadeGridStratum`),
  `Option "shadingrate" "camerahits"`, one per-frame "static for shading" value (`frameShadingTime()`) and 17 time strata on reyes and on the cells (054-shading-rate-all-hiders)
- Storage: N/A; memory only; the oracle records and the line-up are spec-local files (054-shading-rate-all-hiders)

Recent Changes entry:

- 054-shading-rate-all-hiders: `ShadingRate` is one control on every hider (GitHub #94). `Option "shadingrate" "string camerahits" ["cells"|"hits"]`: the raytrace hider shades a camera hit on the REYES grid of its surface (a cell, built once per surface by the surface's own
  `dice()` against a capture dicer, shaded once per (cell, time stratum) through `CHider::shadeGridStratum`, found by `hitParameters()` and interpolated), with the filter footprint `sqrt(ShadingRate)` pixels; `hits` is the legacy value for one release. A frame is "static for
  shading" or not (`frameShadingTime()`, decided once in the core: moving object, camera motion, a bound shader reading `time`, an unexpanded procedural) and a frame that is not is shaded at 17 time strata on reyes and on the cells, which fixes #196 (the reyes and raytrace
  emitter-motion probes agree to every printed digit); zbuffer keeps time 0 (RQ5). Parity (8 x 8 block metric): flatshade 2.73 to 2.16, aov 6.98 to 6.98 (bounded by #210), a pattern finer than a pixel 21.92 to 0.02. A mesh whose vertices carry motion keys is a `CObject`, not a `CSurface`: the decision asks `CObject::moving()` (Phase 7: a deforming patch mesh used to be decided static). A cell's grid includes vertices no camera ray sees, so a shader that traces from every point also traces inward from back-facing vertices to the ray-depth limit (the replay's 12 `gather()` requests became 5 million; REYES does the same). REYES motion costs 1.0 to 1.6 times as much (`perf-phase5.md`),
  the static raytrace test scene 1.30 s against REYES's 0.56 s. Services version unchanged. The default changed to `cells`: one reference was re-rendered (`Visual_teapot-motion-reyes`, `rerendered-references.md`), the probe scenes pin `hits`; the reyes images of the scenes that are not static for shading change
  (the strata) and zbuffer's none. Inert with `hits`: the oracle over 925 scenes. Filed and open: #195, #210, #119, #278 (coordinate systems are taken at shutter open when a point is shaded at a later time), #279 (hidden and back-facing cell vertices trace to the ray-depth limit). The determinism sweep is 847 entries (785 on master, 62 new: the `cell-` entries). See `specs/054-shading-rate-all-hiders/`.
