# Implementation Plan: Shading Runtime Library

**Branch**: `052-shading-runtime-library` | **Date**: 2026-12-09 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/052-shading-runtime-library/spec.md` (clarified 2026-12-09)

**Baseline**: master `737554f0`. The branch is at `978d8560`, 6 commits behind. The maintainer merges master before implement Phase 0. Two master changes matter here:
- the #122 fix in Texturing's point-cloud lookup, which the library does not compile (it offers no 3D textures);
- the #226 archcheck change, which finds targets through `CMakeFiles/TargetDirectories.txt`, so new object targets are read automatically.

**Status**: the plan stage is complete. O-1 to O-12 are open for the maintainer (below). **O-2 blocks Phase 1**: E3 is an Infra change, and the clarify ruling allowed only a Shading change.

## Summary

The plan makes the shading engine usable outside the renderer through a public, versioned facade:
- `libRSLShade`, a shared library in `src/libshader/shade/` (Shading);
- `RSLShade.h`, a strict C17 API (API 1.0.0, prefix `orRsls`);
- `RSLShade.hpp`, a header-only C++20 wrapper (`openrender::rsls`).

An editor compiles with `libRSLCompile` and loads the bytes from memory. It binds instances with typed parameters, supplies a batch (a grid or a point set), and reads back `Ci`/`Oi`, the displaced `P`/`N`, or a light's `L`/`Cl`/`Ol`. The editor answers attributes, options, renderer information, coordinate systems and textures through a small host table. The library implements the internal `CRendererServices` itself, in one adapter.

Technical approach (research.md R1 to R22):

- **A facade, not a rewrite.** Binding is spec 033's `ShadingSystem::bind`, with one layer per group. Evaluation is `CShadingContext::shade(ShaderGlobals, IPointSource)`, called as a hider calls it. Lights run through the engine's own `iterateLights`. A light shader alone runs through an embedded `.rslo` probe surface (R14, O-5).
- **Graphics State and Texturing compiled privately** into the library, with hidden visibility.
  - The export list holds only `orRsls*` (macOS `exports.txt`, Linux version script plus `--exclude-libs`), the spec 043 mechanism.
  - `libRSLRuntime` leaves no State or Texturing symbol undefined (R1, `nm -u`), so it binds to neither copy, and the library's copies are invisible to the renderer.
  - The private copies use the include paths of the existing test-only targets, so archcheck sees no new edge (R4, R5, R17).
- **Every load is a buffer load** (R8).
  - `.rslo` goes through `fmemopen` in a new `parseShaderBuffer` beside `parseShader`.
  - `.slo` is parsed once from memory into **a JITDylib of its own** per load, freed on release; the JIT's name-keyed caches are never touched.
  - The description is adopted into a `ShadingSystem` per loaded shader. A reused name therefore always runs the new bytes, and the renderer's name cache (GitHub #167) is not involved.
- **Threading B.**
  - One small Shading change: a thread-scoped services override that `defaultServices()` and `newState()` consult first, mirroring 043's thread diagnostic sink (R6, E1).
  - Two locks close the two unsynchronised process-wide resources that two sessions, or a session and the renderer's texture synthesis, would share: a process-wide `.rslo` parse lock (E2), and an Infra arena lock with a reference-counted `globalArena.init()` (E3, O-2).
- **Textures, option C.** The session's own `CTextureSystem` reads files the host resolves and images the host supplies in memory. The memory route reuses the pyramid builder that decoded PNG and EXR files already use, so the filtered result is the engine's (R5, T1, O-3).
- **Library behaviour.** Failure is a value (R15). Diagnostics are records delivered through the thread sink (R6). The library reads no environment variable (R16, O-6).
- **Inertness** (R19). Every engine change is proved image-neutral by the 1038-scene byte oracle, the sweep and the byte guards on macOS and Linux, before the library exists and again at the close.

## Technical Context

**Language/Version**: C++20 and C17 (`RSLShade.h` is strict C17), CMake ≥ 3.19, `-Werror`

**Primary Dependencies**: none new.
- `libRSLRuntime`, `libRIBCommon`, `libRIBShadeop`.
- libtiff, libpng, zlib and, when present, OpenEXR, linked privately for the private Texturing copy. The renderer already depends on all of them.
- LLVM only through `libRSLRuntime`. The per-load JITDylib needs `ExecutionSession::removeJITDylib` (LLVM ≥ 13; the floor is 15).
- POSIX `fmemopen`.

**Storage**: N/A (memory only).
- The oracle baselines and the validation records are files under the spec directory.
- The light probe is a build-time `.rslo` embedded as bytes.

**Testing**: CTest.
- New labels: `rslshade` (everyday) and `rslshade-package` (opt-in).
- Labels gaining tests: `link`, `architecture`, `common`, `texture_only`, `shading_contract`, `libshader`, `shading_system`.
- The byte oracle (`tools/oracle.py`, copied from spec 054).

**Target Platform**: macOS (deployment target 13.3, Apple Silicon) and Linux (Ubuntu 24.04, GCC 13, LLVM 18, `-Werror`)

**Project Type**: library (a public facade over an internal engine)

**Performance Goals**:
- An evaluation costs the engine's `shade()` plus copying the batch in and the outputs out (no extra pass).
- No renderer regression: E1 adds one `thread_local` load per services lookup, and E2 and E3 add uncontended locks on load, bind and texture synthesis.

**Constraints**:
- The facade's output is bit-identical to the engine's (SC-002).
- No renderer image, file, hash, key or shader byte changes (FR-031).
- No allowlist line and no metric rise (FR-002).
- No `kRendererServicesVersion` step: it stays 2.9.0 (FR-032).
- No git in tests or the build.
- `maxGridSize`: default 256 (the renderer's `DEFAULT_MAX_GRIDSIZE`), range 128 to 100000 (the renderer's `gridsize` range). An oversized batch is refused, never chunked (R10).
- Evaluation slots per session: 1 to 256, default 8 (R9).

**Scale/Scope**:
- about 2,500 to 3,500 lines of library code (api, adapter, wrapper);
- about 40 new tests;
- 8 small engine changes in about 10 existing files;
- about 15 build, package and documentation files.

**Unknowns resolved in research.md**: every placeholder. Three figures need a build and are assigned to Phase 0: the Linux `nm` list, the memory per state and the SC-007 bound.

## Constitution Check

*GATE: passed before Phase 0 research; re-checked after Phase 1 design (below).*

**I. Clean code**: pass.
- The library is new code in small files: `api/session.cpp`, `api/load.cpp`, `api/instance.cpp`, `api/scene.cpp`, `api/evaluate.cpp`, `api/diagnostics.cpp`, `adapter/shadeServices.cpp`, `adapter/textureHost.cpp`, `adapter/batchSource.cpp`.
- The engine edits are each a few lines beside existing functions.

**II. Language standards**: pass. The header is C17 and everything else C++20, with `-Werror` on both platforms and both JIT settings.

**III. TDD**: pass, enforced in tasks.
- Every test in contracts/checks-and-tests.md is written first and seen red.
- The oracle baseline is captured before any engine change.

**IV. CLI**: no new tool, by the maintainer's ruling at clarify (FR-036). The library adds no function that `oshader` (compile) and `orender` (render, and run shaders in scenes) cannot reach. Complexity Tracking records this as a ruling, not a violation.

**V. Minimal dependencies**: pass. None is added. The image libraries the renderer already uses become private dependencies of the new library.

**VI. Platforms**: pass. macOS and Linux are both validated. The symbol mechanisms differ per platform, and both are tested.

**VII. Documentation**: pass.
- New: the guide `DEVNOTES_DETAILS/SHADING_LIBRARY.md` and the Hugo page `docs/site/content/manual/reference/shading-library.md`.
- Updated: `DEVNOTES.md`, `DOMAIN_BOUNDARIES.md`, `NEWS.md`, `ChangeLog.md`, `INSTALL.md`, `INSTALL_ARTIFACTS.md`.
- A `claude-md-draft.md` (FR-030).

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] **Domains touched.**
  - **Shading**: `src/libshader/shade/` (new), and `src/libshader/shading/` for E1, E2 and E4 to E8.
  - **Graphics State** and **Texturing**: their sources are compiled into the library unchanged, and T1 adds one defaulted virtual and one function to Texturing.
  - **Infra**: `src/common/memory.{h,cpp}` (E3, O-2).
  - **Consumer**: `tests/`.
  - Not touched: the renderer core, Hiders, Geometry, the Scene Interface, Transport and Display Outputs.
- [x] **No new cross-domain dependency.**
  - The library's sources are Shading. They include Graphics State, Texturing, Shader DSO Operands and Infra headers, which `Shading -> GraphicsState Texturing ShaderDSO` allows.
  - The private copies keep their own classes (archcheck classifies per source file), and their includes are Infra only.
  - No renderer-core file is included or linked, and `libRSLInfo` is never linked (gotcha 42).
  - OpenImageIO stays in `libRIBImageIO` alone: the private copy is compiled without `HAVE_OIIO`.
- [x] **Interface changes specified**:
  - the public C API (contracts/c-api.md) and the wrapper (contracts/cpp-wrapper.md);
  - the engine changes E1 to E8 and T1 (contracts/engine-changes.md);
  - the targets and package (contracts/targets-and-package.md).
- [x] **No hider-specific special case.** No hider is touched. A preview batch is `RayType::Camera` with batch origin camera visibility (spec 058's rule).
- [x] **Plug-in interfaces.** No shadeop, procedural or display interface changes. The new API is versioned in the spec 037 convention from 1.0.0 (FR-006).
- [x] **Registered violations: none extended.**
  - DB-023 gets a note: a second Shading target compiles State and Texturing sources privately, with no new edge. Its direction, per-domain OBJECT targets, is unchanged.
  - DB-024 is unchanged: the consumer uses the public headers only.
  - No line is added to `allowlist.txt` or `domain-map.txt` (`src/libshader/` is already Shading).

**Is a constitution change needed? No.**
- `libRSLShade` is a **Shading** library: D30 part 2 says "the public compiler/runtime libraries live in Shading, no amendment".
- It is not a utility library, because it wraps no third-party capability for several domains, so the ImageIO-style "utility library" class does not apply.
- Its dependencies on Graphics State and Texturing are allowed rows of the table.
- Compiling another domain's sources privately is a packaging choice. It is recorded under DB-023 and is not a dependency edge.

**Post-design re-check**: pass.
- The design adds no edge outside the table.
- E3 is an additive Infra API, following the precedent of 043's thread sink. It needs the maintainer's approval (O-2), because the clarify ruling named only "a small Shading change".
- T1 is an additive Texturing interface with a default body.

## Project Structure

### Documentation (this feature)

```text
specs/052-shading-runtime-library/
├── spec.md
├── plan.md                    # this file
├── research.md                # R1-R22
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── c-api.md               # RSLShade.h (API 1.0.0)
│   ├── cpp-wrapper.md         # RSLShade.hpp
│   ├── engine-changes.md      # E1-E8, T1: the changes to existing code and their proofs
│   ├── targets-and-package.md # targets, symbols, install, package
│   └── checks-and-tests.md    # every new and changed test
├── checklists/requirements.md
├── tools/                     # Phase 0: oracle.py (copied from spec 054), sync_linux.sh (from 043)
├── oracle/                    # Phase 0: baseline records
└── tasks.md                   # next stage (/speckit-tasks)
```

### Source code: new files

```text
src/libshader/shade/
├── CMakeLists.txt
├── public/
│   ├── RSLShade.h                 # C API (installed)
│   ├── RSLShade.hpp               # C++ wrapper (installed)
│   └── matrix-mirror.txt          # OrRslsMatrixAnswer <-> MatrixAnswer map (Shade_MatrixMirror)
├── api/                           # session, load, instance, scene, evaluate, result, diagnostics, version, slots
├── adapter/
│   ├── shadeServices.{h,cpp}      # CShadeServices : CRendererServices (R7), the only implementer in the library
│   ├── textureHost.{h,cpp}        # the CTextureFileResolver over the host table (R5)
│   └── batchSource.{h,cpp}        # the IPointSource over an OrRslsBatch
├── probe/rsls_lightprobe.sl       # the internal light probe (R14), compiled at build time and embedded
├── exports.txt                    # macOS: _orRsls*
└── exports.map                    # Linux: { global: orRsls*; local: *; };
tests/rslshade/                    # the tests, oracle/, shaders/ (probe shaders), bad/ (corpus), consumer/
DEVNOTES_DETAILS/SHADING_LIBRARY.md
docs/site/content/manual/reference/shading-library.md
```

The staging include directory (copies of `ri_config.h`, `ray.h` and `map.h`, R4) is generated at configure time in the build tree, as `tests/unit/state` does.

### Existing files and APIs 052 modifies (the explicit list)

**Shading (`src/libshader/shading/`)**

| File | Change |
|---|---|
| `shading.h`, `shading.cpp` | E1: `installThreadServices`; `defaultServices()` consults the thread override; `newState()` reads `defaultServices()` |
| `rslo.y` | E2: the process-wide parse lock. E6: `parseShaderBuffer` and the shared `FILE *` body (`parseShader` behaves as before) |
| `llvmJit.h`, `llvmJit.cpp` | E4: `compileShaderFromBuffer`, `releaseModule`, a JITDylib per load. E5: two reads under `compileMutex_` |
| `sloLoader.h`, `sloLoader.cpp` | E7: `parseSloShaderBuffer` |
| `shadingSystem.h`, `shadingSystem.cpp` | E8: `adopt`. E3: the arena lock around step 7 |
| `src/libshader/CMakeLists.txt` | `add_subdirectory(shade)` |

**Infra (`src/common/`)**

| File | Change |
|---|---|
| `memory.h`, `memory.cpp` | E3: `globalArenaMutex()`; `CArena::init`/`tini` become reference counted (O-2) |

**Texturing (`src/ri/texture/`)**

| File | Change |
|---|---|
| `textureResolver.h` | T1: `provideImage`, with a default body |
| `texture.cpp` | T1: `provideImage` is asked before `textureLocate`; new `buildSynthesizedPyramidFromMemory`. E3: `synthesisMutex()` returns `globalArenaMutex()` |

**Build, package, install**

| File | Change |
|---|---|
| `CMake/openRenderPublicHeaders.cmake` | `RSLShade.h`, `RSLShade.hpp` appended |
| `CMake/openRenderConfig.cmake.in` | the component comment names `openRender::RSLShade` |
| `INSTALL_ARTIFACTS.md`, `INSTALL.md` | rows, the header section, the directory tree |
| `tests/CMakeLists.txt` | `add_subdirectory(rslshade)` |

**Tests and checks (existing files)**

| File | Change |
|---|---|
| `tests/unit/common/CMakeLists.txt` | `Common_StateOwnership` images gain `libRSLShade_internal`; new `Common_ArenaRefcount`, `Common_ArenaLockOrder` |
| `tests/link/CMakeLists.txt`, `check_info_runtime_not_colinked.cmake` | `Link_ShadeCompileRuntime`, `Link_ShadeRendererCoLink`; the `libRSLShade` + `libRSLInfo` mutation (O-1) |
| `tests/shading_contract/CMakeLists.txt` | `ShadingServices_ThreadScope` |
| `src/libshader/tests/CMakeLists.txt` | `Loader_*`, `Jit_*` |
| the directory that registers `ShadingSystem_*` | `ShadingSystem_Adopt` |
| `tests/unit/texture_only/CMakeLists.txt` | `TextureSystem_ProvidedImage` |

**Documentation**

- New: `DEVNOTES_DETAILS/SHADING_LIBRARY.md` and the site page.
- Updated:
  - `DEVNOTES.md` (status row);
  - `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (the DB-023 note);
  - `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` (a pointer: compile, then run);
  - `NEWS.md`, `ChangeLog.md`, `INSTALL.md`, `INSTALL_ARTIFACTS.md`.
