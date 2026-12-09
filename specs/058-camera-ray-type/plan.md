# Implementation Plan: The Camera Ray Type at the Source

**Branch**: `058-camera-ray-type` | **Date**: 2026-12-03 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/058-camera-ray-type/spec.md` (clarified 2026-12-02, no question open). GitHub #267. Starting
tree: master `13f58c75` (#284, #288 and #291 included).

## Summary

Every batch shaded because the camera sees it gets `RayType::Camera` in reyes, zbuffer and raytrace (cells and per hit), and `None`
keeps only the batches with no ray. The producer states each batch's origin (camera visibility, traced ray, displacement, none) in a new
internal member of `ShadingSituation`, at the ten `CHider::shadeSurface()` call sites (all in Hiders; Geometry untouched), and
`classifyShading()` decides from the origin instead of guessing from the batch's shape and the hider kind (the `rasterHider` input is
removed). `shade()`'s two `None || Camera` tests become `Camera` tests, with the same effect on every batch. `ShaderGlobals`, the
`RayType` values, the closure and Bxdf ABIs and the shader formats are unchanged; `kRendererServicesVersion` steps 2.8.0 -> 2.9.0
(MINOR, breaking within 2.x). No image changes, by construction (research R6) and by measurement: spec 054's byte oracle (copied into
this spec) recorded on the starting tree before the first source edit and checked after, plus the determinism sweep, on macOS and
Linux. New tests: a classify-only contract test, a rendered matrix over every camera hider and camera-hit setting by three shading
rates by eight primitive kinds, the cells coverage of the closure path that spec 054 left to this spec, and a source scan.

## Technical Context

**Language/Version**: C++20 (`-Werror`), CMake >= 3.19; the test scripts in CMake; the oracle in Python 3 (standard library, `python3 -I`)

**Primary Dependencies**: none new

**Storage**: N/A; memory only. The oracle records (`specs/058-camera-ray-type/oracle/*.json`) are spec-local files

**Testing**: ctest, labels `shading_contract`, `closuremode`, `closures`, `architecture`, `determinism-sweep`; new label `camera_ray_type`
on the new tests (also labelled with their family's label)

**Target Platform**: macOS (Apple Silicon, Clang) and Linux (Ubuntu 24.04, GCC 13 `-Werror`)

**Project Type**: renderer library and CLI (`orender`)

**Performance Goals**: none; the change is one enum compare per batch, replacing two

**Constraints**: every image, data file, hash and statistics counter byte-identical to the starting tree (US3, SC-004); no threshold
widened, no test disabled; no new include or link edge outside Principle VIII's table (FR-008); no task depends on the merge (FR-015)

**Scale/Scope**: 11 source files (all in Shading and Hiders), 6 test files edited (the 5 of 2026-12-02 and `case_point_source.cpp`, D2), 4 new tests (10 ctest
entries, all labelled `camera_ray_type`; 9 without the JIT), 2 merged-spec contracts and spec 029's data model amended (D3), 6 documents

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

**I. Clean code**: the classifier loses a hider-kind input and two inferences; the origin is a named enum, not a flag. Pass.

**II. Language standards**: C++20 `enum class` with a fixed underlying type; no extension. Pass.

**III. Test-driven development**: the new tests are written first and are red on the starting tree (quickstart step 1:
`OriginClassification` fails to build, the matrix and the closure cells test report `None`, the source scan finds two matches); the
approved expectation edits are made with the tests that they pin, before the source change; the source change turns them green.
Pass.

**IV. CLI**: no CLI change. N/A.

**V. Minimal dependencies**: none added. Pass.

**VI. Platform targeting**: validated on macOS and Linux (GCC 13 `-Werror`, which has caught Clang-silent errors before). Pass.

**VII. Documentation**: the services history, `NEWS.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/CLOSURES.md`, `CLAUDE.md` gotchas and the two
merged contracts are corrected in the same change ([contracts/document-amendments.md](contracts/document-amendments.md)). No site
page states a ray type (searched: `docs/` holds only the architecture brief, whose refresh is the maintainer's step at merge). Pass.

**Principle VIII — Domain Separation and Modular Boundaries** (every plan):

- [x] Domains touched are named: **Shading** (`src/libshader/shading/`: `situation.{h,cpp}`, `shading.cpp`, `shaderGlobals.h`
      comment, `rendererServices.h`) and **Hiders** (`src/ri/hiders/`: `hider.h`, `shadingProducer.cpp`, `gridShading.cpp`, `reyes.h`,
      `reyes.cpp`, `cellShading.cpp`). Geometry, the renderer core and every other domain are untouched (`IRayContext` and `IDicer`
      unchanged: `CHider`'s overrides state the origin).
- [x] No new cross-domain dependency: `hider.h` includes `situation.h` (Hiders -> Shading, an allowed edge that
      `shadingProducer.cpp` already uses); nothing in Shading names a hider. No dependency on the renderer core.
- [x] The altered Hiders -> Shading interface (`ShadingSituation`, `classifyShading()`) is specified in
      [data-model.md](data-model.md) and [contracts/classification.md](contracts/classification.md).
- [x] No hider-specific special case: the change **removes** one (the classifier's `rasterHider` input); the label is the same for
      every camera hider and primitive (the rendered matrix measures it).
- [x] No plug-in interface (shadeop, procedural, display) changes. Shading's own boundary steps `kRendererServicesVersion` 2.8.0 ->
      2.9.0, documented ([contracts/services-version.md](contracts/services-version.md)).
- [x] Registered violations: none touched. DB-018's Direction (the explicit ray type and hit mode) is not extended; the allowlist and
      the metrics baseline stay unchanged (SC-008, `-L architecture`).

**Gate result (pre-research)**: pass. **Re-check after Phase 1 design**: pass; the design adds no edge, no allowlist line and no
interface outside Shading/Hiders.

## Design

The full rationale is in [research.md](research.md); the entities in [data-model.md](data-model.md).

1. **The origin** (`libshader::BatchOrigin`, `situation.h`): `None` (0, the default), `CameraVisibility`, `TracedRay`, `Displacement`.
   A trailing member `origin` of `ShadingSituation` with a default member initializer; `rasterHider` removed (R2, R5).
2. **The producer** states it: `shadeSurface()` takes a required `BatchOrigin` and asserts its consistency with `displaceOnly`, the
   ray depth and the shadow state in debug builds. `CHider::shade` states `TracedRay` (every Geometry ray hit, the raytrace camera's per-
   hit shading included: R3), every pass and probe `Displacement`, REYES's full 0-D point shading `CameraVisibility`, and
   `shadeGridVertices()` maps its own flag (`Displacement` or `CameraVisibility`), so REYES's grids, its strata and the raytrace cells
   are camera visibility without an edit at each of their call sites (data-model section 4).
3. **The classifier** ([contracts/classification.md](contracts/classification.md)): the passes, then no-ray, then photon (traced ray
   only), shadow, camera visibility -> `Camera`, traced ray -> `Camera` at depth 0, `Secondary` deeper. Every `TracedRay` and
   `Displacement` result equals the starting tree's; rows 1 and 2 go from `None` to `Camera` (R4).
4. **`shade()`**: the two `None || Camera` tests become `Camera` tests (R6). `ClosureBatch::rayType` follows automatically.
5. **Services**: 2.9.0 and its history entry; the `RayType` comment (R10).

## Files to change

| File | Change |
|---|---|
| `src/libshader/shading/situation.h` | `BatchOrigin`; `origin` member; `rasterHider` removed; header comment |
| `src/libshader/shading/situation.cpp` | the origin dispatch (rules 3, 4, 6, 7, 8); comments |
| `src/libshader/shading/shading.cpp` | `:1138` and `:1655` only |
| `src/libshader/shading/shaderGlobals.h` | the `RayType` comment only |
| `src/libshader/shading/rendererServices.h` | `{2, 9, 0}` and the history entry |
| `src/ri/hiders/hider.h` | `shadeSurface()`'s parameter; `shade`/`displace` overrides state the origin; comments of `shadeGridVertices()` and `rasterizes()`; include `situation.h` |
| `src/ri/hiders/shadingProducer.cpp` | the parameter, `situation.origin = origin`, the debug asserts; the `rasterHider` line removed |
| `src/ri/hiders/gridShading.cpp` | the mapped origin in the one `shadeSurface()` call |
| `src/ri/hiders/reyes.h` | `probe` states `Displacement` |
| `src/ri/hiders/reyes.cpp` | the five direct `shadeSurface()` calls (`:802`, `:882`, `:919`, `:948`, `:980`) |
| `src/ri/hiders/cellShading.cpp` | `CCellDicer::probe` states `Displacement` |

**Tests edited** (R7): `tests/shading_contract/case_situations.cpp` (expectations rows 1 and 2; inputs: the origin per report and in
`classifyOnly()`, the `raster` argument removed, row 14 asserts `None`: D1), `case_producer_situations.cpp` (expectations and required
tuples; `sit_row8_displace` also requires its camera grid), `case_globals_double.cpp` (`:259`), `case_point_source.cpp` (`:177`, `:196`:
D2), `tests/closures/test_mode_step.cpp` (`:80-82`) and `test_mode_det.cpp` (header, `:77-79`), each `None` -> `Camera` plus a
`count(None) == 0` assertion in the two closure files.

**Tests added** (R8): `ShadingContract_OriginClassification` (its own executable, `test_shading_contract_origin_classification`, linked like the standalone
program, from `tests/shading_contract/case_origin_classification.cpp`, so that its compile failure on the starting tree does not hide the
other tests' runtime red); `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-hits,raytrace-cells-slo,reyes-threads}` (its own
rendered program, as `test_shading_contract_situations` is, with per-primitive archives under `tests/shading_contract/scenes/camera_ray_type/`;
shipped shaders only; eight primitives by three rates, plus a displaced patch, a moving patch (17 time strata on reyes and the cells) and a
`camerahitmode "primitive"` case asserting `SHADEBRANCH_CAMERA_PRIMITIVE`; the implicit and dlo fixtures' paths through the environment); `ClosureMode_RayType_raytrace-cells` (`tests/closures/test_mode_step.cpp` section, `clmode::SScene::cameraHits`,
default `hits`); `CameraRayType_SourceScan` and `CameraRayType_SourceScan_Fixture` (`tests/shading_contract/check_camera_ray_type.cmake`
and a fixture file). All registered in the family's `CMakeLists.txt`, with the new label `camera_ray_type`. The three `hits`-pin comments
in `tests/closures/{mode_support.h,bxdf_support.h,test_harness.cpp}` name the new closure test.

**Documents** ([contracts/document-amendments.md](contracts/document-amendments.md)): spec 029's `contracts/point-source-and-globals.md`
and `data-model.md` (D3), spec 035's `contracts/consumer-and-backend.md`, `DEVNOTES_DETAILS/CLOSURES.md`, `CLAUDE.md` gotchas 28, 35,
49 and 50 with the Recent Changes and Active Technologies entries, `DEVNOTES.md`, `NEWS.md`.

**Validation tooling**: `specs/058-camera-ray-type/tools/oracle.py` (a copy of spec 054's, `SPEC` pointed here),
`specs/058-camera-ray-type/oracle/` (records, the copied exclusion list), `validation.md`.

## Validation (how SC-001 to SC-008 are measured)

| SC | Measured by |
|---|---|
| SC-001 | `ShadingContract_CameraRayType_*`: zero camera batches reporting `None` in every cell (the moving patch's 17 strata included); at least one camera batch wherever the primitive draws |
| SC-002 | the same matrix (displacement batches, the cells' layout capture), `OriginClassification` (the default), `case_globals_double` rows 8, 9, 14 |
| SC-003 | `ShadingContract_Situations` and `_ProducerSituations` (rows 3 to 7 and 10 unchanged), `OriginClassification` invariant 5; the matrix's `camerahitmode "primitive"` case (the camera-primitive branch, `shading.cpp:1138`, on every path) and the oracle's `camerahitmode-*` scenes (the opacity overwrite, `:1655`) |
| SC-004 | the oracle, case A, recorded before the first source edit and checked after, macOS and Linux; the determinism sweep (entry count and results) |
| SC-005 | the diff of `tests/`: only the files of R7 change an expected value; no threshold or `DISABLED` property touched |
| SC-006 | `CameraRayType_SourceScan` (code); the document search of [quickstart.md](quickstart.md) step 5, scope as defined in research R12 |
| SC-007 | `OriginClassification` invariants 1 to 3; the matrix across hiders |
| SC-008 | `ctest -L architecture` with `tests/architecture/allowlist.txt` and the metrics baseline unchanged |

**Ordering constraints for the tasks** (no task may depend on the merge):

1. Build the starting tree and record the oracle baseline and the sweep's entry list **before any source or test edit** (the build
   is also the red run's build). Linux: the same, on the per-spec remote tree, before the change is synced.
2. Write the new tests and make the approved expectation edits; show them red in two kinds (quickstart step 1): the targets that use
   `BatchOrigin` fail to compile on the unmodified source; the others compile and fail at run time with `None`.
3. The source change (Shading, then Hiders: the Shading change alone fails to compile the producer, so they land in one phase).
4. Green, then the oracle check, the sweep, the everyday run and `-L architecture`; then Linux.
5. Documents.

Long runs (the sweep, the everyday run, the Linux chain) are background tasks the coordinator watches; each job runs through `cpujob`.

## Shared files with spec 060 (#286)

Spec 060 (`060-shadow-consistency`) runs in parallel and shares `situation.cpp` and `shadingProducer.cpp`. This spec keeps its hunks in those files separable (research R11):
`situation.cpp` (the camera and no-ray rules and the photon rule's origin condition; the shadow rule untouched), `situation.h` (one enum,
one member added, one removed), `shadingProducer.cpp` (one parameter, one assignment, two asserts, one line removed),
`rendererServices.h` (the constant and one history block on top), `shading.cpp` (two lines). Whichever spec merges second rebases the
`situation.cpp` and `shadingProducer.cpp` hunks and its test references (060's probes shade through cells and per hit, so its receivers
meet the `Camera` label). The test files `tests/shading_contract/CMakeLists.txt` and `case_producer_situations.cpp` are likely shared as well: the same rebase rule. Spec 060 does not step `kRendererServicesVersion` (its plan, confirmed 2026-12-03): this spec takes 2.9.0
whatever the merge order, and `rendererServices.h` is not shared.

## Risks

1. **A producer path missed by the inventory.** If a full-pass camera batch reached `shadeSurface()` from a call site not in R1, it
   would be stated wrongly or fail to compile (the parameter has no default, so a missing statement cannot compile). Mitigation: the
   required parameter and the matrix's non-zero camera-batch counts per primitive, both effective in the Release suite; the producer's
   asserts compile out there and help only in a debug build.
2. **The input edits of `case_situations.cpp`** (D1, approved) move the producer's origin statement into the test for its scenes. The derivation cannot mask a defect (R7), and
   `ProducerSituations` plus the matrix read the producer's real label.
3. **An intermittent failure misread as a regression.** The known flaky tests (`ShadingParity_AmbientAccumulation`, the
   `ShadingContract_RealAnswersInterp_Messages`/`_MessageRequests` crash, Linux #45 and #122) are re-run alone before any conclusion;
   the oracle is the byte proof, not the visual thresholds.
4. **The oracle baseline taken after an edit** would compare the change with itself. Mitigation: ordering constraint 1; the record's
   header names the commit it was built from.
5. **Merge order with spec 060**: a conflict in the two shared files' hunks (handled above; no version renumbering, no merge-dependent task).
6. **The implicit fixture draws only near the eye** (gotcha 35, #144): the matrix places it there, as `ImplicitHit_*` does, or its
   raytrace cells would report no batch and fail the non-zero rule.

## Decisions (approved by the maintainer, 2026-12-03)

- **D1**: the edits beyond the `None` -> `Camera` wording of the 2026-12-02 approval, all in the approved files, are made: `case_situations.cpp`
  gets input edits (each rebuilt situation states the origin its scene's producer states, from the report's facts and the scene's hider;
  `classifyOnly()` states `TracedRay` and loses its `raster` argument, since the input is removed; row 14 additionally asserts `None`);
  `case_producer_situations.cpp`'s `sit_row8_displace` also requires its `(Camera, Shade, Grid)` camera grid; `test_mode_step.cpp` and
  `test_mode_det.cpp` each gain a `count(None) == 0` assertion next to the edited one (research R7). They only strengthen the tests and
  change no expected value beyond the approved ones.
- **D2**: `case_point_source.cpp`'s two doubles (`:177` the grid, `:196` the 0-D point set) move from `None` to `Camera`: they describe
  camera situations (research R7); the test's result cannot change.
- **D3**: spec 029's `data-model.md` rows 1 and 2 get the same dated "amended by spec 058" line as its contract
  ([contracts/document-amendments.md](contracts/document-amendments.md)).
- **D4**: `ShadingSituation::rasterHider` is removed (research R5); the hider-kind half of SC-007 is structural plus the rendered matrix.
- **D5**: `ClosureMode_RayType_raytrace-cells` (the cells coverage of the closure path that spec 054 left to this spec; the `hits` pins stay)
  and `CameraRayType_SourceScan` with its `WILL_FAIL` fixture are added (research R8).
- **D6**: SC-006's document search covers only current documents, the scope of research R12 (merged specs' plans, validations and drafts
  excluded).

## Project Structure

### Documentation (this feature)

```text
specs/058-camera-ray-type/
├── spec.md
├── plan.md                       # this file
├── research.md                   # R1 to R13
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── classification.md         # classifyShading() after the change
│   ├── services-version.md       # 2.9.0 and the RayType comment
│   └── document-amendments.md    # what each document says after the change
├── checklists/requirements.md
├── tools/oracle.py               # (implement) copy of spec 054's oracle, SPEC pointed here
├── oracle/                       # (implement) records and the copied exclusion list
└── tasks.md                      # /speckit-tasks
```

### Source Code (repository root)

```text
src/libshader/shading/   situation.{h,cpp}, shading.cpp, shaderGlobals.h, rendererServices.h        (Shading)
src/ri/hiders/           hider.h, shadingProducer.cpp, gridShading.cpp, reyes.{h,cpp}, cellShading.cpp  (Hiders)
tests/shading_contract/  case_situations.cpp, case_producer_situations.cpp, case_globals_double.cpp, case_point_source.cpp,
                         case_origin_classification.cpp (new), case_camera_ray_type.cpp (new),
                         scenes/camera_ray_type/ (new), check_camera_ray_type.cmake (new), CMakeLists.txt
tests/closures/          test_mode_step.cpp, test_mode_det.cpp, mode_support.h, bxdf_support.h, test_harness.cpp, CMakeLists.txt
```

**Structure Decision**: the existing tree; the new contract tests live with spec 026's and 029's in `tests/shading_contract`, the closure
cells coverage with spec 035's tests in `tests/closures`.

## Complexity Tracking

No constitution violation to justify.
