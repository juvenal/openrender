# Validation record: spec 034 (RIS-style Pattern and Bxdf shader networks)

Evidence is written here as each task produces it. A section that is empty has not been reached.

## 1. Base and master drift (T001)

- Base hash (the starting tree of every comparison; T098 and T112 diff against it): `13f58c75263b26cb1ba917b68d1ef27fa0ab67f6` (master, #284, #288 and #291 included).
- `git rev-parse HEAD`: `07b7a5a91f6152c4693a47168c22453b12404a08`
- `git rev-parse master`: `13f58c75263b26cb1ba917b68d1ef27fa0ab67f6`
- `git merge-base --is-ancestor 13f58c75 HEAD`: succeeds.
- `git diff --stat 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'`: empty (the branch is the starting tree plus the spec artifacts).
- Master drift at the start of the run (2026-12-04): none, master is still `13f58c75`.
- CLAUDE.md rules followed: the worktree copy and the main checkout's copy are byte-identical (`diff` empty, same last-change time), so one set of rules.

## 2. clang-format table (T002)

`clang-format --dry-run -Werror` on the unedited HEAD file (repo `.clang-format`). A file marked DIRTY is edited by hand in its own style and never reformatted.

| File | Status |
|---|---|
| src/common/rendererc.h | clean |
| src/common/variable.h | clean |
| src/common/variable.l, variable.y | not clang-formatted (note only; there is no variable.cpp: the entry points are in the generated variable.y) |
| src/ri/parse/rib.l, rib.y | not clang-formatted (note only) |
| src/ri/parse/ri.h | clean |
| src/ri/parse/ri.cpp | DIRTY |
| src/ri/parse/riInterface.h | clean |
| src/ri/parse/riInterface.cpp | clean |
| src/ri/output/ribOut.h | clean |
| src/ri/output/ribOut.cpp | DIRTY |
| src/ri/state/patternTable.h | clean |
| src/ri/render/rendererContext.h | DIRTY |
| src/ri/render/rendererContext.cpp | DIRTY |
| src/libshader/shading/shaderGroup.h | DIRTY |
| src/libshader/shading/shaderGroup.cpp | DIRTY |
| src/libshader/shading/shaderRefs.h | clean |
| src/libshader/shading/shading.h | DIRTY |
| src/libshader/shading/shading.cpp | DIRTY |
| src/libshader/shading/shaderParameters.cpp | DIRTY |
| src/libshader/shading/CMakeLists.txt | not clang-formatted |
| src/libshader/closures/bxdfAbi.h | clean |
| src/libshader/closures/builtinBxdfs.cpp | DIRTY |
| src/libshader/closures/bxdfInstance.h | clean |
| src/libshader/closures/closureStep.cpp | DIRTY |
| src/python/prman.py, src/lua/prman.lua | not clang-formatted |
| tests/shading_system/test_group_one_layer.cpp | clean |
| tests/closures/bxdf_layout_c17.c | clean |
| tests/closures/test_bxdf_layout.cpp | clean |

## 3. Baseline failing sets (T005, T006, T010)

**macOS** (the starting tree, `build/start-tree/*.log`, none of it tracked). The everyday command was run in four `-I` position ranges
(`-LE 'determinism-sweep|gi_determinism_long' -I 1,800 / 801,1600 / 1601,2400 / 2401,3400 -j4`, one `cpujob` job each, labels `s034-baseline-1` to `-4`) because one job could exceed the
2700 s limit; the ranges are disjoint and cover every position of the filtered list.

| Run | Result |
|---|---|
| everyday, chunk 1 / 2 / 3 / 4 | 801 / 800 / 800 / 49 tests, all passed (the chunks' summaries add to 2450 while `ctest -N` listed 2449 tests: the result lines of the logs show `GiFixture_ICache` twice, so one test of the first range counts twice; nothing was left out, the ranges are disjoint and the last selected only 49) |
| failing set | **empty** (one test is Skipped by design: `LibShader_Format_rslo_lower_minor`, which passes in the ctest summary) |
| `-L architecture` | 47 of 47 passed (`baseline-arch.log`) |
| the ten `SmallScale_*` tests of #291 (label `smallscale`) | present in the everyday run, all passed |
| determinism sweep (`-L '^determinism-sweep$'`, `-j2`, ranges 1,1700 and 1701,3400) | **915 entries**, 915 passed, 0 failed (735 s); the second range selected nothing (the sweep sits wholly in the first) |
| `Visual_*` wall times | `build/start-tree/visual-times.txt`: 294 tests, 198.5 s in all (the "before" of `perf.md`, SC-007) |

Swap readings before the long jobs (`swapcheck.sh`, `build/start-tree/swap-readings.txt`): 1307 MB, 1474 MB, 1474 MB, 1474 MB free (the gate is 1024 MB); no job ran below it.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `/home/juvenal/Projects/Development/CLI/openrender-034`, remote `cpujob -j2`, T008 to T011). Sync: `specs/034-pattern-bxdf-networks/tools/sync_linux.sh`, 6163 files synced and
`sha256sum -c` verified; configure `-DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF`; build at `-j2` exit 0 with one GCC 13 warning in the unedited tree (recorded, not fixed):
`tests/arealight/test_photon_smoke.cpp:124:15: warning: ignoring return value of 'int system(const char*)' declared with attribute 'warn_unused_result'`. `free -m` before each job is in
`build/lx-free0.txt` on the host (about 5 to 7 GB free memory, swap 4095 MB free throughout).

| Run (`-j2`) | Result |
|---|---|
| `-L architecture` | 47 of 47 passed |
| everyday, `-I` ranges 1,500 / 501,1000 / 1001,1500 / 1501,2000 / 2001,2500 / 2501,3400 | 501 / 500 / 500 / 500 / 450 / (empty) tests = 2451 runs; **one failure: `TextureTile_RenderByteIdentical` (GitHub #45, the known failure)**; everything else passed (`LibShader_Format_rslo_lower_minor` Skipped by design) |
| determinism sweep (`-I 1,1700` and `1701,3400`) | **915 entries**, 915 passed, 0 failed (1577 s); the second range selected nothing |
| byte oracle | see section 4 |

## 4. Starting numbers (T004 to T007)

macOS starting-tree build (T003): `cmake -B build -S .` (vcpkg through `VCPKG_ROOT=/Users/juvenal/.vcpkg`, `VCPKG_INSTALLED_DIR=/Users/juvenal/.cache/vcpkg-installed/openrender`), then
`cpujob s034-build0 cmake --build build --config Release -j4`: exit 0, no compiler warning (the only `warning` lines are ld64's "ignoring duplicate libraries" and the Swift package's
link warnings). Artifacts kept in `build/start-tree/` (not tracked): every shipped `.rslo` and `.slo`, `oshader`, `op_symbols.txt`.

| Item | Value |
|---|---|
| `kRendererServicesVersion` (`src/libshader/shading/rendererServices.h`) | 2.7.0 |
| `OR_BXDF_ABI_VERSION` (`bxdfAbi.h`) | 1.0.0 |
| `OR_CLOSURE_ABI_VERSION` (`closureAbi.h`) | 1.0.0 |
| `RSLO_FORMAT_*` (`rsloFormat.h`) | 2.0.0 |
| `SLO_FORMAT_MINOR` / `SLO_FORMAT_MINOR_BASE` / `SLO_FORMAT_MAJOR` / `SLO_FORMAT_PATCH` (`sloFormat.h`) | 1 / 0 / 2 / 0 (a module records 2.1.0 only with DSO operands, otherwise 2.0.0) |
| shipped `.rslo` / `.slo` in `build/shaders` | 59 / 59 |
| probe `.rslo` / `.slo` in `build/tests/shaders/probes` | 78 / 78 |
| exported `op_*` and `rsl_*` symbols of `libRSLRuntime` | 261 (`build/start-tree/op_symbols.txt`; nm lists the Mach-O names with a leading underscore) |
| everyday set (`ctest -N -LE 'determinism-sweep|gi_determinism_long'`) | 2449 tests |
| determinism sweep (`ctest -N -L '^determinism-sweep$'`) | 915 entries (CLAUDE.md's figure) |
| `-L visual` | 1248 tests |
| byte oracle record, macOS (`start-034`, T007, retaken after F1) | `specs/054-shading-rate-all-hiders/oracle/start-034-macos.json`: **1038 scenes** (1024 `exit 0`, 14 `exit 255`; the 14 are exactly the scenes that also fail in spec 054's `sync4-macos.json`), scene list `specs/034-pattern-bxdf-networks/oracle/start-scenes.txt` (1038 lines). sha256 `ee623c38de906faa1f1ec562701c1d40322c1542bff4a3193a5fbfb5573b9a14`; fresh resume file `build/start-tree/oracle-rec2.ckpt`, `cpujob s034-oracle-rec2`, `--jobs 2`. The first record (before the fix) is kept untracked as `build/start-tree/start-034-macos.first.json`; the two have the same scene set and differ only in the files of 66 `lightglobals-*` scenes. |
| byte oracle record, Linux (`start-034`, T011, retaken after F1) | `start-034-linux.json`: 1038 scenes, the same set as macOS, 1024 `exit 0` and 14 `exit 255` (the same 14 as macOS and as 054's `sync4-linux.json`); list `oracle/start-scenes-linux.txt`; the fixed `oracle.py` was synced alone (rsync `-c`, sha256 `72feefc0097cf0641c37babd3d0e66806f6b1fb808938a9fe1070a824550710a` on both hosts, nothing else touched); the record was copied back with rsync `-c` and compared on both hosts: `c924c46d3f2e6385803024304c7c71245b9842827176a4d4824ab34a7bab9e72` (remote job `s034-lx-oracle-rec2`, `--jobs 2`) |

## 4a. Phase 1 skeleton evidence (T012 to T018)

- `tests/networks/` holds `CMakeLists.txt` (`nw_executable`, `nw_test`, `nw_shader`, `nw_shader_copy`, `nw_render_pair_test`, target `networks_shaders`, the empty `OPENRENDER_034_RED_TESTS` block), `render_pair.cmake`
  (adapted from `tests/arealight`, no git call), `tools/imgdiff.py` (the failure message of a pair) and 25 test shaders in `shaders/`. `tests/CMakeLists.txt` gains the option (default OFF) and one `add_subdirectory(networks)`.
  No test is registered yet: `ctest -N -L networks` lists 0, the everyday set still lists 2449 and the sweep 915.
- The four mixed-format copies (`nw_s_slo`, `nw_scale_slo`, `nw_two_slo`, `nw_surface_f_slo`) are written at configure time by `nw_shader_copy` into `build/tests/networks/shaders-src/` with the declaration renamed
  (the loaders key on the declared name); `file(COPY_FILE)` is not used (CMake floor 3.19).
- `cpujob s034-nwshaders cmake --build build --target networks_shaders -j4`: exit 0; `build/tests/networks/shaders` holds 29 `.rslo` and 29 `.slo` (25 sources plus the 4 copies).
- T016, the seven 137-shader checks (`ShaderCompilerImmutability|Shaders_BytesUnchanged|Compiler_Bytes137|Compiler_Detection|Compiler_MetadataEqualsReader|ShaderMetadata_Shipped|Sloinfo_Output137`,
  `ctest -j4`, job `s034-137`): **7 of 7 passed** with the new directory built, counts and references unchanged.
- T018, `ctest --test-dir build -L architecture -j4` after the skeleton (job `s034-arch1`): **47 of 47 passed**, as the baseline (47 of 47). No `domain-map.txt` line was needed and no allowlist line was touched.
- T017, `specs/034-pattern-bxdf-networks/tools/gen_scenes.py` (not run against `examples/rib/tests`): a scratch run with `--out` wrote 67 scenes (sweep entries: 5 families x 3 hiders x 2 formats = 30, plus 3 mixed = 33; the
  rest are the broadcast, isolation, deriv, deriv-local, displace-local and raytrace-hits probes) and `--check --out` on that directory reported 67 match; `--check` against the real directory reports 67 missing, as it must before Phase 4.

## 5. Red evidence per phase

(none yet: Phase 1 has no red test)

## 6. The three expectation changes and their approvals

(none yet: T045 `ShadingSystem_GroupOneLayer`, T074 `Bxdf_Layout_*` and the newer-minor case of `Bxdf_Registry_*`)

## 7. Sweep entry counts

(not yet recorded)

## 8. Byte-identity evidence

(not yet recorded)

## 9. macOS and Linux results

(not yet recorded)

## 10. Perf

(not yet recorded)

## 11. Findings reported to the maintainer

- **F1 (resolved, a deviation from the tasks, approved by the maintainer).** The first starting-tree oracle record (T007, T011) had 82 scenes at `exit 255` on both platforms instead of spec 054's 14: the oracle's SHADERS list
  (`env_for_render()` in `specs/054-shading-rate-all-hiders/tools/oracle.py`) did not name the directories the 68 `lightglobals-*` scenes of spec 059 bind their `lg_*` shaders from (measured: `Failed to find shader
  "lg_light_ol_a"` before, none after). The maintainer approved fixing the tool on this branch (the same decision as spec 058's). The edit adds, after the `cellshading` directory and behind the same `os.path.isdir`
  filter, `build/tests/visual/lightglobals/{rslo,slo,mix-rslolight,mix-slolight}`, and nothing else in the file. Before re-recording, `lightglobals-ol-reyes.rib` was rendered with the oracle's own environment and
  found its shaders (exit 0). Both records were then retaken (section 4): 1038 scenes, 14 `exit 255` on each platform, the same 14 as spec 054's baseline. tasks.md is not edited beyond the [X] marks.
- **F2.** The oracle has 1038 scenes, not the 925 that T007 quotes (spec 054's figure): T098 and T112 should expect 1038.