- `claude-md-draft.md` at the end of implement.

**APIs that change (summary)**

- **New public**: the `orRsls*` C API and the `openrender::rsls` wrapper.
- **New internal**:
  - `CShadingContext::installThreadServices`;
  - `parseShaderBuffer`, `parseSloShaderBuffer`;
  - `CLLVMJitEngine::compileShaderFromBuffer` and `releaseModule`;
  - `ShadingSystem::adopt`;
  - `globalArenaMutex()`;
  - `CTextureFileResolver::provideImage` and `buildSynthesizedPyramidFromMemory`.
- **Changed behaviour**:
  - `CArena::init`/`tini` become reference counted (O-2);
  - `lookupInitEntry` and `getCachedMetadata` take the JIT lock;
  - `parseShader`, `ShadingSystem::bind` step 7 and texture synthesis take the arena lock (E2, E3).
- **Exported CMake target**: `openRender::RSLShade` (new).
- **Unchanged**: `CRendererServices` and `kRendererServicesVersion` (2.9.0), `ITracer`, `ShaderGlobals`, the object formats, `RSLShading.h` and every plug-in ABI.

**Structure Decision**:
- The library lives in `src/libshader/shade/` (Shading). The installed headers are in `public/`, and the adapter, the library's only `CRendererServices` implementer, is in `adapter/`.
- The tests go in a new `tests/rslshade/`.
- There is no new domain and no `domain-map.txt` change.

