# Implementation Plan: Light Service

**Branch**: `041-light-service` | **Date**: 2026-12-09 | **Spec**: [spec.md](spec.md) (clarified 2026-12-09)

**Input**:
- `specs/041-light-service/spec.md`;
- the branch at `6bf44991` (base `c37040e2`); the design was checked against **master `737554f0`**, the baseline. The six commits
  master has beyond the branch touch none of this spec's files (research.md, header);
- CLAUDE.md: Spec-kit agent rules; gotchas 22-24, 28, 35, 36, 38, 40, 46, 48, 49, 50;
- `DEVNOTES.md`;
- `DEVNOTES_DETAILS/{DOMAIN_BOUNDARIES,CLOSURES,RENDER_ARCHITECTURE_REFERENCES}.md` (§4, §5.6, §6.2, §6.3, §7.2, §9; D7, D8, D10, D18,
  D19, D22, D28, D30);
- specs 035, 039, 057 (Decision A, `IAreaLightSampler`), 059 and 060;
- RISpec 3.2 (§12, §15.6, Appendix A).

The project rules came from the `## Spec-kit agent rules` section of CLAUDE.md. The worktree copy and the main-checkout copy are
identical (the same last commit, `33fc45d5`, and no local change), so either copy gives the same rules.

## Summary

A Shading-owned **light service** gives a transport-side consumer (spec 042) direct samples, densities, emission samples and visibility
answers. Every field carries its measure.

**Light kinds.** Ten kinds sit behind one versioned C table (`lightAbi.h`, registry rules of `kindRegistry.h`, `checkPluginVersion`):
- seven analytic C++ kinds: `point`, `spot`, `distant`, `rect`, `sphere`, `mesh`, `environment`;
- the **classic adapter**, which runs a `LightSource` shader through the same code `iterateLights` runs, now factored into one shared
  helper, and returns one delta sample per entry the light leaves, bit-identical to what `illuminance` reads;
- the **bound classic area light**, with area measure, the geometry term inside the contribution, and spec 057's sampler;
- the `rsl2` slot, which refuses.

**Installation.** `CHider` owns one `CLightService` per thread and installs it on its context, as it installs the area-light sampler.
The core gives each frame a `LightFrame`: the frame's lights, the world bound, and the seam's C++ lights. That needs no services member
and no `ITracer` member, and `kRendererServicesVersion` stays 2.9.0.

**Draws.** They are pure functions of the numbers passed in. Keyed helpers turn a point's identity into those numbers through new sites
`0xFF30` to `0xFF33` (range `0xFF30` to `0xFF3F`), and a light subpath has a key root of its own.

**Inertness.** Nothing runs without a consumer, so every image, file, key and shader byte is identical. The byte oracle (1038 scenes,
macOS and Linux), the full suite, the sweep and `-L architecture` prove it.

## Technical Context

**Language/Version**:
- C++20 (`-Werror`);
- C17 for `lightAbi.h` (strict, compiled as both, like `bxdfAbi.h`);
- RSL for the test probe shaders;
- CMake >= 3.19;
- Python 3 standard library (`python3 -I`) for the scene generator and the oracle.

**Primary Dependencies**: none new. No LLVM, emitter or `.slo` format change. The `.slo` evidence reuses the existing
`declaresTimeBuiltin`.

**Storage**: N/A; memory only. The oracle records and generated scenes are spec-local files (`specs/041-light-service/oracle/`,
`tools/gen_scenes.py`).

**Testing**:
- CTest, with the new label `light_service` (plus `common`, `shading`, `shading_parity` and `determinism`);
- unit tests with no renderer;
- in-process render tests through a closure-consumer double (`Bxdf` plus `closuremode "closures"`);
- the byte oracle;
- the existing sweep.

See contracts/tests.md.

**Target Platform**: macOS (Apple Silicon, Clang) and Ubuntu 24.04 (GCC 13, `-Werror`). Linux is validated in the last phase over ssh,
in a per-spec tree (research R15).

**Project Type**: renderer library (`libRSLRuntime`, `libRIBRender`) and CLI (`orender`, unchanged).

**Performance Goals**:
- Without a consumer: no measurable change. The service is installed but never called, and `iterateLights`' refactor is
  statement-for-statement.
- With a consumer: a classic light costs one light run per call (the run `illuminance` would make), an analytic sample O(1), and a
  bound sample one 0-D light run.

