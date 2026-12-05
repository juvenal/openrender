# Contract: the document amendments of spec 058

What each document says after the change (FR-011, US5). The amendments of merged specs' contracts are edited in place and each
changed passage is followed by one line `*Amended by spec 058 (YYYY-MM-DD): <what changed>.*` (the date of the edit). Spec 026 is not
edited (ruling of 2026-12-02).

## Spec 029, `contracts/point-source-and-globals.md`

1. **The producer's table**, row `rayType`, `hitMode`, `transport`: the inputs become "`dim`, `displaceOnly`, the batch's origin (stated
   by the caller of `shadeSurface()`: camera visibility, traced ray, displacement), `context.inShadowRay()`, `context.rayDepth()`,
   `context.rendererIlluminationHook()` and the three hit-mode attributes"; `rasterizes()` is removed from the list.
2. **The branch table**, row `dim == SHADING_2D_GRID && cameraHitMode == 'p'`: the "After" column becomes
   "`g.rayType == Camera && g.hitMode == Primitive` (every camera hit: grid, point set, cell, per-hit hit)".
3. **"`classifyShading()` corrected to the code"**: rules 3 and 4 become one rule, "3. **Camera visibility** (a REYES or z-buffer
   grid or point set, a raytrace cell): `Camera`, `hitMode` from `camerahitmode` (rows 1 and 2)", and rule 5 reads "**A traced ray**
   (a ray hit, 2-D or 0-D, at any depth): `Camera` at depth 0, else `Secondary` ..."; rule 1 gains "for a traced ray"; a rule
   "**No ray** (origin none, the default): `None`, `Shade`" is added after the passes. The sentence "Today's function sends every
   non-grid batch of a raster frame to rows 1/2" stays as the record of 029's correction.

## Spec 029, `data-model.md` (decision D3, approved 2026-12-03)

Rows 1 and 2 of the corrected situation table (lines 82-83): `None` becomes `Camera`, with the amendment line after the table.

## Spec 035, `contracts/consumer-and-backend.md`

The paragraph "**The ray type of a camera hit (interim rule).** ..." is replaced by:

> **The ray type of a camera hit.** `rayType` is the batch's, as the producer set it in `ShaderGlobals`: `Camera` for every batch
> shaded because the camera sees it, in reyes, zbuffer and raytrace (cells and per hit), `Secondary` and `Shadow` for the hits of
> traced rays. A consumer tests `rayType == Camera`. `None` is a batch with no ray and never reaches a consumer from a camera hider's
> visible surface. (`ClosureMode_Both_*`, `ClosureDet_HiderParity` and `ClosureMode_RayType_raytrace-cells` pin it.)
>
> *Amended by spec 058 (YYYY-MM-DD): the interim rule ("`Camera`, or `None` on a grid batch") is gone; spec 058 made the label
> uniform at its source.*

## `DEVNOTES_DETAILS/CLOSURES.md`, "The consumer"

The sentence "The ray type of a camera hit is an interim rule too: `Camera` for a ray-traced primary and `None` for a grid batch
(reyes, zbuffer), until spec 058 (GitHub #267)." becomes "A camera hit's batch is `Camera` in every camera hider, grids, cells and
per-hit hits alike (spec 058); `None` is a batch with no ray."

## `CLAUDE.md` (in the worktree)

- **Gotcha 28**: the version sentence for 2.9.0 ([services-version.md](services-version.md)).
- **Gotcha 35**: after "`shade()` branches on the batch's ray type and hit mode only, which the hider takes from `classifyShading()`",
  add: "The hider states each batch's origin (camera visibility for a REYES or z-buffer grid or point set and a raytrace cell, traced
  ray for every `IRayContext::shade` hit, displacement for every pass and probe) and the classifier never reads the hider kind or the
  batch's shape to decide camera-ness: every camera hit is `Camera` (spec 058)."
- **Gotcha 49**: "`closuremode`'s ray type of a camera hit is interim (`Camera` on a raytrace primary, `None` on a grid batch) until
  spec 058 (#267)." becomes "A camera hit's batch is `Camera` in every hider (spec 058)."
- **Gotcha 50**, last item: "(ray type `None`, no ray identity, once per (cell, time stratum))" becomes "(ray type `Camera`, no ray
  identity, once per (cell, time stratum))", and "see gotcha 49 and #267" becomes "see gotcha 49".
- Recent Changes and Active Technologies: one entry each for 058.
- **Spec 035's Recent Changes entry** (`CLAUDE.md:1416`): "filed and open: #267 (the ray type of a camera hit)" is reworded to say that
  spec 058 addresses it (no closing keyword next to the issue number; the maintainer writes the `Closes` line in the merge message).
- **The Testing list**: one line for `ctest --test-dir build -L camera_ray_type` (spec 058: the origin classification, the camera
  ray type matrix, the closure cells coverage and the source scan; 10 tests, 9 without the JIT).

## `DEVNOTES_DETAILS/CLOSURES.md`, "Left to later specs" (line 229)

The list "... and spec 058 (the camera-hit ray type)" loses 058, and the sentence says that spec 058 made the camera-hit label uniform.

## Code comments

`shaderGlobals.h` (the `RayType` comment, [services-version.md](services-version.md)); `situation.h` (the header: it is called by the
producer, not "only by tests"; the new member); `situation.cpp` (the header's row list and each rule's comment); `hider.h`
(`shadeSurface()` names its new parameter, `shadeGridVertices()` says it states camera visibility or displacement from its flag,
`rasterizes()` no longer feeds the situation); `tests/closures/{mode_support.h,bxdf_support.h,test_harness.cpp}` (the `hits` pins'
comment names `ClosureMode_RayType_raytrace-cells` as the cells coverage).