## Implementation phases (for /speckit-tasks)

Each phase ends with `ctest -L architecture` and a report. The maintainer commits between phases. No task depends on the merge.

0. **Baseline and measure.** This runs on the branch after the maintainer's sync with `737554f0`.
   - Build cleanly on macOS and on the Linux per-spec tree.
   - Copy `oracle.py` (spec 054) and `sync_linux.sh` (043).
   - Capture the byte-oracle baseline (1038 scenes) on both platforms, and the everyday failing set of master.
   - Measure, and record in `validation.md`:
     - `nm -u` of `libRSLRuntime` on both platforms (R1);
     - the State closure of the private objects (R4), from a scratch link of the first facade test;
     - the lock order of the renderer's `getMatrix` (no lock taken; contracts/engine-changes.md);
     - a grep of the facade-reachable engine paths for `exit(`, `abort(` and stdio (R15);
     - the memory per state at `maxGridSize` 256, 4096 and 65536 (R10).
   - Report any surprise before Phase 1.
1. **Engine changes, image-neutral.**
   - E1 to E8 and T1, each with its test written first (contracts/checks-and-tests.md, first table).
   - Then the byte oracle, the byte guards and the sweep on macOS, and the same on Linux through the coordinator.
   - A difference stops the phase. It is a defect of the change, never a reason to re-capture.
