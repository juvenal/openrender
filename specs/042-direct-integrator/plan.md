# Implementation Plan: Direct Integrator

**Branch**: `042-direct-integrator` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/042-direct-integrator/spec.md` (clarified 2026-12-15, nine answers), starting tree `3a332e31`.

## Summary

`Integrator "direct"` is the first integrator that renders a frame itself:
- it lights `Bxdf`-governed objects from their closure trees with the light service's samples, and adds EDF emission;
- it takes one BSDF sample per light sample, weighted by the power heuristic (MIS), for area lights;
- it spawns no bounce;
- it does all of this on reyes, zbuffer and raytrace alike.

`Surface`-only objects keep rendering through D6's fallback. `classic` stays the byte-identical default.

The technical core is **D20 on every hider** (FR-030). The plan proves a design and keeps D20 as written:
- The material (the tree) is evaluated at the grid vertices at `ShadingRate`.
- For each visible fragment, the rasterizers record a *material reference* (grid, quad, `u`, `v`, time) instead of a lit colour. The record sits behind a grid flag outside the draw dispatch, the way gotcha 47 added `RASTER_CONSTANT_SHADING`.
- At each bucket's `rasterEnd`, before compositing, a generic `CHider` resolve rebuilds each visible sample: geometry per hit, and the tree by the FR-031 corner rule.
- The resolve hands the batch to the integrator's new `render` slot. `render` lights it in a 0-D sample-point state and writes the colours back.

Under `direct`, opacity does not depend on lighting, so every visibility decision is final before the deferral; only colour waits. The raytrace hider uses the same reconstruction on its 054 cells and is delivered first. Research R3 has the proof, the cost model and a measured gate.

## Technical Context

**Language/Version**: C++20 and C17 (`integratorAbi.h`, `film.h`, `transportServices.h`, `lightAbi.h` and `capability.h` are strict C17); CMake
>= 3.19; `-Werror` (Clang on macOS, GCC 13 on Ubuntu 24.04).

**Primary Dependencies**: none new. In-tree: the light service (041), the closure tree, registry and BSDF table (035), the cells and strata
(054), the emitter registry (057), the sampler (039), the registries (030).

**Storage**: N/A; memory only. The byte oracle's records and the generated scenes are spec-local files.

**Testing**: ctest through `cpujob`: new labels `direct`, `direct_matrix`, `direct_d20`, `direct_mis`, `direct_parity`, opt-in `direct-cost`;
`^determinism$` and the sweep gain entries; the byte oracle (052's tool) for inertness.

**Target Platform**: macOS 13.3+ (Apple Silicon) and Ubuntu 24.04.

**Project Type**: renderer (libraries and the `orender` CLI).

**Performance Goals**: recorded, not gated by ctest (SC-010). The cost of lighting per visible sample comes from D20 itself; deferral adds no overdraw. A
measured gate opens Phase 5 (R3.7, decision M1: stop above 2x).

**Constraints**: classic byte-identical (FR-038); no allowlist line; no new `CRenderer::` reference in a hider file; every new test red first;
no widened threshold.

**Scale/Scope**: about 9 new source files and 30 edited; about 120 new tests; 36 new sweep entries.

## Constitution Check

*GATE: passed before Phase 0; re-checked after Phase 1 (below).*

| Principle | Check | Status |
|---|---|---|
| I Clean code | one estimator, one resolve, one corner rule, shared by every hider and path | pass |
| II Language | C++20; the ABI headers strict C17 | pass |
| III TDD | every task pair is test then code; red before green (a test of earlier-built behaviour may be green on arrival with a recorded mutation, FR-039 as amended 2026-12-15); tolerances measured | pass (enforced by tasks) |
| IV CLI | `orender` exits -1 on the `error` fallback and on a refused pair, like today's errors | pass |
| V Dependencies | none added | pass |
| VI Platforms | macOS and Linux validation, GCC 13 `-Werror` | pass |
| VII Documentation | developer documents only; `Direct_DocPaths` reads `DEVNOTES_DETAILS/`, not the site | pass |
| VIII Domains | see below | pass |

**Principle VII — Documentation and Site Management** (every plan):

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site;
      checks on documentation read the developer documents (`docs/site/data/roadmap.yaml` is updated as data, read by no test)

**Principle VIII — Domain Separation and Modular Boundaries** (every plan):

- [x] Domains touched are named:
  - Transport: the integrator, the film, the services table.
  - Shading: the consumer amendment, the sample-point scope, the corner rule, the MIS contract, `evalDirect`, `emissive`.
  - Geometry: `CEmitterSet::intersect`.
  - Hiders: the capture, the rasterizer hooks, the resolve, the cells.
  - Graphics State and Scene Interface: the `surfacefallback` token.
  - Renderer core: the installs, the services' implementation, the frame view.
- [x] No new cross-domain dependency outside the allowed table:
  - Transport -> Shading, Graphics State.
  - Hiders -> Transport, Shading, Geometry.
  - Shading -> Geometry is **not** used: the emitter query reaches Geometry through Shading's own `IAreaLightSampler`, which the hiders implement.
- [x] Every added or altered cross-domain dependency has its interface specified: `contracts/integrator-abi-2.1.md`,
      `contracts/consumer-and-scope.md`, `contracts/mis-pdf.md`, `contracts/visibility-samples.md`
- [x] No hider-specific special case: the capture, the resolve and the reconstruction are `CHider` code. Each hider only says where samples come
      from (fragments, the zbuffer, cell hits) and where the film writes.
- [x] Changed plug-in interfaces step their versions:
  - integrator 2.0.0 -> 2.1.0;
  - light ABI 1.0.0 -> 1.1.0;
  - `kRendererServicesVersion` 2.9.0 -> 2.10.0 (decision M2);
  - closure ABI 1.0.0 and Bxdf 1.1.0 unchanged; shadeop, procedural and display unchanged.
- [x] Registered violations not extended: no hider file adds a `CRenderer::` read (the film layout and the integrator arrive through
      `CHider::attachTransport`, R12); DB-011 is untouched (it is spec 064's)

**Re-check after Phase 1**: pass.
- The design adds the edges above and no other.
- The rasterizer hook is a grid flag outside the draw dispatch, so the generated file does not change.
- A classic frame executes no new code that changes a value (R13).

## Decisions record (maintainer, 2026-12-15)

The plan put eight decisions to the maintainer; on 2026-12-15 each was answered with the option the plan recommended. The alternatives
that were set aside, and the reasons, stay in `research.md`.

| # | Decision | Where it is written |
|---|---|---|
| M1 | **The deferred bucket-end design is approved** (R3). The first task of Phase 5 is a measured prototype that lights with a constant colour. The implementer **stops and reports** if, on the gate scene, reyes direct takes more than **2x** raytrace direct's time, or uses more than **2x** classic reyes's peak RSS. | research R3.7, `contracts/visibility-samples.md` section 8 |
| M2 | **The emitter a BSDF ray hits** is found by `CEmitterSet::intersect` over the light's own sampling tables. Shading reaches it through `IAreaLightSampler::intersectEmitters`, which has a default body answering "no hit". Visibility is the existing `occluded` probe. `kRendererServicesVersion` 2.9.0 -> 2.10.0, additive. | research R10, `contracts/mis-pdf.md` section 4 |
| M3 | **Light ABI 1.0.0 -> 1.1.0**: an optional `evalDirect` slot, plus `CLightService::evalLight`. | research R10, `contracts/mis-pdf.md` section 5 |
| M4 | **`IClosureConsumer` is amended**: `ClosureBatch` gains `Os` and the optional outputs `Ci`/`Oi`; rule 3 permits calls to the light service and the sample-point scope; a frame consumer slot is added; `RiWorldBegin` recomputes `usedParameters` once for a pre-world `Bxdf`. | research R5, `contracts/consumer-and-scope.md` |
| M5 | **A C `OrTransportServices` table and a C `OrTransportFilm` table now.** The built-in `direct` uses them. Spec 064 extends them. | research R7, R8, `contracts/integrator-abi-2.1.md` |
| M6 | **Plastic tolerance.** The diffuse-only comparison (`Ks 0`) uses the noise tolerance now. The full-plastic tolerance is recorded at its first measurement, in Phase 3. **That task stops for the maintainer's approval**, and the value is never widened afterwards. | research R16, `contracts/tests.md` section 4, spec US5 AS3 and SC-006 |
| M7 | **Holdout.** A grid that is full holdout at every vertex takes the matte path. A partial holdout scales the radiance only, with one notice per frame. | research R2, `contracts/estimator-and-cells.md` section 1 |
| M8 | **Pre-approved moves.** Two moves are approved ahead of time: re-capturing `tests/unit/scene_interface/reference/declared_set.txt` (126 -> 127 variables, the one `surfacefallback` line), and the `tests/lights/check_doc_paths_mutation.cmake:160` edit (1.0.0 -> 1.1.0). The implementer records each in `validation.md`. **Any other re-capture or test edit still stops.** Three more moves were pre-approved on 2026-12-15 (tasks-stage Q1 a) as by-construction consequences of M2 and M3, with the same recording rule: `tests/lights/light_layout_c17.c` and `tests/lights/test_light_abi_layout.cpp` (light ABI 1.1.0 and the new table size: tasks T054a, T054b) and `tests/lights/test_light_no_services_step.cpp` (services 2.10.0: T056a). Four more were pre-approved on 2026-12-15 at the analyze stage (Q1 A), because the 1.1.0 and 2.1.0 steps break existing tests by construction: the trailing `nullptr` of the positional tables in `tests/unit/registry/integrator_doubles.cpp` (T043a) and `tests/lights/light_registry_testkind.cpp` and `test_service_selection.cpp` (T054c), the `newerMinor` table of `tests/lights/test_light_registry.cpp` (1.1.0 becomes 1.2.0: T054d) and the `version` and `history_row` mutations of `check_doc_paths_mutation.cmake` (lines 122 to 127: T058a). The list of existing items that move is therefore **nine files**. | `contracts/tests.md` section 7 |

Two more points recorded the same day:

- **Correction:** #158 is merged on master (`64907f9b`), so it is no longer open. #144, #202 and #166 are still in progress in the bug-fix session, and master is merged into this branch before implement. After that merge, the scenes that record images are re-measured if any of these fixes landed (research R14).
- **The atmosphere-order fix is part of this plan.** `shade()` runs the atmosphere before `deliverClosures` (`shading.cpp:1741-1749` against `:1768`). For a `Bxdf` batch it would therefore fog `Ci = 0`, and the consumer's output would then overwrite the fog. Under `direct`, a `Bxdf` batch's atmosphere runs on the lit colour instead: after the consumer's outputs are copied on the per-hit path, or, on the deferred paths, on a staging buffer inside the sample-point scope (`SamplePointScope::runAtmosphere`) before the hider writes the final colour, opacity and `Ci` channels. A fog that changes `Oi` does not revisit the depth and opacity decisions already taken (a stated limit). Classic plans keep today's order, byte for byte (research R2, `contracts/estimator-and-cells.md` section 3). Phase 2 implements the Shading rule; Phases 3 and 5 test it per path.

## Version steps

| Interface | From | To | Kind |
|---|---|---|---|
| integrator interface (with the capability vocabulary) | 2.0.0 | 2.1.0 | MINOR, additive (`render`, host services, frame view, film; three capability names defined) |
| light ABI | 1.0.0 | 1.1.0 | MINOR, additive (`evalDirect`) |
| `kRendererServicesVersion` | 2.9.0 | 2.10.0 | MINOR, additive (`IAreaLightSampler::intersectEmitters`; decision M2) |
| closure ABI, Bxdf interface, `.rslo`, `.slo`, display, shadeop | | unchanged | |

## Expected changes to images and references

- Under `classic`, and for `Surface`-only scenes under `direct`: none, proved by the byte oracle.
- New references only for new `direct` scenes, captured once.
- Nine existing files move by construction, each pre-approved and recorded in `validation.md`:
  - `tests/unit/scene_interface/reference/declared_set.txt` (the one `surfacefallback` line; decision M8);
  - `tests/lights/check_doc_paths_mutation.cmake` (the light-guide mutation test; decision M8);
  - `tests/lights/light_layout_c17.c` and `tests/lights/test_light_abi_layout.cpp` (light ABI 1.1.0 and the new `OrLightKindTable` size; decision M3; tasks T054a, T054b);
  - `tests/lights/test_light_no_services_step.cpp` (services 2.10.0; decision M2; task T056a);
  - `tests/lights/check_doc_paths_mutation.cmake` again, its `version` and `history_row` mutations (lines 122 to 127, retargeted to 1.2.0; analyze Q1 A; T058a);
  - `tests/lights/test_light_registry.cpp` (`newerMinor` 1.1.0 becomes 1.2.0; T054d);
  - `tests/unit/registry/integrator_doubles.cpp`, `tests/lights/light_registry_testkind.cpp` and `tests/lights/test_service_selection.cpp` (the new trailing `nullptr` of their positional tables, if `-Wmissing-field-initializers` fires under `-Werror`; T043a, T054c).
  Any other existing test that pins a value this spec moves stops the work (the standing stop, tasks T042 and T016).
- Documents quoting the stepped versions are edited in step: `LIGHT_SERVICE.md`, `SHADING_LIBRARY.md`, NEWS.md and ChangeLog.md (`Shade_DocPaths`
  requires them to name the header's `kRendererServicesVersion`, so they gain the 042 entry naming 2.10.0), `PLUGIN_ABI.md`, `CLOSURES.md`, and
  gotcha 28's history in the CLAUDE.md addition drafted in the spec directory.
- New behaviour in a new cell: a `Bxdf` object's `Atmosphere` runs per visibility sample on the lit colour (it used to have no lit colour to run on).

## Phasing for tasks

Every phase ends with `ctest -L architecture` green and a pause for the maintainer's commit.

1. **Setup.**
   - The build tree; the starting-tree build and the oracle's baseline.
   - The sample sites in `sampling.h`, with 062's block reserved.
   - The test directories and labels; the `gen_scenes.py` skeleton.
2. **Foundational** (no image changes; oracle run at its end).
   - Integrator 2.1.0 (`render`, `OrRenderWork`, `OrTransportFilm`, `OrIntegratorFrame`, `OrTransportServices`), the capabilities, `direct`
     registered with `configure` (`lightsamples`) and the pair check; `CHider::attachTransport`.
   - The `surfacefallback` token through the four layers, `ribOut` and the bindings (the M8 re-capture here, recorded in `validation.md`).
   - `ClosureFrame::transport` and the FR-020 rows in `planSurfaceStep` (Surface fallback, `error`).
   - The consumer amendment, the frame slot and the pre-world recompute; the sample-point scope.
   - The atmosphere-order rule in `shade()` (a `Bxdf` batch's atmosphere runs on the lit colour; classic order unchanged).
   - The MIS contract header; light ABI 1.1.0 `evalDirect` for the kinds (with the pre-approved M8 edit of `check_doc_paths_mutation.cmake:160` and
     the two pre-approved pin edits `light_layout_c17.c` and `test_light_abi_layout.cpp`, T054a and T054b, each recorded in `validation.md`);
     `CEmitterSet::intersect` and `intersectEmitters` (services 2.10.0, with the pre-approved pin edit of `test_light_no_services_step.cpp`, T056a).
   - The corner rule (`closureTreeBlend`) and its descriptors; the `emissive` Bxdf.
   - The estimator against doubles, with no hider: the convention, delta and area lights, the notices, `__nondiffuse`/`__nonspecular`, no NaN.
3. **US1 + US8 on raytrace** (raytrace first). Raytrace starts providing the three capabilities here.
   - The consumer path: per-hit, fallback, point and secondary hits; the atmosphere after the output copy.
   - The cell tree field, the armed capture in `ensure`, and the cell `render`.
   - Tests on raytrace: closed forms, soft shadows, eligibility, self-shadowing lights, thread and `-P:2` identity.
   - The first full-plastic measurement (M6): the task records the tolerance and **stops for the maintainer's approval**.
4. **US3 + US4 on raytrace.**
   - The fallback cells on raytrace: byte identity of `Surface`-only scenes, `hybrid`, `error`.
   - `Bxdf` under classic as a cell rule on all hiders (classic needs no capability); the interim-rule texts.
5. **D20 on reyes, then zbuffer.**
   - The cost gate first (M1): stop and report if reyes direct exceeds 2x raytrace direct's time or 2x classic reyes's peak RSS.
   - Then the capture armed in `shadeGrid`'s grid and point branches and `shadeStrata`, the hook (with the null store for other grids), the pin, the resolve, the keys and layers, the strata, `ShadingInterpolation "constant"`, the atmosphere on the staged result before the final write, and the `Ci` channels.
   - Reyes, then zbuffer, add the three capabilities to their provides arrays in this phase.
   - US1, US3 and US8 on reyes and zbuffer: the Phase 3 and 4 tests' reyes and zbuffer rows.

   Behaviour at each phase end (every one an image or an explicit diagnostic, D28): after Phase 2, `direct` is refused on every hider (no hider
   provides the capabilities yet); after Phases 3 and 4, it renders on raytrace and is refused on reyes and zbuffer; from Phase 5 on, it renders
   on all three. No phase lights at the vertices: the frame consumer refuses an unarmed camera grid.
6. **US2 + US5**: the matrix suite; hider parity; `Bxdf "diffuse"` against `matte`; plastic.
7. **US6**: emission, presence and holdout on test Bxdf tables registered with `registerBxdf` (not the `cldbl` backend: under `direct` a `Surface` object takes the fallback colour path, so `cldbl`'s trees never reach `direct`); `emissive` end to end.
8. **US7**: MIS in the estimator end to end; `Direct_MisAgreement`.
9. **US9 and validation.**
   - The guide `DIRECT_INTEGRATOR.md` and the other documents (FR-041), and `Direct_DocPaths`.
   - The CLAUDE.md addition drafted in the spec directory.
   - The sweep entries; the oracle on macOS and Linux; the cost figures (SC-010); `validation.md`.

No task depends on the merge.

## Hand-off to spec 064 (#345)

064 builds the hiders' host interface (work, film, outputs) and must reuse 042's film. 042 leaves three things for it:
- `OrTransportFilm`: a Transport C table, extendable by `structSize`, with one member, `writeSamples`.
- The film-layout part of `OrIntegratorFrame`: the offsets of the channels fed by `Ci` and the extra-sample count, filled by the core.
- `CHider::attachTransport`: the core's path for installing the integrator on a hider.

064 appends the commit, the channel-layout query, the pixel filter and deep output to those two records, implemented by the core, and moves the hiders' remaining film reads onto them. 042 adds nothing 064 would have to undo: no film member, no `CRenderer::` read and no allowlist line.

## Project Structure

### Documentation (this feature)

```text
specs/042-direct-integrator/
├── spec.md, checklists/requirements.md   (specify, clarify)
├── plan.md                                (this file)
├── research.md                            (R1-R17)
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── integrator-abi-2.1.md
│   ├── visibility-samples.md
│   ├── consumer-and-scope.md
│   ├── mis-pdf.md
│   ├── estimator-and-cells.md
│   └── tests.md
├── tools/ (gen_scenes.py, oracle.py: at tasks/implement)
└── tasks.md                               (speckit-tasks; not created here)
```

### Source Code (repository root)

```text
src/ri/transport/
├── integratorAbi.h          2.1.0: render, OrRenderWork, OrIntegratorFrame, OrTransportHost
├── film.h                   new: OrTransportFilm
├── transportServices.h      new: OrTransportServices
├── capability.h             light-sampling, ray-occlusion, surface-closures
├── directIntegrator.{h,cpp} new: the table, configure, prepare, render, the estimator
├── renderDispatch.{h,cpp}   new (converge: decision A, kept): integratorCanRender and integratorRender, the failure handling of a batch whose render fails
└── builtinIntegrators.cpp   registers direct
src/libshader/closures/
├── closureConsumer.h        Os, Ci, Oi, wantsOutput()
├── closureStep.{h,cpp}      the FR-020 rows, outputs copied, the transport flag
├── closureFrame.{h,cpp}     transport, fallback option
├── closureBlend.{h,cpp}     new: the corner rule and the blend descriptors (ClosureBlendKind, ClosureBlendField, ClosureBlendDescriptor; closureBlendDescriptor(id) in closureRegistry.h)
└── builtinBxdfs.cpp         emissive
src/libshader/lights/
├── lightAbi.h               1.1.0: evalDirect
├── analyticLights.cpp, meshLight.cpp, classicLight.cpp   evalDirect for the kinds
├── lightService.{h,cpp}     evalLight
└── misContract.h            new: the pdf contract
src/libshader/shading/
├── shading.{h,cpp}          SamplePointScope, the frame consumer slot
├── shaderParameters.cpp     the frame-or-default test
├── areaLightSampler.h       intersectEmitters
└── rendererServices.h       2.10.0 history row
src/ri/geometry/emitterRegistry.{h,cpp}, areaSampling.{h,cpp}   CEmitterSet::intersect
src/ri/hiders/
├── rasterFlags.h            RASTER_DEFERRED_LIGHTING
├── stochasticQuad.h, stochasticPoint.h, zbufferQuad.h, zbufferPoint.h   the hook
├── stochastic.{h,cpp}, zbuffer.{h,cpp}   CFragment::deferred, the per-sample arrays, the resolve call, provides arrays
├── reyes.{h,cpp}            the tree field on CRasterGrid, the pin list, capture in shadeGrid/shadeStrata
├── shadingProducer.cpp      the capture consumer (shadeSurface, while a DeferredCapture guard is open)
├── visibilitySamples.{h,cpp}   new: resolveVisibilitySamples, reconstruction, the film writer
├── treeField.{h,cpp}, treeCapture.{h,cpp}   new: CTreeField and the capture consumer (CTreeCapture)
├── hitMatteProbe.h, deferredReport.h, transportCalls.h   new: the per-hit holdout probe, the deferred test seam, ITransportCalls (the hiders' door to the integrator)
├── cellShading.{h,cpp}      the cell tree field, render for Bxdf hits
├── hider.{h,cpp}            attachTransport, the area-light sampler's intersectEmitters
└── raytracer.cpp            provides array
src/ri/render/                directFrameConsumer.{h,cpp} (the frame consumer), transportServicesImpl.{h,cpp} (the services table over an STransportCall), rendererTransport.{h,cpp} (attachFrameTransport: the frame view), rendererContext.h (defaultSurfaceOfWorld()), the pre-world recompute
src/ri/ri.{h,cpp}, src/common/riVocabulary.h, riTokens.cpp, src/ri/state/{attributes,options,stateVocabulary}.h,
src/ri/render/rendererContext.cpp, rendererDeclarations.cpp, src/ri/output/ (ribOut), src/python, src/lua   the token
src/common/sampling.h         0xFF50-0xFF53, the 062 block reserved
tests/direct/                 new: unit, matrix, parity, mis, d20, determinism, cost, doc paths
DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md (new), CLOSURES.md, LIGHT_SERVICE.md, RENDER_ARCHITECTURE_REFERENCES.md, RIB_GUIDE.md,
BINDINGS_GUIDE.md, PLUGIN_ABI.md, SHADING_LIBRARY.md, DEVNOTES.md, docs/site/data/roadmap.yaml
```

**Structure Decision**: the existing single-project tree; new code goes into the domain directories above.

## Complexity Tracking

No constitution violation to justify. One cost is deliberate: `CStochastic::CFragment` gains an 8-byte pointer that classic frames leave
null (R3.3). The alternative, a parallel array, would need a stable fragment index to key on, and fragments have none.

## Stage notes

- Project rules followed: the worktree's `CLAUDE.md` "Spec-kit agent rules" (identical to the main checkout's; neither has uncommitted changes).
- The optional `before_plan` and `after_plan` auto-commit hooks were declined (no commits by agents).
- Nothing was built or rendered at this stage: the `cpujob` lock was held by another build, and no worktree build exists. The D20 verdict rests on
  the code, with the measured gate placed first in Phase 5.

## Converge notes (2026-12-17): the implementation names the plan did not carry

Accepted by the maintainer on 2026-12-15 as implementation detail and checked here against the code. None changes a contract; each is the answer to a question the plan left open.

| Name | Where | What it is |
|---|---|---|
| `lightKindHasEvalDirect(table)` | `libshader/lights/lightRegistry.h` | true when a light kind's table (light ABI 1.1.0) covers and fills the `evalDirect` slot; the estimator asks it for the "sampled without MIS" notice |
| `emissiveBxdfTable()` | `libshader/closures/bxdfRegistry.h` | the built-in `emissive` table (FR-052): `uniform_edf(emittance)`, no lobe |
| `ClosureFrame::setTransport`, `setSurfaceFallback`, `setDefaultSurface` | `closures/closureFrame.h` | the per-frame inputs of the FR-020 cell rules: Classic or Direct (set in `attachFrameTransport`), the option's fallback, the world's `defaultsurface` (the substitute of a refused Surface) |
| `resolveSurfaceFallback(attribute, option)` | `ri/state/stateVocabulary.h` | the attribute wins when set, else the option |
| `CRendererContext::defaultSurfaceOfWorld()` | `ri/render/rendererContext.h` | the `defaultsurface` the world bound, or empty (what the refused Surface takes) |
| `CAreaHit` | `ri/geometry/areaSampling.h` | the answer of `CEmitterSet::intersect` (point, normal, distance, area density) |
| `SDirectLifecycleCounts`, `transportDirectLifecycleCounts()` | `ri/transport/directIntegrator.h` | counters of create/configure/prepare/render/finish/destroy, read by the lifecycle tests (null in production use) |
| `SRenderFailureReport`, `integratorRender` | `ri/transport/renderDispatch.h` | the frame's once-per-frame `CODE_BUG` of a failed `render`; the failing batch is written black with opacity `Os` |
| `OrTransportLight`, `OrTransportLightList`, `OrTransportDirectAnswer`, `OrTransportLobe` | `ri/transport/transportServices.h` | the C17 records of the services table (`contracts/integrator-abi-2.1.md` names the table; these are its element types) |
| `STransportCall` | `ri/render/transportServicesImpl.h` | decision #8: the call context every services function receives (`call` of the table): the hider's shading context, the shaded object an `OR_WORK_OPEN_SCOPE` batch opens, the open scopes, the eligible-light list and its token |
| `attachFrameTransport(contexts, n, closureFrame)` | `ri/render/rendererTransport.cpp` | fills the frame view (`OrIntegratorFrame`, incl. decision #7: `ciChannelOffset[16]`, the extra-sample offsets of the `Ci`-fed channels, from `compChannelOrder`/`nonCompChannelOrder`) and hands (table, instance, frame) to every hider |
| `renderDispatch` | `ri/transport/renderDispatch.{h,cpp}` | decision A (kept): `integratorCanRender` and `integratorRender`, in Transport; `hider.h` includes the header |

Standing decisions, as built: **#3** the frame consumer is a static slot of `CShadingContext` (`setFrameClosureConsumer`, `frameClosureConsumer()`), installed by the core for the frame and read by every thread; **#10** the emitter tables a light samples are the shutter-open ones for a static leaf (M2's wording "the tables"), and `CEmitterSet::intersect` places a leaf with its own motion at the ray's time, so `sample()` and `intersect()` agree at every shutter fraction (`LightKind_EvalDirect_Moving`); **#13** `ClosureBatch::Os` is always set, `Ci` and `Oi` only for a consumer whose `wantsOutput()` is true; **#14** `ClosureFrame`'s transport stayed Classic through Phase 2 and `attachFrameTransport` sets it to Direct from Phase 3 on, when the hider renders.

Phase 5 as built (validation.md "Deviations and decisions to confirm", 1 to 7): the zbuffer reads `integratorRenders()` for the direct bucket and not `CRenderer::flags` (a new Hiders to Core reference failed the architecture check), it refuses arbitrary output variables as it does at the base, `D20_RasterEndOnly` strips preprocessor lines before counting braces (`stochastic.cpp` is unbalanced across macros at the starting tree), and the grid thread-identity rows reuse the raytrace checker; see `contracts/tests.md` section 8. Phase 6's twelve notes are `contracts/tests.md` section 8 as well. The sites `kDirectMisProbeSite` (reserved, unused) and `kDirectLayerSite` (a `childKey` site) are in `data-model.md` section 11.
