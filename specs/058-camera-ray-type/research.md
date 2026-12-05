# Research: The Camera Ray Type at the Source

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-03

Everything below was read from the source of the worktree on master `13f58c75`; nothing was built or run for this
stage. No question of the spec is open; the items below are the design questions the plan had to settle, each with its decision,
its reason and the alternatives considered.

## R1. Who produces a shading batch today (the call-site inventory)

**Finding.** Every renderer batch reaches `CShadingContext::shade(const ShaderGlobals &, IPointSource &)` through exactly one
function, `CHider::shadeSurface()` (`src/ri/hiders/shadingProducer.cpp`), which builds the `ShadingSituation`, calls
`classifyShading()` and fills `ShaderGlobals`. `shadeSurface()` has ten callers, all in Hiders:

| Call site | `dim` | `displaceOnly` | What it is | Origin it must state |
|---|---|---|---|---|
| `hider.h:78` `CHider::shade` (the `IRayContext` override) | 2-D or 0-D | FALSE | every ray hit Geometry shades: `CSurface::shade` (`surface.cpp:2579`), `CImplicit::shade` (`implicitSurface.cpp:305`), `CPoints::shade` (`points.cpp:740`), `CDLObject::shade` (`dlobject.cpp:189`); camera hits shaded per hit (depth 0), secondary hits, shadow and transmission hits | traced ray |
| `hider.h:79` `CHider::displace` (the `IRayContext` override) | any | TRUE | ray-tessellation displacement (row 8) | displacement |
| `reyes.h:262` `CReyes::probe` (the `IDicer` override) | any | 3 | the dicer's bound and grid-size estimate (row 9) | displacement |
| `cellShading.cpp:86` `CCellDicer::probe` | any | 3 | the cell shader's layout capture (row 9) | displacement |
| `reyes.cpp:802` `snapGrid` | 0-D | TRUE | positions of snapped boundary vertices | displacement |
| `reyes.cpp:882`, `:948` `shadeGrid` (0-D, `Ponly`) | 0-D | TRUE | the P-only pass of REYES points (shutter open, close) | displacement |
| `reyes.cpp:919`, `:980` `shadeGrid` (0-D, full) | 0-D | FALSE | REYES and z-buffer points (row 2) | camera visibility |
| `gridShading.cpp:60` `shadeGridVertices` | grid | FALSE or TRUE | REYES's four grid shadings (`reyes.cpp:1013`, `:1062`, `:1089`, `:1106`: two P-only, two full), REYES's strata and the raytrace cells (`shadeGridStratum`, always FALSE) | camera visibility when FALSE, displacement when TRUE |

Curves are shaded as grids (`SHADING_2D_GRID`) in REYES; only points are 0-D. A DSO object's and an implicit surface's `dice()`
are empty (`dlobject.cpp:131`, `implicitSurface.cpp:216`), so reyes and zbuffer never shade them: they reach `shade()` only as
raytrace hits. Photon emission does not call `shade()` (`photon.cpp` runs the light with `illuminate()`); a ray a light traces during
emission is a depth-1 hit through `CHider::shade` (`sit_photon_emission_trace`). The imager and the `RSLShading` facade build no
`ShaderGlobals` at all: their `None` is the absence of a classified batch, which nothing in this spec changes.

**Consequence.** The origin can be stated at ten call sites in one domain, without touching Geometry: Geometry's four
`context.shade(...)` calls and `IRayContext` (`geometry/rayContext.h`) stay as they are, because `CHider::shade` states "traced
ray" on Geometry's behalf (a Geometry-owned interface carries no Shading vocabulary, gotcha 39).

## R2. The vocabulary and where it lives

**Decision.** `enum class BatchOrigin : uint8_t { None = 0, CameraVisibility, TracedRay, Displacement }` in namespace
`libshader`, declared in `src/libshader/shading/situation.h`, next to `ShadingSituation`. `ShadingSituation` gains
`BatchOrigin origin = BatchOrigin::None;` as a trailing member with a default member initializer.