2. **Library skeleton and symbols.**
   - The targets and the private object libraries (staging includes, filtered paths), the export list and the version script.
   - `RSLShade.h`/`.hpp` with the version, the capabilities, sessions, the thread sink and the diagnostics.
   - Tests: `Shade_SymbolTable`, `Shade_ApiVersion`, `Shade_ApiStructSize`, `Shade_Capabilities`, `Shade_HeaderStrictC17`, `Shade_CxxWrapper`, the extended `Common_StateOwnership`, `Shade_NoExitGrep`, `Shade_NoEnvironment`, `Shade_NoGit`.
   - Validated on Linux before Phase 3, because the symbol mechanisms differ.
3. **Load, bind, evaluate (US1).**
   - Format detection, the stamp check, buffer loads in both formats (E6, E7), `adopt` (E8), parameters, instances, the batch source, and evaluation of surface and displacement shaders.
   - The oracle harness.
   - Tests: `Shade_EngineParity` (surface and displacement), `Shade_CompileAndRun`, `Shade_ParameterRerun`, `Shade_EditLoop`, `Shade_Displacement`, `Shade_CompileErrorNoLoad`, `Shade_ParametersEqualCompiler`, and `Shade_EditLoopMemory`, whose SC-007 figure is measured here and given to the maintainer (O-7).
   - `Link_ShadeCompileRuntime`, registered once its program calls both APIs.
