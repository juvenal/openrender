# Research: ShadingRate in Every Hider (spec 054)

**Date**: 2026-11-23. **Base**: `master` at `b9dec4e5`, read in the worktree. Nothing was built or rendered for this stage. The one computation is
item R7, a Python evaluation of spec 057's closed forms:
`python3 -I specs/054-shading-rate-all-hiders/tools/predict_emittermotion.py specs/057-area-light-geometry/tools`. It renders nothing.

Sources read: CLAUDE.md (the Spec-kit agent rules; gotchas 13-19, 22-28, 31, 35-40 and 46); `DEVNOTES.md`; `DEVNOTES_DETAILS/{DOMAIN_BOUNDARIES,HIDER_PARITY,RENDER_ARCHITECTURE_REFERENCES}.md`
(D1, D2, D20, D28 and D30, §5.5, §8.1-§8.3); the constitution (1.5.0, Principle VIII).

Code read:
- `geometry/{surface.cpp,patchLayout.h,dicer.h,rayContext.h,object.cpp,polygons.cpp,patches.cpp,quadrics.cpp}`;
- `hiders/{reyes.cpp,reyes.h,raytracer.cpp,raytracer.h,trace.cpp,hider.h,shadingProducer.cpp,stochasticQuad.h,hiderAbi.hpp,sampler.cpp}`;
- `libshader/shading/{shading.cpp,situation.cpp}`;
- `state/frameParams.h`, `render/rendererClipping.cpp`, `render/rendererFrame.cpp`;
- `tests/arealight/CMakeLists.txt`, `tests/visual/arealight-probes.cmake`;
- spec 057's `tools/{gen_scenes.py,probe_expected.py}`.

Each entry has the form **Decision / Rationale / Alternatives**. An entry marked **(ASK)** is a recommendation, not a decision: it is listed in
plan.md and nothing is implemented on it until it is answered. On 2026-11-23 the maintainer approved Q1-Q8, Q16 and Q18-Q20 as recommended;
those entries are marked **(approved)**. Every decision is also checked against RISpec 3.2 in plan.md, "RISpec 3.2 conformance".

---

## R1. How the raytracer gets REYES's cells: capture the REYES dicing through a second `IDicer` (clarify item 5, FR-003, FR-011, FR-013)

**Decision.**
1. On the first camera hit of a surface in a frame, the raytracer calls that surface's own `dice()` with a capture dicer, `CCellDicer` (Hiders,
   implements `IDicer`). The surface is the leaf `CSurface` the ray reports in `cRay->object`.
2. `CCellDicer::drawObject(o)` dices `o` at once (REYES queues it in a bucket). `drawGrid(...)` records the grid (surface, `umin`, `umax`, `vmin`,
   `vmax`, `udiv`, `vdiv`) and ignores the snap. `drawPoints` records nothing. `probe()` is the displacement estimate, `shadeSurface(..., 3)`, the
   same call as `CReyes::probe`. `inFrustum()` is REYES's test (R12).
3. Everything that decides the cells is Geometry code that REYES already runs: `CSurface::dice` -> `CPatch::buildLayout` -> `CPatch::layoutNode` ->
   `CPatch::probe` -> `estimateDicing`, then `CPatch::dice` / `splitToChildren`. That covers the CSG seam clamp, the depth-of-field factor,
   `motionfactor`, `minSplits`, the division clamps, binary dicing, `CPatchLayout::finalize` and the eye splits.
4. The raytracer therefore gets the same leaves by construction. FR-003's "one shared function" is met by `CPatch::probe` itself. No
   raytrace-side rate exists (FR-061).
5. The recorded leaves form the surface's `CCellLayout` (data-model.md §3). It is built once per surface per frame and published with
   release/acquire.
6. Only the leaves a hit touches have their vertices shaded (R5). The layout is cheap because it only probes; REYES pays the same probes.

**Rationale.**
- `CPatchLayout` is built on a temporary root `CPatch` that `CSurface::dice` detaches when it returns (`surface.cpp:2534-2538`). There is no
  persistent per-surface layout to read, so the raytracer needs its own.
- Driving the unchanged dicer is the only way to get "the same split layout, the same divisions, the same vertex parameters" (FR-011) without a
  second copy of the split rules.
- A displaced surface keeps no layout (`CPatch::buildLayout` returns early). Its patches are probed recursively by `CPatch::dice` with
  `splitDirection(..., maxGridSize)`. The capture runs that same recursion, so displaced surfaces need no special case (R9).
- Bucket independence holds:
  - every split decision is a function of the patch's parameter range, its depth and the frame (`CPatch::probe` reads `dicer.frame()` and the
    attributes only);
  - `CReyes::drawObject`'s bucket and clip rejects decide whether a piece is *rasterized*, never how it splits.
- The capture does not apply those rejects, so it records a superset of the grids REYES draws. Hits land only in visible ones.

**Alternatives.**
- **A Geometry function that walks the layout and lists its leaves** (`CSurface::cellLayout()`). Rejected: it would be a second traversal of the
  split rules, which is the copy FR-003 forbids, and it would need its own displaced-surface path.
- **Lazy descent: probe only along the path that contains the hit.** For a displaced surface it re-probes only the ancestors of the hit's leaf.
  It is cheaper when a large displaced surface is hit sparsely.
  - Not chosen for undisplaced surfaces: `CPatchLayout::finalize` raises a leaf's divisions from its neighbours, so a single path cannot
    reproduce REYES's leaves.
  - For displaced surfaces it is equivalent, and it is offered as an optimisation if the cost measurement (R14) asks for it.
- **A raytrace-only dicing over the hit region, grouped by bucket**, as `RENDER_ARCHITECTURE_REFERENCES.md` §8.1 sketched. Rejected: the
  clarified spec requires REYES's grids (FR-011), and §8.1's own "to verify at plan" item, bucket independence, is answered by this entry.