**Constraints**:
- FR-026 inertness, byte for byte;
- no new allowlist line;
- no services step;
- no shader byte change;
- no RIB route;
- identical answers at any thread count.

**Scale/Scope**: about 12 new source files (`src/libshader/lights/`) and about 15 touched files (see Project Structure); about 70 test
names, about 140 ctest entries after expansion.

## Constitution Check

*GATE: passed before Phase 0 and re-checked after Phase 1 (end of this section).*

- **I Clean code**:
  - one shared light-run helper instead of a copy (R8);
  - one `pdf()` per kind, shared by `sampleDirect` and `pdfDirect` (R4);
  - named constants for the sites, the salt and the tolerance factor.
- **II C++20 / C17**: `lightAbi.h` is strict C17 and names no C++ type. Nothing is platform-specific.
- **III TDD**:
  - every test in contracts/tests.md is written and seen red (in its own `OPENRENDER_041_RED_TESTS` executable when it cannot compile
    yet);
  - the tests are **approved by the maintainer at their phase's TEST-APPROVAL pause** before the first implementation task;
  - tests that are green on arrival (thread identity, state restore) are verified by the mutation runs in contracts/tests.md;
  - the Monte Carlo tolerances come from measured σ (FR-028), and none is widened.
- **IV CLI**: no new CLI surface. The feature has no RIB route (FR-027) and is reached by tests and by spec 042.
- **V Dependencies**: none added.
- **VI Platforms**: macOS and Linux. Linux GCC 13 runs in the last phase.
- **VII Docs**: `DEVNOTES_DETAILS/LIGHT_SERVICE.md` (new), DEVNOTES, the architecture reference, `CLOSURES.md` (C-2), and the site's
  lighting page (FR-029).

**Principle VIII** (research R1):

- [x] **Domains touched.**
  - Shading: `src/libshader/lights/`, `shading.{h,cpp}`, `execute.cpp`, `shaderOpcodes.h`, `rslo.y`, `sloLoader.cpp`, `shader.h`.
  - Hiders: `hider.{h,cpp}` own and install the service.
  - Renderer core: `renderer.{h,cpp}` build the `LightFrame` and keep the frame mark.
  - Infra: the sites in `common/sampling.h`.
  - Not edited: Graphics State, Geometry, Transport, Scene Interface, Texturing, the plug-in families.
- [x] **No forbidden edge.**
  - Shading includes Graphics State only (`CAttributes::lightSources`, already used) and its own headers. It reaches emitters through
    the existing `IAreaLightSampler`, occlusion through the existing `ITracer`, and the world bound through `LightFrame`.
  - Hiders → Shading is allowed.
  - The core → everything is allowed.
  - No domain → core.
- [x] **Interfaces specified.** contracts/light-abi.md (the C table), light-service.md (the service, `LightFrame`, the seam, the
      setters), classic-adapter.md (the two new `CShadingContext` entries and the helpers), visibility.md and sampling-keys.md.
- [x] **No hider-specific special case.** The service is installed by `CHider` for every hider. The light run is the same on every
      hider.
- [x] **Versioning.** The light interface is a new versioned table with its history from day one (Q1: its starting version). No
      existing plug-in interface changes: display, shadeop, dlo, implicit, Bxdf, closure ABI and integrator are untouched.
      `kRendererServicesVersion` is unchanged (2.9.0).
- [x] **Registered violations not extended.** No `CRenderer::` read is added to Hiders (DB-011). The frame's lights come from the core
      through `LightFrame`, not through `photon.cpp`'s `allLights` read. No allowlist line is added.

**Post-design re-check:** unchanged, every item holds. The one new core → Shading edge (`setLightFrame`, `LightFrame`) mirrors
`setClosureFrame` and is the composition root's.

## Design overview (by layer; details in the contracts)

1. **Light interface** ([contracts/light-abi.md](contracts/light-abi.md), R2):
   - the batched C table and the registry;
   - the ten built-ins, each table in its own source file;
   - `rsl2` refuses with the spec 047 diagnostic.
2. **Measures and math** (R3, R4, [contracts/light-service.md](contracts/light-service.md) §Measures):
   - RISpec standard-shader conventions for the delta kinds;
   - radiance for the area kinds;
   - Ureña rectangles, cone-sampled spheres, uniform-sphere environment, disk emission starts;
   - `lightSampling.{h,cpp}` reuses only `orthonormalBasis` and `sampleCosineHemisphere` from `bsdfMath.h`.