**Rationale.** The maintainer's ruling (2026-12-02) makes the origin internal: an input of `classifyShading()`, not a field of
`ShaderGlobals`. `situation.h` is already included by the producer (`shadingProducer.cpp`), so Hiders reach it through an edge they
already have (Hiders -> Shading); nothing outside Shading and Hiders includes it. The default member initializer matters twice: an
aggregate built with `{}` (the tests) gets `None`, and the producer's `ShadingSituation situation;` (no braces) still gets `None`
for any member it forgot rather than an indeterminate value (FR-006). `None` is value 0, so a zero-filled situation is also the
no-ray one. The enumerator order is append-only, like the `shaderGlobals.h` vocabularies.

**Alternatives.** (a) The origin in `ShaderGlobals` (rejected by the maintainer: it changes the layout and the services contract for a
value no consumer needs; a later MINOR addition if one does). (b) Reuse `RayType` as the producer's statement (rejected: the producer
would then compute the label itself, which is the classification `classifyShading()` exists to do, and `RayType` has no
"displacement" value). (c) A boolean `cameraVisible` (rejected: the spec's vocabulary has four values, and a later producer, an
integrator's camera pass or a baking pass, needs the explicit none).

## R3. The raytrace hider's own camera rays: "traced ray at depth 0", not "camera visibility"

**Decision.** A ray hit is stated as `TracedRay` whatever its depth, including the raytrace hider's camera rays shaded per hit
(`camerahits "hits"`, and the per-hit fallbacks under `cells`: points, implicit surfaces, DSO objects, a hit outside the frustum's
grids). The classifier labels a traced ray at depth 0 outside a shadow `Camera` and a deeper one `Secondary`, which is today's row 3
and row 4 rule. `CameraVisibility` is the statement of a batch the producer shades because the camera sees its surface without a ray
of its own: a REYES or z-buffer grid or point set, and a raytrace cell (a grid shaded on behalf of the camera hits that land in it).

**Rationale.** A per-hit camera hit and a secondary hit reach the producer through the same entry, `IRayContext::shade`, from the same
Geometry code; the producer can tell them apart only by the context's ray depth, which `classifyShading()` already reads. The spec's
Key Entities define a traced ray as "a ray a shader spawned, a shadow or transmission ray, or a probe": the camera's own rays are
added to that definition explicitly in [data-model.md](data-model.md) (a traced ray from the camera is the eye's ray of RISpec 3.2
section 9, "rays are cast from the eye through a point on the image plane"). The label is the same on both camera paths (FR-001,
FR-002): a cell is `CameraVisibility` -> `Camera`, a per-hit hit is `TracedRay` at depth 0 -> `Camera`.

**Alternatives.** Plumb a per-bundle origin through the raytracer's camera bundle so that per-hit camera hits are stated
`CameraVisibility` (rejected: it needs a flag on the bundle or the context that `CHider::shade` reads, i.e. a second way of saying what
the ray depth already says, and it touches `raytracer.cpp` and `trace.cpp` for no change of label).

## R4. The classification rules

**Decision.** `classifyShading()` keeps its pass rules first and adds one dispatch on the origin; the raster flag and the grid test go
away:

1. `displaceOnly == 3`: `None`, `Shade`, `Radiance`, `DisplaceEstimate` (row 9). `displaceOnly != 0`: `None`, `Shade`, `Radiance`,
   `DisplaceOnly` (row 8). Unchanged lines: the pass is read from `displaceOnly`, which also tells row 8 from row 9 (the origin
   `Displacement` cannot).
2. `transport` from the hook (unchanged).
3. `origin == None` or `origin == Displacement` (the latter only reachable with `displaceOnly == 0`, a contract violation the producer
   asserts against): `None`, `Shade`, transport from the hook (rule 2: `Radiance`, or `Importance` with the hook on), `Full`. The
   no-ray batch.
4. Photon emission (hook on, 0-D, depth 0, not in a shadow) **for a traced ray only**: `Photon`, `Shade`, `Importance` (row 10).
5. In a shadow: `Shadow`, `hitMode` from `transmissionhitmode` at every dimension (rows 5, 6; unchanged).
6. `CameraVisibility`: `Camera`, `hitMode` from `camerahitmode` (rows 1 and 2, the change).
7. `TracedRay`: depth 0 -> `Camera` with `camerahitmode`; deeper -> `Secondary` with `specularhitmode` for a 2-D hit and `Shade` for a
   0-D hit (rows 3, 4, 6, 7; unchanged).

**Rationale.** For a `TracedRay` batch every result equals today's: rule 7 is today's last rule, rules 4 and 5 are today's photon and
shadow rules, and today's grid and raster rules never applied to a ray hit (a ray hit is 2-D or 0-D, and a raster frame has no depth-0
ray hit). For a `CameraVisibility` batch the only change is `None` -> `Camera` (rows 1, 2), with the same hit mode, transport and pass.
The photon rule's use of the dimension is not an inference of camera-ness, so FR-005 does not forbid it; restricting it to traced rays
removes the one way a `CameraVisibility` batch could still depend on its shape (a 0-D camera batch with the hook on used to be `Photon`,
a grid `None`). That input, a raster point in a frame with the illumination hook, never occurs: the hook is on only in the photon
hider's frames (`frameTransport().traits.illuminationHook`, gotcha 38), and the photon hider rasterises nothing. With the rule, a
camera batch is `Camera` (with `Importance` transport if the hook were on) at every shape.