**(approved, Q4) Who owns the per-surface layout.**
- Recommended: a hider-side map in the frame's cell shader, keyed by the surface pointer, with one `std::once_flag` per entry. Geometry gains
  nothing.
- Alternative: a `std::atomic<void *>` slot on `CSurface`. That gives faster lookup, but Geometry would hold a hider-owned object.

---

## R2. The hit-to-cell mapping, the tie rule and the per-hit fallback kinds (clarify item 5, FR-014, FR-063)

**Decision.**
- **Domain.** A hit's (u, v), as `CSurface::shade` writes it into the varyings, is the parameter `sample()` reads. REYES's grid vertices use the
  same parameter before `interpolate()` remaps it. A Geometry virtual converts the ray's (u, v) into that domain:
  - `CSurface::hitParameters(const CRay &, float &u, float &v) const`;
  - the default is the identity;
  - the one override known today is `CBilinearPatch`, below.
  The mapping is then generic and names no primitive kind.
- **Leaf lookup.** `CCellLayout` keeps its leaves in a dyadic tree that mirrors the splits (every split is at a midpoint, so leaf edges compare
  with `==`). A descent sends `u < mid` to the low child and `u >= mid` to the high child, and the same for v. A value on a shared leaf edge
  therefore goes to the upper/right leaf. Exceptions: u = 1 and v = 1 stay in the last leaf, and a NaN goes to 0.
- **Quad inside a leaf.** `i` is the largest index in `[0, udiv - 1]` with `gridParam(umin, umax, udiv, i) <= u`, compared against the *same*
  `gridParam` values the vertices are shaded at. The same rule gives `j`.
- **Weights.**
  - `s = (u - U_i) / (U_{i+1} - U_i)`, clamped to [0, 1]; `r` likewise.
  - Corners in grid order (`c = j * (udiv + 1) + i`, then `+1`, `+(udiv+1)`, `+(udiv+2)`), with weights `(1-s)(1-r)`, `s(1-r)`, `(1-s)r`, `sr`.
  - The value is evaluated in REYES's expression shape: `((a(1-s) + b s)(1-r) + (c(1-s) + d s) r)`.
