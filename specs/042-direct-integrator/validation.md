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