4. **Host services and textures (US2).**
   - The adapter's host members, matrices with motion keys, and the texture host (file and memory).
   - Tests: `Shade_Services_*`, `Shade_TypeMismatch`, `Shade_MatrixMirror`, `Shade_GlobalsMirror`, `Shade_Texture*`, `Shade_NoTracer`.
5. **Lights and scenes (US4).**
   - Light instances with transforms, the scene, and the embedded probe (O-5).
   - Tests: `Shade_Lights`, `Shade_NoLights`, `Shade_LightAlone`, and `Shade_EngineParity` extended to lights.
6. **Library behaviour (US5).**
   - The bad-input corpus, the slots and concurrency, the lifetimes, determinism.
   - Tests: `Shade_BadInputs`, `Shade_Sessions`, `Shade_Concurrency`, `Shade_Lifetimes`, `Shade_Determinism`, `Shade_RttiBoundary`.
7. **Package and co-link (US3).**
   - The install rules, the header list, `INSTALL_ARTIFACTS.md`.
   - Tests: `Shade_PackageConsumer` (and the FHS form, opt-in, once), `Link_ShadeRendererCoLink`, the `Link_InfoRuntimeNotCoLinked` mutation.
8. **Documentation and validation.**
   - The guide, the site page, `Shade_DocPaths`, DEVNOTES, DOMAIN_BOUNDARIES, NEWS, ChangeLog, INSTALL.
   - The no-JIT check on macOS and Linux.
   - The everyday run, the sweep and the oracle on macOS; Linux through the coordinator.
   - `validation.md` and `claude-md-draft.md`.

## Open items for the maintainer (always ask, never guess)

