# Feature Specification: ShadingRate in Every Hider

**Feature Branch**: `054-shading-rate-all-hiders`
**Created**: 2026-11-23
**Status**: Clarified 2026-11-23 (the five open decisions are settled; see Clarifications). The plan-stage answers of 2026-11-23 are encoded below, in Clarifications, "Session 2026-11-23 (plan)", and the answers to the RISpec 3.2 review in "Session 2026-11-23 (RISpec review)": **#196 is now in scope** (REYES shades over the shutter with the same time strata as the raytrace cell path; zbuffer keeps time 0, RQ5).
**Input**: GitHub issue #94 ("Spec 054: ShadingRate as shading evaluations per pixel area in every hider", new capability, layer L6c'); `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` section 8.1 and binding decision D20 (D2, D28 and D30 as context); the maintainer's task of 2026-11-23. Base: `master` at `b9dec4e5`, with specs 026 (shading contract), 029 (hider/shading separation), 030, 031, 032, 033, 039 (sampling foundation), 040 (GI determinism), 048, 056 and 057 merged, and the fixes for #127 (REYES grid publication) and #198 (zbuffer points) on master. The first master sync (the first task of Phase 0) moves the base: current master carries #197, #199, #200, #204 (`ShadingInterpolation "constant"`, merge `4ee81900`) and #115, so `kRendererServicesVersion` starts from 2.6.1. #205 (`focusfactor`) is not on master yet and comes with the Phase 2 sync. Must merge before spec 042 (#81).

## Measured starting point (2026-11-23, master `b9dec4e5`, by reading the source; nothing was built or rendered for this stage)

Every line below was read in the tree, not recalled from the plan. The reference document's line numbers have drifted; these are current.

