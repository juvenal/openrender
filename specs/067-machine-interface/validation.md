# Validation record: spec 067, a machine interface for orender and sloinfo

Appended to at every checkpoint (commands, counts, red and green sets, mutation results). The version marker's number is written nowhere in
this directory (tasks.md, Conventions). The Linux validation host's address, user name and home path are written nowhere in it either.

## Baseline


(T001 to T008, 2026-12-22, macOS, Apple Silicon.)

- **Baseline commit:** `dde043dd939c0136c83160a142e0a11e52fd8e56` (the approved tasks commit `463bdf02` with master `fe71e4ca`, the merge of #429, merged in). `git status --short` was empty before the phase's first file.
- **Project rules followed:** the `## Spec-kit agent rules` section of CLAUDE.md. Both copies (this worktree's and the main checkout's) carry it and are identical; the worktree copy is the newer by `git log -1 --format=%ct` and was followed.
- **Read before designing:** CLAUDE.md, DEVNOTES.md, `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` ("Architecture check"), `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` ("Version marker") and the lines of `tests/architecture/domain-map.txt` for `src/common/` (Infra), `src/orender/` and `src/sloinfo/` (Consumer), `src/ri/parse/` (SceneInterface) and `src/ri/render/` (Core).
- **Build (T003, T004):** `cmake -B build -S .` (a fresh tree, vcpkg, JIT ON, `OPENRENDER_067_RED_TESTS` OFF) and `cmake --build build --config Release -j4` through cpujob: exit 0, no compiler warning of ours (the log holds only `ld` duplicate-library warnings of the vendored libraries). `git diff --stat dde043dd -- src tests CMake shaders` printed nothing at the time of the build, of the baselines below and of the oracle.
- **Anchors (T005):** every anchor of research R3 to R20 that phase 1 depends on is where tasks.md says: the `exit` sites and the final `return (RiLastError != RIE_NOERROR) ? -1 : 0;` of `src/orender/orender.cpp` (line 919), `CRenderer::commit` (`src/ri/render/rendererDisplay.cpp`), `CStats::printStats` (`src/common/stats.cpp`), `CRendererContext::RiError`, `src/ri/parse/error.cpp`, the `YY_INPUT` of `rib.l`, `sloinfo.cpp`'s usage and returns, `OPENRENDER_VERSION_PRERELEASE_DEFAULT` in the root CMakeLists.txt, and 18 entries in `tests/ci/nightly-only.txt`. `ctest -N`: 5169 tests, of which `-L architecture` 51.
- **Baselines of the existing labels (T006, `cpujob 067-base-tests`, -j4):** all green on the unmodified tree, so there is no failing set to record. `-L architecture` 51 of 51; `-L '^common$'` 32 of 32; `-L '^version$'` 1 of 1; `-L plugin_abi` 74 of 74; `-L registry` 24 of 24; `-L '^closures$'` 161 of 161; `-R 'Sloinfo_|ShaderMetadata_Shipped'` 4 of 4.
- **The byte oracle (T007, T008).** `tools/oracle.py` is the copy of `specs/063-hider-frame-value/tools/oracle.py` (the newest on the tree), adapted: the spec paths are 067's (`SPEC`, the scratch prefix `067-oracle-`), the one glob that named 063's own scenes (`specs/063-hider-frame-value/tools/scenes/*.rib`) is gone, and the glob **`examples/rib/tests/parity/*.rib` was added** (maintainer's decision of 2026-12-22: no spec's oracle rendered those 81 scenes). A scene that writes a RIB (`##RenderMan RIB`) is hashed without its `##Creator` line (that line carries the version marker, which moves in phase 9, FR-029; no scene of the set writes a RIB, so no record entry is masked today). The lists `tools/scenes-t4.txt`, `scenes-p2.txt`, `scenes-slow.txt` and `oracle/excluded-scenes.txt` are 063's with its own scenes taken out (the t4/p2 cases are present in the tool but T008 records case `t1` only). A shared `tools/oracle.py` comes to master in a separate PR; this copy does not wait for it.
  - The 81 parity scenes find their shaders: they name 10 distinct shaders, and none is missing from the shader directories the oracle puts on `SHADERS` (433 compiled names); all 81 exit 0 and write 82 files.
  - **Record** `oracle/base-macos.json` and `base-macos.txt` (`python3 -I tools/oracle.py --record base --jobs 2`, case t1, `orender -t:1`, about 9 minutes): **1364 scenes, 1482 files**; by first hider reyes 651, raytrace 485, zbuffer 206, photon 22. **The parity scenes counted separately: 81 scenes, 82 files** (reyes 39, raytrace 41, photon 1); the other scenes: 1283 scenes, 1400 files. Files by kind: tif 1434, gpm 25, icache 19, ptc 2, z 1, tsm 1. 28 scenes end with status 255 (recorded as such: a stderr tail is kept): bowl, bunny, gumbo, killeroo, teapot, vasegallery and woodpot (a geometry or parameter the scene needs is absent), four malformed-CSG scenes, 13 `tests/direct` scenes (an unknown Bxdf or an error scene), the two `gi_determinism` miss probes (an icache file the probe expects) and `sit_row5_shadow_implicit_primitive`. The stability rule (`--twice`) was not run: T008 does not ask for it.
- **The recorded text (T012).** `tests/machine_interface/record_baseline.cmake` (run through cpujob, twice, into two directories) wrote `reference/{version,help,stats-t,progress-p,error-scene}.txt`. The two runs are **identical byte for byte** once the masked fields (`mask_text.cmake`: both numbers of the zone memory line, both time lines, the texture bytes, the zone peak, the peak memory of the textures, the 3D textures and the tessellation, the tessellation memory and overhead, and the version string of the banner) are replaced, so there is no unmasked number that differs and T016 did not fire. The progress text is deterministic at `-t:1`. The error scene ends with status 255 and `./syntax_error.rib (15): RIB Parse error`.

## Stops and approvals

(T009) The standing rule: **any edit or re-capture of an existing test, reference, fixture or count other than the two named in tasks.md (T021 and T083), any widened threshold, any disabled test, any new allowlist, residual-list or metrics-baseline line stops the work and is put to the maintainer, one by one.** Every STOP task and every stop raised under the rule is appended here with its date, the question, the exact change shown and the answer.

| Date | Task or rule | Question | Exact change shown | Answer |
|---|---|---|---|---|

## Phase 1: Ground

(T009 to T026. The record stops at T019, the TEST-APPROVAL PAUSE, and goes on after the maintainer's approval of 2026-12-22.)

- **Build tree and option (T010).** `tests/machine_interface/CMakeLists.txt` declares `OPENRENDER_067_RED_TESTS` (default OFF) and the helper `mi_test`; `tests/CMakeLists.txt` gained `add_subdirectory(machine_interface)` before `unit/common`, `tests/unit/common/CMakeLists.txt` the guarded `Common_JsonWriter` registration. Every new test carries `machine_interface`.
- **The four tests (T013 to T017):**
  - `Common_JsonWriter` (`tests/unit/common/test_common_json.cpp`, labels `common;machine_interface;unit`): nesting and commas, every escape, valid and invalid UTF-8 (each invalid byte `\u00xx`, nothing dropped, all 256 single bytes), the 64-bit integers in full, shortest round-trip floats and doubles (100000 random bit patterns each, bit for bit), the non-finite values as strings, a 3 MiB string.
  - `MachineInterface_SchemaChecker` (`test_schema_checker.cpp`, 77 fixture rows in `schema_fixtures/cases.txt`: 31 accept, 27 refuse, 19 cannot-decide): the exit status of `mi_schema` is 0 valid (and silent), 1 invalid, 2 cannot decide (a keyword outside the subset is an error, never ignored).
  - `MachineInterface_DriverSelfTest` (`test_driver_selftest.cpp`): the test program is its own child; it pins the event action, the closed reader (SIGPIPE), the signal dispositions, the time limit, the own process group and the Path and Fd streams.
  - `MachineInterface_InertText` (`test_inert_text.cmake`, registered outright, green on arrival): `-v`, `--help` (= `reference/help.txt` plus `reference/help-additions.txt`, empty today), `-t -t:1 -x 3`, `-p -t:1 -x 3` and the error scene against the recorded text, masked fields only; an empty or unreadable reference fails.
- **InertText, green and mutations.** `ctest -L '^machine_interface$'` with the option OFF: 1 test, `MachineInterface_InertText` passed (0.2 s). Mutations of the reference (each seen red, restored, green again): one word of `stats-t.txt`; the end-of-frame time line of `stats-t.txt`; an `after:` block in `help-additions.txt`; an empty `version.txt` ("is empty or nearly"). A cut line of `help.txt` restored by an addition block passes (the addition path works). The mutation of the program's own text (one word of the statistics text in `src/common/stats.cpp`) is T024's.
- **Red evidence (T018)**, configure with `-DOPENRENDER_067_RED_TESTS=ON` (4 tests registered), `cmake --build ... --target test_common_json mi_schema test_mi_schema_checker mi_driver test_mi_driver_selftest -- -k`: `test_common_json.cpp:18: fatal error: 'common/jsonWriter.h' file not found`; `mi_schema` and `mi_driver` each stop on `#error "spec 067: <tool> does not exist yet (...)"` (so the checker test, which depends on `mi_schema`, and the driver self-test, which links `mi_driver`, are not built); `test_driver_selftest.cpp:29: fatal error: 'mi_driver.h' file not found` when its object is built alone; `test_schema_checker.cpp` compiles alone and has nothing to run against. Reconfigured OFF afterwards: the cache holds `OPENRENDER_067_RED_TESTS:BOOL=OFF`.
- **`-L architecture`** after the registrations: 51 of 51 (the same count as T006).

### T019 approval and the answers that came with it (2026-12-22)

The maintainer approved all four tests, including the `mi_driver.h` API and the `mi_schema` exit codes 0, 1 and 2 as the tests fix them. Answers: the oracle keeps the case names `t1`, `t4` and `p2`, so **T157 and T159 of tasks.md are corrected to `--case t1`** (they said `--case A`); 063's own scenes (its tsm-mixed deep-shadow scene included) stay out of the lists, and `t4` and `p2` stay in the tool although phase 1 records only `t1`; the 28 scenes with status 255 stay recorded as they are, none excluded (they are the same 28 as spec 063's base); `mi_schema` and `mi_driver` are test helpers in `tests/machine_interface/`, and only `jsonWriter` goes into `src/`.

### T020 to T026: the code

- **`src/common/jsonWriter.{h,cpp}` (T020).** The implementation was **drafted before the test-approval pause and set aside** (moved out of the tree into the session scratchpad before any test was built), so the red evidence of T018 was taken without it. After the approval it was restored and reviewed against the approved tests: the constructor argument is named `target` (not the member's name: GCC 13's `-Werror=shadow`), the two declared-but-undefined and shadowing names of the draft (`text`) are gone, and a float or a double is written by `appendFloating`: `std::to_chars` without a format may choose fixed notation, which for a large integer-valued number (2^70) writes every digit of the exact value (round trip holds, the shortest in digits does not), so the writer takes the scientific text when it has fewer significant digits. The approved test caught that: the first green run failed 197 "at most 9 or 17 significant digits" checks on macOS (libc++), and passed after the fix. `jsonWriter.cpp` is in `openrendercommon_obj`; no global, no function-local static, no I/O.
- **`nm` of the built `libRIBCommon` (T021),** `owned-symbols.txt` not edited: the dylib exports only `CJsonWriter::*` functions (`T`, 17 entries: the constructor, `beginObject`, `endObject`, `beginArray`, `endArray`, `key`, `value` for `string_view`, `const char *`, `bool`, `float`, `double`, `null`, `integer`, `unsignedInteger`, `quoted`, `beforeValue`); no data symbol of ours (no `D`, `B`, `S`) in the dylib or the object. The object holds two weak libc++ tables pulled in by `<charconv>` (`std::__1::__itoa::__pow10_64`, `__digits_base_10`, type `S`); they are the standard library's, not ours. `Common_StateOwnership` passes.
- **`tests/machine_interface/mi_schema.cpp` (T022)** and **`mi_driver.{h,cpp}` (T023).** `groupId()` asks the system (`getpgid`), so a driver that did not create the group reports the test's own group and `signalGroup` refuses it. The child resets SIGINT, SIGTERM and SIGPIPE to default and clears the signal mask; the exec pipe's write end is moved above descriptor 64 so a test's `streamFd` cannot close it.
- **The three tests left the guard** (`GUARDED` removed from `MachineInterface_SchemaChecker` and `MachineInterface_DriverSelfTest`; `Common_JsonWriter` registered outright).
- **Format.** All new C++ files are clang-format clean (`clang-format --style=file f | diff -q f -`); no existing C++ file was edited.

### T024: green, and the mutations

With `OPENRENDER_067_RED_TESTS` OFF: `ctest -L '^machine_interface$'` runs **4 tests, none skipped, all passed** (`MachineInterface_InertText`, `_SchemaChecker`, `_DriverSelfTest`, `Common_JsonWriter`), and five repeats in a row (`--repeat until-fail:5`) passed too. `-R 'Common_StateOwnership|Version_Banner|Docs_NoSiteDependency|TestTmp_NoRawTmp'`: 5 of 5 (the Docs fixture counts). `-L '^common$'`: 33 of 33 (32 plus `Common_JsonWriter`).

| Mutation (each applied, rebuilt, seen red, reverted, rebuilt, green again) | Result |
|---|---|
| T013: `jsonWriter.cpp` drops the `"` escape | `Common_JsonWriter` red: "quote", "an escaped key", the long-string and the string-of-quotes checks |
| T014: `mi_schema` ignores `required` | `MachineInterface_SchemaChecker` red: rows 26, 27, 39 and 51 expected exit 1, got 0 |
| T015a: the driver leaves SIGPIPE as inherited | `MachineInterface_DriverSelfTest` red: "SIGPIPE is default in the child (ignored)", and the flood child exits 3 instead of dying by SIGPIPE |
| T015b: the driver does not create the process group | `MachineInterface_DriverSelfTest` red: five group-row checks (not the leader, same group as the test, not signalled, ended by 9, grandchild not ended) |
| T017: `orender` prints `Current/Top bytes` for one word of the statistics text | `MachineInterface_InertText` red: "stats-t differs from the recorded text" |

(A first attempt at the T013 mutation did not change the file, because clang-format had split the `case` line; the test passed, which was no evidence, and the mutation was redone with the right text above.)

After the last revert every touched file equals its original byte for byte (`cmp`), and the targets were rebuilt.

### T025, T026: the phase checks

- `ctest -L architecture`: **51 of 51**, the count of T006. No allowlist, residual-list or metrics-baseline line was added.
- `git diff --cached dde043dd --stat -- src CMake shaders man`: only `src/common/jsonWriter.h`, `src/common/jsonWriter.cpp` and the one line in `src/common/CMakeLists.txt`.
- The tree at the end of the phase: `OPENRENDER_067_RED_TESTS` is OFF in the cache; no throwaway patch; everything is staged and nothing is committed.