**Alternatives.** (a) Keep the photon rule ahead of the origin dispatch for every origin (rejected: shape-dependent for camera
batches, against US4 AS1). (b) A fifth origin `Emission` for the photon row (rejected: outside the vocabulary the maintainer set; the
row is reached only by test doubles, and a photon is a ray the light emits, so "traced ray" fits). (c) Let `Displacement` decide the
pass and drop `displaceOnly` from the situation (rejected: the estimate and the displace-only pass are both displacement, the
`int` is what `shade()` and the observers already carry, and it widens the edit in files spec 060 shares).

## R5. The raster flag leaves `ShadingSituation`

**Decision (D4, approved 2026-12-03).** Remove `ShadingSituation::rasterHider` and its assignment in `shadingProducer.cpp`. `CHider::rasterizes()` stays: the
grid-shade observer reports it (`gridShading.cpp:74`, spec 054's seam), and `CReyes` overrides it. Its comment ("the frame's hider
kind, which the batch's situation depends on") is corrected.

**Rationale.** FR-005 forbids inferring camera-ness from the hider kind, and after R4 nothing reads the field: a dead input invites
the next rule to read it again (the "fourth guess" US4 warns about). Removing it is also constitution Principle VIII's "no
hider-specific special case": the classification of a batch no longer depends on which hider made it. The hider-kind half of SC-007
("two batches with the same origin classify identically across the two hider kinds") then holds structurally (the classifier has no
such input) and is measured end to end by the rendered matrix (R8), where reyes, zbuffer and raytrace report the same label.

**Alternatives.** Keep the field and ignore it, so a classify-only test can vary it (rejected: a field that exists only to prove it is
ignored). Cost of the removal: one line in `shadingProducer.cpp` (shared with spec 060, R11) and the `sit.rasterHider` lines and the
helper's `raster` argument in `case_situations.cpp`.

## R6. The two `shade()` tests and the image-identity argument

**Decision.** `shading.cpp:1138` (the observer's `SHADEBRANCH_CAMERA_PRIMITIVE` branch) and `:1655` (the camera-hit opacity
overwrite) become `g.rayType == RayType::Camera && g.hitMode == HitMode::Primitive`.

**Rationale and proof by code reading (FR-007, US3).** The old test fires for `None` or `Camera` with `Primitive`. `HitMode::Primitive`
with `None` comes out of `classifyShading()` only in rows 1 and 2 (the passes, rows 8 and 9, return `Shade`; a bare execution and the
imager build no classified batch; a `None`-origin batch returns `Shade` by R4 rule 3). Rows 1 and 2 become `Camera` with the same hit
mode, so the new test fires for exactly the batches the old one did. The other readers of `rayType` in the render path are
`shade()`'s `Shadow` and `Secondary` tests (rows unchanged) and `closureStep.cpp:216`, which copies the value into `ClosureBatch` for
a consumer and is reached only under `closuremode` `both` or `closures` with a consumer installed (no image depends on it: the colour
path is unchanged, spec 035 FR-018). Nothing else reads the label: no shader builtin (`rayinfo()` has no `type` query), not the JIT,
not the lighting gate, not the interim rules. Therefore no pixel, data file, hash or counter can change; the oracle (R9) measures it.

## R7. The approved test edits, and the input edits they need

**Finding (blocking for the approval's wording).** `ShadingContract_Situations` (`case_situations.cpp`) rebuilds a `ShadingSituation`
for every report of two observers, `CPointKeyReport` and `CPointDisplacedReport`, and calls `classifyShading()`. Both reports are
filled inside `shade()`, which sees `ShaderGlobals` only, so they cannot carry the origin (ShaderGlobals is unchanged by ruling). With
the new member defaulting to `None`, every rebuilt situation would classify as `None`, and the flipped `Camera` expectations of rows 1
and 2, and the classify-only rows 6 and 7 at depth 0, would fail. The file therefore needs **input** edits besides the approved
`None` -> `Camera` expectation edits:

- **`checkScene()`** states, per report, the origin the scene's producer states, from the report's own facts and the scene's hider:
  `displaceOnly != 0` -> `Displacement`; otherwise depth 0, outside a shadow, and a grid or a raster frame -> `CameraVisibility`;
  otherwise `TracedRay`. This is the producer map of R1 written for the test's scenes (every scene's depth-0 non-grid batch in a raytrace
  frame is a per-hit camera hit: the `sit_row3_*` scenes pin `camerahits "hits"`). It does not decide the label: for depth 0 outside a
  shadow both `CameraVisibility` and `TracedRay` classify `Camera` with `camerahitmode`, so a wrong guess between the two cannot hide a
  defect. The end-to-end check that the producers really state their origins is `ShadingContract_ProducerSituations` and the new
  matrix (R8), both of which read the label the producer wrote (`CShadeBatchReport::globals->rayType`), not a rebuilt one.
- **`expectedRow()`**: rows 1 and 2 expect `Camera` (the approved edit); the helper `situation(...)` of `classifyOnly()` states
  `TracedRay` (rows 6, 7 and 10 are ray-hit and emission rows) and loses its `raster` argument (R5); row 14 is classified with the
  default origin and now also asserts `rayType == None` (a strengthening).

These input edits change no expected value. The approval of 2026-12-02 named expectation edits only; the maintainer approved these
too on 2026-12-03 (plan.md, decision D1).

**The other approved files.** `case_producer_situations.cpp`: `expectedRow()` rows 1 and 2 expect `Camera` (the two rules collapse into
"depth 0, outside a shadow, not a pass: `Camera`"), and the `kRequired` tuples of `sit_row1_camera_shaded`, `sit_row1_camera_primitive`
and `sit_row2_points` read `Camera`. `sit_row8_displace`'s required `(None, Shade, Grid)` stays: after the change only the
displacement passes meet it (the full camera grids are `Camera`), which is what the scene exists to show; a `(Camera, Shade, Grid)`
tuple is added so the scene also requires its camera grid. `case_globals_double.cpp:259`: the "camera grid (row 1)" batch is
`RayType::Camera`; the file header's list of situations is unchanged. `tests/closures/test_mode_step.cpp:82` and `test_mode_det.cpp:79`:
the expected type of the front object is `Camera` for every hider (the ternary goes), with a new `count(None) == 0` assertion next to
each (an added assertion, approved 2026-12-03 as part of D1), and the comments that cite the interim rule are rewritten; `test_mode_det.cpp`'s header (line 9) likewise.

**`case_point_source.cpp` (checked, as FR-013 asks).** Its two `None` doubles (`:177` the grid, `:196` the 0-D point set) are shaded
with pass `Full`, `hitMode` `Shade` and path depth 0, and the file's header calls the three batches "the three shapes the renderer
has". The renderer's only full-pass grid and point-set producers are camera ones (R1: REYES and z-buffer grids and points, the
raytrace cells); the third double, the 2-D span, is already labelled `Camera`. So they describe camera situations, and both
move to `Camera` for consistency with the producer (a sixth, documentary edit: no assertion reads `rayType`, and with `Shade` both
labels take `SHADEBRANCH_FULL`, so the test's outcome cannot change). Approved 2026-12-03 (D2).

## R8. The new tests of FR-014

**Decision (the closure cells test and the source scan: D5, approved 2026-12-03).** Four new kinds, all red on the starting tree except where noted:

1. **`ShadingContract_OriginClassification`** (classify-only): for each origin, each
   shape (`SHADING_2D_GRID`, `SHADING_2D`, `SHADING_0D`), depth 0 and 1, in and out of a shadow, hook on and off, both values of each
   hit mode: the classifier's output equals [contracts/classification.md](contracts/classification.md)'s table. It asserts the
   shape independence of SC-007 (same origin, three shapes: one answer), the origin dependence (a `CameraVisibility` grid and a
   `Displacement` grid differ), the default (`ShadingSituation{}` with any shape, depth or shadow state is `None`, `Shade`, `Full`:
   FR-006), and `static_assert((int)RayType::None == 0)` plus `(int)BatchOrigin::None == 0`. Red: a build failure (no `BatchOrigin`).
   It is its own executable (`test_shading_contract_origin_classification`), not a case of the shared standalone program, so its
   compile failure on the starting tree does not hide the runtime red of the other tests.
2. **`ShadingContract_CameraRayType_<setting>`** (rendered, one child process per scene, through `shadeBatchObserver`), with settings
   `reyes`, `zbuffer`, `raytrace-cells`, `raytrace-hits`, plus `raytrace-cells-slo` (the JIT; FR-002) and `reyes-threads` (`-t:4`;
   FR-002). Each runs `ShadingRate` 0.25, 1 and 4 over eight primitives: a polygon mesh, a sphere (quadric), a bicubic patch, a
   Catmull-Clark subdivision mesh, points, curves, the implicit-surface fixture (`tests/plugins/implicit`, found through
   `SHADING_CONTRACT_IMPLICIT_DIR` as today) and a DSO object (the `tests/plugins/dlo` fixture, whose path is a generator expression:
   passed to the test through an environment variable the same way), plus three extra cases per setting: a displaced patch (a
   shipped displacement shader; the passes), a moving patch in a `MotionBegin` block with an open shutter (the frame is then not
   static for shading, so reyes and the cells shade 17 time strata and every stratum's batch is asserted `Camera`; zbuffer shades time
   0 only, gotcha 50; the edge case "Motion blur and the 17 time strata") and the polygon mesh under `camerahitmode "primitive"`, for
   which every camera batch must report `branch == SHADEBRANCH_CAMERA_PRIMITIVE` (US2 AS5, FR-007: this case measures the observer branch,
   `shading.cpp:1138`. The oracle's `examples/rib/tests/camerahitmode-*` scenes set `Attribute "shade" "string camerahitmode"`, so the byte
   oracle measures the `:1655` opacity overwrite, `camerahitmode-primitive-disk-raytrace` on cell batches under the default `cells`). For every batch with pass `Full`,
   depth 0, outside a shadow: `rayType == Camera` (SC-001). For every displacement batch: `None` (SC-002; under `raytrace-cells` that
   includes the layout capture's estimate). Each (setting, primitive) cell that draws must report at least one camera batch (a test that
   reads nothing must fail, gotcha 43); the cells that cannot draw are named and must report none: implicit and DSO under reyes and
   zbuffer (their `dice()` is empty). The scenes are built in process (`RiHider`, `RiShadingRate`, `camerahits`) around a per-primitive
   archive, 16 x 16 pixels; shipped shaders only, so no new `.sl` and no change to the 137-shader references. Red on the starting
   tree for every setting except `raytrace-hits` (whose per-hit camera hits are `Camera` already; its points and the fallbacks too);
   the `camerahitmode "primitive"` case is green before and after (the branch is the same), which is its point.
3. **`ClosureMode_RayType_raytrace-cells`** (`tests/closures`, labels `closuremode` and `camera_ray_type`): the cells coverage of the closure path that
   spec 054 promised to this spec (the `hits` pins of `mode_support.h`, `bxdf_support.h` and `test_harness.cpp` say "spec 058 (#267)
   adds the cells coverage"). A raytrace session with `camerahits "cells"`, a capable surface under `both` and the consumer double:
   `rayTypes` is exactly `{Camera}` and `trees > 0`; the `hits` pins stay as they are, and the three comments are reworded to name
   this test. Red on the starting tree (`None`). Its scene adds a `cameraHits` field to `clmode::SScene` (default `hits`, so every
   existing scene is unchanged).
4. **`CameraRayType_SourceScan`** (CMake script, labels `shading_contract` and `camera_ray_type`, not `architecture`, so `-L architecture` keeps its
   meaning of Principle VIII checks): scans `src/` for a test of the form `rayType == RayType::None || ... RayType::Camera` (either order, either spelling of
   the enumerator) and fails on a match; an unreadable or empty file list is a `FATAL_ERROR`; a `CameraRayType_SourceScan_Fixture`
   run over a fixture file containing the old test is registered `WILL_FAIL` (gotcha 43's mutation run). Measures SC-006's code half.
   Red on the starting tree (two matches in `shading.cpp`).

**Alternatives.** A per-primitive image test (rejected: the label changes no pixel, R6). Running the matrix under `-P:N` (not done:
a server's batches are made by the same `CHider` producers on the server's side, and the label is computed there, per batch, from the
same inputs; the `-P:N` path transports images and GI records, never a batch label; recorded as covered by construction).

## R9. Proving that no image changed (US3, SC-004)

**Decision.** Three measurements, in this order:

1. **The byte oracle of spec 054** (`specs/054-shading-rate-all-hiders/tools/oracle.py`), case A only (every scene as written), over
   its scene set (the four globs: `examples/rib/*.rib`, `examples/rib/tests/*.rib`, `tests/gi_determinism/scenes/*.rib`,
   `tests/shading_contract/scenes/*.rib`, 831 scenes on spec 054's tree; it already adds `build/tests/shaders/probes` to `SHADERS`
   for #290). The tool hard-codes `SPEC = specs/054-shading-rate-all-hiders`; it is **copied** into
   `specs/058-camera-ray-type/tools/oracle.py` with `SPEC` pointing at this spec (and its excluded-scene list copied too), so no record is
   written into a merged spec's directory. The baseline (`--record base`) is taken on the worktree's starting tree **before the first
   source edit** (a Phase 1 task: configure, build, record), and `--check base --case A` runs after the change. 054 measured 271 s
   for the whole set at `--jobs 2` on macOS, so it fits one `cpujob` slot. Run on macOS and on Linux (Ubuntu 24.04, GCC 13, the
   per-spec remote tree, remote `cpujob -j2`).
2. **The determinism sweep** (`ctest -L '^determinism-sweep$' -j2`, 915 entries on master): the same entry count and every entry
   passing, before and after (on master it takes about 13 minutes on macOS, so it is a background task with the coordinator watching).
3. **The everyday full run** (`ctest -LE 'determinism-sweep|gi_determinism_long' -j4`): the only expected differences are the
   approved edits and the new tests.

**Rationale.** R6 shows identity by construction; the oracle hashes every output file of every scene (images, depth, AOVs, `.gpm`,
cache files, baked textures), which is what SC-004 asks, and the sweep covers the threaded and `-slo` variants the oracle (`-t:1`) does
not. The visual suite's thresholds cannot prove byte identity, so they are not the proof.

**Alternatives.** The sweep alone (rejected: it compares runs with each other, not with the starting tree). A new oracle written for
058 (rejected: 054's is tested, includes the photon maps and caches, and copying it is a two-line change).

## R10. The services version and its history entry

**Decision.** `kRendererServicesVersion` 2.8.0 -> 2.9.0 (`rendererServices.h:188`), with the history entry of
[contracts/services-version.md](contracts/services-version.md): MINOR, **breaking within 2.x** for a consumer that relied on `None` for
a grid or point batch, which now tests `Camera`; no member, field or enumerator changed; `RayType::None` keeps the value 0. The
`ShaderGlobals` comment on `RayType` is corrected. Every implementer `static_assert`s MAJOR 2 only, so no implementer or double
changes. Gotcha 28's version list gains the 2.9.0 sentence.

**The number does not depend on the merge order.** Spec 060 does not step `kRendererServicesVersion` (its plan, confirmed
2026-12-03), so this spec takes 2.9.0 whether it merges before or after 060 (FR-009 as corrected).

## R11. The files spec 060 shares, and how this spec keeps out of its way

Spec 060 (`060-shadow-consistency`) shares `situation.cpp` and `shadingProducer.cpp` and relies on today's shadow row only; its plan
(confirmed 2026-12-03) does not step `kRendererServicesVersion`, so `rendererServices.h`'s constant and history entry are this spec's
alone. This spec's edits in the shared files are confined to:

| Shared file | 058's edit |
|---|---|
| `src/libshader/shading/situation.cpp` | rows 1 to 3's block (the grid and raster rules replaced by the origin dispatch), the photon rule's origin condition, the no-ray return, the header comment's row lines. The shadow rule (rows 5, 6) is untouched. |
| `src/libshader/shading/situation.h` | the enum, one trailing member, the `rasterHider` member removed, the header comment |
| `src/ri/hiders/shadingProducer.cpp` | one new parameter, one assignment, the `rasterHider` line removed |
| `src/libshader/shading/rendererServices.h` | the constant and one history block on top (not edited by 060) |
| `src/libshader/shading/shading.cpp` | the two `None || Camera` lines only (`:1138`, `:1655`) |
| `tests/shading_contract/CMakeLists.txt`, `case_producer_situations.cpp` | the new registrations and the approved expectation edits (likely shared with 060's probes) |

Whichever spec merges second rebases these hunks; none of them overlaps a shadow-rule line today.

## R12. Documents and the scope of SC-006's document search

**Decision.** The documents corrected by this spec: `src/libshader/shading/shaderGlobals.h` (the `RayType` comment),
`situation.h`/`situation.cpp` (comments), `hider.h` (`rasterizes()` and `shadeSurface()` comments), `rendererServices.h` (history),
spec 029's `contracts/point-source-and-globals.md` (the producer's row for `rayType`, the branch table row "`g.rayType == None &&
g.hitMode == Primitive`", the corrected rules 3 and 4) and spec 035's `contracts/consumer-and-backend.md` (the interim-rule paragraph),
each change with a dated "amended by spec 058 (2026-MM-DD)" line; `DEVNOTES_DETAILS/CLOSURES.md` (the interim sentence of "The
consumer"); `CLAUDE.md` gotchas 28 (the 2.9.0 history sentence), 35 (the classification sentence), 49 (the interim sentence) and 50
(its last item: "ray type `None`"), plus the Recent Changes and Active Technologies entries; `DEVNOTES.md` (status); `NEWS.md` (the
entry); the test comments listed in R7 and R8.

**Spec 029's `data-model.md`** (rows 1 and 2 of its corrected situation table, lines 82-83) states the old rows too, and 029's contract
says that data model "carries the corrected table". It gets the same dated amendment as the contract (D3, approved 2026-12-03), since
otherwise the contract and the table it points to disagree.

**SC-006's search scope** (D6, approved 2026-12-03: current documents only) is: `src/`, `tests/` (comments), `DEVNOTES.md`, `DEVNOTES_DETAILS/`, `CLAUDE.md`, `NEWS.md`,
`docs/`, spec 029's contract and data model (D3) and spec 035's contract. Out of scope, as records of merged specs that the
history entries of this spec supersede: spec 026's data model and contracts (by ruling), spec 035's `plan.md`, `validation.md`,
`claude-md-draft.md` and `tools/proposed/`, spec 054's `spec.md`, `validation.md` and `claude-md-draft.md`, and this spec's own
directory. The search is a task with its command in [quickstart.md](quickstart.md).

**Not this spec's.** The architecture brief (`docs/architecture/openrender-revamp.html`) lists 058 as "in progress"; refreshing it is
the maintainer's step when a roadmap spec merges, not a task here (no task may depend on the merge, FR-015).

## R13. RISpec 3.2

RISpec 3.2 defines no ray type, hit mode or `rayinfo()` (spec, "What RISpec 3.2 says"); nothing here contradicts it. The camera
reading follows section 9 (shading as rays cast from the eye) and section 4.2.6 ("camera rays" for objects directly visible to the
camera, in a renderer without ray tracing). Section 6's start-of-shutter rule and every hit mode are untouched.