| ID | Question | Recommendation | Depends |
|---|---|---|---|
| O-1 | FR-003 and SC-008 say `Link_InfoRuntimeNotCoLinked` keeps passing "with the new library in its owner list". The owners are the two images that **define** the `rslo*` parser globals. `libRSLShade` has `libRSLRuntime` in its NEEDED closure, so as an owner it would fail the check on itself. | Make the library a **checked image** rather than an owner (pass 2 already scans every image's closure). Add a mutation: a scratch program linking `libRSLShade` and `libRSLInfo` must be caught. Reword FR-003 and SC-008 to "checked by it, with that mutation". | R18 |
| O-2 | The clarify ruling allowed "a small, image-neutral change in Shading", but two sessions (or a session beside the renderer's texture synthesis) also need an **Infra** change. `globalArena` is one unsynchronised arena used by the `.rslo` parser, by `ShadingSystem::bind` step 7 and by texture synthesis; with a second copy of `texture.cpp`, two different mutexes would guard it. `RiBegin`/`RiEnd` also call `init`/`tini` unconditionally. | Approve E3: `globalArenaMutex()` in `libRIBCommon` (one definer, gotcha 22), taken by those three users, plus a reference-counted `CArena::init`/`tini`. It is additive (the 043 precedent of `installThreadDiagnosticSink`) and image-neutral (the oracle proves it). The alternative is to serialise every library call, evaluations included, under one library lock. That breaks threading B and still races with the renderer's synthesis in a mixed process. | R6, engine-changes E3 |
| O-3 | The shape of the memory texture route. The spec says "raw tiles"; the engine's pyramid builder takes a whole level-0 image and builds the mip levels itself. | `describeImage` + `readImage`: the host fills the whole level 0 into a library buffer (a host that holds tiles copies them). The engine builds the mips and the wrap, so the result equals a decoded PNG of the same pixels bit for bit. Environment and shadow maps from memory are `UNSUPPORTED` in 1.0 (files only). A texture name is read once per session. A tiled, mipmapped host source is a later MINOR step. | R5, T1 |
| O-4 | FR-011 lists "an optional ray service" among the members the first version may offer. A host tracer needs a public form of `ITracer`'s bundles: rays, hits, and the shading of hits. | **Reserve it** in 1.0 (`OR_RSLS_FEATURE_RAYS`; `reservedRays[4]` must be NULL). `trace()` and the related calls are misses, with the engine's one warning delivered as a record, as with no tracer. A host ray table becomes a MINOR step. | R7 |
| O-5 | FR-020 asks for the `L`, `Cl` and `Ol` of a light shader alone. The engine's only way to run one light at a set of points is `iterateLights`, inside a surface's `illuminance`. Spec 041 plans new entry points beside it. | An **embedded probe surface**, run over a one-light scene. It is `probe/rsls_lightprobe.sl`, compiled to `.rslo` at build time, stored as bytes, and never placed under `shaders/` or `tests/shaders/probes/`. The light stays on the engine's own path, with no Shading change and no overlap with 041. When 041 lands, its entry point can replace the probe inside the adapter, with no API change. | R14 |
| O-6 | Two engine-level environment switches remain on the facade's path: `ORENDER_INSTR_LEVEL`/`ORENDER_INSTR_OUTPUT` (`logging.hpp`, read on the first `log_*` call; it writes to stderr only when set) and `OPENRENDER_DUMP_JIT_IR` (the LLJIT constructor). FR-024 says the library reads no environment variable. | The library's own code reads none, and its new engine entries report through `error()` records. The facade does reach `ShadingSystem::bind`'s step-3 `log_info` (`shadingSystem.cpp:111`) on every bind, so the first bind in a process runs `orender_log_init()`'s `getenv`. These engine switches are documented as **process-level developer switches of the engine**: the engine reads them, they print only when set, and `Shade_NoEnvironment` checks the library's own sources plus a run with the variables unset. Converting every Shading `log_*` site would change the renderer's opt-in instrumentation, which is outside 052. | R16 |
| O-7 | SC-007's memory bound is to be "fixed at plan from a measurement", but it cannot be measured before the library exists. | Use 043's rule: resident growth between iteration 100 and 1,000 stays under 4 MB, or under twice the figure `Shade_EditLoopMemory` measures in Phase 3 if that is larger, per platform (`RSLS_REPEAT_GROWTH_KB`), and is never raised afterwards. A load-only variant (pre-compiled bytes) shows the library's own growth apart from the compiler's. `.slo` modules are freed on release (E4), so the bound holds for both formats. | R21 |
| O-8 | The names: `libRSLShade`, `RSLShade.h`/`.hpp`, `orRsls`/`OrRsls`/`OR_RSLS_`, `openrender::rsls`, `src/libshader/shade/`, `tests/rslshade/`, labels `rslshade`/`rslshade-package`, and the guide `SHADING_LIBRARY.md`. | Confirm. | R2 |
| O-9 | The batch and slot limits. `maxGridSize`: default 256, range 128 to 100000; an oversized batch is refused, never chunked. `maxConcurrentEvaluations`: default 8, range 1 to 256; a caller beyond the slots waits. | Confirm. Phase 0 records the memory per state at 256, 4096 and 65536. | R9, R10 |
| O-10 | The engine's warn-once flags are process-wide, so a "once" warning (no tracer, an unavailable service kind) reaches only the first session of a process. | Accept and document it. The tests compare results across sessions, not warning counts. Making the flags per session touches about 20 engine sites and the renderer's output. | R6 |
| O-11 | FR-034's process with both the renderer and the library. The renderer's Scene-Interface-side uses of `globalArena` (RIB parsing) stay unlocked, because E3 covers only the Shading and Texturing users. | Version 1.0 guarantees a **serial** mix: library calls never run while a `RiBegin`..`RiEnd` session is active on another thread. Library sessions remain concurrent among themselves. `Link_ShadeRendererCoLink` tests the serial mix. Locking every RIB-side arena use is left to a later spec. | R18 |
| O-12 | The FHS layout of the consumer needs a second scratch tree (043: about 1.2 GB). | Make it **opt-in** (`rslshade-package`) and run it once per validation, as 043's O-13 did. | R3 |

## RISpec 3.2 conformance

RISpec 3.2 defines the Shading Language and the RenderMan Interface. It does not define a shading library, its API, its threading, its packaging or the object formats.

| Decision | RISpec 3.2 | Verdict |
|---|---|---|
| Shaders run with the engine's semantics, unchanged: no builtin, global or meaning is added (FR-021) | chapters 11 to 15 | conforms (the same engine) |
| Coordinate systems: `current` is camera space; `world`, `object`, `shader` and named systems come from the transforms the host gives; `from` maps into the current space | 4.1.3, 15.4 (`transform`, the named spaces) | conforms (the engine's convention, unchanged) |
| The host answers `attribute()`, `option()` and `rendererinfo()` by name | 15.8 | conforms. The names are the host's, as a renderer's names beyond the standard set are implementation-specific |
| `surface()`, `displacement()` and `lightsource()` pass messages within the bound instances; `atmosphere()`, `incident()` and `opposite()` answer not found, because 1.0 has no such shaders | 15.8 | conforms: a missing value returns 0 and leaves the destination unchanged |
| `illuminance` runs the scene's lights in the order they were added; with no light its body does not run | 15.6 | conforms |
| A texture that is not found gives the engine's substitute and a diagnostic | 15.7 (the behaviour on failure is not defined) | not defined (the engine's behaviour is kept) |
| `trace()` with no ray service is a miss | 15.7.4 (implementation-dependent) | not defined |
| The API, versioning, threading, packaging and formats | not defined | not defined |

## Risks

| Risk | Impact | Mitigation |
|---|---|---|
| An engine change moves a byte | renderer images or data change (FR-031) | Each change is unreachable from the renderer or only adds a lock. The byte oracle, the sweep and the byte guards run after Phase 1, before the library exists, on both platforms |
| E3's arena lock deadlocks against `shaderMutex` or a texture `loadMutex` | a hung render or session | The lock-order table (engine-changes.md). Phase 0 checks that the renderer's `getMatrix` takes no lock. `Common_ArenaLockOrder` in debug builds |
| Making `CArena::init` reference counted changes the arena state when `RiBegin` (`ri.cpp:484`) and `CRenderer` (`renderer.cpp:109`) nest | a scratch-memory difference | Phase 1 reads both sites. The arena is scratch memory, so images do not depend on it, and the oracle proves it |
| A State or Texturing symbol escapes the export list on Linux (libstdc++ template instances) | the renderer's references interpose onto the library's copy, or the reverse | The version script plus `--exclude-libs` (043's finding); `Shade_SymbolTable` on Linux in Phase 2; the binding checks of `Link_ShadeRendererCoLink` |
| RTTI across the hidden boundary: a `dynamic_cast` compares the typeinfo of a type the library defines privately | a failed cast, a wrong path | The facade never casts engine types, and the engine's casts run on engine-made objects only. `Shade_RttiBoundary` runs on both platforms |
| `sloBackend` reads the JIT init entry by name, not from the description | a buffer-loaded `.slo` runs a renderer-loaded `_init` | Phase 1 reads `sloBackend.cpp`; if the name lookup is found, the backend reads `desc->jitInitEntry` first (equal for the renderer). `Jit_BufferModules` |
| `fmemopen`'s `fseek` behaves differently on macOS and glibc for the parser's second pass | a buffer load fails on one platform | `Loader_BufferEqualsPath` on both platforms in Phase 1 |
| `removeJITDylib` leaves memory that LLJIT does not return | SC-007 fails for `.slo` | Measured in Phase 3 (O-7). The fallback, one LLJIT per session (heavier), is decided with the maintainer if needed |
| Spec 041 lands first and changes the light path or adds services members | the adapter stops building, or a parity difference | FR-032a: the adapter and the probe absorb it. `Shade_Lights` and `Shade_EngineParity` compare with the oracle over the same engine, so they stay green by construction |
| The private Texturing copy diverges from the renderer's build flags (`HAVE_OPENEXR`, config) | a texture result differs from the renderer's | The same `config.h` and the same definitions except `HAVE_OIIO`. `Shade_TextureFile` compares with the oracle |
| Disk: a no-JIT tree (about 0.5 GB) and the FHS tree (about 1.2 GB) beside the worktree's | space pressure | Opt-in, one at a time, with work directories removed after each pass |

## Overlap with spec 041 (light service)

The full table is in research.md R22. In short:

- **Edited by both:** `src/libshader/shading/shading.h` and `shading.cpp`. 052 changes the services accessor and `newState()` (E1); 041 adds entry points beside `iterateLights` and a service setter. The functions are disjoint, so the merge is textual.
- **Possibly edited by both:** `serviceLookup.cpp` and `src/libshader/shading/CMakeLists.txt` (textual merges).
- **Shared documents:** `DEVNOTES.md`, `DOMAIN_BOUNDARIES.md`, `NEWS.md`, `ChangeLog.md`, the CLAUDE.md drafts, the site's reference index.
- **Edited by neither:** `rendererServices.h` (2.9.0 stays).
- **Used but not changed by 052:** `iterateLights`, `CShaderInstance::illuminate`, `registerLight` and `CAttributes`' active-light list. 041 leaves them unchanged too.
- **No dependency (FR-032a):** 052 does not depend on 041. When 041 lands, only `adapter/` and `probe/` may change, never the public API.

### Overlap table against 041's finished plan (staged in `041-light-service`, 2026-12-09)

| File or interface | 041 | 052 | How 052 rebases cleanly |
|---|---|---|---|
| `shading.h`/`shading.cpp` | `setLightService()`/`setLightFrame()` beside `setAreaLightSampler`; two service entries; `iterateLights` split into `beginLightRun`/`runClassicLight`/`endLightRun` with the same statements | E1: the static `installThreadServices`, `defaultServices()` reading the override, and the one line in `newState()` | E1 touches only the static services accessors and `newState()`; it adds nothing to the per-context setters and never edits `iterateLights` or its helpers. 052 calls `shade()`, so it uses 041's split `iterateLights` unchanged. A text conflict in the class body is resolved by keeping both blocks |
| `rslo.y` | the `.rslo` visibility evidence recorded in the function resolution (`CShader::lightVisibilityEvidence`) | E2 (the parse lock) and E6 (`parseShaderBuffer` through `fmemopen`, sharing one body that takes a `FILE *`) | E6 keeps the grammar actions and `shaderCreate()` in the one shared body, so 041's evidence, recorded in those actions, is filled for buffer loads with no further edit. E2 wraps the body, not the rules |
| `sloLoader.cpp` | copies `declaresTimeBuiltin` into `lightVisibilityEvidence` | E7: `parseSloShaderBuffer` | E7 moves the metadata-to-`CShader` step into one helper that both routes call (engine-changes.md), so 041's copy lands in it once, whichever spec merges second |
| `shader.h` (`CShader`) | the `lightVisibilityEvidence` field | none | none |
| `CShadedLight` | a new `cone` field, written at every save site | none (used through `shade()`) | none |
| `src/libshader/shading/CMakeLists.txt` | `../lights/*.cpp` compiled into `libRSLRuntime` | none: the library has its own `src/libshader/shade/CMakeLists.txt`, and `src/libshader/CMakeLists.txt` gains one `add_subdirectory` | none |
| `CHider` (a per-thread `CLightService`) | installed by every hider | not used: the library has no hider, so its contexts have no light service, which 041 FR-023 defines as today's behaviour | none. Installing a service on the library's contexts later is an adapter change |
| sampling sites (`src/common/sampling.h`) | `0xFF30`-`0xFF33`, range `0xFF30`-`0xFF3F` reserved | **no new site**: keys are the caller's or `mix(seed, batchId, index)` (R12) | none; 052 must not take a site in `0xFF30`-`0xFF3F` |
| `rendererServices.h`, `kRendererServicesVersion` | untouched (2.9.0) | untouched (2.9.0) | none |
| CLAUDE.md gotcha number | 041 assumes 54 | 052's draft gotcha takes the next free number when drafted (55 if 041 has merged) | whichever drafts second renumbers |
| `tests/architecture/domain-map.txt`, `allowlist.txt` | none | none | none |
| docs (`DEVNOTES.md`, `DOMAIN_BOUNDARIES.md`, `NEWS.md`, `ChangeLog.md`, the site's reference index) | rows and sections of its own | rows and sections of its own | textual |

Behaviour: 041's oracle keeps the classic path byte-identical, so `Shade_Lights` and `Shade_EngineParity` (which compare the facade with the oracle over the same engine) are green before and after 041 lands (SC-012).

## Proposed edits for implement to draft (not applied here)

- **CLAUDE.md**, drafted as `claude-md-draft.md` for the maintainer:
  - a "Library names" paragraph for `libRSLShade` (Shading, shared only, links `libRSLRuntime` and never `libRSLInfo`, with State and Texturing compiled in privately);
  - gotcha 42 extended: the library is a checked image of `Link_InfoRuntimeNotCoLinked`;
  - a new gotcha covering the thread services override (E1), the arena lock (E3), and the rule that every library load is a buffer load into its own JITDylib;
  - the `ctest -L rslshade` line in the test list;
  - the repository-layout line for `src/libshader/shade/`.
- **Constitution:** none needed (see the Constitution Check).
- **Spec wording**, applied after the maintainer's answers, as 043's were:
  - FR-003 and SC-008, per O-1;
  - FR-015's "raw tiles", per O-3;
  - FR-011's ray service, per O-4;
  - FR-018's comparison set, narrowed to the surface, displacement and light shaders among the 138 (the types the library loads).
- **Applied at plan, at the coordinator's request**: FR-012's "(spec 041 will cause one)" is replaced by "(neither this spec nor spec 041 makes one: FR-031, FR-032)".

## Complexity Tracking

| Item | Why needed | Simpler alternative rejected because |
|---|---|---|
| Principle IV: no CLI tool (the maintainer's ruling, FR-036) | the library adds no function that `oshader` and `orender` cannot reach | n/a: a ruling, recorded |
| E3: an Infra arena lock and a reference-counted `init` (O-2) | two sessions, or a session and texture synthesis, share one unsynchronised arena | a library-wide lock over evaluations breaks threading B and does not cover the renderer's synthesis |
| Private copies of State and Texturing inside a Shading library | an installed library needs `CAttributes`, `CXform`, `CDeclarations` and the texture system, and may not link the renderer (FR-001, FR-034, clarified) | a public `libRIBState`/`libRIBTexture` would make two domains public, versioned targets (out of scope; DB-023's later direction) |
| A JITDylib per `.slo` load | same-name reloads, per-session DSO slots and a memory bound (US1.3, SC-007) | renaming symbols in one dylib keeps every module forever and rewrites the metadata's names |
| A `ShadingSystem` per loaded shader | content-keyed binding through spec 033's `bind`, with no stale description (FR-016, FR-017) | unique internal names would make `shadername()` and the diagnostics show the internal name |

## Extension hooks

`before_plan` and `after_plan` are both optional `speckit.git.commit` hooks. Neither was run, because the agent rules forbid commits; the maintainer commits.