- **The rate.** `RiShadingRate(size)` takes an area in pixels and stores its square root (`CAttributes::shadingRate`, `rendererContext.cpp:2607`); "all other sr calculations are by edge length". `RiShadingInterpolation` is unimplemented (`:2611`): interpolation is always smooth, so a sample inside a micropolygon gets an interpolated value, not a flat one.
- **Where REYES turns the rate into cells.** The division count is `CObject::estimateDicing` (`geometry/object.cpp:245`; `udivf = uMax / shadingRate` at `:369`, clamped to 1..10000, optionally to a power of two). The *corrections* to the rate are not in that function: they are in `CPatch::probe` (`geometry/surface.cpp`): the CSG seam clamp to `kRegionSeamShadingRate` (`:434`), the depth-of-field factor `max(1, coc/2)` (about `:438-449`) and the `motionfactor` correction for a moving object (`:469`). "The same rate" therefore means sharing that whole computation, not only the call to `estimateDicing`.
- **Cells are decided once per surface.** `CPatchLayout` (`geometry/patchLayout.h`, GitHub #51) decides every split of a surface up front, single-threaded, before its first grid is drawn; a grid's vertex parameters come from one formula (`gridParam`), so a vertex is bit-identical wherever it is evaluated. A displaced surface keeps no layout (its boundaries move with the displacement). The dicing a REYES grid gets is therefore a function of the surface and the frame, not of the bucket that happens to reach it, with the exceptions to be measured at plan (a node culled by the frustum, a displaced surface).
- **Where the REYES grid is shaded.** `CReyes::shadeGrid` (`hiders/reyes.cpp:~1037`) shades the grid's vertices with `shadeSurface(..., SHADING_2D_GRID, ...)` at time 0 (`*time++ = 0`, `:1001`) and, only for a moving grid, a second time at time 1 (`:1088`). `CHider::shadeSurface` (`hiders/shadingProducer.cpp`) already hands Shading the cell footprint: `ShaderGlobals::shadingCellFootprint = attributes->shadingRate` (`shaderGlobals.h:107`, "already sqrt(area), never square-rooted again"). The derivative step of a grid scales its du/dv by that rate (`libshader/shading/shading.cpp:~1457`: `shadingRate * dxdPixel / imagePlane * |I|`).
- **Raytrace ignores the rate.** A camera ray is shaded per hit: `CSurface::shade(IRayContext &, int, CRay **)` (`geometry/surface.cpp:2550`) writes the hit's `u`, `v`, `time`, `I` and the ray differential `du = da * t + db` (`:2567`: one pixel), then `context.shade(..., SHADING_2D, ...)`; Shading adds two offset vertices per hit for the derivatives (`shading.cpp:~1319`). The only place the rate enters raytrace is the tessellation of an intersected surface, which uses the ray footprint and never `attributes->shadingRate` (`HIDER_PARITY.md`, "Displacement Parity"). The raytrace hider shades once per camera sample, so `PixelSamples 8 8` means 64 shader executions per pixel area where `ShadingRate 1` means about one on REYES.
- **Raytrace shading groups.** `CHider::traceGroups` (`hiders/trace.cpp:48`) hashes a bundle's rays by object, shades each object's rays in chunks of `maxGridSize`, hands the shading state the rays' own keys (`pointKeysFromRays`) and a `batchKey` mixed from the bucket coordinates, the object, the ray depth and the chunk index. The irradiance batch of spec 040 is that chunk, so the raytracer's cache records already differ from REYES's "only by its batch size" (CLAUDE.md gotcha 37, M5).
- **REYES points are keyed by cell, not by ray.** `CShadingContext::fillPointKeys` (`shading.cpp:~1019`) keys a grid vertex with `cellKey(stableId, u, v, ...)`, independent of grid, bucket and thread (spec 039 FR-014), and reports every shaded grid to an observer (`pointKeyObserver`, `CPointKeyReport`: object, vertex count, keys, u, v, dim, ray depth). That report is the existing way to ask "which cells did this render shade".
- **`CRaytracer` is not a dicer.** Only `CReyes` implements `IDicer` (`geometry/dicer.h`: `rayContext`, `drawObject`, `drawGrid`, `drawPoints`, `probe`, `inFrustum`). A surface's `dice()` can therefore be driven only by REYES today. `Hiders` may depend on Geometry and Shading (`tests/architecture/domain-rules.txt`); Geometry may not name a hider.
- **Hider files and `CRenderer`.** `raytracer.cpp` references `CRenderer::` statics under 35 allowlist lines; any new `CRenderer::` symbol named from a hider file is a new allowlist line.
- **Open bugs in this territory.** #196 (REYES and zbuffer shade a static receiver once at time 0, so anything its shading reads that moves during the shutter is frozen; raytrace integrates it; **fixed by this spec for reyes since the RISpec review; zbuffer keeps time 0 (RQ5)**), #195 (the raytrace hider intersects neither `Points` nor `Curves`). Context, fixed on master: #198 (zbuffer points under `Clipping` hung) and #127 (a REYES grid was published to the rasterizer without acquire and release ordering).
- **Counts.** `examples/rib/tests` holds 260 raytrace scene files and `examples/rib/tests/references` 236 references (83 raytrace-named); the determinism sweep has 761 entries; 35 scene files under `examples/rib` set `ShadingRate`.

### What D20 requires (the target)

D20 (confirmed 2026-10-15): **`ShadingRate` means the same in every hider.** It is an area in pixels, a per-object attribute, and it is the number of distinct shading evaluations per pixel area: 0.25 is about four per pixel, 4 is one per 2 x 2 pixels. `PixelSamples` is visibility only. There is no separate frequency switch. The raytrace hider shades camera hits on REYES-diced grids and interpolates at the hit's (u, v); the filter footprint is the square root of `ShadingRate` in pixels everywhere; secondary rays shade per hit. The change is opt-in first and its default flips in the spec's last phase. Under a Bxdf integrator the split is geometry per hit, material per cell and lighting per visibility sample; under `classic`, lighting lives in `Ci` and is per cell (the Bxdf detail is deferred to this spec's clarify stage: settled in Clarifications, owned by spec 042).

## Clarifications

### Session 2026-11-26 to 2026-11-28 (Phases 5 to 7)
- K = 16 time strata confirmed (Phase 5, `validation.md` section 19); no test `TIMEOUT` was raised (NQ10).
- Q10 (performance): met. A coherence cache in the cell lookup (`CCellLayout::locate` with a per-call hint, byte-identical images) brings `cell-perf-static-raytrace` with `cells` to 1.13 s (`hits` 3.64 s, reyes 0.52 s; section 22).
- Q14: the `sit_row3_raytrace_*` situation scenes and the eight trace-replay scenes pin `Option "shadingrate" "camerahits" ["hits"]`; their recordings are unchanged (section 24).
- Q15: confirmed closed: the line-up's "before" image is the same binary with `hits` prepended (oracle case B since Phase 1; the line-up's self-test, 19 of 19).
- Q17: the 66 probe rows of the line-up pin `hits` (through spec 056's and spec 057's generators, two hand-written scenes and one template); after the flip 20 more tests that assert per-hit behaviour pin it too (the goldens, the texture-tile renders, the probes, the producer situations, the grid observer, the Q11 characterisation, spec 035's six closure tests, where spec 058 (#267) adds the cells coverage, and the three convergence tests), and the two partners of a pinned probe in `AreaLight_Controls_Render_Pairs` (sections 24 and 27). No reference, recording or threshold changed for a pin.
- `-P:N`: a network server makes the same "static for shading" decision from its own parse of the scene; nothing travels on the wire (`CellShade_NetworkIdentity`, section 24).
- The frame's "static for shading" decision asks every object about motion (`CObject::moving()`, a virtual): a mesh that holds its primitives' vertex motion keys was decided static before (the line-up's FINDING; section 24).
- Time-varying coordinate systems (a point shaded at time t reading its spaces at t) are left to GitHub #278 (option C, section 25). `Visual_teapot-motion-reyes` is the one re-rendered reference (`rerendered-references.md`); it is re-rendered again once GitHub #278 is done.
- **Amendment of SC-003 and User Story 2 scenario 4 (maintainer, T133, 2026-11-28):** of the parity thresholds only `Parity_hifreq-cells` is lowered (to 2). `Parity_flatshade-cells` stays at 20 (2.16 measured) and `Parity_aov-cells` stays at 20; the aov value is 6.98 with both values, not strictly below its pre-change value, because GitHub #210 sets its floor. SC-003 is met as amended.
- The hidden and back-facing cell vertices that trace recursively to the ray-depth limit are a known limit of the cell path, GitHub #279 (open).

### Session 2026-11-24 (Phase 0 ask-points)
- Q9 (cell cache memory): accepted. Cached shading results live for the whole frame (FR-012); peak memory is recorded, not budgeted.
- Q10 (performance budget): accepted as planned. A static 8 x 8 rate-1 shading-dominated scene costs at most 1.2 s (at least 3 times faster than raytrace's 3.64 s today); motion scenes are no slower; sparse scenes are judged by grid count (`numCellGridsShaded`); memory is recorded.
- Q11 (bilinear patch mesh parameter): confirmed by `Cell_Characterize_BilinearMeshParameter` and filed as GitHub #224 (P1). Not fixed in 054.
- Q12 (static fourth corner): confirmed by `Cell_Characterize_StaticAovFourthCorner`; it is GitHub #210. Not fixed in 054; it bounds `Parity_aov` (SC-003).


### Session 2026-11-23

The maintainer answered the five open decisions of the specify stage, each as recommended. The answers are settled requirements, encoded below and in the cited requirements.

- Q: At what shutter time is a raytrace cell shaded, and what happens to #196? -> A: When nothing in the frame moves, a cell is shaded at the same shutter time REYES uses for that grid. When something moves, a cell is shaded per (cell, time stratum), so lighting that moves stays integrated on raytrace. #196 (reyes and zbuffer freeze a moving light at time 0) is documented, stays open and is left to its own spec; this spec does not change REYES's shading time. *(Superseded by the RISpec review session below: #196 is fixed by this spec.)* Spec 057's `AreaLight_EmitterMotion` raytrace probes keep asserting the closed-form time average; if the flip would change them, that is a finding to report, not a reference to re-capture (FR-017, FR-017a).
- Q: Are Points and Curves on raytrace (#195) in scope? -> A: No. Scoped out and documented: no hit means no cell. Raytrace parity scenes exclude points and curves; #195 stays open.
- Q: What form does the opt-in control take? -> A: A scene-wide `Option` (one value per frame), not a raytrace-only hider parameter and not a per-object `Attribute`. After the default flips it stays one release as a documented legacy value, then is removed. There is no frequency switch (D20) (FR-050, FR-053).
- Q: Does the sqrt(ShadingRate) footprint cover secondary hits? -> A: No. It applies to camera-hit cells and the camera-hit per-hit fallback only; secondary hits keep their ray differentials (FR-015, FR-020).
- Q: Who owns the Bxdf corner-tree rule? -> A: Spec 042. This spec ships `classic` only plus the hit-to-cell mapping interface (cell id, corner indices, weights). The rule for interpolating corner closure trees under Bxdf integrators (a same-shape test, then weight and parameter blending) is owned by spec 042, not by 054 or 035, and is a binding constraint recorded for 042 (FR-063, FR-070).

### Session 2026-11-23 (plan)

The maintainer answered the plan's questions, each as recommended (plan.md, "Decisions approved"). They are settled requirements:

- Q: The Option's name and values? -> A: `Option "shadingrate" "string camerahits" ["hits" | "cells"]`, default `"hits"` until the flip phase and
  `"cells"` after it (FR-050). *(Amended in the RISpec review session, NQ7: reyes does not ignore it; with `"cells"` it turns on its time strata (zbuffer has none, RQ5) for frames that are not static for shading, with `"hits"` they keep the starting tree's model.)*
- Q: What does "something moves" mean, and does it switch the frame or the cell? -> A: The whole frame, decided by the shutter: a frame that
  samples motion (shutter open != close and motion sampling on) shades every cell per time stratum (FR-017). *(Superseded by NQ1 in the RISpec review session: the frame is "not static for shading", FR-061; kept here as the interim test that Phase 4 uses before Phase 5 lands the per-frame value.)*
- Q: How many strata, and how do they relate to REYES's times? -> A: K = 16: a cell is shaded at the 17 times `k/16`, which include REYES's
  open (0) and close (1), with REYES's sample flags at 0 and 1; a hit lerps between its two bounding times (FR-017). *(Q3a, "REYES's keys at 0 and 1", is superseded by NQ3: time 0 takes the cell rule, `k = 1..16` take the cell key with index k, time 1 included.)*
- Q: Who owns a surface's cell layout? -> A: A hider-side map in the frame's cell shader; Geometry gains no per-surface slot.
- Q: FR-061's "interpolation" shared with REYES? -> A: It means the hit-to-cell mapping (FR-063); REYES's rasterizer interpolation stays as it is
  (FR-061 amended).
- Q: SC-002 at silhouettes? -> A: Equality is asserted on scenes the primitive fills (no silhouette, no overlap); differences at silhouettes
  are recorded, not asserted (SC-002 amended).
- Q: The Option on in a motion frame before the strata land? -> A: Per-hit shading until the motion phase, a temporary rule removed there.
- Q: How does the capture dicer reach REYES's frustum test? -> A: The frustum planes move into `CGeometryFrame` with a Geometry `inFrustum`;
  the DB-011 allowlist line `reyes.cpp -> CRenderer::inFrustrum` is retired.
- Q: Disk? -> A: The maintainer frees space before builds; a full build tree per spec is available. The line-up's images are kept out of the
  build tree's long-term footprint.
- Confirmed: every display channel is interpolated as colour is (no nearest-vertex rule); camera hits in nodes REYES culls are shaded per hit;
  colour may step at T-junction leaf edges, as on REYES.

### Session 2026-11-23 (RISpec review)

The maintainer reviewed every decision against RISpec 3.2 (plan.md, "RISpec 3.2 conformance") and answered the four conflicts:

- Q (RQ1): `ShadingInterpolation "constant"` is honoured by no hider. -> A: Fixed separately on master before this spec's phase 2 (a bug fix,
  not 054 work). This spec maps `"constant"` to the weights (1, 0, 0, 0) on the v0 corner that fix chose (#204, on master at `4ee81900`): the grid vertex (i, j), the cell's lowest-u, lowest-v corner (a dependency).
- Q (RQ2): the automatic depth-of-field relaxation of the rate shades less often than `ShadingRate` (§4.2.7). -> A: Fixed separately on master
  before phase 2: `GeometricApproximation "focusfactor"`, default 0; REYES's depth-of-field images change in that fix. This spec inherits the
  conforming rule through FR-003.
- Q (RQ3): REYES and zbuffer shade a static receiver at time 0 (#196), against §6 ("moving lights also are handled"). -> A: **Part of this
  spec.** REYES and zbuffer shade over the shutter (zbuffer excluded afterwards by RQ5) with the same K = 16 time strata as the raytrace cell path: one mechanism for the camera hiders that support motion blur. Frames in which something that reaches shading moves change on purpose, join the line-up with their own diff and approval, and
  spec 057's `AreaLight_EmitterMotion_GridTime` and the documents that describe the time-0 behaviour are updated in a reviewed task. The
  merge message closes #196 with #94.
- Q (NQ1-NQ11, raised by RQ3) -> A: All approved as recommended (plan.md, "REYES over the shutter"):
  - "static for shading" replaces Q2 for every hider;
  - procedurals with unknown contents count as moving, and instances are inspected through their definitions;
  - one key scheme for all 17 times (Q3a dropped);
  - REYES's moving raster path with equal positions at open and close;
  - a per-vertex block for the 15 inner strata;
  - zbuffer uses the trapezoid average (withdrawn by RQ5: zbuffer keeps time 0);
  - the same Option gates the reyes strata, and `"hits"` is the legacy value for every hider (zbuffer has no strata: RQ5);
  - `AreaLight_EmitterMotion_ShutterIntegrated` plus reyes probes from 054's generator (zbuffer: `ZbufferTime0_Unchanged`, RQ5);
  - only the living documents change (CLAUDE.md as a draft for approval);
  - K = 16, confirmed after the phase-5 measurement (any per-test timeout raise needs its own approval);
  - #196's evidence recorded on both platforms in phase 7.
- Q (RQ4): FR-060 and SC-008 say "unchanged" although the approved frustum move retires an allowlist line. -> A: They read "no line added;
  the retired `inFrustrum` line deleted, baseline lowered" (also answers plan Q13).
- Q (RQ5, raised by the analyze stage, answered 2026-11-23): does #196 apply to zbuffer? -> A: **No.** zbuffer keeps shading at time 0 in every frame (RQ5, maintainer 2026-11-23): RISpec 3.2 §6 says "If the Motion Blur capability is not supported by a particular implementation, only the transformations, geometry and shading parameters from t0 are used to render each moving object"; zbuffer supports no motion blur, so #196 does not apply to it. zbuffer images are byte-identical in every frame, with either Option value; FR-017a, FR-061 and SC-009 name reyes and raytrace only; NQ6's trapezoid average and the zbuffer strata are withdrawn.
- Q (Q15, closed 2026-11-23): the line-up's "before" form. -> A: the same binary with `hits` prepended; oracle case B proves that path from Phase 1, and the line-up PAUSE keeps one confirming line.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - One meaning of ShadingRate on every camera hider (Priority: P1)

A scene author sets `ShadingRate 4` on an object with a costly or aliasing procedural shader and renders it with `Hider "reyes"`, `"zbuffer"` and `"raytrace"`. On all three the shader runs about once per 2 x 2 pixels of the object's image, and raising `PixelSamples` from `1 1` to `8 8` changes how many visibility samples are taken but not how many times the shader runs.

**Why this priority**: it is the statement of the issue. Today the raytrace hider shades once per camera sample and ignores the rate, so a scene tuned on one hider means something else on the other, and CLAUDE.md's "REYES shading vs. sampling trap" only half holds.

**Independent Test**: one scene, three rates (0.25, 1, 4) and two sample counts (`1 1`, `8 8`), each hider with the control on; collect the shaded cells through the point-key report. The count of shaded points depends on the rate and not on the sample count, on every hider.

**Acceptance Scenarios**:

1. **Given** a static, opaque, un-displaced plane filling the frame, **When** it renders at `ShadingRate 1`, `PixelSamples 8 8` on reyes and on raytrace, **Then** both shade the same number of points, about one cell per pixel, not 64.
2. **Given** the same scene at `PixelSamples 1 1` and `8 8`, **When** each hider reports its shaded points, **Then** the two reports are identical on each hider.
3. **Given** `ShadingRate 0.25` and `4`, **When** the scene renders, **Then** the shaded-point count scales as 1/rate on all three hiders, within the one-division granularity of a grid's edge.
4. **Given** a motion-blurred or depth-of-field scene, **When** it renders on reyes and raytrace, **Then** the rate is corrected by the same motion and circle-of-confusion rules on both (FR-003).

---

### User Story 2 - Raytrace shades the same cells as REYES (Priority: P1)

A reader comparing a REYES image and a raytrace image of the same scene sees the same shading structure: the same cells, shaded with the same inputs, interpolated the same way, so that the only remaining difference between the hiders is visibility sampling and antialiasing. A camera ray's hit is shaded by shading its cell's grid and interpolating at the hit's (u, v).

**Why this priority**: it is the acceptance of the issue ("raytrace and REYES shade the same cells") and the point of the effort (HIDER_PARITY D3/D4: the shading-interpolation residual is today declared "not closable by refactor").

**Independent Test**: a scene set with one scene per primitive kind (below), rendered on reyes and on raytrace with the control on and the point-key observer installed. The raytrace report's set of (object, u, v) keys for camera hits equals the REYES report's set of grids that have a visible sample; for equal shading time the shaded vertex outputs are bit-identical.

**Acceptance Scenarios**:

1. **Given** each of: a polygon mesh, a bilinear patch, a bicubic patch, a patch mesh, a NURBS patch (untrimmed and trimmed), each quadric, a subdivision mesh, a blobby (its derived polygon mesh), an object instance, a procedural and a CSG leaf, **When** a static opaque scene of it renders on both hiders, **Then** the two hiders shade the same cells (FR-011) and a hit's colour is the interpolation of its cell's corner results.
2. **Given** a hit near a cell's edge, **When** the neighbouring cell is also hit, **Then** the colour is continuous across the shared vertex (both cells evaluate the shared vertex at bit-identical (u, v)).
3. **Given** a transparent surface in front of an opaque one, **When** a camera ray passes through, **Then** each of its hits at ray depth 0, including the continuation hits, is cell-shaded.
4. **Given** `Parity_flatshade` and `Parity_aov`, **When** they run with the control on, **Then** their measured differences are strictly below today's recorded values and their thresholds are lowered, never raised (SC-003).
5. **Given** a hit on a surface whose kind cannot be diced through the dicing interface, **When** it renders, **Then** it is shaded per hit as today, with the footprint of FR-020, and the list of such kinds is in the manual (FR-014).

---

### User Story 3 - The filter footprint is the square root of ShadingRate pixels, everywhere (Priority: P1)

Texture, environment and shadow lookups, and the derivative builtins (`Du`, `Dv`, `Deriv`, `area`, `calculatenormal`), see the same footprint on every camera hider: `sqrt(ShadingRate)` pixels, so a `ShadingRate 4` object filters its textures over two pixels on reyes and on raytrace alike.

**Why this priority**: shading at coarser cells with a one-pixel filter aliases; the cell size and the filter width are one choice (D20). It also changes visible behaviour, so it is stated, not left implicit.

**Independent Test**: a shader that returns its own `du`/`dv`-based filter width (or samples a high-frequency texture) rendered at `ShadingRate 1` and `4` on both hiders; the reported width equals sqrt(rate) times one pixel's parametric size on both.

**Acceptance Scenarios**:

1. **Given** `ShadingRate 4`, **When** a camera hit shades, **Then** its footprint is two pixels, not one, on raytrace as on reyes.
2. **Given** `Du(f)` on a camera hit under raytrace, **When** the cell path shades, **Then** it is the finite difference over the cell grid, as on reyes (a stated behaviour change from the three-vertex offset scheme).
3. **Given** a secondary hit (reflection, gather), **When** it shades, **Then** its footprint is its ray differential, unchanged (settled in Clarifications).

---

### User Story 4 - Opt-in first, byte-identical when off (Priority: P2)

A maintainer can turn the new raytrace shading on for one scene by a scene-wide control, and with the control off every image of every hider is byte-identical to the starting tree. Nothing in the suite changes while the control defaults to off.

**Why this priority**: the work lands in phases; the flip is the last one; every phase before it must be provably inert.

**Independent Test**: the full everyday run and the determinism sweep on the build with the control present and off, compared with the starting tree: zero reference re-rendered, zero difference.

**Acceptance Scenarios**:

1. **Given** the control absent or off, **When** any scene renders on reyes, zbuffer or raytrace, **Then** the image, depth and AOVs are byte-identical to the starting tree.
2. **Given** the control on, **When** a reyes or zbuffer scene renders whose frame is static for shading (FR-061), **Then** it is also byte-identical (REYES's own output never moves there, even when its dicing and shading code is shared). A frame that is not static for shading changes on reyes on purpose; zbuffer never changes (FR-017a, RQ5; amended in the RISpec review session).
3. **Given** the control name misspelt or given an unknown value, **When** the frame begins, **Then** the renderer reports it the way other options do, and renders with the default.

---

### User Story 5 - The default flips in the last phase, with a reference line-up (Priority: P2)

In the final phase the default for raytrace becomes the cell path. Before any reference moves, the maintainer sees a line-up: every raytrace scene (and every scene a determinism, parity or GI test names), the 8 x 8 block-average difference between the old and new image, the reason for each difference, and the proposed action. References are re-rendered once, only after approval of that diff, with a reasons table in the style of spec 039's `rerendered-references.md`.

**Why this priority**: D20 and the issue require it; the maintainer's rule is that re-rendering any reference needs a diff first and approval.

**Independent Test**: the line-up exists, covers every raytrace reference, and classifies each as "unchanged", "within noise" or "changed for a documented reason"; after the flip the full run passes with no threshold widened.

**Acceptance Scenarios**:

1. **Given** the flip proposal, **When** the maintainer reviews it, **Then** each re-rendered reference has one reason from a closed list (cell shading, grid derivatives, footprint, GI batch = grid, and so on) and no reference is re-rendered before that approval.
2. **Given** the flipped default, **When** the full run executes, **Then** the architecture check, the parity set, the determinism sweep and the GI set pass.
3. **Given** a scene that relied on raytrace as the shading ground truth ("PixelSamples supersamples shading"), **When** it renders after the flip, **Then** the manual and the CLAUDE.md note say how to get that behaviour (a small `ShadingRate`), and the scene is in the line-up.

---

### User Story 6 - Determinism and GI hold on the new path (Priority: P2)

Every image, depth and AOV of a cell-shaded raytrace render is bit-identical across runs, at `-t:1` and any other thread count, and under `-P:N`. The irradiance records a camera-hit grid makes are the same as REYES makes for the same cell.

**Why this priority**: the project's standing rule (spec 039, determinism sweep) and spec 040's GI determinism; a shared lazily shaded grid is exactly the shape of bug #127.

**Independent Test**: the determinism sweep entries for the new scenes (3 of 3 repetitions at each thread count and under `-P:2`), and a GI scene whose cache files from reyes and raytrace are compared record by record.

**Acceptance Scenarios**:

1. **Given** a cell-shaded raytrace scene, **When** it renders at `-t:1`, `-t:2`, the default and `-P:2`, **Then** all outputs are bit-identical.
2. **Given** two threads whose rays hit the same grid at once, **When** it is shaded, **Then** the result is the same as if either had shaded it alone and the other thread reads fully published data.
3. **Given** a GI scene with the cache on, **When** reyes and raytrace render it with the control on, **Then** their cache records for camera-hit cells agree (the raytracer's batch is the cell grid, not a chunk of rays).

---

### User Story 7 - The documents say what the setting means (Priority: P3)

The manual, the RIB guide and `HIDER_PARITY.md` describe `ShadingRate` and `PixelSamples` as one pair of controls with one meaning on every hider; the registry of known gaps loses the "raytrace ignores ShadingRate" entry; and the CLAUDE.md trap note is updated to match (as a draft for the maintainer to apply, as spec 057 did).

**Independent Test**: the documentation path check of this spec (a test in the style of `AreaLight_DocPaths`) finds every cited path and symbol.

### Edge Cases

- **Displaced surface**: the cell's P is the displaced position, as on reyes; the hit's own position and depth stay the intersection's, so colour and depth can disagree by up to a cell's displacement error. A displaced surface keeps no `CPatchLayout`; the plan measures whether its cells match REYES's.
- **Moving objects**: raytrace gives each ray its own time; REYES shades a grid at times 0 and 1 and interpolates positions. A raytrace cell is shaded at REYES's shutter time for that grid when nothing in the frame moves, and per (cell, time stratum) when something moves (FR-017, FR-017a).
- **Lighting that moves (#196)**: a moving light or occluder reaches a static receiver only through its shading; reyes freezes it at time 0 today, raytrace integrates it. Since the RISpec review this spec fixes #196: reyes and raytrace shade over the shutter with the same strata; zbuffer keeps time 0 (FR-017, FR-017a, RQ5). Spec 057's `AreaLight_EmitterMotion` raytrace probes keep pinning the time average.
- **CSG regions**: a hit on a solid's leaf is shaded on a cell whose coverage is decided by the region predicate; a vertex outside the region is still shaded (as REYES shades the whole grid) but a hit never lands there; the seam rate clamp applies.
- **Mapping a hit to a cell**: every primitive reports a hit's (u, v) in its own parametrization (mesh and subdivision hits are in the mesh's, a bicubic patch's face in its own). The hit-to-cell mapping must be defined for each kind and tested; a hit exactly on a cell boundary or a vertex goes to a deterministic cell.
- **Trimmed NURBS**: a cell straddling a trim is shaded whole; the trim decides visibility only.
- **Matte and non-composited AOVs**: the matte flag is per object and unchanged; non-comp AOV values are interpolated like colour (or taken from the cell's nearest vertex if the type is not interpolable: plan decides, documented).
- **Depth output**: `z` is the hit's own camera depth, as now (GitHub #47, #49); cell shading never replaces it.
- **Sparsely hit, very large object**: only the grids a hit touches are diced and shaded; a one-pixel-wide hit on a huge plane does not dice the plane. Memory is bounded by the hit region.
- **Many hits on one grid by many threads**: one shading per grid per shading time, shared; a thread never reads a half-written grid (#127's pattern).
- **Hits the frustum would cull**: a depth-of-field lens ray can hit a point outside the camera frustum that REYES would have culled; the cell must still be producible.
- **Crop windows**: a crop changes REYES's dicing today (GitHub #72); grid shading brings that limitation to raytrace for the cells it affects.
- **Photon and show hiders**: not parity subjects and not changed.
- **Points and curves on raytrace** (#195): no hit exists, so no cell; scenes with them are excluded from raytrace parity.
- **Implicit surfaces and DSO objects**: per-hit fallback (FR-014).
- **`ShadingRate` very small or very large**: the existing division clamp (1 to 10000 per axis, `maxGridSize` splits) applies identically.

## Requirements *(mandatory)*

### Functional Requirements

**One rate, one dicing computation**

- **FR-001**: `ShadingRate` MUST mean the number of distinct shading evaluations per pixel area on the reyes, zbuffer and raytrace camera hits: size 1 is about one cell per pixel, 0.25 about four, 4 one per 2 x 2 pixels. The value MUST be consumed as the stored square root and never square-rooted again.
- **FR-002**: `PixelSamples`, `Shutter` jitter and the sampler MUST NOT change the number or the placement of the cells of any camera hider.
- **FR-003**: The rate used to dice a surface for a camera hit MUST be the one REYES uses for the same surface in the same frame, including the CSG seam clamp, the depth-of-field factor (user-controlled by `GeometricApproximation "focusfactor"`, default 0, once the master fix of RQ2 lands), the `motionfactor` correction, the division clamps and binary dicing. It MUST be computed by one shared function, not copied into the raytrace side.
- **FR-004**: The raytracer's intersection tessellation (the geometry a ray is intersected against) MUST be unchanged. Displacement detail under raytrace stays a separate question (D20; references section 8.1).

**Camera-hit cell shading**

- **FR-010**: With the cell path on, a camera hit on a surface that can be diced MUST be shaded by shading the vertices of the grid that contains it and interpolating every shaded output (`Ci`, `Oi`, the AOV outputs and anything a display channel reads) at the hit's (u, v). A camera hit is any hit of a primary ray or of its transparency continuation at ray depth 0.
- **FR-011**: The grid MUST be the grid REYES would shade: the same split layout, the same divisions, the same vertex parameters (bit-identical), the same keys. Equality is checked with the point-key report: the set of (object, u, v) keys of the camera-hit grids of a raytrace render MUST equal the set of grids that have a visible sample in the reyes render of the same scene, and the vertex outputs MUST be bit-identical for the same shading time.
- **FR-012**: A grid MUST be shaded at most once per frame per shading time, whichever ray or thread first needs it; the colour a hit receives MUST NOT depend on which ray, thread or bucket triggered the shading. A grid shared across threads MUST be published with release/acquire ordering (the #127 pattern), never by an unlocked flag test.
- **FR-013**: Dicing and shading MUST be lazy and region-bound: only the grids that a hit touches are diced and shaded.
- **FR-014**: A hit on a kind that cannot be diced through the dicing interface (at least implicit surfaces and DSO objects, and procedurals that do not resolve to dicable surfaces; the plan lists them) MUST be shaded per hit exactly as today, with the footprint of FR-020, and the manual MUST list those kinds. This is a rendering, not a failure (D28: no drop-offs).
- **FR-015**: Secondary hits (reflection, refraction, gather, transmission, shadow, photon) MUST keep per-hit shading with their ray differential (D20: "secondary rays per hit"; settled in Clarifications). The sqrt(ShadingRate) footprint of FR-020 does not apply to them.
- **FR-016**: Visibility MUST NOT move: the hit point, its depth `z`, its opacity-driven compositing, the matte flag and the sample's coverage are the raytracer's; only the shading inputs and the shaded colour and opacity come from the cell.
- **FR-017**: When nothing in the frame moves, a raytrace cell MUST be shaded at the same shutter time REYES shades the same grid. When anything moves (an object with motion, a moving light or occluder, camera motion), a cell MUST be shaded per (cell, time stratum), so that lighting that moves stays integrated on raytrace; since the RISpec review the same strata apply to REYES grids (FR-017a; zbuffer keeps time 0, RQ5). The rule, and the definition of "something moves" and of the strata, MUST be stated in the manual and asserted by a test. "Something moves" means the frame is not static for shading (FR-061), decided for the whole frame and and read by reyes and raytrace (NQ1 and NQ2, approved 2026-11-23; this replaces Q2's shutter-only test). The strata are K = 16: a cell is shaded at the 17 times `k/16`, `k = 0..16`;
  times 0 and 1 use REYES's sample flags (`BEGIN_SAMPLE`, `END_SAMPLE`); time 0 takes the cell key rule and times `k = 1..16` the cell key with index k (NQ3, approved; Q3a dropped); a hit at time t blends its two bounding times
  linearly (settled in Clarifications, plan session).
- **FR-017a** (amended in the RISpec review session and by RQ5): **REYES** MUST shade over the shutter with the same time strata as the raytrace
  cell path (FR-017): one mechanism for the camera hiders that support motion blur, fixing #196 for them (RISpec 3.2 §6). REYES keeps its
  visibility model (positions at shutter open and close); the strata change the shaded values. **zbuffer keeps shading at time 0 in every
  frame** (RISpec 3.2 §6: a hider with no motion-blur capability uses the t0 transformations, geometry and shading parameters; zbuffer samples
  no time), so #196 does not apply to it (RQ5). Spec 057's `AreaLight_EmitterMotion` raytrace probes MUST keep asserting the closed-form time
  average; if one fails, that is a finding reported to the maintainer, never a re-captured reference or a widened threshold.
  `AreaLight_EmitterMotion_GridTime`, which asserts today's time-0 behaviour on reyes and zbuffer, is replaced for reyes in a reviewed task and
  keeps its zbuffer assertion; the manual, RIB-guide and CLAUDE.md-draft text describing that behaviour MUST be updated in a reviewed task;
  the changed REYES images join the line-up (FR-051).

**Footprint and derivatives**

- **FR-020**: A camera hit's filter footprint (camera-hit cells and the camera-hit per-hit fallback only; never a secondary hit) MUST be `sqrt(ShadingRate)` pixels: the du/dv of the shading state, the width of `texture()`, `environment()` and `shadow()` lookups, and the derivative builtins. On the per-hit fallback path the ray differential MUST be scaled by the same factor so the footprint is the same on every path.
- **FR-021**: `Du`, `Dv`, `Deriv`, `area` and `calculatenormal` on a cell-shaded camera hit MUST be the grid finite differences REYES uses. This is a stated behaviour change from the three-vertex offset scheme and is listed in the line-up of the flip.

**Keys, determinism, GI**

- **FR-030**: A cell's vertices MUST be keyed by the spec 039 cell rule (stable object identity, parametric u, v, frame, seed), not by the keys of the rays that hit them; the uniform-`random()` batch key MUST come from the grid's parametric origin, as for REYES.
- **FR-031**: Every output MUST be bit-identical at any thread count and under `-P:N`; the new scenes MUST join the determinism sweep (the sweep count rises by their number) and pass 3 of 3 repetitions.
- **FR-032**: A cropped raytrace render with the cell path on MUST equal the same pixels of the full render wherever its cells are the same; where a crop changes the cell layout (as it does for reyes today, GitHub #72), the limitation MUST be documented and tested as such, not hidden.
- **FR-040**: The irradiance batch scope of a camera-hit grid MUST be the grid, as for REYES, so that the cache records raytrace makes from camera hits equal those REYES makes for the same cells. Secondary hits keep their chunked batch. The photon store is untouched.

**Control and flip**

- **FR-050**: A scene-wide `Option` MUST select the cell path (one value per frame, in the style of `Option "arealight"` and `Option "imageio"`): `Option "shadingrate" "string camerahits" ["hits" | "cells"]`, where `"cells"` selects the cell path and `"hits"` the per-hit shading of the starting tree. It is not a raytrace-only hider parameter, not a per-object `Attribute`, and not a frequency switch (D20). Its default is off until the final phase. With it off or absent, every image of every hider MUST be byte-identical to the starting tree and no reference may change.
- **FR-051**: The flip of the default MUST be the last phase and MUST be preceded by the line-up of User Story 5. No reference is re-rendered before the maintainer has seen the diff and approved it. Each reference is re-rendered once, with its reason recorded in a table (like spec 039's `rerendered-references.md`). No threshold or tolerance is widened; parity thresholds only fall.
- **FR-053**: After the default flips, the previous behaviour MUST remain selectable through the Option as a documented legacy value for one release and then be removed; the removal is its own later change and no requirement here depends on the merge.
- **FR-052**: The documents of User Story 7 MUST be updated in the same change, including the manual's account of `ShadingRate`, `PixelSamples`, the control, the shading-time rule of FR-017, the per-hit-fallback kinds, and the scoped-out #195 and #196, plus a draft of the CLAUDE.md edit (the "shading ground truth" advice changes). The CLAUDE.md edit is a draft for the maintainer, delivered as a document of the spec; this spec does not apply it.

**Architecture**

- **FR-060**: The change MUST add no line to the architecture allowlist and no registry entry, and `ctest -L architecture` MUST pass with no allowlist line added; the retired DB-011 line `reyes.cpp -> CRenderer::inFrustrum` is deleted and the metrics baseline lowered accordingly (amended, RQ4). In particular: no Geometry file names a hider or Shading; no new `CRenderer::` symbol is referenced from any hider file (frame values come from `FrameParams` and `geometryFrame()`); Hiders gain no edge to Texturing.
- **FR-061**: The cell machinery (dicing, rate and grid shading) MUST be implemented once and shared by reyes and raytrace; the interpolation of a camera hit is the hit-to-cell mapping of FR-063, implemented once, while REYES's rasterizer keeps its own screen-space interpolation (amended at plan, 2026-11-23). The effect MUST NOT be special-cased per hider, and no raytrace-only dicing rate may exist. The reyes and zbuffer images MUST be byte-identical to the starting tree, throughout and after the flip, for every frame that is **static for shading**: the shutter is closed (open equals close) or motion sampling is off, or, at the start of rendering, the frame has no camera motion, no object with motion, no light with motion, no bound shader that reads `time`, `dtime` or `dPdtime`, and no procedural primitive whose contents are not yet known (NQ1 and NQ2, approved 2026-11-23). Frames that are not static for shading change on purpose on reyes (FR-017a) and join the line-up. **zbuffer images MUST be byte-identical to the starting tree in every frame, with either Option value** (RQ5).
- **FR-062**: A change to `kRendererServicesVersion` is permitted only if unavoidable, as a MINOR step with a history entry; `shadingCellFootprint` already exists.
- **FR-063**: The hit-to-cell mapping (cell identity, corner indices, interpolation weights for a hit) MUST be a defined and tested operation, so that spec 042 can consume it. The rule for interpolating corner closure trees (a same-shape test, then weight and parameter blending) is owned by spec 042, not by this spec or by spec 035; no closure code lands here.

**Integrators**

- **FR-070**: Under `Integrator "classic"` (the only integrator at this spec), lighting lives in `Ci` and is per cell. The Bxdf split of D20 (geometry per hit, material per cell, lighting per visibility sample; corner-tree interpolation) is recorded as a binding constraint for spec 042 and implemented here only as the FR-063 mapping (settled in Clarifications).

### Key Entities

- **Shading cell / cell grid**: the REYES grid of a surface region (a `CPatchLayout` leaf) shaded at its vertices; identified by the stable object identity and the grid's parametric range.
- **Camera hit**: an intersection of a primary ray (or its transparency continuation) at ray depth 0, carrying a surface and its (u, v).
- **Hit-to-cell mapping**: the cell containing a hit, the four corner vertices of its quad and the interpolation weights.
- **Shading rate**: the stored square root of `RiShadingRate`'s area, in pixels per cell edge.
- **Cell set**: the (object, u, v) keys a render reports through the point-key observer.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On the rate scene (US1), the shaded-point count of each hider with the control on is independent of `PixelSamples` (`1 1` against `8 8`: equal counts) and scales as 1/rate within one division per grid edge for rates 0.25, 1 and 4.
- **SC-002**: On the primitive-kind scene set (US2), for every static, opaque, un-displaced scene that the primitive fills (no silhouette and no overlap in the frame) the cell set of raytrace equals that of reyes, and the shaded vertex outputs are bit-identical at equal shading time (zero differing keys, zero differing vertices). Scenes with a silhouette record their differences, which are not asserted (amended at plan, 2026-11-23).
- **SC-003**: `Parity_flatshade` and `Parity_aov`, and a new high-frequency procedural parity scene at `ShadingRate 1`, show a cross-hider block-average difference strictly below their pre-change values, recorded; their thresholds are lowered to the new measurement plus the documented noise margin and never raised.
- **SC-004**: With the control off, the full everyday run and the determinism sweep (761 entries before this spec) show reyes, zbuffer and raytrace outputs byte-identical to the starting tree, and zero references re-rendered before the flip phase. With the control on, zbuffer outputs are byte-identical in every frame and reyes outputs for every frame that is static for shading (FR-061); the reyes frames that are not change on purpose and are in the line-up.
- **SC-005**: Every new determinism-sweep entry is bit-identical at `-t:1`, the default thread count and `-P:2`, 3 of 3 repetitions, on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`).
- **SC-006**: The line-up covers 100 percent of the raytrace references and the determinism, parity and GI scenes; after approval every re-rendered reference has one recorded reason and no other reference changed.
- **SC-007**: A sparsely hit large object dices and shades no more grids than reyes dices for the same view; a shading-dominated raytrace scene at `PixelSamples 8 8` and `ShadingRate 1` executes its shader about once per pixel area (the plan fixes the performance budget from a measured baseline and records before and after).
- **SC-009** (RISpec review, amended by RQ5): on reyes and raytrace, a static receiver lit by a moving area-light emitter (spec 057's
  `arealight-emittermotion-moving-*` scenes) shows the closed-form time average within its tolerance, and every frame that is static for
  shading (FR-061) is byte-identical to the starting tree on reyes, and every zbuffer image is byte-identical in every frame (RQ5).
- **SC-008**: `ctest -L architecture` passes on both platforms with no allowlist line added, the retired `inFrustrum` line deleted and the metrics baseline lowered accordingly (RQ4); the GI scene's camera-hit cache records agree between reyes and raytrace.

## Binding constraints for later specs

- **Spec 042 (direct integrator)** owns the Bxdf split of D20: geometry per hit, material per cell, lighting per visibility sample. Its clarify stage MUST fix the corner closure-tree rule: corner trees of the same shape (tested by a same-shape test) interpolate by weight and parameter blending; otherwise the rule it chooses (D20 names a stochastic corner choice by weight). It consumes this spec's hit-to-cell mapping (FR-063), the Option (FR-050) and the footprint rule (FR-020) unchanged.
- **Issue #195** (raytrace draws no Points or Curves) stays open and is not touched here. **Issue #196** is fixed here (RISpec review session).
- **Master fixes this spec depends on** (bug-fix session, before phase 2): `ShadingInterpolation "constant"` on every hider (RQ1, GitHub #204) and
  `GeometricApproximation "focusfactor"` (RQ2, GitHub #205). Neither is 054 work. #204 is on master (`4ee81900`) and comes in with the first sync; #205 is being fixed and, with #212 ("Too many eye splits" under an orthographic camera, a fix in `CPatch::probe` on top of #205: the eye-plane test, the warning guard and the "(null)" name only), must be on master before Phase 2. #210 is queued to land before Phase 5.

## Assumptions

- Cell sharing is by the REYES grid (a `CPatchLayout` leaf), which is what makes "the same cells" checkable; a finer or coarser grain would not be.
- The rasterizer's smooth interpolation inside a micropolygon is, at a hit, bilinear in the cell's (u, v); the plan verifies how close that is to REYES's screen-space interpolation and records the residual, which is not a defect to chase.
- Intersection stays the raytracer's; only shading moves to cells.
- Parity is asserted over reyes, zbuffer and raytrace only; the photon and show hiders are never subjects.
- Raytrace parity scenes exclude points and curves (#195).
- Only `Integrator "classic"` exists; the integrator registry is spec 030's and is not touched.
- The `"constant"` fix (RQ1, #204) is on master and comes in with the first master sync, the first task of Phase 0; the `focusfactor` fix (RQ2, #205) lands on master before phase 2 and the Phase 2 sync brings it in. The services interface is 2.6.1 from the first sync on.
- #198 and #127, fixed on master, are context; the #127 publication pattern binds any grid this spec shares across threads.

## Overlaps and dependencies

- **Spec 035 (closure tree, Bxdf material)**: its worktree is on the same base. 035 evaluates closure trees per cell and needs corner interpolation of trees; this spec provides the hit-to-cell mapping and takes no closure code. No file overlap is expected beyond `shadingProducer.cpp` and Shading's `shade()` entry.
- **Spec 042 (direct integrator)**: depends on this spec (issue #81) and consumes the cell/hit split for "material per cell, lighting per visibility sample". The control, the mapping and the footprint rule are its inputs.
- **Spec 057**: `AreaLight_EmitterMotion` is governed by FR-017a; its grid-time characterization `AreaLight_EmitterMotion_GridTime` is replaced in a reviewed task, because this spec changes the behaviour it pins; area-light sampling at shading points is per cell (a cell's lighting is evaluated at its vertices).
- **Specs 039 and 040**: the cell key rule (FR-014 of 039) and the grid-as-batch rule of the GI stores are reused unchanged.
- **Bugs**: #195 as above; #196 fixed here; #72 (crop) extends to raytrace cells; #166 (depth-of-field noise from the default pixel filter) is untouched.
