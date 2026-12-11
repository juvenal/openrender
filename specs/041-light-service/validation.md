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
