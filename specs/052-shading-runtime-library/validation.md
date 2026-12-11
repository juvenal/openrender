# Validation record: spec 052, the shading runtime library (libRSLShade)

Appended to at every checkpoint (tasks.md Conventions, "Records"). macOS = the fanless M2; Linux = Ubuntu 24.04 host.

## 1. Starting tree and baseline (T001)

- Baseline (`git rev-parse HEAD` at T001): `02611c673d0bc1c35871cad6dd919b5ce2251549` (branch `052-shading-runtime-library`).
- `git merge-base --is-ancestor fa62c81b HEAD`: succeeds. No `MERGE_HEAD`. `git diff --stat fa62c81b HEAD -- . ':(exclude)specs' ':(exclude).specify'`: empty.
- `git status --short` at T001: clean (the 052 artifacts are committed).
- `81c03839` present: `worldDefaultSurface.reset()` before `endRenderer()` in the `CRendererContext` destructor (`src/ri/render/rendererContext.cpp:232`).
- `eeb553db` present: `tests/support/check_no_site_dependency.sh`, `Docs_NoSiteDependency` and `Docs_NoSiteDependency_Fixture` (`tests/CMakeLists.txt:192-195`).
- CLAUDE.md copies: the worktree's and the main checkout's both carry "Spec-kit agent rules" and are byte-identical (`diff` empty, same `git log -1 --format=%ct`); the worktree copy was followed.
- Build: Release, vcpkg toolchain (`/Users/juvenal/.vcpkg`, `VCPKG_INSTALLED_DIR=/Users/juvenal/.cache/vcpkg-installed/openrender`), LLVM 23.1.1, JIT ON, `-Werror`.

## 2. clang-format table (T004, `clang-format 23.1.6 --dry-run -Werror` on the HEAD version)

| file | status |
|---|---|
| src/libshader/shading/shading.h | NOT clean (109 warnings): edit by hand, never reformat |
| src/libshader/shading/shading.cpp | NOT clean |
| src/libshader/shading/llvmJit.h | NOT clean |
| src/libshader/shading/llvmJit.cpp | NOT clean |
| src/libshader/shading/sloLoader.h | clean |
| src/libshader/shading/sloLoader.cpp | NOT clean |
| src/libshader/shading/shadingSystem.h | NOT clean |
| src/libshader/shading/shadingSystem.cpp | clean |
| src/common/memory.h | clean |
| src/common/memory.cpp | clean |
| src/ri/texture/textureResolver.h | clean |
| src/ri/texture/texture.cpp | NOT clean |
| src/libshader/CMakeLists.txt, CMake/openRenderPublicHeaders.cmake, tests/CMakeLists.txt | not C++ (n/a) |
| src/libshader/shading/rslo.y | noted, never formatted |

Clean files that may be formatted after an edit: `sloLoader.h`, `shadingSystem.cpp`, `memory.h`, `memory.cpp`, `textureResolver.h`.

## 3. Anchors table (T003; all found by name on this tree)

| anchor | file | line seen |
|---|---|---|
| `CShadingContext::setDefaultServices`/`defaultServices`/`getServices` | shading/shading.h | 761 / 764 / 768 |
| `s_defaultServices` (declaration, definition) | shading.h, shading.cpp | 1378, 67 |
| `CShadingContext::newState` | shading.h:728, shading.cpp | 1798 (`s_defaultServices` read at 1804) |
| `parseShader(const char *, const char *)` | shading/rslo.y | 2161 |
| `CLLVMJitEngine::compileShader` | llvmJit.h:68, llvmJit.cpp | 131 (`compileMutex_` lock at 136, 276) |
| `CLLVMJitEngine::getCachedMetadata` | llvmJit.h:74, llvmJit.cpp | 120 |
| `CLLVMJitEngine::lookupInitEntry` | llvmJit.h:94, llvmJit.cpp | 298 |
| `compileMutex_` member | llvmJit.h | 128 |
| `parseSloShader` (decl, definition); its `lookupInitEntry` call | sloLoader.h:31, sloLoader.cpp | 145; 307 |
| `jitEntry`/`jitInitEntry` reads | sloBackend.cpp | 93, 107, 155, 195, 205 |
| `ShadingSystem::bind` step 3 `log_info`; step 7 `arenaBegin`/`initialise`/`arenaEnd` | shadingSystem.cpp | 111; 127-129 |
| `CArena` (class), `globalArena` (extern) | src/common/memory.h | 129, 150 |
| `globalArena.init()`/`tini()` sites | renderer.cpp 109/179, ri.cpp 484/486, previewContext.cpp 205/217, dataLoad.cpp 168/144 | as the plan |
| `synthesisMutex`, `buildSynthesizedPyramid`, `textureLoadTexture` | src/ri/texture/texture.cpp | 546, 692, 2881 (seen by name; first two at 546 and 692) |
| `CTextureFileResolver` | src/ri/texture/textureResolver.h | 32 |
| `CAttributes::CAttributes` calls `checkParameters()` | src/ri/state/attributes.cpp | 175 (also 334, 340) |
| `DEFAULT_MAX_GRIDSIZE` | src/ri/core/ri_config.h:43, src/ri/state/options.cpp:437 | `16 * 16` |
| `RI_GRIDSIZE` option handling (128 to 100000) | src/ri/render/rendererContext.cpp | 1962-1965 |
| warn-once atomics | libshader/shading/serviceLookup.cpp | 31-35 |
| `kRendererServicesVersion` | rendererServices.h | 207, `{2, 9, 0}` |
| newest gotcha of CLAUDE.md | CLAUDE.md | 53 (so 054 for spec 041, 055 for this spec) |
| `tests/architecture/allowlist.txt` | | 142 non-comment lines |
| `OPENRENDER_PUBLIC_HEADERS` | CMake/openRenderPublicHeaders.cmake | present |
| `state_only_sources` | tests/unit/state/CMakeLists.txt | 76 (eight State sources; two more behind `OPENRENDER_CAMERA_MOTION_ONLY_TESTS`) |
| `texturing_only_sources` | tests/unit/texture_only/CMakeLists.txt | 25 (eight Texturing sources) |
| `CMake/CompileShader.cmake` | | present |
| `tests/rslcompile` models | check_symbol_table.cmake, check_no_git.cmake, noexit_grep.cpp, run_package_consumer.cmake, consumer/ | all present |

Nothing is missing. The `rsl_*` JIT runtime names and `SLO_FORMAT_MINOR` (`src/common/sloFormat.h:49`, value 2; `_BASE` 0, `_DSO` 1) are also as the plan says.

## 4. The `CArena` caller table (T007)

Production callers of `globalArena.init()`/`tini()`, each a balanced pair in one session: `ri.cpp:484/486` (RiBegin/RiEnd path), `renderer.cpp:109/179`, `previewContext.cpp:205/217`, `dataLoad.cpp:168/144`.
Other `memoryInit`/`memoryTini` users on a local page (not the global arena, not affected by E3): `texture.cpp:3109/3125`, `brickmap.cpp:913/1150`, `shading.cpp:450/453` and `547/550`.

Tests that call `globalArena.init()` and `tini()` in pairs (all unaffected by a reference count): `tests/unit/scene_interface/{test_ribout_creationdate,capture_declared_set,test_integrator_roundtrip,test_writer_text,test_services}.cpp`, `tests/unit/rib_parse/{test_ribout_shader_order,test_colorsamples,test_ribout_option_classes,test_sampling_option_roundtrip}.cpp`, `tests/unit/texture_tile/{test_texture_system_stream_cursor,test_texture_system_null_resolver}.cpp`, `tests/unit/texture_only/{test_irradiance_draw_order,test_texture_only_standalone,test_gi_stores}.cpp`, `tests/unit/raster/test_occlusion_culler.cpp`, `tests/cellshading/test_option.cpp`, `tests/arealight/test_controls_parse.cpp`, `tests/networks/{test_pattern_ribout,test_pattern_statement}.cpp`, `tests/shading_system/test_third_backend.cpp`, `tests/closures/{test_bxdf_statement,test_mode_state}.cpp`, `tests/shading_parity/{test_illumination_hook*,test_false_if_constructs}.cpp`, `tests/unit/common/test_common_arena.cpp` (a local `CArena`).

