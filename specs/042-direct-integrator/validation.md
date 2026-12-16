# Validation record: 042 direct integrator

Appended at every checkpoint (tasks.md "Records"): commands, counts, red and green sets, mutation results, tolerances, the M8 moves and the
pre-approved pin moves. Dates are 2026-12-15 unless stated.

## Phase 1: Setup and baselines

### T001 Starting state

- `Baseline: e1261fff055a79d237b1bf3fd576c93c9173cce8` (`e1261fff`, "Merge remote-tracking branch 'origin/master' into 042-direct-integrator"; master tip was `90d160fa`). `git log --oneline -3`:
  `e1261fff` the merge, `90d160fa` Merge pull request #358 (fix/202), `a2632ab0` Merge pull request #359 (fix/144).
- `git status --short` showed nothing under `src`, `tests`, `CMake`, `shaders` at the start of the phase (the only paths added since are the spec's own
  `tools/`, `oracle/` and this file).
- The `## Spec-kit agent rules` section of `CLAUDE.md`: `diff` of the worktree copy against `/Volumes/Projects/Development/CLI/openrender/CLAUDE.md` is empty.
  **The worktree copy was followed** (both agree).
- `tests/support/scopedTempDir.h` and `tests/support/check_no_site_dependency.sh` exist; `ls tests/direct` fails (the directory does not exist on the
  starting tree).
- `.specify/extensions.yml`: the git hooks (`before_clarify` ... `after_implement`, `speckit.git.commit`) are declined: nothing was committed, staged files
  are staged only, as the coordinator commits at the phase boundary.
- `specs/042-direct-integrator/oracle/start-index.txt`: `git ls-files -s -- src tests CMake shaders CMakeLists.txt CLAUDE.md DEVNOTES.md NEWS.md ChangeLog.md
  DEVNOTES_DETAILS docs/site/data`, 3852 lines. `oracle/base-tree.sha256` = `0ccbf59f1e213d05c5db11f06ccbf94df79a620a513fc83efe977174347ded1f`
  (the SHA-256 of that file; recomputing the `git ls-files -s` listing from the tree gives the same value at the start of T008).
- `shasum -a 256 src/ri/hiders/stochasticPrimitives.h` = `10ad7faa37257959563cfd5f5a91ead6be965784c3a79bebdaac0b8a5bc34961` (the file T096 pins;
  tracked, not generated at build time).

### T002 Blockers (research R14, spec A1)

| Issue | State on 2026-12-15 | On `$BASE`? |
|---|---|---|
| #158 (JIT occlusion output unwritten) | CLOSED 2026-12-15T03:07:59Z | yes: `64907f9b` (Merge pull request #343) |
| #144 (implicit surfaces evaluated in camera space) | CLOSED 2026-12-15T11:11:05Z | yes: `a2632ab0` (Merge pull request #359) |
| #202 (`gather()` ignores its category) | CLOSED 2026-12-15T11:11:52Z | yes: `90d160fa` (Merge pull request #358; adds `op_gatherHeader_v3`, `tests/visual/shaders/gathercategory202_*.sl`) |
| #166 (default Catmull-Rom filter adds depth-of-field noise) | OPEN | no |

**#166 is not merged and will land only after 042 merges, by the maintainer's decision** (the coordinator's statement of 2026-12-15). Consequence recorded:
every scene of this spec must avoid depending on the default filter's change; none is expected to (no scene uses depth of field: `gen_scenes.py` has no
helper for it, and the matrix and parity tolerances are measured on `$BASE`'s filter). #144 and #202 landed, so the scenes that could have been moved by
them (implicit surfaces, `gather()` with a category) are measured after the fix; no scene of this spec uses either, so none needs a re-check.

### T003 and T004 Configure and build of the starting tree (macOS)

- `~/.claude/bin/cpujob 042-configure cmake -B build -S .` from the worktree: exit 0 (vcpkg auto-detected: `VCPKG_ROOT=/Users/juvenal/.vcpkg`,
  `VCPKG_INSTALLED_DIR=/Users/juvenal/.cache/vcpkg-installed/openrender`), 4770 tests registered.
- `~/.claude/bin/cpujob 042-base-build cmake --build build --config Release -j4 > build/042-base-build.log 2>&1`: exit 0 ("DONE exit=0"). The only
  compiler-side diagnostics are linker notes (macOS 13.0 against 13.3 objects, duplicate libraries), none from a first-party source.

### T005 Counts and anchors (`ctest -N`, `grep`)

| Item | Plan | Measured |
|---|---|---|
| `-L '^determinism$'` | 173 | 173 |
| `-L '^determinism-sweep$'` | 1028 (Phase 9 asserts 1064) | 1028 |
| all tests registered | | 4770 |
| everyday (`-LE 'determinism-sweep\|gi_determinism_long'`) | | 3739 |
| `head -2 tests/unit/scene_interface/reference/declared_set.txt` | `variables 126` | `variables 126` |
| `kRendererServicesVersion` | `{2, 9, 0}` | `{2, 9, 0}` (`src/libshader/shading/rendererServices.h:207`) |
| `OR_LIGHT_ABI_VERSION` | 1.0.0 | `OR_ABI_VERSION(1, 0, 0)` (`src/libshader/lights/lightAbi.h:50`) |
| `OR_INTEGRATOR_ABI_VERSION` | 2.0.0 | `OR_ABI_VERSION(2, 0, 0)` (`src/ri/transport/integratorAbi.h:44`) |
| `0xFF4x` / `0xFF5x` literals in `src`, `tests` | none | none |
| CLAUDE.md gotchas | 55 is spec 052's, next free 56 | the list ends at `55.` (`libRSLShade`); 56 is the next free number (the number is the maintainer's at T146) |
| provides arrays | `raytracer.cpp:808`, `stochastic.cpp:1329`, `zbuffer.cpp:202`, `photon.cpp:910` | `kRaytraceProvides` 808, `kReyesProvides` 1329, `kZbufferProvides` 202, `kPhotonProvides` 910: all as planned |
| `shadeStrata`, `CCellShader::ensure`, `CHider::shadeSurface` | exist | `CReyes::shadeStrata` (`reyes.cpp:1260`), `CCellShader::ensure` (`cellShading.cpp:164`), `CHider::shadeSurface` (`shadingProducer.cpp:32`) |

Label counts (`ctest --test-dir build -N -L '<x>'`), every later green run uses only the labels that match:

