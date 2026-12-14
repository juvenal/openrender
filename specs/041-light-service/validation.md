# Validation record: spec 041 (light service)

Baseline: 84270f42

## Phase 1: setup and baselines

### T001 starting state (2026-12-10)

- `git rev-parse HEAD` is `67e003dd` (the tasks.md docs commit on top of `84270f42`); `git diff --stat 84270f42 -- src tests CMake shaders` prints nothing; `git status --short` was clean at the start of the session.
- `diff CLAUDE.md /Volumes/Projects/Development/CLI/openrender/CLAUDE.md` is empty: both copies carry the identical `## Spec-kit agent rules` section; the worktree copy was followed.
- Present: `tests/support/scopedTempDir.h`, `tests/support/check_no_site_dependency.sh`, `worldDefaultSurface.reset()` in `src/ri/render/rendererContext.cpp` (line 232, in the destructor path, master's `fa62c81b`).
- `.specify/extensions.yml`: the git hooks are `optional: true` auto-commit ones; declined (nothing is committed by the agent).
- `oracle/start-index.txt`: `git ls-files -s -- src tests CMake shaders CMakeLists.txt CLAUDE.md DEVNOTES.md NEWS.md DEVNOTES_DETAILS`, 3533 lines; `oracle/base-tree.sha256` = `c5c1f23f6267848c04a596d6767ee99a0d50cfe0a4c69da1613da5a702c66c9d`.

### T005, T006 tools

- `tools/oracle.py`: copy of spec 058's; `diff` shows exactly three changed lines (docstring spec number, `SPEC` path, scratch prefix `041-oracle-`). `oracle/excluded-scenes.txt` copied unchanged.
- `tools/sync_linux.sh`: copy of 058's retargeted to `openrender-041`; the forbidden list adds `openrender-052` and `openrender-058`; snapshot `build/sync-041`; a `df -k /home` guard (refuses below 2097152 KB) before any transfer. Only those lines differ from 058's copy.

### T002, T003 macOS configure and base build (2026-12-10)

- `~/.claude/bin/cpujob 041-configure cmake -B build -S .` exit 0 (vcpkg auto-detected, shared install dir; JIT ON).
- `~/.claude/bin/cpujob 041-base-build cmake --build build --config Release -j4` exit 0 in one attempt (log `build/041-base-build.log`).
- Linux (T012): `tools/sync_linux.sh` synced 8217 files and verified `manifest.sha256`; `/home` had 9029888 KB free before; configure exit 0 and `cmake --build -j2` exit 0 (GCC 13.3.0, `-Werror`), `/home` 7924992 KB free after the builds and the baselines.

### T004 counts (macOS tree, `ctest -N`)

- `-L '^determinism$'`: 169. `-L '^determinism-sweep$'`: 1028. All tests: 4393 on macOS, 4394 on Linux (one Linux-only test).
- 17 shaders under `shaders/` contain `illuminate` or `solar`; `ambientlight.sl` and `defaultlight.sl` present. `grep -n '^54\. ' CLAUDE.md` is empty. `setClosureFrame` at `src/ri/render/renderer.cpp:866`; `CHider::CHider` at `src/ri/hiders/hider.cpp:27`.
- T083's anchors: `saveLighting` macro at `execute.cpp:58` (the `distant` write at `:81`), `runAmbientLights` write at `execute.cpp:417` (task says `:416`), `callAmbient` / `prepareAmbient` writes at `shading.cpp:2475` / `:2697` (task says `:2474` / `:2696`), `jitIlluminateEnd` write at `shading.cpp:2932`, `jitSolarEnd` at `:3081`, photon hook at `photon.cpp:192` (task says `:191-192`). One-line drifts only; names and sites are as the tasks say.

### T007 / T013 byte oracle baselines (case A), recorded 2026-12-11 with the networks shader directory

- `oracle/base-macos.json` and `oracle/base-linux.json` (+ `base-linux.txt`, host, gcc and date). Both record **1144 scenes**: 1130 `exit 0` and 14 `exit 255`; the failing sets are identical on both platforms, and no `network-*` scene fails.
- The 1144 are spec 058's 1038 scenes plus 106 new ones: 104 `examples/rib/tests/network-*.rib` (spec 034) and two `tests/shading_contract/scenes/sit_nested_*` (spec 060). The 14 `exit 255` scenes are the 14 that fail in spec 058's baseline too (`examples/rib/{bowl,bunny,gumbo,killeroo,teapot,vasegallery,woodpot}.rib`, four `csg-malformed-*`/`csg-procedural-missing-archive` scenes, `tests/gi_determinism/scenes/miss-probe{,-slo}.rib`, `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib`; the cause of each is not investigated here); they stay in the record as failures.
- First record (superseded): the same tool without `build/tests/networks/shaders` on its `SHADERS` list recorded all 104 `network-*` scenes as `exit 255` (the `nw_*` shaders live only there). The coordinator approved the one-line addition (comment: spec 034's scenes bind `nw_*` shaders, 058's copy predates them; spec 052's copy has the same line) on 2026-12-10/11, and both baselines were re-recorded on the same tree (`git diff --stat 84270f42 -- src tests CMake shaders` empty, `base-tree.sha256` equal). The first records are kept outside the tree (`build/base-*-without-networks-dir.json`).
- T005's text in tasks.md now lists that line, and every "1038 scenes" of the spec documents says 1144 (tasks.md T007 and T148, plan.md, quickstart.md, research.md, contracts/classic-adapter.md, contracts/tests.md).

### T008 sweep baseline (1028 entries; `oracle/sweep-list-base.txt` is the `ctest -N` listing)

- Linux: 1028 of 1028 pass (`oracle/sweep-base-linux.txt`; slices `-I 1,350`, `351,700`, `701,1028`, -j2).
- macOS: 1028 of 1028 pass (`oracle/sweep-base-macos.txt`; slices `-I 1,306`, `307,612`, `613,962`, `963,1028`, -j2). Four entries timed out in the `1,306` slice at 1911 to 2107 s each, in one window (the machine had been idle or swapping): `DeterminismSweep_blobby-motion-translate-raytrace`, `DeterminismSweep_blobby-tolerance-tight-raytrace`, `DeterminismSweep_blobby-tolerance-tight-zbuffer`, `DeterminismSweep_camera-motion-huge-reyes`. Re-run alone they pass in 14.5, 7.4, 6.7 and 20.8 s (`-R` of the four, `chain/rerun-sweep4.log`), so they are **environment timeouts, not baseline failures**; the file records the alone results.
- Slicing note: `ctest -I a,b` with a label filter takes positions in the filtered list, not test numbers. The first macOS run used test numbers and covered only positions 613 to 1028; positions 1 to 612 were run afterwards. Every entry has one result.

### T009 everyday baselines (`-LE 'determinism-sweep|gi_determinism_long'`; positions 1,1828 / 1829,2628 / 2629,3431)

- macOS: 3362 tests, 0 failures, 1 skipped (`LibShader_Format_rslo_lower_minor`, Skipped by the test itself on both platforms). `Sampling_BitReverse` and `Sampling_ObjectIds_scene_loads` timed out in the slice run (swap pressure) and pass alone in 0.03 s and the time printed in `chain/rerun.log`: environment timeouts; `oracle/everyday-base-macos.txt` records the alone results.
- Linux: 3363 tests, 1 failure: `TextureTile_RenderByteIdentical` (GitHub #45; re-run alone it fails again: `env-reyes` and `env-raytrace` differ from the reference at byte 5), plus the same skip. `oracle/everyday-base-linux.txt`.
- Default determinism set `-L '^determinism$'`: 169 of 169 pass on macOS and Linux (`det-base-{macos,linux}.txt`).
- No test was fixed or changed.

### T010 architecture baseline

- macOS: 49 of 49 pass (`oracle/arch-base-macos.txt`); Linux: 49 of 49 pass (`oracle/arch-base-linux.txt`). `tests/architecture/allowlist.txt` and `ribvector-core-residual.txt` are the references (blobs in `start-index.txt`).

### Process notes

- Every Mac job ran through `cpujob` behind a 1 GiB swap gate in the scripts; the last long runs were wrapped in `caffeinate -i` outside `cpujob`. Linux chains ran one remote `cpujob` at a time at `-j2`, `/home` kept above 7.8 GB free.
- A `bash -s` script piped to ssh lets the remote commands read the rest of the script from stdin; every remote job is redirected `< /dev/null` after the first chain stopped early (nothing was lost: the steps that did not run were run again).

### Phase 1 state

All tasks T001 to T015 are done on both platforms. The CMake option `OPENRENDER_041_RED_TESTS` does not exist yet (Phase 2 creates it). Nothing under `src/`, `tests/`, `CMake/` or `shaders/` changed (`git diff --stat 84270f42 -- src tests CMake shaders` is empty).

## Phase 2: test infrastructure (2026-12-11; `tests/` and spec files only, no `src/` edit)

### What was written

- `tests/lights/CMakeLists.txt`: the option `OPENRENDER_041_RED_TESTS` (default OFF); the static library `light_harness` (built unconditionally); the helpers `light_executable`, `light_ctest` and `light_test` (a `RED` keyword defines the target or the test only when the option is ON); `lt_shader()` and the `lights_shaders` target; `LT_SHADERPATH` = `OPENRENDER_TEST_SHADERPATH` then the suite's shader directory. `tests/CMakeLists.txt`: `add_subdirectory(lights)` after `arealight`, and `light_service` in the opt-in `TestTmp_NoLeak` label list.
- `tests/lights/lightHarness.{h,cpp}`: check macros (`LT_CHECK*`), `CRecorder` (mutex guarded, keyed by (point key full, light key, ordinal, k), bit patterns, duplicates and conflicts counted, `recordPoint` refuses an index at or above `numPoints` = `numRealVertices` and counts it), `compareRecords` and `checkRecordsEqual` (fails when the expected count is 0, when either map's size differs from it, or when the maps differ), `CHarnessConsumer` (counts, then calls a `std::function` hook), `runSession` (an archive or a scene function, hider, format, threads, closure mode, `camerahits`, the consumer installed as the process default; the archive goes to a `ScopedTempDir`), `parseCommandLine` (hider name, `-t:N`, a section). No service call is written.
- `tests/lights/mcStats.h`: `mcEvaluate`/`mcCheck` (N batch estimates, sigma, `|mean - expected| <= 5 sigma / sqrt(N)`, a printed line with N, sigma, mean and bound; fewer than 2 batches or a non-finite estimate fails) and `integrateSphere` (an equal-solid-angle stratified quadrature, centre or hash-jittered, deterministic).
- `specs/041-light-service/tools/gen_scenes.py`: table-driven, standard library only, `--check`, `--list`; helpers `header`, `receiver_plane`, `world`; one scene, `tests/lights/scenes/lt-receiver-plane.rib`.
- `tests/lights/shaders/lt_receiver.sl` (registered with `lt_shader`; both `.rslo` and `.slo` compile into `build/tests/lights/shaders`).

### Results (macOS)

- Build `cmake --build build --config Release -j4`: exit 0, no new warning; `liblight_harness.a` linked.
- `ctest -N -L light_service`: 0 tests; `ctest -N` total 4393 (the Phase 1 count). `OPENRENDER_041_RED_TESTS` is OFF in the cache, and nothing is registered inside the guard.
- `-R 'TestTmp_NoRawTmp|Docs_NoSiteDependency'`: 3 of 3 pass. `gen_scenes.py --check`: 1 scene, 0 problems. `-L architecture`: 49 of 49, no allowlist change.
- `--target lights_shaders`: `lt_receiver.rslo` (148 bytes) and `lt_receiver.slo` (2464 bytes) written.
- Harness smoke (not kept): a temporary test (`light_test` with a throwaway source, removed again with its CMake line) ran the harness through `ctest` under `cpujob` on the receiver plane for reyes, zbuffer and raytrace: 0 errors and 0 warnings; raytrace 1 batch of 64 points (64 records, 0 duplicates); reyes and zbuffer 4 batches of 324 points, 289 distinct records and **35 duplicates with 0 conflicts** (vertices shared by neighbouring grids carry the same key and the same values). A test that counts entries therefore counts distinct keys, not points. The `mcCheck` line and `integrateSphere` (the uniform density integrates to 1 within 1e-12) ran too.

## Phase 3: the interface, the registry, the sites and the keys (tests first; 2026-12-11)

### mcCheck's bound cap (coordinator request, put in `mcStats.h` with the Phase 3 tests)

`mcCheck(file, line, what, n, batch, expected, McCap cap = {})` now fails unless **both** the mean is within `5 sigma / sqrt(N)` **and** the bound itself is small: `bound <= 2% of |expected|` by default; a test may state a tighter `cap.relative` (a value above 0.02 is refused, never accepted); an expected value of 0 needs an explicit `cap.absolute` (without one it fails); with both given the smaller limit applies. The printed line carries the limit. Verified with a throwaway test through `ctest` (removed again with its CMake line): a tight estimator passes; an estimator with sigma 1.07 at N=8 whose mean is exactly right fails (bound 1.89 > 0.02); an expected 0 with no absolute cap fails, with `absolute = 1e-3` passes; a relative cap of 0.05 fails; a cap of 1e-4 the noise cannot meet fails (bound 4.4e-4).

### Harness additions

`lighttest::CaptureSink` (diagnostic capture, as `cltest::CaptureSink`), `readSourceFile()` (reads a file of the tree through `LT_SOURCE_DIR`, a compile definition of `light_harness`).

### Tests written (all registered with `RED`: absent unless `OPENRENDER_041_RED_TESTS=ON`)

| File | ctest entries | Labels |
|---|---|---|
| `tests/lights/test_light_registry.cpp` + `light_registry_testkind.cpp` | `LightRegistry_{Builtins,NewerMinor,WrongMajor,SmallTable,Collision,AliasCollision,TestKind,Rsl2Refuses}` (one program, the section is the argument) | light_service;shading |
| `tests/lights/test_light_abi_layout.cpp` + `light_layout_c17.c` | `LightAbi_Layout` | light_service;shading |
| `tests/lights/test_light_sites.cpp` | `LightService_SamplingSites`, `LightService_SubpathKeys` | light_service;common |
| `tests/lights/test_light_no_services_step.cpp` | `LightService_NoServicesStep` | light_service;shading |

### Red evidence (configure `-DOPENRENDER_041_RED_TESTS=ON`, build each target, run, configure OFF)

- `test_light_registry`: `fatal error: 'lightAbi.hpp' file not found` (both of its sources). `test_LightAbi_Layout`: `fatal error: 'lightAbi.h' file not found` (the C17 source and the C++ source). `test_light_sites`: `fatal error: 'lightKeys.h' file not found`. Each target exits 2.
- `test_LightService_NoServicesStep` builds (exit 0) and **passes on arrival** (0.38 s): its evidence is the mutation of T035 (change `kRendererServicesVersion` itself).
- `ctest -L light_service` with the option ON: 12 tests; the 11 whose targets do not build are `***Not Run`, `LightService_NoServicesStep` passes. With the option OFF: 0 tests, `ctest -N` 4393, cache `OPENRENDER_041_RED_TESTS:BOOL=OFF`.
- Because a build stops at the first missing header, the rest of each test was type-checked against stand-ins of the contract's types (`clang++ -fsyntax-only` with a throwaway `lightAbi.h`, `lightAbi.hpp`, `lightRegistry.h`, `lightKeys.h` and the four site constants kept outside the tree): no error or warning with `-Wall -Wextra`, and the C17 source passes `-std=c17 -Wall -Wextra -Wpedantic`. The contract's layout figures were measured the same way (a throwaway C program printing `sizeof` and `offsetof`), and equal the figures the tests pin.

### Decisions the tests pin that T028 and T033 must follow (and the contract file be updated where it differs)

1. `selectDraw` takes the depth (sampling-keys.md's table keys the selection with `depth`, its helper list omits it): `selectDraw(backend, point, j, n, depth)`.
2. Every keyed helper takes the sampling backend first (`samplingConfig().backend`), in `namespace openrender::shading::lightkeys`: `subpathRoot(frame, seed, index)`, `lightKey32(k)`, `lightDraw(backend, point, lightKey, j, n, depth)`, `subpathDraws(backend, frame, seed, index, lightKey)` returning `{root, select, position, direction}`, `kSubpathSalt` = 0x11A5.
3. The registry functions are `openrender::shading::registerLightKind(table, origin)` and `findLightKind(name)` (header `lightRegistry.h`); `OR_REGISTER_LIGHT` is in `lightAbi.hpp` and hands the getter to `orLightAddPending`; the registry's diagnostics name the family `light` ("the light plug-in ...", from `checkPluginVersion`).
4. A refusal reports exactly one diagnostic (version, table size, name or alias collision); a newer MINOR exactly one warning; `rsl2`'s `create` one `CODE_INCAPABLE` error naming RSL 2.0 and spec 047 per call.
5. The C header may not contain `std::`, `namespace `, `template`, or a C++ standard header; the version-history table must contain `Version history`, `| 1.0.0 |` and `Spec 041`.

### Phase 3 implementation (T028 to T036; 2026-12-11)

Tests approved by the coordinator before any implementation; none was changed afterwards.

Written (all new, `src/libshader/lights/`): `lightAbi.h` (strict C17, version history in its comment), `lightAbi.hpp` (`OR_REGISTER_LIGHT`), `lightRegistry.{h,cpp}` (`CLightRegistry`, `kLightFamily`, `registerLightKind`, `findLightKind`, `registerBuiltinLights`, the pending list `orLightAddPending`), `analyticLights.cpp` (point, spot, distant, rect, sphere, environment), `meshLight.cpp`, `classicLight.cpp` (classic, boundarea, rsl2), `lightKeys.h`, and `lightKindSupport.h` (the shared parameter check and the stub entry points: one more file than the tasks list, internal, replaced piece by piece in Phases 4, 8 and 9). `src/common/sampling.h`: the four constants and their comment lines (nothing else); `src/libshader/shading/CMakeLists.txt`: the four `.cpp` files listed one by one; `tests/lights/CMakeLists.txt`: the Phase 3 registrations moved out of the red guard (the `RED` keyword and the option stay for later phases). The contracts (`light-abi.md`, `sampling-keys.md`, `light-service.md`) carry the final spelling.

Results (macOS):
- Build exit 0 (one incremental attempt). `-L light_service`: 12 of 12 pass (the 8 registry sections, `LightAbi_Layout`, `LightService_SamplingSites`, `LightService_SubpathKeys`, `LightService_NoServicesStep`). `ctest -N`: 4405 tests (4393 + 12), `OPENRENDER_041_RED_TESTS` OFF, no registration inside the guard.
- `-L 'architecture|link'`: 60 of 60 pass; `tests/architecture/` is identical to `84270f42` (no allowlist line); `-R 'TestTmp_NoRawTmp|Docs_NoSiteDependency'`: 3 of 3. `kRendererServicesVersion` is still `{2, 9, 0}`.
- The files changed against `84270f42` outside `tests/lights/` and the spec: `src/common/sampling.h`, `src/libshader/shading/CMakeLists.txt`, `tests/CMakeLists.txt` and the new `src/libshader/lights/*`.

Mutation runs (each restored; `git diff` against the index empty afterwards; the final rebuild and the 12 tests green again):

| # | Mutation | Result |
|---|---|---|
| M1 (T035) | `kRendererServicesVersion` in `rendererServices.h` changed to `{2, 9, 1}`, the test's object built | build fails: `static assertion failed due to requirement 'kRendererServicesVersion.patch == 0'`; `git diff 84270f42 -- rendererServices.h` empty after the restore |
| M2 | the table-size floor at 96 (`offsetof(evalEmission)` without `+ sizeof`) | `LightRegistry_SmallTable` fails (the 103-byte table is accepted: no diagnostic, registered); the other 7 registry tests pass |
| M3 | aliases neither checked nor registered (`names_.add(..., nullptr, 0, ...)`) | `LightRegistry_Collision`, `LightRegistry_AliasCollision` and `LightRegistry_TestKind` fail; the other 5 pass |
| M4 | the subpath selection keyed with the light (`lightKeys.h`) | `LightService_SubpathKeys` fails (the selection no longer equals the contract's sub-stream, and differs between two lights, in all three backends); `LightService_SamplingSites` passes |

Process: every Mac job went through `cpujob` behind a swap gate of 1 GiB that scripts enforced before each job (the jobs waited when it was low); the mutation scripts restored files with `cp -p` and, for the three that had been compiled, `touch`, so a mutated object cannot survive.

## Phase 4: the analytic kinds (tests first; implementation 2026-12-11)

### Tests (24, `-L light_service`, labels `shading`; sources in `tests/lights/`)

`LightKind_Rect_{Irradiance,PdfIntegral,PdfAgreement,Behind,Degenerate,Parallelogram}`, `LightKind_Sphere_{OutsideIrradiance,Inside,PdfIntegral,PdfAgreement,ZeroRadius}`, `LightKind_Environment_{Irradiance,PdfIntegral,Distance}`, `LightKind_{Point,Spot,Distant}_ClosedForm`, `LightKind_{Point,Spot,Distant,Rect,Sphere,Environment}_EmittedPower`, `LightKind_Params` (the two coordinator additions: parameter refusals per kind with the contract's code and exactly one diagnostic, `destroy(nullptr)`; degenerate and NaN world bounds in the Distant and Environment emission tests). The sources of the closed forms are independent of the code under test (Lambert/Arvo rectangle form factor, Van Oosterom-Strakosh solid angle, RISpec 3.2 standard shaders, Simpson integrals, spherical-cap geometry).

Monte Carlo plan (the bound is 5 sigma / sqrt(N) and must be at most the cap, 2% of the expected value unless a tighter one is stated; constants are held to 16 FLT_EPSILON):

| Test family | N | batch | cap | closed form |
|---|---|---|---|---|
| Rect / Parallelogram irradiance (3 channels, front, beside, behind two-sided) | 16 | 4096 | 1% of expected | Lambert / Arvo polygon formula at the reference point (also for the parallelogram; on the axis cross-checked by the corner form factor) |
| Rect, Parallelogram, Sphere, Environment integral of pdf | 16 (Sphere 32) | 256 x 512 strata, jittered | 1% | the integral equals 1 (a probability density) |
| Sphere outside irradiance (on and off axis) | 16 | 4096 | 1% | cap solid angle `2 pi (1 - cos a)`, `E = pi Le sin^2 a` |
| Sphere inside / on the sphere, E[z^2] | 16 | 8192 | 2% | uniform on the sphere: 1/3 |
| Environment irradiance, E[wi_z^2] | 16 | 16384 | 2% | `pi Le`, 1/3 |
| Emission power (point, spot, distant, rect, sphere, environment), E[(d.N)^2/pdf], E[s/pdf], E[\|q\|^2/R^2/pdf] | 16 | 8192 to 131072 | 2% | analytic moments of the cosine hemisphere, uniform sphere and unit disk; spot power by Simpson on the RISpec falloff |

### Red evidence (Linux, GCC 13 -Werror, `OPENRENDER_041_RED_TESTS=ON`, against Phase 3's stubs)

Run 1: 24 of 24 failed: 20 by assertion (the stub answers `UNSUPPORTED`, e.g. `test_kind_rect.cpp:95: o.status[e] == OR_LIGHT_STATUS_OK: 2 != 0`; 692 failed checks in all) and 4 not built (a GCC 13 `-Wformat-truncation` in `test_kind_delta.cpp` and a wrong target name in my script). Run 2 after the fixes: `Point/Spot/Distant_ClosedForm` and `LightKind_Params` fail by assertion, 4 of 4.

### Implementation (T044 to T047)

`lightSampling.{h,cpp}` (`openrender::shading::lightmath`: Urena spherical rectangle, area-to-solid-angle, sphere cone, uniform sphere, disk, cosine hemisphere); `analyticLights.cpp` (six kinds through one `Entry<Kind>` template, so a table's `sampleDirect` and `pdfDirect` call one density function, computed from the returned floats in double); `lightKindSupport.h` (`OrLightInstance` is a base class, `checkParams` refuses non-finite and out-of-range values). Contract changes: spot angles in radians (defaults radians(30), radians(5) stored as float), the parameter ranges, the two-sided rect `pdfDirection` `|d.N|/(2 pi)`, the distant and environment disk centred `R_w` behind the bound's centre, `R_w` 0.5 for an invalid bound.

One test change after the first green run, with the numbers: `LightKind_Sphere_PdfIntegral` at N = 16 gave a bound of 1.019% on the narrow-cone case (mean 0.99903, sigma 0.00815) against the 1% cap, so the check refused its own evidence; N went to 32 (bound 0.87%, mean 0.99917). The cap was not widened and the code was not changed.

### Results

- Linux (GCC 13 -Werror, `-j2`, option OFF): `-L light_service` 36 of 36 (12 + 24); `-L 'architecture|link'` 60 of 60; `TestTmp_NoRawTmp|Docs_NoSiteDependency` 3 of 3.
- macOS (cache OFF, build and tests at `-j4`): `-L light_service` 36 of 36; `-L 'architecture|link'` 60 of 60; scans 3 of 3.
- `tests/architecture/` untouched; `kRendererServicesVersion` still `{2, 9, 0}`; `OPENRENDER_041_RED_TESTS` OFF and no Phase 4 registration is inside the guard.

### Mutation runs (Linux; each restored, `cmp` against the backup, final rebuild green)

| # | Mutation | Result |
|---|---|---|
| M1 | rect `pdfDirect` uses a second expression (`1/(float)(1/p)`) | `LightKind_Rect_PdfAgreement` fails (`0x3fa72b69 != 0x3fa72b68`); the other 6 pass |
| M2 | rect emission draws uniform directions but reports the cosine pdf | `LightKind_Rect_EmittedPower` fails (`E[(d.N)^2/pdf]` off by 0.525, two-sided by 1.048) |
| M3 | sphere cone density with `cos a = R/d` for the cap | `Sphere_PdfIntegral` (mean off by 0.97) and `Sphere_OutsideIrradiance` (`pdf/coneDensity` 0.0253) fail |
| M4 | spot without the smoothstep (hard edge) | `Spot_ClosedForm` (0.4561 vs 0.4299) and `Spot_EmittedPower` fail |
| M5 | `checkParams` without the type comparison | `LightKind_Params` fails (create returns an instance for a wrongly typed `to`, `edge1`) |
| M6 | the bound validity checks removed (loop and diagonal) | `Distant_EmittedPower` and `Environment_EmittedPower` fail (non-finite origins, `pdfPosition` 0) |

Two mutations did not count the first time and were redone: M3 and M4 did not compile (`-Werror=unused-*`, so the tests ran against the unmutated binary and passed), and M6 removing only the loop's `isfinite` is an equivalent mutant (the `diag2` check rejects the same bounds), so the redo removes both.

## Phase 5 opening: two rule-3 holes (coordinator review of Phase 4, 2026-12-11)

`LightKind_Finite` (`tests/lights/test_kind_finite.cpp`, registered unconditionally now): the sphere's cone density at R / d = 1e-2 .. 1e-12 (closed form without cancellation, `1 - cos a = 2 sin^2(a/2)`), pdfDirect bit for bit the sample's pdf, a pdf that overflows a float (R = 1, d = 1e20) is NO_SAMPLE; a spot with coneangle 2.0 and beamdistribution 2.5 (finite contribution, 0 where the cosine is negative inside the cone, RISpec closed form where positive; emission Le finite, 0 there, evalEmission bit for bit).

Red (Linux, GCC 13, against the Phase 4 tree): 40 failed checks, among them `sphere R/d = 1e-12: a non-finite or non-positive output (pdf inf)` (x8: 1e-10 and 1e-12), `pdf / closed form` 0.999911 (R/d 1e-6, the cancellation) and 0.450360 (1e-8) (x4 each), the overflow case answering `pdf inf` with `measure SOLID_ANGLE`, and `spot emission i: a non-finite Le` for dozens of samples.

Fix: `lightmath::sphereConePdf` is `(1 + cos a) / (2 pi s2)` with `s2 = R^2 / d^2`, and `sphereConeSample` takes `1 - cos t = u1 s2 / (1 + cos a)` and `sin^2 t = (1 - cos t)(1 + cos t)`; the sphere kind's `direct` and `density` answer NO_SAMPLE when that pdf is above `FLT_MAX`; `SSpot::falloff` returns 0 for a non-finite value. Contract: light-abi.md rule 3. Green on Linux: `-L light_service` 37 of 37 (the 36 and `LightKind_Finite`).

## Phase 5: the service core, the frame, the seam and the installation (tests first; 2026-12-11)

### Tests written (T051 to T057; `tests/lights/`; every one compiles only once lightService.h, lightFrame.h and lightSeam.h exist, except the two noted)

| Test | Source | What it pins |
|---|---|---|
| `LightService_Selection_{Uniform,Weights,AllZero,NeverAmbientOrCone}` | test_service_selection.cpp | selection over 7 seam lights (4 sampleable, 3 table doubles AMBIENT, CONE, NOT_WIRED): index `min(floor(u m), m-1)`, `pdfSelect` exactly 1/m, CDF by weights (1000/3000/0/4000 of 8000 evenly spaced u), all-zero and no-light give NO_SAMPLE, a non-sampleable light never chosen in 20000 draws and its `sampleDirect` never called; `pdf` is the kind's own |
| `LightService_Eligibility_NoState` | test_service_eligibility_nostate.cpp | a hider double (derived from CRaytracer) queries the service after its own `renderingLoop` ran real `shade()` calls: `currentAttributes` is null, the eligible set is the 2 seam lights though the frame has a world light, an analytic seam light answers OK, a classic seam light answers UNAVAILABLE |
| `LightService_Purity` | test_service_purity.cpp | six analytic kinds twice, at 3 shutter fractions, and from 4 threads over shared instances: same bytes; a counting kind through `setSeamLightProvider` over a two-frame 4-thread session: `prepare` once per frame (2 in all), on the thread that called `RiWorldEnd`, never concurrently, before the first `consume` of that frame |
| `LightService_FrameLights_{MultiFrame,SessionLight}` | test_service_frame_lights.cpp + 6 scenes | the frame's light set in each context: its own light, listed once, the other frame's absent; a refused frame builds none and the next frame holds none of its light; a session light once in each frame; `Illuminate "s0" 0` before frame 2 removes it |
| `LightService_SessionCounts_{frames,nowend,refused}` | test_service_session_counts.cpp | the counters `CStats::check()` asserts, read after RiEnd, equal the starting tree's for three sequences (builds and passes today; its failure capability is T067's mutation) |
| `LightService_NoRibRoute` | test_service_no_rib_route.cpp | scan of all `src/` (754 files, 22.6 MB on Linux; fails below 500 files or 5 MB or with a missing subtree) finds `setSeamLightProvider` only in lightSeam.{h,cpp} and `seamLightProvider(` only there and in `src/ri/render/renderer.cpp`; `LightSource "point"` still reports one `Failed to find shader` error (green on arrival) |
| `LightRegistry_Rsl2ServiceNotWired` | test_light_rsl2_service.cpp | an `rsl2` seam light (one CODE_INCAPABLE at make time naming 047) is listed NOT_WIRED_CLASS, never selected, answers NOT_WIRED with its own handle, is not in the emission set, and no query reports a diagnostic |
| `LightRegistry_TestKindSampled` | test_light_testkind_service.cpp + light_registry_testkind.cpp | the T022 kind (its entry points now write fixed values; its registry tests are unchanged and pass) reached through its alias as a seam light: the answers are what it wrote, the service splits `u` as 2 + 1, pdfSelect 1, pdfDirect through the service, never prepared by the service |

Helpers: `serviceTestSupport.h` (a standalone context + service + frame, `SeamSet`, `RefPoints`, `flatten`). Scenes (generated by `tools/gen_scenes.py`, `--check` clean): `lt-frames-{plain,multi,refused,session,session-off,nowend}.rib`. `LightService_SessionCounts` and `LightService_NoRibRoute` are registered as T057 says for NoRibRoute (inside the guard) and SessionCounts unguarded; the integrator doubles of `tests/unit/registry` are compiled into the two programs that render the refused scene.

### The C++ types the tests fix (contracts/light-service.md "The types the API names")

`OrLightHandle {index, kind}`, `EligibleLight {handle, key, lightClass, seam}`, `EligibleLights {lights}`, `OrDirectAnswer` and `OrEmissionAnswer` as SoA arrays indexable like the C structs, `OrEmissionPdfs` (five caller arrays), `LightFrame` fields; rules for no-sampleable-light, non-sampleable handles, no-state classic/boundarea queries, the 3-numbers-per-point `u`, weights per eligible light, and "the seam reaches a context only through `LightFrame::seamLights`".

### Red evidence (Linux, GCC 13, `-Werror`, `OPENRENDER_041_RED_TESTS=ON`)

- Six targets (`test_service_selection`, `test_LightService_Eligibility_NoState`, `test_LightService_Purity`, `test_service_frame_lights`, `test_LightRegistry_Rsl2ServiceNotWired`, `test_LightRegistry_TestKindSampled`) fail to build with `serviceTestSupport.h:25:10: fatal error: lightFrame.h: No such file or directory` (also checked with `clang++ -fsyntax-only` on the Mac tree; `lightService.h` and `lightSeam.h` are the next two missing). Every file was also syntax-checked against stub declarations of the three headers (`-Wall -Wextra -Wpedantic -Werror`): clean, so the only red reason is the missing API.
- Built and run on the Phase 4 tree: `LightService_SessionCounts_frames` and `_refused` pass with all twelve counters 0 (finish calls 2 and 1; the refused sequence reports its one error); `_nowend` passes with the starting tree's counters `numAttributes 4, numXforms 3, numOptions 3, numShaders 3, numShaderInstances 3, numObjects 1` (RiEnd reports one error for the open world block; the sequence is reachable through RI calls, and the starting tree leaks its own frame resources there, as the task predicted; identical in two runs), `LightService_NoRibRoute` passes (green on arrival), `LightRegistry_*` 8 of 8 pass with the extended test kind.
- `LightService_Eligibility_NoState` is the one test whose premise (the signal is reliable) is checked when the service exists; its finding is recorded then.

### Phase 5 test approval and additions (2026-12-11)

All Phase 5 tests and `LightKind_Finite` were approved with the five decisions. One addition, approved in advance: `LightService_FrameLights_Fields` (test_service_frame_lights.cpp, scene `lt-frames-attrs.rib`) pins the rest of `LightFrame`: `worldAttributes` is non-null and holds the value current at WorldBegin (ShadingRate 4 and 9 before WorldBegin, 16 and 25 at the world's top level: the stored `shadingRate`, the square root of the RIB value, is 2 and 3), `worldMin`/`worldMax` are finite, ordered and contain the receiver, `frame` is FrameBegin's number and `frame`/`seed` equal the context's sampling configuration. Red with the rest (the same missing `lightFrame.h`; the file is one program with three sections). A hider-double check was added to `LightService_Eligibility_NoState`: when `endFrame()` destroys the hiders no context holds a LightFrame (the only place the third mutation below is visible).

### Two test corrections found on the first run against the implementation (my errors, not the code's)

- `LightService_FrameLights_*`: a world with no light active at WorldBegin gets the default light bound there (`RiWorldBegin`, "Auto-bind defaultlight"); a light declared inside the world block is bound after it. So a frame's set is its own lights plus that default light unless something is active at WorldBegin: the expectations of MultiFrame, the refused frame and session-off frame 2 became 2 lights each (the session frames, where `s0` is active, stay 2 = s0 and the frame's light). The default light is a new instance in every frame (the sets stay disjoint).
- `LightService_Selection_Uniform` and `LightService_Purity`: the rect's `edge1 x edge2` pointed away from the reference points (z = 0 is behind a one-sided emitter at z = 2), so its direct sample was a correct NO_SAMPLE; the edges were swapped so the rect faces the points.

### Phase 5 implementation (T059 to T067)

Written: `src/libshader/lights/lightFrame.h`, `lightSeam.{h,cpp}`, `lightService.{h,cpp}` (value-type answers: `std::vector` arrays, so a direct answer outlives a shading call and needs no arena; the contract text says arena, the tests do not depend on it), `src/ri/render/rendererLightFrame.{h,cpp}` (the core half: `lightFrameBeginRenderer/Begin/Build/ClearContexts/End/Shutdown`); edited: `shading.h` (`setLightService`, `setLightFrame` and their getters; forward declarations only), `hider.{h,cpp}` (the `CLightService lightService{context}` member after `context`, installed next to the other three), `renderer.{h,cpp}`, `rendererStatics.cpp` (`frameLightsMark`, `frameActiveLights`, `frameWorldAttributes`), `src/ri/CMakeLists.txt`, `src/libshader/shading/CMakeLists.txt`, (`lightKindSupport.h` and the kinds are untouched).

- `beginFrame()` snapshots `a->lightSources` (raw pointers) and attaches `a`, the attributes at WorldBegin; `renderFrame()` builds the LightFrame after `installFrameShadingTime()` (the lights bound since the previous frame ended and those in the snapshot, each once in binding order; the world bound; `frame` and `seed` from the sampling configuration; the provider's seam lights, each `prepare`d once on the main thread; `RiWorldEnd`'s thread) and sets it on every context; the join clears it from every context; `endFrame()` clears again, deletes the frame, releases the attributes and sets the mark on every path (a refused or aborted frame builds none); `endRenderer()` has a backstop before the end-of-session check. The seam provider is asked in one place, `renderer.cpp`, as `LightService_NoRibRoute` allows.
- The service in Phase 5: attributes lights are listed with a placeholder class (AMBIENT without `SHADERFLAGS_NONAMBIENT`, NOT_WIRED_CLASS with it: the classic adapter classifies them in Phase 8 and the category filter is Phase 6); a classic or boundarea direct query with no shading state answers UNAVAILABLE before the kind is called; emission selection is a keyed draw of the subpath root the caller's key names (`kLightSubpathSite`, `get1D`); the emission set is the seam lights that can emit (classic and boundarea join in Phase 10).

### Finding for the maintainer: a session that ends inside an open world block leaks on the starting tree

`LightService_SessionCounts_nowend` (FrameBegin, WorldBegin, one light, RiEnd with no WorldEnd) leaves `numAttributes 4, numXforms 3, numOptions 3, numShaders 3, numShaderInstances 3, numObjects 1` after RiEnd on the starting tree, identically on macOS and Linux, and RiEnd reports one error. `endFrame()` runs only from `RiWorldEnd` (`rendererContext.cpp`), so the frame's own resources stay alive. A Debug build aborts in `CStats::check()` there (the `numAttributes == 0` stop is also GitHub #17). Not fixed, by instruction: the test pins these numbers, so a leak of this spec would change them. The backstop in `lightFrameShutdown()` keeps this spec's own reference from adding to it.

### Results

- Linux (GCC 13 -Werror, `-j2`), `-L light_service`: 52 of 52 (the 37 of Phase 4 and the opening, and 15 Phase 5 tests: 4 Selection, Eligibility_NoState, Purity, 3 FrameLights, 3 SessionCounts, NoRibRoute, Rsl2ServiceNotWired, TestKindSampled); `-L 'architecture|link'` 60 of 60; `TestTmp_NoRawTmp|Docs_NoSiteDependency` 3 of 3.
- macOS (cache OFF, `-j4`): `-L light_service` 52 of 52 (the `SessionCounts` constants, `_nowend` included, are the same on macOS); `-L 'architecture|link'` 60 of 60; scans 3 of 3. No allowlist line was added.
- The byte oracle (T068, case A, against the starting tree's record, `oracle.py --check base`): Linux 1144 renders, 0 differing; macOS 1144 renders, 0 differing.
- The everyday run (`-LE 'determinism-sweep|gi_determinism_long'`, run in slices): macOS 3414 tests, every one passes except the skip `LibShader_Format_rslo_lower_minor` (the baseline's failing set, the baseline's 3362 plus the 52 of this spec); Linux 3415 tests, the failing set is the baseline's two, the same skip and `TextureTile_RenderByteIdentical` (GitHub #45). No test outside this spec changed its result.

### Mutations (T067; Linux; each restored, `cmp` against the backup, final rebuild and `-L light_service` 52 of 52)

| # | Mutation | Result |
|---|---|---|
| Ma | `beginFrame()` takes no snapshot (`frameActiveLights.push_back` removed) | `LightService_FrameLights_SessionLight` fails (frame 2 holds 1 light, the session light is missing; the common set is 0 not 1); MultiFrame and Fields pass |
| Mb | a call to `setSeamLightProvider` in `src/ri/render/rendererLightFrame.cpp` | `LightService_NoRibRoute` fails: "setSeamLightProvider appears in src/ri/render/rendererLightFrame.cpp" |
| Mc | LightFrame left on every context after the frame (`lightFrameClearContexts()` returns at once, so neither the join nor `endFrame()` clears) | `LightService_Eligibility_NoState` fails (`g_destroyedWithFrame` 2 of 2): only the hider double's destructor can see it, since the contexts die in `endFrame()` right after; no scene-level test can |
| Md | the world attributes never released (`releaseWorldAttributes()` returns at once) | `LightService_SessionCounts_frames` and `_refused` fail (`numAttributes` 2, `numXforms` 2, `numShaderInstances` 2 after RiEnd); `_nowend` passes, because there the attributes are an object the starting tree already leaks: an extra reference changes no count |

### Phase 5 review follow-up: `referenceFromState` (coordinator review, 2026-12-11)

Two bugs no Phase 5 test covered: the batch's `P` read `VARIABLE_PS` (written only by `iterateLights`, so unset or stale when a consumer is called under `closures`) and its `time` read `varying[VARIABLE_TIME]` (range-corrected by `complete()` to the shutter interval when a bound shader reads `time`). Fixed test-first.

Test: `LightService_Reference_{cells,hits}` (`tests/lights/test_service_reference.cpp`, scene `lt-reference-motion.rib`: `Shutter 2 6`, a plane moving over `MotionBegin [2 6]`, and `Displacement "lt_time_disp"` (`tests/lights/shaders/lt_time_disp.sl`), a displacement that reads `time` and moves nothing, so the attributes' used parameters carry the time bit and `complete()` rescales the varying time to 2..6; without it the varying time stays the fraction and the second bug is invisible). In a consumer hook on the raytrace hider (one thread, `Option "shadingrate" "camerahits"` `cells` and `hits`): `n` equals `numVertices`; `P` and `Ns` equal the state's `VARIABLE_P` and `VARIABLE_N` bit for bit; every time is in [0, 1] and at least one is strictly inside (0, 1); `cosAngle` is non-null and every entry is `cos(0.7f)`; `nullopt` on a context with no state.

Red (Linux, with the two old reads put back): both sections fail for both reasons: `pBad` 344 of 344 batches (cells) and 66 of 66 (hits), `timeOutOfRange` 27864 of 27864 points (cells) and 16384 of 16384 (hits), no point with a time strictly inside. (A first run without the displacement showed only the `P` failure: a surface that does not read `time` leaves the varying time as the fraction.)

Fix: `P` is `VARIABLE_P`, `Ns` is `VARIABLE_N`, `time` is `ss->shutterFraction` (a state that has none gets a zero-filled buffer: the shutter-open fraction). Documentation: `pdfDirect`'s `pdfSelect` is the uniform selection's (a consumer that passed weights to `sampleDirect` computes its own), in `lightService.h` and `light-service.md`; `cosAngle` lives in the service and is overwritten by the next `referenceFromState()`, so "valid until the shading call ends" now applies to `P`, `Ns` and `time` only.

Green: `-L light_service` 54 of 54 on Linux and on macOS.

## Phase 6: the `iterateLights` refactor (tests first; 2026-12-11)

### Statement map of today's `iterateLights` (`src/libshader/shading/shading.cpp:2233-2322`, the tree at the end of Phase 5), and where each statement lands

The refactor moves statements, in the same order, and changes none. The five places where a move could change an image are marked **(risk)** and discussed below the table. `iterateBoundAreaLight`, the three ambient runners and the JIT/interpreter callers are not edited. `SPublishedCounts` (an anonymous-namespace struct of shading.cpp) moves unchanged into `shading.h` so that `LightRunScope` can own one; its other users in shading.cpp keep using it.

| # | Line | Today's statement | Lands in |
|---|---|---|---|
| 0 | 2233-2235 | the ten-argument overload: `iterateLights(..., 0, inShadow, ...)` | stays |
| 1 | 2240 | `if (lightingGateClosed()) return;` | stays in `iterateLights` |
| 2 | 2243 | `CShadingState *ss = currentShadingState;` | stays |
| 3 | 2244 | `int curLightingValid = ss->lightsExecuted;` | stays |
| 4 | 2245 | `int runCat = abs(saveCat);` | `lightMatchesCategory` (computed inside it) |
| 5 | 2246 | `int invertCatMatch = (saveCat < 0);` | `lightMatchesCategory` |
| 6 | 2248-2255 | the cache test: `lightCategory == saveCat`, `memcmp` of `lN`, `lP` (against `Ps`), `lT`, the tags loop | stays |
| 7 | 2257 | `if (!curLightingValid) {` | stays |
| 8 | 2258 | `const CAttributes *currentAttributes = ss->currentAttributes;` | stays (the loop reads it) |
| 9 | 2259 | `const SPublishedCounts published(ss, numActive, numPassive);` | the constructor of `LightRunScope`, built in place at the same position (the scope owns it; destroyed at the end of the `if` block as today, after statement 27) |
| 10 | 2260 | `ss->lightsExecuted = TRUE;` | `beginLightRun` |
| 11 | 2261 | `ss->costheta = lT;` | `beginLightRun` |
| 12 | 2262 | `ss->lightCategory = saveCat;` | `beginLightRun` |
| 13 | 2263 | `memcpy(varying[VARIABLE_PS], lP, ...)` | `beginLightRun` |
| 14 | 2264 | `memcpy(ss->Ns, lN, ...)` | `beginLightRun` |
| 15 | 2265 | `memcpy(ss->lightingTags, tags, ...)` | `beginLightRun` |
| 16 | 2267-2268 | `ss->freeLights = ss->lights; ss->lights = NULL;` (**unconditional**: before the `inShadow` test) | `beginLightRun` (the `forService` branch nulls both and keeps the old values in the scope: unreachable from `iterateLights`) |
| 17 | 2270 | `if (inShadow == FALSE) {` | stays in `iterateLights` **(risk 1)** |
| 18 | 2273-2276 | the `lightSideN` snapshot (`if (lightSideNStore != nullptr) { memcpy; lightSideN = store; }`) | `beginLightRun`, **called with `inShadow == FALSE`** as a flag **(risk 1)** |
| 19 | 2277 | `for (CActiveLight *cLight = currentAttributes->lightSources; ...)` | stays |
| 20 | 2278 | `CShaderInstance *light = lightInstanceOf(*cLight);` | stays |
| 21 | 2280-2295 | the `validLight` block (zero matches all; no `categories` matches only inverted; else membership of `abs(saveCat)`, inverted when `saveCat < 0`) | `libshader::lightMatchesCategory(light, saveCat)` in the new `lightCategory.h`, the statements verbatim (**risk 2**); `iterateLights` keeps `int validLight = lightMatchesCategory(light, saveCat);` |
| 22 | 2297 | `if (validLight && (light->flags & SHADERFLAGS_NONAMBIENT)) {` | stays |
| 23 | 2300-2302 | `AreaLightInfo areaInfo; if (areaLightSamplerObject != nullptr) areaInfo = ...->areaLight(*this, light);` | stays |
| 24 | 2304-2306 | `if (areaInfo.bound) iterateBoundAreaLight(...)` | stays (`iterateBoundAreaLight` is not edited) |
| 25 | 2308-2314 | the `else` body: `clearLightGlobals`, `memBegin(shaderStateMemory)`, `ss->currentLightInstance = light`, `ss->locals[ACCESSOR_LIGHTSOURCE] = light->prepare(...)`, `light->refreshMovingDefaults(...)` (#285: unchanged, #294 stays), `light->illuminate(this, ...)`, `memEnd(shaderStateMemory)` | `runClassicLight(light, numVertices, varying)`, the seven statements in this order **(risk 3)** |
| 26 | 2318 | `ss->lightSideN = nullptr;` (inside the `inShadow == FALSE` block, after the loop) | `endLightRun`, only when the scope's `sideNSet` flag is set (it is exactly `inShadow == FALSE`) **(risk 1)** |
| 27 | 2320 | `ss->currentShaderInstance = cInstance;` | `endLightRun` |
| 28 | 2321 | the `}` that ends the block: `published`'s destructor puts `numActive`/`numPassive` back | the scope's destructor (the `LightRunScope` is a local of the same block) **(risk 4)** |

The new function is: gate test, `ss`, `curLightingValid`, the cache test, `if (!curLightingValid) { LightRunScope scope = beginLightRun(...); if (inShadow == FALSE) for (...) { validLight = lightMatchesCategory(...); if (validLight && NONAMBIENT) { areaInfo...; bound ? iterateBoundAreaLight : runClassicLight } } endLightRun(scope, cInstance); }`. `restoreLightRun` and the `forService` branch are for the classic adapter (Phase 8) and have no caller here.

Where a move could change an image, and what guards it:
1. **`lightSideN`** is set and cleared only when `inShadow == FALSE` today; a nested call with `inShadow` true (a `shadow()` inside a light) must neither snapshot nor clear it, or it would overwrite the outer run's snapshot. `T070` text puts the snapshot into `beginLightRun` unconditionally; this plan gives the helper the `inShadow == FALSE` fact as an argument and keeps the reset conditional on it. (The contract's `beginLightRun` signature gains one `bool` for it.)
2. **The category block** is one function with the identical statements; `eligibleLights` calls the same one. A test compares both against the scene (`LightService_Eligibility_*`, below) and the oracle covers every scene with a `__category`.
3. **Order inside a light's run** (`clearLightGlobals` before `memBegin`, `currentLightInstance` before `prepare`, `refreshMovingDefaults` between `prepare` and `illuminate`) is kept literally; it is the part that decides what a light reads.
4. **Destruction order**: today `published` is destroyed after `currentShaderInstance = cInstance`; the scope must be destroyed after `endLightRun`, so it is a local of the `if (!curLightingValid)` block, not a member of anything longer-lived.
5. **`freeLights = lights; lights = NULL`** runs on every path of the block, `inShadow` or not, and before the snapshot.
Guards: the byte oracle (1144 scenes, both platforms), `-L shading_parity`, `light_globals`, `volume`, `arealight`, `closuremode`, `closures`, `networks`, `cellshading`, `shadow060`, the determinism sweep, `Shaders_BytesUnchanged`/`Compiler_Bytes137` (no compiler file is edited).

### Phase 6 tests (T068a, T068b) and red evidence

`LightService_Eligibility_{Category,CategoryInverted,CategoryZero,IlluminateOff}` (`tests/lights/test_service_eligibility.cpp`; scene `lt-eligibility.rib`; light `tests/lights/shaders/lt_category_light.sl`, which declares `__category` because the shipped lights do not, so the RIB's `"string __category"` would not bind): five lights declared before WorldBegin (a world with no active light gets the default light, a fifth one): `la` ("a"), `lb` ("a,b"), `lc` (none), `ld` ("b"), `le` ("a", switched off with `Illuminate`). In a consumer hook (raytrace, one thread, `closures`) the test builds the batch with `referenceFromState(pi/2, category)` (the category travels with the batch), lists `eligibleLights`, then calls the public `iterateLights` with the same category (unit normals, the cone of the sphere, the state's tags zeroed, every point active) and reads the state's light list with its own reader (the instance key of every `CShadedLight`). The two sets must be equal and equal to the scene's: `+a` gives la, lb; `-a` gives lc, ld; `0` gives la, lb, lc, ld; `le` is in none (`IlluminateOff` checks all three categories and that `le` is a light of the frame).

Red (Linux, option ON, GCC 13): `Category` fails by assertion (`eligibleLights lists { ld lb lc la }, iterateLights ran { lb la }`), `CategoryInverted` fails by assertion (`... { ld lb lc la }, iterateLights ran { ld lc }`): Phase 5's `eligibleLights` lists every attributes light whatever the category. `CategoryZero` and `IlluminateOff` pass on arrival, as the task predicted (the zero category and the switched-off light are already right). `LightService_Eligibility_NoState` (Phase 5) still passes. Option reconfigured OFF afterwards.

Two things the first runs showed (test, not code): the state's `N` at the consumer is the primitive's, not a unit vector, and a light culls a point whose `N . L` exceeds `|L|`, so illuminance's own call passes the unit normal (the test normalizes it); and `ss->tags` must be zero for the lights to run (under a Bxdf no surface ran and set them), as the contract's SC-004 reference call does.

API note (corrected at the T068c review): the category is an explicit argument, `eligibleLights(ref, category = 0)`; `referenceFromState(angle)` carries none. A first draft remembered the category by the batch's `P` pointer, which the review refused: varying buffers are reused between shading calls, so a later hand-made batch could inherit a stale category. The C struct `OrLightRefBatch` is unchanged.

### Phase 6 review decisions and implementation (T069 to T072; 2026-12-11)

Approved at T068c: the four tests; the statement map; the `lightSideN` deviation (the snapshot and its reset only when `inShadow == FALSE`, the fact passed to `beginLightRun` and recorded in the scope: `tasks.md` T069/T070 and `classic-adapter.md` corrected). Not approved and changed: the category remembered by the batch's `P` pointer (varying buffers are reused between shading calls, so a later hand-made batch could inherit a stale one): the category is an explicit argument, `eligibleLights(ref, category = 0)`, and `referenceFromState(angle)` has none; the two call sites of `test_service_eligibility.cpp`, `light-service.md` and `data-model.md` follow.

Written: `src/libshader/shading/lightCategory.h` (`libshader::lightMatchesCategory(light, saveCat)`: the `validLight` block verbatim: zero matches every light; a null `categories` list matches only an inverted category; an empty list matches nothing, so only the inverted category matches it; else membership of `abs(saveCat)`, inverted when `saveCat < 0`); in `shading.h` `SPublishedCounts` (moved unchanged from shading.cpp's anonymous namespace; not copyable) and the private `LightRunScope` (built in place in iterateLights' block, never copied or moved, owns the counts so they restore exactly once, in its destructor, after `endLightRun`) with `beginLightRun`, `runClassicLight`, `endLightRun`, `restoreLightRun`; in `shading.cpp` the new `iterateLights` as the statement map says. `iterateLights`' own path saves, copies and allocates nothing new: everything the service needs (`forService`: the previous fields, copies of `Ps`, `Ns`, `L`, `Cl`, `Ol` and the lighting tags, a zeroed tags buffer, `lights` and `freeLights` both nulled) lives in a `ServiceSave` the scope allocates only when `forService`; the scope's pointer to it is null on iterateLights' path. `restoreLightRun` and the `forService` branch have no caller yet (the classic adapter, Phase 8, tests them). `eligibleLights` applies `lightMatchesCategory` to the attributes' lights.

Measurement (one light-heavy reyes scene: `specs/041-light-service/tools/lights-bench.rib`: 16 point lights, five plastic spheres and a matte floor, 1280 x 960, PixelSamples 3, ShadingRate 0.05, `orender -t:2`, macOS, through cpujob), wall time and the image hash:

| | run 1 | run 2 | run 3 | image sha256 (first 16) |
|---|---|---|---|---|
| before (the Phase 5 tree) | 7.97 s | 7.95 s | 8.24 s | 3eb57f36f60f283a |
| after, first set (machine load 20) | 9.14 s | 8.16 s | 8.15 s | 3eb57f36f60f283a |
| after, second set (load 6) | 8.10 s | 8.00 s | 7.95 s | 3eb57f36f60f283a |

The first run after a build was the outlier; the quiet set equals the before set within its own spread, and the image is byte for byte the same.

### Phase 6 results

- macOS (`-j4`, cache OFF): `-L light_service` 58 of 58 (the 54 and the four eligibility tests); `-L 'architecture|link'` 60 of 60 (no allowlist line); `shading_parity` 1514, `light_globals` 68, `volume` 234, `arealight` 272, `closuremode` 61, `closures` 140, `networks` 171, `cellshading` 131, `shadow060` 421, each all passing; `Shaders_BytesUnchanged|Compiler_Bytes137` 2 of 2; the byte oracle (1144 scenes) 0 differing; `-L '^determinism$'` 169 of 169; `-L '^determinism-sweep$'` 1028 of 1028 (slices 350, 350, 328).
- Linux (GCC 13 -Werror, `-j2`): `light_service` 58 of 58; `architecture|link` 60 of 60; `shading_parity`, `light_globals`, `volume`, `arealight`, `closuremode`, `closures`, `networks`, `cellshading`, `shadow060`, `Shaders_BytesUnchanged|Compiler_Bytes137` all passing (see the logs in `build/chain/p6l-label-*`); byte oracle 1144 scenes 0 differing; `-L '^determinism$'` 169 of 169; `-L '^determinism-sweep$'` 1028 of 1028 (slices 350, 350, 328); the counts of every label are the macOS ones.
- The benchmark image is byte for byte the Phase 5 one (hash above), so the refactor moved no pixel of a light-heavy reyes scene.

### Mutations (macOS; each restored, `git diff` empty afterwards, the final rebuild and `-L light_service` 58 of 58)

| # | Mutation | Result |
|---|---|---|
| M1 | `runClassicLight` with `refreshMovingDefaults` after `illuminate` | the 8 `ShutterSpaceLight_camera_*` tests fail (a light's default in a moving space is read at shutter open); a first run with `-R 'ShutterSpace_'` matched only the surface tests (44) and passed: the light tests are `ShutterSpaceLight_` |
| M2 | `lightMatchesCategory` without the inversion | `LightService_Eligibility_CategoryInverted` and the three `LightCategory_minus-a-*` scenes fail |
| M3 | the `lightSideN` snapshot unconditional (`beginLightRun(..., true, ...)`) | **no test sees it**: 1769 tests of `shadow060`, `volume`, `shading_parity`, `arealight` and `light_globals` pass. No scene could: `inShadow` is true only while a `transmission()` or traced `shadow()` traces its rays, and the shaders those rays hit run in a state of their own (`enterRayLevel` takes one from the free list, and `lightSideN` is a field of the state), so a nested `iterateLights` with `inShadow` true snapshots and clears its own state's `lightSideN`, never the outer run's. The condition is kept because it is what the function did, and because a future caller that reuses a state would otherwise corrupt it silently; it is not observable today |

## Phase 7: load-time visibility evidence and the cone marker (tests first; 2026-12-11)

### Tests (T073 to T076)

- **Test lights** (`tests/lights/shaders/`, each registered with `lt_shader`, both formats): `lt_time_shadow` (reads `time` and calls `shadow()`), `lt_solar_cone` (`solar()`), `lt_solar_cone_angle` (`solar(axis, 0.1)`), `lt_solar_delta` (`solar(axis, 0)`), `lt_two_construct`, `lt_loop` (an `illuminate` in a loop), `lt_nocl` (never sets `Cl`), `lt_cull_all` (an `illuminate` whose own cone culls every receiver). The last four are for Phase 8; all eight compile with `oshader` as `.rslo` and `.slo` with no diagnostic (checked on macOS, and built on Linux with the 11 `lt_*` objects present).
- `LightAdapter_SelfShadowingClassification-{rslo,slo}` (`test_adapter_classification.cpp`): the 17 shipped light shaders and the nine test lights are bound as lights, in the named format, by an in-process session; a hook reads each light's description. `lightVisibilityEvidence` must be true exactly for shadowspot, shadowarea, shadowpoint, shadowdistant, rayarea, raypoint, raydistant, uberlight, mtorDirectionalLight, quadlight, spherelight and `lt_time_shadow`, in both formats, and false for arealight, distantlight, finite, pointlight, spotlight, windowlight and every other test light. Every name that differs is listed with its value (nothing is absorbed), and the session must report no error.
- `LightAdapter_ConeMarker-{rslo,slo,photon}` (`test_adapter_cone_marker.cpp`): in the hook the thread arena is first poisoned (16 blocks of 32 KB of 0xFF bytes allocated and released with `memBegin`/`memEnd`, so the memory the run reuses holds non-zero bytes: an unwritten `cone` reads true); then the public `iterateLights` runs once over the state's points with `lt_category_light`, `lt_solar_delta`, `lt_solar_cone` and `lt_solar_cone_angle` bound: one entry per light, `cone` false for the illuminate and for `solar(axis, 0)`, true for the bare `solar()` and for `solar(axis, 0.1)`; then `callAmbient` runs the shipped `ambientlight` (after a second poisoning): its entry in `alights` exists and has `cone` false. `photon` is the source scan the task asks for: every `->distant = false` write in `src/ri/hiders/photon.cpp` has a `->cone = false` write within three lines. (Three ctest entries from one program, where the task names one: the two formats and the scan are different processes.)
- The `slo` entries are registered only with the JIT. All five are inside the red guard (`OPENRENDER_041_RED_TESTS`).

### Red evidence (T076)

macOS (`clang++ -fsyntax-only` with the tests' include path, `-Wall -Wextra -Wpedantic -Werror`): `test_adapter_classification.cpp:61:35: error: no member named 'lightVisibilityEvidence' in 'CShader'`; `test_adapter_cone_marker.cpp:79:76` and `:88:34: error: no member named 'cone' in 'CShadedLight'`: the only errors of either file.
Linux (GCC 13 `-Werror`, option ON, then OFF): `lights_shaders` builds (exit 0, 11 `lt_*.rslo`); `test_adapter_classification` fails to build with the same error (`'const class CShader' has no member named 'lightVisibilityEvidence'`), `test_adapter_cone_marker` with the two `cone` errors; nothing else fails to compile.

### Phase 7 test approval and additions (2026-12-11)

Approved with three additions, all made: (1) recycled entries: `LightAdapter_ConeMarker-{rslo,slo}` runs `iterateLights` five times with a different `saveCat` each time (so the lighting cache misses and `freeLights` recycles): all four lights `{F,F,T,T}`; category b, the two cone solars `{T,T}`; category a, the illuminate alone, which takes the head of the free list, a cone solar's node, and must write false `{F}`; category c, `solar(axis, 0)` alone `{F}`; the inverted `-a` `{T,T,F}`; the flags are compared as a multiset (a recycled node keeps the `instance` it was first made for, so the instance is not a key: see the finding below); the three solar test lights now declare `string __category` so the RIB can put them in categories; (2) the source scan, now `LightAdapter_ConeMarker-sources` (it was `-photon`), covers every `->distant = ` write of `shading.cpp`, `execute.cpp` and `photon.cpp`: seven, each with a `->cone = ` write within three lines; (3) `LightAdapter_SelfShadowingClassification` asserts every description's `backend->key()` equals the requested format. One more test light, `lt_environment` (calls `environment()` and nothing else): no shipped light calls `environment()`, so a missing `environment` in the evidence list was invisible (shadow, visibility and transmission are each called by shipped lights): the expected set is the eleven of FR-021, `lt_time_shadow` and `lt_environment`.

### Phase 7 implementation (T078 to T086)

Written: `CShader::lightVisibilityEvidence` (`shader.h`, false in `CShader::CShader` beside `timeGlobals`); `SLOShaderInfo::declaresVisibilityBuiltin` (computed for every module in `llvmJitMetadata.cpp`: the one loop over the module's declarations now also feeds `declaresTimeBuiltin` for a module with no `timeglobals` node, exactly as before; nothing is stored in the module; not part of `ShaderMetadata.h`); `sloLoader.cpp` copies it into the description; `rslo.y` sets `visibilityEvidence` where a function resolves to `shadow`, `visibility`, `transmission` or `environment` (all four are functions, so every form, the four-point `shadow` included, passes this branch) and copies it next to `timeGlobals`. `CShadedLight::cone` and `CShadingState::solarCone` (false in `newState()` and by default); `cone` is written at all seven sites that write `distant`, each beside it: the `saveLighting` macro (third argument: false at the illuminate end, `solarCone` at the solar end), `runAmbientLights` (execute.cpp), `callAmbient` and `prepareAmbient`, `jitIlluminateEnd` (false), `jitSolarEnd` (`solarCone`), and the photon hook's entry (one line in a Hiders file, approved 2026-12-10). `solarCone` is set at the four begin sites: `SOLAR1EXPR_PRE` and `jitSolar0Begin` (true), `SOLAR2EXPR_PRE` and `jitSolarBegin` (true when any active point's solar is a cone: `libshader::solarIsCone(axis, angle)` in `solarCone.h`, which mirrors the first lines of `solarVector`: a cone unless the axis has a finite non-zero length and the angle is not above 0). No `.rslo` or `.slo` byte and no format version moved (the evidence is read, never written).

Measured evidence set (both formats): 13 of 27 lights bound, exactly the eleven of FR-021 (shadowspot, shadowarea, shadowpoint, shadowdistant, rayarea, raypoint, raydistant, uberlight, mtorDirectionalLight, quadlight, spherelight) and the two test lights `lt_time_shadow` and `lt_environment`: no difference from FR-021. Every description's backend key equals the format asked for.

### Phase 7 results

- macOS (cache OFF, `-j4`): `-L light_service` 63 of 63 (the 58 and the five adapter tests); `-L 'architecture|link'` 60 of 60; `-L libshader` 42 of 42; `-L rslcompile` 38 of 38; `Shaders_BytesUnchanged`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped` pass; the byte oracle (1144 scenes) 0 differing.
- Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`): the five `LightAdapter_` tests pass with the same measured set (13 of 27: the eleven of FR-021 and the two test lights, in both formats) and the seven `distant` writes each paired with a `cone` write; `-L light_service` 63 of 63; `architecture|link` 60 of 60; `libshader` 42 of 42; `rslcompile` 38 of 38; Shaders_BytesUnchanged, Compiler_Bytes137, Sloinfo_Output137, ShaderMetadata_Shipped pass; the byte oracle (1144 scenes) 0 differing (422 s).

### Mutations (macOS; each restored, `git diff` empty afterwards, the final rebuild green; the failing tests of `ctest -R LightAdapter_`)

| # | Mutation | Failing tests |
|---|---|---|
| Ma | the cone write of `callAmbient` dropped (an ambient site) | `ConeMarker-rslo`, `ConeMarker-slo` (a poisoned arena reads true) and `ConeMarker-sources` |
| Ma2 | the cone write of the interpreter's `runAmbientLights` dropped (the ambient site `callAmbient` does not reach) | `ConeMarker-sources` only, as predicted: the scan is what guards it |
| Ms | the cone write of `jitSolarEnd` dropped (a solar site) | `ConeMarker-slo`, `-sources` |
| Mi | the cone write of `jitIlluminateEnd` dropped (an illuminate site) | `ConeMarker-slo` (the fresh node and the recycled one both read true), `-sources` |
| Mx | the cone write of the `saveLighting` macro dropped | `ConeMarker-rslo` (`{F F F F}` instead of `{F F T T}`), `-sources` |
| Me1 | `environment` missing from the `.rslo` evidence list (`rslo.y`) | `SelfShadowingClassification-rslo` (`lt_environment`) |
| Me2 | `op_environment` missing from the `.slo` list (`llvmJitMetadata.cpp`) | `SelfShadowingClassification-slo` |

### Finding for the maintainer: a recycled light entry keeps its first `instance`

`saveLighting`, `jitIlluminateEnd` and `jitSolarEnd` write `cLight->instance` only for a freshly allocated entry (`cLight->instance = cInst` is in the `else` branch); an entry taken from `freeLights` keeps the instance it was first made for. `lightsource()` reads `currentShadingState->currentLight->instance`, so after a second `iterateLights` in one state that recycles (a different `saveCat`, a changed normal), a recycled entry can name the wrong light to `lightsource()`. Found while writing the recycled-entry check (the flags had to be compared as a multiset for this reason). Not fixed in 041 (coordinator, 2026-12-11): it is a production bug whose fix can change images, so it belongs to the bug queue; the classic adapter is not affected, because `serviceRunClassicLight` runs with `lights` and `freeLights` both null (`forService`), so every entry it pushes is freshly allocated and sets `instance`.

Minimal scene (by reading the code, not run): two classic lights bound before `WorldBegin`, `LightSource "A_light" "a" "string __category" ["catA"] "float intensity" [1]` and `LightSource "B_light" "b" "string __category" ["catB"] "float intensity" [5]` (both declare `intensity` and `__category`), and a `Surface` that runs `illuminance("catA", P, N, PI/2) { ... }` and then `illuminance("catB", P, N, PI/2) { lightsource("intensity", x); Ci += x * Cl; }` on the same grid. The first loop's category differs from the second's, so `iterateLights` takes the cache-miss path (`ss->lightCategory != saveCat`) and moves the list to `freeLights`; the second loop's `saveLighting`/`jitIlluminateEnd` takes that node for light B and writes everything but `instance`. `lightsource()` then reads `currentLight->instance` (`CShadingContext::lightParameter`, shading.cpp: `shaderHandle(currentShadingState->currentLight->instance)`), which still names light A, so `x` is 1 where it should be 5. An unconditional check: the Phase 7 test `LightAdapter_ConeMarker-*` makes exactly this recycle (category a, then b) and compares only the cone flags, so it does not detect it; a test for the fix would compare `lightsource()`'s result with the light's own parameter after such a sequence.

## Phase 8 tests (T087 to T093), written red-first

Registered under the red guard (`OPENRENDER_041_RED_TESTS`), 45 ctest entries in 8 programs, none implemented: the Phase 8 tests compile against the Phase 5 API (`referenceFromState`, `eligibleLights`, `sampleLight`), so their red is by assertion, not a build failure (the classic kind still answers UNSUPPORTED).

| Test | Program | What it asserts |
|---|---|---|
| `LightAdapter_Equals_<shader>-{rslo,slo}` (17 x 2 = 34) | `test_adapter_equals.cpp` | SC-004: the adapter's light point, Cl and Ol per (point key, ordinal) equal, bit for bit, the entries of an independent second session that calls the public `iterateLights` (tags zero) and reads `ss->lights` (the shipped light at the camera origin over a plane, raytrace `camerahits "hits"`, 1 thread, 8 x 8 = 64 points); the compared count must be greater than 0 and equal to points x entries x 4 records (256); each format against its own reference (#115) |
| `LightAdapter_Culled` | `test_adapter_culled.cpp` | `spotlight` cone 0.7: NO_SAMPLE with zero contribution exactly where the reference's `lightTags != 0`; OK, DELTA and Cl equal to the entry's elsewhere; both kinds of point exist (measured: 39 inside, 25 culled) |
| `LightAdapter_CategoryAndScales` | `test_adapter_scales.cpp` | `lt_scales` (two categories, `__nondiffuse` 0.25, `__nonspecular` 0.5): `category` is the light's first id (non-zero), the scales are exact; a plain `pointlight` answers 0, 0, 0 |
| `LightAdapter_MovingDefaults-{rslo,slo}` | `test_adapter_moving.cpp` | #285: `lt_moving_default` (default in a moving "shader" space, Cl = x + 10) under camera motion: the adapter's light point and Cl equal `iterateLights`' bit for bit, and Cl.r equals 10 - 2 t for the point's own fraction t (1024 points; 768 with t > 0.25 and 256 with t > 0.75) |
| `LightAdapter_ClosuresGate` | `test_adapter_gate.cpp` | the adapter runs under `closuremode "closures"` (a lit sample at every point), `lightingSuppressed` is the same before and after, and the same answer with the gate forced closed by the test |
| `LightAdapter_StateRestored` | `test_adapter_state_restored.cpp` | every `LightRunScope` field (pointers by value, Ps, Ns, L, Cl, Ol, lighting tags, tags content, published counts) and the CONTENTS of the `lights` and `freeLights` entries (tags, L, Cl, Ol, distant, cone, instance) identical before and after, in a fresh state and in a populated one (one cached entry from a recycled node, three free nodes, a category the service does not use); a cached `iterateLights` after the call takes the cached path; the adapter must have produced OK samples (a service that answers UNSUPPORTED restores nothing and would pass vacuously) |
| `LightAdapter_Classes` | `test_adapter_classes.cpp` | `ambientlight` and `defaultlight` AMBIENT (NO_SAMPLE, measure NONE); `lt_solar_cone`, `lt_solar_cone_angle` CONE, measure NONE, Cl and Ol (1, 1, 1), status OK; `lt_solar_delta` DELTA_DIRECTION with infinite distance; `pointlight` DELTA_POSITION, flags DELTA, pdf 0; `lt_two_construct` count 2 in execution order; `lt_loop` count 3; `lt_cull_all` count 0; `lt_nocl` OK with Cl 0 and Ol 1; `ref.n` different from `numVertices` and a context with no state answer UNAVAILABLE |
| `LightAdapter_EmissionUnsupported` | same | `pdfEmission` and `evalEmission` on a classic handle answer UNSUPPORTED |
| `LightKind_{Point,Spot,Distant}_AgreesWithShipped` | `test_kind_agrees_with_shipped.cpp` | the seam kind against the adapter running the shipped light with the same parameters at the same 64 points: same status, contribution, wi and distance within 1e-4 relative (the largest difference is printed); the kind alone is asserted to have samples (and, for the spot, culled points: measured 40 and 24) |

Support: `tests/lights/adapterTestSupport.h` (the reader of the documented layout, the independent reference, the two sides' records), 9 scenes of `gen_scenes.py` plus the 17 `lt-adapter-<shader>.rib` (the four shipped lights that read a depth map get a first frame that renders it and `MakeShadow`s it; the others trace their own rays), the test lights `lt_moving_default` and `lt_scales`.

Decisions the coordinator may want to see:
- The receiver plane of these scenes is `adapter_plane()`, the winding reversed against `receiver_plane()`: the first run showed that with the older winding the receiver's normal points away from a light at the camera origin and the receiver-side test `Ns . L > -costheta |L|` of `illuminate(from)` culls every point (no entry at all for `pointlight`, `finite`, `spotlight`, `shadow*` ...), so 14 of the 17 references were empty. Measured after the change: every one of the 17 lights leaves exactly 1 entry per point (256 records).
- Classes: a CONE sample is asserted to have status OK (the contract names measure NONE and "never selected" but not the status); `lt_cull_all` is asserted to leave count 0 (tests.md: "a fully culled construct leaves none").
- `uberlight`: the shadow map was dropped from its scene (the four lights that read a depth map are `mtorDirectionalLight`, `shadowdistant`, `shadowspot`; `uberlight` keeps its own spot shaping). Measured by the reference side alone: `uberlight` lights 56 of 64 points in `.rslo` and 0 of 64 in `.slo` for the same scene. Not investigated (the Equals test is per format, as #115 allows, so it passes either way once the adapter is right, but its `.slo` form compares all-zero Cl): reported to the maintainer as a possible `.slo` defect of `uberlight`.

### Phase 8 red evidence (macOS, OPENRENDER_041_RED_TESTS=ON, `-j4`)

All 45 entries build and fail, each for the reason the adapter is missing, none for a test defect (one earlier run found the scene defect above and the culled and kind scenes were rebalanced; this is the run on the final scenes): `LightAdapter_Equals_*` 34 of 34 fail with 256 reference records and 256 adapter records that differ (the adapter side holds the status UNSUPPORTED), `LightAdapter_Culled`, `CategoryAndScales`, `MovingDefaults-*`, `ClosuresGate`, `StateRestored` (the state comparison itself is clean, 0 differences, and the "the adapter ran" check fails), `Classes` (every light), `EmissionUnsupported` (NO_SAMPLE where UNSUPPORTED is required) and the three `AgreesWithShipped` (64 status mismatches, the seam kind alone has samples) fail.

Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`): the same 45 entries build clean (the eight programs and `lights_shaders`) and all 45 fail, with the same numbers as macOS (256 reference records for each of the 17 lights, uberlight lighting 56 of 64 points in `.rslo` and 0 in `.slo`, 39 inside and 25 culled for the cone scene, 40 and 24 for the spot kind, a populated state of one cached entry and three free nodes).

## Phase 8 implementation (T094 to T100)

T094 approved by the coordinator (2026-12-11): the tests, the independent-reference design of `LightAdapter_Equals_*`, the red evidence; both expectations confirmed (a CONE sample is status OK with measure NONE and never selected; a fully culled construct leaves count 0) and written into classic-adapter.md ("Phase 8 decisions"). One tightening, approved: `LightAdapter_Equals_*` asserts a finite non-zero Cl at some point for every light and format, and that the recorder's `conflicts()` is 0 on both sides.

### What was written

- `CShadingContext::serviceRunClassicLight(light, ref)` (public, shading.h/.cpp): no state, a null light or `ref.n != numVertices` is not available; otherwise `beginLightRun(forService)` (both `lights` and `freeLights` nulled, the zeroed tag buffer, the published counts (n, 0)), `runClassicLight` (which refreshes the moving defaults itself, FR-014), the entries pushed since then reversed into execution order, `endLightRun` and `restoreLightRun`. The lighting gate is not consulted. It returns a `ClassicLightRun`: the entry pointers and the arena mark (below).
- **How entries are released.** `saveLighting` allocates each entry from `threadMemory`. `serviceRunClassicLight` takes a `TMemCheckpoint` of `threadMemory` before the run and the returned `ClassicLightRun` restores it in its destructor (move-only, RAII). `runClassic` (classicLight.cpp) copies every entry into the service's own heap storage (`ClassicRun`, owned by the answer) and lets the `ClassicLightRun` die before it returns: the arena is back at the mark after every call. Nothing the service allocates from the arena outlives the call, so thousands of samples in one shading call do not grow it; `LightAdapter_StateRestored` makes 250 further calls (4 lights each) and asserts the page, free pointer and free size of `threadMemory` are exactly what they were, and mutation (d) below shows it catches a release that is skipped.
- `src/libshader/lights/classicLight.{h,cpp}`: the `classic` table is real. `create` keeps the shader instance of the "shader" handle (a null handle is accepted: every query then answers UNAVAILABLE); `classify` and `sampleDirect` fill up to the capacity given; `runClassic` is the service's form (any number of entries per point, which the fixed capacity of `OrDirectSamples` cannot say before the light runs). The entries are the contract's: `L` is `savedState[0]`, `Cl`, `Ol`, `wi = L / |L|`, `distance` `|L|` (+infinity for a solar entry), class DELTA_POSITION, DELTA_DIRECTION or CONE, `measure` DELTA (NONE for CONE), `flags` DELTA plus `TRACES_OWN_VISIBILITY` from `lightVisibilityEvidence`, `pdf` 0, `lightPoint.P = ref.P + L`, `category` the first category id, `nonDiffuse` and `nonSpecular` read from the entry's saved outputs. Every emission entry is UNSUPPORTED.
- `src/libshader/lights/lightService.{h,cpp}`: `eligibleLights` makes the classic wrapper of each attributes light (kept in the service, destroyed with it), classifies a light without `SHADERFLAGS_NONAMBIENT` as AMBIENT from its flags (never run) and runs every other classic light ONCE over the batch, keeping the run in the `EligibleLight`; `sampleLight` and `sampleDirect` answer from that run (so a light that draws from the sample stream draws what `illuminance`'s own first run draws); a light bound by `AreaLightSource` stays not wired (Phase 9); `pdfEmission` and `evalEmission` answer UNSUPPORTED for a classic handle.
- Measured, per the contract: SC-004 holds for the 17 shipped lights in both formats.

### Results

- macOS (cache OFF, `-j4`; the red option OFF): `-L light_service` 108 of 108 (the 63 and the 45 of Phase 8, with the arena and the recorder checks); `-L 'shading_parity|light_globals|closuremode|volume|arealight|architecture|link'` 1886 of 1886; `-L 'libshader|rslcompile|shading_system|shaderformat'` 90 of 90 (the .rslo and .slo bytes, `Shaders_BytesUnchanged`, `Compiler_Bytes137`, `Sloinfo_Output137` and `ShaderMetadata_Shipped` among them); the byte oracle 1144 of 1144 scenes, 0 differing; the determinism sweep (`-L '^determinism-sweep$' -j2`) 1028 of 1028.
- Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`): the build is clean; `-L light_service` 108 of 108; `shading_parity|light_globals|closuremode|volume|arealight|architecture|link` 1886 of 1886 (the two `MovingDefaults` entries failed on the first run of an earlier scene, below, and pass on the final one); `libshader|rslcompile|shading_system|shaderformat` 90 of 90; the byte oracle 1144 of 1144, 0 differing.
- `LightAdapter_Equals_*`: 34 of 34 bit-identical, 64 points and one entry per point (6 records each, 384 per test); the finite non-zero Cl counts by light (identical in `.rslo` and `.slo` unless noted): distantlight, finite, pointlight, quadlight, raydistant, raypoint, shadowpoint, spherelight, windowlight 64; uberlight 56 (`.slo` 0, below); mtorDirectionalLight 32; shadowdistant 33; spotlight 23; shadowspot 7; arealight, rayarea, shadowarea 0 (NaN, below).
- `LightKind_{Point,Spot,Distant}_AgreesWithShipped`: largest relative difference 1.19e-07 (point), 2.11e-05 (spot), 0 (distant); 64 points each; the spot has 40 samples and 24 points outside its cone on both sides.
- `LightAdapter_Culled` 39 inside and 25 culled, 0 status mismatches; `LightAdapter_MovingDefaults-{rslo,slo}` 1024 points (768 with t > 0.25, 256 with t > 0.75), Cl.r equals 10 - 2 t at every one; `LightAdapter_StateRestored` batch of 81 points, 324 OK samples per state, no difference.

### Mutations (macOS; each restored, then the tree rebuilt and `light_service` 108 of 108)

| # | Mutation | Failing test and check |
|---|---|---|
| a | `runClassicLight` does not call `refreshMovingDefaults` (the reference, which shares it, is moved too) | `MovingDefaults-rslo` and `-slo`: the analytic Cl.r = 10 - 2 t fails at 1024 of 1024 points |
| b | `restoreLightRun` does not restore `lightsExecuted` | `StateRestored`: the fresh state differs after the call |
| c | `beginLightRun(forService)` leaves `freeLights` as it was | `StateRestored`: the populated state's cache entries differ (the free nodes were recycled) |
| d | `ClassicLightRun::release` does not give the arena back | `StateRestored`: `threadMemory` moved |

### Findings for the maintainer

1. **`.slo` defect: `rsl_smoothstep` with two equal edges.** `uberlight` is black in `.slo` (0 of 64 points) and lights 56 of 64 in `.rslo`, in the same scene. Found with a probe copy of the shader (removed afterwards) that returned the factors in `Cl` and `Ol` in both formats: `smoothstep(cuton - nearedge, cuton, z)` (nearedge defaults to 0, so the edges are equal) is 1 in the interpreter at the points where z is above the edge and 0 in the JIT. The cause is `rsl_smoothstep` in `src/libshader/shading/rslOps.cpp`: `t = (b - a > 1e-20f) ? (v - a) / (b - a) : 0`, which answers 0 for equal edges whatever `v`; RISpec 3.2 makes it 0 below the edge and 1 at or above it. The test lists the one exception (`uberlight`, `slo`, with this reason); the adapter's bit equality with `iterateLights` is still asserted for it. No GitHub issue was found for it (`gh issue list --search smoothstep` is empty).
2. **The first session of a process is not like the later ones, for `windowlight`.** The light vector of its `solar(-path, 0)` is `(0, 0, -0.99999994)` in the first session of a process and `(0, 0, -1)` in every later one (whichever side runs first; `iterateLights` shows it too, so it is not the adapter), and 35 of its 64 Cl differ with it. The cause was not found (its defaults are points in "world" space). The Equals test discards one session and compares the next two.
3. **`arealight`, `rayarea` and `shadowarea` are NaN as classic lights** (`illuminate(P, N, PI/2)` with the emitter's own P and N, which a `LightSource` has not: N is 0). Three exceptions (six entries, both formats) in the test with this reason; the equality, NaN bits included, is still asserted; `LightBound_*` (Phase 9) is where they light a receiver.
4. **Scene fragility between platforms, found on Linux.** The first `lt-adapter-moving.rib` copied the cellshading scene, whose light is IN the receiver's plane: `Ns . L` is rounding noise there, and 14 of 1024 points were culled on Linux and none on macOS. The light is now 3 units in front of a plane whose normal faces it.
5. **A friend in `CShadingContext` fails `ShadingScope_Greps` S1c**: `ClassicLightRun` first declared one; its members are public now.
6. The recycled `instance` of a cached light entry (Phase 7) is unchanged and still for the bug queue; the classic adapter is not affected.

## Phase 9 tests (T101 to T106), written red-first

Registered under the red guard, 32 ctest entries in 6 programs (T102 per hider, T103, T104, T104a, T105, and one more from the coordinator's review), none implemented. They compile against the Phase 5 API, so their red is by assertion.

| Test | Program | What it asserts |
|---|---|---|
| `LightBound_Irradiance_{quad,disk}-{rslo,slo}-{reyes,zbuffer,raytrace}` (12) | `test_bound_irradiance.cpp` | SC-003: the service's estimate on spec 057's quad and disk probes (the shipped arealight, intensity 10, the receiver at z = 4; closed form by double-precision quadrature, which reproduces probe_expected.py's 1.178695 for the quad) converges: `mcCheck` on the mean over the points of 1024 calls (5 sigma and at most 2%), every point within 5 of its own standard errors of the closed form and of 5 combined standard errors of `iterateBoundAreaLight`'s 1024-sample estimate, and the rms relative error falls by at least a fifth at each factor of four (16, 64, 256 samples; a half is expected) |
| `LightBound_Measure-{rslo,slo}` | `test_bound_measure.cpp` | US3-2, FR-020: `measure AREA`, class AREA, flags exactly `GEOMETRY_IN_CONTRIBUTION`, `pdf` 1/totalArea (4), `pdfSelect` 1, opacity 1, Cl above 0, the light point on the emitter (x = 3, y and z in range, the normal -x), `wi` toward it, `distance` its length; `pdfDirect` at each sample's own point and direction returns the same pdf and measure bit for bit |
| `LightBound_NoEmitter-{rslo,slo}` | same | US3-3: a bound light whose block holds only a `Points` primitive is never in the eligible list (40 calls per batch), and spec 057's "has no emitting geometry" report appears once in the session |
| `LightBound_MixedScene-{rslo,slo}` | same | US3-4: the bound light (class AREA, measure AREA) and a classic pointlight (DELTA_POSITION, DELTA) in one list |
| `LightBound_SelfSkip-{rslo,slo}` | same | edge case: the emitter is visible and shaded by the consumer; for its own points the light is not eligible, for the receiver plane it is |
| `LightBound_Off-{rslo,slo}` | same | FR-020: `Attribute "arealight" "string mode" ["off"]` on the receiver: not eligible |
| `LightBound_MovingDefault294-{rslo,slo}` | `test_bound_moving_default.cpp` | FR-019, #294: `lt_bound_moving` (Cl = x of the "shader" space origin + 10) under camera motion: at shutter fraction 0 the service equals `iterateBoundAreaLight` (10); at the point's fraction t the service gives 10 - 2 t while the reference stays 10; the header says the expectation flips when #294 is fixed |
| `LightBound_EmitterMotion-rslo` | `test_bound_emitter_motion.cpp` | the emitter translates by (0, 1.5, 0) in `MotionBegin`: with the same draws the service's emitter point at fraction t is the point at 0 plus (0, 1.5 t, 0) for t in 0, 0.25, 0.5, 0.75, 1; normal unchanged; a seam point light answers bit for bit the same at every fraction |
| `LightKind_Mesh_SolidAngleConversion` | `test_kind_mesh.cpp` | US1-5 with an `IAreaLightSampler` double (a 2 x 2 quad): `pdf = r^2 / (|cos thetaL| A)` from the sample's own point and normal for receivers in front, beside and tilted; a receiver IN the emitter's plane (cos 0) and one BEHIND it answer NO_SAMPLE (measure NONE, pdf 0, zero contribution); class AREA, measure SOLID_ANGLE, Le = (2, 1, 0.5) |
| `LightKind_Mesh_DensityAgainstDraws` | same | the density against what the kind DRAWS, not against its own formula: E[1/pdf] over area-uniform draws is the quad's solid angle (Van Oosterom and Strakosh) and E[(n.w)+/pdf] its Lambert irradiance (polygon closed form), `mcCheck` at N = 64 batches of 1024 |
| `LightKind_Mesh_PdfAgreement` | same | `pdfDirect` at the sample's own point and direction returns its pdf and measure bit for bit |
| `LightKind_Mesh_AreaProportional` | same | the real emitter set (`lt-bound-mesh.rib`: five triangles of areas 6.71, 0.84, 0.17, 0 (degenerate) and 1.68 in a tilted plane under `Translate 3 0 2` and the NON-UNIFORM `Scale 1 3 0.5`, the bound light switched off on the receiver): chi-square at p = 0.001 (3 degrees of freedom, 16.266) of 102400 draws against the TRANSFORMED areas, the degenerate face never drawn, every point inside a triangle, and the sampler's `totalArea` equals the sum of the areas (9.39148561 against 9.39148551, measured) |
| `LightKind_Mesh_DensityOnScene` | same | on that scene: the point's normal is the true normal of the transformed triangle (inverse transpose of the non-uniform scale), every pdf equals r^2 / (|cos| totalArea) from it, and E[1/pdf] is the sum of the triangles' solid angles at every receiver point |
| `LightService_EligibleLights_OtherBatch-{rslo,slo}` | `test_service_stale_list.cpp` | the coordinator's point 1, below |

Scenes: nine new in `gen_scenes.py` (45 in all); the test light `lt_bound_moving`; `boundTestSupport.h` (closed forms, the mesh table, a seam-frame scope, an `IAreaLightSampler` double, a PCG and the p = 0.001 chi-square quantiles of spec 057's frequency checks).

### An EligibleLights is valid only for its batch (contract and test)

`eligibleLights(ref)` keeps each classic light's run, and `sampleLight` only compared `ref.n` before answering from it, so a list used with another batch of the same n gave samples of the first batch. Proposed and pinned: DETECT it. A list that holds a stored run holds a 64-bit fingerprint of the batch's inputs to a classic run (n and the values of P, Ns, cosAngle and time: not Ng and wo, which the run does not read; by value, so a copy in other buffers is the same batch), and `sampleLight` and `sampleDirect` answer UNAVAILABLE at every point for a batch with another fingerprint. A list with no stored run (seam and bound lights only) is not checked: its answers are recomputed per call. Written into light-service.md under `EligibleLights`; `LightService_EligibleLights_OtherBatch` pins it (a copy gives the same answer bit for bit; a changed P, Ns, cone cosine or shutter fraction gives UNAVAILABLE for both entry points; a list made for the changed batch answers it).

### Mutations to run at T112 to T113 (contracts/tests.md; each must fail what is named, and the mesh one must fail ONLY the density tests)

| Mutation | Must fail | Must still pass |
|---|---|---|
| `mesh`'s pdf drops its r^2 (the sample's point and `Le` untouched) | `SolidAngleConversion`, `DensityAgainstDraws`, `DensityOnScene` | `AreaProportional` (the draws are the same), `PdfAgreement` (sample and pdfDirect share the expression) |
| the service skips `refreshMovingDefaults` on the bound light | `LightBound_MovingDefault294` | the rest |
| the bound sample applies `V / (n pdfA)` (the renderer's own weight) | `LightBound_Irradiance_*`, `LightBound_Measure` | |
| the stale-list check is removed | `LightService_EligibleLights_OtherBatch` | |
| the receiver skip (`receiver->areaLight == light`) is removed | `LightBound_SelfSkip` | |
| the controls `off` are ignored | `LightBound_Off` | |

### Red evidence

Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`, the red option ON for the run, OFF in the tree's cache before and after): the eight targets and `lights_shaders` (`lt_bound_moving`) build clean; all 32 entries fail, each for the missing implementation. Measured by the parts that already work: the reference (`iterateBoundAreaLight`, 1024 entries per point) is within 5 standard errors of the closed form at every point of the quad and disk scenes in every hider (64 points under raytrace, 81 under reyes), so the scenes and the quadrature agree; spec 057's report appears once for the no-emitter scene (40 calls per batch); the mesh scene's sampler reports totalArea 9.39148561 against the five faces' 9.39148551 (the degenerate face and the non-uniform scale included); the self-skip scene has one batch of the emitter's own points and one of the receiver plane. The bound light is listed (as not wired) for the no-emitter, self-skip and off scenes, its samples are UNAVAILABLE, the mesh kind answers UNAVAILABLE (class not wired), and the stale list answers the 256 changed points from the stored run.

macOS (the red option ON for the run, OFF again in the cache afterwards): the same eight targets build and the same 32 entries fail with the same numbers (the reference within 5 standard errors of the closed form at 0 of 64 or 81 points in every one of the twelve irradiance entries, the no-emitter report once, totalArea 9.39148561 against 9.39148551, 510 moving-default points without a service sample, 256 stale-list points answered from the stored run). Both build trees' caches hold `OPENRENDER_041_RED_TESTS:BOOL=OFF` (read back from `CMakeCache.txt` on each machine).

## Phase 9 implementation (T107 to T113)

T107 approved by the coordinator (2026-12-11), with two additions written with the implementation: (1) `ref.time` is what the run uses; (2) a mesh seam light with no area-light sampler, or with an identity that names a light with no emitters, answers without a sample and without a crash. Detection of a stale list by value approved, a NULL Ns, cosAngle or time hashed as the zeros the run treats it as.

### What was written

- `CShadingContext::serviceSampleBoundLight(light, info, ref, u1, u2)` (public, shading.h/.cpp, beside `serviceRunClassicLight`; `iterateBoundAreaLight` is not edited: its body is identical to the one in the starting blob, `git cat-file -p 0b9a2fe3...`, 119 lines, no difference): one iteration of its loop with the caller's draws; the emitter points are drawn through the context's `IAreaLightSampler`, the light runs once 0-D over a composite varying table, `refreshMovingDefaults` at `ref.time`, the first entry's Cl and Ol; no `V / (n pdfA)`, no probe; the state and the thread arena as before.
- **ref.time.** `beginLightRun(forService)` takes the batch's fractions (`runFraction`) and points `ss->shutterFraction` at them for the run; `restoreLightRun` puts the state's back. Both the classic and the bound run read the moving defaults, the coordinate-system lookups and (bound) the emitter points at `ref.time`. A NULL `time`, `cosAngle` or `Ns` is a buffer of zeros (the contract says so in classic-adapter.md "Phase 9 decisions"; the coordinator's two statements, "NULL: the state's own" for time and "0 for the last two" for the fingerprint, are reconciled as zeros: shutter open). Pinned for the classic light by `LightAdapter_MovingDefaults` (`lt_moving_default` over the batch with every fraction replaced by 0 gives 10 at every point, by 0.75 gives 8.5) and by `LightAdapter_StateRestored` (the snapshot holds `ss->shutterFraction` and the run's batch has fractions of its own); for the bound light by `LightBound_MovingDefault294` and `LightBound_EmitterMotion`.
- `src/libshader/lights/classicLight.cpp`: the `boundarea` table is real (classify AREA; `sampleDirect` fills measure AREA, `pdf (float)(1 / totalArea)`, flags GEOMETRY_IN_CONTRIBUTION, `wi` and `distance` toward the emitter point, the point's nine globals; a culled point or a point the sampler could not draw is NO_SAMPLE; `pdfDirect` returns the same expression).
- `src/libshader/lights/meshLight.cpp`: the `mesh` kind is real (reaches the context through the host; `Le = intensity x lightcolor`; `pdf = (float)((r^2 / |cos thetaL|) / totalArea)`, one expression for the sample and `pdfDirect`; NO_SAMPLE behind the emitter, in its plane or below cosine 1e-6; UNAVAILABLE with no sampler or no emitting area, classified NOT_WIRED so never selected).
- `src/libshader/lights/lightService.{h,cpp}`: the service passes the shading context as the host to every seam kind; a light made by `AreaLightSource` is listed as `boundarea` (class AREA) unless the receiver is among its emitters, the controls resolve to off or to no samples, or it has no area (those are not listed; spec 057's report is the first `areaLight()` call's, once); `eligibleLights` stores the batch fingerprint (FNV-1a over n and the values of P, Ns, cosAngle, time) in a list that holds a stored run, and `sampleLight` and `sampleDirect` answer UNAVAILABLE at every point for another batch; `pdfDirect` runs the bound kind.

### Results

- macOS: `-L light_service` 142 of 142 (the 108 of Phases 1 to 8 and the 34 of Phase 9); `shading_parity|light_globals|closuremode|volume|arealight|architecture|link` 1900 of 1900; `libshader|rslcompile|shading_system|shaderformat` 90 of 90 (the `.rslo` and `.slo` bytes unchanged); byte oracle 0 of 1144 differing; the determinism sweep (`-L '^determinism-sweep$' -j2`) 1028 of 1028.
- Linux (GCC 13 `-Werror`): the same three labels 142, 1900 and 90, all passing; byte oracle 0 of 1144 differing; the tree's cache `OPENRENDER_041_RED_TESTS:BOOL=OFF` (read back at the end of the run).
- Recorded series (macOS; Linux agrees): quad on raytrace, mean over the points 82.2356 against the closed form 82.1306 (bound 0.31, N 1024, sigma 2.0), rms relative error 0.0400, 0.0197, 0.0089 at 16, 64 and 256 samples (ratios 0.49 and 0.45); quad on reyes and zbuffer 0.0374, 0.0193, 0.0097; disk on raytrace 0.1415, 0.0695, 0.0351 and on reyes 0.1428, 0.0776, 0.0391 (ratios 0.49 to 0.54, a half expected); `.rslo` and `.slo` give the same numbers. `LightKind_Mesh_*`: chi-square 2.937 (3 dof, critical 16.266) with the triangles drawn 73177, 9217, 1765 and 18241 times of 102400 against 73143, 9143, 1829 and 18286 expected and none on the degenerate face; E[1/pdf] 0.89372 against the solid angle 0.89318 (bound 0.0042), E[(n.w)+/pdf] 0.77660 against 0.77604 (bound 0.0053), the scene's mean 1.00052 (bound 0.009); pdfDirect equals the sample's pdf at 256 of 256 points.

### Mutations (macOS; each restored, the tree rebuilt, `light_service` 142 of 142)

| # | Mutation | Failing | Still passing |
|---|---|---|---|
| M1 | `mesh`'s pdf uses r in place of r^2 | `LightKind_Mesh_SolidAngleConversion`, `_DensityAgainstDraws`, `_DensityOnScene` | `_AreaProportional` (the draws are the same), `_PdfAgreement`, `_NoSampler`, `_NoEmitters` |
| M2 | the bound sample skips `refreshMovingDefaults` | `LightBound_MovingDefault294-{rslo,slo}` | |
| M3 | the bound sample multiplies Cl by totalArea (the renderer's own weight) | `LightBound_Irradiance_*` and `LightBound_Measure-{rslo,slo}` (the first run of this mutation left Measure green: `Measure` now also checks Cl against the shader's own value, intensity x cosine / r^2) | |
| M4 | the stale-list check is removed | `LightService_EligibleLights_OtherBatch-{rslo,slo}` | |
| M5 | the receiver skip is removed | `LightBound_SelfSkip-{rslo,slo}` | |
| M6 | the controls `off` are ignored | `LightBound_Off-{rslo,slo}` | |
| M7 | the run keeps the state's fractions (ref.time ignored) | `LightBound_MovingDefault294-{rslo,slo}`, `LightAdapter_MovingDefaults-{rslo,slo}` (the 0 and 0.75 checks) | `LightBound_EmitterMotion` (the emitter points take ref.time directly, not through the state's fractions), `LightAdapter_StateRestored` |

Two things the mutation runs found in the tests, both fixed: the first M7 did not compile (an unused parameter under `-Werror`) and so ran the old binaries, which proved nothing; M3 left `Measure` green.

### Findings

- The two statements about a NULL time conflict (state's own against zeros); resolved as zeros (see above). Reported to the coordinator.
- `sampleEmitters` is given `ref.time`, a 0..1 fraction. `iterateBoundAreaLight` gives it `varying[VARIABLE_TIME]`, which is the fraction unless a shader of the receiver reads `time` (then `complete()` rescales it to shutter units). For a shutter other than the unit interval the two differ in that case; not changed (`iterateBoundAreaLight` is not edited; the Phase 9 scenes use `Shutter 0 1`).


## Phase 9 follow-up: a bound light's sample carries every entry (T101a)

**The gap.** `serviceSampleBoundLight` kept only the first entry the light pushed, while `iterateBoundAreaLight` scales and keeps every one: a bound light with two `illuminate` constructs lost energy in the service. **Decision (coordinator):** the sample's `Cl` is the sum of the `Cl` of the entries whose tag is 0 at the point, a point is a sample when any entry is, its `Ol` is the first executed such entry's (illuminance walks the list newest first, so a surface sees the first construct's `Ol` after the loop; the coordinator's precision, 052 measured it), the category and the direction stay the emitter point's (classic-adapter.md "Phase 9 decisions").

**Test, written first.** `tests/lights/shaders/lt_bound_two.sl`: two constructs that together equal `arealight` (the first inside a cone of 0.6 radians about the emitter's normal gives all of arealight's `Cl` and `Ol` 0.25; the second over the hemisphere gives all of it outside that cone and 0 inside, `Ol` 0.5; so the expected `Ol` is 0.25 inside the cone and 0.5 outside). `LightBound_TwoConstructs-{rslo,slo}` (`test_bound_two.cpp`, scene `lt-bound-two.rib`): per sample the contribution is arealight's own value at the sampled emitter point (1e-4), `Ol` is 0.25 inside the cone and 0.5 outside, samples inside and outside the cone both occur, no point is without a sample, and the mean irradiance passes `mcCheck` against the closed form of the probe and every point agrees with the entries of the public `iterateLights`.

**Red evidence (macOS, tree with the first-entry-only code, which is also the mutation "first entry only").** Both formats: `47221 points without a sample`, `0 samples outside the cone`, `107169 wrong Ol channels`, mean irradiance 39.69 against 104.08 (bound 0.93), 81 of 81 points outside 5 standard errors of the closed form and of the reference's mean (Linux: both fail as well). The inside-the-cone samples had the right `Cl` (worst relative error 2.96e-07), which is why the test also asserts the samples outside it.

**The `Ol` rule (coordinator's precision).** `illuminance` walks the light list newest first, so the last entry a surface processes, and the `Ol` it sees after the loop, is the FIRST construct executed. The sample's `Ol` is therefore the first executed entry's among those that keep the point: 0.25 inside the cone of `lt_bound_two` (both constructs keep the point), 0.5 outside (only the second does). The test asserts exactly that; the first version of the code (and test) took the last entry's.

**Mutations (macOS; each restored, the tree rebuilt, `light_service` 144 of 144).**

| Mutation | Result |
|---|---|
| first entry only (the tree before the fix, which is the red evidence above) | `LightBound_TwoConstructs-{rslo,slo}` fail: 47221 points without a sample, 0 samples outside the cone, mean 39.69 against 104.08 |
| `Ol` is the last kept entry's (`if (firstKept || true)`) | both fail: 107169 wrong `Ol` channels (every inside-the-cone point), every `Cl`, sample and energy check still passes |

**Green (macOS).** Both pass with the sum; `light_service` 144 of 144 (142 plus the two), `shading_parity|light_globals|closuremode|volume|arealight|architecture|link` 1902 of 1902, `libshader|rslcompile|shading_system|shaderformat` 90 of 90. `iterateBoundAreaLight` is untouched (the diff hunks are inside `serviceSampleBoundLight`).

## Phase 10 tests (T114 to T116), written red-first

Files: `tests/lights/emissionTestSupport.h` (the state snapshot and its comparison, the queries and the asks), `test_bound_emitted_power.cpp`, `test_bound_emission_density.cpp`, `test_bound_emission_outside_shading.cpp`, the sections `EmittedPower`, `EmissionDensity`, `EmissionNoSampler`, `EmissionNoEmitters` of `test_kind_mesh.cpp`; shaders `lt_random_bound.sl`; scenes `lt-bound-random.rib`, `lt-bound-cull.rib`. Two inert test observers were added to `shading.h` (`boundDrawDimension()`, `freeStateCount()`); no behaviour.

| Test | What it pins |
|---|---|
| `LightBound_EmittedPower-{rslo,slo}` | quad probe, 32 x 2048 samples: every sample OK, measures AREA/SOLID_ANGLE, flag GEOMETRY_IN_CONTRIBUTION, pdfSelect 1, origin on the quad, unit direction in the emitter's hemisphere, Le = 10 (d . N) per channel (1e-4), power pi x 10 x 4 by `mcCheck` with `Le / (pdfPosition pdfDirection pdfSelect)`, `pdfEmission`/`evalEmission` at the sample's own point bit for bit |
| `LightBound_EmissionDensity-{rslo,slo}` | the reported densities against what is drawn: bins of y, z, cos theta and the azimuth (chi-square p = 0.001), `pdfPosition` = 1/totalArea and `pdfDirection` = 1/(2 pi), `E[h/pdf]` for h = y^2, (z-2)^2, (d.N)^2, d_y^2 and the product. It is the only test that reads the density values, so a mutation that reports the cosine density for the uniform draws (the weight of the power stays the constant pi I A) fails this and no other |
| `LightBound_EmissionOutsideShading-{rslo,slo}` | `arealight`, `lt_random_bound` (random() in Cl) and `lt_cull_all` (a run that pushes no entry) asked inside a shading call (consumer hook, draws made non-default first) and in a double hider's rendering loop (`lt_emission_double`, no shading call; and again with the context's state pointer set to null): n = 2 maxGridSize() + 5 answered; the answers inside and outside are equal bit for bit; asking twice gives the same answer; Le of `lt_random_bound` takes at least 100 values in [0.5, 1]; after each ask, after an early exit (no area-light sampler: UNAVAILABLE) and after a failed run (NO_SAMPLE) the state pointer and its fields, `inShadow`, the draw cursor and its dimension, the free-list length and the thread arena's top are as before |
| `LightKind_Mesh_EmittedPower`, `_EmissionDensity`, `_EmissionNoSampler`, `_EmissionNoEmitters` | the mesh kind's emission: power pi A Le per channel (constant, 1e-5, and `mcCheck`), cosine-weighted direction (`|d.N|/pi`), position 1/A, bins and `E[h/pdf]`, and UNAVAILABLE with no sampler or no emitters |

**Finding while writing them.** A hider's context holds a current shading state outside any shading call (a dormant one), so the guard test records which it is and also runs with the pointer set to null.

**Red evidence.** macOS (`OPENRENDER_041_RED_TESTS=ON`, `-j4`): 10 of 10 fail by assertion (`LightBound_EmittedPower-*`: 0 of 65536 samples OK; `_EmissionDensity-*`: 0 of 262144; `_EmissionOutsideShading-*`: 0 of 517 OK, early exit answers UNSUPPORTED not UNAVAILABLE; mesh sections: 0 samples, 0 of 256 UNAVAILABLE). Linux (GCC 13 `-Werror`, `-j2`): all 12 (those plus the two TwoConstructs) fail, every target builds. The guard checks hold trivially until the emission exists; their power is shown by mutation (a) at T122.

**Mutations planned for T122 (each must fail what is named).** (a) the guard does not restore on an early exit: `LightBound_EmissionOutsideShading-*` (state fields, cursor, dimension, free list); (b) the run takes its keys from the current state: `LightBound_EmissionOutsideShading-*` (inside differs from outside; `lt_random_bound`); (c) the reported `pdfDirection` becomes `|d . N| / pi` in the one function the sample and `pdfEmission` share, the draws unchanged: only `LightBound_EmissionDensity-*` fails.

**A bug of the test found by the Linux red run.** `disturbDraws` gave `bindDraws` a one-element counts array; `bindDraws` indexes it by vertex, and the first red build crashed `LightBound_EmissionOutsideShading-slo` on Linux (SegFault, no output) while macOS ran. The array is 64 entries now and the program turns off stdout buffering so a crash keeps its lines. After it, both formats fail by assertion on both platforms (rslo and slo: 0 of 517 samples OK, early exit answers UNSUPPORTED instead of UNAVAILABLE).


## Phase 10 implementation (T117 to T123)

### What was written
- `CShadingContext::serviceEmitBoundLight(light, frame, n, points, dir, time, keys, Cl, kept)` (`shading.{h,cpp}`) with the guard `EmissionStateScope` (a nested struct, not a friend): it saves `currentShadingState`, `inShadow`, the draw cursor and `drawCursorDim`, takes a state off the free list (or `newState()`) and puts all of them back, and the state on the free list, in its destructor. Per chunk of at most `maxGridSize()` samples the state is set up with the list of `shadeVolumeSegments()` (0-D, the nine light-surface globals from the points, `Ps = P + dir`, `time`, `Ns` 0, `costheta` -1, the point keys `keys[i]` alone, a batch key from the light and the chunk's first key, the world attributes) and what `fillPointKeys()` resets; each chunk is wrapped in `memBegin(shaderStateMemory)` and `memBegin(threadMemory)` and `Cl` (the sum over the entries that keep the point) is copied out before the `memEnd`s. `boundLightKey()` is the sampling key of a light. The illumination-hook test reads `getServices()`, not the `SVC` macro: with no current state the macro would dereference null (found by the Linux run of the test with the pointer nulled).
- `boundarea` emission (`classicLight.cpp`): the position from the photon-site stream of the sample's key, the direction uniform on the hemisphere (`lightmath::uniformHemisphere`, new), `pdfDirection` one function shared by the sample and `pdfEmission`, `evalEmission` runs the shader at the caller's point. `mesh` emission (`meshLight.cpp`): position by area, cosine direction, `Le = intensity x lightcolor`.
- `lightService.cpp`: the emission set (`emissionLights`: the frame's bound lights that emit, then the seam lights), the kind and instance of a handle (`emissionOf`), the host passed to every kind, the samples of one light gathered and asked alone (a sample never depends on its neighbours), `pdfEmission` and `evalEmission` by handle; `UNAVAILABLE` for a frame with lights of its own and no area-light sampler.
- The Phase 10 registrations are out of the red guard.

### Results
macOS: `LightBound_Emi*`, `LightKind_Mesh_Emi*` and `LightBound_TwoConstructs` 15 of 15; `light_service` 158 of 158; the Phase 9 labels (`shading_parity|light_globals|closuremode|volume|arealight|architecture|link` 1902, `libshader|rslcompile|shading_system|shaderformat` 90) and `-L gi_split` (11) all pass; the oracle: 1144 renders, 0 differing; the determinism sweep 1028 of 1028; `LightBound_EmissionOutsideShading` repeated 6 times, no crash.

### Mutations (macOS; each restored, the tree rebuilt, `light_service` 158 of 158)
| Mutation | Fails |
|---|---|
| (a) the guard puts back nothing (state pointer, `inShadow`, draw cursor and dimension) | 10 of 15: `LightBound_EmissionOutsideShading-*` and every test that runs the emission inside a shading call (the state pointer is left on the freed state) |
| (b) the run takes its point keys from the current state | `LightBound_EmissionOutsideShading-{rslo,slo}` only (inside differs from outside) |
| (c) `pdfDirection` reported as `|d . N| / pi`, the draws unchanged | `LightBound_EmissionDensity-{rslo,slo}` only (the power's weight stays the constant pi I A) |
| (d) the point key is `keys[i] + i`, the key by position in the chunk | `LightBound_EmissionOutsideShading-{rslo,slo}` only (the sample alone against in the batch) |

### Found while writing the tests
- The sampler's `N` is not unit length (it carries the polygon's scale); the shader normalizes it, the tests do too.
- A hider's context holds a dormant state outside a shading call whose counts are not to be read: the snapshot of the guard test copies the points' contents only inside a shading call (the first Linux crash was a read of a dormant state).
- A mutation that is on disk while the tree is synced to Linux is synced with it (the first Linux run of this phase ran mutation (a)): the Linux chains were redone on the restored tree.


## Phase 11 tests (T124 to T126), written red-first, and the batch key of an emission run

### The batch key (coordinator's point, decided: derive it from the light alone)
`ss->batchKey` of `serviceEmitBoundLight` mixed `keys[first]` and the chunk offset, so a light shader's uniform draw would depend on the chunk a sample falls in and on its chunk-mates. The decision: the batch key is `mix(boundLightKey, tag)`, a function of the light alone (classic-adapter.md "Emission"). It cannot be pinned with a uniform-random test light: the RSL compiler refuses to assign `random()` or `urandom()` to a `uniform` variable (`Error: Can not assign to uniform variable r`, measured with oshader, both forms), so no shader reaches the batch key and there is nothing to observe through a program. `LightBound_EmissionBatchKey` (`test_bound_emission_batchkey.cpp`) is a source scan of the one `ss->batchKey =` assignment inside `serviceEmitBoundLight`: it must name `shaderKey` and none of `keys`, `first`, `chunk`; its `fixture` argument scans a copy of the old assignment and must fail (`LightBound_EmissionBatchKey_Fixture`, WILL_FAIL), so a scan that reads nothing cannot pass. A first try with `lt_uniform_bound.sl` failed to compile and was removed. The varying draws are pinned where they are observable (`LightBound_EmissionOutsideShading`, `lt_random_bound`: a sample alone against in the batch, bit for bit).

### The tests
`CLightService::visibility(ref, answer, requested, out)` is declared with a stub that answers every entry approximately (transmittance 1, valid only against APPROXIMATE), so the tests are red by assertion. One result per ENTRY, from the reference point of the point the entry belongs to (`first[p]`, `count[p]`).

| Test | What it pins |
|---|---|
| `LightVisibility_ExactNeverSilent` (`test_visibility_contract.cpp`, a context with no hider, a tracer double and a world bound of [-10, 10]^3, hand-built answers) | PROBED: one probe per sample entry of class DELTA_POSITION or AREA, transmittance 0 against a blocking tracer and 1 against a clear one, EXACT, valid for both requests; the ray (from the reference point, unit direction, `t + tmin` the distance, `ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`, the point's time, depth 1, no excluded light); WORLD: DELTA_DIRECTION and INFINITE end at the world bound's exit along `wi` (10, 8, 11); OWN: `TRACES_OWN_VISIBILITY` is not probed, transmittance 1, APPROXIMATE, valid false against EXACT; NOTRACER: no tracer gives APPROXIMATE, valid false against EXACT; NONE: a NO_SAMPLE, UNSUPPORTED, AMBIENT or CONE entry is not probed, transmittance 0, EXACT; MIXED: two points, entry order, each probe from its own point; and the invariants of "never silent" over every row and both requests. The max-depth row needs services that answer `MaxRayDepth`: it is `LightVisibility_MaxDepth` |
| `LightVisibility_Exact_{occluder,clear}-{reyes,zbuffer,raytrace}` (`test_visibility_render.cpp`, scenes `lt-vis-occluder.rib`, `lt-vis-clear.rib`) | a seam `rect` light at x = 3 and a wall at x = 1.5 between it and the receiver, flagged transmission visible (occluder) or not (clear): every sample EXACT, valid for both requests, transmittance 0 and 1 |
| `LightVisibility_SelfShadowing{,Clear}-<hider>-{rslo,slo}` (`lt-vis-self.rib`, `lt-vis-self-clear.rib`) | `shadowspot` (visibility evidence): no probe reaches the tracer (a counting tracer in front of the hider's), APPROXIMATE, transmittance 1, valid false against EXACT and true against APPROXIMATE; `pointlight` and `distantlight`: one probe per sample entry, EXACT, transmittance 0 behind the wall and 1 with the wall unflagged (the distant ray ends at the world bound's exit, past the wall) |
| `LightVisibility_EmitterNeverBlocksItself-<hider>` (`lt-vis-emitter.rib`) | the quad probe's emitter flagged transmission visible: a `boundarea` sample and a `mesh` seam light's (identity = the bound light) are EXACT with transmittance 1; the control: a ray from the receiver through the emitter point and one unit past it IS blocked by the flagged emitter with nothing excluded and is not with the light's identity excluded (it passes already: the tracer's own behaviour) |
| `LightVisibility_MaxDepth-<hider>-{limit,below}` (`test_visibility_maxdepth.cpp`, `lt-vis-maxdepth0.rib` and `1.rib`) | `Option "trace" "int maxdepth" [N]`, the consumer's context at ray depth 0: N = 0 (at the limit): APPROXIMATE, transmittance 1, valid false against EXACT, NO probe at the tracer, never EXACT with transmittance 1; N = 1: EXACT, valid, transmittance 0, one probe per sample entry |

The harness lists four lights where the scene has three classic ones (one is AMBIENT, not one of them): the self section takes the non-ambient ones in RIB order.

### Red evidence (`OPENRENDER_041_RED_TESTS=ON`)
macOS and Linux (GCC 13 -Werror): 26 of 30 fail by assertion, every target builds. `LightVisibility_ExactNeverSilent`: no probe made, quality APPROXIMATE, transmittance 1; every render test: 648 (reyes, zbuffer) or 512 (raytrace) sample entries, all "not EXACT, not valid for EXACT", the occluder cases with transmittance 1; `LightBound_EmissionBatchKey` fails (the assignment names `keys` and `first`). The four that pass are `LightVisibility_MaxDepth-*-limit` (the stub's approximate answer is what the limit row asks for: the test earns its keep at T128, where a probe taken at the limit would answer EXACT with transmittance 1) and `LightBound_EmissionBatchKey_Fixture` (WILL_FAIL). Both caches are OFF afterwards.


## Phase 11 implementation (T128 to T131)

### What was written
`CLightService::visibility` (`lightService.cpp`) as visibility.md's table states, in the order of its rows (see contracts/visibility.md "Decisions of Phase 11"), with `libshader::occluded` for the probe; `OrDirectAnswer::{excludeLight, lightKey}` filled by `sampleLight` and `sampleDirect` (`annotate`; the public functions wrap `sampleLightImpl` and `sampleDirectImpl`); `boundAreaShaderOf` and `meshEmittersOf` give the identities; the batch key of an emission run is `mix(shaderKey, tag)` (one line of `serviceEmitBoundLight`). The Phase 11 registrations are out of the red guard. The first run of the whole set was green on macOS (32 of 32).

### Batch key: who else reads `ss->batchKey`
Nothing else during an emission run. The readers of `batchKey` in `src/` are `drawSubstream`'s `vertex < 0` branch (reached only by `drawRandom(code->uniform ? -1 : drawVertex, ...)` of the interpreter's `random()` and `urandom()`, `RANDOMFEXP` and `RANDOMVEXP`, and the JIT's equivalent) and its writers (`fillPointKeys`, the volume step, the emission run). The texture, gather, occlusion and trace builtins bind their streams through `bindDraws(vertex >= 0, ...)` and the point keys, so they never read it. `LightBound_EmissionOutsideShading` (the varying `random()` of `lt_random_bound`, a sample alone against in the batch, inside against outside) passes unchanged after the change (macOS both formats, Linux the `.slo` format, six repeats each, and the full run of both platforms).

### Results
macOS: the Phase 11 tests, `LightBound_EmissionBatchKey{,_Fixture}` and `LightBound_EmissionOutsideShading` 32 of 32; `light_service` 188 of 188; `shading_parity|light_globals|closuremode|volume|arealight|architecture|link` 1908 of 1908; `libshader|rslcompile|shading_system|shaderformat` 90 of 90; `-L gi_split` 11 of 11; the oracle 1144 renders, 0 differing; the determinism sweep 1028 of 1028. Linux (GCC 13 -Werror): `light_service` 188 of 188, 1908 of 1908, `gi_split` 11 of 11, the oracle 0 differing, six repeats of the Phase 11 tests and `LightBound_EmissionOutsideShading` pass; `libshader|...` passed 89 of 90 on the first run: `Compiler_NoNewShadowWarnings` found the stale `tests/lights/shaders/lt_uniform_bound.sl` that `sync_linux.sh` does not delete (the Mac tree had removed it), so the three files of the abandoned uniform test were removed from the Linux tree by hand and the test re-run.

### Mutations (macOS; each restored, the tree rebuilt, `light_service` 188 of 188)
| Mutation | Fails |
|---|---|
| `visibility` reports EXACT for a self-shadowing light (the `TRACES_OWN_VISIBILITY` row removed: the light is probed and EXACT) | 13 of 32: `LightVisibility_ExactNeverSilent` and the ten `LightVisibility_SelfShadowing{,Clear}-*` |
| `visibility` probes even at the limit and takes the answer as EXACT (`atLimit` ignored; the hider refuses the probe and answers "unblocked") | exactly the three `LightVisibility_MaxDepth-{reyes,zbuffer,raytrace}-limit` (EXACT with transmittance 1 behind the flagged wall, and a probe at the tracer where none is allowed): the three that passed on the stub fail |
A first version of the second mutation left `atLimit` unused (`-Werror`), the build failed and the run was of the previous binaries; it was redone with `(atLimit && false)`.


## Phase 12 tests (T132, T133) and the depth rule's gap

### The depth rule when the limit cannot be read (coordinator's condition)
Phase 11 probed as normal when the services did not answer `MaxRayDepth`. At the limit the hider refuses the probe and answers "unblocked": the answer would have been EXACT with transmittance 1, the silent lie this phase rules out. Now a limit the service cannot read (services that answer NotFound, or none) is treated like the limit: APPROXIMATE, transmittance 1, valid false against EXACT, no probe. The renderer's services always answer `MaxRayDepth` (`rendererShadingServices.cpp`), and every hider's context and the imager's run under the default services registered at `RiBegin`, so no production path is in that state; only a test double or a standalone program can be. The contract test got a services double (`CContractServices` of tests/shading_contract, installed as the default services, `MaxRayDepth` 10) for its probed rows and four DEPTH rows: at the limit (MaxRayDepth 0, depth 0), one level below (MaxRayDepth 1), services that do not answer MaxRayDepth, and no services at all. **Red before the fix** (macOS and Linux): the last two probed (`rig.tracer.probes == 0: 1 != 0`), answered quality EXACT with transmittance 0 against the blocking tracer. Green after it: `LightVisibility_ExactNeverSilent` and `light_service` 191 of 191 on both.

### `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}` (`test_service_thread_identity.cpp`, scene `lt-det-mixed.rib`)
Green on arrival, as T133 says (no implementation is written in Phase 12): it renders the frame at `-t:1` and `-t:4` for each of `.rslo` and `.slo` and compares, as maps keyed by (point key, light key, ordinal, k), what a consumer hook on every render thread records from the context's service: per point and eligible light `sampleLight` (all fields), `visibility` of every entry and `sampleDirect`'s selection; per frame a fixed query of 64 subpath roots through `sampleEmission`, `pdfEmission` and `evalEmission`; in two passes, the frame as it is (the six analytic seam kinds and a counting kind, from the seam provider) and a frame whose seam light is a mesh light with the bound light's identity. The recorder is mutex guarded and keeps the first numRealVertices points of each batch; a key recorded twice with other bits is a conflict. Measured (macOS): 160806 records on reyes and zbuffer, 155904 on raytrace, equal at `-t:1` and `-t:4`, 0 conflicts, 0 out of range, the counting kind prepared once per frame at both thread counts; another sampling seed gives a different map with the same number of entries and a mean contribution of the direct samples within 10% (0.76522 and 0.76626). **Counts:** `ctest -N -L '^determinism$'` lists 172 tests (169 plus three) and `-L '^determinism-sweep$'` 1028, on macOS and on Linux. `light_service` is 191 of 191 and `^determinism$` 172 of 172 on both, `-L architecture` 49 of 49 on macOS. The mutation runs of T135 wait for the coordinator's approval (T134).

### Two mistakes of mine found on the way, both fixed
- `gen_scenes.py` had lost the Phase 11 generator code (the removal of the abandoned uniform scene, `s[:i] + s[j:]`, cut from `scene_bound_uniform` to `scene_bound_off`, which also held the `lt-vis-*` generators; the scene files on disk and committed were right, the script that makes them was not). The block is restored from the scene files' own headers and regenerating gives byte-identical scenes (git shows no change for them).
- `sync_linux.sh` never deleted a file removed on the Mac. It now compares the previous sync's list with the new one and removes on the host what was deleted here (`files.prev`, printed as "removed on the host (deleted here)"); `--remove` stays for anything older than the list.


## Phase 12 mutations and closing runs (T135, T136)

### The removal path of `sync_linux.sh`, exercised once before it was relied on
A scratch file `specs/041-light-service/scratch-sync-probe.txt` (outside `src/` and `tests/`) was created and synced (`8386 files synced and verified`); over ssh the host listed it (`-rw-r--r-- ... 6 bytes`). It was deleted here and the script run again: it printed `removed on the host (deleted here): specs/041-light-service/scratch-sync-probe.txt` (`8385 files synced and verified`), and `ls` of the path over ssh answered `No such file or directory`.

### Mutations (macOS; each restored, the tree rebuilt, `light_service` 191 of 191; no sync to Linux while one was on disk)
| Mutation | Fails |
|---|---|
| the selection draw keyed with a light-like key (`selectDraw`'s `substream(point, 0, ...)` becomes `substream(point, 0x5E1EC7, ...)`, in `lightKeys.h`) | `LightService_SubpathKeys` (1 of 36 selected); no assertion had to be added: the test pins the table of keys of sampling-keys.md, and the three ThreadIdentity tests pass under it by design, since they draw through the same function |
| a draw keyed by the thread index (`sampleEmission`'s selection: `substream(rootOfKey(keys[i]), (uint64_t)owner_.thread, ...)`) | the three `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}` (3 of 36): the emission records at `-t:4` differ from `-t:1` |

### Closing runs of the phase
`^determinism$` 172 of 172 and `-L architecture` 49 of 49 on macOS and on Linux (GCC 13 -Werror); `-L light_service` 191 of 191 on both (macOS after the mutations' final rebuild, Linux in its closing chain); the oracle, run because the visibility fix is in `lightService.cpp`: 1144 renders, 0 differing, on both; `OPENRENDER_041_RED_TESTS` OFF in both caches.


## Phase 13 test (T137), written red-first

`tests/lights/check_doc_paths.cmake` (`cmake -DSOURCE_DIR=<repo> -P`, `cmake_minimum_required(VERSION 3.19)` for the policies of `IN_LIST` and `string(JOIN)`: the first Linux run stopped on `IN_LIST` as a script error rather than an assertion, which is how that line came to be), registered as `LightService_DocPaths` (label `light_service`) inside the red guard; it reads developer documents only and names no page of the documentation site (the site path is spelled in two pieces where it is tested for), so `Docs_NoSiteDependency` needs no allowlist line. It checks: (1) `DEVNOTES_DETAILS/LIGHT_SERVICE.md` exists and states "light ABI version M.m.p" equal to `OR_LIGHT_ABI_VERSION` of `lightAbi.h`; (2) the guide's history table has a row for each row of the header's table; (3) the guide quotes the measure table of `light-service.md`: one table line of the guide holds both the field cell and the measure cell of every row; (4) `RENDER_ARCHITECTURE_REFERENCES.md` names the guide in section 4.3 and in the section 13 row of spec 041; (5) `CLOSURES.md` "Decisions implemented, and what is left" reads "**041** (the light service" and "**042** (the direct integrator" and no longer "**041** (the direct integrator"; (6) every path the guide quotes in backticks exists; (7) the guide names no site page and holds no 40-digit hexadecimal word.

Red evidence (`OPENRENDER_041_RED_TESTS=ON`, no build needed: the test is a script; macOS and Linux give the same six lines): `missing document: DEVNOTES_DETAILS/LIGHT_SERVICE.md`; the section 4.3 and the section 13 row do not name it; the 041 and 042 lines of CLOSURES.md do not read as above and the 041 line still reads "the direct integrator". `TestTmp_NoRawTmp` and `Docs_NoSiteDependency{,_Fixture}` pass with the new script in the tree. Both caches are OFF afterwards.

## Phase 13: the documents (T139 to T144, T146; 2026-12-11)

No `src/` file changed in this phase, so no build and no oracle run were needed; the checks below are the ones the documents have.

### What was written
- `DEVNOTES_DETAILS/LIGHT_SERVICE.md` (new): the interface and its version history (light ABI version 1.0.0), the ten kinds and their parameters, the measure table quoted from `contracts/light-service.md`, the classes and statuses, eligibility, selection, the frame's light set and the seam, the classic adapter (one sample per construct, the restored state, the batch's time, the evidence and the eleven lights), the bound light (the sum of entries, C-1, emission and its state, #294), visibility, the sites and keys, the consumer's estimators, what stays, what was found. No commit hash and no page of the site.
- `RENDER_ARCHITECTURE_REFERENCES.md`: section 4.3 now says what was built and four differences from the sketch (batched, measures as fields, `OrLightPoint`, the geometry term inside a bound light's contribution); its "open for 041's clarify" bullet is settled (`TRACES_OWN_VISIBILITY`, `APPROXIMATE`); the section 13 row of 041 names the guide.
- `CLOSURES.md`: "Decisions implemented, and what is left" says 041 (the light service) is built with no consumer yet and leaves 042 as the direct integrator and its consumer.
- `DEVNOTES.md` (one status row), `NEWS.md` and `ChangeLog.md` (one entry each, in the files' style; no closing keyword anywhere, no commit hash).
- The site page `area-lights.md` has a new section, "A bound light as the renderer's own interface sees it" (the geometry term already in the light, the density by area, the emission convention), written for the page's readers and from the spec's own sources. It names no Pixie or Pixar text; no developer document, test or build file points at it (`Docs_NoSiteDependency`).
- `specs/041-light-service/proposed/claude-md-gotcha-54.md`: the CLAUDE.md edits, as text, for the maintainer (T145 stays unticked and `CLAUDE.md` is untouched).

### T142: DOMAIN_BOUNDARIES.md, no line needed
The allowlist and the metrics baseline are the same as master's (`git diff master -- tests/architecture` is empty), and `-L architecture` passes 49 of 49 on both platforms: spec 041 adds no include or link edge outside Principle VIII's table (the hider installs a Shading object, the core builds a frame value that Shading owns, Shading includes nothing of Hiders or Core), and opens, closes or narrows no entry. No edit was made to the registry.

### `LightService_DocPaths_Mutation` (registered with label `light_service`, scratch tree `build/tests/lights/doc_paths_mutation`, never the system temporary directory)
The script copies the six files the check reads into a scratch tree (a placeholder for every other path the guide quotes), runs the check unchanged (it must pass) and then breaks one thing in a fresh copy per run; each of the 15 runs must fail with the check's own message:
`version`, `history_row`, `measure_line`, `measure_row`, `section_4_3`, `section_13`, `closures_041_new`, `closures_041_old`, `closures_042`, `missing_path`, `site_page` (the site path is built in two pieces so the script itself passes `Docs_NoSiteDependency`), `commit_hash`, `missing_guide`, `no_version`, `guide_history_row`.
Red-first for the mutation test itself: with a `check_doc_paths.cmake` that always passes, all 15 runs fail with "the check passed on the broken copy" (run by hand in a scratch directory, then deleted); with the real check it passes in 0.31 s.

### The site gate (copy of `docs-tools/gate.sh` pointed at this worktree, output under `build/gate-out-041`)
Strict builds of the site with Hugo 0.152 (plain with strict links, minified) and 0.170 (minified): no warning, no error, no deprecation. The link validator on the minified build prints nothing; the anchor check on the plain build prints 0. The document tests of the docs worktree (copy pointed at this one, `LightService_DocPaths` added): `PluginAbi`, `AreaLight`, `Cell`, `Closure`, `Network`, `Compiler` and `LightService` DocPaths all exit 0. The Pixie grep over the site content lists `content/history.md` only. The default builds hold no Pixar text, directory or figure (0, 0, 0 for both). The drafts build (the Pixar reproductions, which the default builds exclude) lists unresolved links and 42 anchors, all in `references/pixars-renderman/rispec-33/` pages (the reproductions' own cross-references), none in a page this spec touches. Found on the way: the first run of the document tests failed `AreaLight_DocPaths` (D5: the guide named `quadlight` and `spherelight` beside "area light" without the deprecation pointer); the guide now says they are deprecated since spec 057, and the check passes.

### Results
| Check | macOS | Linux (Ubuntu 24.04, GCC 13 -Werror) |
|---|---|---|
| `OPENRENDER_041_RED_TESTS` in the cache | OFF | OFF |
| `-R 'DocPaths\|^Docs_NoSiteDependency\|TestTmp_NoRawTmp'` | 11 of 11 (`LightService_DocPaths`, `LightService_DocPaths_Mutation`, `AreaLight_`, `Cell_`, `Closure_`, `Compiler_`, `Network_`, `PluginAbi_DocPaths`, `Docs_NoSiteDependency{,_Fixture}`, `TestTmp_NoRawTmp`) | 11 of 11 (the same tests) |
| `-L architecture` | 49 of 49 | 49 of 49 |


## Phase 14: macOS validation (2026-12-12)

### T147 the build
`cpujob 041-final-build cmake --build build --config Release -j4` (the existing incremental tree: Phase 13 changed documents and test CMake only): exit 0. The one line a grep for "warning" finds is the name of the target `test_libshader_no_new_shadow_warnings`, not a compiler warning; no warning comes from a file of this spec (`-Werror`).

### T148 the byte oracle
`oracle.py --check base --case A --jobs 2` (`cpujob 041-final-oracle`, one attempt, 237 s): checked 1144 renders (1144 scenes) against `oracle/base-macos.json`: 0 differing. `OPENRENDER_041_RED_TESTS` is OFF in the cache.

### T152 what changed against the starting tree (`84270f42`)
- `git diff 84270f42` is empty for `src/libshader/shading/rendererServices.h`, `tracer.h`, `areaLightSampler.h`, every file of `src/libshader/compiler/`, `shaders/`, `src/libshader/closures/bsdfMath.h`, `tests/architecture/allowlist.txt` and `tests/architecture/ribvector-core-residual.txt`.
- `kRendererServicesVersion` is `{2, 9, 0}` (`rendererServices.h:207`).
- No reference, baseline, `*.sha256` or `expected` file under `tests/` is in the diff.
- `git diff --name-only 84270f42 -- src tests CMake shaders CMakeLists.txt` lists 177 paths: 17 in `src/libshader/lights/` (the new directory), 135 under `tests/lights/` (the new test directory) and the 25 below.
  - `src/common/sampling.h`
  - `src/libshader/shading/CMakeLists.txt`
  - `src/libshader/shading/execute.cpp`
  - `src/libshader/shading/lightCategory.h`
  - `src/libshader/shading/llvmJitMetadata.cpp`
  - `src/libshader/shading/rslo.y`
  - `src/libshader/shading/rsloInit.cpp`
  - `src/libshader/shading/shader.cpp`
  - `src/libshader/shading/shader.h`
  - `src/libshader/shading/shaderOpcodes.h`
  - `src/libshader/shading/shading.cpp`
  - `src/libshader/shading/shading.h`
  - `src/libshader/shading/sloLoader.cpp`
  - `src/libshader/shading/sloMetadata.h`
  - `src/libshader/shading/solarCone.h`
  - `src/ri/CMakeLists.txt`
  - `src/ri/hiders/hider.cpp`
  - `src/ri/hiders/hider.h`
  - `src/ri/hiders/photon.cpp`
  - `src/ri/render/renderer.cpp`
  - `src/ri/render/renderer.h`
  - `src/ri/render/rendererLightFrame.cpp`
  - `src/ri/render/rendererLightFrame.h`
  - `src/ri/render/rendererStatics.cpp`
  - `tests/CMakeLists.txt`

Compared with plan.md's "Project Structure", every one of them is named there except five, each a consequence of a named edit and none of them a behaviour change:
- `src/libshader/shading/rsloInit.cpp` (one line: the init-time `saveLighting` stub macro takes the third argument `saveLighting` now has);
- `src/libshader/shading/shader.cpp` (one line: `lightVisibilityEvidence = false` in the shader's constructor);
- `src/libshader/shading/solarCone.h` (the helper `solarIsCone`, the cone marker's rule beside `solarVector`'s);
- `src/ri/CMakeLists.txt` (two lines: the new `render/rendererLightFrame.cpp` in both library lists);
- `src/ri/render/rendererLightFrame.{h,cpp}` (plan.md says "LightFrame build/set/clear in renderFrame"; the build lives in these two new files, called from `renderFrame()`).
`src/ri/hiders/photon.cpp` is the one-line `cone` write approved by the maintainer on 2026-12-10 (T083).

### T149 the everyday run: INCOMPLETE, 124 tests not yet run (found 2026-12-12, reported to the coordinator)
`mac-p14b.sh` ran `-LE 'determinism-sweep|gi_determinism_long' -I 1,1828 / 1829,2628 / 2629,3431` at `-j4`: **3431 tests, all passed** (1828 + 800 + 803; the junit files are `build/041-final-full-*.xml`). The slice ends were the positions recorded at T009, when the list had 3431 positions; with the 193 tests of this spec the list has **3555** (`ctest -N -LE ...`: Total Tests 3555), and `-I` counts positions of the filtered list, so **positions 3432 to 3555 were never run**. They are exactly the 124 baseline tests that are absent from the junit files (`LibShader_` 31, `ArchFixture_` 22, `ShadeopAbi_` 19, `ProceduresAbi_` 9, `Convergence_` 8, `Compiler_` 6, `SceneInterface_` 5, ... , `Texture3dChannels_` 4); no new test of the spec is among them. My error: the slice ends of `mac-p14b.sh` were copied from the old list and not recomputed. The tail is `mac-p14d.sh` (`-I 3432,3555,1`), not yet run.
What the 3431 that ran show against `oracle/everyday-base-macos.txt` (3362 tests, 3361 passed, one skipped: `LibShader_Format_rslo_lower_minor`, which is in the missing tail): 3238 baseline tests ran and every one has the baseline's result (0 changed); the 193 new tests all passed; the 124 missing are the tail. So the baseline's one skip is neither confirmed nor gone until the tail runs.

### T150 the determinism sets
- `-L '^determinism$' -j2`: 172 of 172 passed (the baseline's 169 plus `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}`); every baseline entry has its baseline result.
- The sweep entry list equals `oracle/sweep-list-base.txt` (the diff is empty); `-L '^determinism-sweep$' -j2` in four slices (1-260, 261-520, 521-780, 781-1028): 260 + 260 + 260 + 248 = **1028 of 1028** passed, equal to `oracle/sweep-base-macos.txt` entry by entry (0 missing, 0 new, 0 different).

### T151 architecture
`-L architecture -j4`: 49 of 49, the same set and results as `oracle/arch-base-macos.txt`; the allowlist and the residual list are the starting tree's (T152).

### T149 resolved: the tail, and the whole everyday run
`mac-p14d.sh` (`-I 3432,3555,1`, `-j4`, the coordinator's background job) passed **124 of 124** in 36.5 s; `LibShader_Format_rslo_lower_minor` is skipped, as in the baseline. The four junit files together hold **3555 tests: 3554 passed, 1 skipped** (that skip), 0 failed. Against `oracle/everyday-base-macos.txt` (3362: 3361 passed, 1 skipped): no baseline test is missing, none has a different result, and the 193 new tests are the only additions (3362 + 193 = 3555). The baseline's failing set was that one skip and it is the same one now.

## T153 SC-009 against the starting tree (macOS)
| Measure | Result |
|---|---|
| References re-captured | 0 (no reference, baseline, `*.sha256` or `expected` file under `tests/` is in the diff; `git diff --name-only 84270f42 -- src tests CMake shaders CMakeLists.txt` touches `tests/CMakeLists.txt` and `tests/lights/` only) |
| Thresholds widened | 0 (no existing test file was edited; the new tests state their own tolerances, each from a measured standard deviation or a closed form, none relaxed to pass) |
| Tests disabled | 0 |
| New allowlist lines | 0 (`tests/architecture/allowlist.txt` and `ribvector-core-residual.txt` equal the starting tree's; `-L architecture` 49 of 49) |
| Services, format and `op_*` steps | none: `kRendererServicesVersion` `{2, 9, 0}`, `rendererServices.h`, `tracer.h`, `areaLightSampler.h`, the compiler and `shaders/` unchanged |
| New tests | 193, all label `light_service` (`LightAdapter_` 47, `LightBound_` 39, `LightKind_` 39, `LightService_` 29, `LightVisibility_` 28, `LightRegistry_` 10, `LightAbi_` 1), `-L light_service` 193 of 193; the default determinism set grows by three (169 to 172) |
| Byte oracle | 1144 of 1144 renders identical to `oracle/base-macos.json` |
| Everyday run | 3555 tests, 3554 passed, 1 skipped (the baseline's) |
| Determinism | `^determinism$` 172 of 172; sweep 1028 of 1028, list and results equal the baseline's |
| Architecture | 49 of 49 |
| Mutation results | recorded phase by phase above (Phases 4, 5, 6, 7, 8, 10, 11, 12 and the document test of Phase 13): every mutation fails the test named for it, each restored with `cmp`/`git diff` empty and the tree rebuilt |
| Measured self-shadowing set | equals FR-021's eleven (`shadowspot`, `shadowarea`, `shadowpoint`, `shadowdistant`, `rayarea`, `raypoint`, `raydistant`, `uberlight`, `mtorDirectionalLight`, `quadlight`, `spherelight`); Phase 7 section |
| Still open (found, not fixed, filed 2026-12-13) | #294 (a bound light's moving defaults; pinned by `LightBound_MovingDefault294`); #325 (`uberlight` black under `.slo`: `rsl_smoothstep` with two equal edges); #326 (a recycled `CShadedLight` keeps the `instance` it was first made for); #327 (`sampleEmitters`' time units when the receiver reads `time` or the shutter is not 0 to 1); #328 (`windowlight`'s first session differs by one unit in the last place); #329 (`RiEnd` inside an open world block leaks the frame) |

## Phase 15: Linux validation (Ubuntu 24.04, GCC 13 `-Werror`, remote `cpujob -j2`; 2026-12-12)

### T154 the sync
`specs/041-light-service/tools/sync_linux.sh` ran with no mutation on disk (`git status` shows nothing unstaged, no source file differs from the committed Phase 14 tree): 8389 files synced and verified (`sha256sum -c` on the host); no file had been deleted since the previous sync. `/home` had 8.3 GB free (the guard is 2 GB) and the cache has `OPENRENDER_041_RED_TESTS` OFF.
The counts the Linux tree lists (`ctest -N`) before any slice is cut: everyday `-LE 'determinism-sweep|gi_determinism_long'` **3556** (the baseline's 3363 plus the 193 new; macOS has 3555), `^determinism-sweep$` 1028, `^determinism$` 172, `light_service` 193, `architecture` 49. The Linux everyday slices are computed from `ctest -N` at run time (`linux-p15c.sh`), so none can stop short of the tail as the first macOS slices did.

### T155 to T159: the Linux jobs (the coordinator's background runs of `linux-p15{a,b,c,d}.sh`, remote `cpujob -j2`; compared here per test with the Linux baselines)
- **T155 build** (GCC 13 `-Werror`, `cmake --build build --config Release -j2`): exit 0. The one line a grep for "warning" finds is `[ 73%] Built target test_libshader_no_new_shadow_warnings`, a target name; there is no compiler warning.
- **T156 `-L light_service -j2`**: 193 of 193 passed (the `-slo` entries included with the JIT). `OPENRENDER_041_RED_TESTS` is OFF in the Linux cache.
- **T157 oracle** (`--check base --case A --jobs 2` against `oracle/base-linux.json`, one attempt, 528 s): checked 1144 renders (1144 scenes) against base: 0 differing.
- **T158 everyday run** (`-LE 'determinism-sweep|gi_determinism_long' -j2`; the slices were cut from `ctest -N` at run time: 1-1185, 1186-2370, 2371-3556): the junit files hold 1186 + 1185 + 1186 = 3557 testcase records, **3556 unique tests**, because `GiFixture_ICache` ran in two slices (the fixture setup test that tests of two slices require; ctest adds it to a slice that selects a test needing it). Results over the 3556: 3554 passed, 1 skipped (`LibShader_Format_rslo_lower_minor`) and 1 failed (`TextureTile_RenderByteIdentical`, GitHub #45), the baseline's two (`oracle/everyday-base-linux.txt`: 3363 tests, 3361 passed, 1 skipped, 1 failed). Per test: no baseline test is missing, none has a different result, and the 193 new tests (`LightAdapter_` 47, `LightBound_` 39, `LightKind_` 39, `LightService_` 29, `LightVisibility_` 28, `LightRegistry_` 10, `LightAbi_` 1) all passed: 3363 + 193 = 3556. The failing `TextureTile_RenderByteIdentical` fails on the same four scenes as the starting tree's run (`texture-exr-reyes`, `texture-rgbe-reyes`, `env-reyes`, `env-raytrace`; compared with the host's `chain/everyday-1.log`), nothing else.
- **T158 `-L architecture -j2`**: 49 of 49, equal to `oracle/arch-base-linux.txt`.
- **T159**: `^determinism$` 172 of 172 (the baseline's 169 plus `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}`, every baseline entry unchanged); the sweep's entry count is 1028 and the slices 1-350, 351-700, 701-1028 passed 350 + 350 + 328 = **1028 of 1028**, equal to `oracle/sweep-base-linux.txt` entry by entry (0 missing, 0 new, 0 different).

### T160 the Linux record
The Linux results equal the macOS ones: 0 oracle differences on both platforms (1144 of 1144), the sweep 1028 of 1028 on both, `^determinism$` 172 of 172 on both, `-L architecture` 49 of 49 on both, `-L light_service` 193 of 193 on both, and the everyday failing set is each platform's baseline set (macOS: the one skip; Linux: the same skip and #45). GCC 13 `-Werror` is clean. The Linux logs and junit files are copied to `build/linux-res/` (untracked) and stay on the host in `build/chain/041-linux-*.log` and `build/041-linux-full-*.xml`. No threshold was widened, no reference re-captured and no test disabled on either platform.