**Tests that call `globalArena.init()` and never `tini()`** (they leak one `init`; with E3's count the arena stays allocated after `RiEnd` where it is freed today; arena memory is scratch, so no image changes, but each is recorded):

| test | init | tini | RiBegin in the file |
|---|---|---|---|
| tests/unit/texture_tile/test_texture_system_one_channel.cpp:74 | 1 | 0 | no |
| tests/gi_split/test_gi_remote_lookup.cpp:238 | 1 | 0 | **yes (2)**: its later `RiBegin`/`RiEnd` finds the count above zero, so the arena survives `RiEnd` |
| tests/gi_split/test_gi_remote_loopback.cpp:480 | 1 | 0 | no |
| tests/shading_contract/case_standalone_context.cpp:40 | 1 (guarded by `globalArena.top == nullptr`) | 0 | no |
| tests/shading_contract/contract_harness.h:45 | 1 (same guard) | 0 | no |

Tests that assert on the arena's state: `tests/shading_parity/test_context_no_services.cpp:121,135` expect `globalArena.top == nullptr` (a fresh process, never `init`ed there: unaffected by a count that starts at zero); `tests/unit/common/test_common_arena.cpp:46,100` use a local `CArena` and expect `top == nullptr` after `tini()` (the new count must keep that for a local arena: it is the `Common_ArenaRefcount` sibling and must be re-read at T038). No test asserts a leak count.

## 5. R15 audit (T006, read-only; FR-024)

Searched `exit(`, `abort(`, `fprintf(stderr`, `printf(`, `std::cerr`, `llvm::errs`, `report_fatal_error` and `getenv` over the facade-reachable files. Hits (path, reachable on a load, bind or run path?):

| hit | reachable | note |
|---|---|---|
| `src/common/diagnostics.cpp:74` `exit(-1)` in `diagnosticsPrintDefault` on `DIAGNOSTIC_SEVERE` | only with **no sink installed** | the session installs a thread sink for every call (FR-025), so it is not reachable; T-test must prove it |
| `diagnostics.cpp:72,77,82,89` `fprintf(stderr/stdout)` | only with no sink | same |
| `src/libshader/shading/llvmJit.cpp:73` `llvm::errs() << "JIT session error: "` (the ORC session error reporter set at JIT creation) | **yes**, on a failed bind or materialisation | writes to stderr; the reporter also stores the text. Needs the E4/E5 treatment (FR-024): the library must route it into the record list and keep stderr silent. **Reported to the coordinator** |
| `llvmJit.cpp:83-90` `getenv("OPENRENDER_DUMP_JIT_IR")` and `fprintf(stderr, "[JIT-IR-DUMP]")` | yes when the variable is set | O-6: documented engine switch, the library reads no variable of its own |
| `src/libshader/shading/shading.cpp:5186` `printf("%s", output)` (the JIT `printf()` builtin) and `scriptFunctions.h:786` `PRINTFEXPR` `printf(...)` (interpreter) | **yes**, a shader that calls `printf()` writes to stdout | RSL `printf()` is shader behaviour (FR-024 text to be checked against the contract: a shader's own `printf` is not a library write); reported |
| `shading.cpp:5210` `fprintf(stderr, "Debug\n")` (`jitDebug`) and the interpreter's `debugFunction` | yes for a shader that calls `debug()` | same class as `printf()` |
| `src/include/logging.h(pp)` `ORENDER_INSTR_LEVEL` / `ORENDER_INSTR_OUTPUT` `getenv` | yes, the engine's own log | O-6 |
| `rslo.y`, `rslo.l`, `sloLoader.cpp`, `llvmJitMetadata.cpp`, `shadingSystem.cpp`, `shaderBind.cpp`, `rsloInit.cpp`, `sloBackend.cpp`, `textureCalls.cpp`, `serviceLookup.cpp`, `texture.cpp`, `textureSystem.cpp`, `src/shadeop/` | none found | no `exit`/`abort`/`fprintf(stderr)`/`std::cerr` |

No `exit(`/`abort(` is reachable on the load, bind or run path with a sink installed.

## 6. Baseline failing sets (T012 to T015, T026 to T028)

macOS, the starting tree (Release, Apple M2, LLVM 23.1.1). Every job ran as `caffeinate -i ~/.claude/bin/cpujob s052-base-<x>` and was preceded by `swapcheck.sh --wait 30` (the 1 GiB gate, never lowered; free swap read 1.30 to 1.49 GiB during the chain). Logs: `build/052-logs/*.log` (not tracked).

| set | command | result |
|---|---|---|
| G1 | `-L architecture` (49, `Docs_NoSiteDependency` and `_Fixture` included) | 49 of 49 |
| | `-R '^TestTmp_NoRawTmp$'` | 1 of 1 |
| G2 | `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137` | 3 of 3 |
| | `-L link` | 11 of 11 |
| | `-L common` | 27 of 27 |
| | `-L texture_only` | 3 of 3 |
| | `-L texture_tile -j2` | 22 of 22 |
| | `-L shading_contract` | 105 of 105 |
| | `-L shading_system` | 10 of 10 |
| | `-L shaderformat` | 2 of 2 |
| | `-L libshader` | 42 of 42 |
| | `-L shading_parity` | 1514 of 1514 |
| | `-L plugin_abi` | 72 of 72 |
| | `-L rslcompile` | 38 of 38 |
| | `-R '^State_SessionRelease_'` (`plain`, `no_world`, `two_frames`, `user_surface`, `bxdf`) | 5 of 5 |
| T013 | everyday run, `-LE 'determinism-sweep|gi_determinism_long'`, `ctest -N` = **3362**, nine chunks of 400 by position in the filtered list at `-j4` | **3362 of 3362 pass, failing set empty** (chunk 1 ran 401 positions, so the nine chunks report 3363 runs: one position is counted twice; every test passed) |
| T014 | sweep `-L '^determinism-sweep$'`, `ctest -N` = **1028**, four chunks of at most 320 at `-j2` | **1028 of 1028 pass** |
| T015 | oracle `--record base --case A --jobs 2`, `specs/052-shading-runtime-library/oracle/base-macos.json` | **1144 scenes** (reyes 513, raytrace 427, zbuffer 187, photon 17), 1130 exit 0 and **14 exit 255**; the 14 are the same scenes as on Linux (see section 13); no timeout |

- GitHub #45 `TextureTile_RenderByteIdentical` **passes on this macOS tree** (it fails on Linux only); the intermittent `ShadingContract_RealAnswersInterp_*` crashes and the `Sampling_*` swap timeouts 041 saw did not occur; no test was re-run.
- No test was disabled, no threshold changed, no reference touched.
- The oracle record needs the networks shader directory: with it, the 104 `network-*` scenes that exit 255 without it render (spec 060's shader list lacks it).
- The first Phase 1 stop (swap gate, 30 minutes at 724 to 1030 MB while spec 041 ran) is closed: the chain resumed when swap read 1.4 GiB. Two scratch measurement jobs (T016/T017) ran earlier at 858 MB because the gate was chained with `;` not `&&`; they were small and are the one gate deviation.

## 7. Counts

- Allowlist: 142 non-comment lines (`tests/architecture/allowlist.txt`).
- `ctest -N` on the starting tree (macOS): everyday set (`-LE 'determinism-sweep|gi_determinism_long'`) 3362 tests; `-L '^determinism-sweep$'` 1028 entries.
- Label sizes: architecture 49, link 11, common 27, texture_only 3, texture_tile 22, shading_contract 105, shading_system 10, shaderformat 2, libshader 42, shading_parity 1514, plugin_abi 72, rslcompile 38.
- Shaders built: 59 `.rslo` + 59 `.slo`.
- Oracle scenes: 1144 on macOS and on Linux (same set; the 1146 `.rib` files of the four scene globs minus two `@NAME@` templates, which `oracle.py` skips; `excluded-scenes.txt` is empty), 14 with exit 255 on both.

## 8. R1 on macOS (T011)

`nm -u` of `libRSLRuntime.1.0.0.dylib`: 445 undefined names (447 on the older build of research R1). The class-name grep (`CAttributes|CXform|COptions|CTexture|TextureSystem|CDeclarations|CChannel|CPl|CVariable|patternTable`) matches one name only, `__Z13parseVariableP9CVariablePKcS2_`, which `libRIBCommon` defines. Of the 445, 43 are defined by `libRIBCommon` or `libRIBShadeop` and 402 are system, libc++ or LLVM. Nothing from Graphics State or Texturing is undefined: R1 holds on the macOS tree. Files: `build/start-tree/runtime-undefined-macos.txt` (not tracked).
`otool -L`: `libRIBShadeop`, `libRIBCommon`, `libSystem`, `libc++` and itself.

The `op_*`/`rsl_*` exported symbols of `libRSLRuntime` number 263 (`build/start-tree/op_symbols.txt`); `kRendererServicesVersion` is `{2, 9, 0}`; `SLO_FORMAT_MINOR` is 2.

## 9. R4's closure, measured (T016)

A scratch program (`build/052-measure/`, never staged) compiles the nine State sources (`attributes`, `channelRegistry`, `options`, `pl`, `xform`, `displayChannel`, `variableLookup`, `shaderParameterHooks`, `declarations`) and the eight Texturing sources (`texture`, `texmake`, `imageInput`, `imageInputExr`, `imageInputPng`, `imageInputRgbe`, `imageInputTiff`, `textureSystem`) with the include paths of `tests/unit/state` and `tests/unit/texture_only` (a staging directory with copies of `ri_config.h`, `ray.h` and `map.h`), and links `libRSLRuntime`, `libRIBCommon`, `libRIBShadeop` and the static image libraries (tiff, jpeg, lzma, png, z, OpenEXR, Imath, deflate, openjph). It calls `installShaderParameterHooks(&libshader::shaderParameterHooks())`, `CDeclarations::acquire()`/`release()`, `new CAttributes()`, `new CXform()` and `createTextureSystem()`.

- **The first link succeeded with no missing definition.** The closure is exactly those seventeen files plus the three shared libraries and the image libraries. No State or Texturing file beyond them is needed, and `frameParams.cpp`/`camera.cpp` are not.
- It runs: all three objects are created, the texture system is created with a resolver. **Finding**: `createTextureSystem` refuses a null resolver (`createTextureSystem: no file resolver`, null result); a session must always supply one (the adapter's resolver does: R5).

## 10. R10's memory per state, measured (T017)

The same scratch program with a copy of `CContractServices` whose `maxGridSize` is a variable, one `CShadingContext` constructed, then one `newState()`. `malloc_zone_statistics` (bytes allocated) and `phys_footprint` (bytes touched), Release:

| `maxGridSize` | one `newState()`, malloc in use | one `newState()`, phys_footprint | context constructor (all sizes) |
|---|---|---|---|
| 256 | 271,312 bytes | 278,528 bytes | 2,062,432 bytes malloc, 16,384 footprint |
| 4096 | 3,752,912 bytes | 475,136 bytes | same |
| 65536 | 59,786,192 bytes | 7,487,512 bytes | same |

About 912 bytes per grid point allocated per state (linear), of which the pages the engine touches before a shade are a fraction (7.5 MB of 59.8 MB at 65536). The context constructor's cost does not depend on `maxGridSize` (it holds no state until the first `newState()`). A session with `maxConcurrentEvaluations` slots multiplies the allocated figure by the slot count (and by the derivative tail that `newState` already includes).

## 11. LLVM floor (T018)

macOS: `$VCPKG_INSTALLED_DIR/arm64-osx-openrender/include/llvm/ExecutionEngine/Orc/Core.h` (LLVM 23.1.1) has `ExecutionSession::removeJITDylib(JITDylib &)` (line 1269, which calls `removeJITDylibs`, line 1266) and `JITDylib::clear()` (line 731). The Homebrew install holds `llvm`, `llvm@22` and `llvm@23` only (no LLVM 15 headers on this machine).
LLVM 15 (`OPENRENDER_LLVM_MIN_VERSION`): checked by the coordinator against the public LLVM sources (not by this agent): 15.0.7 `Core.h` has `Error clear()` at line 983 and `Error removeJITDylib(JITDylib &JD)` at line 1467; 18.1.3 has `removeJITDylib` at line 1508. **E4 holds on the floor.**

## 11a. Notes carried to later phases (coordinator, after the Phase 1 report)

- **Phase 8 (services and textures)**: `createTextureSystem` refuses a null `settings.resolver` (`createTextureSystem: no file resolver`, returns null). The adapter's `CTextureFileResolver` must always be passed, even for a session with no host `resolveTexture` callback.
- **Phase 10 (library behaviour, decides)**: (a) `llvmJit.cpp:73` writes the ORC session error reporter's text to `llvm::errs()` on a failed bind or materialisation: the library must keep stderr silent and route the text into the records; (b) a shader's own `printf()` (`shading.cpp:5186`, `scriptFunctions.h:786`) writes stdout and `debug()` (`shading.cpp:5210`) writes stderr: if that conflicts with FR-024, report to the coordinator at Phase 10, do not decide alone.
- **T042 (E3)**: `tests/gi_split/test_gi_remote_lookup.cpp:238`'s unmatched `globalArena.init()` is handled there, by pairing the test if the reference count needs it, never by weakening a check.
- The oracle's shader-directory list (with `build/tests/networks/shaders`) was accepted; Linux uses the identical list so the records compare.

## 12. Red evidence, mutation runs, added tests (D4), Linux results, findings reported, SC table

**Findings reported to the maintainer, not fixed and not filed (the coordinator's list; later phases add rows):**

| # | Finding | Where | Status |
|---|---|---|---|
| F1 | A `.slo` whose parameter default is `texture3d()` crashes at bind (`orender` exits 139; a SIGSEGV in the generated init function: the JIT init reads the call's derivative globals through `stuffInit[SL_GLOBAL_OPERAND] = nullptr`). The `.rslo` of it binds. It is the starting tree's behaviour (emitter, `rslOps.cpp` and `sloBackend.cpp` unchanged). | 16.3 | open; the maintainer decides whether to file it; `Loader_InitNoTexture` does not bind that `.slo` and says so |
| F2 | LLVM 18.1.x's `jitlink::InProcessMemoryManager` never unmaps what a removed dylib allocated (8 KB per materialised module). | 16.1 | worked around in the engine (`#if LLVM_VERSION_MAJOR == 18`); an upstream report is the maintainer's call |
| F3 | `Loader_ConcurrentParse` was red on the starting tree (the `.rslo` parser's global state is corrupted by two concurrent loads): the case for E2. | 14 | fixed by E2 |
| F4 | The engine's log initialises itself on first use with a plain `bool` (`_log_init_done`); two threads that log first can race (the header calls it benign). The 052 tests initialise it before they start threads. | 15 | open, benign |

(Later phases: red evidence, mutation runs, added tests, the SC table.)

## 13. Linux baseline (Phase 2, T021 to T029)

Host `ubuntu-2404-desktop.v2-labs.io` (`juvenal@172.16.32.138`, host key alias), Ubuntu 24.04, GCC 13.3.0, cmake 3.28.3, LLVM 18.1.3 (`/usr/lib/llvm-18`), libtiff 4.5.1, OpenEXR 3.1.5, 2 vCPUs (QEMU). Only `/home/juvenal/Projects/Development/CLI/openrender-052` was touched. Every job ran through the remote `~/.claude/bin/cpujob s052-l-*` at `-j2`, one chain at a time. `/home` free space: 8248 MB at T022, never below 7612 MB (the 2 GB rule never came close).

- **T021** `specs/052-shading-runtime-library/tools/sync_linux.sh` (from spec 060's): `R` fixed to `*/openrender-052`, refuses `openrender`, `cellar`, `shrimp`, `openrender-029`, `-038`, `-057`, `-060` (run with four other targets: exit 2 each, message "refusing to run against ..."); `--baseline <commit>` needs the commit (no argument: exit 2); the 2 GB check runs in every mode; `--tools` and `--fetch <remote> <local>` exist. The `SYNC_LINUX_R` environment variable exists only so the refusal can be shown; the guard rejects every value that does not end in `openrender-052`.
- **T022** before: the tree was absent, `/home` had 8248 MB free.
- **T023** `--baseline 02611c673d0bc1c35871cad6dd919b5ce2251549`: 8151 files extracted and verified by `sha256sum -c` (`.specify/` and `specs/052-shading-runtime-library` left out). `--tools`: `oracle.py` and `excluded-scenes.txt` copied and verified.
- **T024** configure `-DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF` (the last Linux validation's line): `Found LLVM 18.1.3 -- JIT shader path enabled`. Build in three steps (libraries, `orender`/`oshader`, `all`), all exit 0, about 12 minutes in all. 59 `.rslo` + 59 `.slo`. Warnings: no linker warning; **one first-party GCC 13 compiler warning**, `tests/arealight/test_photon_smoke.cpp:124` `-Wunused-result` on a `system()` call (a test file; the build still links); the 8 `oshader` warning lines of `tests/visual/shaders/shadow_nolight_surface.sl` and `shadow_afterloop_surface.sl` (spec 060's two named test shaders, two each, printed twice because the shader is compiled for `.rslo` and `.slo`) are expected.
- **T025** R1 on Linux: `nm -D --undefined-only libRSLRuntime.so`: 470 names; the class-name grep has one hit, `_Z13parseVariableP9CVariablePKcS2_`, which `libRIBCommon.so` defines: nothing from State or Texturing is undefined. E4: `/usr/lib/llvm-18/include/llvm/ExecutionEngine/Orc/Core.h` has `Error clear()` (line 994) and `removeJITDylib(JITDylib &)` (line 1508, over `removeJITDylibs`, line 1505).
- **T026** everyday run (`-LE 'determinism-sweep|gi_determinism_long'`; `ctest -N` total **3363**; macOS has 3362), chunks of 200 by position in the filtered list (`-I a,b`; `-I` counts positions of the filtered list, not test numbers): 17 chunks. Failing set: **`TextureTile_RenderByteIdentical`** (GitHub #45, known) and **`ImageIO_AmendmentAgree`** (it reads `.specify/memory/constitution.md`, which the baseline export leaves out as T023 says; spec 060 saw the same; it passes on a tree that has `.specify/`). `State_SessionRelease_*` all pass. No other test fails. (The first chunk reported 201 tests; ctest's `-I 1,200` counts the 201st position inclusively, so one test is run twice, which changes no result.) One ssh connection dropped (255) after chunk 1001; the chain was restarted from 1201 with the chunks already green.
- **T027** sweep (`-L '^determinism-sweep$'`): **1028 entries, 1028 of 1028 pass** (chunks of 160 at `-j2`, 7 chunks; a second ssh drop after chunk 161 was resumed from 321).
- **T028** oracle baseline (`oracle.py --record base --case A --jobs 2`): **1144 scenes** recorded in `specs/052-shading-runtime-library/oracle/base-linux.json` (reyes 513, raytrace 427, zbuffer 187, photon 17); 1130 exit 0, **14 exit 255** (all the same on any re-record, the list is the baseline's own): examples/rib/{bowl,bunny,gumbo,killeroo,teapot,vasegallery,woodpot}.rib, examples/rib/tests/{csg-malformed-bogus-operation,csg-malformed-nested-in-primitive,csg-malformed-unmatched-solidend,csg-procedural-missing-archive}.rib, tests/gi_determinism/scenes/{miss-probe,miss-probe-slo}.rib, tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib. (The 104 `network-*` scenes that exit 255 without the networks shader directory render here, because the list includes `build/tests/networks/shaders`.) The record was fetched with `sync_linux.sh --fetch` (sha256 `8a96c21011eca1af2c3c48e55488b900996cb7b6aacb13793b338940f07e9c0a`).
- **T029** R4 and R10 on Linux (scratch in the host tree's `build/052-measure/`): the 9 State plus 8 Texturing sources link with `libRSLRuntime`, `libRIBCommon`, `libRIBShadeop` and the system image libraries with **no missing definition** and run (`closure link ok`; no extra file, no libstdc++ template source). One `newState()`, `mallinfo2` bytes in use / resident growth: `maxGridSize` 256: 242,944 B / 155,648 B; 4096: 3,745,024 B / 569,344 B; 65536: 59,859,904 B / 7,213,056 B; the context constructor 2,031,088 B at every size. Same linear figure as macOS (about 912 B per grid point).

## 14. Phase 3: the tests, written first and seen red (T031 to T041)

Configured `-DOPENRENDER_052_RED_TESTS=ON` (`s052-p3-red-config`), each gated target built alone (`s052-p3-red-<target>`, `-j4`, `caffeinate -i`, swap gate before every job), what builds run (`ctest -R '^(Loader_ConcurrentParse|Common_ArenaRefcount)$'`, three times after the last edit and six before). Logs are `build/052-logs/red-*.log` (not tracked). The option was then put back OFF (`OPENRENDER_052_RED_TESTS:BOOL=OFF` in the cache); the baseline tests of the shared header edit (`contract_services.h`) pass: `ShadingContract_StandaloneLink`, `_MatricesInterp`, `_RealAnswersInterp_Matrices`, `_AttributesInterp`, `_MessagesInterp`, `ShadingSystem_Cache`, `ShadingSystem_GroupOneLayer`, 7 of 7.

| test (ctest name) | file | build result | red reason, as observed |
|---|---|---|---|
| `ShadingServices_ThreadScope` | tests/shading_contract/test_services_thread_scope.cpp | compile error, 8 errors | `no member named 'installThreadServices' in 'CShadingContext'` (every error is that name) |
| `Loader_ConcurrentParse` | src/libshader/tests/test_loader_concurrent_parse.cpp | builds | **red at run time on the starting tree, 9 of 9 runs** (T033 expected it to pass): see below |
| `Loader_BufferEqualsPath` | src/libshader/tests/test_loader_buffer_equals_path.cpp | compile error, 1 error | `unknown type name 'CSloModule'` (E7's opaque type, declared by `sloLoader.h` after T047); once it is declared, `parseShaderBuffer` is an undefined symbol at link |
| `Jit_BufferModules` | src/libshader/tests/test_jit_buffer_modules.cpp | compile error, 20 errors | `no member named 'compileShaderFromBuffer' / 'liveModuleCount' in 'CLLVMJitEngine'`, `unknown type name 'CSloModule'`, `no type named 'installThreadServices' in 'CShadingContext'` |
| `Jit_ReleaseModule` | src/libshader/tests/test_jit_release_module.cpp | compile error, 13 errors | `no member named 'compileShaderFromBuffer' / 'releaseModule' / 'liveModuleCount' in 'CLLVMJitEngine'`, `unknown type name 'CSloModule'` |
| `ShadingSystem_Adopt` | tests/shading_system/test_adopt.cpp | compile error, 4 errors | `no member named 'adopt' in 'openrender::shading::ShadingSystem'` |
| `Common_ArenaRefcount` | tests/unit/common/test_common_arena_refcount.cpp | builds | red at run time, 5 of 5 + 3 of 3 runs: `FAIL ... tini() after two init() calls leaves the arena as it was (top 0x0, was 0x...)` and, for the nested-holder case, `an inner init() keeps the holder's arena (round 0..3)` and `an inner pair leaves the holder's arena in place`; exit 1 before the threaded checks |
| `Common_ArenaLockOrder` | tests/shading_system/test_arena_lock_order.cpp | compile error, 2 errors | `use of undeclared identifier 'setArenaLockObserver'` |
| `TextureSystem_ProvidedImage` | tests/unit/texture_only/test_texture_provided_image.cpp | compile error, 5 errors | `unknown type name 'CProvidedImage'`, `no member named 'provideImage' in CDirectoryResolver` |

**`Loader_ConcurrentParse` is red on the starting tree.** The two threads load shipped `.rslo` files at the same time against the process-wide parser, and the run ends in one of: `fatal flex scanner internal error--end of buffer missed` (the process exits), `Error in shader ".../null.rslo" (13) ("syntax error")` followed by `FAIL: thread 1 load 0 of null.rslo gave a different description` (a wrong parse), a segmentation fault, or `libc++abi: terminating due to uncaught exception of type std::__1::system_error: recursive_mutex lock failed`. The `.slo` half also fired once: `FAIL: a lookup of arealight while another shader compiled gave a different answer` (E5's race). T033 said this test need not be red before E2; on this macOS tree it is, every time (9 of 9 runs, three before and three after the last edit of the support header, plus the three of the first run). T051's TSan run stays the proof for E2 and the reading for E5.

**Shared test code changed or added for these tests** (no `src/` file changed):
- `tests/shading_contract/contract_services.h`: `CContractServices::maxGridSizeValue` (default 64, the value it always answered); `maxGridSize()` returns it.
- new: `tests/shading_contract/locked_services.h` (`CLockedServices`: a `CContractForwarder` that serialises the queries a load reaches), `src/libshader/tests/loader_support.h` and `loader_harness.h`.
- `tests/CMakeLists.txt`: the option `OPENRENDER_052_RED_TESTS` (default OFF), defined before the subdirectories.

**Measured about the harness while writing T034 (scratch, `build/052-measure/harness_check`, not staged):** the shared standalone harness (a bare `CShadingContext`, 0-D points, no shaded attributes) cannot run every shipped surface: 24 of 64 surfaces need derivatives (`PARAMETER_DERIVATIVE`: `area()`, `Du`, ... read grid data a 0-D state does not have; blue_marble crashed), and a surface that runs the light loop crashed in the interpreter when run twice on one context or with no shaded attributes. `loader_harness.h` gives the state the harness' own attributes and runs each load in a child process; with that all 40 non-derivative surfaces (both formats) run, repeat, and every one of the 118 descriptions loaded twice by path gives the same digest. The shipped surfaces that need derivatives (and every light, displacement and imager) are compared by description in this test; the full-grid comparison is `Shade_EngineParity`'s.

## 15. Phase 3: the engine changes, green and inert (T042 to T057)

**Edits (E3, E1, E2/E6, E5/E4, E7, E8, T1, in task order).** `src/common/memory.{h,cpp}` (reference counted `CArena::init`/`tini`, `globalArenaMutex()`, `CArenaLockGuard`, `setArenaLockObserver`; the five new symbols appended to `tests/unit/common/owned-symbols.txt`), `shading.{h,cpp}` (`installThreadServices`, a `thread_local` override read by `defaultServices()`), `rslo.y` (`rsloParseMutex()`, `parseShaderStream`, `parseShader`, `parseShaderBuffer` over `fmemopen`), `llvmJit.{h,cpp}` (`CSloModule`, one JITDylib per load, `compileShaderFromBuffer`, `releaseModule`, `liveModuleCount`, `compileMutex_` mutable, locked lookups), `sloLoader.{h,cpp}` (`parseSloShaderBuffer`), `shadingSystem.{h,cpp}` (`adopt`; step 7 of `bind` under `CArenaLockGuard`), `textureResolver.h` and `texture.cpp` (`CProvidedImage`, `provideImage`, `buildSynthesizedPyramidFromMemory`; the function-local `synthesisMutex` is gone, the synthesis takes the arena lock). The names and the one limit (the code stream's length) are in `contracts/engine-changes.md`.

**Four edits outside the plan's list, found by ThreadSanitizer (T051), all counter updates that were plain stores and are now relaxed atomics, same values:** `src/common/memory.cpp` (`allocatedZoneMemory` and the other four page counters, `stats.zoneMemory` and its peak, through `std::atomic_ref<int>`), `src/libshader/shading/shading.cpp` (`~CShadingContext`'s flush of its twelve local counters into the global `CStats`), `src/ri/texture/texture.h` (`CTexture::CTexture`'s `numPeakTextures`, a compare-exchange; this file is not in the plan's edit list and was not clang-format clean at HEAD, so it was edited by hand). `texture.cpp`'s block counters (`stats.textureSize`, `textureMemory`, `transferredTextureData`, lines 219 and 223) are NOT changed: a test that runs two texture systems at once reports them, and `test_arena_lock_order.cpp` serialises the lookup and the teardown with a test-side mutex so that its TSan run reports the arena lock alone (a documented, benign race between render threads that is not 052's to fix; recorded here as a finding).

**Compile-only corrections at the green step (none touches an assertion):** `sloLoader.h` needed `#include <stddef.h>` (`size_t` under GCC 13); `memory.cpp` was re-formatted with clang-format (it was clean at HEAD); the three TSan tests call `orender_log_init()` before they start threads (the engine's log initialises itself on first use, which two threads race to do; its header calls that benign, and it is not 052's), `test_services_thread_scope.cpp` builds its `CContractServices` objects on the main thread (the variable grammar they run is not thread-safe); `test_jit_release_module.cpp` asks for the entry name `rm_probe` (the name in the bytes). T050's `block()` in CMake needs 3.25 (floor 3.19): de-indented.

**T050, the nine tests.** Red option ON: build, nine of nine green (Mac). Registrations ungated (the option stays defined until T182, the cache shows it OFF), reconfigured OFF and rebuilt: the nine green, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137` 3 of 3. After the TSan edits the same nine again: Mac 9 of 9 (twice: `g-nine`, `fin-run`); Linux (Ubuntu 24.04, GCC 13, LLVM 18) 8 of 9, **`Jit_ReleaseModule` fails (below)**.

**`Jit_ReleaseModule` on Linux, the decision asked for (D3).** The bound is `RSLS_REPEAT_GROWTH_KB` = 4096 over 500 load/release cycles. Measured on Linux, the engine half: footprint 24048 KB at cycle 100, 24876 at 200, 25676 at 300, 26480 at 400, 27280 at 500, 28080 at 600: about **8 KB per cycle, linear** (7.2 MB over the run, 1.8 times the bound). On macOS the same cycle is flat (within the bound). `liveModuleCount` goes back to its start in both. `removeJITDylib` returns no error and the live count falls, so the dylibs are released; the cause of the remaining growth is NOT established (a `nounwind` experiment on the emitted functions did not change it and was reverted; I did not look further). I did not widen the bound and did not disable the test. Options for the coordinator: (a) keep the bound and accept the red on Linux until the cause is found (a spec 052 task), (b) scale the bound per platform with a measured reason, (c) first find out whether it is allocator retention (glibc) or a real leak, for instance by measuring `mallinfo2()` in use bytes beside the footprint on Linux (untested idea). Nothing was changed without your decision.

**Mutations (T050 and T051; each applied alone, built, the test run red, the file restored from its saved copy and compared).** Mac, `build/052-logs/mut/`:

| mutation | test | observed red |
|---|---|---|
| E1: `defaultServices()` returns `s_defaultServices` only | `ShadingServices_ThreadScope` | `defaultServices() == &serviceA` and `== &serviceB` fail, `context.getServices() == own`, `state->services == own` |
| E3: `tini()` frees at the first call | `Common_ArenaRefcount` | `tini() after two init() calls leaves the arena as it was (top 0x0, was ...)`, `an inner pair leaves the holder's arena in place` in every round |
| E3: the step-7 guard removed from `ShadingSystem::bind` | `Common_ArenaLockOrder` | `the bind ran with no acquire of the arena lock by its own thread` |
| E4: `releaseModule` returns at once | `Jit_ReleaseModule` | `allEmpty`, `growthEngine < RSLS_REPEAT_GROWTH_KB`, `liveModuleCount() == liveBefore` |
| T1: `provideImage`'s copy ignores `rowStride` | `TextureSystem_ProvidedImage` | `114 of 117 results with padded rows differ` for each fixture |

A first run of this script restored nothing (a shell variable shared between the loop and its helper): the five files were put back from the saved copies at once, `git diff` (against the staged tree) was empty, and the script was fixed and run again: the table is the second run. The tree was then rebuilt in full and the tests passed (a first `final-run` after the failed restore saw a stale build and was discarded).

**T051, ThreadSanitizer.** `build-tsan` (`-DOPENRENDER_TSAN=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo`, the JIT off), the four executables: first run 3 of 4 red (counters above, the log initialisation, the texture counters), after the edits **4 of 4 green and `--repeat until-fail:5` green, no data race and no lock-order-inversion report**. E2 removed in a scratch edit of `rslo.y` (both guards of `parseShaderStream`; a `(void) &rsloParseMutex;` kept the function used, `-Werror`): `Loader_ConcurrentParse` **red** under TSan with about thirty data-race reports in `rsloparse`, `rslolex`, `alloc`, `reset`, `shaderCreate` (this is T033's red proof); restored (`cmp` equal), rebuilt, green. The `.slo` half and E5 are verified by reading only. `build-tsan` is deleted.

**T045's trace.** The parse, under the parse lock and the arena lock, calls `libshader::lookupVariable` (a `CDeclarations` find, no arena), `libshader::lookupDSO` (a `libRIBShadeop` scan: `grep globalArena src/shadeop` finds nothing), `rsloPrototypeMatches` (pure) and `warning()`/`error()` (the thread sink). `src/ri/state/pl.cpp`'s `arenaBegin` (line 1365) is not reached: no file of `src/libshader` includes `pl.h` or `state/pl.h` (grep). The order is cache mutex, parse lock, arena lock; nothing is taken while the arena lock is held.

**T052, audits.** `git diff` of `rendererServices.h`, `serviceTypes.h`, `shaderGlobals.h`, `tracer.h`, `RSLShading.h`, `RSLShadingState.h`, `RSLShading.cpp` and `src/ri/render` is empty; `kRendererServicesVersion` is `{2, 9, 0}`; the diff names the plan's edit list plus `texture.h` (above) and the test and CMake files; the `+#include` lines of `src/` add only standard headers, `<stddef.h>`, `common/memory.h` and Shading's own headers (G1: `-L architecture` 49 of 49, allowlist untouched).

**T053 to T055, inertness against the baselines.**

| set | Mac | Linux |
|---|---|---|
| G2 (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`) | 3 of 3 | 3 of 3 |
| `-L architecture` | 49 of 49 | 49 of 49 |
| `-L link`, `-L common`, `TestTmp_NoRawTmp` | 11, 29, 1 of 1 | 11, 29 |
| `-L texture_only`, `-L texture_tile` | 4 of 4, 22 of 22 | 4 of 4, 21 of 22 (`TextureTile_RenderByteIdentical`, the baseline's #45) |
| `-L shading_contract`, `shading_system` | 106, 11 | 106, 11 |
| `-L libshader` | 46 of 46 | 45 of 46 (`Jit_ReleaseModule`; `LibShader_Format_rslo_lower_minor` Skipped as in the baseline) |
| `-L shading_parity`, `gi_split`, `gi_determinism`, `plugin_abi`, `State_SessionRelease_` | 1514, 11, 23, 72, 5 of 5 | run before the TSan edits only (below) |
| byte oracle (case A, base) | 1144 renders, **0 differing** | 1144 renders, **0 differing** |
| the sweep | 1028 of 1028 | 1028 of 1028 (all chunks exit 0) |
| the everyday run | 3372 of 3372 | 3370 of 3372 before the TSan edits: the failing set is `TextureTile_RenderByteIdentical` (#45, the baseline's) and `Jit_ReleaseModule` (the finding above); `ImageIO_AmendmentAgree`, red in the baseline, passes since `sync_linux.sh` carries `.specify/memory` |

**Order of the evidence.** The full sets (every label above, the sweep in chunks of 320 or 160, the everyday run in chunks of 400 or 200, both oracle runs) were run on the tree as it stood before the TSan edits (`f-*` and `li-*` logs). The edits that followed (the page and statistics counters, `texture.h`'s peak, three tests) change no output; the evidence after them is: Mac the oracle (0 differing of 1144), `-L architecture`, `link`, `common`, `texture_only`, `texture_tile`, `shading_contract`, `shading_system`, `libshader`, `shading_parity`, `gi_split`, `gi_determinism`, `plugin_abi`, `State_SessionRelease_` and the whole everyday run again (3372 of 3372); Linux the oracle, `architecture`, G2, `common`, `link`, `shading_contract`, `shading_system`, `libshader`, `texture_tile`, `texture_only` and the nine. **The sweep was not re-run after those edits on either platform**; I judged it unnecessary (counters only) and say so: it is one command if you want it.

## 16. Phase 4 (Linux) and the coordinator's three additions

### 16.1 `Jit_ReleaseModule` on Linux: the cause, and the workaround

Scratch probe `build/052-measure/orc_probe2.cpp` (not staged), built on the host against the system LLVM 18.1.3 (Ubuntu 24.04), 1000 create/materialise/remove cycles of a one-function `.slo` through an `LLJIT` with the engine's own setup (a process-symbol generator on the dylib). `jit->getObjLinkingLayer()` is a `jitlink::ObjectLinkingLayer` (JITLink, not RuntimeDyld) on x86_64 ELF.

| variant | heap in use (`mallinfo2`) | `/proc/self/maps` | resident |
|---|---|---|---|
| `LLJIT::createJITDylib`, generator, add module, look up, remove (the engine) | 947 KB at cycle 1000, flat from cycle 100 | 103 entries at start, **+2 per cycle** (2103 at 1000; 165 MB to 173 MB) | +8 KB per cycle, linear |
| `ExecutionSession::createBareJITDylib` in place of `createJITDylib` (hypothesis 1: the platform support's per-dylib setup) | 947 KB, flat | 2103 entries, the same | the same |
| a bare dylib with no module, or a module added and never looked up (so never materialised) | flat | 103 entries, flat | flat |
| an explicit `ResourceTracker::remove()` before `removeJITDylib` | flat | grows the same | the same |

So it is not the dylib, not the platform support, not the heap and not the symbol string pool: only a **materialised** module leaves two 4 KB mappings behind. `strace` over 100 cycles: 177 `mmap`, **2 `munmap`** (none per cycle); each cycle is one `mmap(8192)` and two `mprotect` (a read-only page, then a read-exec page). `gdb` breakpoints show `ObjectLinkingLayer::handleRemoveResources` and `jitlink::InProcessMemoryManager::deallocate` running once per cycle (`nallocs=1`) and `llvm::sys::Memory::releaseMappedMemory` called once per cycle with a block whose size field is 0 (from the finalize path), and **never from `deallocate`**: LLVM 18.1.3's in-process JITLink manager does not unmap the pages of a removed allocation. That is an LLVM 18 defect (the Ubuntu 24.04 baseline's LLVM); the macOS build's LLVM 22 or 23 does not show it.

Workaround, verified in the probe before it went into the engine: give the executor process control a `MapperJITLinkMemoryManager` over an `InProcessMemoryMapper` (`SelfExecutorProcessControl::Create(nullptr, nullptr, std::move(mm))`, `LLJITBuilder::setExecutorProcessControl`). Probe: 103 maps entries and 34400 KB resident, constant, from cycle 100 to 1000, for a bare and for a normal dylib. In the engine (`CLLVMJitEngine`'s constructor, `#if LLVM_VERSION_MAJOR == 18` only; llvmJit.cpp) it is the same code: **`Jit_ReleaseModule` on Linux now passes**: engine half footprint 23720 KB at cycle 100 and 23760 KB at cycle 1000 (growth 40 KB), loader half 23760 and 23776 KB (growth 16 KB), against the unchanged 4096 KB bound; it was 7.2 MB. Other LLVM versions keep LLJIT's default (unverified there; macOS is flat with it). contracts/engine-changes.md records it. It changes where the JIT's pages come from and nothing else: the Linux sweep and the oracle below ran with it. Revert is one `#if` block.

### 16.2 `texture.cpp`'s statistics

Every update of `stats.textureSize`, `textureMemory`, `transferredTextureData`, `peakTextureSize` and `numTextureMisses` in `texture.cpp` (`textureAllocateBlock`, the block flush, `textureLoadBlock`'s miss count and `textureUnregisterBlock`; lines 194, 195, 219 to 224, 911, 992 and 993 of the file before the change) is now a relaxed atomic update through two helpers at the top of the file (`statsAdd`, `statsRaiseTo`, `std::atomic_ref<int>`): the same values, no image effect. Each of those sites ran with the block's own mutex, which protects the block and not the process-wide counter, so all of them were shared between the texture systems of two sessions. Nothing was left plain: there is no per-thread or load-locked counter among them. `test_arena_lock_order.cpp`'s test-side mutex around the lookup and the teardown is removed. ThreadSanitizer (Mac, `build-tsan`, the four executables): see 16.4.

### 16.3 The deadlock check

The question: bind's step 7 holds the (non-recursive) arena lock while the init section runs, and a texture synthesis takes the same lock, so a parameter default that reached a synthesis would deadlock the bind against itself.

**It cannot, in either format, and this tree's init code is the starting tree's.**
- `.rslo`: the interpreter's init is `initialiseRsloInstance` (`rsloInit.cpp`). Its preprocessed body (`rsloInit.cpp.i`, 938 lines of function) calls only `libshader::bindCoordinateSystem`, `lookupVariable`, the specular and phong terms, noise, the shadeop operand execution, `error()` and arithmetic; `texture()`, `environment()`, `shadow()`, `textureinfo()` and `texture3d()` expand to nothing there (the `#ifndef INIT_SHADING` guards of `shaderFunctions.h` and `giFunctions.h`).
- `.slo`: the JIT init function calls the same `op_texture*` entry points, which start with `CShadingContext *ctx = libshader::activeContext(); if (!ctx) return;`, and the init runs with no active context (`sloBackend.cpp`: "activeContext() is null at bind time"; a re-run sets it null explicitly).
- A second source of an arena-lock re-entry would be a lookup: none exists on either route, because every texture builtin reaches `CTextureSystem::handle()` through `libshader::textureHandle`, which asks `services->textureSystem()` first.
- `git diff 02611c67 HEAD` of `rsloInit.cpp`, `sloBackend.cpp`, `rsloBackend.cpp`, `rslOps.cpp`, `scriptFunctions.h`, `shaderFunctions.h`, `giFunctions.h` and `textureCalls.cpp` is empty: the starting tree runs the same init code, so its behaviour for these shaders is this tree's (the two mutexes were separate there, the outcome is the same: nothing reaches a synthesis). The starting tree was not rebuilt for this check.

**Measured.** `Loader_InitNoTexture` (new, `src/libshader/tests/test_loader_init_no_texture.cpp`, label `libshader`): six shaders, each with a parameter default that names a file (`texture()`, `environment()`, `textureinfo()`, `texture()` through a function, `shadow()`, `texture3d()`), compiled in the test to `.rslo` and `.slo` bytes, adopted into a `ShadingSystem` and bound against the services double that stands for a renderer in a world block, with a 60 s watchdog; each bind returns, takes the arena lock once (one acquire, one release, depth 1: the seam of `memory.h`), and asks the services for no texture system, 3D texture, cache or photon map; a control asserts that asking IS recorded. 11 binds (the `.slo` of `dl_t3d` is the exception, below). Mutations, run on Linux and restored (`cmp`): the interpreter's backend asks `textureSystemOf` at init -> red (6 `.rslo` binds, "asked == 0"); the step-7 guard removed -> red ("arena lock acquires 0 ... expected 1, 1, 1" for every bind). Also through `orender` on this tree, Linux: the four shaders `dl_tex`, `dl_env`, `dl_info` and `dl_fn` bound by `Surface` in a world block, `.rslo` and `.slo`, under the reyes and the raytrace hiders, 16 renders: all returned with status 0 well inside a 60 s timeout.

**Found on the way, not a lock question and not mine to fix: a `.slo` whose parameter default is `texture3d()` crashes at bind** (`orender` exits 139, the test process takes a SIGSEGV in generated code; the `.rslo` of it binds). The JIT init function reads the call's derivative globals through the global operand table, which `sloBackend.cpp` leaves null (`stuffInit[SL_GLOBAL_OPERAND] = nullptr`). It is the starting tree's behaviour (the emitter, `rslOps.cpp` and `sloBackend.cpp` are unchanged), so it is not a regression; `Loader_InitNoTexture` does not bind that one `.slo`, and says so. It needs an issue (search first: `texture3d`, JIT, init).

**Under the lock in the renderer.** `getMatrix` (bind phase): `CRendererServicesImpl::getMatrix` looks the name up in `definedCoordinateSystems`, reads the current transform and fills the answer: no load of any kind. `getDSO`: `CRenderer::getDSO` scans the procedural path and acquires the shadeop operand (loads a shared object: that module's own init code runs, which is the documented re-entry rule of E2: a module must not call the library; the shadeop interface has no call that loads a shader or a texture, and `src/shadeop` does not touch `globalArena`). The diagnostic sink: `warning()` and `error()` reach the renderer's error handler, a plain function (`RiErrorHandler`); the default prints. None of the three loads a shader or a texture. (For the library of the later phases the host's callbacks are run under the lock by design, rule 8 of c-api.md; `provideImage` is called before the arena lock is taken, T049.)

### 16.4 ThreadSanitizer, after the counters

`build-tsan` rebuilt (`-DOPENRENDER_TSAN=ON`, `RelWithDebInfo`, JIT off) with the atomic texture counters and without `test_arena_lock_order.cpp`'s test-side mutex: `Loader_ConcurrentParse`, `ShadingServices_ThreadScope`, `Common_ArenaRefcount` and `Common_ArenaLockOrder` pass, no ThreadSanitizer report of any kind (no data race, no lock-order inversion), once as a plain run and again as `--repeat until-fail:10` (40 runs, 100 percent). `Common_ArenaLockOrder` runs a texture lookup and a texture-system teardown on two threads at once, so it is the program that covers `texture.cpp`'s counters; with the plain counters it reported races at `texture.cpp:219` and `:223`. `build-tsan` is deleted again.

### 16.5 Phase 4 on Linux (T058 to T061), after the three additions

T058: `sync_linux.sh` (final-tree mode; 8230 files synced and verified by `sha256sum -c`; `/home` at 7.5 GB free, above the 2 GB floor throughout). T059: the full remote build (`s052-l-p4-build`, `cmake --build build -j2`, GCC 13 `-Werror`): exit 0, no new warning. T060, on the tree that has the three additions (the mapper memory manager, the atomic texture counters, `Loader_InitNoTexture`): the ten tests (the nine of Phase 3 plus `Loader_InitNoTexture`) **10 of 10, `Jit_ReleaseModule` included** (growth 40 KB and 16 KB against 4096 KB; it failed in Phase 3 with 7.2 MB), G2 3 of 3, `-L architecture` 49 of 49; `Loader_BufferEqualsPath` and `Jit_BufferModules` ran on LLVM 18 and glibc (`fmemopen`). T061: the byte oracle `--check base --case A` against `oracle/base-linux.json`: 1144 renders, **0 differing**; the sweep in chunks of 160: **1028 of 1028**; the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`, 3373 tests, chunks of 200): the one failure is `TextureTile_RenderByteIdentical` (#45, the baseline's own); `Jit_ReleaseModule` and `ImageIO_AmendmentAgree` pass. The sweep ran with the mapper memory manager in the JIT, which is why it was run again.

### 16.6 The same on macOS (the swap gate opened)

Full rebuild (`texture.cpp` and the tests changed; the JIT memory manager is not compiled on the Mac's LLVM): the ten tests 10 of 10; G2 3 of 3; `-L architecture` 49; `TestTmp_NoRawTmp`; `-L link` 11; `-L common` 29; `-L texture_only` 4; `-L texture_tile` 22; `-L shading_contract` 106; `-L shading_system` 11; `-L libshader` 47; `-L shading_parity` 1514; `-L gi_split` 11; `-L '^gi_determinism$'` 23; `-L plugin_abi` 72; `State_SessionRelease_` 5; the byte oracle 1144 renders, **0 differing**; the sweep **1028 of 1028**; the everyday run **3373 of 3373**. No Mac test failed.

## 17. Phase 5: the tests of the skeleton and the first public surface, written first and seen red (T063 to T076)

Configured `-DOPENRENDER_052_RED_TESTS=ON` (`s052-p5-red-config`), the four gated programs built one at a time (`s052-p5-red-build-<target>`, `-j4`, `caffeinate -i`, swap gate before every job), then `ctest -R '^Shade_'`; reconfigured with the option OFF afterwards (`s052-p5-off-config`). Every registration of `tests/rslshade/CMakeLists.txt` is behind the option until T084; an everyday configure registers nothing of this phase (the label `rslshade` is added to the opt-in `TestTmp_NoLeak`, and `add_subdirectory(rslshade)` follows `rslcompile`).

| test (ctest name) | file | red result, as observed |
|---|---|---|
| `Shade_ApiVersion`, `Shade_Capabilities` | tests/rslshade/test_api.cpp (`rslshade_test_api`, shared library) | compile error: `'RSLShade.h' file not found`; not run |
| `Shade_ApiStructSize` | tests/rslshade/test_api.cpp (`rslshade_test_api_internal`, `RSLS_TEST_INTERNAL`) | compile error, the same |
| `Shade_DiagnosticCap`, `Shade_SinkRestore` | tests/rslshade/test_diagnostics.cpp | compile error, the same (and `api/testSeam.h` does not exist) |
| `Shade_Limits` | tests/rslshade/test_limits.cpp | compile error, the same |
| `Shade_HeaderStrictC17`, `Shade_CxxWrapper` | tests/rslshade/check_header.cmake (`-DMODE=c`, `-DMODE=cxx`) | FATAL_ERROR: `RSLShade.h does not exist` |
| `Shade_SymbolTable` (label `link`) | tests/rslshade/check_symbol_table.cmake | FATAL_ERROR: `libRSLShade does not exist: build the tree first` |
| `Shade_NoExitGrep` (`rslshade;architecture`) | tests/rslshade/noexit_allowlist.txt, 043's `rslc_noexit_grep` | exit 2: `.../rsls_lightprobe_data.cpp does not exist (build the tree first)` |
| `Shade_NoEnvironment` (`rslshade;architecture`) | tests/rslshade/check_no_environment.cmake (and `rslshade_test_api noenv`) | FATAL_ERROR: `no source under src/libshader/shade: an empty scan proves nothing` |
| `Shade_NoGit` | tests/rslshade/check_no_git.cmake | FATAL_ERROR: `src/libshader/shade/CMakeLists.txt does not exist` |

`ctest -R '^Shade_'`: 12 of 12 not passing (6 failed on their scripts, 6 not run because their program did not build). `Common_StateOwnership`, `Link_InfoRuntimeNotCoLinked`, `TestTmp_NoRawTmp` and `Docs_NoSiteDependency` pass, as in the baseline (T069's unguarded append is not made: it is T077's).

**Mutations the scripts carry (run at T084):** `check_header.cmake` `-DMUTATE=cxx-in-c-header|engine-include|engine-type|filename`; `check_symbol_table.cmake` `-DMUTATE=export-extra|empty|leak-state`; `check_no_git.cmake` and `check_no_environment.cmake` `-DMUTATE_FILE=<scratch file>`; `Shade_NoExitGrep`'s mutation is an `exit(` planted in a scratch copy of the scan root (the program's own, as 043's).

**Seams the white-box tests fix (T082 and T083 implement them; `src/libshader/shade/api/testSeam.h`, not installed):** `openrender::rsls::internal::sessionSettings(const OrRslsSession *)` returning what a session kept (`maxGridSize`, `maxConcurrentEvaluations`, `textureMemory` after the clamp, `seed`, `maxStoredDiagnostics`, the host table copy, the preview settings, the shadeop directories) and `class CCallScope(OrRslsSession *, OrRslsResult **, const char *object)` with `record(severity, category, message, engineCode)`: the per-call capture every public entry constructs (the header comment of test_diagnostics.cpp has the contract of both).

**Left for later phases, on purpose:** the "a reserved feature asked for at bind is `OR_STATUS_UNSUPPORTED` naming it" half of `Shade_Capabilities` (there is no bind in this phase: it goes with `orRslsInstanceCreate`'s tests, T093); `Shade_NoEnvironment`'s Phase 7 corpus half (T093); `Shade_Limits`' oversized-batch half (T094) and slot-wait half (T136).

## 18. Phase 5: the skeleton and the first public surface, implemented (T077 to T086)

**What was built.** `src/libshader/shade/` (new): `CMakeLists.txt` (`libRSLShade_api_obj`, `libRSLShade_state_obj`, `libRSLShade_texture_obj`, the shared `libRSLShade` and the static `libRSLShade_internal`), `exports.txt` and `exports.map`, `public/RSLShade.h` (strict C17) and `public/RSLShade.hpp` (C++20, `openrender::rsls`: `apiVersion()`, `capabilities()`, `Status`, `Expected<T>`, `Diagnostic`, `SessionDesc`, `HostServices` with its exception-catching trampoline, `Session`), and `api/{version,capabilities,diagnostics,result,session}.cpp` with `api/internal.h` and `api/testSeam.h`. The State and Texturing objects are the library's own private copies (the nine and eight sources of research R4 and R5, on the narrow include paths of the isolation tests, staged copies of `ri_config.h`, `ray.h` and `map.h` in `build/rslshade_staging_include`), all PIC and hidden. `libRSLShade` links `openrendercommon` PUBLIC and `libRSLRuntime`, `openrendershadeop` and the image libraries PRIVATE; never `libRSLInfo`, the renderer or `libRIBImageIO`. `tests/unit/common` gained the unguarded `$<TARGET_FILE:libRSLShade_internal>` image and `-DREQUIRE=libRSLShade_internal` (a `REQUIRE` option in `state_ownership.cmake`). Nothing under `tests/architecture` changed (the allowlist is still 142 entries).

**Session set-up.** `orRslsSessionCreate` takes, under one library-private process mutex that is never held across a callback: the once-per-process installation of the engine's hook table (`libshader::shaderParameterHooks()`), a reference on the private `CDeclarations` and a reference on the arena (`globalArena.init()`); they are given back when the session object is freed (the last reference), not at `orRslsSessionDestroy`. The session creates no texture system in this phase (when it does, `createTextureSystem` needs a non-null resolver: validation.md section 9). A diagnostic callback of the session cannot re-enter the library: a call made from it is refused with `OR_STATUS_ERROR` and one record (stored, not announced again).

**Findings of the green step (none changes a decision):**
- The engine cuts every report at `OS_MAX_PATH_LENGTH` (512 bytes) before any sink sees it (`diagnostics.cpp`, `dispatch`), so an ENGINE record can be no longer than that. `Shade_DiagnosticCap`'s "a message of 4 KiB is kept whole" assertion therefore raises the long text through the library's own record (`CCallScope::record`, which has no limit) and checks an engine text of 400 bytes unchanged, newline included; a test correction made at the green step, and reported. The contract says so now (c-api.md, Diagnostics).
- archcheck classifies a build-tree file below `@build/src/libshader/` as Shading, so a first staging directory at `build/src/libshader/shade/staging_include` made the State and Texturing sources "include Shading" (6 violations, 2 failing cycles). The staging directory is `build/rslshade_staging_include`, outside every domain rule, as the test libraries' (`build/tests/...`) are: G1 is clean with no allowlist line.
- Compile-only corrections of the tests: two `for` loops over `{&log.records, &stored}` mixed a `const` and a non-`const` pointer (explicit `const` cast); `check_header.cmake`'s C++ probe called `capabilities().hasJit < 0` (`-Wbool-compare` under `-Werror`; it asks `capabilities().formats == 0` now). `Shade_NoExitGrep` drops the `--file` of the light probe's generated source until that file exists (Phase 9).
- The static image libraries reach `libRSLShade`'s link line twice and ld64 warned once; `-Wl,-no_warn_duplicate_libraries` (as `libRSLCompile`'s link has) silences it.

**Green run (T084, option ON, macOS).** `Shade_ApiVersion`, `Shade_ApiStructSize` (including the `reservedRays` cases approved at T076a), `Shade_Capabilities`, `Shade_HeaderStrictC17`, `Shade_CxxWrapper`, `Shade_SymbolTable`, `Shade_NoEnvironment`, `Shade_NoGit`, `Shade_DiagnosticCap`, `Shade_SinkRestore`, `Shade_Limits` and `Common_StateOwnership` pass; `Shade_NoExitGrep` passed after the `--file` change. The gating was then removed from `tests/rslshade/CMakeLists.txt`, the tree reconfigured with the option OFF and rebuilt, and the guards run (below).

**The symbol table.** `nm -gUm libRSLShade.1.0.0.dylib` exports 8 names, all `_orRsls*`: `ApiVersion`, `Capabilities`, `ResultDiagnostic`, `ResultDiagnosticCount`, `ResultDroppedCount`, `ResultRelease`, `SessionCreate`, `SessionDestroy`. The header declares every function of the contract; the ones no phase has implemented are not defined, so they are not exported. `otool -L`: `libRSLRuntime`, `libRIBShadeop`, `libRIBCommon`, `libSystem`, `libc++` (no `libRSLInfo`, no renderer).

**Mutation runs (T084), each on a scratch copy or with a scratch file, all as required:**

| check | mutation | result |
|---|---|---|
| `Shade_HeaderStrictC17` / `Shade_CxxWrapper` | none | green |
| | `cxx-in-c-header` | red: the strict C17 compile fails |
| | `engine-include` (an engine header included) | red, both modes: "includes libshader/shading/shading.h, which it may not" |
| | `engine-type` (CShadingContext named in a comment) | red, both modes |
| | `filename` (RSLCompile.h named in a comment) | red, both modes |
| `Shade_SymbolTable` | none | green: 8 exports |
| | `export-extra`, `empty`, `leak-state` | red, each |
| `Shade_NoGit` | none / a scratch file with a git call | green (6 files) / red |
| `Shade_NoEnvironment` | none / a scratch source with a getenv call | green (9 sources, the answers equal with `env -i`) / red |
| `Shade_NoExitGrep` | a scratch copy of the scan root, unchanged / with an `exit(` planted in `api/version.cpp` | green (9 files, 0 violations) / red (1 violation) |
| `Common_StateOwnership` | as registered / the `libRSLShade_internal` append dropped, `REQUIRE` kept | green (287 symbols, 22 images) / red: "the required image 'libRSLShade_internal' is not among the scanned images" |

**Guards after the gating was removed (T084, option OFF, macOS; `s052-p5g-*`):** G0 the cache shows `OPENRENDER_052_RED_TESTS:BOOL=OFF` and `grep -rn 'if(OPENRENDER_052_RED_TESTS' tests src` finds nothing (0 lines; one comment of tests/CMakeLists.txt that spelled the pattern was reworded); G1 `-L architecture` 51 of 51 (49 and the two new, `Shade_NoExitGrep` and `Shade_NoEnvironment`) and `TestTmp_NoRawTmp` 1 of 1; G2 3 of 3; G3 `-L rslshade` 12 of 12; G4 `-L link` 12 of 12 (`Shade_SymbolTable` and the 11 of the baseline, `Link_InfoRuntimeNotCoLinked` among them, with `libRSLShade` in the build); `Common_StateOwnership` 1 of 1; `-L common` 29 of 29; the ten engine tests of Phases 3 and 4 10 of 10. The first run of G1 with the staging directory under `src/libshader` was red (finding above).

**FR-002 audit (T085):** `git diff --cached --stat HEAD -- tests/architecture` is empty; `allowlist.txt` holds 142 entries, `domain-map.txt` and `metrics-baseline.txt` are untouched; archcheck reports no new edge for the private objects (G1 above). `Shade_NoExitGrep` is green with an empty allowlist (9 files scanned, 0 violations), so no allowlist line needs a justification.

**Not run in this phase:** the Linux build of the library (Phase 6, T087 to T089: the version script and `--exclude-libs` are written but unproved on ELF), TSan, the byte oracle, the sweep and the everyday run (the engine sources were not touched in this phase; the three engine-test files of Phases 3 and 4 were re-run).

## 19. Phase 6: the skeleton on Linux (T087 to T089)

Host `ubuntu-2404-desktop.v2-labs.io`, GCC 13.3, `-Werror`, remote `cpujob` at `-j2`, the tree synced with `tools/sync_linux.sh` (8272 files, `sha256sum -c`; `/home` far above 2 GB free). The tree at the time was Phase 5 plus E9 (the engine change of Phase 7's review); the library had no Phase 7 code yet.

- **Build.** The first run failed on one GCC 13 error in a Phase 5 test, `tests/rslshade/test_api.cpp:155` (`-Werror=extra`: an enumerator and `0u` in one conditional expression); the library itself built. Fixed in the source with a `(uint32_t)` cast, no assertion changed. A second run failed because the remote cache still had `OPENRENDER_052_RED_TESTS=ON` from the red evidence; the chain now configures `-DOPENRENDER_052_RED_TESTS=OFF`. Third run: build exit 0.
- **Tests (macOS counts in brackets).** `-L rslshade` 12 of 12; `-L link` 12 of 12; `-L architecture` 51 of 51; `TestTmp_NoRawTmp` 1 of 1; `Common_StateOwnership` 1 of 1 (with its `REQUIRE`); G2 (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`) 3 of 3.
- **The everyday run** (`-LE 'determinism-sweep|gi_determinism_long'`, 3387 tests in chunks of 200 at `-j2`): one failure, `TextureTile_RenderByteIdentical` (#45, in the starting tree's failing set on Linux); every other test passed (`Jit_ReleaseModule` included).
- **The symbol table on ELF.** `nm -D --defined-only libRSLShade.so`: 8 exported names, all `orRsls*` (`ApiVersion`, `Capabilities`, `ResultDiagnostic`, `ResultDiagnosticCount`, `ResultDroppedCount`, `ResultRelease`, `SessionCreate`, `SessionDestroy`); `ldd` lists `libRSLRuntime.so.1`, `libRIBCommon.so.1`, `libRIBShadeop.so.1`, the image libraries and the C and C++ runtimes, and no `libRSLInfo`. The version script and `--exclude-libs` hold on ELF (no libstdc++ instance leaked a State or Texturing name: `Shade_SymbolTable` green).
- **The mutations on ELF** (`export-extra`, `empty`, `leak-state`, the header, the no-exit and the state-ownership ones): `build/mut6.py` failed on its first Linux run on its own parsing (CMake 3.28 writes `add_test([=[name]=] ...)`, 3.x on macOS wrote `add_test("name" ...)`); the script was corrected and its results are recorded in section 21 against the final library, which has more exports.
- The sweep entries and the byte oracle of the Phase 5 tree were not re-run for Phase 6 alone; they run on the final tree of Phase 7 (section 21), where E9 is the only engine change.

## 20. Phase 7: the tests of the first user story and the engine oracle, written first and seen red (T090 to T099b)

Nothing of the Phase 7 API (the shader, instance and evaluation calls of `RSLShade.h`) exists before T100. The tests are registered under `OPENRENDER_052_RED_TESTS` (the gating T107 removes). The oracle needs only the engine and Phase 5's session, so it builds and runs; the seven facade programs compile against the header and fail to link. This section was rewritten after the coordinator's review of the first version (decisions 1 and 2 of that version are withdrawn: see "What the first version got wrong").

**The oracle (T090), `tests/rslshade/oracle/engine_oracle.cpp`.** The engine driven as a hider drives it: `ShadingSystem::find` over a directory resolver (the path route), `bind` with a recording host, a `CShadingContext` on the `CContractServices` double (max grid size 256, the standard spaces as identity, variable lookups answered by the process's `CDeclarations`: see below), the producer's values written into the context's varyings (`u`, `v`, `time`, and `I`, `du`, `dv` when the batch gives them), preset sample keys, `shade(ShaderGlobals, IPointSource)` with `RayType::Camera`, hit mode `Shade`, pass `Full` (`DisplaceOnly` for a displacement). It links `libRSLShade_internal` and `libRSLRuntime`; each shader x format runs in a forked child. The records go to one file (`oracle/oracle_format.h`).

**The presence protocol (the engine's own; decisions 1 and 2, rewritten).** A primitive's `sample()` clears from the `parameters` reference the bits of what it supplies (patches.cpp:509, :820, polygons.cpp:491), `shade()` ORs the shaders' used parameters in before it samples (shading.cpp:1248) and `complete()` fills only the bits still set (S, T, CS, OS, N from NG). The oracle's source (`CBatchSource::sample`) follows it, and the library's batch source (T10x) must do the same:
| field | batch gives it | batch omits it |
|---|---|---|
| `P`, `dPdu`, `dPdv`, `dPdtime` | written, bits cleared | written as zero (the engine has no fill for them), bits cleared |
| `N`, `Ng` | both: both seen as given (both bits cleared). Only `N`: `Ng = N`. Only `Ng`: `Ng` as given, `N` derived from it by `complete()` | neither: `Ng` zero, `N` (0, 1, 0), the engine's degenerate-normal rule |
| `s`, `t` | written, bit cleared | the engine fills `s = u`, `t = v` |
| `Cs`, `Os` | written, bit cleared | the attributes' own colour and opacity, (1, 1, 1) |
| `u`, `v`, `time` | the producer writes them before `shade()` | `u`, `v`: the grid position `i % gridU / (gridU - 1)`, `i / gridU / (gridV - 1)` (0 for a dimension of 1), 0 for a point set; `time` 0 |
| `I`, `du`, `dv` | written before `shade()` and named by `IPointSource::providedParameters()` (E9): shown as given | the engine's own: `I = P` at ray depth 0; on a grid `du`, `dv` of the footprint rule (`shading.cpp` grid branch); a point set has none: 0 |
| `sampleKey` | the caller's (decision 3, confirmed) | `mix(seed, batchId, index)`; the batch key `mix(seed, batchId)` |
Open for approval inside decision 1: `u`, `v` omitted = the grid position (the engine has no fill for them: the producer writes them before `shade()`).

**What the first version got wrong, and the two causes.** The first oracle's `sample()` ignored the `parameters` reference, so `complete()` overwrote the batch's `s`, `t`, `Cs`, `Os` and `N`: "one normal slot" and "the `.slo` does not show `s`, `t`, `Cs`, `Os`" were that one defect. The second cause was the harness: the contract double's variable table gives its variables no usage markers, so under `.rslo` (whose loader builds a shader's used-parameter mask from them) the mask was nearly empty and `complete()` filled nothing, while `.slo` carries its mask from the compiler. With the process's `CDeclarations` answering `retrieveVariable` (a `retrieveHook` added to the double: additive, default empty) the masks are the same in both formats. Measured for `rsls_presence` (the question asked), with `--masks`:
| shader | `.rslo` `usedParameters` before | `.slo` | both, after |
|---|---|---|---|
| `rsls_presence` | `0x00000000` | `0x02cff47f` | `0x02cff47f` |
| `rsls_anchor` | `0x00000000` | `0x00cc0000` | `0x00cc0000` |
| `easysurface` | `0x00000000` | `0x02470000` | `0x02470000` |
| `screen` | `0x00010400` | `0x024f0403` | `0x024f0403` |
All 39 corpus shaders: 38 differed before, 0 differ after. So there is no engine finding in the masks; the finding is the double's, now fixed in the oracle only (no other test changed).

**E9 (authorised): `IPointSource::providedParameters()`.** Engine change (`contracts/engine-changes.md`, tasks T099b): `virtual unsigned int providedParameters() const { return 0; }`, a mask of `PARAMETER_I`, `PARAMETER_DU`, `PARAMETER_DV` (each tested whole) that `shade()` leaves alone: the grid branch computes `I` and each of `du`, `dv` only when not named, and the point set's `I` at depth 0 likewise; the span path (ray hits) and every hider are untouched. Test first: `ShadingContract_PointSourceProvided{Interp,Jit}` (a grid and a point set; nothing, all three, and each alone provided; `I`, `du`, `dv` read back from the context). Red: the program did not build (`only virtual member functions can be marked 'override'`: `IPointSource` had no `providedParameters`). Green: both backends pass, together with `-L 'shading_contract|architecture|shading_system|shading_parity'`, 1682 of 1682 on macOS. **Neutrality is not yet proved** (T108a: the byte oracle, 1144 scenes, both platforms, at the phase end).

**What the oracle measured (Release, JIT on, macOS), with the corrected source.** 312 records = (35 surfaces + 4 displacements) x 2 formats x {16 x 16 grid, 64-point set} x {defaults, one set of non-default parameters}: 312 ok, 0 crashed, 0 load failures. Two runs write the same file (`sha256 06c4958d...e2ff`, 1,224,296 bytes); `Shade_OracleDeterministic` (a subset, two fresh processes) passes. The presence rules above were checked against the oracle by a scratch script over every field, given and omitted, in both formats and both shapes (0 mismatches) before any facade existed. Every field the batch gives is now shown in both formats, `Cs`, `Os`, `s`, `t`, `du`, `dv` and `I` included.

**NaN and zero outputs, reduced to one cause (item 4).** `screen` returning all zeros under `.slo` is gone (it was the missing markers). The 960 NaN values of `easysurface` under `.slo` (non-default set, grid 768 + set 192) persist, and are one cause, shown by measurement: `falloff` alone makes them (`--set=falloff=0.5625`: NaN under `.slo`, finite under `.rslo`; `falloff=2` or `3`: finite in both, but different: `.rslo` 0.18 = `Cs * Ka`, `.slo` 0.742 and -0.316). The shader computes `pow(I.N / (I.I * N.N), falloff)`, with `I.N < 0` for a surface facing the camera. The interpreter's `pow()` (`POW2EXP`, scriptFunctions.h:210) returns 0 for a base <= 0; the JIT's `op_pow` (rslOps.cpp:423) is a raw `powf`, which is NaN for a negative base and a fractional exponent. A real render gives this input (front-facing surface, fractional `falloff`), so it is an engine difference between the formats, not an artefact of the oracle, and not caused by the library. Parity is facade against the oracle in the SAME format, so the same code gives the same bits; `Shade_EngineParity` therefore compares NaN bitwise only for `easysurface` `.slo` with the non-default set, counts the values it compared that way, and fails on a NaN in any other record. Not fixed here; for the coordinator to file.

**The tests (T091 to T098), each with what it pins and its red reason.** All red reason: "the program compiles against `RSLShade.h` and fails to link: `_orRslsShaderLoadFile`/`LoadMemory`, `_orRslsShaderParameter(Count)`, `_orRslsInstanceCreate`/`SetFloats`/`Release`, `_orRslsEvaluate` are undefined (the API of Phase 7 is not implemented)"; each program built alone with `cmake --build build --target <t> -j4`, and a full `cmake --build build -j4 -- -k` fails in exactly these seven targets and no other.
| test | target | pins |
|---|---|---|
| `Shade_OracleRecord` (fixture), `Shade_OracleDeterministic` | `rslshade_engine_oracle` | the oracle file, and that the oracle equals itself (green now) |
| `ShadingContract_PointSourceProvided{Interp,Jit}` | `test_shading_contract_point_source` | E9 (green now, red first as a build failure) |
| `Shade_CompileAndRun` | `rslshade_test_compile_and_run` | US1 scenario 1, SC-003: compile in memory (`libRSLCompile`), load bytes, bind, 16 x 16 grid equals the oracle bit for bit in each format; `TMPDIR` and the working directory are two empty scratch directories and both stay empty |
| `Shade_ParameterRerun`, `Shade_EditLoop`, `Shade_Displacement`, `Shade_CompileErrorNoLoad` | `rslshade_test_phase7` (one mode each) | a set parameter changes the next run with no reload, and an unknown name, a wrong type and an output are refused with records; the same logical name loaded with changed bytes runs the new code (constants known to the test) and the first bytes again run the first code, earlier handles keep theirs; displaced `P`, `N` equal the oracle and the points moved; a compile error gives records naming the symbol and no object, the runtime library is called 0 times for it, and a good source after it still runs |
| `Shade_EngineParity` (`parity`), `Shade_Limits_Oversized` | `rslshade_test_engine_parity` | every surface and displacement of the oracle file x {.rslo, .slo} x {grid, set} x {defaults, non-default}: facade equals oracle bit for bit, the values compared are counted per type and format (NaN ones separately, only the one accepted case), 0 differing; an oracle record that crashed is counted and listed, never compared. The independent anchor `rsls_anchor` (`Ci = Cs * 2 + (0.25, 0.5, 0.125)`, `Oi = Os * 0.5`) is also compared with values computed by hand. The oversized half: `maxGridSize` points run, `maxGridSize + 1` and 0 points are `BAD_ARGUMENT` with a record, outputs untouched, the instance usable afterwards |
| `Shade_ParametersEqualCompiler` | `rslshade_test_parameters` | FR-014: each shipped shader, each format: name, type, array size, output flag, space, default floats (bit for bit) and strings equal the compile-time metadata of libRSLCompile |
| `Shade_PresenceDefaults` | `rslshade_test_presence` | the protocol table: 20 cases x formats x shapes; hand values for what a batch gives and omits, the engine's range for an omitted `du`/`dv`, and facade == oracle in every case |
| `Shade_EditLoopMemory` | `rslshade_test_edit_loop_memory` | SC-007: 1,000 load/instantiate/evaluate/release iterations per format with alternating bytes; resident growth from iteration 200 to 1,000 under `--growth-kb=4096` (measured at T108, never raised) |
| `Link_ShadeCompileRuntime` | `test_link_shade_compile_runtime` + `check_shade_compile_runtime.cmake` | FR-003, SC-008: a program that calls libRSLCompile and libRSLShade; `otool -L`/`readelf -d`: it loads both, libRSLShade loads libRSLRuntime, none names libRSLInfo |

Compile-only corrections: `loader_support.h` needs the compiler's public include directory in the oracle; `tests/link/CMakeLists.txt` cannot test `TARGET libRSLShade`, the option alone gates it; `contract_services.h` gains the `retrieveHook` (additive, default empty); Phase 5's `test_api.cpp:155` needed a `uint32_t` cast for GCC 13 (`-Werror=extra`: an enumerator and `0u` in one conditional), found by the Linux build. No assertion was changed.

**Decisions for the coordinator at T099a (rewritten):** (1) the presence protocol table above, with `u`, `v` omitted = the grid position (0 for a point set) open; (2) `I`, `du`, `dv` through E9 (given: shown; omitted: the engine's own, so `Shade_PresenceDefaults` has no closed form for an omitted `du`/`dv` on a grid and checks the engine's range and facade == oracle); (3) the NaN case above, one cause, compared bitwise only for that one record family; (3, 4, 5 of the first version, confirmed): the sample-key rule, the stride rule (floats; 1 for `sampleKey`; 0 for one value for all points), `Shade_EditLoopMemory`'s first bound of 4096 KiB.

## 21. Phase 7: the first user story, implemented (T100 to T109)

**What was written** (all under `src/libshader/shade/`, hidden visibility, no environment, no exit, no stdio: `Shade_NoExitGrep` 20 files, `Shade_NoEnvironment` 20 sources):
- `api/load.cpp` (T100): `orRslsShaderLoadFile`/`LoadMemory`. The bytes are copied; the format is stated or read from them (`#!version` is `.rslo`, the bitcode magic or its wrapper is `.slo`) and must agree with what is stated; the `.rslo` stamp is read and checked by the library itself (`formatVersionReadable`; no stamp is `BAD_ARGUMENT`, a newer MAJOR `UNSUPPORTED`); a `.slo` in a JIT-less build is `UNSUPPORTED`; E6/E7 run under the session's services; the content hash folds the bytes with `mix`; the description is adopted (E8) into one `ShadingSystem` per loaded shader; a type other than surface, displacement or light is refused. Destruction order: instances (each holds a reference), the system (the description), the module, the session reference.
- `api/parameters.cpp` (T101): the list is the engine's own `CShader::parameters` (colour as three floats; arrays with `arraySize` 0 for a scalar).
- `adapter/shadeServices.{h,cpp}` (T102): one adapter per session, shared by every slot: the 29 globals from `CDeclarations`, the session's limits, the preview camera, the standard coordinate systems (the instances' own "shader" and "light" transforms, the batch's "object" and "world"), filters, global ids, shadeop operands over the session's directories (`CShadeopRegistry`), `tracer()` null; the host-answered members answer "unavailable" until Phase 8.
- `api/instance.cpp` (T103): `ShadingSystem::bind` with a private `CXform`, the key (explicit, else `mix(seed, content hash, role, ordinal)`), the refusals of c-api.md naming both sides, the values applied by the engine's own parameter-list rule and kept in order for a re-bind, the in-use flag, `orRslsInstanceSetTransform` as a re-bind that keeps the key.
- `adapter/batchSource.{h,cpp}` (T104): `validateBatch()` and the `IPointSource` that follows the engine's presence protocol (section 20).
- `api/evaluate.cpp` (T105): validation before the engine sees any of the batch, the slot pool (`maxConcurrentEvaluations`; a caller beyond the slots waits), the producer's writes (u, v, time, keys, and I, du, dv when given: E9), `shade(ShaderGlobals, IPointSource)` with `RayType::Camera`, hit mode `Shade`, pass `Full` or `DisplaceOnly`, and the outputs copied out (Ci, Oi; the displaced P, N).
- `RSLShade.hpp` (T106): `Shader`, `Instance`, `Parameter`, `BindOptions`, `Batch`, `Outputs`, `Evaluation`, `Session::loadFile`/`loadMemory`/`evaluate`; a wrapper span shorter than the points read is refused before the C call; the handles keep the session's state alive.

**Decisions and deviations (each listed for the coordinator):**
1. **Not in this version, refused with `OR_STATUS_UNSUPPORTED` and a record:** evaluating a light (`what.light`), a scene (`what.scene`) and named output parameters (`OrRslsOutputs.extra`; T105 listed them: reading an output parameter after `shade()` needs the executing shader's locals, which the engine releases inside `shade()`; Phase 9's light probe needs the same access and will bring it). The scene functions are declared in the header and not yet defined, so they are not exported.
2. **The stride rule is "0, or at least the width"** (data-model.md said "the field's width"): a padded layout is a stride above the width; below it, or a stride with no data, is refused. Where it is checked and tested: `validateBatch()` and `checkField()` in `adapter/batchSource.cpp`, before any array is read; `Shade_BatchFields` (`test_engine_parity.cpp`, mode `fields`) puts every array at the end of a guard page and runs: a stride of 4 (padded) and 0 (one value) give the packed result; refusals (`BAD_ARGUMENT`, a record naming the member, outputs untouched): P stride 2, Cs stride 1, N and sampleKey with a stride and no data, P with no data, `numPoints` 0, `numPoints` 0xFFFFFFFF, `numPoints` 257 (maxGridSize + 1), a grid of 0x80000002 x 2 (4 modulo 2^32, so the 64-bit product is what refuses it) and shape 9; afterwards the instance runs as before. `Shade_Limits_Oversized` covers `maxGridSize`, `+ 1` and 0 against `rsls_anchor`. Two mutations of `validateBatch` (no stride checks; no size limit and a 32-bit grid product) make `Shade_BatchFields` fail (stride cases: status 0 and the outputs written; the huge `numPoints` case: a bus error at the guard page) and `Shade_Limits_Oversized` fail; both were reverted.
3. **The sample key** is `{full = path = key, pixelSampleIndex = -1, kind Cell}` for every point: with a zeroed key (`pixelSampleIndex` 0, `path` 0) the engine's `drawSubstream()` draws from `path` and every point and every batch drew the same numbers (found by `Shade_PresenceDefaults`' sampleKey case; the oracle had the same defect and was corrected the same way).
4. **The services' camera** is the header's documented default (`dxdPixel` 1/256, `imagePlane` 1, clipping `C_EPSILON` to `C_INFINITY`, world bound ±1): the oracle's double was changed to answer the same (its own were 1, 1, 0.01, 1e30 and ±10). A point set is shaded as `gridU = numPoints`, `gridV = 1` in both.
5. **The "object" space of a batch with `objectToCamera` all zero is the identity** (c-api.md; a first version answered "no object" and was reverted at the review): the adapter answers Found with the identity, and the oracle's double does the same (`CContractServices::objectIdentity`, default false: every other test of the double is unchanged).
6. **Test support:** `facade_support.h`'s `instantiate()` binds with `instanceKey = 1`, the key the oracle's host gives its instance, so that `random()` is the same whichever instance of a loaded shader it is; `-Wsuggest-override` is not set on the library's objects (the engine's `shader.h` overrides without the keyword).
7. **Tests added** beyond T090 to T098: `Shade_BatchFields`, `Shade_CxxWrapperRun` (the wrapper end to end: load, instantiate, set, evaluate spans, the span refusals, handles that outlive their session object and move), `Shade_EditLoopMemory_LoadOnly`.

**Found, and for the coordinator:**
- **`space` (the red test of the first T109 report), resolved by E10.** 23 parameters of the shipped lights and shaders have a default written in a named space (`shader`, `world`); the engine's `.rslo` loader parsed and dropped it, so `OrRslsParameter.space` was `""` against the compiler's `space`. E10 (contracts/engine-changes.md; about 20 lines, no format change, `CVariable` untouched): `CShader::parameterSpaces`, a name-to-space side table that the `.rslo` loader fills from what `rsloVectorIn` already parses and only the library reads; a `.slo` has none (its metadata carries no space, and the compiler's is `""` too). `Shade_ParametersEqualCompiler` is green: 112 shaders, 628 parameters, the spaces included. Neutral: the byte oracle and the sweep (below).
- `CVariable::numFloats` of an array is the array's total (16 for `float Csmx[16]`), not the item's: the first parameter list multiplied it by `numItems` and gave 256 floats; fixed (the list uses the type's channels times the items).
- The engine ignores a zeroed `SampleKey` (item 3 above), and `shade()` ignores `du`/`dv`/`I` unless E9's `providedParameters()` names them: both are now stated in the header.

**Findings for the maintainer (not fixed here, not filed):**
- `op_pow` (rslOps.cpp:423) is a raw `powf`; the interpreter's `POW2EXP` (scriptFunctions.h:210) returns 0 for a base <= 0. So `easysurface` differs between formats: NaN under `.slo` with a fractional `falloff`, and 0.18 against 0.742 or -0.316 with `falloff` 2 or 3.
- `rendererServices.h:368` rescales `time` as `time * invShutterTime + shutterOpen` with `invShutterTime = 1 / (close - open)`. For a shutter of 2 to 6 a shader sees 2 to 2.25, where RISpec's `time` runs 2 to 6. The library's adapter mirrors the engine's rule (`CShadeServices::invShutterTime`), so the oracle and the library agree, and both inherit it.

**Results, macOS (Release, JIT on).**
- `Shade_EngineParity`: 312 cases compared, 0 differing: surface `.rslo` 140 cases / 134,400 values, surface `.slo` 140 / 134,400, displacement `.rslo` 16 / 15,360, displacement `.slo` 16 / 15,360; 960 NaN values (the one `pow` case of section 20) compared bit for bit; no crash in the oracle; every group of the build present and fully compared (the tightening you asked for).
- `Shade_PresenceDefaults` 80 cases (20 x 2 formats x 2 shapes), `Shade_CompileAndRun`, `Shade_ParameterRerun`, `Shade_EditLoop`, `Shade_Displacement`, `Shade_CompileErrorNoLoad`, `Shade_CxxWrapperRun`, `Link_ShadeCompileRuntime`, `Shade_BatchFields`, `Shade_Limits_Oversized`, `Shade_OracleDeterministic`: green.
- With the gating removed, `OPENRENDER_052_RED_TESTS` OFF, a full rebuild, E10 and the review's changes in: `ctest -L 'rslshade|link|architecture|common|shading_contract|shading_system|shading_parity|libshader'` 1795 tests, all passed (one skipped, `LibShader_Format_rslo_lower_minor`, as before); `-L rslshade` 29 of 29 (`Shade_ParametersEqualCompiler` and `Shade_InstanceKeyRule` included); G2, `TestTmp_NoRawTmp` and `Common_StateOwnership` green; G0: the cache shows OFF and `grep -rn 'if(OPENRENDER_052_RED_TESTS' tests src CMake CMakeLists.txt` finds nothing.
- **SC-007 (T108), measured:** `Shade_EditLoopMemory`, 1,000 load, instantiate, evaluate, release iterations with alternating bytes, resident growth from iteration 100 to 1,000: `.rslo` 0 KiB, `.slo` 432 KiB; the load-only variant: `.rslo` 0 KiB, `.slo` 352 KiB. The bound stays **4096 KiB** (more than twice the larger figure; the compiler's own growth is not in this loop: the bytes are compiled once), and it is never raised.
- **E9's and E10's neutrality (T108a), macOS:** the byte oracle `--check base --case A --jobs 2`, once after E9 and again on the final tree with E10: 1144 renders (1144 scenes), 0 differing each time (237 s); the determinism sweep 1028 of 1028 each time; `-L 'shading_contract|architecture|shading_system|shading_parity'` 1682 of 1682 at the E9 step and inside the 1795 above after the library.

**Results, Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`; the final tree, E10 and the review's changes in: 8283 files synced and verified).** An earlier run of this tree failed at the build on one GCC error (`memset` of the non-trivial `SEvaluationMatrices`, value-initialised since; the Mac's clang does not flag it); the final build has no warning. `-L rslshade` 29 of 29 (`Shade_ParametersEqualCompiler` and `Shade_InstanceKeyRule` included); `-L link` 13 of 13; `-L architecture` 51 of 51; `-L 'shading_contract|shading_system|shading_parity'` 1631 of 1631; G2, `TestTmp_NoRawTmp` and `Common_StateOwnership` 5 of 5; the byte oracle 1144 renders, 0 differing; `Shade_SymbolTable`: 23 exports, all `orRsls*`, its three mutations red, the headers' four (each in both modes), `Shade_NoGit`, `Shade_NoEnvironment`, `Shade_NoExitGrep` and `Common_StateOwnership`'s dropped-append mutation red, every unmutated run green; `ldd` shows no `libRSLInfo`. The determinism sweep (the final Phase 7 tree, `-j2`, three chunks): 350 of 350, 350 of 350 and 328 of 328, 1028 of 1028. The everyday run (`-LE 'determinism-sweep|gi_determinism_long'`, 3404 tests, chunks of 200 at `-j2`): 3403 of 3404, the one failure being `TextureTile_RenderByteIdentical`, GitHub #45, which fails on Linux on the starting tree too (spec 048's closing validation lists it in the starting tree's failing set); nothing this spec touches changed it.

## 22. Phase 8: the tests of the host services and the textures, written first and seen red (T110 to T118)

Written first, registered only under `OPENRENDER_052_RED_TESTS` (`tests/rslshade/CMakeLists.txt`, the block at the end; T123 removes the gating). A red-evidence configure (option ON), the gated targets built one at a time (`cmake --build build --target <t> -j4` through `cpujob`: `rslshade_engine_oracle`, `rslshade_probes`, `rslshade_test_services`, `rslshade_test_textures`, `rslshade_test_no_tracer`, `rslshade_test_globals_mirror`; every one built clean, no warning), then `ctest -L us2 -j2`; then the option OFF again (`ctest -L us2 -N` lists 0 tests, G0's gating is the one block). Where the host answers nothing yet (T119 and T120 are not written), the adapter still answers "unavailable" to `getAttribute`, `getMessage` and `textureSystem()` as Phase 6 left it, so a red test fails by its first assertion and says which.

**The probes (T110), `tests/rslshade/shaders/rsls_probe_*.sl`, ten shaders.** `attribute`, `option` and `rendererinfo` (one source each: the destination kind is a parameter, float, colour, matrix or string, and the shader writes `ok`, the value and whether the destination was left alone into Ci and Oi), `message_surface` and `message_disp` (a surface that asks the displacement of its object, and a displacement that asks the surface), `shadername`, `matrix` (`transform(space, "current", p)`), `texture` (colour or float lookup), `environment`, `trace` (`trace()` and `transmission()`). `.rslo` and `.slo`. The shader `transform("object", ...)` of the task text is the `matrix` probe with `space = "object"`. They compile into `build/tests/rslshade/probes` (gated target `rslshade_probes`), **not** into `tests/rslshade/shaders`' build directory: that directory is in `RSLS_ALL_SHADER_DIRS`, the corpus of the oracle and of `Shade_EngineParity`, and a probe that asks the host would join the corpus with no host in the oracle.

**The oracle gained two options (not behaviour):** `--string=<name>=<value>` (a string parameter) and `--texture-dir=<dir>` (a texture system of the engine's own over that directory, the contract double's `textureSystemValue`, default null: every existing test is unchanged). The oracle is what the texture and ray tests compare with.

**The tests, what each pins and why it is red (counts are failed assertions of the first red run, `build/052-logs/p8-red2.log`).**

| test | pins | red reason |
|---|---|---|
| `Shade_Services_Attribute`, `_Option`, `_RendererInfo` (28 each) | a stored float, triple, matrix and string reaches the shader, in both formats; the host is asked once per call with the right scope, name and expected type; a status NOT_FOUND from the host and a table with no `getAttribute` both leave the destination untouched; the engine's one warning for a missing service is one record over the run | the host is never asked (0 calls): the adapter answers "unavailable" |
| `Shade_Services_Matrix` (9) | a host-named system applies as the engine applies it (scale and translation, the point (1, 2, 3) is (12, 26, 42)); `current`, `camera`, `world`, `object`, `shader` are answered by the library and never asked of the host; an unknown name and a table with no `getMatrix` are the identity, the host asked for the unknown name | the host is never asked for `myspace` or the unknown name; and the `.slo` shows the identity for `world`, `object` and `shader` where the `.rslo` is right: see the finding below |
| `Shade_Services_MatrixMotion` (2) | a system with a shutter-close key blends the two at each point's shutter fraction, `from * (1 - t) + from1 * t` (t = 0, .25, .5, .75, 1 over the points) | 51 of 64 points show the shutter-open key (the 13 with t = 0 are right) |
| `Shade_Services_Message` (4) | `displacement("Km")` in a surface and `surface("Kd")` in a displacement read the other instance's parameter; an unknown name, no displacement bound and `atmosphere()` are "not found" with the destination untouched | the two found cases give "not found": the adapter answers "unavailable" to `getMessage` |
| `Shade_Services_ShaderName` (2) | `shadername()` and `shadername("displacement")` name the bound shaders; with no displacement bound the second is not the displacement's | both are `""` |
| `Shade_TypeMismatch` (16) | a string stored for a float, four floats for a colour, a matrix for a colour, seventeen floats for a matrix, a number for a string: the host is asked, the destination is untouched, the builtin returns 0, and the engine's one warning for a refused type is a record (and not the missing-service warning); a float stored for a float is taken (the control) | the host is never asked; the refusal reads as an unavailable service |
| `Shade_Services_Reentry` (10) | from inside a host callback, `orRslsInstanceSetFloats`, `orRslsShaderLoadMemory`, `orRslsInstanceCreate`, `orRslsSessionCreate` and `orRslsEvaluate` return OR_STATUS_ERROR with a record naming the callback, releases are refused and the handles stay valid, the outer evaluation goes on and gives the host's value, and a call from another thread is not refused | the callback never runs (the host is never asked) |
| `Shade_MatrixMirror`, `_MutateInternal`, `_MutateC` | `MatrixAnswer` (`serviceTypes.h`) and `OrRslsMatrixAnswer` (`RSLShade.h`) member by member through `src/libshader/shade/public/matrix-mirror.txt` (the model is `Compiler_MetadataMirror`: an unreadable input, an empty map and a struct with no member are FATAL_ERROR; `kind` is internal-only, `structSize` and `hasShutterClose` C-only); the two mutation runs add a member to either side and must fail with the check's own text (`PASS_REGULAR_EXPRESSION`) | **green on arrival**: the structures exist; the red proof is the mutation runs (each fails with "the ... member 'extraMember' has no entry in the map") |
| `Shade_GlobalsMirror` | the library's declarations yield 29 globals, whose order and `entry` equal the `VARIABLE_*` constants READ AT TEST TIME from `src/common/rendererc.h` (the one independent anchor: the failure text says "ORDER (anchor: rendererc.h VARIABLE_*)"), and whose type, container, item and float counts equal what each `declare("name", "type", ...)` line of `src/ri/state/declarations.cpp` says, parsed with `parseVariable` | **green on arrival**: Phase 6 compiled the same source. Not mutation-run here (a mutation of `declarations.cpp` would be a change in the renderer's table too); see "open" below |
| `Shade_TextureFile` (36) | the host's `resolveTexture` path gives the engine's own lookup bit for bit (the oracle over the same directory) for PNG 8 and 16 bit with 1 to 4 channels and an RGBE float file, in both formats; `resolveTexture` is asked | the lookup is the substitute (the adapter's `textureSystem()` is null) and `resolveTexture` is never asked |
| `Shade_TextureMemoryParity` (72) | the same pixels through `describeImage`/`readImage` equal the file's result bit for bit, described and read once | as above |
| `Shade_TextureNameStable` (8) | a name is read once per session (changed pixels under the same name are not seen); a new name sees them; a new session sees them | the image is never read |
| `Shade_TextureMissing` | a texture nobody has gives the engine's substitute (the oracle's) and a record naming it, at most one per evaluation and at least one over the run (the engine says so once per name per process) | **green on arrival**: the engine's own "failed to open" path is the same with no host |
| `Shade_TextureEnvMemory` (2) | an `environment()` of a name the host holds only in memory: one record of category TEXTURE naming `OR_RSLS_FEATURE_ENV_MEMORY`, status OK, the shader sees the oracle's substitute | no such record |
| `Shade_NoTracer` | `trace()` and `transmission()` are misses and equal the oracle's run with no tracer, in both formats, with the engine's record "provide no tracer" once per kind per process; a host table with a non-NULL `reservedRays` member is OR_STATUS_BAD_ARGUMENT with a USAGE record naming `reservedRays`, and `OR_RSLS_FEATURE_RAYS` is not offered | **green on arrival**: Phase 5 (`session.cpp`) already refuses the member, and the engine already treats rays as misses |

Every texture mode also asserts that `TMPDIR` and the working directory, two empty directories made for the run, are empty at the end (SC-003: the library creates no file; the fixtures live in a third directory).

**Findings and decisions for the coordinator.**
1. **`.slo` and the named spaces.** `Shade_Services_Matrix` shows the `.rslo` taking `world`, `object` and `shader` from the batch's and the instance's matrices (and failing only where the host is not asked), while the `.slo` of the same probe returns the point unchanged. Everything in the library's `getMatrix` for those names is shared, so this is the `.slo` path of `transform(space, "current", p)` (the engine's JIT) not reaching the adapter's answer for those names, or constant-folding them. It is a defect of Phase 6's `getMatrix` or of the engine, to be found at T119; the test pins the contract (both formats equal) and is not weakened. If the engine's JIT turns out to differ from the interpreter here, the right fix is the engine's, and that is an engine change for the maintainer.
2. **`T116` says OR_STATUS_UNSUPPORTED naming `OR_RSLS_FEATURE_RAYS` for a non-NULL `reservedRays`.** The header and Phase 5's `Shade_ApiStructSize` (approved) say OR_STATUS_BAD_ARGUMENT, USAGE, naming `reservedRays`. `Shade_NoTracer` pins what is approved and implemented; tasks.md T116's wording is the one to correct, or the code to change if the maintainer prefers UNSUPPORTED.
3. **The expectation of a `point` value set in `Shade_Services_Matrix`.** c-api.md "Space of the values": a point set through `orRslsInstanceSetFloats` is in the instance's `shader` space and is stored in camera space, so the `shader` case sets (1, 2, -97) for a translation of 100 to read camera (1, 2, 3). The first version of the test forgot it and expected the wrong thing (it showed 203): corrected before the red run was recorded.
4. **`rslshade_probes` is outside `RSLS_ALL_SHADER_DIRS`** (above); T110's text puts the sources in `tests/rslshade/shaders/`, which they are.

Open: `Shade_GlobalsMirror`'s mutation run (a copy of `rendererc.h` with two constants swapped, passed with `--rendererc=`, fails with the ORDER text: to run at T123 with the test), and the Linux results of Phase 7's final tree (sweep chunk 1 of 3 passed 350 of 350; the rest and the everyday run are running).

## 23. Phase 8: the host services and the textures, implemented (T119 to T124)

**The `.slo` finding of section 22 (the coordinator's item 1), traced with orender.** Four scenes (`build/052-logs/orx/`: a named `CoordinateSystem` and `"world"`, the three-argument `transform(space, "current", p)` and the two-argument `transform(space, p)`, each as `.rslo` and `.slo` through `Attribute "shade" "shaderformat"`), the 16 x 16 pixel at the centre compared between formats:

| scene | `.rslo` | `.slo` |
|---|---|---|
| three-argument, space in a string PARAMETER (`myspace`) | (20, 6, 142) | (2, 5, 7) and the engine says `Unknown coordinate system: space` |
| two-argument, space in a parameter | (0, 4, 0) | (2, 5, 7), the same message |
| three-argument, literal `"world"` | (15, 0, 134) | (15, 0, 134) |
| two-argument, literal `"world"` | (0, 11, 0) | (0, 11, 0) |

So the difference is the engine's, not the adapter's: **under the JIT a string VARIABLE used as a space name is read as the variable's own name** (`transform(space, ...)` looks up the space called "space"), where the interpreter reads its value; literals agree. Recorded for the maintainer (not fixed, an engine JIT defect; nothing in this spec depends on it). The approved probe change: `rsls_probe_matrix_lit` has the spaces as literals (a `which` selector) and runs in both formats; the variable form `rsls_probe_matrix` stays as `.rslo` only. `Shade_Services_Matrix` pins the host's and the library's matrices in both formats.

**A second engine fact found while writing `Shade_Services_MatrixMotion`.** `transform("myspace", "current", p)` of a UNIFORM point `p` is one uniform result, computed once at the first point's shutter fraction, so a moving system is not blended per point for it (the engine's design: the macros run once for a uniform operand). The probe's `p` is therefore `varying`; a shader that transforms a uniform point in a moving system gets the shutter-open value at every point. Not changed.

**What was implemented.**
- `adapter/shadeServices.cpp` (T119): `getAttribute` (the host's, one request per call, `Unavailable` with no member or a throw, `NotFound`/`TypeMismatch`/`Unavailable` mapped, the answer copied into the answer's own storage: at most 16 floats or one string pointer; the host's strings stay the host's, valid until the evaluation returns); `getMessage` and `getShaderName` answered by the library from the attributes the evaluation binds (`SEvaluationMatrices::attributes`, set in `evaluate`), with the renderer's own `TypeMismatch` rules (a parameter shape looked up first, `destBytes`); `getMatrix` asks the host for every name the library does not answer itself (shade time and bind time, a thread-local store keeps the answer's matrices alive; no member: `Unavailable`; the host's shutter-close key becomes `from1`/`to1`). Where the library is stricter than the renderer, so that a destination is never written past: a float or string destination takes `count == 1` (c-api.md rule 5).
- `adapter/textureHost.{h,cpp}` (T120): one `CTextureSystem` per session (`numThreads` = the slots, `maxMemory` = `textureMemory` or the renderer's default 20,000,000, **`diskCacheEnabled` false**, `loadMutex` null = the system's own; nothing the library holds around a lookup calls `handle()`); `provideImage` (describe, validate, read once into a thread-local buffer), `locate` (an image the host holds in memory used as an environment or shadow map: one `OR_RSLS_CAT_TEXTURE` record naming `OR_RSLS_FEATURE_ENV_MEMORY` and the substitute; else `resolveTexture`; else the name as a path). **The description is checked before anything is allocated or `readImage` is called:** width or height 0 or above INT_MAX, channels outside 1 to 4, an unknown sample type, a pixel count or a level-0 byte count (64-bit arithmetic) above `kMaxHostImageBytes` (1 GiB) are refused with one TEXTURE record naming the image (`Shade_TextureAbsurdImage`: nine descriptions, `readImage` never called, the substitute).
- The callback guard (T121), where each rule is: **(1)** `CHostCallbackGuard` (`api/internal.h`, `api/diagnostics.cpp`) is a thread-local depth counter; every call into the host's table (`getAttribute`, `getMatrix`, `resolveTexture`, `describeImage`, `readImage`, all in `adapter/`) and every diagnostic callback runs inside one. **(2)** `CCallScope::refuseReentry(entry)` is the FIRST statement in the `try` of every entry that can take a lock or change state: `orRslsSessionCreate` (`api/session.cpp:118`), `orRslsSessionDestroy` (`:239`), `orRslsShaderLoadFile` and `LoadMemory` (`api/load.cpp:205`, `:237`), `orRslsShaderRelease` (`:261`), `orRslsInstanceCreate` (`api/instance.cpp:182`), `SetFloats`/`SetStrings` (`:254`), `SetTransform` (`:329`), `orRslsInstanceRelease` (`:382`), `orRslsEvaluate` (`api/evaluate.cpp:127`) and, new, `orRslsShaderParameter`; it runs before the argument checks, before `isSession`, before `CCallScope` is constructed and before the session's `engineMutex`, the engine's `lock`, a slot or the arena are touched, so a callback that re-enters cannot wait for a lock the outer call holds. The status-free readers take no lock and stay allowed. **(3)** A host callback that throws is caught at the adapter (`catch (...)` around each of the five calls), answered as unavailable or failed, with one `OR_RSLS_CAT_SERVICE` record: nothing unwinds through the C library (`Shade_Services_Throwing`, `Shade_TextureHostThrows`). The C++ wrapper's trampolines already did the same (Phase 5/7); T122 found `HostServices`, `PreviewSettings` and the reserved-ray check already in `RSLShade.hpp` (the wrapper has no ray member to refuse), so nothing was appended.
- **E11, an engine change found by a flake** (`contracts/engine-changes.md`): `Shade_TextureNameStable` failed once on `.slo` ("a new name did not see the new pixels") and not again in several runs. Cause: the engine keys the parameter-list lookups (a call site's texture handle, `plHash`/`jitPlHash`), the last shader key and the shader-key cache by an instance's ADDRESS; the renderer frees no instance while its contexts live, a library does, and malloc reuses the address, so a new instance took the stale entries (wrong pixels; with a destroyed texture system, a dangling handle). `CShadingContext::forgetShaderInstances()` drops them; the library retires each freed instance's address (`SEngine::retired`) and a context forgets the retired addresses when an evaluation takes it, before it runs anything. `Shade_TextureInstanceReuse` (200 instances over one session, each reading a texture of its own name) pins it, and **with the call disabled it fails** (98 of 200 and 100 of 200 instances saw another instance's texture, `.rslo` and `.slo`, and `Shade_TextureNameStable` fails on `.slo` with the first run's message); restored, it passes. The renderer never calls it.

**Tests (T123).** With `OPENRENDER_052_RED_TESTS` ON: `-L us2` 22 of 22 (three consecutive runs). The gating was then removed (no `if(OPENRENDER_052_RED_TESTS` is left in `tests` or `src`; the option stays declared for later phases), the option OFF, and the whole tree rebuilt (`cmake --build build -j4`, no warning): `-L rslshade` 54 of 54 (the 22 of this phase, `Shade_EngineParity_FilledHost` and `Shade_CompileAndRun_FilledHost`, which run the parity and compile-and-run tests with `RSLS_TEST_FILLED_HOST=1`: every session of the program gets a host table whose five members answer "not found" to everything, and stay green), `-L link` 13 of 13, `-L architecture` 51 of 51, `-L texture_only` 4 of 4, `-L texture_tile` 22 of 22, `-L shading_contract` 108 of 108, G2 (`Shaders_BytesUnchanged|ShaderCompilerImmutability|Compiler_Bytes137`) 3 of 3, `TestTmp_NoRawTmp` 1 of 1.

**E11 reviewed: the list of retired addresses is bounded (the coordinator's correction).** `SEngine::retired` was cleared only when every context that has a shading context had seen all of it, so a burst that opened several slots followed by single-threaded create/release churn left the idle contexts behind for ever: the list grew for the life of the session, and an idle context woke to (entries x addresses) work. Now `retireInstanceAddress` (under the engine lock) clears the list when it would pass `kMaxRetiredAddresses` (256) and marks every context that is behind `forgetAll`; the taker of a marked context calls `CShadingContext::forgetAllShaderInstances()` (every lookup, the last shader key, the whole shader-key cache) before it runs anything. `Shade_RetiredAddressesBounded` (white box, `rslshade_test_retired`, the seam `retiredAddressCount` of `api/testSeam.h`): 4 slots held together inside the host's `getAttribute` (a probe, `rsls_probe_attr_tex`, that calls `attribute()` and then `texture()`: the barrier is outside the texture lock), 4000 create/evaluate/release cycles on one thread with the list's length checked after every one, then 8 rounds of 4 concurrent evaluations of new instances reading other textures; both formats. Mutations: the bound dropped (`kMaxRetiredAddresses << 20`) fails with `the list of retired addresses reached 4004 (the bound is 256)`, both formats; `forgetAll` never set (the list bounded, the idle contexts never told) fails on `.slo` with `1 of 32 evaluations after the churn saw another instance's texture` in two of three runs (it depends on malloc reusing an address); both restored and green. `Shade_GlobalsMirror_Mutated` closes T123's open item: a copy of `rendererc.h` with the names of `VARIABLE_P` and `VARIABLE_PS` swapped, made at configure time, must fail with `ORDER (anchor: rendererc.h VARIABLE_*)` (`PASS_REGULAR_EXPRESSION`); it does.

**Neutrality of E11 (macOS, the final tree after clang-format of the new files and `shadeServices.cpp`, which was clean before):** the byte oracle `--check base --case A --jobs 2`: 1144 renders (1144 scenes), 0 differing (one run was cut by a SIGTERM at 775 and resumed from its checkpoint). `-L rslshade` 54 of 54 on the rebuilt tree. After the bounded retired list (shading.cpp and shading.h changed again) the oracle was repeated: 1144 renders, 0 differing; `-L rslshade` 56 of 56 (the two new tests), `-L link` 13, `-L architecture` 51, `-L texture_only` 4, `-L texture_tile` 22, `-L shading_contract` 108, G2 3 and `TestTmp_NoRawTmp` 1, all green.

**Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`, the final Phase 8 tree: 8306 files synced and verified).** The first build failed on one GCC error in the new tests, `-Wclobbered` on `fp` around libpng's `setjmp` in `test_textures.cpp` (`FILE *volatile fp` since; clang does not flag it); the rebuild has no warning. `-L rslshade` 56 of 56, `-L link` 13 of 13, `-L architecture` 51 of 51, `-L texture_only` 4 of 4, `-L shading_contract` 108 of 108, G2, `TestTmp_NoRawTmp` and `Common_StateOwnership` 5 of 5, the byte oracle 1144 renders, 0 differing. `-L texture_tile` 21 of 22: `TextureTile_RenderByteIdentical` (#45, the starting tree's Linux failure). The sweep was not run for this phase (the coordinator's decision).

**Decisions the coordinator did not name, for review.** (a) `getMatrix` with no member is `UNAVAILABLE` (c-api.md rule 1: the engine's one warning and the identity) where Phase 6 answered `NotFound` for an unknown name; (b) the library is stricter than the renderer for float and string destinations (above); (c) `resolveTexture` is given `OS_MAX_PATH_LENGTH` (512) bytes; (d) a `FOUND` host answer with count 0 or a null pointer is `NOT_FOUND`; (e) `loadMutex` is the texture system's own, not a session mutex.