| Label | Tests |
|---|---|
| `^light_service$` | 193 |
| `^rslshade$` | 109 |
| `plugin_abi` | 72 |
| `^closures$` | 140 |
| `closuremode` | 62 |
| `bxdf` | 52 |
| `registry` | 17 |
| `state` | 66 |
| `cellshading` | 131 |
| `hiders` | 3 |
| `shading_parity` | 1582 |
| `architecture` | 51 |
| `^visual$` | 2049 |
| `^determinism$` | 173 |
| `raster` | **0: matches nothing, dropped from the later green runs** (the drop is recorded here; the four `Raster_*` tests of `tests/unit/raster` carry the labels `unit` and `determinism`, and run in the everyday and determinism commands) |
| `direct` | 0 (the tree has no direct test yet: `tests/direct` does not exist) |

No count differs from the plan.

### T006 and T007 Tools

- `specs/042-direct-integrator/tools/oracle.py`: a copy of `specs/041-light-service/tools/oracle.py` (the newest copy; it carries the `network-*` shader
  directory). `diff` against 041's: line 2 (the docstring's spec number and source), `SPEC` (`042-direct-integrator`) and the scratch prefix
  (`042-oracle-`); nothing else. `oracle/excluded-scenes.txt` copied from 041's.
- `specs/042-direct-integrator/tools/sync_linux.sh`: 041's tool retargeted: `R` ends in `openrender-042` and the first `case` refuses anything else; the
  forbidden list names `openrender`, `openrender-029`, `openrender-038`, `openrender-144`, `openrender-fix338`, `openrender-041`, `openrender-052`,
  `openrender-054`, `openrender-058`, `cellar`, `shrimp`; the snapshot directory is `build/sync-042`; `SSHO`, `H`, the checksum rsync, the manifest check and
  the `df -k /home` guard (refuses below 2097152 KB) are kept. `diff` against 041's: the spec numbers, the tree name, the forbidden list, the snapshot
  directory, the task number in a comment.

### T008 macOS oracle baseline (unmodified tree)

- Precondition: `git diff --stat e1261fff -- src tests CMake shaders` printed nothing, and `git ls-files -s -- ... | shasum -a 256` equals `oracle/base-tree.sha256`
  (`0ccbf59f...ded1f`).
- `~/.claude/bin/cpujob 042-oracle-base python3 -I specs/042-direct-integrator/tools/oracle.py --record base --jobs 2 --resume build/042-oracle-base.resume
  > build/042-oracle-base.log 2>&1`: exit 0, about 240 s. Output `oracle/base-macos.json`.
- **1144 scenes** recorded (reyes 513, raytrace 427, zbuffer 187, photon 17): the count 041 recorded, no difference.
- 14 scenes exit non-zero (all `exit 255`, none a timeout): `examples/rib/{bowl,bunny,gumbo,killeroo,teapot,vasegallery,woodpot}.rib`,
  `examples/rib/tests/{csg-malformed-bogus-operation,csg-malformed-nested-in-primitive,csg-malformed-unmatched-solidend,csg-procedural-missing-archive}.rib`,
  `tests/gi_determinism/scenes/{miss-probe,miss-probe-slo}.rib`, `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib`.
- Comparison with spec 041's own recorded baseline (`specs/041-light-service/oracle/base-macos.json`), by script: the same 1144 scene names, **no scene
  differs in status** (the same 14 exit 255 scenes) and **no scene differs in the SHA-256 of any file it writes**. Every scene exits as 041's baseline did.

### Phase 1 deviations from the task text (accepted by the coordinator, 2026-12-15)

1. **T018, the transport doubles.** The task lists doubles of `OrTransportServices` and `OrTransportFilm` in `direct_harness`, which must build unconditionally. Their
   headers (`src/ri/transport/transportServices.h`, `film.h`) do not exist before T043. In Phase 1 `direct_harness` therefore links spec 041's `light_harness`
   (session, recorder, checks, per-hider and `-t:N` selection, used as they are, nothing copied or edited) and adds `DR_*` macros, the source and scene
   readers, a `ScopedTempDir` wrapper and image helpers (`pixelAt`, `blockMean`, `toByte`, `compareImages` with a compared-count guard). The doubles of the
   transport tables, the `OrRenderWork` builders and the test light provider are added to the same library in Phase 2, when the headers exist.
2. **T017, `OPENRENDER_042_COST_TESTS`.** The option (default OFF) is defined in `tests/direct/CMakeLists.txt` in Phase 1, because every checkpoint reads it
   from the CMake cache; no test is registered behind it before T093.
3. **T011, the label baselines.** Read from the everyday run's junit (same tree, same command), not from separate runs (coordinator, 2026-12-15).

### T012 to T014 Linux baselines (Ubuntu 24.04, GCC 13.3.0 `-Werror`, tree `openrender-042`, remote `cpujob` at `-j2`)

- T012: `tools/sync_linux.sh`: 8616 files synced and `sha256sum -c` verified; `/home` had 9.3 GB free afterwards and 8.8 GB after the chain. Configure and
  `cmake --build build --config Release -j2`: both exit 0. Host: 4 CPUs, 3.6 GB RAM.
- The chain (`build/042-linux-chain.sh`, log `build/042-linux-chain.log`, copied to `build/linux-results/`): `T013 oracle exit=0`, `T014 everyday exit=8`,
  `T014 architecture exit=0`, `T014 determinism exit=0`, `T014 sweep slice 0..3 exit=0`, `LINUX CHAIN DONE`.
- T013 oracle: **1144 scenes**, 1130 exit 0 and 14 exit 255, the same 14 scenes as macOS; compared with spec 041's own Linux record by script: the same scene names,
  **no status differs and no file hash differs**. `oracle/base-linux.json`, `oracle/base-linux.txt` (host, `gcc --version`, date, `base-tree.sha256`).

| Run | Entries | Passed | Not passed |
|---|---|---|---|
| everyday `-LE 'determinism-sweep\|gi_determinism_long' -j2` | **3739** (= macOS) | 3737 | 2 |
| `-L architecture` | **51** | 51 | 0 |
| `-L '^determinism$'` | **173** | 173 | 0 |
| sweep, 4 `-R` slices | 257 + 257 + 257 + 257 = **1028** | 1028 | 0 |