3. **The service, the frame and the seam** (R1, R7, R11, R12):
   - `CLightService` per hider thread;
   - `LightFrame` from the core (the lights bound since the previous frame was rendered, the world bound, the seam lights);
   - eligibility exactly as `iterateLights`;
   - uniform selection over the sampleable lights, or the consumer's weights;
   - a C++-only seam provider, null in production.
4. **The classic adapter** ([contracts/classic-adapter.md](contracts/classic-adapter.md), R8):
   - `iterateLights` is split into `beginLightRun`/`runClassicLight`/`endLightRun`, with the same statements;
   - `serviceRunClassicLight` uses the same helpers and restores the state byte for byte;
   - one sample per entry, in execution order;
   - `AMBIENT` decided statically; `CONE` through a new per-entry marker written at every save site;
   - self-shadowing evidence recorded at load (`rslo.y` names, `.slo`'s `declaresTimeBuiltin`).
5. **The bound light and `mesh`** (R9):
   - `serviceSampleBoundLight` beside `iterateBoundAreaLight`, which is untouched;
   - `refreshMovingDefaults` called (FR-019, the #294 difference pinned);
   - emission by the photon pass's convention;
   - `mesh` samples a bound light's emitter set through the unchanged `IAreaLightSampler`.
6. **Visibility** ([contracts/visibility.md](contracts/visibility.md), R10): an exact probe through `libshader::occluded`, or an
   approximate answer flagged `valid = false` against `EXACT`.
7. **Keys** ([contracts/sampling-keys.md](contracts/sampling-keys.md), R5, R6):
   - pure entry points, keyed helpers;
   - `0xFF30` to `0xFF3F`;
   - the subpath root `mix(0x11A5, frame, seed, index)`.

## Phases foreseen

The tasks stage fixes the task lists. There is a pause at every phase boundary, and a TEST-APPROVAL pause before each phase's first
implementation task. No task depends on the merge.

| Phase | Content | Stories / FR | Visible change |
|---|---|---|---|
| 1 | Setup: copy the oracle, record the macOS baseline (and the Linux one) and the sweep's entry list **before any source or test edit**; `tests/lights/` skeleton; `gen_scenes.py`; the harness (consumer double, in-process session) | SC-009 baseline | none |
| 2 | Foundations: `lightAbi.h`/`.hpp`, the registry, the ten tables (`rsl2` refusing, the others stubbed `UNSUPPORTED`), the sites and `lightKeys.h`. Tests: `LightRegistry_*`, `LightService_SamplingSites`, `_SubpathKeys`, `_NoServicesStep` | US8, FR-006, FR-007, FR-013, FR-022 | none |
| 3 | The analytic kinds and their math, direct and emission. Tests: `LightKind_*` (unit), `LightService_Selection_*`, `_Purity` | US1, US4 (analytic), SC-001, SC-002, SC-005 | none |
| 4 | Shading integration: `CLightService`, the setters, `CHider` install, `LightFrame` and the frame mark in the core, the seam; **the `iterateLights` refactor into the shared helpers**. Then the oracle check, `-L shading_parity`, `-L light_globals`, `-L volume`, `-L arealight`, `-L closuremode` | FR-008, FR-023, FR-027, US7 | none (oracle-checked) |
| 5 | The classic adapter: the load-time evidence, the cone marker at every save site, `serviceRunClassicLight`, the classes. Tests: `LightAdapter_*` (34 `Equals` entries), `_StateRestored`, `_Classes` | US2, FR-014 to FR-018, SC-004 | none |
| 6 | The bound light and `mesh`: `serviceSampleBoundLight`, bound emission, the mesh kind. Tests: `LightBound_*`, `LightKind_Mesh_*`, `LightKind_*_AgreesWithShipped` | US3, FR-011, FR-019, FR-020, SC-003 | none |
| 7 | Visibility. Tests: `LightVisibility_*` | US5, FR-021, SC-007 | none |
| 8 | Determinism and boundaries: `LightService_ThreadIdentity_*`, `_FrameLights_MultiFrame`, `_NoRibRoute`; the mutation runs | US6, US7, SC-006 | none |
| 9 | Documents (FR-029), `LightService_DocPaths`; validation: the oracle, the full run, the default determinism set, the sweep (`-j2`), `-L architecture`, Linux GCC 13 `-Werror` (oracle, full run, sweep) | US9, SC-009, SC-010 | none |

## Open questions for the maintainer (each with a recommendation)

- **Q1. The starting version of the light interface.** Recommended: **1.0.0**, the precedent of the Bxdf table ("new in the
  milestone", maintainer 2026-11-23). The alternative is 2.0.0, the hider and integrator precedent, which applies only where a
  pre-versioning "1" existed (R2).
- **Q2. Emission at a caller-named point** for `mesh` and `boundarea` (FR-002). The caller passes the **light-point record**
  (`OrLightPoint`: the nine light-surface globals a sample returned, or a hit's) instead of a bare position, so no intersection
  happens inside the service. Recommended: yes. The rejected alternative is answering `UNSUPPORTED` for those kinds' evaluation at an
  arbitrary point.
  - **Q2b.** The bound light's emission `Le` follows the photon pass: the shader's `Cl` at unit distance, which carries the emitter
    cosine, with the direction uniform on the hemisphere. C-1's `GEOMETRY_IN_CONTRIBUTION` flag is extended to emission. Recommended:
    yes. C-1 was settled for direct samples only.
- **Q3. Selection over the eligible set** (FR-008). Uniform selection is over the eligible lights **that can give a sample**: ambient
  lights, cone-`solar` lights and the `rsl2` slot are listed with their class and never selected. Recommended: yes (R12). Selecting
  them would return no sample and no density.
- **Q4. "Every light of the frame"** (FR-008, emission). The lights bound since the previous frame was rendered (a mark on
  `allLights`), not the whole of `allLights`, which is session-wide. Recommended: yes (R7). The photon pass's own use of all of
  `allLights` is unchanged (A7) and noted as a latent multi-frame quirk, not fixed here.
- **Q5. The sweep.** No new `DeterminismSweep_` entry: `orender` cannot reach a consumer in 041. Thread identity is pinned by the
  in-process `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}` with the `determinism` label, so the default set's count in
  CLAUDE.md grows by 3. The existing sweep (1028) must stay identical. Recommended: yes (R13).
- **Q6. The seam's bypass.** Seam lights are eligible at every reference point, ignoring scope, category and `Illuminate` (R11).
  Recommended: yes, as the documented test route of FR-027.
- **Q7. Factoring `iterateLights` into shared helpers.** The clarification for #294 says `iterateLights` and `iterateBoundAreaLight`
  "are not touched", and FR-014 says they "MUST NOT change in what they compute". There are two options:
  - **(a) Recommended.** Move `iterateLights`' prologue and per-light body into private helpers (`beginLightRun`, `runClassicLight`,
    `endLightRun`) with the same statements in the same order, and have the adapter call the same helpers. The oracle (1038 scenes, both
    platforms) and the lighting suites guard it right after Phase 4. `iterateBoundAreaLight` stays textually untouched.
  - **(b)** Leave `iterateLights` textually untouched and give the adapter its own prologue that repeats the steps (the `Ps`/`Ns`
    copies, the `lightSideN` snapshot, the published counts, `clearLightGlobals`, the `refreshMovingDefaults` call). A
    prologue-parity test, SC-004 and `LightAdapter_StateRestored` then guard against drift.

  `restoreLightRun`, the cone marker and the evidence are the same under both. (a) keeps one copy of the code that SC-004's bit identity
  depends on; (b) keeps the clarification's literal wording.

## For the maintainer's attention (not questions)

- **052's spec, FR-012**, still says "spec 041 will cause one" services step. That contradicts 041's FR-023 and 052's own FR-031 and
  FR-032 (both stay at 2.9.0). It is a wording fix in 052's spec.
- **052's SC-012** requires 052's lights test to give identical results again after 041 lands. That holds only because 041 keeps the
  classic path byte-identical (Phase 4's oracle check is the evidence).
- **The FR-021 list of self-shadowing lights** is a prediction. Phase 5 measures the shipped set from the loader evidence; a difference
  is reported, not absorbed.

## Overlap with spec 052 (shading runtime library, worktree `052-shading-runtime-library`)

052's plan is not written yet (its `plan.md` is the template), so this table comes from 052's clarified spec. "Resolve" means whichever
spec merges second rebases over the other's change.

| File or interface | 041 changes | 052 changes (per its spec) | Risk |
|---|---|---|---|
| `src/libshader/shading/shading.h` / `shading.cpp` | `setLightService`/`setLightFrame`, the light-run helpers, two service entries, the `iterateLights` refactor | per-session scoping of `setDefaultServices`/`s_defaultServices` (052 FR-026) | **high**: the same class; text conflicts likely, semantics independent |
| `src/libshader/shading/rslo.y` | the `.rslo` visibility evidence in the function resolution | a buffer entry point in the loader (052 FR-016) | medium: different rules, the same file |
| `src/libshader/shading/sloLoader.cpp` | copy `declaresTimeBuiltin` into `lightVisibilityEvidence` | a buffer entry point (052 FR-016) | medium |
| `src/libshader/shading/shader.h` | `CShader::lightVisibilityEvidence` | not named | low |
| `src/libshader/shading/CMakeLists.txt` | `../lights/*.cpp` sources | possibly loader sources; 052 itself names the shared CMake | medium (text) |
| `src/libshader/CMakeLists.txt` | none | `add_subdirectory` for `libRSLShade` | none |
| `tests/CMakeLists.txt` | `add_subdirectory(lights)` | its own test directory | low (text) |
| `CMake/openRenderPublicHeaders.cmake` | **none**: `lightAbi.h` is not installed until spec 051, like `bxdfAbi.h` | `RSLShade.h`/`.hpp` | none |
| `tests/link/CMakeLists.txt` (`Link_*`) | none | `Link_InfoRuntimeNotCoLinked` owner list, a new co-link test | none |
| `tests/architecture/domain-map.txt`, `allowlist.txt` | none (`src/libshader/` already maps to Shading) | 052 FR-002 says one domain-map line; the existing prefix covers it | none |
| `CRendererServices`, `kRendererServicesVersion` | none (2.9.0) | none (2.9.0) | none; no shared history row |
| `ITracer`, `IAreaLightSampler`, `CHider` | `CHider` gains the service member | none | none |
| `src/common/sampling.h` | sites `0xFF30` to `0xFF33`, reserved to `0xFF3F` | none | none |
| CLAUDE.md (gotchas, Recent Changes, Active Technologies, test commands) | a gotcha, a Recent Changes line, the `light_service` test command, the default determinism count | a gotcha, library names, Recent Changes | medium: gotcha **numbering** (both would take 54); the second to merge renumbers |
| `DEVNOTES.md` status table, `NEWS.md`, `ChangeLog.md` | rows and lines | rows and lines | low (text) |
| `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` | a history line under the spec list ("041: no entry touched") | DB-023/DB-024 notes | low (text) |
| Light behaviour (052 SC-012) | classic path byte-identical | the facade's light test depends on it | covered by 041's oracle |

## Proposed CLAUDE.md edits (for implement; CLAUDE.md is not edited at plan)

1. **A new gotcha (next free number).** Suggested text: "The light service: one per hider thread, inert without a consumer;
   the classic adapter shares `iterateLights`' helpers and restores the state; `cone` and `lightVisibilityEvidence`; measures (C-1);
   the sites `0xFF30` to `0xFF3F`; the seam is a test hook; #294 is pinned by `LightBound_MovingDefault294`".
2. **Testing.** A `ctest --test-dir build -L light_service -j4` line. The default determinism count "(169)" grows by the three
   `LightService_ThreadIdentity_*` (Q5).
3. **Recent Changes and Active Technologies.** One line each for 041.
4. **Gotcha 48, "Spec 059" item `Ol` is per light.** The save sites now also write `cone` (one sentence).
5. **Repository layout.** `src/libshader/lights/` added under `libshader/`.

## Risks and mitigations

1. **The `iterateLights` refactor changes a byte.**
   - Mitigation: a statement-for-statement move; the oracle, `shading_parity`, `light_globals`, `volume`, `arealight` and
     `closuremode` run right after Phase 4; the oracle baseline is recorded before any edit.
2. **The state restore misses a field** (the lighting cache, `lightSideN`, the counts, the tags).
   - Mitigation: `LightAdapter_StateRestored` compares every field of the scope, plus the mutation run.
3. **The `cone` marker is left unwritten at a save site** (`ralloc` does not zero memory).
   - Mitigation: the save sites are listed in classic-adapter.md, and a test drives `cone` through each family: interpreter, JIT,
     ambient and photon.
4. **SC-004's comparison is not independent** (both sides read the same entries).
   - Mitigation: the reference is a separate render that calls the public `iterateLights` and reads entries with the test's own
     reader of the documented layout.
5. **GCC 13 `-Werror`.**
   - Mitigation: no `std::sort` on tiny arrays, unsigned flag comparisons, and the Linux build in Phase 9.
6. **052 merges first and moves `shading.h`.**
   - Mitigation: the overlap table above. 041's edits are additive members and two private helpers, so they rebase mechanically.

## Project Structure

### Documentation (this feature)

```text
specs/041-light-service/
├── spec.md
├── plan.md              # this file
├── research.md          # R1-R16
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── light-abi.md         # the C table, registry, built-ins, version history
│   ├── light-service.md     # the service API, measures, eligibility, LightFrame, the seam
│   ├── classic-adapter.md   # the shared helpers, the classic and bound entries, the cone marker, the evidence, #294
│   ├── visibility.md
│   ├── sampling-keys.md
│   └── tests.md
├── checklists/requirements.md
├── tools/               # (implement) gen_scenes.py, oracle.py (copy of 058's), sync_linux.sh
└── oracle/              # (implement) base-macos.json, base-linux.json, commits, sweep-list-base.txt, excluded-scenes.txt
```

### Source Code (repository root)

```text
src/libshader/lights/                 # NEW, compiled into libRSLRuntime (listed in src/libshader/shading/CMakeLists.txt)
├── lightAbi.h, lightAbi.hpp          # the C table (strict C17) and the C++ header, OR_REGISTER_LIGHT
├── lightRegistry.{h,cpp}             # registerLightKind, findLightKind, registerBuiltinLights
├── lightSampling.{h,cpp}             # rectangle, sphere-cone, sphere, disk, hemisphere sampling (reuses bsdfMath.h basis helpers only)
├── lightService.{h,cpp}              # CLightService: eligibility, selection, direct, emission, visibility
├── lightFrame.h                      # LightFrame
├── lightKeys.h                       # the keyed helpers (pure)
├── lightSeam.{h,cpp}                 # the test seam (not installed)
├── analyticLights.cpp                # point, spot, distant, rect, sphere, environment tables
├── meshLight.cpp                     # mesh table (IAreaLightSampler)
└── classicLight.cpp                  # classic, boundarea, rsl2 tables
src/libshader/shading/shading.{h,cpp} # setters; beginLightRun/runClassicLight/endLightRun/restoreLightRun; serviceRunClassicLight, serviceSampleBoundLight
src/libshader/shading/execute.cpp, shaderOpcodes.h   # saveLighting and the solar sites write `cone`; solarCone set at the begin sites
src/libshader/shading/rslo.y, sloLoader.cpp, shader.h  # CShader::lightVisibilityEvidence
src/libshader/shading/CMakeLists.txt  # the lights sources
src/common/sampling.h                 # kLightSelectSite ... kLightSubpathSite and the list
src/ri/hiders/hider.{h,cpp}           # CLightService member, setLightService in the constructor
src/ri/render/renderer.{h,cpp}        # frameLightsMark (set in endFrame on every path), LightFrame build/set/clear in renderFrame, the seam provider query
tests/lights/                         # NEW: CMakeLists.txt, lightHarness.{h,cpp}, test_*.cpp, shaders/, scenes/
tests/CMakeLists.txt                  # add_subdirectory(lights), OPENRENDER_041_RED_TESTS
DEVNOTES_DETAILS/LIGHT_SERVICE.md     # NEW guide (FR-029); DEVNOTES.md, RENDER_ARCHITECTURE_REFERENCES.md §4.3/§13, CLOSURES.md (C-2),
                                      # DOMAIN_BOUNDARIES.md (a history line), the site's lighting page, NEWS.md
```

**Structure Decision**: one new Shading directory, `src/libshader/lights/`, beside `closures/`. It needs no new library, target or
installed header. Edits elsewhere are additive: members and setters, one refactor with the same statements, and one field per save
site.

## Complexity Tracking

No constitution violation to justify. The one structural change, splitting `iterateLights` into shared helpers, replaces a copy that
would otherwise be needed, and the oracle guards it.
