# Contract: new and changed tests

Labels:
- `rslshade` (everyday);
- `rslshade-package` (opt-in, needs `-DOPENRENDER_RSLSHADE_PACKAGE_TEST=ON`);
- `link`;
- `architecture`;
- `common`;
- `texture_only`;
- `shading_contract`.

New test sources are in `tests/rslshade/`, except where a row names another directory. Every test is written first and seen red for the stated reason (Principle III). No test calls `git` (FR-031). No threshold is widened and no test is disabled.

**Scratch files.** A test that needs a scratch file or directory makes it with `ScopedTempDir` (`tests/support/scopedTempDir.h`, GitHub #56) and leaves nothing behind. The everyday `TestTmp_NoRawTmp` scans every `.cpp`, `.h` and `.hpp` under `tests/` (so `tests/rslshade/` and its `consumer/`) and fails on `mkdtemp`, `mkstemp` or a `"/tmp` path. `ScopedTempDir` reads `TMPDIR` when it is constructed, so a test that points `TMPDIR` elsewhere (`Shade_CompileAndRun`) makes its directories first. CMake runners (`Shade_PackageConsumer`) work in the build tree. The consumer, which is built outside the tree, writes no file. `rslshade` joins the label list of the opt-in `TestTmp_NoLeak`.

## Engine changes (Phase 1; see engine-changes.md)

| Test | Label | Red first because |
|---|---|---|
| `ShadingServices_ThreadScope` | `shading_contract` | `installThreadServices` does not exist |
| `Loader_ConcurrentParse` | `libshader` | two `ShadingSystem`s parse concurrently without E2: equal descriptions in the normal tree, and no race report in the TSan tree (`.rslo` half; TSan forces the JIT off) |
| `Loader_BufferEqualsPath` | `libshader` | `parseShaderBuffer` and `parseSloShaderBuffer` do not exist |
| `Jit_BufferModules`, `Jit_ReleaseModule` | `libshader` | no per-load JITDylib |
| `ShadingSystem_Adopt` | `shading_system` | `adopt` does not exist |
| `Common_ArenaRefcount` (`tests/unit/common/`, with two threads of `init`/`tini` pairs), `Common_ArenaLockOrder` (`tests/shading_system/`; its lock-order half is the TSan run of the tasks) | `common` | `init` is not counted and there is no arena lock |
| `TextureSystem_ProvidedImage` | `texture_only` | `provideImage` does not exist |

## The library (Phases 2 to 7)

| Test | Requirement | What it checks |
|---|---|---|
| `Shade_ApiVersion` | FR-006, SC-010 | the version equals the history table's last row; a different MAJOR is `OR_STATUS_VERSION`; a newer MINOR loads with one warning |
| `Shade_ApiStructSize` | FR-007 | a caller struct with a smaller `structSize` is read and written only up to it |
| `Shade_Capabilities` | FR-009, SC-011 | formats, types, shapes, features and limits; `slo` exactly when the build has the JIT |
| `Shade_HeaderStrictC17`, `Shade_CxxWrapper` | FR-004, FR-008, US3.2 | the installed headers compile with `-std=c17 -pedantic-errors -Wall -Wextra -Werror` and `-std=c++20 -Wall -Wextra -Werror`, including nothing but `orplugin.h` and the standard headers |
| `Shade_SymbolTable` | FR-034 | see targets-and-package.md |
| `Shade_CompileAndRun` | US1.1, SC-003 | `libRSLCompile` to memory, load, bind, run a 16 x 16 grid; equal to the oracle; no file is created in the working directory or in `TMPDIR` (two empty `ScopedTempDir` directories) |
| `Shade_ParameterRerun` | US1.2 | a set parameter changes the next run with no reload |
| `Shade_EditLoop` | US1.3, FR-016 | the same logical name, changed bytes: the new code runs (both formats) |
| `Shade_Displacement` | US1.4 | displaced `P` and `N` equal the oracle's |
| `Shade_CompileErrorNoLoad` | US1.5 | a compile error gives records and no object; the library is never called |
| `Shade_EngineParity` | FR-021, SC-002 | every shipped surface, displacement and light shader x {`.rslo`, `.slo`} x {16 x 16 grid, 64-point set} x {defaults, one non-default set}: the facade's outputs equal the oracle harness's (`tests/rslshade/oracle/engine_oracle.cpp`: `ShadingSystem` path route, `bind`, `shade()`), bit for bit; 0 differing values; plus one case whose expected values are hand-computed in the test (an independent anchor: the rest of the parity is relative to the engine's own result) |
| `Shade_Services_Attribute`, `_Option`, `_RendererInfo`, `_Matrix`, `_MatrixMotion`, `_Message`, `_ShaderName` | US2, FR-011, FR-013, FR-014, SC-004 | probe shaders (in `tests/rslshade/shaders/`, never `shaders/` or `tests/shaders/probes/`) write what they received into `Ci`; with the host's answer, and without it (the unavailable behaviour) |
| `Shade_TypeMismatch` | US2.5 | a string for a float: destination untouched, builtin 0, one record |
| `Shade_MatrixMirror` | FR-014 | `OrRslsMatrixAnswer` maps `MatrixAnswer` field by field in meaning (a map file read by the test) |
| `Shade_GlobalsMirror` | R7 | the private `CDeclarations` gives the renderer's 29 standard globals in `VARIABLE_*` order, with equal types and containers; the `VARIABLE_*` order is its only independent anchor (the table and the library's copy are one source compiled twice) |
| `Shade_TextureFile`, `Shade_TextureMemoryParity`, `Shade_TextureNameStable`, `Shade_TextureMissing` | FR-015, US2.3 | a file through `resolveTexture`; the same pixels as a PNG file and as `readImage` give bit-identical `texture()` results; a name is read once per session (O-3); a missing texture gives the engine's substitute and one record; an environment or shadow map named in memory gives one `OR_RSLS_CAT_TEXTURE` record naming `OR_RSLS_FEATURE_ENV_MEMORY`, status OK, the engine's substitute |
| `Shade_NoTracer` | FR-011, O-4 | `trace()` is a miss with one record; result equal to the oracle with no tracer |
| `Shade_Lights`, `Shade_NoLights`, `Shade_LightAlone` | US4.2, US4.3, FR-020, FR-023, SC-012 | one surface and a point light plus a distant light: equal to the oracle's `illuminance`; no light: body not run; one light alone: `L`, `Cl`, `Ol` equal to the oracle's probe run (an ambient light through the probe's `ambient()` output; the light list is research R14's, `arealight` excluded by name) |
| `Shade_PresenceDefaults` | FR-020 | each optional batch field left out in turn: the value the shader sees equals the oracle's for the same absent field, and the guide's per-field table |
| `Shade_ParametersEqualCompiler` | FR-018, US4.1 | for every surface, displacement and light shader among the 138 (shipped and test probes) x 2 formats, the parameter list equals `orRslcResult*` metadata of the same object for the shared fields |
| `Shade_BadInputs` | US5.1, SC-005, FR-024 | the corpus of research R15 (at least 25 cases): failure status, at least one record, nothing on stdout or stderr, next call correct |
| `Shade_NoExitGrep` (`rslshade;architecture`) | SC-005 | 043's `noexit_grep` over `src/libshader/shade/` with its own allowlist |
| `Shade_NoEnvironment` | FR-024 | no `getenv` in the library's sources; a run with an empty environment equals a normal run |
| `Shade_Sessions` | US5.2, SC-006, FR-026 | two sessions with different hosts, serially and from two threads: each equals its own run in a fresh process, over the shipped-shader corpus; sessions are also created and destroyed concurrently on two or more threads; the result is coverage of the platform and thread count of the run, never "race-free" |
| `Shade_Concurrency` | FR-026 | eight threads over one session and one loaded shader, an instance each: equal to a serial run; an instance shared by two evaluations is refused; 2 slots and 8 threads: a caller beyond the slots waits and every evaluation completes (FR-037); concurrent session create and destroy; coverage limit as for `Shade_Sessions` |
| `Shade_Lifetimes` | US5.3, FR-027 | release in every order; children of a destroyed session fail except release; no leak (macOS `leaks`, Linux ASan in the TSan/ASan tree only if one exists); an instance is destroyed before its `ShadingSystem` and description in every release order (the property `State_SessionRelease_*` pins for the renderer, read from counters so it runs in Release); the leak check expects the engine's one `thread_local` `rerunArena` page per thread of `rsloInit.cpp` |
| `Shade_Determinism` | FR-022 | the same batch at slot 0 and slot 7, from 1 and 8 threads, in two orders: equal |
| `Shade_EditLoopMemory` | SC-007 | 1,000 changed loads per format; resident growth between iterations 100 and 1,000 under `RSLS_REPEAT_GROWTH_KB` (O-7) |
| `Shade_RttiBoundary` | R18 | bind a non-null surface instance and run it with the engine's `dynamic_cast` paths exercised on both platforms: `patternNodeOf` (`CShaderInstance`), `bxdfInstanceOf` (`CBxdfInstance`) and the `CShaderGroup` casts |
| `Shade_DocPaths` | FR-030, SC-010 | the header's version equals the history table's last row; the guide (`DEVNOTES_DETAILS/SHADING_LIBRARY.md`) states it and quotes the rows; every path the guide names exists; the header and the guide both state the O-11 rule (destroy every session before `RiBegin`). It does not read `docs/site`, as no test does, and the guide names no site page |
| `Shade_NoGit` | FR-031 | no test or CMake file of the spec runs `git` |
| `Shade_DiagnosticCap` | FR-025 | the session callback sees every record of a call; the stored result list stops at the cap (default 1,000, also a small value) and `orRslsResultDroppedCount` is right |
| `Shade_SinkRestore` | FR-025 | a thread diagnostic sink the host installed is the installed one again when each call returns, on success, on a refused argument and after a failure; two threads capture only their own records |
| `Shade_Limits` | FR-037 | defaults 256 and 8; out-of-range grid sizes and slot counts refused at session creation; an oversized batch refused, never split; 2 slots and 8 threads wait and complete (the wait half is shared with `Shade_Concurrency`) |
| `Shade_Services_Reentry` | c-api.md rule 4 | a host callback that calls any `orRsls*` function on the same thread gets `OR_STATUS_ERROR` plus a record and the outer call continues |
| `Shade_PackageConsumer`, `Shade_PackageConsumerFHS` (opt-in) | FR-028, FR-029, SC-001 | see targets-and-package.md; the consumer compiles in memory, sets its own matrices and an attribute, gives a texture by `readImage`, runs 16 x 16, and compares with a reference that the test script first produces by running the in-tree oracle program, at test time and before the consumer runs (no checked-in image) |
| `Link_ShadeCompileRuntime` | FR-003, SC-008 | see targets-and-package.md |
| `Link_ShadeRendererCoLink` | FR-034, O-11 | one process, in this order: library session, render, library session, render. Each session is destroyed, with every handle released, before the next `RiBegin`; the images equal a renderer-only run, the sessions' results a library-only run; after each destroy `CStats`'s object counters are what they were before the session; no symbol interposes (research R18). The illegal order is documented, not tested: its behaviour is undefined |

## Changed tests

| Test | Change |
|---|---|
| `Common_StateOwnership` (`tests/unit/common/CMakeLists.txt`) | `libRSLShade_internal` appended to its images |
| `Link_InfoRuntimeNotCoLinked` (`tests/link/check_info_runtime_not_colinked.cmake`) | one new case: a scratch link of `libRSLShade` with `libRSLInfo` must fail the check (O-1); its owner list is unchanged |
| `PluginAbi_InstallList` | none: it picks up the new header names from `OPENRENDER_PUBLIC_HEADERS`; `INSTALL_ARTIFACTS.md` is edited to match |
| archcheck (`-L architecture`) | none: no allowlist line, no `domain-map.txt` line |

## Inertness (no new test; R19)

The byte oracle (`specs/052-shading-runtime-library/tools/oracle.py`, copied from spec 060), the determinism sweep, `Shaders_BytesUnchanged`,
`ShaderCompilerImmutability`, `Compiler_Bytes137`, the everyday run, macOS and Linux, against the synced baseline.
