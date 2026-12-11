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

(later phases)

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
