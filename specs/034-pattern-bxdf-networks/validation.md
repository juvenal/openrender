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

> **Superseded by section 12** (re-baseline on `e1d623b0`): the rows of sections 3 and 4 were taken on `13f58c75`.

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

> **Superseded by section 12** (re-baseline on `e1d623b0`): the rows of this section were taken on `13f58c75`. The records `start-034-{macos,linux}.json` named below are now the ones of section 12.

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

### Phase 1

No red test (baselines and the skeleton).

### Phase 2 (T026: red evidence on the starting code, configure `-DOPENRENDER_034_RED_TESTS=ON`, then OFF again)

Each executable was built alone (`cpujob s034-p2-red-<target> cmake --build build --target <exe> -j4`, logs `build/p2-red/build-*.log`) and the set run with
`cpujob s034-p2-red-run ctest --test-dir build -R 'Reference_|Pattern_|Network_Refusal_' -j4 --output-on-failure` (`build/p2-red/run.log`). Every result is the one tasks.md
predicts, so each red is **approved: as predicted** (the maintainer's approval of tasks.md is Constitution III's, per the coordinator's standing authorization).

| Test | Result on the starting code | Failure line | Approval |
|---|---|---|---|
| `Reference_Grammar_Accepts`, `_ParsesForLaterRefusal`, `_Refuses`, `Reference_EnumAppended` | build failure of `test_reference_grammar` | `test_reference_grammar.cpp:38:16: error: use of undeclared identifier 'parseReference'` and `:55:37: error: use of undeclared identifier 'CONTAINER_REFERENCE'` | approved: as predicted |
| `Pattern_Grammar_Rib`, `_MissingHandle`, `_CApi`, `_ObjectBegin`, `_BeforeWorldBegin` | build failure of `test_pattern_statement` | `test_pattern_statement.cpp:75:118: error: only virtual member functions can be marked 'override'` (`RiPatternV`), `:151:9: error: use of undeclared identifier 'RiPattern'`, `:155:9: ... 'RiPatternV'` | approved: as predicted |
| `Network_Refusal_Primitive` | failed by assertion | `test_reference_sites.cpp:140: CHECK failed: has("Parameter \"reference float rp\" is a reference; ...")` and `:141: CHECK failed: !has("is not declared")`; the diagnostic today is `code=41 severity=2 ./reference_sites.rib (1): Parameter "reference float rp" is not declared` | approved: as predicted |
| `Pattern_RibOutRoundTrip`, `Pattern_RibOutReference` | failed by assertion | the parser reports `RIB Parse error` at `Pattern` and the written file has no Pattern statement (`test_pattern_ribout.cpp:150: CHECK failed: text.find("\"reference color Kd\" [\"src:Cout\"]") != npos`, and the round-trip statement checks) | approved: as predicted |
| `Pattern_Bindings_python` | failed | `AttributeError: 'Ri' object has no attribute 'Pattern'` | approved: as predicted |
| `Pattern_Bindings_lua` | failed | `attempt to call a nil value (method 'Pattern')` | approved: as predicted |
| `Pattern_Bindings_SameText` | failed | the Python helper test fails with the same `AttributeError` | approved: as predicted |
| `Pattern_PreviewIgnores` | **first run passed, test corrected, then failed** | see the note below; after the correction: `FAIL: examples/rib/tests/arealight-probe-quad-raytrace.rib: the load of the copy wrote to stdout or stderr: PatternRIB Parse error` | approved: as predicted (after the correction) |

Note on `Pattern_PreviewIgnores`: as first written (a copy of the area-light preview test, watching stderr only) it PASSED on the starting code, which T026 expects red. Cause: the preview's parse
warning (`RIB Parse error`, `warning(CODE_BADFILE)`) is printed on stdout (`diagnosticsPrintDefault`: errors on stderr, warnings and info on stdout), and the extraction of the scene with the unknown statement
equals the one without it (the parser skips the statement). The extraction comparison alone cannot be red; the "no diagnostic" check can, once it watches both streams. The test now redirects stdout and stderr to
the capture file, and fails as above on the starting code. This is a defect of my first draft of the test, not of the code under test; recorded here because T026 predicts red.

Green on arrival (characterisations, K-6; each shown red by a scratch flip of one expected value, then restored, `build/p2-red/flip-*.log`): `Reference_ParseVariableRefuses`, `Network_Refusal_Declare`, `_Attribute`,
`_Option`, `_DisplayChannel`, `_Hider`: all six passed on the starting code (T026's prediction) and all six failed with the flip (`ctest -R` of the flipped build: 6 of 6 failed).
What they pin: `Declare` and `DisplayChannel` with a reference declaration report nothing and declare nothing; `Attribute`, `Option` and `Hider` report `Parameter "reference float <n>" is not declared` (`CODE_BADTOKEN`).

Test organisation, one deviation from the task text: T021 lists `Reference_ParseVariableRefuses` as one test that also checks `parseReference("reference float reference")`. That half needs the new API and
cannot compile on the starting tree, while T026 expects the existing-class half green; so the parseVariable half is its own program (`test_reference_parsevariable.cpp`, green on arrival) and the
`parseReference` name check is in `Reference_Grammar_Accepts` (`{"reference float reference", TYPE_FLOAT, "reference"}`).

### Phase 3 (T046: red evidence on the starting code, configure `-DOPENRENDER_034_RED_TESTS=ON`)

Configured with the option ON (`cpujob s034-p3-cfg`), `networks_shaders` rebuilt (the two new consumer shaders), each red executable built alone, and the set run with
`cpujob s034-p3-red-run ctest -R '^(Pattern_Scope_|Pattern_NetClient|Network_Refusal_(Split_|EmptyHandle|BadHandle|MissingName|Resolve_|ShaderType_)|Network_Keys_)' -j4 --output-on-failure`
(`build/p3/red-run.log`): **36 tests, 35 failed and 1 passed on the starting code**, every one as tasks.md T046 predicts (the core ignores `Pattern`, does not split or check a reference, and the builder has no checks):
**approved: as predicted**, except the one deviation listed below the table. First failing line of each test:

| Test | Result | First failing assertion |
|---|---|---|
| `Network_Keys_FailedPatternThenLight` | failed | `test_keys.cpp:50: CHECK failed: lightKeyAfter("Pattern \"nw_s\" \"a\"\nLightSource \"distantlight\"\n") == ordinalKey(static_cast<uint64_t>(base + 1))` |
| `Network_Keys_OnePerNode` | failed | `test_keys.cpp:59: CHECK failed: a != nullptr && b != nullptr` |
| `Network_Keys_PreWorldSharesOrdinal` | failed | `test_keys.cpp:114: CHECK failed: pre != nullptr && pre->instanceKey == ordinalKey(0)` |
| `Network_Keys_RefusedTakesNone` | failed | `test_keys.cpp:97: CHECK failed: !r.diag.empty()` |
| `Network_Refusal_BadHandle` | failed | `white space: expected a diagnostic with "is not a valid name" (code 41); got:` |
| `Network_Refusal_EmptyHandle` | failed | `empty handle: expected a diagnostic with "the handle is empty" (code 41); got:` |
| `Network_Refusal_MissingName` | failed | `missing name: expected a diagnostic with "the shader name is missing" (code 41); got:` |
| `Network_Refusal_Resolve_Declared` | failed | `declared color, parameter float: expected a diagnostic with "declared reference color but parameter "Kd" of "nw_surface_f" is float" (code 41); got:` |
| `Network_Refusal_Resolve_Handle` | failed | `never defined: expected a diagnostic with "no pattern node "zz" is defined in this scope at this statement" (code 44); got:` |
| `Network_Refusal_Resolve_Interim` | failed | `valid, float: expected a diagnostic with "not available yet" (code 11); got:` |
| `Network_Refusal_Resolve_Output` | failed | `unknown output: expected a diagnostic with "node "a" (shader "nw_s") has no output "nope"; its outputs are: f" (code 41); got:` |
| `Network_Refusal_Resolve_Parameter` | failed | `no such parameter: expected a diagnostic with "shader "nw_surface_f" has no parameter "nonesuch"" (code 41); got:` |
| `Network_Refusal_Resolve_Types` | failed | `float into color: expected a diagnostic with "output "f" of "a" is float, parameter "Kd" of "nw_surface_c" is color" (code 41); got:` |
| `Network_Refusal_Resolve_Uniform` | failed | `varying into uniform: expected a diagnostic with "output "f" of "a" is varying; parameter "Kd" of "nw_surface_uniform" is uniform and must be declared varying to be conne` |
| `Network_Refusal_ShaderType_Aov` | failed | `aov: expected a diagnostic with "parameter "aov_f" of shader "nw_aov" has the name and type of a declared global variable" (code 43); got:` |
| `Network_Refusal_ShaderType_AreaLight` | failed | `AreaLightSource "arealight": expected a diagnostic with "a light shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_Atmosphere` | failed | `Atmosphere "fog": expected a diagnostic with "an atmosphere shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_Exterior` | failed | `Exterior "fog": expected a diagnostic with "an exterior shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_Imager` | failed | `Imager "background": expected a diagnostic with "an imager shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_Interior` | failed | `Interior "fog": expected a diagnostic with "an interior shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_Light` | failed | `LightSource "distantlight": expected a diagnostic with "a light shader takes no reference parameters" (code 11); got:` |
| `Network_Refusal_ShaderType_NodeType` | failed | `light: expected a diagnostic with "shader "nw_light" is a light shader; a pattern node must be a surface shader" (code 45); got:` |
| `Network_Refusal_ShaderType_NotFound` | failed | `pattern not found: expected a diagnostic with "Failed to find shader "no_such_node_shader"" (code 45); got:` |
| `Network_Refusal_ShaderType_ObjectBlock` | failed | `test_refusal_types.cpp:64: CHECK failed: node("n1") != nullptr` |
| `Network_Refusal_Split_Array` | failed | `row 2 Pattern: expected a diagnostic with "is an array; arrays cannot be connected" (code 41); got:` |
| `Network_Refusal_Split_Form` | failed | `row 4 no colon Pattern: expected a diagnostic with ""nocolon" is not of the form handle:output" (code 41); got:` |
| `Network_Refusal_Split_OneString` | failed | `row 3 two strings Pattern: expected a diagnostic with "takes one string "handle:output"" (code 41); got:` |
| `Network_Refusal_Split_Twice` | failed | `row 5 two references Pattern: expected a diagnostic with "is given twice" (code 41); got:` |
| `Network_Refusal_Split_Type` | failed | `row 1 Pattern: expected a diagnostic with "has type string; accepted: float, color, point, vector, normal, matrix" (code 41); got:` |
| `Pattern_NetClient` | failed | `test_pattern_scope.cpp:95: CHECK failed: node("a") != nullptr` |
| `Pattern_Scope_BeforeWorldBegin` | failed | `test_pattern_scope.cpp:75: CHECK failed: pre != nullptr` |
| `Pattern_Scope_Exit` | failed | `test_pattern_scope.cpp:29: CHECK failed: outer != nullptr` |
| `Pattern_Scope_NestedShadows` | failed | `test_pattern_scope.cpp:62: CHECK failed: node("a") != nullptr && node("a") != outerA` |
| `Pattern_Scope_PreWorldBxdfAndDisplacementKept` | Passed |  |
| `Pattern_Scope_PreWorldSurfaceDropped` (renamed `_PreWorldSurfaceKept`, see deviation 1) | failed | `test_pattern_scope.cpp:119: CHECK failed: after != nullptr && std::strcmp(after->getName(), "defaultsurface") == 0` |
| `Pattern_Scope_RedefineReplaces` | failed | `test_pattern_scope.cpp:48: CHECK failed: first != nullptr && second != nullptr && first != second` |

- `Pattern_Scope_PreWorldBxdfAndDisplacementKept` passed, as predicted (green on arrival).
- **Deviation 1, `Pattern_Scope_PreWorldSurfaceDropped` failed although T040 predicts green on arrival.** Measured on the starting code (a probe line printing the name): after `Surface "nw_surface_f"` before `WorldBegin`,
  the surface bound after `RiWorldBegin()` is still `nw_surface_f`. `RiWorldBegin` binds the defaultsurface only when no Surface is bound (`if (!currentAttributes->surface())`), and its `attributeBegin()` copies the pre-world
  binding. A pre-world Surface is therefore **kept** today, not "replaced by the default surface at `WorldBegin`" as spec.md FR-003 (last sentence), clarification Q6, plan.md row 3 and tasks.md T040 and T057 say. Reported to the
  coordinator for a maintainer decision. **Decided by the maintainer, 2026-12-05: correct the spec; a pre-world Surface, with or without references, is kept through `WorldBegin` as today, no code change.** Amended, each with the dated note
  "(corrected 2026-12-05 at implement: measured, a pre-world Surface is kept)": spec.md FR-003 (last sentence) and clarification Q6, plan.md row 3, tasks.md T040 and T057. The test is renamed `Pattern_Scope_PreWorldSurfaceKept`
  (T057's `Network_Scope_PreWorldSurfaceWithReferencesDropped` is now `..._Kept`) and pins the kept behaviour: it is green on the starting code.
- **Deviation 2, `Network_Keys_PreWorldSharesOrdinal`** is described as "green on arrival", but with no `Pattern` in the core there is no pre-world node, so it is red on the starting code and goes green with T049. What it pins is that the pre-world
  node shares ordinal 0 with the world's **default surface** (the first two ordinals of a world belong to the default surface and default light, so the first user shader gets 2), not with "the first world shader" as FR-021's wording said. **Decided by the maintainer, 2026-12-05: pin the measured behaviour and fix the wording** (spec.md Edge Cases and FR-008, plan.md K-9, research.md, contracts/pattern-statement.md, tasks.md T044 and T113's issue draft now say "the world's default surface", each with a dated note); `Network_Keys_PreWorldSharesOrdinal` stays as written.
- **T045, `ShadingSystem_GroupOneLayer`:** `test_shading_system_group_one_layer` fails to compile on the starting code, as predicted (`test_group_one_layer.cpp:67:54: error: too many arguments to function` for the five-argument `connect`;
  the same at `:68`). The ctest entry would still run the previous binary, so it is not part of the run above. Diff of the expectation (approval: spec.md FR-010 and maintainer decision O-6, 2026-12-03; no test disabled, no threshold moved):
  `connect()` four arguments and "CODE_INCAPABLE ... not supported before spec 034" (x3) became `connect()` five arguments with `CODE_BUG` for a toLayer other than null, `CODE_BUG` for a second `shader()` in one group, a check that neither takes a key or loads, and a check that the old text is gone.
- Test-authoring defects found while building (mine, not predictions): a `const` on `getName` in two sources (fixed); a `sed -i` that silently did nothing on macOS (replaced by a script).

### Phase 3 green (T050 to T052; configure OFF, every job through `build/p2-gate.sh` at the 512 MB gate)

`cpujob s034-p3-t ctest -R 'Pattern_|Network_Refusal_|Network_Keys_|ShadingSystem_|Reference_'`: **67 of 67 passed** (the 36 red tests of the table above are green, `ShadingSystem_GroupOneLayer` passes with its new expectation). After the formatting of the
new sources: `-L networks` **58 of 58**; the regression labels `-L 'bxdf|closures|state|shading_system|shading_parity|common|smallscale'` **979 of 979**; the key tests by name (`LightKey_|Bxdf_NoKey|Bxdf_Refusals|SamplingKey`) 3 of 3;
`-L architecture` **47 of 47** (no allowlist or metrics line touched; Shading reads Graphics State's `CAttributes::patterns`, an allowed edge); the everyday set in four `-I` ranges (801 / 800 / 800 / 131 = **2532 results = the re-baselined
2496 plus the 36 new `networks` tests, every one passing**; the failing set is empty, so no scene without `Pattern` or `reference` changed). Linux (GCC 13 `-Werror`, remote `cpujob -j2`, sync 6210 files): build exit 0, no warning;
`-L 'networks|common|architecture|shading_system|bxdf'` **173 of 173**.

What was implemented: `patternNodeOf()` (shaderRefs.h) and the closed note of spec 025 in patternTable.h (T047); `ShaderGroupBuilder` (shaderGroup.{h,cpp}): `SStagedReference`, the five-argument `connect()` that stages (CODE_BUG for a toLayer other than
null), the second `shader()`/`node()` as CODE_BUG, `find()` on the description before `bind()`, the node rules (surface type, no parameter that is a declared global) and rows 6 to 13 in order, the colour/point-like pair accepted with its one
warning, and the interim CODE_INCAPABLE ("not available yet") when every check passes; `failure()` tells the caller whether a shader was not found (a Surface then binds nothing, as before) or a check refused it (the previous binding stays) (T048).
rendererContext.{h,cpp}: the split helper (rows 1 to 5), `getShaderWithReferences()`, `RiPatternV` (steps 1 to 8 and the F3 handle rule: not empty, no white space, not a type or class keyword: one error, no node, no key), `RiSurfaceV` and `RiDisplacementV`
(no reference: today's `getShader()` path unchanged; with references: the builder), `RiBxdfV` (split and refusals, every valid Bxdf with a reference is refused with the interim error until Phase 5) and the six refusing statements (T049). rib.y: the
row 3 check (`referenceValuesCheck`: the RIB reader is the only layer that knows how many values a reference was given) in the Pattern, Surface, Displacement and Bxdf rules, and `parameterListCheck` now takes a kind: a primitive gets the new wording,
Hider, Option and Attribute keep "not declared", and the Imager lets a reference through so the core can refuse it with the shader type in the message.

Findings and corrections found while making the tests green (all in tests or in the rules above, none in the spec text beyond the two maintainer decisions):
- An AOV parameter is a `STORAGE_GLOBAL` parameter only when a variable of that name and type is declared global: `Declare "aov_f" "global varying float"` (a `DisplayChannel` statement does not declare it); the three tests that need R4 use that declaration.
- The loader keeps a shader's parameters last-declared-first; the "its outputs are: ..." list is put back in declaration order.
- A light statement needs its handle (a number or a string) before its parameter list, so the six `ShaderType_` tests give the lights one.
- The Imager statement reached `parameterListCheck` and was refused there with "not declared" before the core could name the shader type (the `kShader` kind above).

## 5a. Phase 2: inventory and implementation notes

**T027, the inventory before the first source edit** (light greps):

- `parseVariable(` call sites: **67 in `src/`** (the figure R7 expects), outside its own definition and header: `ribOut.cpp` 24, `rendererContext.cpp` 35, `rib.y` 2, `shader.cpp` 1, `blobby.cpp` 1,
  `channelRegistry.cpp` 1, `declarations.cpp` 1, `pl.cpp` 1, `texture3d.cpp` 1. 14 more in `tests/` (81 in all): `test_mpoint.cpp` 4, `test_state_channel_registry.cpp` 3, `contract_services.h` 2,
  `test_common_variables.cpp` 2, `table_services.h` 1, `case_messages.cpp` 1, `case_type_mismatch_real.cpp` 1. None of them changed.
- Switches over a variable container (`switch (... container)`): `ribOut.cpp:2000` (the `numItems` macro of the second `writePL`, has a `default`), `rib.y:334` (`default`), `pl.cpp:1339` and `:1394`
  (`default`), `polygons.cpp:517`, `:1081` and `:1937`, `rsloMetadataReader.cpp:88` (switches over `RSLO_CONTAINER_*`, the shader object's own enumerators, not `EVariableClass`).
- Files that name `RiBxdfV`/`RiBxdf`: `src/ri/output/ribOut.{h,cpp}`, `src/ri/parse/{ri.h,ri.cpp,rib.y,riInterface.h,riInterface.cpp}`, `src/ri/render/rendererContext.{h,cpp}`, `DEVNOTES_DETAILS/BINDINGS_GUIDE.md`,
  `DEVNOTES_DETAILS/PATH-TRACING_HIDER.md` and the tests (`tests/closures/{bxdf_support.h,test_bxdf_shading.cpp,test_bxdf_statement.cpp}`, `tests/shading_parity/{CMakeLists.txt,
  test_shader_parameter_bxdf_governed.cpp}`, `tests/unit/rib_parse/test_object_block_attributes.cpp`). No export list, header list, wrapper or binding glue names it. Two back-ends override `RiBxdfV`:
  `CRibOut` (writes the statement) and `CRendererContext` (binds it). `RiPatternV` got the same places: declared in `ri.h`/`ri.cpp`, virtual in `riInterface.{h,cpp}` (ignores), overridden in `CRibOut`
  (writes it). `CRendererContext` does **not** override it: the core ignores `Pattern` on purpose until Phase 3 gives it a scope (tasks.md, Phase 2 purpose). The two documents that name `RiBxdf` are Phase 7's.

**T028, the `-Wswitch` result.** Plan K-6 says no switch can meet the new enumerator; the macOS build says two do: `polygons.cpp:517` and `:1081` (the two `switch (cParameter->container)` of the polygon mesh's
parameter copy, no `default`): `error: enumeration value 'CONTAINER_REFERENCE' not handled in switch [-Werror,-Wswitch]`. Fixed as T028 prescribes, with an explicit `case CONTAINER_REFERENCE:` that reports
`CODE_BUG` ("A reference parameter reached a polygon mesh"), no suppression. A reference can never get there: the parser refuses it on a primitive and the parameter list of a primitive never holds one. The build
after that is clean (no warning from first-party code). GCC 13 is T037's check.

**Findings of the phase** (also in section 11):

- F3. `Pattern "checker" "float frequency" [8]` is a syntax error at `[8]` as T020 requires, but bison's default reduction runs the statement's action first: the back-end sees `Pattern "checker"
  "float frequency"` (handle `float frequency`, no parameter) and then the parser reports `RIB Parse error` at `[`. The parse error is a warning and the parse goes on, so in Phase 3 such a line would define a
  node whose handle is the parameter's declaration text. `Pattern_Grammar_MissingHandle` pins what the task states (the error is reported, the parameter never reaches the back-end, at most one call) and not
  "nothing reaches the back-end", which the one-rule grammar of T031 cannot give. Not fixed (the rule is the one T031 and the contract name); the maintainer may want Phase 3's `RiPatternV` to refuse a handle
  that contains a space, or the rule to look at the next token.
- F4. contracts/reference-parameters.md "Who accepts it" says only the primitives go through `parameterListCheck`; in `rib.y` the Imager, Hider, Option and Attribute statements go through it too (an Imager
  "performs no parameter list checking" but calls it). The new wording ("is a reference; a reference parameter is accepted only by Pattern, Bxdf, Surface and Displacement") would have replaced the
  "is not declared" text of Attribute, Option and Hider, which K-6 pins unchanged (the first run of `-L networks` showed exactly that: `Network_Refusal_Attribute`, `_Option` and `_Hider` failed). The check
  now takes `bool primitive` (default true) and the four non-primitive callers pass false, so only a primitive gets the new wording and the others report "not declared" as before.

## 6. The three expectation changes and their approvals

(none yet: T045 `ShadingSystem_GroupOneLayer`, T074 `Bxdf_Layout_*` and the newer-minor case of `Bxdf_Registry_*`)

## 7. Sweep entry counts

(not yet recorded)

## 8. Byte-identity evidence

(not yet recorded)

## 9. macOS and Linux results

### Phase 2 (T030, T035 to T038)

Every job below went through `build/p2-gate.sh` (the swap gate of 1 GiB, polling up to 20 minutes, then `cpujob`; the readings are in `build/p2-red/swap-readings.txt`: 1053 to 1155 MB free at each start). The one
exception: the four small single-target builds of the red evidence (T026: `test_reference_parsevariable`, `test_reference_sites`, `test_pattern_ribout`, `test_pattern_preview`, a few seconds each) ran with 923 MB
free, below the gate, before I had put the gate in a script; nothing since has.

macOS (`build/p2/*.log`, nothing tracked):

| Run | Result |
|---|---|
| T030 first run, `-R 'Reference_\|Network_Refusal_'` | 10 of 11 passed; `Network_Refusal_Primitive` failed until T031, as T030 predicts |
| `-L networks` (T035), `cpujob s034-p2-networks` | **22 of 22 passed** (`Reference_Grammar_*` 3, `Reference_EnumAppended`, `Reference_ParseVariableRefuses`, `Network_Refusal_*` 6, `Pattern_Grammar_*` 5, `Pattern_RibOut*` 2, `Pattern_Bindings_python`, `_lua`, `_SameText`, `Pattern_PreviewIgnores`) |
| `-L 'common\|libshader\|rslcompile'` (the callers of `parseVariable()`) | **98 of 98 passed** |
| `-L architecture` (T038) | **47 of 47 passed**; no allowlist or `metrics-baseline.txt` line touched |
| everyday set (T036), four `-I` ranges at `-j4` | 801 / 800 / 800 / 71 = **2472 results = T005's 2450 plus the 22 new tests**; the failing set equals T005's (empty) after one re-run: `ShadingParity_JitPL_trace_samples_cone` and `SloGates_JitlessDisabled` hit the 396 s timeout in range 2 (`everyday-2.log`) while the machine's load average was 52 (another session's jobs), and passed alone at 45.3 s and 35.1 s (`rerun.log`; 40.3 s in the baseline). Not a regression of this phase. `LibShader_Format_rslo_lower_minor` Skipped by design |
| `bison` | no conflict reported by the build |
| `-Wswitch`/`-Werror` | clean after the two explicit cases of `polygons.cpp` (section 5a) |

Linux (T037; `specs/034-pattern-bxdf-networks/tools/sync_linux.sh`: 6176 files synced and verified; remote `cpujob s034-lx-b2 cmake --build build --config Release -j2`, then `cpujob s034-lx-t2 ctest -L "networks|common|architecture" -j2`):
the GCC 13 `-Werror` build finished with no warning and no error (the earlier `test_photon_smoke.cpp` warning is in a file that was not recompiled); **91 of 91 passed**, among them the 22 `networks` tests, so
the new enumerator meets no `-Wswitch` error on GCC either. The ssh connection was reset after the remote chain had written its logs (`build/lx-p2-build.log`, `build/lx-p2-test.log` on the host); both logs are complete.
`free -m` before each remote job is in `build/lx-free0.txt` on the host.

Formatting (T002's table): `rendererc.h`, `variable.h`, `ri.h`, `riInterface.h`, `riInterface.cpp` and `ribOut.h` were clean and are clean (`riInterface.h` was run through clang-format: the only change besides my line is
the alignment of the trailing comment of the `RiBxdfV` line); `ri.cpp`, `ribOut.cpp` and `polygons.cpp` were not clean and were edited by hand; the new test sources were formatted.

## 10. Perf

(not yet recorded)

## 11. Findings reported to the maintainer

- **F1 (resolved, a deviation from the tasks, approved by the maintainer).** The first starting-tree oracle record (T007, T011) had 82 scenes at `exit 255` on both platforms instead of spec 054's 14: the oracle's SHADERS list
  (`env_for_render()` in `specs/054-shading-rate-all-hiders/tools/oracle.py`) did not name the directories the 68 `lightglobals-*` scenes of spec 059 bind their `lg_*` shaders from (measured: `Failed to find shader
  "lg_light_ol_a"` before, none after). The maintainer approved fixing the tool on this branch (the same decision as spec 058's). The edit adds, after the `cellshading` directory and behind the same `os.path.isdir`
  filter, `build/tests/visual/lightglobals/{rslo,slo,mix-rslolight,mix-slolight}`, and nothing else in the file. Before re-recording, `lightglobals-ol-reyes.rib` was rendered with the oracle's own environment and
  found its shaders (exit 0). Both records were then retaken (section 4): 1038 scenes, 14 `exit 255` on each platform, the same 14 as spec 054's baseline. tasks.md is not edited beyond the [X] marks.
- **F2.** The oracle has 1038 scenes, not the 925 that T007 quotes (spec 054's figure): T098 and T112 should expect 1038.
- F3 and F4: see section 5a (`Pattern "checker" "float frequency" [8]` reaches the back-end as a statement with the handle `float frequency` before the syntax error is reported; contracts/reference-parameters.md
  misses that Imager, Hider, Option and Attribute also go through `parameterListCheck`, now told apart by a `primitive` flag).
- F5. `-Wswitch` found two switches over a container (`polygons.cpp:517` and `:1081`) where plan K-6 expected none; fixed by T028's own rule (section 5a).
- F6. The shared `cpujob` lock was held for stretches by another session's long `blender` jobs and the machine's load average reached 52 while this phase's everyday run was going (two timeouts, re-run alone and green); the swap
  stayed within about 100 MB of the gate for hours, so every job waited at the gate.
- **F3 resolved (maintainer decision, relayed by the coordinator).** Phase 3's core `RiPatternV` refuses a handle that is not a valid name: empty, containing whitespace, or starting with a type keyword (so
  `float frequency`). On a refusal it reports one error, defines no node and takes no instance key. The grammar is left unchanged (T031's one rule stands). Phase 3 extends `Pattern_Grammar_MissingHandle` or adds a
  sibling test that, once the core handles `Pattern`, asserts that no node is defined under `"float frequency"`. Until then the Phase 2 test pins what the base back-end can see (section 5a).
- F7. #285 (services 2.8.0) adds `refreshMovingDefaults()` for an instance whose bind-time init answered a shutter-close key; a `CShaderGroup` that delegates to its terminal would not refresh its node layers. No 034 task
  covers it. Per the coordinator, Phase 4 will start with a written proposal in this file (what to refresh, where, and the test that proves a node default in a named space follows the shutter), reported before any code.

## 12. Re-baseline on e1d623b0 (master merged into the branch)

Rule of the maintainer: each spec merges master at its next phase boundary and re-takes its baselines on the merged tree. **Base hash `e1d623b0`** (master after #285, merged into this branch).
Everything in sections 3 and 4 and the oracle rows were taken on `13f58c75` and are superseded by this section; section 9's Phase 2 rows (taken on `13f58c75` plus Phase 2) stay as the record of that commit.

Starting numbers of the merged tree (T004): `kRendererServicesVersion` **2.8.0** (was 2.7.0); `OR_BXDF_ABI_VERSION` 1.0.0; closure ABI 1.0.0; `.rslo` 2.0.0; `.slo` minor 1 (base 0); 59 `.rslo` and 59 `.slo` shipped; 78 and 78 probes;
261 `op_*`/`rsl_*` symbols, identical to the `13f58c75` list (`diff` empty). Artifacts kept in `build/start-tree/` (the old ones are in `build/start-tree-13f58c75/`).

Every macOS job went through `build/p2-gate.sh` (swap 1180 to 1601 MB free at each start, the gate is 1024 MB, `build/p2-red/swap-readings.txt`); none was refused.

| Run (macOS, `cpujob -j4`, sweep `-j2`) | `13f58c75` (superseded) | `e1d623b0` |
|---|---|---|
| everyday set listed (`ctest -N -LE 'determinism-sweep\|gi_determinism_long'`) | 2449 (before Phase 2) | **2495** = 2449 + 22 `networks` + 24 new `ShutterSpace` (#285) |
| everyday results, four `-I` ranges | 2450 results, failing set empty | **2496 results** (801 / 800 / 800 / 95), **failing set empty**, one Skipped by design (`LibShader_Format_rslo_lower_minor`); 40 `ShutterSpace` tests in it |
| determinism sweep | 915 entries, 915 passed | **915 entries, 915 passed** (948 s) |
| `-L architecture` | 47 of 47 | 47 of 47 (merge gate) |
| `Visual_*` times (`build/start-tree/visual-times.txt`) | 294 tests, 198.5 s | 294 tests, **229.3 s** (the "before" of `perf.md`; the machine was shared with other sessions' jobs, so this reading is the slower of the two) |
| byte oracle `start-034-macos.json` | 1038 scenes (1024 `exit 0`, 14 `exit 255`) | **1038 scenes, 1024 `exit 0`, 14 `exit 255`**, the same 14 as spec 054's `sync4-macos.json`; sha256 `1f14d20bfa20570492b6f73d8b5c5a64950bd851650ff8b1befe48b201a8db77`; fresh resume file `build/rb/oracle-rec.ckpt` |

Linux (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034`, remote `cpujob -j2`; `sync_linux.sh` 6203 files synced and verified; `free -m` before each job in `build/lx-free-rb.txt` on the host: 3.0 to 4.6 GB available, swap unused):

| Run | `13f58c75` (superseded) | `e1d623b0` |
|---|---|---|
| build | exit 0, one warning in the unedited tree | exit 0, **no warning** |
| `-L architecture` | 47 of 47 | 47 of 47 |
| everyday results (`-I` ranges 1,500 / 501,1000 / 1001,1500 / 1501,2000 / 2001,2500 / 2501,3400) | 2451 results, one failure (`TextureTile_RenderByteIdentical`, GitHub #45) | **2497 results** (= 2451 + 46); two failures: `TextureTile_RenderByteIdentical` (#45, known) and `Visual_sphere-texture3d-bake3d-reyes` (a segmentation fault of `orender`; passed alone with its `-slo` twin, `build/lx-rb-rerun.log`, 2 of 2): the intermittent texture3d `bake3d` crash recorded in CLAUDE.md (GitHub #122), not in the `13f58c75` run and not tied to this spec's files |
| determinism sweep | 915 entries, 915 passed (1577 s) | **915 entries, 915 passed** (1592 s) |
| byte oracle `start-034-linux.json` | 1038 scenes, 14 `exit 255` | **1038 scenes, 1024 `exit 0`, 14 `exit 255`**; sha256 `27fb7b596d514a5bff06f5b0b1f1fd43845e9b476d76f4eda3d01fc027654ea9` (copied back with rsync `-c`, compared on both hosts) |

Oracle against the `13f58c75` records, scene by scene (the old records are kept untracked as `build/start-tree/start-034-{macos,linux}.13f58c75.json`): the scene set is the same 1038 on both platforms and equal across platforms,
the same 14 scenes exit 255 (the 14 of spec 054's baseline; the `lightglobals-*` fix of the oracle's SHADERS list is kept), and **no scene's output file changed on either platform** (0 of 1038). The briefing expected the oracle to record
#285's image changes; there are none in the corpus. Probable reason (not checked scene by scene): #285 changes only a parameter default written in a named space on an object that moves, and the oracle's scenes (`examples/rib`, `examples/rib/tests`,
`tests/gi_determinism/scenes`, `tests/shading_contract/scenes`) have none; #285's own scenes (the 24 new `ShutterSpace` tests) are rendered by the tests, not by the oracle's corpus. Nothing else moved: shader bytes (`op_symbols.txt`, the 137-shader checks inside the everyday set) and every image are as before.
- **Swap gate lowered (maintainer decision, relayed by the coordinator, 2026-12-05).** The Mac swap gate is **512 MB free** for every job until the end of round 4 (it was 1 GiB). `build/p2-gate.sh` takes the reading
  itself (`sysctl vm.swapusage`, once a minute, up to 20 minutes, then it refuses with exit 99), because spec 054's `swapcheck.sh` refuses a threshold below 1024 and is not edited. Every Phase 3 job after the decision went
  through it at 512 MB; the readings are in `build/p2-red/swap-readings.txt`. Before it, the 1 GiB gate refused three of this phase's jobs after the full 20-minute wait (free swap 770 to 900 MB).

## 13. F7: refreshing a node layer's moving defaults (proposal of 2026-12-05, written before any Phase 4 code; awaiting the maintainer's decision)

**Finding.** #285 (services 2.8.0) marks an instance whose bind-time init answered a second (shutter-close) key (`CProgrammableShaderInstance::movingDefaults`) and, after `complete()`, `shade()` calls
`libshader::groupRefreshMovingDefaults(group, locals, numVertices, ss->shutterFraction)` for the surface, the displacement, the atmosphere and the message-passing surface, and `iterateLights` calls
`light->refreshMovingDefaults(...)`. The call re-runs the instance's own backend init (`IShaderBackend::initialiseAt`, `SInitRerun`) at each distinct shutter fraction and overwrites its varying defaults per point
(a uniform one at the first point's time; a parameter a RIB statement set, and every string, are left alone). A default written in a named space (`point "world" (0,0,0)`) therefore follows the space.

A Phase 4 group has two kinds of layer, and the plan covers neither:

1. **The terminal.** `shade()`'s five existing calls reach it through `CShaderGroup`. contracts/shader-group.md says "every virtual delegates to the terminal except `execute()` and `requiredParameters()`", but
   `refreshMovingDefaults` is a virtual added after that sentence was written, and `CShaderInstance`'s base body is a **no-op**: a facade that forgets to override it silently gives the terminal no refresh, with
   no compile error and no diagnostic. So the override is a task of its own.
2. **The node layers.** Their locals do not exist when `shade()` runs its refresh: `runShaderNetwork` allocates them (`layers[i]->prepare(shaderStateMemory, varying, n0)`) inside `execute()`, after `shade()`'s refresh
   block. Nothing in `shade()` can refresh them. Without a change, a node whose default is written in a moving named space reads the shutter-open value for every point while the same default on a plain
   Surface is correct: the network would render differently from the single shader it is supposed to equal (US2, SC-001's equalities, the intent of #285).

**Proposal (no new API, no services step, `kRendererServicesVersion` stays 2.8.0, `shade()`'s call sites untouched per K-7).**

- **What.** Each layer of the network, terminal included, gets exactly the refresh a plain instance gets: `layer->refreshMovingDefaults(locals, count, fraction)`, the same virtual `groupRefreshMovingDefaults` forwards to.
  Nothing new is computed: the node's `movingDefaults` flag is set by `ShadingSystem::bind()`'s init when the Pattern statement binds it (each node is a `CProgrammableShaderInstance` made by `bind()`, so it carries its own flag, its
  own `setByStatement` from `setParameters()`, and its own backend: a `.rslo` node and a `.slo` terminal each re-run their own init).
- **Where, the terminal.** `CShaderGroup::refreshMovingDefaults` (T064) is `terminal->refreshMovingDefaults(...)`. `groupRefreshMovingDefaults(group, ...)` is then correct for a group with no change to
  `shaderGroup.cpp`'s free function: it forwards to the instance, which for a group is the facade. The contract's list of delegating virtuals gains `refreshMovingDefaults` and `getParameterShape`'s neighbours are re-read for
  the same omission (T067 reads the other virtuals added since spec 033).
- **Where, the nodes.** In `runShaderNetwork` (T065), right after the loop that prepares `nodeLocals[i]` and before the first layer executes (the connection copies, which run after each layer, then overwrite a refreshed value
  of a parameter that is connected, as they overwrite a default today):

  ```text
  for i in order:  layers[i]->refreshMovingDefaults(nodeLocals[i], nv, ss->shutterFraction)
  ```

  with `nv` = the state's current `numVertices` (the count after derivative expansion: it is what `shade()` passes, `complete()` fills `shutterFraction` for it, and `prepare(..., n0)` sized the locals for `3 * n0`),
  and `ss->shutterFraction` read from the **state**, not from the composite varying (a node that writes `time` writes the composite's scratch copy; `shutterFraction` is either the batch's own `time` buffer or `complete()`'s copy,
  both outside what a node can write). A null `shutterFraction` (a state that was not completed: the imager, which holds no group) and a batch whose points are all at fraction 0 (every point of a frame static for shading) return
  at once, as for a plain instance; an instance with `movingDefaults` false returns before looking at anything. A node that never runs (US6, unread) is never refreshed. The Bxdf path (Phase 5) calls the same
  `runShaderNetwork`, so its nodes are covered with no further edit.
- **Safety.** The refresh writes only the node's locals and a scratch buffer of the call, reads the instance's immutable fields, and each backend's re-run is thread-safe by #285's contract (rslo: a `thread_local` arena;
  slo: the active context is cleared for its duration and restored, which also covers a `shade()` that runs inside a JIT function). A shared node (two consumers, two objects, two threads) is therefore safe.
- **Cost.** A scene with no moving named space: one virtual call returning on a flag per layer per batch. No change at all for a binding with no reference (the plain instance's path).
- **Not needed.** Lights, Interior, Exterior, Imager and Atmosphere take no group (FR-013): `iterateLights` and the volume step are unchanged. `displaceOnly` with message passing prepares the surface's group without running it:
  the terminal's facade refresh is the existing call, no node runs, nothing to refresh.

**Tests (red first, in the T054 to T062 block; the scenes come from `gen_scenes.py`, the checker is `test_pixel_probe` as for `ShutterSpaceDefault_*`, tolerance 0.2 as theirs).** The scenes copy
`tests/cellshading/scenes/space-default-{object,camera}-*.rib` (a one-pixel orthographic frame, the transform or camera motion before the `Surface`), with the `Pattern` placed exactly where the `Surface` was so the node's "shader" space
is the same space, and a new node shader `tests/networks/shaders/nw_space_default.sl` (`varying point Pobject/Pshader/Pworld = point "<space>" (0,0,0); output varying color c = color(Pobject[0] + 10, Pshader[0] + 10, Pworld[0] + 10)`)
feeding `nw_surface_c`'s `Kd`. The expected pixel is `ShutterSpaceDefault_*`'s, because the quantity and the frame are the same: object motion (10, 11, 10), camera motion (10, 9, 9) (R is the "object" default: #292 leaves it at 10;
if a node differs there, that is a stop-and-report).

| Test | Count | What it proves |
|---|---|---|
| `NetworkShutterSpace_node_{object,camera}_{reyes-cells,reyes-hits,raytrace-cells,raytrace-hits}_{rslo,slo}` | 16 | a node's default in a moving named space follows the shutter, every camera hider and mode, both formats |
| `NetworkShutterSpace_terminal_camera_{4 modes}_{rslo,slo}` | 8 | the terminal's own defaults still refresh through the facade (`terminal` = `nw_space_default_surface`, fed by an unrelated `nw_s` node on a dummy parameter); red if `CShaderGroup` forgets the override |
| `NetworkShutterSpace_mixed_camera_{reyes-cells,raytrace-hits}_{rslo-node-slo-terminal,slo-node-rslo-terminal}` | 4 | each layer re-runs its own backend's init |

28 tests, label `networks;shading_parity;visual` (the `cellshading` label stays #285's). The everyday set grows by 28, the determinism sweep is unchanged (these are probes, not sweep entries).

**Red evidence, in two steps (both predicted here; each counts as approved if it comes out exactly so).**
1. On the starting code every one of the 28 fails because the Pattern with a reference is refused (interim `CODE_INCAPABLE`: no image, or the plain default surface).
2. After the group, `runShaderNetwork` and the facade exist (T063 to T066) but **before** the node refresh line is added, the 16 node tests and the 4 mixed tests fail by the value alone: G and B read the shutter-open default
   (about 10 where the closed form says 9 or 11, by `ShutterSpaceDefault_*`'s own unfixed readings), the 8 terminal tests pass (the facade delegates). Then the one `runShaderNetwork` loop above turns them green. If instead the 8
   terminal tests are red at step 2, the facade did not delegate: fix that first.

**Edits this proposal asks the maintainer to approve (documents only until then; no code, no tasks.md edit beyond marks):**
(a) contracts/shader-group.md "Run" pseudo-code gets the refresh loop and its Facade list gains `refreshMovingDefaults`; data-model.md's `CShaderGroup` table the same; (b) tasks.md: T054 gets the 28 scenes (`gen_scenes.py`) and the
shader `nw_space_default.sl`, T055 the registration, T064 the facade override, T065 the loop, T062's expected-red list the `NetworkShutterSpace_` prefix and T067 the "read the virtuals added since spec 033" sentence; the test
inventory line `about 95` becomes about 123. (c) Nothing else of the spec moves: no FR, no threshold, no reference.

**Alternative considered and rejected:** refreshing a node's defaults at `groupPrepare` time. The node locals do not exist then (they are allocated per batch inside `runShaderNetwork`), and making them exist earlier would
allocate every layer's locals for batches that never run the network (a displaceOnly pass with message passing).

**Decision (maintainer, relayed by the coordinator, 2026-12-05): approved in full.** Design as proposed (the facade forwards `refreshMovingDefaults` to the terminal; the node-layer refresh loop in `runShaderNetwork`), the document edits (a) and (b) with a dated note on each, and all 28 `NetworkShutterSpace_*` tests. Stop rule: if a node's R channel differs from a plain Surface's, stop and report, do not adjust it. Build and test jobs need no further approval (standing authorization through `cpujob` with the 512 MB swap gate in the same command).

## 14. Phase 4 evidence

### Phase 4 red evidence on the starting code (T062; configure `-DOPENRENDER_034_RED_TESTS=ON`, `cpujob s034-p4-cfg`, then jobs through `build/p2-gate.sh` at the 512 MB gate; logs in `build/p4/`)

Built alone (`build/p4/red-build.sh`, `s034-p4-red-b`): the four in-process executables do not compile on the starting code, as predicted:

| Executable | Tests it carries | First error |
|---|---|---|
| `test_assembly` | 13 (`Network_Assembly_*`, `Network_Identity_*`, `Network_Conversion_*`, `Network_Container_*`, `Network_Scope_*`) | `test_assembly.cpp:29:10: fatal error: 'shaderNetwork.h' file not found` |
| `test_lazy` | 3 (`Network_Lazy_*`) | `test_lazy.cpp:38:9: error: use of undeclared identifier 'setNetworkRunObserver'` |
| `test_isolation` | 2 (`Network_Gate_Nesting`, `Network_Isolation_GlobalTable`) | `test_isolation.cpp:17:10: fatal error: 'shaderNetwork.h' file not found` |
| `test_hooks` | 5 (`Network_UsedParameters_Union`, `_StaticForShading_Time`, `_PrimvarsBindTerminal`, `_MessagesReadTerminal`, `_SitesTakeGroup`) | `test_hooks.cpp:29:10: fatal error: 'shaderNetwork.h' file not found` |

approved: as predicted. (A test-authoring defect of mine, found in the same log and fixed before the run below: `getName()` is not `const`, in `test_lazy.cpp:31` and `test_assembly.cpp`.)

The scene tests (`cpujob s034-p4-red-run ctest -R '^(NetworkProbe_|Network_Formats_|Network_Isolation_GlobalList|Network_Isolation_EveryGlobal|Network_Isolation_LightsAndGI|Network_Random_|Network_ThreadIdentity_|Network_PrimvarsBindTerminal_|NetworkShutterSpace_|Network_NoReferenceIsPlainInstance)' -j4`, `build/p4/red-run.log`): **71 tests, 68 failed, 3 passed**.
Every failure is the interim refusal, `RiSurface "<name>": shader networks are not available yet (spec 034, Phase 4) ...` followed by `orender failed with exit code 65280` (the scene exits 255): approved: as predicted.
Counts of the 68: `NetworkProbe_` 25 (chain2, chain3, fanout, twooutput, broadcast on three hiders = 15, deriv 4, isolation 3, displace 3), `Network_Formats_` 6, `Network_Isolation_EveryGlobal` and `_LightsAndGI` 2, `Network_Random_Identity` and `_IdentityMovesBefore` 2,
`Network_ThreadIdentity_` 3, `Network_PrimvarsBindTerminal_ConnectionWins` and `_NodeKeeps` 2, `NetworkShutterSpace_` 28 (16 node, 8 terminal, 4 mixed).
The 3 that passed, all characterisations or static guards with no behaviour to be red (the brief's rule "a red test that passes" is reported for each, none is a defect of the tests):
`Network_NoReferenceIsPlainInstance` (T057: green on arrival, by design), `Network_PrimvarsBindTerminal_Live` (the control of the primitive-variable probes: a primitive variable `Kd` reaches an unconnected `Kd`, which must be live today) and
`Network_Isolation_GlobalList` (a cmake check that the two isolation shaders name every global of the compiler's list: a text guard, the compiler's 25 non-light globals, green on arrival).

### Phase 4 red evidence, step 2 of the F7 prediction (T062; the group, `runShaderNetwork` and the facade built, the node refresh loop NOT yet added)

`cpujob s034-p4-t1 ctest -L networks -j4` (`build/p4/step2-run.log`, 152 tests): of the 28 `NetworkShutterSpace_*` tests the **16 `node` and the 4 `mixed` fail by value alone and the 8 `terminal` pass**, exactly the two-step prediction of section 13:
no `orender failed`, every failing image reads the shutter-open default. Object motion, the 8 `node_object_*` tests: `channel 0: got 10, want 10; channel 1: got 10, want 11  FAIL; channel 2: got 10, want 10` (R equal to a plain Surface's: the #292 stop rule did not trigger).
Camera motion, the 8 `node_camera_*` and the 4 `mixed_*` tests: `channel 0: got 10, want 10; channel 1: got 10, want 9  FAIL; channel 2: got 10, want 9  FAIL`. The 8 `terminal_camera_*` tests passed, so the facade's `refreshMovingDefaults` forwards to the terminal.
**approved: as predicted.** Then the one `runShaderNetwork` loop (`layer->refreshMovingDefaults(nodeLocals[i], numVertices, ss->shutterFraction)`) was added (see the green record below).

### Phase 4 green and the other results (T063 to T072; configure OFF, every macOS job through `build/p2-gate.sh` at the 512 MB gate, readings in `build/p2-red/swap-readings.txt`)

What was built: `shaderNetwork.{h,cpp}` (`CShaderNetwork`, `SEdge`, `SConnection`, `kTerminal`, the standard-global table `standardGlobals()` P to DPDTIME as the renderer declares them); `CShaderGroup` and the builder's `end()`/`assemble()` in `shaderGroup.{h,cpp}` (the interim refusal and its text removed;
`terminalOf`, `setNetworkRunObserver`); `CShadingContext::runShaderNetwork` and the nesting-safe `LightingGate` in `shading.{h,cpp}`; `closureStep.cpp` asks `emitsClosures` and runs `executeClosures` on `terminalOf(surface)` after running the network; the two hook comments (`shaderParameters.cpp`) and the statement comment
(`rendererContext.cpp`). `kRendererServicesVersion` stays 2.8.0; no `.rslo`/`.slo` format or `op_*` step; `rendererShadingServices.cpp`'s `selectMessageInstance` is a `shaderInstanceOf` `static_cast` that the group's forwarding virtuals serve (read for any cast of a group to a programmable instance: the two in `shading.cpp` act on `ss->currentShaderInstance`, which is a layer or the terminal, never the group): not changed.

Results:
- `ctest -L networks -j4` (`cpujob s034-p4-t3`, `build/p4/green2-run.log`): 150 of 152 on the first full run after the group worked, the 2 left being my test defects (an object name local to its archive; the per-hit batch is not tripled unless a terminal takes derivatives), fixed; final run with the architecture label (`s034-p4-fin`, `build/p4/final-run.log`): **199 of 199** (152 `networks`, 47 `architecture`).
- The regression set of T069 plus `networks` and `architecture` (`s034-p4-reg`, `build/p4/reg-run.log`): `shading_system|shading_parity|shading_contract|closures|bxdf|closuremode|link|cellshading|volume|arealight|light_globals|texture_only|state|smallscale|networks|architecture`: **1557 of 1557** passed.
- T070, the early byte-identity signal (`cpujob s034-p4-oracle python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --check start-034 --case A --scenes specs/034-pattern-bxdf-networks/oracle/start-scenes.txt --sample 120 --jobs 2`, `build/p4/oracle-run.log`): **120 renders, 0 differing**. The oracle's corpus is the start list, not the directory, so the generated `network-*` scenes are not in the claim.
- T072, `-L architecture`: 47 of 47; no allowlist line and no `metrics-baseline.txt` line touched; the new `shaderNetwork.{h,cpp}` are classified by their directory.
- The `nw_*` probes (`NetworkProbe_<probe>_<hider>`, 15, tolerance an absolute 2e-3 per channel, written in `probe_check.cpp`) and the 28 `NetworkShutterSpace_*` tests pass; the measured worst deviations (`ctest -V`, all three hiders): chain2 1.6e-6, chain3, fanout and twooutput 3.2e-6, broadcast 0, against the tolerance 2e-3 (three orders of margin; never widened).

Expectation changes (each mandated by the removal of the interim refusal, T064; no threshold widened, no test disabled): `Network_Refusal_Resolve_Interim` pinned the interim `CODE_INCAPABLE` for the four statements that bind now; it asserts that each binds a group (a Surface float and colour, a Displacement, a Pattern node) with no diagnostic,
and keeps the Bxdf case (refused until T075). `Network_Refusal_Resolve_Handle`'s last case (a self-reference that resolves to the earlier node) asserted the interim refusal; it asserts the new node is a group over the earlier one. `Network_Keys_RefusedTakesNone` lost its case "valid but interim" (a valid statement is not a refusal; `Network_Identity_OneKeyPerNode`
covers its key). `ShadingSystem_GroupOneLayer` is unchanged (its Phase 3 form already expected the O-6 behaviour).

Findings of this phase:
- **F8 (premise of T057, corrected, like the two of Phase 3).** `Network_Scope_SurfaceInObjectBlock` as written (a Surface with references inside `ObjectBegin` resolves its references) cannot be: the parser refuses every Surface inside an object definition, "Bad scope for RiSurface" (`checkAttribute` in `ri.cpp`, RISpec 3.2 section 5.10), with or without references. The test pins that refusal for a Surface with references and for a Pattern;
  `Network_Scope_InstanceAndArchiveKeepGroup` covers the group an object holds (bound before `ObjectBegin`, kept after the node's scope ended, released with the session). Amended in tasks.md T057 with the dated note.
- **F9 (a pre-existing JIT quirk found by `Network_Isolation_EveryGlobal`, handled in the scratch copy, not fixed).** The renderer declares `ncomps` (and `dtime`) as `global uniform float`, but the compiler lets a shader read `ncomps` as a varying one (`SLC_FLOAT`, no `SLC_UNIFORM`), and a `.slo` module then reads one value per point from a four-byte buffer: the reads past it return whatever follows
  the allocation (zero in the real batch by luck, other bytes in a fresh scratch copy: 384 pixels differed by 1.8e-6 in the `.slo` pair only, `.rslo` equal). The scratch copy of a global is therefore sized for `numVertices` points whatever the container and zero-filled past the declared data, which is deterministic and equals what the plain batch reads. The out-of-bounds read of a plain `.slo` shader is
  the older defect, filed by the maintainer as **GitHub #296** (2026-12-05).
- **F10.** `Network_Isolation_GlobalList` and `Network_PrimvarsBindTerminal_Live` passed on the starting code (a static guard of the shader text and the control of the primitive-variable probes): reported with the red evidence, neither is a defect.
- T071, Linux (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034`, sync 6353 files verified, remote `cpujob -j2`; `free -m` before the test job in `build/p4-lx-free.txt` on the host: 2.2 GB free, 3.2 GB available): build **exit 0, no warning** (`build/p4-lx-build.log`); `ctest -L 'networks|architecture' -j2` **199 of 199** (`build/p4-lx-run.log`).

## 15. Phase 5 evidence

### Phase 5 red evidence on the starting code (T079; configure `-DOPENRENDER_034_RED_TESTS=ON`, `cpujob s034-p5-cfg`, jobs through `build/p2-gate.sh` at the 512 MB gate; logs in `build/p4/p5-*`)

Built alone (`build/p4/p5-red-build.sh`, `s034-p5-red-b`):

| Executable | Result | First error |
|---|---|---|
| `test_bxdf_layout` (`Bxdf_Layout`, T074) | does not compile | `bxdf_layout_c17.c:10:16: error: static assertion failed ... OR_ABI_VERSION(1, 1, 0)` and `:14:16 ... sizeof(struct OrBxdfTable) == 72` |
| `test_bxdf_trees` (7 tests) | does not compile | `test_bxdf_trees.cpp:169:47: error: no member named 'network' in 'openrender::shading::CBxdfInstance'` |
| `test_bxdf_refusals` (2 tests) | does not compile | `test_bxdf_refusals.cpp:45:49: error: no member named 'buildPoint' in 'OrBxdfTable'` |
| `test_bxdf_clamp` (3), `test_bxdf_ir026` (3), `test_bxdf_registry` | compile | their red evidence is a failing run, below |

`ctest -R 'NetworkBxdf_ClampOncePerFrame|NetworkBxdf_IorExclusiveMin|NetworkBxdf_NoConsumerIR026Identity|NetworkBxdf_ModesNotGated|Network_UsedParameters_BxdfConsumerOnly|Bxdf_Registry' -j4` (`build/p4/p5-red-run.log`): **10 tests, 6 failed, 4 passed**, each failure the interim refusal of a Bxdf with a reference
(`errors() == 0` fails, no point is ever delivered, no clamp warning): `NetworkBxdf_ClampOncePerFrame` (`test_bxdf_clamp.cpp:27: CHECK failed: r.errors() == 0 && r.points.size() > 100`), `NetworkBxdf_ClampOncePerFrame_Ior` (`:62`), `NetworkBxdf_IorExclusiveMin` (`:80`),
`Network_UsedParameters_BxdfConsumerOnly` (`test_bxdf_ir026.cpp:74: CHECK failed: diags().empty()`), `NetworkBxdf_ModesNotGated` (`:52`), `NetworkBxdf_NoConsumerIR026Identity` (`:40`): **approved: as predicted.**
The 4 that passed are the `Bxdf_Registry_*` tests, with the T074 third expectation change applied (`p4_newer_minor` at 1.2.0): a table of a newer MINOR than the 1.0.0 host loads with a warning, so the changed case is green on the starting code as well as after it, as the task says its other assertions are unchanged.
The 8 tests of `test_bxdf_trees` and `test_bxdf_refusals` are red by build failure (their programs name the new members).

### Phase 5 green and the other results (T080 to T088; configure OFF, every macOS job through `build/p2-gate.sh` at the 512 MB gate)

What was built: `bxdfAbi.h` 1.1.0 (`connectable` and `buildPoint` after `build`, the history row, `offsetof(OrBxdfTable, buildPoint) + sizeof(buildPoint)` is the guard); the four built-ins set both (`connectable` 1 for every float and colour, 2 for `dielectric`'s `ior`; each `buildPoint` assembles the same private data
from `values` on the stack and calls the same `*Build` function, so equal values give bit-identical trees); the registry's size rule is now `offsetof(build) + sizeof(build)` (a 1.0.0 table, which ends after `build`, still registers: before it demanded `sizeof(OrBxdfTable)`, which would have refused every 1.0.0
table the moment the struct grew); `CBxdfInstance` gains `network`, `connections` (`SBxdfConnection`), `numbers`, `strings`, `stringPointers`, `values` (filled only for a statement with references); `buildBxdfNetwork` (in `shaderGroup.{h,cpp}`: rows 6 to 12 against the table, `CODE_INCAPABLE` for a table that cannot take a connection or an
integer or string parameter, the colour and point-like pair accepted with one warning, the network assembled with no terminal, the nodes' closure shared with the builder's `assemble()`); `RiBxdfV` splits, reads the literals of the split, resolves, creates, and keeps owned copies of the statement's values; `runBxdfStep` runs the network once per batch, then per
point merges the statement's values with the nodes' (clamped per channel, `ior` too, exclusive minimum to `nextafterf(min, +inf)`, one `CODE_RANGE` warning per (Bxdf, parameter) per frame through `ClosureFrame::firstInFrame(warnKey)`) and calls `buildPoint`; a Bxdf with no connection calls `build` exactly as before;
`usedShaderParameters()` ORs the network's bits only with a consumer installed. `kRendererServicesVersion` stays 2.8.0; no `.rslo`/`.slo` format or `op_*` step; `planSurfaceStep` is unchanged.

Results:
- `ctest -L 'networks|bxdf|closures|closuremode' -j4` (`s034-p5-t3`, `build/p4/p5-green2.log`): **293 of 293** (the 293 include `Bxdf_Layout`, `Bxdf_Registry_*` and `Closure_DocPaths`). Before it, one green run failed 3 on my tests (below).
- T087, the regression set `-L 'networks|bxdf|closures|closuremode|shading_system|shading_parity|state|link|architecture|smallscale'` after the final formatting build (`s034-p5-final`, `build/p4/p5-final-run.log`): **1166 of 1166**; the key tests by name (`LightKey_NoLeakAcrossFailedLight`, `Bxdf_NoKey`, `Bxdf_Refusals` and kin) are inside it and pass.
- T087, the sampled oracle again (`--check start-034 --case A --sample 120 --jobs 2`, `build/p4/p5-oracle-run.log`): **120 renders, 0 differing**.
- T088, `-L architecture`: 47 of 47 (inside the 1166 above); no allowlist line and no `metrics-baseline.txt` line touched.

The three expectation changes of T074 (approval basis: spec.md FR-014 and contracts/bxdf-1.1.md, plan decision R11 with O-2, approved 2026-12-03; no test disabled, no threshold moved):
1. `Bxdf_Layout` (`tests/closures/test_bxdf_layout.cpp`): `sizeof(OrBxdfTable) == 56` became `72`, and the new offsets `connectable == 56`, `buildPoint == 64`, with the assertion that the two end the table; `OR_BXDF_ABI_VERSION == OR_ABI_VERSION(1, 0, 0)` became `(1, 1, 0)`; the `OrBxdfParam` (48 bytes, offsets 12, 32, 40) and `OrBxdfPoint` (108 bytes, offsets 84, 96) assertions are untouched.
2. `Bxdf_Layout_C17` (`tests/closures/bxdf_layout_c17.c`): the same three changes in strict C17, two new reporting functions (`bx_c17_offsetof_table_connectable`, `..._buildPoint`) that the C++ side compares.
3. `Bxdf_Registry_Registration` (`tests/closures/test_bxdf_registry.cpp`): `p4_newer_minor` is `OR_ABI_VERSION(1, 2, 0)` (the host is 1.1.0); its assertions are otherwise unchanged. It passes on the starting tree too (the host was 1.0.0 there), so it is not red evidence.
Beyond the three, one more Phase 3 expectation changed, as T083 deletes the interim refusal it pinned: `Network_Refusal_Resolve_Interim`'s last case (`Bxdf "diffuse" "reference float x" ["a:f"]`, a statement that is also a valid connection of nothing: `x` is no parameter of `diffuse`) now has the valid form `"reference float Kd"` and asserts that a network is bound with no diagnostic.

Findings and test-authoring notes of this phase:
- **F11 (T085).** The Hugo page `docs/site/content/manual/reference/closures.md` has no version row (it states no Bxdf interface version at all); `Closure_DocPaths` reads only `DEVNOTES_DETAILS/CLOSURES.md` for it, so the phase edits that one line (1.0.0 to 1.1.0 and its meaning). The page's other prose waits for Phase 7.
- A closed form of 0 gives a tree with no lobe: `closureFlatten` drops a zero weight, so at u = 0 (where `s = 0`) a Bxdf whose `Kd`, `Ks` and the like are `s` has an empty lobe list; `NetworkBxdf_PerPointTrees_*` accepts that and nothing else at those 72 points.
- Two of my first versions were wrong, not the code: the per-point test expected a lobe where the weight is 0 (above), and `Network_Refusal_Resolve_Interim` named a parameter `x` that `diffuse` does not have (the new row 8 check refuses it, correctly).
- `NetworkBxdf_FormatsHashEqual` (`.rslo`, `.slo`, a mix, 1, 2 and 4 threads on reyes and on per-hit raytrace): the trees are bit for bit equal.
- Last macOS run after the final include fix (`s034-p5-t4`, `build/p4/p5-green3.log`): `-L 'networks|bxdf|closures|closuremode|architecture'` **340 of 340** (the 1166 of the broader set above ran before the one-line include change, which touches two test files only).
- Linux (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034`, sync 6358 files verified, remote `cpujob -j2`): the first build failed on a missing `#include <functional>` in `bxdf_net_support.h` and `test_bxdf_trees.cpp` (clang had it transitively, GCC does not: fixed in the source, gotcha 4a's class); after the fix the build is **exit 0, no warning** and `-L 'networks|bxdf|closures|closuremode|architecture' -j2` is **340 of 340**.
  (One sync and one remote job were lost to a transient `Can't assign requested address` on the ssh connection and re-run; nothing was run on a stale tree: the second run printed `grep -c 'include <functional>'` = 1 on the host before building.)

## 16. Phase 6 evidence (parity, sweep, byte identity, Linux; every macOS job through `build/p2-gate.sh` at the 512 MB gate, every Linux job through the host's `cpujob -j2`, one chain at a time, only `openrender-034` touched)

**T090 and T091, the registrations.** `tests/visual/network-scenes.cmake` (included after `small-scale-scenes.cmake`) registers six `Parity_network-<scene>` tests (chain3, twooutput, deriv; each reyes against raytrace and zbuffer against raytrace), no threshold passed (the default 20),
the environment with `tests/networks/shaders`'s build directory in front of the shader path. `tests/visual/determinism-scenes.cmake` gets `# BEGIN spec 034` ... `# END spec 034` after spec 059's block: 33 `add_determinism_sweep` entries (the five families on each hider in `.rslo` and `.slo` = 30, and `network-mixed-*` = 3, each `FLOAT`) and the environment filter.
**Deviation from T090 (a test-authoring defect of the task, not an image result): the parity scenes are new 8-bit scenes.** The first run of the six parity tests on the float probe scenes failed all six with `TIFFReadRGBAImageOriented failed: network-<...>.tif`: `test_hider_parity` reads 8-bit RGBA, and the probe scenes write a float display so that chain3's `2s` above 1 is
not clamped. They were not an image disagreement. `gen_scenes.py` now also writes `examples/rib/tests/network-parity-{chain3,twooutput,deriv}-{reyes,zbuffer,raytrace}.rib`, the same bodies with `Quantize "rgba" 255 0 255 0` (8-bit, no dither), the deriv scene with `Exposure 20 1` (Du of a connected value is about 0.03; its Deriv term saturates
above s of about 0.025, so the deriv pair is a weaker check than the chain3 one; the probe `NetworkProbe_deriv_*` bit for bit equality is the strong one); the sweep keeps the float scenes. After that: **6 of 6 `Parity_network-*` pass, `MaxBlockAvgDiff` 0.00 on all six against threshold 20.**

**T092.** `ctest -N -R 'Parity_network-|DeterminismSweep_network-'`: **6 parity + 33 sweep = 39**; the default `determinism` label stays **169** (none of the 33 carries it) and `-L '^determinism-sweep$'` lists **948** (915 + 33).
**T093.** `Parity_network-` 6 of 6 (above); `DeterminismSweep_network-` **33 of 33**, 2.7 s wall at `-j2` (`build/p4/p6-sweepnew.log`).
**T094, the byte oracle on the finished tree (macOS), `s034-oracle-chk`:** `oracle.py --check start-034 --case A --scenes specs/034-pattern-bxdf-networks/oracle/start-scenes.txt --jobs 2`: **1038 renders (1038 scenes), 0 differing** (`build/oracle-chk.log`); the count equals the record's (1038, 1024 `exit 0` and 14 `exit 255`, section 12).
Mutation check: a copy of the macOS record with one hex digit of `basictrace.tif`'s hash changed (`mut-034`, deleted after) and a one-scene list: `oracle.py --check mut-034 --case A --scenes <that scene>` reported `DIFF examples/rib/basictrace.rib [case A] basictrace.tif: differs`, `checked 1 renders (1 scenes) against mut-034: 1 differing`, exit 1 (`build/p6/mutation.log`): the tool does see a byte that moved.
**T095, macOS.** The shader and key identity set (`ShaderCompilerImmutability|Shaders_BytesUnchanged|Compiler_Bytes137|Compiler_Detection|Compiler_MetadataEqualsReader|ShaderMetadata_Shipped|Sloinfo_Output137|LightKey_|Bxdf_NoKey|Network_NoReferenceIsPlainInstance`): **10 of 10**. The everyday set (`-LE 'determinism-sweep|gi_determinism_long' -j4`, `build/p6-everyday.log`): **2646 of 2646, the failing set empty** (T005's, the re-baselined one of section 12, is empty on macOS); nothing re-captured.
**T096, macOS.** The full sweep (`-L '^determinism-sweep$' -j2`, `build/p6-sweep.log`): **948 of 948 passed** (712 s), the failing set empty (T006's is empty), the 33 new green.
**T097.** `specs/034-pattern-bxdf-networks/perf.md`: the `Visual_*` set 229.3 s to 195.7 s (0.85 of the baseline), no test more than 10 percent and 1 s slower; the lazy observer counts; the 33 sweep entries 2.7 s.
**T098, the audit.** `git diff e1d623b0 -- tests src/libshader/tests` (the re-baselined base; 13f58c75's diff adds master's own #285 changes): outside the new `tests/networks` the only changed expectations are `ShadingSystem_GroupOneLayer` (FR-010, O-6, `tests/shading_system/test_group_one_layer.cpp`), `Bxdf_Layout` and `Bxdf_Layout_C17` (FR-014, `tests/closures/test_bxdf_layout.cpp`, `bxdf_layout_c17.c`) and the newer-minor case of `Bxdf_Registry` (1.1.0 to 1.2.0, `test_bxdf_registry.cpp`, T074);
the other changed files are additions (`tests/CMakeLists.txt` adds `networks`, `tests/visual/CMakeLists.txt` one `include`, `determinism-scenes.cmake` the 33 entries, `network-scenes.cmake`, the Python and Lua `Pattern` helper tests). A search of the diff for `DISABLED`, `WILL_FAIL`, `SKIP_RETURN_CODE` and a changed `threshold` finds none (the two `VISUAL_THRESHOLD` mentions are in the new file's comment and the default passed on); no reference, `tests/architecture/{allowlist,metrics-baseline}.txt`, `shaders/` or `src/libshader/tests/reference` file is in the diff.
The `tests/networks` expectations that changed inside this spec (all dated notes in tasks.md and above): `Network_Refusal_Resolve_Interim`, `_Handle`, `Network_Keys_RefusedTakesNone` (the interim refusal removed, T064 and T083), `Network_Scope_SurfaceInObjectBlock` (F8).
**T102.** `-L architecture` on macOS: **47 of 47** (`s034-arch6`); no allowlist line added or removed.

**Linux (T099 to T101; Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034`, `sync_linux.sh` 6360-odd files verified; `free -m` before each job in `build/p6-lx-free.txt` on the host).**
- Build (`s034-p6-lx-build`): **exit 0, no warning** (`build/p6/linux-build.log`).
- `-L 'networks|bxdf|closures|closuremode|architecture' -j2`: **340 of 340**; `DeterminismSweep_network-|Parity_network-` (the 33 and the 6): **39 of 39**.
- The everyday run (`-LE 'determinism-sweep|gi_determinism_long'`, six `-I` ranges of 450 at `-j2`, **2648 results**): **one failure, `TextureTile_RenderByteIdentical` (GitHub #45, known)**; `Visual_sphere-texture3d-bake3d-reyes` (#122) did not recur. Every other test passed, `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` among them, so no `shaders.sha256` line moved.
- The full sweep (`-L '^determinism-sweep$' -j2`, `build/p6/linux-sweep.log`): **948 of 948 passed**, the 33 new green.
- The byte oracle (`oracle.py --check start-034 --case A --scenes specs/034-pattern-bxdf-networks/oracle/start-scenes-linux.txt --jobs 2`, `build/p6/linux-oracle.log`): **1038 renders (1038 scenes), 0 differing** against `start-034-linux.json`.
(Two script mistakes of mine, no effect on results: the first Linux driver passed its ctest commands to ssh unquoted, so the `-L 'a|b'` runs exited 127 without running; they were re-run with the command quoted as one string.)

## 17. Phase 7 evidence (documentation and registry)

**T103, red first.** `tests/networks/check_doc_paths.cmake` and `Network_DocPaths` (label `networks;docs`, a `cmake -P` script over the maintained pages: no git, no build tree). Before the documents existed the script failed with nine lines
(`RIB_GUIDE.md does not name Pattern`, no connection string, no `## `Pattern`` section, `BINDINGS_GUIDE.md` without `Pattern`, `patterns.md` missing, `_index.md` without the link, `CLOSURES.md` without `connectable`, `buildPoint` and the connected-parameters section): approved: as predicted.
**T104 to T106, T109, the documents.** `DEVNOTES_DETAILS/RIB_GUIDE.md` (a `## `Pattern` and `reference` parameters (spec 034)` section), `BINDINGS_GUIDE.md` (the helpers), `CLOSURES.md` (`## Connected Bxdf parameters (spec 034)`: the 1.1.0 members, the clamp and the per-frame warning,
`ColorSamples` for literals only, the IR-026 no-consumer rule), `docs/site/content/manual/reference/patterns.md` (new; F11's site page belongs here) linked from `_index.md` and the 1.1.0 section of `reference/closures.md`, the `DEVNOTES.md` status row (the open items, named with no spec number: messages across layers,
the RSL 2.0 pattern type, `reference bxdf` and struct connections) and `NEWS.md` "Unreleased" (one entry, no closing keyword). Written from the spec, no Pixar text copied; the site names RenderMan's RIS only as the source of the spellings.
**T107, the registry and the old notes.** `DOMAIN_BOUNDARIES.md` DB-018 is **narrowed by spec 034 (2026-12-05)** (the shader-group part done; the Tracking line says "narrowed"); its two remaining mentions of "spec 034" for `getmessage`/`setmessage` across layers read "a later spec"; DB-018 has no allowlist line, so none is deleted; no entry became Resolved.
"Closed by spec 034" lines: `specs/025-graphics-state-handles/contracts/shader-parameter-hooks.md`, `.../attribute-scope.md`, `specs/033-shading-system-backends/contracts/shader-group.md`, and the opening comment of `src/libshader/shading/shaderGroup.h`
(`patternTable.h` already said it, T047).
**T108, the CLAUDE.md edits.** Authorization: the maintainer pre-authorized the CLAUDE.md edits that tasks.md plans for round-4 implement (relayed by the coordinator at the start of Phase 7); applied to **this worktree's `CLAUDE.md` only, never the main checkout's**. The diff is kept in
`specs/034-pattern-bxdf-networks/tools/proposed/CLAUDE.md.diff` (8 hunks). For the coordinator to relay to the other sessions (specs 058 and 060 rebase their `CLAUDE.md` text over it):
> Spec 034's CLAUDE.md edit (worktree only): gotchas 24 (the pattern table holds `ShaderGroupRef` nodes, `patternNodeOf()` is the checked cast), 40 (the builder's bodies: `connect()` stages, a second `shader()`/`node()` is `CODE_BUG`, `node()` for `Pattern`, checks before any key, `terminalOf()`) and 41 (a binding with no reference is still the plain
> instance; with references a `CShaderGroup` facade) are extended; a **new gotcha 52** (networks: `parseReference()`, scope, the checks, the private copy of the globals and the nesting-safe `LightingGate`, `runShaderNetwork`, the Bxdf 1.1.0 per-point values, the inherited pre-world key sharing) comes before "Active Technologies".
> Also: the repository-layout line of `src/libshader/shading/`, the Closure model paragraph and gotcha 49 (Bxdf interface 1.1.0), the Testing block (`-L networks`; the sweep count 915 to 948), and the 034 entries of Active Technologies and Recent Changes. A session that adds a gotcha 52 of its own renumbers.
**T110.** `ctest -R 'Network_DocPaths|Closure_DocPaths|PluginAbi_DocPaths|AreaLight_DocPaths|Compiler_DocPaths|Cell_DocPaths'` (`s034-doc`): **6 of 6** (macOS, after the documents and CLAUDE.md); `-L architecture` **47 of 47**; `-L 'networks|bxdf|closures'` **293 of 293** (`Network_DocPaths` included).
**T111, the quickstart.** Sections 1 to 5 followed once: the build; the `networks`, `bxdf|closures` and `architecture` labels (above); the chain3 render by hand through `cpujob` with the render environment (`network-chain3-raytrace.rib` and its `-slo` twin exit 0; for the byte comparison the `reyes` scenes: `network-chain3-reyes`, `-reyes-slo` and `network-mixed-reyes` are
**byte-identical** (`cmake -E compare_files`), the red channel `2s` is `NetworkProbe_chain3_*`'s closed-form check); the six refusals each print **one** diagnostic and exit 255 (`build/p7/q/quick.log`: no node `zz`; the unknown output `g` lists `f`; varying into uniform; float into colour; `Bad scope for "RiPattern"` in `ObjectBegin`; the empty handle); the ribOut round trip and the Python/Lua helpers (`Pattern_RibOutRoundTrip`,
`Pattern_Bindings_*`) and the sweep and parity commands ran in Phase 6. Corrected in `quickstart.md`: the section 3 scene's patch is the generated scene's (`[0 0 2  1 0 2  0 1 2  1 1 2]`), the expectation names the tests that check the red channel and the byte comparison, and the `ObjectBegin` refusal's actual message.
**T112, the closing audit.** (a) The lines this spec added since the re-baselined base (`git diff --cached e1d623b0 -U0`) contain **no closing keyword next to an issue number** (a search for fix/close/resolve and their forms followed by `#NN`) and **no merge-commit hash** of this spec's merge; two mentions of a past merge of master into the branch (`d9ea6d82`) in this file were reworded to "master merged into this branch"; the base hashes `13f58c75` and `e1d623b0` are master's own commits, comparison bases, not merge hashes; no task has a post-merge step. (b) Unchanged, checked against the base: `kRendererServicesVersion` 2.8.0 (`rendererServices.h` not in the diff), closure ABI 1.0.0 (`closureAbi.h` not in the diff), `.rslo` 2.0 and `.slo` 2.1 (`src/libshader/compiler`, `src/libshader/tests/reference` and `shaders/` not in the diff), the 137 shaders' bytes
(`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137` green on macOS and on Linux in Phase 6); Bxdf interface **1.1.0**.

| SC | Closed by | Result |
|---|---|---|
| SC-001 | T094, T101, T095, T096, T100 | the byte oracle: 1038 scenes, 0 differing, macOS and Linux; the everyday set, the 948-entry sweep and the 137-shader checks equal the baselines; no reference re-captured, no threshold widened |
| SC-002 | `NetworkProbe_*` (25), `Network_Formats_*` (6), `NetworkBxdf_PerPointTrees_*` | the pixels equal the hand-computed values (worst deviation 3.2e-6); `.rslo`, `.slo` and mixed are identical |
| SC-003 | `Network_ThreadIdentity_*`, the 33 `DeterminismSweep_network-*` entries, `Parity_network-*` | byte-identical at 1 and 4 threads and across the sweep's configurations; the six parity pairs agree (block difference 0.00 at the default threshold 20) |
| SC-004 | `Network_Refusal_*`, `Network_Keys_*` | every refusal diagnosed, the binding unchanged, the key sequence unchanged |
| SC-005 | `Pattern_RibOutRoundTrip`, `Pattern_Bindings_*`, `Pattern_Bindings_SameText` | the round trip and the helpers' text |
| SC-006 | `NetworkBxdf_PerPointTrees_{rslo,slo}`, `NetworkBxdf_FormatsHashEqual` | the trees hold the closed forms and are hash-identical across formats, mixes and 1, 2 and 4 threads |
| SC-007 | `perf.md` (T097), `Network_Lazy_*` | the `Visual_*` set 0.85 of the baseline, no test over the rule; an unread node runs 0 times |
| SC-008 | T072, T088, T102, T107 | `-L architecture` 47 of 47 with no allowlist or metrics line touched; DB-018 narrowed in this spec |

**Findings (for the maintainer; none is filed by an agent).**
- **GitHub #296** (the `ncomps` uniform global read past its four-byte buffer by a `.slo` shader), found by `Network_Isolation_EveryGlobal` in Phase 4, filed by the maintainer; the network run works around it for its own scratch copies (sized for the batch, zero past the declared data).
- **JIT defects: none new.** The probe networks and the Bxdf trees are bit-identical between `.rslo`, `.slo` and mixed; no tolerance was added.
- **Inherited key sharing** (a pre-world instance and the world's default surface share an instance key with no `FrameBegin`): draft in `specs/034-pattern-bxdf-networks/tools/proposed/issue-preworld-instance-key.md` for the maintainer to file (searches: no duplicate).
- **Issue #40** asks for `getmessage`/`setmessage` across layers ("may trail") and for DB-018 to be resolved. This spec only **narrows** DB-018 (Clarifications Q3: those messages are a later spec). Whether #40 closes at the merge or stays open for that later spec is the maintainer's call when the merge message is written; no task closes it or files a replacement.
- **Converge notes.** `tasks.md` amendments of this implement run (dated notes in the file): the F7 refresh, T057's object-block premise, T090's 8-bit parity scenes, T085's missing version row; the parity deriv scene saturates its Deriv term (a weaker check than the probe's bit-for-bit pair).

## 18. Phase 8 evidence (convergence: T115, T116)

Every Mac job ran through `build/p2-gate.sh` (the 512 MB swap gate, then `~/.claude/bin/cpujob`; readings in `build/p2-red/swap-readings.txt`); every Linux job through the host's `cpujob -j2` in `openrender-034` only (`sync_linux.sh`: 6374 files synced and verified; `free -m` and `df -h /home` before each job in `build/p8-lx-free.txt` on the host: 5.3 and 5.2 GB free).
CLAUDE.md rules followed: the worktree copy and the main checkout's copy of "Spec-kit agent rules" are identical.

**T115, `Pattern_RibOutRender`** (labels `networks;scene_interface`). `tests/networks/test_pattern_ribout.cpp` gets a `Write <scene.rib> <written.rib>` section (it gives the scene's `Display` the written scene's own stem, parses the scene into `CRibOut`, checks the new `Display` is in the written text);
`tests/networks/ribout_render.cmake` runs it and then `include()`s `render_pair.cmake` with `EXPECT=EQUAL` over (`examples/rib/tests/network-chain3-reyes.rib`, the written scene); `tests/networks/CMakeLists.txt` registers it next to `Pattern_RibOutRoundTrip` (work directory `work/Pattern_RibOutRender`, `NW_ENV`). No production file changed, no threshold, no reference.
The writer's output of the scene (`build/tests/networks/work/Pattern_RibOutRender/network-chain3-reyes-written.rib`) has the same statements: `Pattern "nw_s" "a"`, `Pattern "nw_scale" "b" "uniform float k" [2] "reference float x" ["a:f"]`, `Surface "nw_surface_f" "reference float Kd" ["b:f"]`, the patch and the camera lines.
- **Green on arrival** (`s034-p8-t115`, `build/p8/t115-green.log`): `-R '^Pattern_RibOut'` 3 of 3, `Pattern_RibOutRender` passed (the two images `network-chain3-reyes.a1.tif` and `...-written.b1.tif` are byte-identical, `cmp`).
- **No `-slo` twin (a decision of mine, flagged; superseded: #298 is fixed on master and merged in, and `Pattern_RibOutRender-slo` was added at the master sync of `94ef20f9`, section 20).** The first version also wrote `network-chain3-reyes-slo.rib`; its written text has no `Option "shaderformat" "default" ["slo"]` line: `CRibOut::RiOptionV` writes only the options it knows (`searchpath`, `limits`, ...) and drops the others, so the written `-slo` scene renders as `.rslo` and tests nothing about `.slo`. T115's "if the written scene can name it with no new generator" is not met, so the test has one scene.
- **Mutation (red once, reverted).** A scratch flip inside `sectionWrite`, after the writer: the reference declaration `"reference float Kd" ["b:f" ]` was erased from the written text. Build (`s034-p8-mut-build`) and run (`s034-p8-mut-test`, `build/p8/mut-red.log`):
  `Pattern_RibOutRender ... ***Failed`, `pair 1: network-chain3-reyes.rib | network-chain3-reyes-written.rib: DIFFERENT`, `CMake Error at tests/networks/render_pair.cmake:115 (message): 1 of 1 pairs not EQUAL`, `0% tests passed, 1 tests failed out of 1`.
  The flip was then removed (`grep -c SCRATCH` is 0 in the file; the file equals the copy taken before the flip), rebuilt (`s034-p8-rev-build`) and the three `Pattern_RibOut*` tests passed again (`build/p8/t115-green2.log`).

**T116, the four comments** (comment-only; the files that were clean at HEAD were clang-format clean before and are clean after: `shaderRefs.h`, `riInterface.cpp`, `test_pattern_ribout.cpp`; `shaderGroup.h` is DIRTY in T002's table and was not formatted; `tests/networks/CMakeLists.txt` is not clang-formatted):
`src/libshader/shading/shaderGroup.h` (`shader()`: "then bind() and setParameters(); end() assembles the references into the group", the interim refusal is gone), `src/libshader/shading/shaderRefs.h` (`patternNodeOf()`: "(Phase 4)" removed), `src/ri/parse/riInterface.cpp` (`RiPatternV`: the core overrides it, `CRendererContext::RiPatternV`), `tests/networks/CMakeLists.txt` (the header comment lines 4 to 8 and the empty `if(OPENRENDER_034_RED_TESTS)` block's comment now say the block is empty and stays as the option's anchor). No other source line changed.

**macOS gate.** Rebuild (`s034-p8-build`, `build/p8/build.log`): exit 0, the only warnings are the pre-existing linker `ignoring duplicate libraries` lines; a second full build after the CMake edit (`s034-p8-build2`): exit 0.
- `-L 'networks|architecture' -j4` (`s034-p8-t1`, `build/p8/mac-t1.log`): **216 of 216** (169 `networks`, 47 `architecture`; the networks count was 168 before this test).
- `-L shading_parity -j4` (`s034-p8-t2`, `build/p8/mac-t2.log`): **854 of 854**.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034`, `-j2`): build (`s034-p8-lx-build`): exit 0, 0 warnings (`build/p8/linux-build.log`); `-L networks -j2` (`s034-p8-lx-t1`, `build/p8/linux-t1.log`): **169 of 169**, `Pattern_RibOutRender` passed (0.06 s). The known #45 `TextureTile_RenderByteIdentical` is outside `-L networks` and was not run.

**Finding (filed as GitHub #298):** `CRibOut::RiOptionV` drops an `Option` it has no branch for (observed: `Option "shaderformat" "default" ["slo"]`), so a RIB written by the writer and rendered can differ from the original in the shader format (it reports `Unknown option` and writes nothing; seven option classes the renderer accepts are affected); outside this spec. **Update (section 20): #298 is fixed on master (`7958d706`, merged into this branch at `94ef20f9`) and the `-slo` twin was added.**

## 19. Master sync (7a4e2c9c)

Master `7a4e2c9c` (#297 texture lookups take a `fill`, the probe shader `painted_grey`, the 138-shader count and four re-captured texture-tile references; #282 bilinear intersectors accept 0 <= u, v <= 1, 64 `SharedEdge282_*` tests; the dragon geometry assets) was merged into this branch with `--no-ff --no-commit` and staged; the merge is not committed. The coordinator resolved `NEWS.md` as a date-ordered union and changed gotcha 52's "137-shader checks" to "138-shader checks" in `CLAUDE.md`.
CLAUDE.md rules followed: the "Spec-kit agent rules" section of the worktree copy and of the main checkout's copy are identical. Every Mac job ran through `cpujob` (swap read as its own step first: free 996, 975, 570, 642 and 834 MB, gate 512 MB); logs in `build/sync/`.

**The 137 to 138 check.** The lines this branch added since `e1d623b0` (`git diff e1d623b0 a2a241e3 -U0`, spec documents excluded) were searched for a count of 137. Two hits: the `CLAUDE.md` text of gotcha 52 (the coordinator's change already made it 138) and a comment in `tests/networks/CMakeLists.txt` line 13 ("so the 137-shader checks do not read this directory"). No test asserts either, and no test under `tests/networks` counts shaders (`Network_DocPaths` reads paths, not counts): the comment was **left unchanged** (the rule is to change a count only where a test asserts it). Other 137 mentions are in the spec's own documents (`spec.md`, `plan.md`, `research.md`, `tasks.md`, `contracts/`, this file's earlier sections) and are history, left as written; the identifiers `Compiler_Bytes137` and `Sloinfo_Output137` keep their names (master's own choice).

**macOS** (`cpujob`, -j4, the sweep -j2):

| Run | Result |
|---|---|
| build (`s034-sync-build`) | exit 0; only the pre-existing linker `ignoring duplicate libraries` lines |
| everyday (`s034-sync-everyday`, one run, `CPUJOB_TIMEOUT=7200`) | **2713 of 2713** passed (298 s), one Skipped by design (`LibShader_Format_rslo_lower_minor`) |
| determinism sweep (`s034-sync-sweep`, -j2) | **948 of 948** passed (650 s) |
| `-L networks` (`s034-sync-networks`) | **169 of 169** |
| byte oracle (`s034-sync-oracle`: `oracle.py --check start-034 --case A --scenes oracle/start-scenes.txt --jobs 2`, `build/sync/oracle-chk.log`) | 1038 renders, **13 differing, not 0** (below) |

**The oracle's 13 scenes.** The record `start-034-macos.json` is the tree of `e1d623b0` (taken before this spec had code); it was not re-taken on `7a4e2c9c`, because no build of master `7a4e2c9c` exists on this machine (the main checkout's build predates it) and the build of a second tree was not asked for. The 13 scenes that differ are `subdiv-hierarchical-override-photon` and the twelve `volume-csg-fragment{,-none}-{raytrace,reyes,zbuffer}{,-slo}`. They are exactly the scenes that master's own commit for #282 (`97137064`) lists as the ones its change moves ("volume-csg-fragment and volume-csg-fragment-none (three hiders, .rslo and .slo) and subdiv-hierarchical-override-photon"); the same 13 scenes were byte-identical to the record at `a2a241e3`, the branch before the merge (section 17's T094: 1038, 0 differing). The other 1025 scenes are byte-identical. That the 13 are #282's and not this spec's is therefore inferred (same set, identical before the merge), not measured against a master baseline.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034` only, remote `cpujob -j2`; `sync_linux.sh`: 6382 files synced and verified; `df -h /home` 6.2 GB free before and after every job, `build/sync-lx-free.txt` on the host). The first two attempts to drive the jobs over one long ssh connection were cut by the network (`Read from remote host ... Operation timed out`) while the job waited in the host's queue behind other specs; the chain then ran detached on the host (`build/sync-remote-chain.sh`, the same commands), logs `build/sync/lx-*.log` on the host.

| Run | Result |
|---|---|
| build | exit 0, 0 warnings |
| everyday (`s034-sync-lx-every`, -j2) | **2714 tests, 1 failure**: `TextureTile_RenderByteIdentical` (the known GitHub #45); 2713 passed |
| determinism sweep (-j2) | **948 of 948** passed (1605 s) |
| byte oracle (`start-034-linux.json`, `oracle/start-scenes-linux.txt`) | 1038 renders, **23 differing**: the 13 of macOS plus ten `subdiv-*` raytrace and photon scenes (`subdiv-facevarying-seam-{photon,raytrace}`, `subdiv-hierarchical-override-invalid-raytrace`, `subdiv-hierarchical-tag-override-precedence-raytrace`, `subdiv-new-tags-{badvalue-raytrace,photon,raytrace,with-hole-raytrace}`, `subdiv-tag-facevaryinginterpolateboundary-raytrace`, `subdiv-tag-facevaryingpropagatecorners-raytrace`) |

The ten extra Linux scenes are all raytrace or photon renders of subdivision surfaces, whose quads go through the quad tessellation intersector that #282 changed (its message names subdivision among the users of that solve); as on macOS the set is inferred, not measured, and no Linux baseline of master was taken (only `openrender-034` may be used on the host). `-L networks` on Linux is inside the everyday run (no failure). #122 did not recur, so no re-run was needed.
No threshold was widened, no test disabled, no reference changed, nothing committed; `MERGE_HEAD` untouched.

## 20. Master sync (94ef20f9) and the `-slo` twin of `Pattern_RibOutRender`

Master `94ef20f9` (#298, `7958d706`: `CRibOut::RiOptionV` writes `shaderformat`, `imageio`, `texturecache`, `shutter`, `user`, `blobby` and `pixelfilter` and ten more tokens, the new test `RibOut_OptionClasses`; #257, `04fe49e9`: `gather()` with a sample count of 0 or less runs no pass, the new scenes and probe `tests/visual/gatherzero-scenes.cmake`, `gatherzero257_probe.sl`) was merged into this branch with `--no-ff --no-commit` and staged (no conflicts; `NEWS.md` is in date order); the merge is not committed and `MERGE_HEAD` is untouched.
CLAUDE.md rules followed: the "Spec-kit agent rules" section of the worktree copy and of the main checkout's copy are identical (followed the worktree copy, the more recently changed). `CPUJOB_TIMEOUT` was never set (the default 2700 s). Every Mac job ran after a swap reading of its own (`build/sync2/swap.txt`, `build/p2-red/swap-readings.txt`: free 856 to 1257 MB, gate 512 MB); logs in `build/sync2/` (macOS) and `build/sync2/lx-*.log` on the host.

**Review of the auto-merged `src/ri/output/ribOut.cpp`.** Both sides are present and do not overlap. 034's own changes (the base `7a4e2c9c` to the branch: `RiPatternV`, declared in `ribOut.h` and written at the call's position; the `parseReference` branch of both `writePL` forms that writes a reference value as one string `"handle:output"`) are intact; master's `RiOptionV` changes are present (the `RI_GEOMETRY`, `RI_NUMTHREADS`, `RI_THREADSTRIDE`, `RI_GEOCACHEMEMORY`, `RI_OTHRESHOLD`, `RI_ZTHRESHOLD`, `RI_RADIANCECACHE`, `RI_SAMPLESPECTRUM`, `RI_SAMPLEMOTION` and `RI_FILTER` branches inside existing classes, and the new `shaderformat`, `imageio`, `texturecache`, `pixelfilter`, `shutter`, `blobby` and `user` classes). The two sets touch different functions (`RiOptionV` against `RiPatternV` and `writePL`), `ribOut.h` carries only 034's line (master did not change it), and the file builds with no warning on both platforms.

**The `-slo` twin: `Pattern_RibOutRender-slo`** (labels `networks;scene_interface`, registered only with `OPENRENDER_HAVE_LLVM`, as the other `.slo` tests are; work directory `work/Pattern_RibOutRender-slo`).
- `tests/networks/CMakeLists.txt`: the registration of `Pattern_RibOutRender` moved into `nw_ribout_render_test(name scene format)` (same command line, same scene, same label, same environment; no test changed), and the twin is `nw_ribout_render_test(Pattern_RibOutRender-slo .../network-chain3-reyes-slo.rib slo)`. The comment that explained why the twin was dropped now says why it exists.
- `tests/networks/ribout_render.cmake`: an optional `-DREQUIRE_SHADERFORMAT=<format>`. For each scene it reads the original and the written text and fails unless both contain the exact line `Option "shaderformat" "default" ["slo"]`; then the unchanged `render_pair.cmake` (`EXPECT=EQUAL`) renders the original `-slo` scene and the written one and compares the images byte for byte. The two formats render bit-identical images (`NetworkBxdf_FormatsHashEqual`, the `Parity_network-*` pairs), so the image comparison alone cannot tell `.slo` from `.rslo`: the line in the written text is what shows the written scene still asks for `.slo` (it is what #298 broke, section 18), and the byte comparison shows it renders as the original does. The written scene of the twin (`build/tests/networks/work/Pattern_RibOutRender-slo/network-chain3-reyes-slo-written.rib`) holds the line at line 4. No git call, no threshold, no reference, no existing test changed.
- Result: macOS passed (0.08 s in `-L networks`, 0.17 s in the everyday run), Linux passed (0.10 s in the everyday run). `Pattern_RibOutRender` still passes on both.

**macOS** (`cpujob`, -j4, the sweep -j2):

| Run | Result |
|---|---|
| build (`s034-sync2-build`) | exit 0; the only warnings are the pre-existing 6 linker `ignoring duplicate libraries` lines |
| `-L networks` (`s034-sync2-networks`) | **170 of 170** (169 and the twin) |
| `RibOut_OptionClasses` (`s034-sync2-optclasses`) | passed |
| `-L architecture` (`s034-sync2-arch`) | **47 of 47** |
| everyday (`s034-sync2-everyday`, `-LE 'determinism-sweep|gi_determinism_long'`) | **2747 of 2747** passed (474 s), one Skipped by design (`LibShader_Format_rslo_lower_minor`) |
| determinism sweep (`s034-sync2-sweep`, -j2) | **948 of 948** passed (808 s) |

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034` only, remote `cpujob -j2`; the tree was synced with `sync_linux.sh`: 6385 files synced and verified; the chain ran detached on the host, one job after another; `df -h /home` 5.1 GB free before every job, `build/sync2/lx-free.txt` on the host):

| Run | Result |
|---|---|
| build (`s034-sync2-lx-build`) | exit 0, 0 warnings |
| everyday (`s034-sync2-lx-every`, -j2) | **2748 tests, 1 failure**: `TextureTile_RenderByteIdentical` (the known #45); 2747 passed (1026 s); `RibOut_OptionClasses`, `Pattern_RibOutRender` and `Pattern_RibOutRender-slo` passed |
| determinism sweep (`s034-sync2-lx-sweep`, -j2) | **947 of 948** on the first run (1621 s): `DeterminismSweep_sphere-texture3d-bake3d-reyes` failed (the intermittent `bake3d` crash, #122; its `-slo` twin and every neighbour passed); re-run alone (`s034-sync2-lx-rerun`): **failed again** (`Segmentation fault`, `-t:2` configuration of 5, the same intermittent `bake3d` crash); re-run alone a second time with `--repeat until-fail:10` (`s034-sync2-lx-rerun2`): **10 of 10 passed**. So 948 of 948 are green only after that re-run; the crash is attributed to #122 (the intermittent `bake3d` crash named in section 3's known failures) by test name and symptom only, not by a backtrace: no debugger was used, and neither this branch nor master's two fixes (#298, #257) touches texture3d code |

**Byte oracle** (`oracle.py --check start-034 --case A`, the same scene lists as section 19; the new `tests/visual` gatherzero scenes are not on the lists). Against the record `start-034` (the tree of `e1d623b0`): macOS **13 differing**, Linux **23 differing**, exactly the sets of section 19 (#282's scenes; the `DIFF` lines of `build/sync/oracle-chk.log` and `build/sync2/oracle.log` are identical on macOS). Against the after-sync record of section 19 (`build/sync/oracle.ckpt`, the render of every scene's every file on `7a4e2c9c` plus this branch): the new checkpoints (`build/sync2/oracle.ckpt`, macOS and on the host) hold 1038 renders each and **0 scenes differ** on either platform (every output file's SHA-256 and status equal). So neither #298 nor #257 moves a scene of the oracle's lists, which is what the master message says (#257: a scene that gathers with one or more samples is byte-identical).
No threshold was widened, no test disabled, no existing reference changed, nothing committed.

## 21. Master sync (90ea94ed)

Master `90ea94ed` (#299, f6013daa) merged into the branch with `--no-ff --no-commit`, staged, not committed at the time of this record. Master brought build flags only: `-fno-rtti` on `llvmJit.cpp` and `llvmJitMetadata.cpp` when LLVM reports `LLVM_ENABLE_RTTI` OFF (root `CMakeLists.txt`, `src/libshader/shading/CMakeLists.txt`), the archcheck filter `isStdTypeinfo`, the test `Link_JitRttiMatchesLLVM` (`tests/link`), NEWS and CLAUDE.md gotcha 53; no rendering code. `CLAUDE.md` conflicted: the spec's gotcha 52 and master's gotcha 53 were both appended after gotcha 51; the coordinator kept both, 52 then 53, and staged it. `NEWS.md` and `src/libshader/shading/CMakeLists.txt` auto-merged. A short round agreed with the maintainer: no determinism sweep and no oracle (nothing that renders changed).

**Gotcha 53 check.** Over the spec's diff (`e1d623b0..HEAD`, 170 files under `src` and `tests`): no source the spec added or changed includes an `llvm/` header, names `llvm::`, handles `llvm::Error` or derives from an LLVM class; the only LLVM mentions in added lines are `if(OPENRENDER_HAVE_LLVM)` conditionals, `shading.h`'s are old comments and `bench_load.cpp` has `#ifdef OPENRENDER_HAVE_LLVM` only; `shaderNetwork.{h,cpp}` use no LLVM. Nothing is missing from the `-fno-rtti` list.

**macOS** (Release, all through `cpujob`, swap at least 512 MB free before every job):
- Build `s034-sync3-build`: exit 0, only the 6 existing `ld` duplicate-library notes.
- Everyday (`-LE 'determinism-sweep|gi_determinism_long'`, `-j4`): **2748 of 2748** (422 s), `LibShader_Format_rslo_lower_minor` skipped by design.
- `-L architecture` 47 of 47; `-L link` 11 of 11 (`Link_JitRttiMatchesLLVM` passes); `-L networks` 170 of 170.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-034` only, synced with `tools/sync_linux.sh`: 6386 files verified; `-j2` through the remote `cpujob`):
- Build: exit 0, no warning or error line. LLVM 18 has RTTI, so the flag is empty there.
- Everyday: **2748 of 2749** (1048 s), `LibShader_Format_rslo_lower_minor` skipped; the one failure is `TextureTile_RenderByteIdentical` (#45, known). `Link_JitRttiMatchesLLVM` and the architecture tests pass. No #122 crash. `/home` 4.4 GB free at the end.