- **Sweep coverage verified** (the coordinator's check): the four junit files hold 257 entries each, 1028 in all, 1028 distinct, and the set equals the entry list
  (`build/042-linux-sweep-names.txt`) and `oracle/sweep-list-base.txt` exactly: every entry ran once. The uneven slice times are the entries' own cost: the sum of the per-entry
  times in the junit files is 1453 s, 464 s, 313 s and 51 s for slices 0 to 3 (the slices are consecutive runs of ctest's own test order), and every slice holds 257 entries.
- **Everyday, the two non-passes**, both as in spec 041's Linux baseline (`specs/041-light-service/oracle/everyday-base-linux.txt`: the same two):
  - `LibShader_Format_rslo_lower_minor`: Skipped by design (`SKIP_RETURN_CODE 77`), as on macOS.
  - `TextureTile_RenderByteIdentical`: **Failed, reproduced alone** (`cpujob 042-linux-rerun-tile ctest -R '^TextureTile_RenderByteIdentical$' -j2`, exit 8):
    `texture-exr-reyes`, `texture-rgbe-reyes`, `env-reyes` and `env-raytrace` differ from their references; the other cells match. This is GitHub #45 (the per-platform
    reference, held until spec 042 by the maintainer): a baseline failure, not intermittent, not new. Nothing is edited.
  - None of the known-intermittent tests failed on Linux.
- Files: `oracle/{everyday,arch,det,sweep}-base-linux.txt`.

## Stops and approvals

Standing rule (tasks.md T016): **any re-capture of an existing reference or edit of an existing test other than the two M8 moves and the pre-approved pin moves
(T043a, T054a, T054b, T054c, T054d, T056a, T058a), any widened threshold, any disabled test, any new allowlist or metrics-baseline line stops the work and is
put to the maintainer, one by one.** Every STOP task of tasks.md (T094, T081, T042) and every stop raised under this rule is appended here with its date, the
question, the options and the answer; a stop under this rule is reported to the coordinator at once and nothing is edited before the answer.

| Date | Task | Question | Options | Answer |
|---|---|---|---|---|
| (none yet) | | | | |

Approvals under the implement autonomy (the coordinator's, not the maintainer's):

- 2026-12-15, T003, T004, T008, T023, T026 and the Linux tree name `openrender-042`: approved in the task brief.

### T017 to T022 The `tests/direct/` skeleton (Phase 1)

Written after every Mac baseline had finished (the files lived outside the tree until then; `git diff` of `src`, `tests`, `CMake`, `shaders` was empty for
every baseline run). New files: `tests/direct/CMakeLists.txt` (the options `OPENRENDER_042_RED_TESTS` and `OPENRENDER_042_COST_TESTS`, both default OFF; the
helpers `direct_executable`, `direct_ctest`, `direct_test`, `direct_scene_test`, `dr_shader`; the static library `direct_harness`, built unconditionally; the
variables `DR_SHADERPATH` and `DR_INCLUDES`, which holds `tests/lights` for `mcStats.h`), `directHarness.{h,cpp}`, `mcSeeds.h` (30 seeds, `kSeedBase`
0x04200, `mcCheckSeeds` over 041's `mcCheck`: N, sigma, mean, bound and limit are printed), `shaders/dr_receiver.sl`, `test_sampling_sites.cpp`, and
`matrix/`, `parity/`, `scenes/` (each holds a `.gitkeep`). `tests/CMakeLists.txt` gains the one line `add_subdirectory(direct)` after `lights`. The new files
were formatted with the repo's `.clang-format` (new files are formatted). `specs/042-direct-integrator/tools/gen_scenes.py` (T020) has the helpers and an empty
table; `--check` reports 0 scenes, 0 problems. No source under `tests/direct/` names `mkdtemp`, `mkstemp` or a `/tmp` path.

### T023 and T024 `Direct_SamplingSites`: red evidence and approval

- `cpujob 042-p1-red cmake -B build -S . -DOPENRENDER_042_RED_TESTS=ON`: exit 0; `ctest -N -L '^direct$'` lists exactly `Direct_SamplingSites`.
- `cpujob 042-p1-red-build cmake --build build --target test_Direct_SamplingSites -j4`: **exit 2, compile-red as predicted.** `direct_harness` built (its
  `directHarness.cpp.o` compiles with `mcSeeds.h` and `mcStats.h`); `test_sampling_sites.cpp` fails with 12 errors, every one a consequence of the missing
  constants: `no member named 'kDirectBsdfSite'` / `'kDirectCornerSite'` / `'kDirectMisProbeSite'` / `'kDirectLayerSite' in namespace 'openrender::sampling'`
  (lines 25 to 28 and 35) and the `begin`/`end` calls over the array that holds them. No other error (log `build/042-p1-red-build.log`).
- Reconfigured with the option OFF: the cache shows `OPENRENDER_042_RED_TESTS:BOOL=OFF` and `OPENRENDER_042_COST_TESTS:BOOL=OFF`; `-L '^direct$'` lists 0 tests.
- **Approved by the coordinator under the implement autonomy (red as predicted)**, 2026-12-15.

### T025 and T026 The sample sites and the Phase 1 build

- `src/common/sampling.h` (constants and comments only, no behaviour): `kDirectBsdfSite = 0xFF50`, `kDirectCornerSite = 0xFF51`, `kDirectMisProbeSite = 0xFF52`,
  `kDirectLayerSite = 0xFF53`; the comment list gained `0xFF40-0xFF4F reserved for spec 062 (#324)`, the four sites with spec 042 as owner and
  `0xFF54-0xFF5F reserved for spec 042`. The file was not clang-format clean on `$BASE` (one pre-existing violation at line 443, unchanged), so it was not
  reformatted. `Direct_SamplingSites` left the red guard (registered unconditionally).
- `cpujob 042-p1-build cmake --build build --config Release -j4`: exit 0 (24 warning lines, all the linker notes of the baseline build; none from a first-party source).
- `ctest -R 'Direct_SamplingSites|TestTmp_NoRawTmp|Docs_NoSiteDependency'`: 4 of 4 passed (`Direct_SamplingSites` moved from compile-red to green).
- `ctest -R 'SamplingSites|^Sampling'` (the older suites that read `sampling.h`): 91 of 91 passed.
- `python3 -I specs/042-direct-integrator/tools/gen_scenes.py --check`: 0 scenes, 0 problems.
- `ctest -L architecture`: 51 of 51 passed (equal to the baseline); `allowlist.txt`, `ribvector-core-residual.txt` and `metrics-baseline.txt` untouched.
- `-L '^direct$'` lists `Direct_SamplingSites` only. The CMake cache shows `OPENRENDER_042_RED_TESTS=OFF` and `OPENRENDER_042_COST_TESTS=OFF`.
- `git status --short` under `src`, `tests`, `CMake`, `shaders`: `src/common/sampling.h`, `tests/CMakeLists.txt` and `tests/direct/` only.

## Phase 2: Foundational (T027 to T064)

Followed the worktree copy of CLAUDE.md "Spec-kit agent rules" (identical to the main checkout's; no diff).

### T027 to T040 The tests, written first

Fifteen executables and 67 ctest names (68 with `Direct_SamplingSites`) under `tests/direct/` (T040: registered with the RED keyword, one target per source, the section as the first argument), plus
`tests/python/test_prman_fallback.py` and `tests/lua/test_prman_fallback.lua` (`Fallback_Token_Bindings_python` and `_lua`, behind `find_program`). The doubles of
the transport tables that Phase 1 deferred are `tests/direct/transportDoubles.h` (header only, `FilmDouble`, `ServicesDouble`, `DoubleLight`, `WorkBuilder`;
included only by guarded tests, so `direct_harness` still builds with the option OFF) and `frameConsumerSession.h` (a session with the frame closure consumer
installed). `Direct_Atmosphere_ClassicOrder` shares the `test_atmosphere_order` target with `Direct_Atmosphere_Order` as T034 says; its reference
(`tests/direct/references/atmosphere-classic-order-macos.sha`, three FNV-1a hashes of the float images of reyes, zbuffer and raytrace) was captured on the
Phase 1 tree, before any edit of `shade()`, with `test_Direct_Atmosphere_ClassicOrder emit` (cpujob `042-p2-classicorder-emit`) and re-run green (cpujob
`042-p2-classicorder-run`, 1 of 1) from a build of that same tree; the Linux file is captured on the Linux tree at the validation.

### T041 Red evidence and approval

`cpujob 042-p2-red-cfg cmake -B build -S . -DOPENRENDER_042_RED_TESTS=ON`: exit 0; `ctest -N -L '^direct$'` lists 68 tests. Each target built under cpujob
(`042-p2-red-build`, `042-p2-red-build2`; logs `build/042-p2-red-build.log`): **every one fails to compile, and every error is a missing symbol or header of
this spec**:

| Target | First errors |
|---|---|
| `test_mis_contract` | `'misContract.h' file not found` |
| `test_closure_blend` | `'closureBlend.h' file not found` |
| `test_Direct_AbiLayout` | `'transport/film.h' file not found` |
| `test_consumer_amendment` | `no member named 'Os'/'Ci' in ClosureBatch`; `wantsOutput` is not virtual |
| `test_Direct_TableChecks` | `'transport/renderDispatch.h' file not found` |
| `test_direct_registered` | `'transport/directIntegrator.h' file not found` |
| `test_fallback_token` | `RI_SURFACEFALLBACK` undeclared; `no member 'surfaceFallback' in COptions` |
| `test_sample_scope` | `unknown type name 'SamplePointBatch'`; `no member 'SamplePointScope' in CShadingContext` |
| `test_plan_rows` | `no type named 'Transport' in ClosureFrame`; `SurfaceFallback` unknown |
| `test_atmosphere_order` | `no member 'setFrameClosureConsumer' in CShadingContext` |
| `test_light_evaldirect` | `no member 'evalDirect' in OrLightKindTable` |
| `test_emitter_intersect` | `unknown type name 'CAreaHit'`; `no member 'intersect' in CEmitterSet` |
| `test_Direct_LightAbi_1_1` | `no member 'evalDirect'`; `lightKindHasEvalDirect` undeclared |
| `test_emissive_bxdf` | `use of undeclared identifier 'emissiveBxdfTable'` |
| `test_estimator` | `'transport/directIntegrator.h' file not found` |

The two bindings tests fail by assertion (`BINDINGS_GUIDE.md` does not name `surfacefallback`; the helpers' generic writers already write the line, so the guide is the
behaviour under test). A first draft of `test_sample_scope` and `test_emitter_intersect` also failed on two mistakes of the test (a private `inShadow`, a `CHider` that
was only forward declared); both were fixed in the test before the evidence above, and neither was predicted. Reconfigured with the option OFF afterwards.
**Approved by the coordinator under the implement autonomy (red as predicted)**, 2026-12-15.

### Pin edits (T043a, T054a to T054d, T056a, T058, T058a): red evidence on the tree before each edit, 2026-12-15

Each red was observed with the Phase 2 library edits in place and the pin untouched; each edit then moved exactly the named value and carries a dated comment.

| Task | Test | Red evidence (before the edit) |
| --- | --- | --- |
| T043a | `tests/unit/registry/integrator_doubles.cpp` `tableK` | `:139:25: error: missing field 'render' initializer [-Werror,-Wmissing-field-initializers]` (6 diagnostics; test_registry_pairs, _integrator_statements, _frame_abort, test_service_frame_lights, _session_counts do not compile) |
| T054c | `tests/lights/light_registry_testkind.cpp:77`, `test_service_selection.cpp:80-82` | `missing field 'evalDirect' initializer` |
| T054a | `tests/lights/light_layout_c17.c` | `:11:16` static assertion (version 1.0.0 required, header is 1.1.0); `:29:16` `sizeof(struct OrLightKindTable) == 104` |
| T056a | `tests/lights/test_light_no_services_step.cpp:19` | static assertion `kRendererServicesVersion.minor == 9` |
| T054b | `LightAbi_Layout` | 4 checks: `test_light_abi_layout.cpp:41, 42 (65792 != 65536), 44 (1 != 0), 128 (112 != 104)` |
| T054d | `LightRegistry_NewerMinor` | 3 checks `test_light_registry.cpp:111-113` (1.1.0 is no longer a newer minor than the header's) |
| T058a | `LightService_DocPaths_Mutation` | `version: the text to break is not in src/libshader/lights/lightAbi.h: OR_ABI_VERSION(1, 0, 0)` |
| T058 | `LightService_DocPaths_Mutation` | `no_version: the text to break is not in DEVNOTES_DETAILS/LIGHT_SERVICE.md: The light ABI version 1.0.0 is the current one` |

After the edits: `ctest -R 'LightAbi_Layout|LightRegistry_|LightService_NoServicesStep|LightService_DocPaths'` 14 of 14 pass.

**Found, not edited (stop sent to the coordinator):** `tests/lights/test_service_purity.cpp:71` and `tests/lights/test_service_thread_identity.cpp:61` are
positional `OrLightKindTable` initialisers that end at `evalEmissionNone` and fail `-Wmissing-field-initializers` for `evalDirect` (the same shape as T054c, not in the
pre-approved list). The two targets do not build until a trailing `nullptr` is approved; the full build stays at exit 2 on exactly these two files.

### Guard-OFF coverage finding

With `OPENRENDER_042_RED_TESTS=OFF` the main build compiles none of the Phase 2 tests (only `Direct_SamplingSites` is registered under `-L '^direct$'`), so a green
"exit 0" with the guard OFF covers the libraries only. The Phase 2 tests were compile-checked and run with the guard ON (68 tests under `-L '^direct$'`).

### First run of the 68 tests (guard ON) and what the failures were

59 of 68 passed on the first run. The 9 failures, all defects of tests I wrote or an expectation the contract fixes, none a threshold:
`Consumer_OutputsCopied` (expected the displayed colour times the opacity; a shader's Ci is already premultiplied, the closures frame shows the Ci the consumer wrote),
`Consumer_FrameSlotPrecedence` and `Consumer_PreWorldBxdfParameters` (asserted the Cs/Os bits were 0 with no consumer; the substitute surface reads them itself, so the
assertion is now "a consumer adds exactly Cs and Os to the 035 bits"), `Fallback_Token_RoundTrip` (a real defect: my `ribOut.cpp` edit put the `Attribute "shade" "surfacefallback"`
writer under the `arealight` attribute instead of the `shade` one; moved), `Direct_SampleScope_ClassicEquals` (the reference summed `illuminance`'s lights but the test also
sampled the ambient entry), `LightKind_EvalDirect_Rect` (the test's rect edges faced away from the receivers), `Emitter_DefaultBody` (no consumer delivery in a scene with no Bxdf object),
`Emitter_IntersectMatchesSample` (a `memcmp` over a struct with padding). After the fixes 67 of 68 pass.

### STOP: `LightKind_EvalDirect_BoundArea` is not bit-exact when the point is re-found from `wi` (decision for the maintainer)

The test asserts, as contracts/mis-pdf.md section 6 and T036 require, that `evalLight` at a `sampleLight` sample's own `wi` returns the sample's contribution and density bit for
bit. It fails, and stays bit-exact and red until the maintainer decides. Measured on the 64 points of `lt-bound-quad.rib`: the pdf and the measure are equal; the contribution
differs in the last one or two bits (`0x3f168ce8` against `0x3f168ce6`, `0x3eb14d1f` against `0x3eb14d1e`, 18 of 18 checked differences); the cause is the emitter point: `P` differs from
the sample's in at least one component for 24 of the 64 points (1 or 2 ulp: 5.96e-08, 1.19e-07, 2.38e-07) and the recovered `(u, v)` differs at the 1e-7 level, e.g. (0.495983839, 0.367540985)
against (0.495983869, 0.367540896); the eval's own re-normalised `wi` differs for 6 of 64. `sample()` maps `(u1, u2)` to `(leaf, u, v)` and to a point by float arithmetic;
the kind's `evalDirect` receives only the float direction (rounded from the double `(P_light - P_ref) / |...|`), intersects the ray, and evaluates the point from the recovered
`(leaf, u, v)`. A ray re-find from the float `wi` therefore cannot return the sample's `P`: that is what is shown. It does not show that bit equality is impossible. The mesh kind
(`meshEvalDirect`, the same construction) is **not measured**: no test of this phase samples it against `evalDirect`.
Options that meet the contract as written: (a) `boundSampleDirect` (and `meshSampleDirect`) draws `(u1, u2)`, gets `P0`, computes the float `wi`, then calls `intersectEmitters` along that `wi`
and runs the shader at the point it finds, so a sample is by construction what `evalDirect` returns for its own direction (one extra intersection per sample; it moves `sampleDirect`'s output
for the bound light, so the 041 tests that pin it, `-L '^light_service$'`, are to be run first: any that pins boundarea sample values against `iterateBoundAreaLight` is a pin of its own);
(b) at the service level, `evalLight` consults the answer retained by the last `sampleLight` of the same light and point and returns that entry when the `wi` bits match, else calls the
kind's `evalDirect` (exact for the sample's own direction, which is what the contract asks; a BSDF-strategy direction never needs equality with a sample, so the ray re-find serves it; the
kind-level `evalDirect` alone is still not exact, and the service keeps per-call state). Fallback only: (c) amend the contract to "up to the rounding of the emitter point", the tolerance
the coordinator rejected.

### The Consumer precedence tests: strict form, with a mutation (2026-12-15)

A first rewrite of `Consumer_FrameSlotPrecedence` and `Consumer_PreWorldBxdfParameters` asserted `with == without | (Cs|Os)`; the no-consumer bits already held Cs and Os because the
Bxdf's substitute is the world's `defaultsurface`, which reads them, so that form passed with the frame slot ignored (vacuous). The scenes now give a pre-world `Surface "constant"`
(no `defaultsurface` is bound, the substitute is empty) and the tests assert `(none & (CS|OS)) == 0` and `with == none | CS | OS` for each slot. Mutation: `usedShaderParameters`
reading only `defaultClosureConsumer()` (the frame slot ignored) turns both tests red (`042-p2-mut1`); reverted.

### Where presence is applied (decision 4, contracts/visibility-samples.md section 1)

Exactly once, by the producer: the hider's closure consumer writes `Oi = Os * closureTreePresence(tree)` into the work's `Os` (Phase 3, T073; there is no producer on a live path in Phase 2).
The estimator reads the work's `Os` as `Oi` and never reads the tree's `transparent` components (`directIntegrator.cpp` header comment; data-model.md section 2). `Direct_Estimator_PresenceOnce`
(a tree with a `transparent` component of presence 0.5 and a work `Os` of 0.5) asserts the film's opacity is 0.5 and its radiance `Oi * Lo` = 0.25, not 0.125. 69 tests under `-L '^direct$'`
with the option ON (the plan's 68 plus this one).

### `Direct_Atmosphere_ClassicOrder`, the Linux reference (decision 8)

`tests/direct/references/atmosphere-classic-order-linux.sha` was captured on the pre-change Linux tree (`openrender-042`, which holds the base tree: no `tests/direct`, no Phase 1 or 2 file, built before any
edit of `shade()`), x86_64, GCC 13.3.0, with a throwaway program that is the test's `emit` path over the Phase 1 harness files (`directHarness.*`, `mcSeeds.h` from `12c84712`) added to that tree
for the capture and removed afterwards (`tests/direct` deleted, `tests/CMakeLists.txt` restored): `reyes c0d36c99d44b84ab`, `zbuffer 5ef6c692e4cff483`, `raytrace 5ef6c692e4cff483`
(cpujob `042-linux-classicorder` and `042-linux-classicorder-emit`, exit 0). macOS has `reyes 09da6575da2cd81e`, the other two equal.

### T041 reconstructed on the Phase 1 tree (2026-12-15)

T040 and T041 were not done before the implementation. T041 was approved by the coordinator under the implement autonomy; the red run was reconstructed after the implementation on the Phase 1 tree:
a throwaway worktree `042-redcheck` at `12c84712`, with only the new `tests/direct/*` files, `tests/direct/CMakeLists.txt` (the registrations behind the red guard) and the two bindings tests
(`tests/python/test_prman_fallback.py`, `tests/lua/test_prman_fallback.lua`) copied in; `cpujob 042-redcheck-cfg cmake -B build -S . -DOPENRENDER_042_RED_TESTS=ON` (69 tests under `-L '^direct$'`, the 68 of
the plan plus `Direct_Estimator_PresenceOnce`); `direct_harness` built (exit 0) and each test target built under cpujob `042-redcheck-build` (log `build/042-redcheck-build.log`). **All 15 targets fail to compile and every
first error is a missing symbol or header of this spec**, as T027 to T039 predict: `test_atmosphere_order` (`setFrameClosureConsumer`), `test_closure_blend` (`closureBlend.h`), `test_consumer_amendment` (`Os`/`Ci` in `ClosureBatch`, `wantsOutput` not virtual),
`test_direct_registered` and `test_estimator` (`transport/directIntegrator.h`), `test_emissive_bxdf` (`emissiveBxdfTable`), `test_emitter_intersect` (`CAreaHit`), `test_fallback_token` (`RI_SURFACEFALLBACK`, `COptions::surfaceFallback`),
`test_light_evaldirect` and `test_Direct_LightAbi_1_1` (`OrLightKindTable::evalDirect`, `lightKindHasEvalDirect`), `test_mis_contract` (`misContract.h`), `test_plan_rows` (`ClosureFrame::Transport`, `SurfaceFallback`),
`test_sample_scope` (`SamplePointBatch`, `CShadingContext::SamplePointScope`), `test_Direct_AbiLayout` (`transport/film.h`), `test_Direct_TableChecks` (`transport/renderDispatch.h`). The two bindings tests were not re-run there (they need a built
python module and lua binding). Nothing unexpected. The worktree was removed with `git worktree remove --force`, nothing else.

### `declared_set.txt` re-capture (T048, M8 pre-approved move 1), 2026-12-15

Red on the tree: `SceneInterface_Services` fails with `line 2: expected [variables 126] actual [variables 127]` (test_services.cpp:194 and :262). The first capture inserted the line before
`closuremode`, which renumbered two later variables (three changed lines): not the pre-approved diff. The declaration of `surfacefallback` in `src/ri/state/declarations.cpp` was moved first of the three (the table lists
the newest first, as the comments there say), the tree rebuilt, and the capture re-run: `cpujob 042-declared-capture build/tests/unit/scene_interface/capture_scene_interface_declared_set tests/unit/scene_interface/reference --capture --recapture`.
`git diff` of the file: `-variables 126`, `+variables 127`, `+v 126 surfacefallback type=9 container=1 storage=0 entry=- numFloats=1 numItems=1 marker=0x0`, nothing else. `-R 'SceneInterface_|Fallback_Token'` 17 of 17 pass.

### Label runs with the red guard ON, 2026-12-15 (cpujob `042-p2-labels`, log `build/042-p2-labels.log`; `-L architecture` 51 of 51, `042-p2-arch`)

`plugin_abi` 73/73, `^closures$` 159/159, `closuremode` 62/62, `bxdf` 54/54, `state` 72/72, `architecture` 51/51 with `allowlist.txt`, `ribvector-core-residual.txt` and `metrics-baseline.txt` unchanged against HEAD.
Not green, and why:
- `^light_service$` 194 of 199 (the 5 are: `LightKind_EvalDirect_BoundArea`, the STOP above; and `LightService_Purity`, `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}`, which are stale binaries (Bus error): their targets do not build until the two positional tables are approved).
- `^rslshade$` 108 of 109: `Shade_DocPaths` failed on my own edit of `DEVNOTES_DETAILS/SHADING_LIBRARY.md` (the sentence that named `IAreaLightSampler` tripped the guide's "a paragraph that speaks of area lights says reserved" rule); the sentence was reworded (no test touched) and the check passes.
- `registry` 23 of 24: **`Registry_IntegratorLookup` fails, a pin this spec moves and not on the pre-approved list (T042 STOP).** `tests/unit/registry/test_registry_integrator_table.cpp:97`:
  `REG_CHECK_MSG(registry.size() == 1, "size %d", registry.size())` fails with `size 2` because the built-in `direct` integrator is now registered next to `classic`
  (the next line, `registry.at(0)` is `classic`, still holds). Old value 1, new value 2; the edit would be `size() == 2` (and a check that `direct` is the second); no other pre-existing test failed
  for a moved value. Not edited; awaiting the maintainer.

### Maintainer decisions of 2026-12-15 (recorded at Phase 2)

| Date | Question | Options | Answer |
|---|---|---|---|
| 2026-12-15 | `evalDirect` of `boundarea` was not bit-equal to the sample at its own direction (contribution 1-2 ulp, emitter P 1-2 ulp for 24 of 64 points: a float wi cannot carry P's bits) | (a) the sample re-finds its point along its own float wi through `intersectEmitters`; (b) a measured tolerance; (c) make the sample carry P | (a), and add the mesh kind's bit-exact comparison (`LightKind_EvalDirect_Mesh`); run `-L '^light_service$'` before and after, a moved 041 pin is a new stop |
| 2026-12-15 | `test_registry_integrator_table.cpp:97` `size() == 1`; positional tables in `test_service_purity.cpp:71`, `test_service_thread_identity.cpp:61` | edit with dated comment, or leave red | Approved, nothing else edited (red: Registry_IntegratorLookup `size 2`; `-Wmissing-field-initializers` errors at the two tables) |
| 2026-12-15 | `src/ri/transport/renderDispatch.{h,cpp}` is not in plan.md / data-model.md (decision A) | keep, or fold into the core | Keep; converge updates plan and data-model |
| 2026-12-15 | `CEmitterSet::intersect` for quadrics: K=24 tessellation plus Newton (decision B) | as written, or analytic | Accepted |
| 2026-12-15 | Invented names and standing decisions #3, #7, #8, #10, #13, #14 | accept as implementation detail | Accepted, to be checked by converge against the documents: names `lightKindHasEvalDirect`, `emissiveBxdfTable`, `setTransport/setSurfaceFallback/setDefaultSurface`, `resolveSurfaceFallback`, `CAreaHit`, `SDirectLifecycleCounts`/`transportDirectLifecycleCounts`, `SRenderFailureReport`, `OrTransportLight/LightList/DirectAnswer/Lobe`, `STransportCall`, `attachFrameTransport`, `closureBlendDescriptor` with `ClosureBlendKind/Field/Descriptor`, `renderDispatch`, `CRendererContext::defaultSurfaceOfWorld()`; decisions #3 static frame consumer slot, #7 `OrIntegratorFrame::ciChannelOffset[16]`, #8 core-side services take a call-context struct, #10 the sample table's time is shutter open, #13 `ClosureBatch::Os` always set and Ci/Oi only with `wantsOutput()`, #14 `ClosureFrame` transport stays Classic in Phase 2 |

### NEW STOP 2026-12-15: option (a) moves a 041 pin (`LightBound_EmitterMotion-rslo`)

`-L '^light_service$'` before option (a) (`042-p2-ls-before`): 198/199, only `LightKind_EvalDirect_BoundArea` red. After (`042-p2-ls-after`, build10): 199/200 pass,
`LightKind_EvalDirect_BoundArea` and `LightKind_EvalDirect_Mesh` green (Mesh: 512 samples bit for bit; red first: pdf and distance 1 ulp, 7 distinct failures on the tree before
the change), `-L '^direct$'` 70/70, but `LightBound_EmitterMotion-rslo` fails: "320 emitter points compared, largest deviation from the closed form 1.5, 127 failures, first:
the emitter point at t is the point at 0 plus (0, 1.5 t, 0)". Cause: `CEmitterSet::intersect` ignores its `time` argument (its hit tables are built at shutter open), so the ray
along the sample's wi is tested against the emitter at shutter open and the re-found point is not the drawn point at time t. The same defect makes `evalDirect` of a moving
emitter wrong today (it was invisible because no test compared evalDirect with a sample on a moving emitter). Nothing edited in the pin.

### Defect found by the 041 pin `LightBound_EmitterMotion-rslo` (2026-12-15), fixed

The stop above (option (a) moved `LightBound_EmitterMotion-rslo`) was a defect in this phase's own code, not a design choice: gotcha 46 says a moving emitter is sampled at the
shading point's shutter time, and `CEmitterSet::intersect` (written in this phase) ignored its `time` argument, so the ray was tested against the shutter-open geometry.
Maintainer/coordinator answer 2026-12-15: option 1, make `intersect` time-aware; the pin stays unedited and must be green.

Fix: `CEmitterLeaf::moving` (`CSurface::moving()` at collection); `buildHitHierarchy()` keeps a moving leaf out of the bounding hierarchy (`movingLeaves_`); `intersect()` tests
each moving leaf with `intersectMovingLeaf()`, which places the corners of the leaf's faces at the ray's shutter fraction through the leaf's own `sample()`
(`CSurface::samplePoint(u, v, P, Ng, time)`, a new defaulted `time` argument: a positive time drops `PARAMETER_BEGIN_SAMPLE` so a primitive blends its motion keys, time 0 is bit
for bit what it was), takes the face hit's (u, v) from the shutter-open face's own barycentrics (`faceUV`), refines on the true surface at `time` where `sample()`'s table does,
and applies the trim test. A pure function of (ray, time): nothing is cached between calls (a per-call corner map), so the thread-identity property of `sample()` holds. Static
leaves are untouched (same hierarchy, same bits). No primitive kind is excluded: every kind answers `sample()` at a time, which is the function this uses. Cost: one `samplePoint`
per distinct corner per ray per moving leaf (2 triangles for a planar quad, up to 8 x 8 x 2 or 24 x 24 x 2 faces for a tessellated or quadric leaf), only for emitters that move.

New test `LightKind_EvalDirect_Moving` (`tests/direct/test_light_evaldirect.cpp`, scene `tests/lights/scenes/lt-bound-emitter-motion.rib`): sample equals `evalDirect` at its own wi
at the five shutter fractions 0, 0.25, 0.5, 0.75, 1, bit for bit (pdf, distance, contribution, wi, P), 320 samples. Red first, on the tree with option (a) and the time-blind `intersect`
(build 042-p2-build10): `evalDirect` answered NO_SAMPLE (status 1 != 0, pdf 0, contribution 0) for the samples at the later fractions. A first attempt at the fix left the corners at
shutter open (`samplePoint` kept `PARAMETER_BEGIN_SAMPLE`, which the polygon's `sample()` reads as "first key only"): still red, by a debug print of the corners (3 1 1 at time 0.5), then
fixed as above and green. Converge note: data-model.md / plan.md wording of M2 ("the tables are the shutter-open ones") must say that `intersect` places a moving leaf at the ray's time.

Results after the fix (build 042-p2-build13, guard ON): `-L '^light_service$|^direct$'` 264/264, including `LightBound_EmitterMotion-rslo`/`-slo` (unedited), `LightKind_EvalDirect_*` (7 sections)
bit-exact.

### T062 (2026-12-15): the RED keywords of Phase 2 removed

`${DR_PHASE2_RED}`, the C17 compile-property guard and the bindings guard are gone from `tests/direct/CMakeLists.txt` (the option and the RED keyword of the helpers stay for later
phases). The tree reconfigured with `-DOPENRENDER_042_RED_TESTS=OFF -DOPENRENDER_042_COST_TESTS=OFF` (`build/042-p2-reconf.log`), full build 042-p2-build14: exit 0, every Phase 2 test now compiled
in the default configuration. Labels (log `build/042-p2-labels2.log`): `^direct$` 71/71, `^light_service$` 201/201, `^rslshade$` 109/109, `plugin_abi` 73/73, `^closures$` 159/159,
`closuremode` 62/62, `bxdf` 54/54, `registry` 24/24, `state` 72/72, `^arealight$|shadow060|cellshading` 818/818.

### T063 (2026-12-15): mutation checks of the Phase 2 code

Each mutation was applied to the source alone, the tree rebuilt (`cpujob`, `-j4`), the named test group run, the source restored and the tree rebuilt (driver outside the repo, logs
`build/042-p2-mutations.log`, `-mutations2.log`, `-mutations3.log`). A mutation that no test caught was a gap in this phase's own tests; each was closed with a test edit (new
tests, so no approval needed) and the mutation rerun, red first.

| # | Mutation | Result | Caught by |
|---|----------|--------|-----------|
| M1 | `powerHeuristic` replaced by the balance heuristic (`misContract.h`) | first run NOT caught (a weights-sum-to-one check holds for both heuristics); `Mis_WeightsSumToOne` now also pins `powerHeuristic(2,1) = 0.8`, `(1,2) = 0.2`, `(3,1) = 0.9`, `(1,1) = 0.5` | `Mis_WeightsSumToOne` |
| M2 | the pi of FR-012 dropped from the estimator's weight (`directIntegrator.cpp`) | caught (first attempt did not build: `kPi` unused under `-Werror`; redone keeping `kPi` used) | `Direct_Estimator_Convention`, `_PresenceOnce`, `_MisBothStrategies`, `_NoEvalDirectKind`, `_PremultipliedOs`, `_BoundLightC1` (6 of 14) |
| M3 | the Oi premultiplication skipped | caught | `Direct_Estimator_PremultipliedOs`, `Direct_Estimator_PresenceOnce` |
| M4 | the Direct+Surface row of `planSurfaceStep` made unreachable (IR-017 fires under direct) | first run NOT caught: the Plan_Direct_* bodies never ran (a Surface-only scene delivers nothing, so the consumer callback that holds the checks was never called and every check in it was vacuous). `inShading` now asserts the body ran; the scene binds `Bxdf "diffuse"` after the Surface so a batch is delivered; `planWith` plans for the Surface alone with a copy of the attributes (`bindSurface`), the Bxdf row case passes `surfaceGoverns = false` | `Plan_Direct_SurfaceEmission`, `_SurfaceHybrid`, `_SurfaceError` |
| M5 | the Ci copy-back skipped in `deliverClosures` | caught | `Consumer_OutputsCopied` |
| M6 | `closureTreeBlend` takes equal weights | first run NOT caught (ShapeChoice used four equal weights); weights are now `{0.1, 0.2, 0.3, 0.4}` and the expectation 0.1 | `ClosureBlend_ShapeChoice` |
| M7 | `CEmitterSet::intersect` ignores `trimAccepts` (both sites) | first run NOT caught (no trimmed emitter in the scene); new test `Emitter_IntersectTrim` (a NURBS patch with a square trim `[0.32, 0.68]^2`; samples tell whether the loop keeps its inside; rays through the centre, a corner and either side of a trim edge inside a face the table keeps). It first passed under the mutation because the 0.3 edge fell on a cell boundary of the 20 x 20 tessellation (no face straddled it); the edge was moved off the grid, the mutation then fails `gt.nearIn == keepsInside` (centre 0 corner 1 nearIn 1 nearOut 1) | `Emitter_IntersectTrim` |

Found on the way (own tests, both new in this phase): `Plan_Direct_SurfaceError` checked `RiLastError`, which the capture sink never sets (the renderer's sink forwards to the handler that
sets it); it passed only by accident. It now checks the record's severity (`DIAGNOSTIC_ERROR`, one record). No source change in this item beyond the tests; the unmutated tree was rebuilt
after each run (`cmake --build`, exit 0; `build/042-p2-build20.log`) and `Emitter_*`, `Plan_*` pass (9/9).

### T042 STOP opened 2026-12-15: a further existing test pins a value this spec moves (found by the Phase 2 everyday run)

Everyday run (`-LE 'determinism-sweep|gi_determinism_long' -j4`, `build/042-p2-everyday.log`): 3811 tests, 3810 pass, 1 failure, plus `LibShader_Format_rslo_lower_minor` Skipped by design
(as in `oracle/everyday-base-macos.txt`). The failure: **`Link_StaticConsumerRegistries`** (spec 030, `tests/link/static_consumer_registries.cpp` line 99, run by `tests/link/run_static_consumer_registries.cmake`),
which passed in the baseline. It asserts the integrator registry of a static consumer lists exactly `classic`; with `direct` registered (FR-001, T043) the registry lists `classic direct`, for both shader
formats ("FAIL: expected exactly the integrator \"classic\"", 4 checks failed; the four hiders and every render of the consumer are fine, 0 error reports). It is not one of the pre-approved pin moves, so the
test is NOT edited. The tests that did not move: the hiders half of the same consumer, `Registry_*` (38/38, the registry tests that name `classic` were already among the approved moves).

Options for the maintainer: (1) edit `static_consumer_registries.cpp` to expect exactly `classic` and `direct` in that order (the spec 030 intent, "a plain static link finds the built-ins by the call graph", is kept and now covers `direct`, which
is also registered by the call graph); (2) edit it to check that `classic` is listed and the list is a subset of the built-in names; (3) hold `direct` back from the static consumer (not possible without a second registration path: reject).
Recommendation: option 1. Nothing else of this run moved: the oracle and the architecture label are green (below).

### Phase 2 closing runs (2026-12-15)

- Byte oracle (`oracle.py --check base --case A --jobs 2`, `build/042-p2-oracle.log`): 1144 renders, 1144 scenes, **0 differing**.
- `ctest -L architecture` (`build/042-p2-arch.log`): 51/51; `allowlist.txt`, `ribvector-core-residual.txt`, `metrics-baseline.txt` unchanged against HEAD.
- `ctest -N -L '^determinism$'`: 173 tests, unchanged.
- Test inventory against `oracle/everyday-base-macos.txt`: all 3739 baseline names are still registered (none renamed or dropped); the 72 added are all this phase's (Direct 31, Fallback 8, LightKind 7,
  ClosureBlend 7, Plan 6, Mis 4, Consumer 4, Emitter 3, Bxdf 2). The everyday run is 3811 tests, one failure (`Link_StaticConsumerRegistries`, the T042 STOP above) and the by-design Skipped one.
- Edited pre-existing tests and their approval: `tests/lights/light_layout_c17.c` T054a; `tests/lights/test_light_abi_layout.cpp` T054b; `tests/lights/test_light_no_services_step.cpp` T056a;
  `tests/lights/light_registry_testkind.cpp` and `test_service_selection.cpp` T054c; `tests/lights/test_light_registry.cpp` T054d; `tests/lights/check_doc_paths_mutation.cmake` T058 (M8 move 2) and T058a;
  `tests/unit/registry/integrator_doubles.cpp` T043a; `tests/unit/registry/test_registry_integrator_table.cpp`, `tests/lights/test_service_purity.cpp`, `tests/lights/test_service_thread_identity.cpp`
  the maintainer's 2026-12-15 approval (table above); `tests/unit/scene_interface/reference/declared_set.txt` the recorded `surfacefallback` re-capture (T047/T048, M8 move 1); `tests/direct/CMakeLists.txt` this spec's own file.

### T042 answer (2026-12-15): option 1 approved; applied in part, second line stopped

Maintainer approved option 1 (2026-12-15): `tests/link/static_consumer_registries.cpp` expects exactly `classic` then `direct`, dated comment, nothing else. Red: the everyday run
(`build/042-p2-everyday.log`) and the single-test rerun above. Applied to the program (the check at line 99, its header comment). Rerun through `cpujob` (build `build/042-t042-build.log` exit 0):
the program now prints `integrators: classic direct` and passes its check, but `Link_StaticConsumerRegistries` still FAILS for rslo and slo because its CMake driver
`tests/link/run_static_consumer_registries.cmake` line 19 has the same pin as a second copy: `if(NOT _out MATCHES "integrators: classic\n")` -> "the integrator registry does not list exactly classic".
That file is outside the approved edit ("nothing else"), so it is NOT edited: put to the maintainer. Proposed one-line edit: `MATCHES "integrators: classic direct\n"`, message "exactly classic and direct", dated comment.

### T042 closed (2026-12-16): driver edit approved and applied, no further pin found

Maintainer approved the driver edit (2026-12-16): `tests/link/run_static_consumer_registries.cmake` line 19 now matches `integrators: classic direct\n`, the message reads "exactly classic and direct", with a dated
comment; nothing else. Red was observed before the edit (the rerun of 2026-12-15: both formats failed on that line with the program already printing `classic direct`). Green after: `cpujob 042-t042-link2`,
`ctest -R '^Link_StaticConsumerRegistries'` Passed (rslo and slo, both inside the one test). The Phase 2 everyday run showed no other moved value (3811 tests, this one failure only), so: **no further pin found**.
Files edited for this stop: `tests/link/static_consumer_registries.cpp` and `tests/link/run_static_consumer_registries.cmake`, nothing else.
