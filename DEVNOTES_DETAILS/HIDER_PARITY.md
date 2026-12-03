# Hider Parity: Stochastic vs. Raytrace

The goal is for the `stochastic` and `raytrace` hiders to produce pixel-identical images for the same scene. The two hiders operate very differently internally (micropolygon rasterization vs. ray intersection), so achieving parity requires aligning each stage of the shading pipeline.

## Alignment Status

- [x] **Unified Pixel Filtering (closed, 2026-08, R4):** All three rasterizing hiders read the same global `CRenderer::pixelFilterKernel` precomputed in `beginFrame`, and now also share the accumulate/normalize arithmetic through `CPixelFilterAccumulator` (`src/ri/hiders/pixelFilter.h`) — `CStochastic::rasterEnd`, `CRaytracer`'s per-ray-hit splat, and `CZbuffer::rasterEnd` each call the same `splat()`/`normalizeByWeight()` static helpers instead of hand-rolling the weighted multiply-add loop. Channel-order marshalling and any derived/computed channel (e.g. zbuffer's coverage test) stays at each call site; each hider's existing normalize policy (zbuffer never, stochastic only in continuous mode, raytrace always) is preserved exactly as a caller-side choice. Pure code-motion refactor — FR-021 verified byte-identical (MD5) across precomputed, continuous, and motion+DOF scenes for all three hiders (spec 008 Phase 9/US7, T063-T069); full 44-scene visual suite passes 100%.
- [x] **Sampling Distribution:** Both hiders respect `Option "hider" "float jitter"` for sample positions.
- [x] **Depth-of-Field Lens Sampling:** Both hiders take the lens point from the sampler's camera lens slot through the Shirley-Chiu concentric disk map (`CSampler::cameraSample`, spec 039), area-uniform over the aperture, so the two hiders get the same lens point for the same subpixel. Before spec 039 both used the shared rejection sampler `sampleDisk()` (`src/common/random.h`) on their own streams (`CStochastic`'s `CSobol<2> apertureGenerator`, `CRaytracer`'s `urand()`), which fixed an earlier raytracer defect (`r = urand() * aperture` biased samples toward the centre). Since spec 028 the raytracer hands that lens point to `ICamera::generateRay` (`CFrameCamera`, `src/ri/state/camera.cpp`), the one thin-lens ray model of the camera layer; Since spec 031 (registry entry DB-009, Resolved) Reyes takes its circle of confusion from the same function, `LensModel::circleOfConfusion` (`state/camera.h`, signed, orthographic off), and scatters per axis by `lens * dSampled * c`; `CSampler::circleOfConfusion` and its 1.35-times (`DepthOfField 2 1 5`) blur are gone. The two hiders now blur by the same physical radius: `Parity_dof` fell from 40.45 to 9.92 and `Parity_dof-motion` from 22.72 to 2.41, within the raytracer's own noise (D9, the old blur-size mismatch, is narrowed to the screen-space-scatter against lens-ray form of one lens; `Camera_LensRayMatchesCoC` pins the two).
- [x] **Correlated sampling by default (spec 039, 2026-10):** both hiders take every camera value (film jitter, time, lens, importance) from the same sampler slots, indexed by the sample's absolute subpixel, and every shading draw from a sub-stream of the sample's identity. The two hiders are therefore correlated by construction: the same subpixel gets the same values in reyes and raytrace. This replaces spec 008's Option B (T080-T086), the opt-in `OPENRENDER_CORRELATED_SAMPLE_TABLE` bucket table, which spec 039 deleted with the variable and the two `Parity_*-correlated` tests; the plain `Parity_motion-{patches,quadrics}-translate` tests now carry the tighter thresholds 8 and 6 (`tests/visual/parity-thresholds.md`, "Spec 039"). Every parity test now reads the same diff run after run.
- [x] **Object/Surface Motion Blur (verified, 2026-08, closes D10):** `CRaytracer`'s tessellation-path intersection kernels (`patches.cpp`, `polygons.cpp`, `quadrics.cpp`) already interpolate geometry on the ray's shutter time (`cRay->time` in patches/polygons, `rv->time` in quadrics); this item tracks verification against the stochastic hider, not a missing feature. Confirmed via 7 new cross-hider parity scenes (spec 008 Phase 8/US6, `tests/visual/CMakeLists.txt`): `Parity_motion-{patches,polygons,quadrics}-{translate,deform}` (transform-motion via `MotionBegin`-wrapped `Translate`, and deform-motion via `MotionBegin`-wrapped geometry-snapshot/parameter interpolation, e.g. quadrics' radius) plus `Parity_dof-motion` (combined DOF+motion). All 7 pass; measured divergence 3.6-17.1/255 (standard threshold 20, one scene at 25 for margin) — residual is ordinary silhouette antialiasing on a curved/interpolated edge, not a correctness bug. No code changes were required in the intersection kernels. Since spec 028 these kernels (and the grid, subdivision and tessellation ones) evaluate the shutter-time lerp through the one Geometry evaluator, `src/ri/geometry/motion.h`, each site keeping its own precision and expression shape, so their output is unchanged (761 images byte-identical).
  - Scope note: this covers **object/surface** motion (geometry moving within camera space over the shutter). It does **not** cover **camera** motion blur (interpolating the camera-to-world transform itself over the shutter) — that is a separate mechanism, not assessed by this work. (Note: camera motion blur scenes such as `Visual_camera-motion-small-dof-raytrace` already pass in the existing visual suite and HIDER_PARITY.md's own optimization notes below describe a working camera-motion lerp path in the raytracer — this scope note is not a claim that camera motion blur is missing or broken, only that it was not part of this verification pass.)
  - Camera and motion layer (spec 028, FR-026): camera rays now come from `ICamera` and the per-frame `FrameParams`, and all intersection-time motion from `motion.h` (the camera-rotation SLERP in `motion::cameraRotationAt` and `motion::transformRay`). Reyes still carries its own two copies of the camera-rotation SLERP and its own motion bounds (`reyes.cpp`, `stochastic.cpp`, `stochasticQuad.h`) until spec 031; `Motion_CameraSlerpEquivalence` pins the evaluator's SLERP to Reyes's. That is a unit-level pin, not a cross-hider parity assessment of camera motion blur, which this document still does not claim. **Known gap, GitHub #106:** an object that has its own transform motion (a `MotionBegin` around its `Translate`) gets no camera motion blur in either hider; spec 028 preserves this behaviour.
- [x] **Shading Interpolation & Derivatives (documented residual, 2026-08, D3/D4):** Reyes shades at micropolygon-grid vertices and interpolates across the grid; raytrace shades once per ray-hit at the exact intersection point. Shading derivatives (`Du`/`Dv`) and interpolated variables (`s`/`t`/`u`/`v`) are therefore never bit-identical between the two hiders — this is the algorithmic/physical divergence the audit (`hider-parity-audity-and-roadmap.md`) explicitly flags as **not closable by refactor**: converging the two would mean giving raytrace reyes's grid-interpolation model (or vice versa), which is Option C's shared-grid/hybrid-hider territory (`PATH-TRACING_HIDER.md`), out of scope for that spec. **Spec 054 (2026-11) gives raytrace reyes's model for its camera hits, as an opt-in: `Option "shadingrate" "string camerahits" ["cells"]` shades a camera hit on the surface's REYES grid and interpolates at the hit's parameters, so the residual is closable by the opt-in and closed at the flip (the value becomes the default).** Until then it was a bounded residual, not a bug: `Parity_flatshade`/`Parity_aov` gate it at thresholds (20/25) sized to its measured worst-case (~5.67/~10.08) so a *regression* beyond that residual still fails the suite, even though the residual itself is not eliminated (spec 008 Phase 3/US1, `tests/visual/parity-thresholds.md`).
- [x] **Displacement Parity (default behavior, 2026-08):** Raytrace now displaces by default when a `Displacement` shader is bound, matching reyes — previously it required an explicit `Attribute "trace" "displacements" [1]` opt-in (`ATTRIBUTES_FLAGS_DISPLACEMENTS` defaulted off; gating condition in `src/libshader/shading/shading.cpp:676-683`). The existing `Attribute "trace" "displacements" [0]` mechanism still opts a primitive *out* if needed. **This is a default-behavior change**, not a silent absorption — scenes relying on the old "raytrace never displaces unless asked" behavior will now see displacement unless they add the opt-out. Cross-hider parity gated by `Parity_displacement` (`tests/visual/CMakeLists.txt`).
  - Dicing/tessellation *levels* are still NOT shared between the two hiders (the checkbox's original ask). Reyes dices micropolygon grids by `ShadingRate` (`estimateDicing()`, `surface.cpp:334-371`); raytrace's `CTesselationPatch::intersect()` (`surface.cpp:634-780`) instead derives its adaptive resolution purely from ray-differential screen footprint (`requiredR = cRay->da * t + cRay->db`, with `da`/`db` set uniformly per-frame in `raytracer.cpp:600-679` from `CRenderer::dxdPixel`/`imagePlane`) — `attributes->shadingRate` never enters that formula. For `ShadingRate` at or near its default of 1 the two happen to converge to comparable density, but a scene using a non-default `ShadingRate` for performance saw raytrace ignore it entirely while reyes honored it, a latent parity gap; **spec 054 closed the shading half of it** (with `camerahits` `cells`, a camera hit is shaded on the grid REYES dices at that `ShadingRate`, and the footprint is `sqrt(ShadingRate)` pixels; the legacy `hits` value still ignores the rate). The *tessellation* raytrace intersects with still comes from the ray footprint, as before. Truly sharing one dicing-rate formula/tessellation cache between the two adaptive-resolution models is a substantially larger refactor (bordering on Option C's shared-grid territory) than this default-flip closes, and is not attempted here.
  - The parity test scene originally used the built-in `dented` shader (6-octave 1/f turbulence, `shaders/dented.sl`) but its high frequency content aliased into each hider's independently-computed dicing grid: reyes and raytrace tessellate the same sphere at slightly different parametric points, so even with both sides genuinely displaced the noise field sampled at those two grids diverges by about as much as the pre-fix "one side not displaced at all" bug did (~2.6-2.7/255 either way) — the metric could not tell the two cases apart. Fixed by giving the test its own low-frequency shader, `tests/shaders/probes/bump_lowfreq.sl` (single noise octave, large period), which both hiders' grids converge closely on; residual diff is now dominated by ordinary silhouette antialiasing (~2.3-2.7/255, 48-53/1200 blocks) vs. ~204/255 (240/1200 blocks) for a simulated regression — an ~80x separation, gated at threshold 6.
- [x] **Transparency Handling (closed, 2026-08, R3):** `opacityThreshold`, matte, and comp/non-comp AOV logic are now aligned through a single shared `CCompositor::composite()` (`src/ri/compositor.{h,cpp}`) — `CStochastic::rasterEnd`'s fragment-list walk and `CRaytracer`'s continuation-ray path (`CPrimaryBundle::postShade`) both populate a `CompositeSample` and call the same front-to-back "over" routine, rather than duplicating opacity/matte logic per hider. Gated by `Parity_transparency`/`Parity_matte`/`Parity_transparency-matte-aov` (spec 008 Phase 5/US3, T023-T036); deep-shadow map output is unaffected since the fragment-list data structure itself was not changed.

## The cell path (spec 054, 2026-11)

`Option "shadingrate" "string camerahits" ["cells"]` makes the raytrace hider shade a camera hit on the REYES grid of its surface (the *cell*): `CCellShader` (`src/ri/hiders/cellShading.h`) builds the surface's cell layout once with a capture
dicer, shades each (cell, time stratum) once through `shadeGridStratum` (`src/ri/hiders/gridShading.cpp`, the function REYES's strata shade through as well), and a hit
interpolates the cell's vertex outputs at its parameters (`hitParameters`, `src/ri/geometry/cellMap.h`). The parity of the two hiders on this path is measured with
the 8 x 8 block-average metric of `test_hider_parity` (macOS, 2026-11-26; thresholds in `tests/cellshading/CMakeLists.txt`):

| Pair | `hits` (legacy) | `cells` | Threshold |
|---|---|---|---|
| `Parity_flatshade` / `Parity_flatshade-cells` (matte teapot) | 2.73 | **2.16** | 20 |
| `Parity_aov` / `Parity_aov-cells` (the `N` AOV) | 6.98 | **6.98** | 20 |
| `hifreq` (a `checker` surface at 200 checks across the quad, `ShadingRate 1`; `Parity_hifreq-cells`) | **21.92** | **0.02** | **2** (lowered at the flip's threshold pause, T133) |

- The high-frequency pair is the evidence for the cell path: a pattern finer than a pixel aliases into REYES's grid, and the raytrace hits (`hits`) shade each point exactly, so the two hiders differ by 21.92; the cells give the raytrace hider the same grid and the same interpolation, and the difference is 0.02. `hifreq-raytrace.rib` is the
  `hits` twin; it is a measurement (`test_hider_parity` run by hand), not a registered test.
- The AOV pair's value is the same with both values (6.98): its floor is the static `drawExtraSamples` fourth-corner defect of the REYES rasterizer (GitHub #210, which interpolates a static micropolygon's extra samples with the wrong corner), which spec 054 does not fix.
- The flip's threshold pause (T133, maintainer, 2026-11-28) lowered `Parity_hifreq-cells` to 2 (0.02 measured at every seed; a reseeded render moves each hider by 0.72 to 0.80) and kept `Parity_flatshade-cells` and `Parity_aov-cells` at 20: the aov value cannot go below #210's floor, and flatshade keeps the threshold of its `hits` twin. The record is `tests/visual/parity-thresholds.md`, "Spec 054".
- A frame that is not static for shading shades at 17 time strata on reyes and on the cells (`frameShadingTime()`): the reyes emitter-motion probes (`AreaLightProbe_EmitterMotion-reyes-cells_*`) agree with the raytrace ones to every printed digit.

**Phase 7 findings (2026-11-28).** (1) The frame's "static for shading" decision missed a mesh whose vertices carry motion keys (a deforming `Patch`, `PatchMesh`, `NuPatch`, polygon,
subdivision or curve mesh): those are `CObject`s that hold their primitives' keys, not `CSurface`s, so the decision never asked them and such a frame was shaded at time 0 only, on reyes
and on cells. `CObject::moving()` (a virtual, default false) answers for them now; `Parity_motion-patches-deform-cells` (both hiders on `cells`) went from 64.14 to **0.80**, threshold 20
(`hits`: 11.11), and `ShadingTime_StaticDecision` covers every deforming kind. (2) A cell's grid includes vertices no camera ray sees (the far side at a silhouette, back-facing vertices);
a shader that traces from every point traces from those too, inward, to the ray-depth limit (the trace-request replay's 12 `gather()` requests became about 5 million). REYES shades the
same vertices; the cost is a known limit of the cell path, GitHub #279, open (`specs/054-shading-rate-all-hiders/issue-draft-hidden-vertices.md`, the text it was filed from).
(3) **GitHub #278**: a point shaded at time t now reads its coordinate systems at t: `getMatrix` answers the shutter-open key and, for a system that moves, the shutter-close key (services 2.7.0), and Shading blends them at each point's own shutter fraction (`CSpaceCursor`, `spaceCursor.h`), for the interpreter and the JIT, on every hider. Open limits: a parameter default written in a named space is converted once at bind; an all-uniform instruction is evaluated at the first point's time; a rotating camera is read along the chord. `ShutterSpace_*` (`-L cellshading`) pins it; `Visual_teapot-motion-reyes` and `-raytrace` have to be re-rendered (the marble now moves with the teapot).

## Possible Optimization

### Per-time-stratum motion bounds (implemented, 2026-07)

`motion-3-reyes.rib` (90° camera rotation over the full shutter) rendered in
~236 s wall / 455 s CPU while `motion-3-raytrace.rib` took 1.8 s. The cost was
structural, not tessellation: dicing sizes grids from the t=0 probe positions,
but every moving quad's raster bound must cover its **entire shutter sweep**, so
the stochastic rasterizer tested every sample in a quarter-circle band (10⁴–10⁵
samples per quad) with an expensive unproject→SLERP→re-project of 4 vertices per
test — and ~99.99 % of tests failed because a sample's fixed `jt` places the quad
elsewhere on its arc. The raytracer is O(#samples) regardless of motion
magnitude (each ray carries a stratified time; camera motion is one transform,
`motion::transformRay`, during intersection).

Fix: sample times are deterministically stratified by sub-pixel index
(`CStochastic::rasterBegin`), so `insertGrid` now samples each moving quad grid's
vertex raster positions at each stratum's endpoints + midpoint (19 times for
3×3 PixelSamples; capped at `RASTER_MAX_TIME_STRATA` = 16 strata) and stores
per-quad and grid-level bounds **per time stratum**. The rasterizer
(`stochasticQuad.h`, XTREME and SLOW_RASTER moving paths) culls each sample
against the bounds of the sample's own stratum (`CPixel::jtStratum`) before any
per-sample vertex deformation. Culling is conservative (±2-sample slack for time
jitter spill and polyline-vs-arc slack) and consumes no RNG.

Results (M-series macOS, 8 threads):

| Scene | Before | After |
|---|---|---|
| motion-3-reyes | 235.6 s wall / 455 s CPU | 18.2 s wall / 29.6 s CPU (13×) |
| motion-3-raytrace | 1.8 s | 1.8 s (unchanged) |

Side effect: the old full-shutter arc bounds were sampled at only
t = 0/0.25/0.5/0.75/1, under-covering the true arc between samples and silently
dropping legitimate hits; the denser stratum sampling recovers them, making
motion-3-reyes measurably closer to the raytrace ground truth (max block diff
131 → 81). The `references/motion-3-reyes.tif` reference was regenerated
accordingly.

### Pure-rotation inverse-sample fast path (implemented, 2026-07)

When the camera's relative shutter motion is a pure rotation
(`CRenderer::cameraRotationOnly`, i.e. `relTrans ≈ 0`), the raster-space motion
is a z-independent homography. Instead of forward-transforming 4 quad vertices
per (sample × quad), `rasterBegin` now inverse-rotates each sample's ray once
(`CPixel::xcentRot/ycentRot`) and the rasterizer tests the **static t=0 quads**
against the pre-rotated sample; the interpolated static depth is mapped to the
sample's time by `CPixel::zScale` (exact — for a rotation `z_jt = z0 / (R⁻¹·dir)_z`).
Applies to the MOVING (non-DOF) quad variants only; DOF+motion keeps the
stratum path because the aperture offset lives in the time-jt raster frame.

| Scene | Tiers 1–2 | + fast path |
|---|---|---|
| motion-3-reyes | 18.2 s wall / 29.6 s CPU | 8.1 s wall / 4.5 s CPU |

Total vs. the original 235.6 s: **29× wall, 100× CPU**. The residual wall time
is dominated by serial phases (parse, dice/insertGrid, bucket sync), not the
raster inner loop.

### Visual-test determinism caveat (measured, 2026-07; resolved by spec 039)

**Resolved by spec 039 (2026-10):** the per-thread jitter streams are gone; every camera and
shading draw is keyed by the sample's identity, so non-GI renders are bit-identical at any thread
or process count (the determinism sweep, `ctest -L '^determinism-sweep$'`). The irradiance cache
and the photon map were made deterministic by spec 040 (2026-11) and are swept too (the `gi-*`
entries). The original measurement:

The stochastic hider is **not run-to-run deterministic**: bucket→thread
assignment shifts the per-thread jitter streams, so extreme-blur speckle is a
different (equally valid) noise realization each run. Measured same-binary
run-to-run max 8×8-block diffs: motion-3-reyes ~79/255, camera-motion-huge-reyes
~70/255, camera-motion-small+dof-reyes ~64/255, camera-motion-small+dof-raytrace
~97/255. The visual-test thresholds for those four scenes were raised above
their measured variance (100/100/90/110) — at the default 20 they were
coin-flips regardless of code changes.

**Depth-filter avg/mid run-to-run differences (found 2026-08, diagnosed 2026-10-13, fixed by
`fix/stochastic-depthfilter-race`):** same-binary reruns of `depthfilter-avg-reyes.rib` /
`depthfilter-mid-reyes.rib` differed in 1024–4096 `z` pixels, even with `"jitter" [0]`; `-t:1` did
not. The 2026-08 note blamed a race in `rasterEnd`'s Stage-2 reduction at bucket-boundary pixels.
Measurement shows otherwise: `rasterEnd`'s buffers are private to the bucket, and the differing
pixels are whole 16×16 **background** buckets, never a finite depth. A bucket with nothing queued
takes `rasterEnd`'s `noObjects` early-out and writes `C_INFINITY` (1.00000002e30); a bucket with
objects queued but no visible surface sums sixteen `C_INFINITY` subsamples in float and lands one
rounding step higher (1.00000009e30). Which buckets have objects queued depends on thread timing.
`min`/`max` never sum, so they were never affected, and colour agrees between the two paths. The
fix clamps the avg/mid reduction at `C_INFINITY`; `DepthFilter_BackgroundExact_{avg,mid}` and
`DepthFilter_Determinism_{avg,mid}` (`tests/visual/test_depth_determinism.cpp`) guard it.

Measured at the same time (2026-10-13), and filed separately:

- **Midpoint depth on raytrace never finds a second surface ([#47](https://github.com/juvenal/openrender/issues/47)), fixed on `fix/raytrace-midpoint-depth`**
  (depth-only probe past the opaque hit, see BUGS.md).
  Original measurement:
  Raytrace's candidate list comes from the continuation-ray chain, which only continues through
  transparent hits, so its midpoint `z` is always `0.5·(z + clipMax)` ≈ 5e29. Reyes finds the back
  surface of two-sided geometry through `CPixel::zold` (an opaque `Sides 2` sphere: reyes 6,
  raytrace 5e29). With one surface, both hiders use `clipMax` (Pixie's convention, still to be
  confirmed and documented). `Parity_depthfilter-mid`'s threshold of 500000 hides the difference.
- **One-ULP colour variation at a few pixels ([#48](https://github.com/juvenal/openrender/issues/48)), resolved by the #50 fix**
  (equal-depth duplicate fragments from a sample on a shared grid edge, composited in thread-dependent
  order; see BUGS.md). Original measurement:
  With jitter off and float output (no dither), 1–2 pixels per frame take one of two values one
  float ULP apart, opaque or transparent, mostly on a bucket-boundary row; `-t:1` is bit-identical.
  Cause not yet known at the time (bucket queue order, first-touch dicing/shading, or
  alignment-dependent arithmetic were the candidates). It was the last known obstacle to
  bit-identical multi-threaded reyes output, after the per-thread jitter streams and the display
  dither: spec 039 removed both (camera samples from the sampler's slots; the 8-bit dither is a
  hash of pixel and channel), and the #50 fix removed the duplicate fragments. The sweep's
  multi-threaded reyes renders are bit-identical under sobol and pmj02 (405/405 each, 2026-10-20);
  under independent one scene (`csg-hero-stats-800-reyes`) showed a one-LSB difference at one pixel
  in one of three runs, the open grid-shading part of #61; it is disabled in the sweep like its 1600 sibling (Phase 10), after which all 404 enabled scenes pass under each sampler.

Measured on `fix/raytrace-midpoint-depth` (2026-10-13) with `test_depth_analytic`, which checks each
hider's `z` against exact ray-sphere depths at pixel centres instead of comparing the hiders:

- **Raytrace `z` is the distance along the ray ([#49](https://github.com/juvenal/openrender/issues/49)), fixed on the same branch** (camera z, `from.z + t * dir.z`).
  Raytrace matched the analytic ray length to every printed digit and reyes matched camera z, so
  every raytrace depth mode is `1/cos θ` too deep off-axis. The 500000 parity thresholds hide it.
- **Reyes coverage is not watertight at shared micropolygon edges ([#50](https://github.com/juvenal/openrender/issues/50)), fixed on `fix/reyes-watertight-coverage`**
  (`rasterEdge()`, shared with the zbuffer hider; see BUGS.md). The remaining reyes coverage errors
  come from grids diced at different rates meeting at T-junctions ([#51](https://github.com/juvenal/openrender/issues/51)).
  Original measurement:
  A sample exactly on an edge is counted by both quads or by neither, depending on orientation and
  rounding: transparent surfaces composite twice there, and midpoint depth reads the front surface
  or loses the back one. Only samples exactly on an edge are affected, which jitter-off renders hit
  along a centred sphere's diagonal meridians.
- **Reyes is accurate to its tessellation away from silhouettes:** under 5.4e-4 relative beyond 10%
  of a radius from a sphere's silhouette, up to 2.4e-3 within 5% (`ShadingRate 1`).

## Subdivision Surfaces (spec 010-full-subdivision-support)

`CSubdivMesh : CObject` / `CSubdivision : CSurface` already satisfy the
generic `CObject`/`CSurface` virtual-dispatch contract (`src/ri/object.h:
60-144`) by construction — no hider file contains a subdivision-specific
branch, and this feature's own regression check (FR-013,
`contracts/hider-invariant-contract.md`) verifies that stays true.

Cross-hider parity/status for subdivision-surface capability (motion blur,
the facevarying pointer-collapse fix, the new `facevaryinginterpolateboundary`/
`facevaryingpropagatecorners`/`creasemethod` tags, the crease-quality
non-reproduction writeup, `RiHierarchicalSubdivisionMesh[V]`, the Loop
scheme, and the removed debug-visualization hider/photon coverage) now
lives in its own document —
[SUBDIVISION_SURFACES.md](SUBDIVISION_SURFACES.md) — split out given the
size of the spec `010-full-subdivision-support` work (six user stories
across P0-P4). See that file for the full write-up.

## Blobby Implicit Surfaces (spec 015-blobby-implicit-surfaces)

The strongest parity position of any primitive here, and by construction
rather than by convergence work. A blobby's surface is derived **once**, at
`RiBlobby` time, into an ordinary `CPolygonMesh` handed to `addObject()`
(FR-022). No hider ever sees a field, a lattice, or a blobby-specific type —
they see a polygon mesh, so there is nothing for two hiders to disagree
about beyond what they already disagree about for meshes in general.

Coverage: **51 `Parity_blobby` pairings** over 27 scenes, plus 82
`Visual_blobby` registrations across REYES, ray-trace and z-buffer. Three
deviations from the usual two-pairings-per-scene, each deliberate:

- `blobby-offscreen` is visual-only. A parity test between two empty frames
  asserts nothing.
- `blobby-motion-translate` and `blobby-motion-grow` are **reyes↔raytrace
  only**. The z-buffer hider does no time sampling at all — it renders an
  ordinary sphere in the same frame equally unblurred — so a
  reyes↔zbuffer motion pairing would be asserting a hider limitation, not a
  primitive property. This matches every pre-existing motion pairing.
- `blobby-tolerance-default` and `blobby-tolerance-tight` are different
  framings rather than a before/after pair, so they are not compared against
  each other.

See [BLOBBY_SURFACES.md](BLOBBY_SURFACES.md).

## Solid Modeling / CSG (spec 013-solid-csg-operations)

CSG resolution happens in the geometry domain: `CSGTreeNode` composes captured
leaf objects and `csgBoolean` classifies intervals over ray spans, below the
hider contract rather than inside it. Operands reach the classifier through
the same generic `CObject` dispatch every primitive uses, which is why
quadrics, polygon meshes, NURBS, subdivision meshes and blobbies all work as
operands without per-hider integration.

Coverage: **17 `Visual_csg` registrations** — the three set operations across
all three camera hiders (9), plus a four-level nested tree, NURBS and
subdivision operands, object-instance reuse, two tolerance variants and two
interior/exterior selection scenes, all ray-trace only. Ten `CSG_*` unit
tests cover the boolean classifier and the tessellation paths directly.
`blobby-csg-difference` adds a blobby operand across all three hiders, and it
*does* carry parity pairings.

Two gaps here, both coverage rather than known divergence:

- **No `Parity_csg` pairings are registered.** The three set-operation scenes
  exist in reyes/raytrace/zbuffer triples and are individually pinned to
  frozen references, but nothing directly compares one hider's CSG result
  against another's. A direct comparison is strictly stronger than three
  independent frozen references, and the scenes to do it already exist.
- **Four malformed-input scenes are orphaned.**
  `csg-malformed-{bogus-operation,nested-in-primitive,procedural-in-primitive,unmatched-solidend}.rib`
  sit in `examples/rib/tests/` and are referenced by no test and no
  CMakeLists. They were presumably authored for the diagnostic paths and
  never wired up; as it stands they assert nothing.

## NURBS Trim Curves (spec 009-nurbs-trim-curves)

Trim classification is deliberately a *single* shared test rather than a
per-hider one: `CTrimTest` is built once per `CNURBSPatchMesh` and consulted
identically by the REYES dicer (`CPatch::dice()`) and the ray-tracer
(`CTesselationPatch`). The two hiders cannot disagree about which side of a
loop is trimmed, because there is one flattening and one odd-crossing test
between them. That is the same "converge by sharing the kernel" shape as
`CSampler`/`CCompositor` above, applied at the geometry layer.

Coverage: **9 `Visual_nupatch` registrations** — an untrimmed control, a hole
under both REYES and ray-trace, multiple loops, sense inversion, attribute
scoping, and three `malformed-*` scenes (non-positive weight, unclosed loop,
and an instanced trimmed patch). As with CSG, **no `Parity_nupatch` pairings
are registered**; only the `hole` scene exists in both hiders at all, and the
two are pinned to separate frozen references rather than compared. The
shared-kernel argument above is strong, but it is an architectural argument,
not a measurement — and it is exactly the kind of claim a parity pairing
exists to hold honest.