- **Per-kind table** (each row gets a round-trip test, `CellMap_RoundTrip_<kind>`: `sample()` at the mapped (u, v) reproduces the hit's P within
  the kind's intersection tolerance):

| Kind (hit object) | Hit writes (`cRay->u, v`) | Domain conversion | Source |
|---|---|---|---|
| Polygon triangle (`CPolygonTriangle`) | `(u+v, u/(u+v))` of the Moller-Trumbore barycentrics | identity (NaN v at vertex 0 maps to 0) | `polygons.cpp:221`, `:257` |
| Polygon quad (`CPolygonQuad`) | local bilinear (u, v) | identity | `polygons.cpp:796` |
| Quadrics (sphere, cone, cylinder, disk, paraboloid, hyperboloid, torus) | `u/umax`, v normalised per kind | identity (to confirm per kind by the round trip) | `quadrics.cpp:294-3068` |
| Bicubic patch, NURBS patch (trimmed or not), patch-mesh pieces, subdivision faces | the tessellation's `umin + (u+i)*urg` in the surface's [0,1] | identity | `surface.cpp:1085`, `:1206` (`CTesselationPatch`) |
| Bilinear patch, analytic intersection (`CBilinearPatch::intersect`) | `u*uMult + uOrg`: the patch mesh's **global** parameter | `(u - uOrg) / uMult` (override) | `patches.cpp:295` |
| Blobby | its derived polygon mesh | as polygons | gotcha 46, HIDER_PARITY "Blobby" |
| CSG leaf | the leaf's own kind | as that kind (the region decides visibility only) | gotcha 13 |
| Instance, procedural | the expanded leaves | as their kinds | `delayed.cpp` |
| Implicit surface (`CImplicit`), DSO object (`CDLObject`) | no surface parameter (`dlobject.cpp:101` writes 0, 0) | none: per-hit fallback | own `shade()` |
| Points, curves | never hit (#195) | none: no hit, no cell | |

- **Per-hit fallback rule (FR-014), generic, with no kind test.** A camera hit is shaded per hit when either:
  - its surface's capture recorded no grid. This covers implicit surfaces, DSO objects, and any procedural whose leaves cannot be diced; or
  - its mapped (u, v) falls in no recorded leaf, i.e. in a node REYES culled. The cull can come from:
    - the frustum, for example a depth-of-field lens ray reaching past the pinhole frustum;
    - backface culling of every probe;
    - the eye-split cap;
    - trim rejection or a trim straddle at the eye-split cap;
    - `REGION_ALL_OUT`.

  The manual lists both cases. A counter (`stats.numCellFallbackHits`) records them.

**Rationale.**
- The table shows the parameterizations differ, but every row except the analytic bilinear patch already writes `sample()`'s domain. The
  generic rule and one virtual keep Principle VIII rule 3: there is no kind test in a hider.
- The half-open tie rule is deterministic and free of thread effects.
- Continuity: inside a leaf, colour is continuous across shared vertices, because both quads read the same vertex value. Across two leaves
  diced at different rates (a T-junction), REYES snaps *positions* only and shades each grid at its own parameters. The colour is
  discontinuous along that edge on REYES too, and the tie rule picks a side deterministically.
- **Open item (O1):** US2 scenario 2's continuity claim holds within a leaf and at equal-rate leaf edges, not at T-junction edges. Recorded,
  not chased.

**(ASK, Q11; filed as GitHub #224) The bilinear-patch parameter.** `CBilinearPatch::intersect` writes the global (u, v) while `sample()` reads the local one. The
per-hit raytrace path then samples a raytraced bilinear patch mesh with `uMult != 1` at the wrong place.
- This is a suspected pre-existing defect, to confirm by the round-trip test in the first phase and to search for in the issues before
  filing.
- 054 does not fix it: changing it would move option-off images (FR-050). The cell path converts through the override, which is correct
  either way.

**(approved, Q8) Hits in culled nodes.** Approved: per-hit fallback, as above.
- Alternative: probe a culled node on demand and shade a grid for it. This has no REYES counterpart, needs a Geometry entry point that skips
  the frustum test, and would make the cell set depend on hits.

**Alternatives.**
- A per-kind switch in the hider: rejected (Principle VIII rule 3).
- Nearest vertex instead of bilinear: rejected (R5).
- Tie to the lower/left cell: equivalent in effect. Upper/right matches `[min, max)` intervals, and the root's closed edge is the one
  exception.

---

## R3. The Option (clarify item 1, FR-050, FR-053) (approved, Q1)

**Recommendation.** `Option "shadingrate" "string camerahits" ["hits" | "cells"]`.
- The default is `"hits"` until the flip phase and `"cells"` after it. `"hits"` stays one release as the documented legacy value (FR-053); its
  removal is a later change.
- One value per frame, read at frame begin and copied into `FrameParams` (R13).
- Reyes and zbuffer always shade cells (their dicing and grid shading are unchanged). *(Superseded by NQ7: since RQ3 the Option also gates reyes's time strata (zbuffer has none: RQ5) for frames not static for shading; with `hits` they keep the starting tree's model.)*
- Errors follow `Option "arealight"`:
  - an unknown token is `CODE_BADTOKEN` "Unknown shadingrate option: ...";
  - an unknown value is `CODE_RANGE` naming the value, and the setting is left unchanged;
  - never `CODE_LOG` (US4 scenario 3).
- The four layers (CLAUDE.md "Attributes system", gotcha 22):
  - the token in `ri.h`/`ri.cpp`, `common/riVocabulary.h` and `riTokens.cpp`;
  - the branch in `RiOptionV`;
  - storage and query in `COptions` (`"shadingrate:camerahits"` for `option()`);
  - pre-declaration in `initDeclarations()` and in the standard session;
  - plus the `ribOut` round trip.

**Rationale.**
- The namespace says what the setting means: how `ShadingRate` applies to camera hits. It is not a hider parameter (FR-050) and not a
  frequency switch: the values select where camera hits are shaded, not how often.

**Alternatives.**
- `Option "shade" "string camerahits"`: reuses the `"shade"` namespace of `Attribute "shade"`, but sits next to `camerahitmode`, which means
  something else. Not recommended.
- `Option "hider" "string shading"`: rejected, because it reads as a hider parameter (FR-050).
- An integer flag: rejected, because it cannot name a legacy value.

---

## R4. Motion: what "something moves" means, the frame-or-cell scope, the strata and how they relate to REYES (clarify item 2, FR-017) (approved, Q2 and Q3)

**What REYES does today** (`reyes.cpp:996-1113`, `stochasticQuad.h:80-158`):
- A static grid is shaded once, at time 0 (`BEGIN_SAMPLE`).
- A moving grid (`OPTIONS_FLAGS_SAMPLEMOTION` and `object->moving()`) is shaded twice, at 0 (`BEGIN_SAMPLE`) and at 1 (`END_SAMPLE`). The
  rasterizer lerps every output, colour, opacity and each extra sample, by the sample's time `jt`: `x0 (1 - jt) + x1 jt`.
- Both shadings use the same keys: `fillPointKeys` has no time term (`shading.cpp:1039`).

**Recommendation, the definition (Q2, approved; superseded by the proposal NQ1 after RQ3, research R16): whole frame, shutter-based.** "Something moves" means the frame samples motion:
`OPTIONS_FLAGS_MOTIONBLUR` (shutter open != close) and `OPTIONS_FLAGS_SAMPLEMOTION`, read from `geometryFrame().flags`. In such a frame every
cell is shaded per time stratum. Otherwise every cell is shaded once, at time 0, as REYES does.
- Rationale:
  - A per-cell test (`object->moving()`) misses a static receiver lit by a moving emitter or shadowed by a moving occluder, which is exactly
    what FR-017 must keep integrated.
  - A content test ("any moving object or camera") cannot be decided at frame begin: `FrameParams` is built in `beginFrame()` at
    `WorldBegin`, before any object exists, and a procedural expands its contents during rendering. A decision taken at that point would be
    thread-order dependent.
- Cost: a static scene that sets `Shutter 0 1` pays the strata. That is documented, and it is the user's own choice of shutter.
- Alternative: shutter-based **and** `FrameParams.camera.hasMotion` **or** a per-frame "a moving object was added" flag that the core sets in
  `addObject`. This is cheaper for static scenes with an open shutter, but it needs a new core-to-hider channel and still misses moving
  procedural contents.

**Recommendation, the strata (Q3): K = 16 strata.** The cell is shaded at the K + 1 stratum boundaries `t_k = k / K`, which include REYES's own
two times, 0 and 1. A hit at time `t` lerps between its two bounding times in REYES's form (`k = min(floor(tK), K - 1)`, `f = tK - k`,
`x_k (1 - f) + x_{k+1} f`).
- K = 1 is exactly REYES's moving-grid rule; K = 16 equals REYES's own cap on time strata for motion bounds (`RASTER_MAX_TIME_STRATA`,
  HIDER_PARITY.md).
- `t_0` uses `BEGIN_SAMPLE` and `t_K` uses `END_SAMPLE`, as REYES does. The inner times pass neither flag, so `sample()` interpolates at the
  varying time, as a ray hit does.
- Keys *(superseded by NQ3: only `k = 0` takes the cell rule; `k = 1..16`, time 1 included, take `cellKey(..., k)`)*: `t_0` and `t_K` take the unchanged cell rule (REYES's keys at its two shading times; FR-011 bit-identity at both). The inner time `k`
  takes `cellKey(id, u, v, k, frame, seed)` and a batch key mixed with `k`. The hider writes these through the existing `pointKeysFromRays`
  path, so Shading is untouched (R10).
- The number of shadings per cell per frame is 1 in a static frame and K + 1 = 17 in a motion frame. It does not depend on `PixelSamples`
  (D20: `PixelSamples` is visibility only).

**Why K = 16 (prediction R7):**
- On the three `AreaLight_EmitterMotion` raytrace probes, the trapezoid rule with K = 16 has a bias of at most 0.05 of the tolerance and a
  margin of 4.4 to 4.8 standard deviations.
- K = 8 gives 3.2 to 3.5 sd, and K = 1 (REYES's rule) only 0.7 to 1.6 sd.
- The memory cost scales with K + 1 (R14).

**Alternatives.**
- K = 8: half the cost, 3.2 sd margin.
- K = `min(16, nx * ny)`: tracks the visibility time strata, but ties shading to `PixelSamples` against D20.
- Midpoint strata (K shadings at `(k + 0.5)/K`, piecewise constant): no relation to REYES's times, and a slightly larger bias at equal K
  (R7 table).
- An Option for K: possible, but it is a second knob the spec did not ask for.

**(Q3a, superseded by NQ3) Keys at `t_K`.** Approved: REYES's keys, as above. The alternative, a distinct key for `t_K`, decorrelates the end point at the
cost of FR-011's bit-identity at time 1.

---

## R5. Interpolation: parametric bilinear against REYES's screen-space interpolation (clarify item 4)

**Decision.** Bilinear in the quad's parametric (s, r) of R2, in REYES's expression shape, applied to every shaded output.

**RISpec 3.2 §4.2.8.** `ShadingInterpolation "smooth"`, the default, asks for interpolation without fixing a formula, so this conforms. Under
`"constant"` the standard asks for one value per region. No hider honoured that when this was written (`RiShadingInterpolation` was a no-op; #204 has since landed on master, `4ee81900`, with the v0 corner: the grid vertex (i, j)), which is plan.md RQ1:
the recommendation is a fix on master for all hiders, after which the mapping gives `"constant"` the weights `(1, 0, 0, 0)` on the quad's
`(i, j)` corner.

**Rationale.**
- REYES's rasterizer interpolates in screen space: it inverts the projected quad at the sample position, affine and not perspective-correct.
- The two forms agree to first order. They differ by the projective distortion across one micropolygon: about `dz/z` over a quad of
  `sqrt(ShadingRate)` pixels (1e-3 for a 1-pixel quad at depth 10 tilted 45 degrees), times the colour change across the quad.
- At the 8 x 8 block-average metric this is far below any threshold (20 to 40 out of 255).
- The parametric form is the one FR-063 and spec 042 need (weights of corners in parameter space). It is continuous across shared vertices
  and does not depend on the lens or the time of the visibility sample.
- The residual is measured, not chased (spec Assumptions): `CellInterp_TiltedPlaneResidual` compares the parametric weights with the
  inverse-bilinear screen-space weights of the same hit on a tilted plane, and records the largest colour difference.

**Alternative.** Inverse bilinear in screen space: project the four vertices' displaced P and invert at the hit's film position. This is closer
to REYES, but it needs the camera projection in the hider, its answer depends on the lens point and the ray time (REYES scatters vertices per
sample), and it gives 042 screen weights, not parametric ones.

**(approved, Q5; spec.md amended) FR-061's wording.** FR-061 lists "interpolation" among the machinery "implemented once and shared by reyes and raytrace".
REYES's interpolation is the rasterizer's macro set (`stochasticQuad.h`), and FR-061 also requires REYES byte-identical. The two cannot both
hold if the rasterizer is rerouted.
- Recommended reading: the shared parts are the dicing, the rate and the grid shading (R6). The interpolation is the FR-063 mapping, owned
  by Geometry and used by raytrace and later by 042. REYES's rasterizer interpolation stays.
- This is flagged for the maintainer, not decided.

---

## R6. One grid-shading function for REYES and raytrace (FR-061, FR-012)

**Decision.**
- A new protected `CHider::shadeGridVertices(surface, udiv, vdiv, umin, umax, vmin, vmax, time, up, displaceOnly)` in a new
  `hiders/gridShading.cpp`. It writes the grid's u, v and time with `gridParam` and calls `shadeSurface(..., SHADING_2D_GRID, up, displaceOnly)`.
- `CReyes::shadeGrid` replaces its four inline loop-and-call pairs (`reyes.cpp:996-1037`, `:1051`, `:1083-1094`, `:1105`) with calls to it.
- REYES's bytes cannot move: the same stores feed the same call.
- The function also calls an optional test observer (`setGridShadeObserver`) after a full shading, with the grid's identity, its time index
  and the varyings. That one seam lets a test compare REYES's and raytrace's vertex outputs (SC-002).

**Rationale.**
- It is the only part of grid shading that both hiders need: REYES keeps projection, snaps, `copySamples`, flags and the transparency test.
- The observer lives in Hiders, so Shading's observer and `fillPointKeys` stay untouched.
- It is placed in a new file, not in `shadingProducer.cpp`, which spec 035 may edit.

**Alternative.** Leave REYES's loops and copy them into the raytrace side: rejected (FR-061).

---

## R7. Prediction for spec 057's `AreaLight_EmitterMotion` raytrace probes (clarify item 3, FR-017a)

**Method.**
- Model: the scene's 8 x 8 orthographic frame, with the cell equal to the pixel (a 2 x 2 plane at `ShadingRate 1` dices 8 x 8; to be
  confirmed by the cell report).
- 64 hits per pixel at the subpixel centres (`jitter 0`), with times `(row * 8 + col + 0.5) / 64` (`sampler.cpp:89`).
- Each corner and time is an estimator with 16 light draws. Its mean and sigma are spec 057's closed form (`probe_expected.pixel_value`)
  for the translated emitter.
- The pixel is the mean over its hits of the bilinear (corner) and time-lerp (stratum) weights. The variance is the sum of squared weights
  times sigma squared over 16.
- The draws at `t_0` and `t_K` are treated as independent, though they share keys; that makes the model slightly optimistic for the
  trapezoid.

**Result** (tolerance from the scene header; "margin" = (tolerance - |bias|) / sd):

| Probe | Expected | Tol. | Today (per hit) | Trapezoid K=8 | **Trapezoid K=16** | Midpoint K=16 | K=1 (REYES rule) |
|---|---|---|---|---|---|---|---|
| (6, 7) | 1.075723 | 0.056532 | bias +0.0011, 5.3 sd | +0.0018, 3.4 sd | **+0.0017, 4.7 sd** | +0.0021, 4.1 sd | +0.0241, 1.2 sd |
| (5, 7) | 0.975349 | 0.046073 | +0.0000, 5.5 sd | +0.0007, 3.5 sd | **+0.0007, 4.8 sd** | +0.0010, 4.3 sd | +0.0114, 1.6 sd |
| (7, 7) | 1.177219 | 0.069583 | +0.0028, 5.1 sd | +0.0035, 3.2 sd | **+0.0032, 4.4 sd** | +0.0036, 3.9 sd | +0.0428, 0.7 sd |

**What carries these numbers.** They come from a model, not a measurement. Two assumptions carry the margins:
- The receiver is one `CPolygonQuad` diced 8 x 8, with the cells on the pixels.
  - The first half is confirmed: a single 4-vertex `Polygon` goes through `createQuad` (`polygons.cpp:1615-1618`).
  - The 8 x 8 dicing is to be confirmed by the cell report in phase 2. A different division changes the weights, not the conclusion.
- The draws at `t_0` and `t_K` share keys, so the trapezoid margins are slightly optimistic.

The qualitative result is robust: K = 16 integrates and K = 1 does not. The exact sigma margins are not.

**Prediction.**
- With K = 16 the three probes keep asserting the closed-form time average and pass, with a 4.4 sd worst margin.
- Their images change: a different noise realization, from cell vertices instead of pixel samples.
- `AreaLight_EmitterMotion` (moving differs from static) and `_ThreadIdentity` keep passing. `_GridTime` (reyes and zbuffer) is untouched.
- With K = 1 the (7, 7) probe would fail about one time in four. That is FR-017's reason to integrate.
- The prediction is checked in the motion phase with the Option on, before the flip. A failing probe there is the FR-017a finding: it is
  reported, never re-captured or widened.

**Other recorded checks of 057.**
- The 113 static raytrace probe registrations use `PixelSamples 1 1`, and tolerances "the same on every hider".
- Their REYES twins pass at the same tolerance with the same corner interpolation, so the predicted outcome is "pass, value moves".
- The line-up records each one.

---

## R8. AOVs and non-interpolable types (clarify item 6, Edge Cases)

**Decision.** Every extra channel is interpolated bilinearly, as colour is. There is no nearest-vertex rule.

**Rationale.**
- REYES's `drawExtraSamples` (`stochasticQuad.h:81-112`) lerps every extra float whatever the channel's type, so FR-011 asks for the same.
- Display channels are float based (float, color, point, vector, normal: `numExtraSamples` floats per vertex). No string or integer channel
  reaches a display.
- The non-composited channels keep their compositing rule (`CCompositor::compositeNonComp`). It runs after interpolation in both hiders,
  unchanged.
- A per-object constant such as an id interpolates to itself within a rounding step, as on REYES.

**Finding (read in the code; confirm by a test; filed as GitHub #210 on 2026-11-23; not fixed here, ASK Q12 reduced to the SC-003 bound).**
- In the static (no motion) branch of `drawExtraSamples`, the fourth corner is `s3 = v2 + 10` (`stochasticQuad.h:106`).
- The static colour and opacity macros that run in the same `drawPixel()` read `v3c = v3 + 3` (`stochasticQuad.h:253-261`, `:294-303`).
- The moving branch of `drawExtraSamples` reads `s3 = v3 + 10` (`:88`).
- Colour and AOVs therefore use different corner sets for the same quad and the same (u, v) in static frames only.
- If confirmed, REYES interpolates every AOV with the wrong fourth corner in static frames, which inflates `Parity_aov`'s cross-hider residual
  (today 10.08 against a threshold of 25).
- 054 must keep REYES byte-identical (FR-061), so it cannot fix it. SC-003's "Parity_aov strictly below" is then bounded by the defect.

---

## R9. Cells on displaced surfaces (clarify item 7)

**Decision.** There is no special case. The capture dicer runs `CPatch::dice`'s no-layout branch, as REYES does.
- `CPatch::probe` runs per patch range, including the displacement estimate through `IDicer::probe`.
- `splitDirection(udiv, vdiv, maxGridSize)` splits until the leaf fits.
- There is no `finalize` nesting and no snaps.

The leaves are a function of the patch range, the attributes (`maxDisplacement`, the displacement shader's estimate) and the frame, so the
raytrace leaves equal REYES's.

The cell's vertex P is the displaced position, as on REYES. The hit's position and `z` stay the intersection's, against the raytracer's own
displaced tessellation (FR-004, FR-016). Colour and depth can disagree by up to a cell's displacement error (spec Edge Cases).

**Test.** `CellSet_Displaced`: a displaced sphere framed to fill the image. The raytrace cell set equals REYES's (R11). The test checks that the
probe's displacement estimate is deterministic (its keys come from the cell rule with `report = false`).

---

## R10. Where the cell grid is shaded: an isolated shading state inside `traceGroups` (FR-010, FR-012, FR-030, FR-040)

**Decision.**
- `CHider::traceGroups` gains one branch at its shading call (`trace.cpp:210`). It is taken when the bundle is the one the raytracer marked
  as its camera bundle (`cellBundle == bundle`) and `frameParams().cameraHits == Cells`. It covers the primary rays and their transparency
  continuations at depth 0. Every other bundle is unchanged.
- The branch calls `CCellShader::shadeHits(*this, object, numShading, rays, varying)`. That call:
  1. maps every hit to its cell (R2);
  2. shades the chunk's fallback hits first, through the existing path (`pointKeysFromRays`, the chunk's batch key, the scaled differentials
     of R11), and copies their outputs aside;
  3. ensures every needed (leaf, time) entry is shaded, inside `saveShadingState()` / `restoreShadingState()`;
  4. writes Ci, Oi and each channel's `varying[outType]` slots for every hit, in ray order;
  5. lets the existing `bundle->postShade(numShading, rays, varying)` composite.

  `CPrimaryBundle::postShade` reads only Ci, Oi and the channel slots (`raytracer.cpp:222-333`).
- **Isolation.** Grid shading and layout probes run in a fresh state (`CShadingContext::saveState()` takes one from the free list,
  `shading.cpp:1803`), as `shadeVolumeSegments` does, so the chunk's varyings, keys and batch key are not overwritten.
- **Keys and batch.**
  - The grid takes the cell rule (`fillPointKeys`, `pointKeysFromRays` FALSE) and REYES's batch key from its parametric origin (FR-030).
  - `fillPointKeys` resets the irradiance batch, so a grid is one batch, as on REYES (FR-040; gotcha 37).
  - Inner time strata use the hider-written keys of R4.
- **Classification.** `shadeSurface(..., SHADING_2D_GRID, ...)` lands on the situation table's row 1 (`situation.cpp:84`: a grid, camerahitmode,
  ray type None), the same row as REYES's grid. Depth is 0, so the atmosphere runs as on REYES.
- **Publication (FR-012, the #127 pattern).**
  - Each (leaf, time) entry has a mutex and an `std::atomic<int>` state.
  - The fast path is an acquire load of "ready". Otherwise the thread locks, re-checks, shades into the entry's buffer, stores "ready" with
    release and unlocks.
  - The per-surface layout uses `std::call_once`, which carries its own synchronisation.
- **Deadlock invariant.** A thread waits on an entry only from the depth-0 branch, before it shades anything. Grid shading can trace only
  secondary rays (depth >= 1), which never take the branch. No thread holding an entry's lock ever waits on another entry, so no cycle
  exists.
- **Determinism.** A grid's result depends only on the surface, the leaf, the time, the frame and the seed:
  - keys by cell;
  - the irradiance cache read-only within the frame (spec 040);
  - the photon map pure.

  Which thread or ray shades it first cannot change it (FR-012, FR-031). Under `-P:N` two servers may shade the same cell and obtain identical
  values. Duplicate irradiance records are deduplicated by key at the client's commit, as for a REYES grid straddling two servers' buckets.

**Alternatives.**
- Shade in the chunk's own state and write results last: rejected, because the layout probes and grid shading reset `numVertices`, keys and
  batch fields that the fallback sub-call and the next chunk depend on.
- A new `IShadingProducer`-style entry in Shading: rejected, because it would touch spec 035's files for no gain.

---

## R11. The footprint (FR-015, FR-020, FR-021)

**Decision.**
- **Cell path.** The grid's du/dv come from Shading's grid branch (`shading.cpp:1407-1476`, `dest = shadingRate * dxdPixel / imagePlane * |I|`,
  with `I = P` for perspective). The derivative builtins are the grid finite differences. Both are REYES's, by construction. No code changes.
- **Per-hit fallback for camera hits** (Option `cells` only).
  - The hider multiplies each fallback ray's `da` and `db` by the hit surface's `attributes->shadingRate` for the shade call and restores
    them after, so that `CSurface::shade`'s `du = da t + db` is `sqrt(ShadingRate)` pixels.
  - `CImplicit` is shaded 0-D (oddity 3, no derivatives), so the scaling has no effect there; the manual says so.
- **Secondary hits.** Their ray differentials are untouched, because their bundles never take the branch.

**Rationale.** It meets FR-020 without a Geometry or Shading change and is inert with the Option off.

**Alternative.** Pass a scale through `CSurface::shade`: rejected, because it would be a Geometry interface change for a hider decision.

---

## R12. REYES's frustum test from a second dicer, with no new allowlist line and no new metric (FR-060, SC-008) (approved, Q18: option b)

**The constraint.** `CPatch::probe` calls `dicer.inFrustum()`. REYES answers with `CRenderer::inFrustrum` (`rendererClipping.cpp:111`, the
four planes `leftX` ... `bottomD`) from `reyes.cpp`, under DB-011's allowlist line 78. A new hider file naming it would add a line and raise
the Hiders `CRenderer::` metric.

**Recommendation (b): move the planes into `CGeometryFrame`.**
- Add `CGeometryFrame::frustum`, the eight plane coefficients copied by the core in `beginFrame()`; the planes exist by then, and
  `CGeometryFrame` is built after them (`rendererFrame.cpp:99`).
- Add a header-only Geometry `inFrustum(const CGeometryFrame &, bmin, bmax)` with `CRenderer::inFrustrum`'s expression copied operator for
  operator.
- `CReyes::inFrustum` and `CCellDicer::inFrustum` both call it.
- This retires `reyes.cpp -> CRenderer::inFrustrum` (one DB-011 line; the Hiders metric falls by one). Constitution rule 8 asks for such
  reductions ("SHOULD reduce one when it touches the affected area").
- SC-008's "allowlist and metrics unchanged" then reads "not grown; lowered by one", and the maintainer must accept that wording.
- Guard: `Geometry_FrustumEquivalence` compares the two functions on 10^5 random boxes, plus the byte-identity oracle on every REYES scene.

**Alternative (a): `static int CReyes::frustumTest(...)`, defined in `reyes.cpp` around the existing call.** The cell dicer calls it. No line
or metric moves, and the raytracer depends on a REYES static. This is the minimal path if the maintainer prefers SC-008's literal wording.

---

## R13. How the hider reads the Option and the frame values (FR-060)

**Decision.**
- `FrameParams` (Graphics State) gains `cameraHits`, an `enum class CameraHitShading { Hits, Cells }`. The core's `beginFrameParams()` copies
  it from `COptions`, so the hiders read it through `frameParams()` with no `CRenderer::` symbol.
- The cell shader reads `maxGridSize` and the motion flags from `geometryFrame()`.
- It reads the channel layout (`sampleOrder`, `numExtraChannels`, `numExtraSamples`) from the `CPrimaryBundle` fields that `raytracer.cpp`
  already fills (`raytracer.cpp:392`).
- Every value comes through an existing allowlisted reference or a domain interface.

**Alternative.** A bit in `COptions::flags`, read through `CGeometryFrame::flags`. It needs fewer fields, but puts a shading choice into
Geometry's frame value.

---

## R14. Cost, memory and the performance budget (clarify item 2 "measured cost", SC-007) (ASK, Q9 and Q10)

**Nothing was measured at this stage** (no build). Measurement is task work: phase 0 records the baseline, the motion phase records the cost.

**Model.**

| | Raytrace today | Cell path |
|---|---|---|
| Shader runs per pixel area, static frame | `nx * ny` (64 at 8 x 8) | `1 / ShadingRate` (about 1 at rate 1) plus vertex overhead `(udiv+1)(vdiv+1) / (udiv vdiv)`, about 1.1 to 1.3 |
| Same, motion frame | `nx * ny` | `17 / ShadingRate` (K = 16) |
| Extra work | none | one layout per hit surface (REYES's probe cost), one map lookup per hit, one bilinear blend of `6 + E` floats per hit (E = `numExtraSamples`) |

At 8 x 8: about 50 times fewer shader runs in static frames and about 3.8 times fewer in motion frames. At 3 x 3: about 7 times fewer
static, about 1.9 times **more** in motion frames.

**Memory.**
- A shaded entry keeps `(udiv+1)(vdiv+1) * (6 + E)` floats per time. Entries live for the frame: FR-012 allows one shading per grid per time,
  so nothing is evicted.
- The worst case is a frame fully covered at rate 1: about 1.2 vertices per pixel, 40 bytes per vertex (E = 4).
  - 1920 x 1080: about 100 MB static and about 1.7 GB in a motion frame (17 times).
  - Test scenes (at most 640 x 480): about 15 MB static and about 250 MB motion.
- REYES frees grids per bucket, so this is a real difference at film resolution.

**Recommended budget (Q10), to be confirmed after the phase 0 baseline:**
- a shading-dominated static raytrace scene at 8 x 8 and rate 1: at least 3 times faster than today;
- the motion version: no slower than today;
- the sparsely hit large object: no more grids shaded than REYES draws (SC-007);
- peak memory recorded, not budgeted.

**Q9 (memory).** Accept frame-lifetime entries, or allow eviction with re-shading? Re-shading is deterministic, so images would not change,
but it breaks FR-012's "at most once per frame" and needs a spec change.

---

## R15. The line-up and the flip (FR-051, US5)

**Decision.**
- A tool, `specs/054-shading-rate-all-hiders/tools/lineup.py`, renders every raytrace scene file under `examples/rib/tests` and every scene a
  determinism, parity, GI, area-light, volume or shading-contract test names. It renders each **twice with the same binary**:
  - once with a prepended `Option "shadingrate" "camerahits" ["hits"]` (byte-identical to the starting tree by the inertness oracle);
  - once with `["cells"]`.
- It computes the 8 x 8 block-average difference with the visual suite's own metric.
- It writes `lineup.md`: scene, test(s), hider, difference, the old threshold, a class (`unchanged`, `within noise`, `changed`), the proposed
  reason from the closed list (contracts/lineup.md) and the action.
- No reference moves until the maintainer approves. Then each approved reference is re-rendered once and recorded in
  `rerendered-references.md` with its reason.
- Recorded, non-image artifacts that the flip can move are listed and handled the same way:
  - the spec 026 trace replay (all 8 replay scenes are raytrace);
  - the situation-table scenes `sit_row3_raytrace_*`, which assert row 3 (a per-hit camera hit) and become row 1 grids;
  - spec 040's GI recordings and caches (6 raytrace scenes in `tests/gi_determinism/scenes`);
  - spec 039's occlusion golden;
  - `Motion_Replay_*`, if a recording session renders raytrace motion; to check at phase 0.

**(ASK, Q14)** Whether the `sit_row3_raytrace_*` situation scenes and the trace-replay scenes pin `"hits"` (they test the per-hit path, which
stays for the fallback kinds and the legacy value) or are re-recorded on `"cells"`. Recommended: pin `"hits"` for `sit_row3_*`, because they
assert a row of the table, and re-record the trace replay.

**Sequencing.**
- The baseline of the line-up and of the inertness oracle is taken on the tree after the master sync (the #199 and #200 changes move `.slo`
  images).
- If master moves after the line-up, the line-up is re-taken on the synced tree before any reference moves.

**CPU estimate** (every job through `cpujob`, `-j4` at most, sweeps at `-j2`; figures from 057's validation: the everyday run about 300 s of
test time at `-j4`, the sweep about 13 min on macOS and 26 min on Linux):
- Line-up: about 600 to 700 renders (two per scene), mostly small, at `-j2`: about 40 to 60 min.
- After approval:
  - re-render: about 10 min;
  - the everyday run: about 8 min wall;
  - the sweep: about 13 min;
  - the Linux build and the same runs: about 25 + 12 + 26 min, one remote chain at `-j2`.
- The flip phase costs about 1.5 to 2 h of macOS and about 1.1 h of Linux `cpujob` time.
- The earlier phases each need an incremental build (5 to 15 min at `-j4`) and the everyday run. The inertness phases also need the sweep.
- The whole spec comes to about 8 to 10 h of macOS and about 3 h of Linux `cpujob` time. *(Superseded by plan.md "Resources", re-derived 2026-11-23 with the oracle costed: about 28 to 29 h and 8 h.)*

**Disk** (about 8 GB free):
- the worktree build tree: about 2.8 GB (the main checkout's is 2.8 GB);
- line-up images (two renders plus a difference map per scene, about 60 to 200 KB each): about 150 to 300 MB, written outside the build tree (`lineup.py --images <dir>`) and deleted after the
  re-render (Q20, approved option B);
- re-rendered references: about 5 to 8 MB churn in `examples/rib/tests/references` (raytrace references total 5 MB today);
- sweep outputs: about 250 MB transient.

Total: about 3.3 GB. If 035 and 043 keep build trees of their own at the same time (about 2.8 GB each), the three together exceed the free
space. That is a maintainer decision (plan.md, Resources).

---

## R16. REYES over the shutter (RQ3, #196; added after the RISpec review; zbuffer excluded by RQ5)

**RQ5 (2026-11-23): zbuffer keeps time 0.** RISpec 3.2 §6 uses the t0 transformations, geometry and shading parameters where motion blur is not supported, and zbuffer supports none. The zbuffer clauses below (the average, the zbuffer probes) are withdrawn.

**The maintainer's answer (2026-11-23).** #196 is fixed by 054. REYES shades over the shutter with the raytrace cell path's
K = 16 strata: one mechanism for the hiders that support motion blur (RISpec 3.2 §6; the project's rule that motion effects are implemented once).

**What REYES does today** (read in the code):
- `CReyes::shadeGrid` shades a grid at time 0 (`BEGIN_SAMPLE`). Only when `OPTIONS_FLAGS_SAMPLEMOTION` and `object->moving()` hold does it
  shade the grid again at time 1 (`END_SAMPLE`) (`reyes.cpp:996-1113`).
- `copySamples` writes stage 0 or 1 at a stride of `numExtraSamples + 10` per stage.
- The moving rasterizer macros blend every output by the sample's `jt`: `x0 (1 - jt) + x1 jt` (`stochasticQuad.h:80-158`, colour, opacity
  and extras). The static macros read stage 0 only.
- zbuffer samples no time (HIDER_PARITY.md, "Blobby").

**Design** (plan.md, "REYES over the shutter"; open choices NQ1-NQ10):
- Strata `t_k = k/16` through `CHider::shadeGridVertices`, the same function and the same keys as the raytrace cells (data-model.md §6).
- **Visibility unchanged.** Positions stay at shutter open and close, linear. The strata change only the shaded values.
- **Values.** Stages 0 and 1 hold `t_0` and `t_16`. A per-vertex block holds `t_1` .. `t_15` (NQ5). The moving macros blend strata `k` and
  `k+1` around `jt`.
- **Grids whose positions do not move**, in a frame that is not static for shading, take the moving path with equal positions (NQ4).
- **zbuffer**: unchanged, time 0 (RQ5; the trapezoid average of NQ6 is withdrawn).

**Q2 revisited.** The shutter-only test would shade every open-shutter frame at 17 times. The suite has open-shutter frames in which nothing
moves:
- `arealight-emittermotion-static0-*`
- `blobby-motion-still-*`

They are the controls of 057 and 015. On REYES they would change (zbuffer never changes, RQ5) (other keys at the inner strata, and an ulp from blending equal
values), against FR-061's byte identity "where nothing that reaches shading moves". The content test of NQ1 keeps them byte-identical.

**Q3a revisited.** It kept REYES's keys at times 0 and 1 for raytrace's sake. With one scheme on every hider, cross-hider identity no longer
depends on it (NQ3).

**The suite's open-shutter scenes** (`examples/rib/tests`; to be completed in phase 0 with the `Parity_motion-*` scenes registered elsewhere):
- 36 files: 21 reyes or zbuffer, 15 raytrace.
- 30 have `MotionBegin`: the arealight emitter-motion moving and threads scenes, blobby grow and translate, camera-motion huge, small and
  small+dof, csg-motion-torus, motion-1/2/3, teapot-motion.
- 6 have none: `arealight-emittermotion-static0-*` and `blobby-motion-still-*`, one per hider. They are static for shading under NQ1.
- So 28 reyes scene files (T015's recount; the earlier estimate was about 17; zbuffer scenes never change, RQ5) change at the flip, plus their sweep and parity registrations (recounted in T015).

**Cost model** (nothing measured):
- A grid of a non-static frame is shaded 17 times: 8.5 times today's work for a moving grid, 17 times for a static one.
- With a shading share `s` of the render time, the time grows by `(1 - s) + s * 8.5` to `(1 - s) + s * 17`. That is about 4 times at `s = 0.4`
  for a moving-object scene, up to about 7 times for a static receiver.
- `motion-3-reyes` (about 3 min in the everyday run today) could reach 12 to 20 min. Phase 5 measures it before the flip, and NQ10 covers
  per-test timeouts.

**Prediction for the new reyes and zbuffer EmitterMotion probes (NQ8).**
- REYES blends the corners of a micropolygon in space and two strata in time at each sample's `jt`, which comes from the same sampler slot
  as the raytracer's time. That is R7's model, so R7's table applies: K = 16, worst margin about 4.4 sd.
- *(Withdrawn by RQ5: zbuffer keeps time 0 and has no EmitterMotion probe.)*
- Both claims rest on R7's model and are measured in phase 5.
