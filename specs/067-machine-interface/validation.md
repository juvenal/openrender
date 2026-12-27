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


## Phase 2: sloinfo --json

### T027 to T031: the tests, and their red evidence (2026-12-22)

- **T029.** `DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json` is a byte for byte copy of `contracts/schema/sloinfo.schema.json` (`cmp`).
- **T027, `Sloinfo_JsonEqualsApi`** (`test_sloinfo_json_equals_api.cpp`, links `libRSLInfo` and the driver, not the renderer). One `sloinfo --json` process per format with every file of the format as arguments; each printed object is compared member by member with `describeShaderFile(path, nullptr, nullptr)` read in the test's process, **including the set of member names** (a field the format does not record is absent, and no other is present: FR-023); every object is validated with `mi_schema` (one run per format, JSON Lines); copies of the first found object without `name`, `parameters`, `typeName` and `format`, and (a `.slo`) without `hasJitEntry`, must give `mi_schema` status 1 (not 2). The test fails when it compared fewer than 138 files per format. `tests/machine_interface/mi_json.h` is the small JSON reader and writer it uses (the schema checker keeps its own parser, untouched).
- **T028, `Sloinfo_JsonFailures`** (`test_sloinfo_json_failures.cmake`, 94 checks): a missing file; a `.slo` that holds only the bitcode magic (`BC...`; the reader answers `NoMetadata`, or `Unsupported` in a tree with `JIT=OFF`: one script, the row of the tree it runs in; the `Unsupported` row has not been run here and is T160's); two files with one bad, in both orders; two good files; one file (an object, not an array); `--json` after the file name; no file argument in an empty directory and in the shaders directory (`[]`, status 1, the usage on stderr); without `--json` the usage text is compared **exactly** with `reference/sloinfo-usage.txt`, recorded from the unmodified binary (the program's own path replaced by `@SLOINFO@`), and a missing file's text and status are unchanged.
- **Red evidence** (`-DOPENRENDER_067_RED_TESTS=ON`, build of `test_sloinfo_json_equals_api`, `sloinfo`, `mi_schema`; then OFF again): both tests build and fail only for want of `--json`.
  - `Sloinfo_JsonEqualsApi`: 138 `.rslo` and 138 `.slo` files found; `sloinfo --json` exits 1 and prints `Failed to find shader "--json"`, so "exit 0", "stderr empty" and "stdout not empty" fail for each format; 2 checks passed, 8 failed, in 1.2 s.
  - `Sloinfo_JsonFailures`: 94 checks, 74 failed. The 20 that pass are the starting-tree rows: without `--json` the usage text (empty directory and shaders directory) and the missing-file text equal the recorded text and status, and the usage reference is not empty.
  - The D14 negative copies could not run while there is no output; their capability was seen by hand on a hand-written found `.slo` object: the whole object `mi_schema` 0, without `name` 1, without `parameters` 1, without `hasJitEntry` 1.
- The cache is back to `OPENRENDER_067_RED_TESTS=OFF`; the two tests are not registered in an OFF tree (`-L '^machine_interface$'` lists the four Phase 1 tests).

### T031: approval and the answers that came with it (2026-12-22)

The maintainer approved `Sloinfo_JsonEqualsApi` and `Sloinfo_JsonFailures` as written, and answered: (1) `defaultText` is present on every `.slo` parameter, even when empty; (2) the usage text is the starting tree's, unchanged, and `--json` is documented in the man page only; (3) **`--json` combines with `--rslo` and `--slo`**: the three come in any order, and `--rslo` or `--slo` forces the format as in the text form. The rule is written into the contract (`contracts/sloinfo-json.md`) and rows for it were added to `Sloinfo_JsonFailures` (approved by the maintainer with the answer): `--json --rslo F`, `--rslo --json F`, `F --rslo --json`, `--json F --rslo` all print the object of `--json F`; in a JIT tree `--slo --json` on an `.rslo` gives `noMetadata` with format `slo`, and `--json F.slo` and `--json --slo F.slo`, `--slo --json F.slo` print the same `found` object (format `slo`, `hasJitEntry` true); in a JIT-less tree `--json --slo F` gives `unsupported`. (4) the JIT-less `unsupported` row runs once at converge (T160); (5) the floor of 138 stays.

Red for the new rows (RED ON, only `Sloinfo_JsonFailures`, before any code): 140 checks, 111 failed (the 20 first-version checks that pass are the starting-tree rows, the others, new rows included, fail for want of `--json`: `Failed to find shader "--json"`).

**A finding in Phase 2, fixed on master since (GitHub #442, fixed by #454).** I first wrote one more row, `--json --rslo F.slo` expecting `notFound`. At that time the `.rslo` reader (libRSLInfo, `rsloGet`) read the bitcode, printed `syntax error` on stdout and answered `found` with the file's name and no parameters, so the row was removed and the case recorded as a known limitation. #454 fixed it: the reader writes nothing on stdout and reports a file that is not `.rslo` as not found. Measured after the merge of master (4c8f55a5): `sloinfo --json --rslo matte.slo` prints one object on stdout, `status` `notFound`, `format` `rslo`, and ends 1; the text `syntax error` is on stderr. The maintainer approved the row (2026-12-24, stderr not checked) and it is in `Sloinfo_JsonFailures` (`rslo_on_slo`: status 1, stdout one `notFound` object that `mi_schema` accepts, format `rslo`). Mutations, each built, seen red and reverted (`cmp`): sloinfo prints `syntax error` on stdout before the object for a failure (the row's kind, type, schema, file, status, mi_schema and format checks fail); `notFound` answered as `found` (the row's status and mi_schema checks fail). The contract's sentence on stderr gained "except the `.rslo` reader's own parse message".

### T032 to T036: the code, green, and the mutations

- `src/sloinfo/sloinfoJson.{h,cpp}` (new): a printer over `describeShaderFile(path, nullptr or the forced format, nullptr)` that writes with `CJsonWriter`: members in the contract's order, absent when the format does not record them (`usedParameters` -1, empty versions, empty `space`, `defaultFloats`/`defaultStrings` only with a typed default, `defaultText` and `hasJitEntry` for `.slo`), `type` as a word, `locals` never. One file prints an object, several an array.
- `src/sloinfo/sloinfo.cpp`: `--json` anywhere selects the JSON path (`runJson`); without it the text path is the same code (the usage text moved into `printUsage`, byte for byte the same text). The file was not clang-format clean before the edit, so it was not formatted. No signal handler (D3). `rsloinfo` (argv[0]) forces `.rslo`, and `--rslo` wins over `--slo` as in the text form.
- `src/sloinfo/CMakeLists.txt`: `sloinfoJson.cpp`, and `openrendercommon` named in the link line (it was there through libRSLInfo).
- `man/sloinfo.1` (T035): `--json` documented (one object or an array, the members, the failure objects, the exit status, the empty array, the combination with `--rslo`/`--slo`); the sentence on listing the current directory and the `-v`, `-h` and `-version` options removed; the ENVIRONMENT section (`OPENRENDER_SHADERPATH`, "when no files are specified") and everything else left as it was (the maintainer then approved removing it too, 2026-12-22: see below).
- The two tests left the guard (T036). With `OPENRENDER_067_RED_TESTS` OFF: `-L '^machine_interface$'` is **6 tests, all passed** (`Sloinfo_JsonEqualsApi` 0.4 s, 138 `.rslo` and 138 `.slo` compared; `Sloinfo_JsonFailures` 140 checks).
- **Mutations**, each applied, rebuilt, seen red and reverted (`cmp` against the saved copy):

| Mutation | Result |
|---|---|
| `space` omitted (`if (false && !p.space.empty())`) | `Sloinfo_JsonEqualsApi` red: member set and `space` checks fail on every parameter with a space |
| exit 0 on a failure (`status = 0`) | `Sloinfo_JsonFailures` red: the status of `missing`, `slo`, `mixed` and `reversed` is 0, wanted 1 |
| `--slo` ignored (`forceSlo && false`) | `Sloinfo_JsonFailures` red: "slo on an .rslo": status, object and format (the first try did not build: `-Werror` on the unused flag; redone) |

### Maintainer answers after the Phase 2 report (2026-12-22)

- GitHub #442 (the `.rslo` reader on a file that is not `.rslo`) was filed then as a known limitation of `--json --rslo`; #454 fixed it on master (see the Phase 2 finding above).
- `man/sloinfo.1`: the ENVIRONMENT section (`OPENRENDER_SHADERPATH`, "when no files are specified") is removed too; the maintainer approved it. It was the section's only entry.
- `--rslo` wins when both `--rslo` and `--slo` are given: kept, and written into the contract.
- T034 (`Link_*`), T036's runs of the existing labels and T037 (`-L architecture`) wait for room on the disk (2.2 GB free; the floor is 2.5 GB).

### T034, T036, T037, T038: the phase checks (2026-12-22, macOS, `OPENRENDER_067_RED_TESTS` OFF)

- `-L '^machine_interface$'`: **6 of 6 passed** (`Sloinfo_JsonEqualsApi` 0.4 s, `Sloinfo_JsonFailures` 0.1 s, 140 checks).
- `-R '^Link_'`: **12 of 12 passed** (`Link_InfoRuntimeNotCoLinked` among them: the new test links libRSLInfo and the driver only).
- `-R 'Sloinfo_Output137|Sloinfo_MetadataApiOnly|ShaderMetadata_Shipped|SloinfoGoldenOutput'`: **5 of 5 passed**, unchanged (the text output of sloinfo is as it was).
- `-L architecture`: **51 of 51 passed**, the count of T006. No allowlist, residual-list or metrics-baseline line was added.
- The three mutations of T036 (`space` omitted, exit 0 on a failure, `--slo` ignored) were each seen red and reverted; the sources equal their saved copies (`cmp`).
- Not run here: the JIT-less `unsupported` row of `Sloinfo_JsonFailures` (T160, converge).
- Changes outside the tests this phase: `src/sloinfo/{sloinfo.cpp,sloinfoJson.h,sloinfoJson.cpp,CMakeLists.txt}`, `man/sloinfo.1`, `DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json`, the contract text. The cache shows `OPENRENDER_067_RED_TESTS=OFF`; no throwaway patch; free disk 5.6 GB.

## Fix of `MachineInterface_DriverSelfTest` (Linux CI failure of the Phase 2 commit, 2026-12-22)

- **Failure** (GCC 13 Release, ctest -j4 under a full suite): `event row: the child exited 0` and `event row: both lines arrived, in order`; the other checks of the row (the action ran once, no time limit) passed.
- **Cause.** The test's child (`ready-wait`) wrote the `ready` line and only then blocked SIGUSR1 (inside `waitForUsr1`, whose comment said it was blocked first). The driver answers `ready` with `signalChild(SIGUSR1)`: on a loaded scheduler the signal reached the child between its `write` and its `sigprocmask`, and SIGUSR1's default action ended the child (a signal, not exit 0, one line instead of two). The `file-stream` child (`p1`) had the same order. The driver, `mi_driver.cpp`, is not involved: it signals the child it started once the line is read.
- **Reproduction.** Not reproduced on macOS: `ctest -R MachineInterface_DriverSelfTest --repeat until-fail:200` passed 200 of 200 on the unmodified test (220 s, with other sessions' jobs running). The cause was verified by widening the window instead: with a 300 ms `usleep` between the `ready` write and the block, the unfixed child fails with exactly the two checks of the Linux log.
- **Fix** (test machinery only; no assertion changed, no sleep added, no check loosened): `blockUsr1()` is called before the child writes `ready` (and before `p1`), and `waitForUsr1()` only waits. A SIGUSR1 that arrives at any time after that stays pending until `sigwait` takes it, so the order of the signal and the child's next statement no longer matters.
- **Evidence.** With the fix and the same 300 ms gap (placed after the line, now harmless) the test passes; the fix as it stands passes 200 of 200 repeats; `-L '^machine_interface$'` 6 of 6 and `-L architecture` 51 of 51. The 300 ms gap is not left in the test.

## Phase 3: the capability report

### T039: what only a run can settle (2026-12-22, macOS, a throwaway program under cpujob, not staged)

- **T-a, load, read and unload of each built display driver, twice in one process.** A program that did `dlopen`, read `orDisplayAbiVersion`, `dlsym("displayStart")` and `dlclose` for `file`, `framebuffer`, `rgbe` and `openexr` (the four drivers of this tree; OpenImageIO is OFF here, so the `oiio` driver was not measured), two rounds each. Every driver answered **2.0.0**, none exports `displayStart` (they are version 2 drivers), every `dlclose` returned 0, and **nothing was printed** at load or at unload: no driver does work in its initialiser. Nothing to report to the coordinator on that point. Not measured on Linux (macOS only per phase); the OpenImageIO and OpenEXR library initialisers (R11's two outside items) did not print on macOS.
- **T-g, the OpenEXR version macro in `ribRender_obj`.** `ribRender_obj` is compiled with `-DHAVE_OPENEXR` and the OpenEXR include directory as `-isystem`; `#include <OpenEXRConfig.h>` compiled there with the object's own include flags and `OPENEXR_VERSION_STRING` was `"3.4.15"`. The report can read the version from that macro. (OpenImageIO: `orimageio::oiioVersion()`, as R12 says; not measurable here, OIIO is OFF.)

### T040 to T046: the fixtures, the five tests and the schema copy (2026-12-22)

- **Fixtures** (`tests/machine_interface/fixtures/*.c`, MODULE targets `mi_display_v2`, `mi_display_noversion`, `mi_display_v9`, `mi_shadeop_like`, `mi_display_noisy`, built with `all` into `<build>/tests/machine_interface/fixtures/<name>.dsply`; prefix empty, suffix `.dsply`; they read `orplugin.h` only). One more than tasks.md lists: `display_sigterm`, whose initialiser raises `SIGTERM`, so that "a signal during the query has the default effect" (D3) is deterministic: no sleep, no race, no signal sent from outside. The text file `x.dsply` is written by the test itself.
- **Tests.** `MachineInterface_Capabilities` (`test_capabilities.cpp`, links `ribRender` and `libRSLRuntime` like `tests/unit/registry`; it never links `libRSLInfo`, so `Link_InfoRuntimeNotCoLinked` is not concerned), `MachineInterface_CapabilitiesCli`, `_CapabilitiesRcFile`, `_CapabilitiesDisplays`, `_CapabilitiesNoise` (CMake scripts over `capabilities_common.cmake`, which holds the counters: a script that checks fewer than 5 things fails, gotcha 43). The scripts run `orender` with standard input from `/dev/null`, because a build without the option would otherwise wait for a scene on the terminal.
- **The test doubles of `MachineInterface_Capabilities`**: a hider (`OR_REGISTER_HIDER`) and an integrator (`OR_REGISTER_INTEGRATOR`) with two aliases each, one deprecated, and provided / required / optional capabilities; a Bxdf (`registerBxdf`) with a float with both limits, an int with a minimum only that its table marks connectable, a colour, and a string; and two shader formats registered with priorities 20 then 5, so that the order of the registrations (`slo`, 20, 5) and the order the formats are tried in (`rslo`, 5, `slo`, 20) differ.
- **`DEVNOTES_DETAILS/machine-interface/capabilities.schema.json`** is `contracts/schema/capabilities.schema.json` byte for byte (`cmp`).
- **Registered in the guard** (`GUARDED`): all five, `OPENRENDER_067_RED_TESTS` OFF in the cache now. A pass over the program against a stub of the header (outside the tree) compiled it without a warning at `-Wall -Wextra -Wpedantic -Werror`.

### T047: red evidence (configure with `-DOPENRENDER_067_RED_TESTS=ON`, then OFF again)

- `MachineInterface_Capabilities`: **Not Run**. `test_capabilities` does not build: `fatal error: 'capabilities.h' file not found` (the report does not exist).
- `MachineInterface_CapabilitiesCli`: **Failed**, 24 of 33 checks: `Unknown option '--capabilities'` and `Unknown option '--json'` on stderr, an empty stdout, no `type`, `schema`, `build`, `hiders`, `shaderFormats`; and the SIGTERM row answers `status=0` (the module was never loaded).
- `MachineInterface_CapabilitiesRcFile`: **Failed**, 8 of 21: the unknown options on stderr, no `rcFile`, an empty instance for `mi_schema`. (With the old program the `.orenderrc` is parsed by the start-up: `RIB Parse error` on stderr, the thing the test must see absent.)
- `MachineInterface_CapabilitiesDisplays`: **Failed**, 7 of 11: no row for any of the four modules.
- `MachineInterface_CapabilitiesNoise`: **Failed**: the instance is empty, the module's text is on neither stream, and the "no message" row of the missing directory sees the unknown-option messages.
- One red build of its own: `display_noisy.c` did not compile (a `\n` that the shell turned into a newline when the file was written); fixed, all six fixtures build.

### T047 approval and the answers that came with it (2026-12-22)

The maintainer approved the five tests and the six fixtures, with the readings of points 2 (Bxdf `min`, `max`, `connectable`), 4 (version strings), 5 (the test links the shared `ribRender`, as `tests/unit/registry` does) and 6 (display order; mapped names not listed). Answers: **(1)** a file of the display path with the header of an ELF or Mach-O image that the loader refuses gets a `load-failed` row, a file with no module magic (the text `x.dsply`) gets none; a new fixture and a new `_Displays` row were approved, shown red first, and the rule is written in `contracts/capabilities.md`. **(3)** `searchPaths` and the `path` of a display keep the renderer's stored form with the trailing `/`; written in the contract. **(7)** The partial skip of the unreadable-directory row when the test runs as root is fine, its reason printed.

- **The new row.** `test_capabilities_displays.cmake` makes `a/display_corrupt.dsply` as the first 64 bytes of `display_v2.dsply` (a valid header, a truncated module) and expects a row `display_corrupt`, status `load-failed`, `versioned` false, no `version`. Red run (`-DOPENRENDER_067_RED_TESTS=ON`, then OFF again, `cpujob p3-red3`): `-- FAIL: row display_corrupt is there` among 8 of 13 failed checks (the program still said `Unknown option '--capabilities'`). Green after T049.
- **Contract text** (`contracts/capabilities.md`): the `load-failed` rule with the magic numbers, the order of the rows (display path order, then name), the stored directory form with its `/`, the Bxdf `min`/`max`/`connectable` rules and the version string forms.

### T048 to T052: the code (2026-12-22 and 23)

- **T048** `openrender::shading::registeredBxdfs()` (`bxdfRegistry.{h,cpp}`): the accepted tables in registration order (the five built-ins first), a copy taken under the registry's mutex, from a new `order_` vector appended in `addLocked` after the table is accepted (`tables_` is a map by name, so it cannot give the order). No registry behaviour changed: `-L '^closures$'` 161 of 161 and `-L bxdf` 54 of 54, as before.
- **T049** `src/ri/render/capabilities.{h,cpp}`, in `ri_sources` and **in the list `ribVector_sources` removes** (so `libRIBVector` does not get it and `ribvector-core-residual.txt` is untouched). Every item is read: the registries (`hiderRegistry()`, `integratorRegistry()`, `registeredBxdfs()`), `shaderBackendEntries()` with `ShadingSystem::resolvePreference(nullptr, nullptr)` for the format order (the default first, the others by priority), the interface macros and `kRendererServicesVersion`, `OPENRENDER_LLVM_VERSION_MAJOR/MINOR` (0 without the JIT: `jit` and `llvm` follow it), `OPENEXR_VERSION_STRING`, `orimageio::oiioVersion()`, and a `COptions` object for the four search paths. The display directories are scanned with `osEnumerate` over `*.dsply`, the files sorted by name, the first file of a name winning, `tsm`, `shadow`, `zfile`, `tiff` and `png` skipped; a directory that cannot be opened with an error other than ENOENT or ENOTDIR goes to `unreadableDirectories`, a missing one is skipped in silence.
  - **Two existing checks forced two placements** (neither was edited). `ProceduresAbi_NoLoadOutsideModule` (SC-008) allows `osLoadModule` in `proceduralModules.cpp`, `shadeopModule.cpp` and `displayHost.cpp` only, and `Shading_CoreNoBackendNames` forbids the token `OPENRENDER_HAVE_LLVM` under `src/ri`. The first build of T049 (module loading in `capabilities.cpp`, the macro `OPENRENDER_HAVE_LLVM`) failed both: `-L plugin_abi` 73 of 74 and `-L architecture` 50 of 51. The display probe moved to `displayHost.{h,cpp}` (`probeDisplayModule()`: load, read `orDisplayAbiVersion` or `displayStart`, quiet `checkPluginVersion` with the host's own `kFamily`, unload; no diagnostic), the only file that loads display modules, and `jit`/`llvm` are read from `OPENRENDER_LLVM_VERSION_MAJOR > 0`. Both labels are green after the move.
- **T050** `src/orender/capabilityReport.{h,cpp}` (text and one-line JSON with `CJsonWriter`; `requires` is the JSON name of the integrators' `required`; an `int` parameter's `default`, `min` and `max` are written as integers) and the internal static library `orender_core` (`src/orender/CMakeLists.txt`: not installed, `PUBLIC` link to `ribRender` and `openrendercommon`; `orender` links it). `orender.cpp` is the one source left out of it.
- **T051** `orender.cpp`: `--capabilities` and `--json` (read, `--json` used only with `--capabilities`), the report path right after the options loop (before any scene, signal handler or `RiBegin`), `printCapabilities()`: flush, `dup` fd 1, `dup2(2, 1)`, `collectCapabilities()`, flush, restore; one stderr line per unreadable directory (`Cannot read the display directory '<dir>', it is skipped`, not printed with `-q`), then the report on stdout, exit 0. The `--help` line and the `help-additions.txt` block are as `contracts/exit-status.md` words them; `MachineInterface_InertText` passes with it.
- **T052** `man/orender.1`: the synopsis line, `--capabilities` and `--json` under OPTIONS.

### T053: green, the mutations, the repeat runs (macOS, cpujob, -j4)

- **Build**: `cmake --build build --config Release -j4`, no warning of ours (`-Werror` on). The five tests left the guard (`GUARDED` removed); `OPENRENDER_067_RED_TESTS` stays OFF in the cache.
- **First green run, two faults of the approved tests' own mechanics, fixed (disclosed):** (a) `MachineInterface_CapabilitiesCli`'s SIGTERM row ran the program through `cmake -E env`, which answers 1 (not 143) for a child a signal ended (measured: `sh -c '"$@"; echo $?' sh cmake -E env ... kill -TERM $$` prints 1, with `env(1)` it prints 143); the row now uses `env`, which executes the program, so `sh` sees the signal. (b) `MachineInterface_CapabilitiesNoise` used `file(CHMOD ... PERMISSIONS)` with no permission (a CMake error); it runs `chmod 000` now. And one message of the program had a `;` ("...'<dir>'; it is skipped"), which the test's own list counting split in two: the message has a comma now. No check was loosened and nothing was removed.
- **Result** (`-L '^machine_interface$'`): **11 of 11**, the five new tests among them; `MachineInterface_CapabilitiesCli`, `_CapabilitiesNoise` and `_CapabilitiesDisplays` each passed **100 of 100 consecutive runs** (`ctest --repeat until-fail:100`; the SIGTERM row is in `_Cli`). `-L registry` 24 of 24, `-L plugin_abi` 74 of 74, `-L '^closures$'` 161 of 161, `-L bxdf` 54 of 54, `-L '^link$'` 15 of 15, `-L '^common$'` 33 of 33 (32 of T006 plus `Common_JsonWriter`): all unchanged or as expected.
- **Mutations** (each applied, built, run and restored inside one cpujob script; every one made the named test fail, and the file was restored and rebuilt):

| Mutation | Test that failed |
|---|---|
| the hider loop stops one entry short | `MachineInterface_Capabilities` |
| the integrator loop stops one entry short | `MachineInterface_Capabilities` |
| `shaderFormats` in registration order (no priority sort) | `MachineInterface_Capabilities` |
| a fixed LLVM version `"18.1"` | `MachineInterface_Capabilities` and `_CapabilitiesCli` |
| `RiBegin(nullptr)` called by `collectCapabilities()` | `MachineInterface_Capabilities` |
| every `.dsply` reported (a module of another family and a text file get rows) | `MachineInterface_CapabilitiesDisplays` (both the first and the refactored form) |
| the magic-number read fails (no `load-failed` row) | `MachineInterface_CapabilitiesDisplays` (both forms) |
| descriptor 1 is not redirected (`dup2(1, 1)`) | `MachineInterface_CapabilitiesNoise` |
| a SIGTERM handler installed in the query | `MachineInterface_CapabilitiesCli` (the signal row) |
| the trailing `/` of every directory removed | `MachineInterface_Capabilities` |
| a version this build refuses reported `ok` (`probe.supported = true`) | `MachineInterface_CapabilitiesDisplays` |

### T054: the architecture label

- `ctest --test-dir build -L architecture`: **51 of 51** (the count of T006), after the two placements above (the first run of T049 had `Shading_CoreNoBackendNames` red on `OPENRENDER_HAVE_LLVM`). No allowlist, residual-list, metrics-baseline or `domain-map.txt` line was added (`prefix src/orender/ Consumer` already exists). `Architecture_DomainBoundaries` prints one non-failing Core to Hiders cycle path that now names `src/ri/render/capabilities.cpp -> hiderRegistry()` (Core reads the Hiders registry, as `rendererTransport.cpp` does; Core may).
- **Discovery of `orender_core`.** archcheck's JSON report lists a Consumer file only when it reaches a domain header, and before the check only `src/orender/orender.cpp -> src/ri/parse/ri.h` was there. With a throwaway `#include "ri/parse/ri.h"` added to `capabilityReport.cpp` (built, reported, reverted, rebuilt; never staged) the report gained `src/orender/capabilityReport.cpp -> src/ri/parse/ri.h [SceneInterface]`; after the revert it was gone again. So the library's files are read (a check that reads nothing would have shown nothing). **The second half of T054 (the architecture label failing on a forbidden include) cannot be shown as written**: `domain-rules.txt` says `Consumer -> *`, so a Consumer file has no forbidden include; what archcheck does for a Consumer is list its reach (`consumer_reach`), which the throwaway include made visible. Raised as a question in the report.
- `ribvector-core-residual.txt` is unchanged and `SceneInterface_RibVectorResidual` passes; `capabilities.cpp` is in the list that `ribVector_sources` removes.

### Linux validation of Phase 3, and the work directory fix (2026-12-23)

- **The link check.** `Link_ShadingSelfContained` failed on Linux with `imports a symbol libRIBRender defines: ..basic_string..4swapERS4_`. Cause: `scanDisplayDirectory()` in `capabilities.cpp` collected module names in a `std::vector<std::string>` and sorted it; sorting strings instantiates `std::string::swap`, GCC 13 emits a weak copy, and `libRIBRender` then defines a symbol `libRSLRuntime` imports. Reproduced in a tree of its own on the Linux validation host (`-L '^link$'` 14 of 15; `nm -C` found the symbol defined in `capabilities.cpp.o` only). The names are now collected in a `std::set<std::string>` (same order): `-L '^link$'` 15 of 15 and `libRIBRender.so` defines no `basic_string::swap`. The check and its rules are unchanged.
- **The work directory.** On that host five tests that run `orender` (`MachineInterface_InertText` and four of the `Capabilities` tests) failed with "No such file or directory" as the status of every run: ctest starts a test in its work directory, the script removed that directory and made it again, and cmake's `execute_process` with a `TIMEOUT` could not start a child after that (a throwaway script outside the repository did the same with `/bin/true`; with the directory left in place it did not). The scripts now call `mi_clear_directory()` (`clear_directory.cmake`), which empties the directory and keeps it. No check, expectation or threshold changed. Five scripts changed: `test_inert_text.cmake` and `test_capabilities_{cli,displays,noise,rcfile}.cmake`.
- **Verification, with the generated `CTestTestfile.cmake` rebuilt by a reconfigure** (the hand edit used to find the cause is gone, checked): Linux, `-L '^machine_interface$'` at -j2 through the host's cpujob, 11 of 11, and `--repeat until-fail:100` on `_CapabilitiesCli` (it holds the SIGTERM row), `_CapabilitiesNoise` and `_CapabilitiesDisplays`, 100 passes each. macOS, the same label, 11 of 11, and the same three repeats, 100 passes each. `-L architecture` on Linux: 51 of 51 at -j1; at -j2 a pure file scan test (`Hcshader_NoReferences`, then `Docs_NoSiteDependency_Fixture`) timed out in two runs while another session's suite loaded the host, and passed alone (4.9 s), so those timeouts are host load.

## Phase 4: exit status

### T056: which damage makes gzread fail (R20 T-h; 2026-12-23, macOS, a throwaway CMake script under cpujob, not staged)

`gzip -c` of `scenes/one_frame.rib` is 373 bytes. On the starting behaviour (rib.l unchanged):

| Scene | Status | stderr |
|---|---|---|
| the good file | 0 | empty |
| truncated by 40 bytes (the trailer gone) | 255 | `./trunc.rib.gz (14): RIB Parse error` and `Bad scope for "RiEnd"`: gzread only returned less data, an ordinary syntax error |
| 8 bytes of 0xFF at offset 60 | 0 | empty (the damage fell in text the scanner did not mind) |
| 8 bytes of 0xFF at offset 100, 150 and 200 | **2** | `fatal flex scanner internal error--end of buffer missed` |

So the fixture is a damage in the middle of the deflate stream, and the test makes it at half the compressed size (offset 186 of 373): the file is gzipped by the test's own CMake step with `gzip -c`, eight bytes are overwritten with `dd`, and the test checks that the result differs from the good file and that `gzip -t` rejects it. No binary is committed. The text is flex's own message, not `input in flex scanner failed` (the `YY_FATAL_ERROR` of `YY_INPUT`), and the status is flex's `exit(2)`.

### The other rows of ExitStatus on the starting tree (same script)

| Row | Status | stderr |
|---|---|---|
| success (`one_frame.rib`) | 0 | empty |
| syntax error | 255 | `RIB Parse error` |
| a stray `@` | 255 | `RIB Parse error` |
| `Hider "photon"` with `Integrator "direct"` | 255 | `... cannot run integrator "direct": missing ...; the frame is not rendered` |
| `ErrorHandler "abort"` and an unknown request | 255 | empty |
| `-q` with a syntax error | 255 | empty |
| `-s 127.0.0.1:1` and `-s 127.0.0.1:9` | 0 | `NET ERROR: Connection refused`, `Failed to connect to ...` |
| **every display failing** (`display_fixture`, `"string behaviour" ["fail"]`; also with `-x 4`) | **0** | **empty** |

The last row is not what spec.md Q2 and contracts/exit-status.md say ("every display failing stays 255"). `CDisplayHost::startDisplay` returns false when the driver's `start` fails, and `rendererDisplay.cpp` (around line 849) then only skips `numActiveDisplays++`: no error is reported, so nothing sets the status. A driver whose `data` call fails is disabled the same way (`rendererDisplay.cpp:348-356`, `HIDER_BREAK` when none is left). Reported to the coordinator as a question (the test pins the contract's number, so the row is red until that is settled).

### T060: tests that pin what this phase changes

`grep -rn` under `tests/` (excluding `tests/machine_interface`) for the flex fatal-error texts, an expected status of 2 from `orender`, `Usage: orender` and the banner text found nothing outside `reference/help.txt` and `reference/version.txt` of this spec. The tests that name 255 (`tests/unit/rib_parse/check_syntax_error_exit.cmake`, `tests/unit/common/diagnostics_runner.cmake`) keep their numbers: this phase changes none of those statuses. Nothing to report at T009.

### T057 to T061: the fixture, the two tests, red evidence (configure with `-DOPENRENDER_067_RED_TESTS=ON`, then OFF again)

`tests/machine_interface/fixtures/display_fixture.c` (a display module: `string behaviour` ["fail"] makes `start` fail, anything else takes every tile; phase 5 adds `slow` and `hold`), `test_exit_status.cmake` (47 checks), `test_usage_errors.cmake` (27 checks), registered in the guard. The rows of ExitStatus check two things apart: `<row>: status` (the contract's number: success 0, error 255) and `<row>: table` (that number is the number the table in `src/orender/exitStatus.h` gives the row's status name; the test reads the header: `X(<name>, <number>, "<meaning>")`, three plain numbers and two names whose numbers are computed from the signals).

Red run (`ctest -R '^MachineInterface_(ExitStatus|UsageErrors)$'`, macOS, cpujob): both fail.
- `MachineInterface_ExitStatus`: 20 of 47 checks fail: every `table` check (no `exitStatus.h`: 15 of the 20, among them the six checks of the header itself), `every display failing: status` (0, wanted 255) and its stderr check, and the damaged gzip row (`status` 2, wanted 255; no mention of the file; flex's text). The status checks of the other rows pass on arrival.
- `MachineInterface_UsageErrors`: 18 of 27 fail (`--capabilities` with a scene prints the report and ends 0; `--json` alone renders and writes `one_frame.tif`); the three controls pass.

### T062 to T069: exit status, green

Decision of the maintainer, 2026-12-23 (section 1 of the Phase 4 report, option a): when every display of a frame has failed, at start or on data, the renderer reports one error that names the frame and the run ends with 255. Recorded as the fifth exception to FR-001 in `spec.md` (FR-001, D1, SC-003), `plan.md`, `contracts/exit-status.md` and `contracts/checks-and-tests.md`. `rendererDisplay.cpp`: `computeDisplayData()` counts the displays whose driver did not start (`numStartFailures`; a display whose driver is missing already reports its own error and is not counted) and says `Frame <n>: every display failed to start, no image is written` when none is active; `dispatch()` says `Frame <n>: every display failed, the image is not complete` when the last active display is disabled by a failing data call. Measured with the fixture: `./fail_display.rib (12): Frame 1: every display failed to start, no image is written`, status 255 (the frame number is 1 when the scene has no `FrameBegin`). A frame with one working display reports nothing, as before. Not tested: the data-failure message (the approved fixture has no data-failing mode); it is one `error()` at the place `numActiveDisplays` reaches 0 and is covered by reading, and by `plugin_abi`, which passes (below).

`src/orender/exitStatus.h`: `OR_EXIT_STATUS_TABLE(X)` with the five rows, the enum `kExit_<name>` built from it, `finalExitStatus(cancelSignal, lastError)`. `orender.cpp`: every `exit()` goes through `orenderExit()`; the final `return` is `finalExitStatus(0, RiLastError)` (the signal argument is phase 5's), the same 255 as the old `-1`; `printUsage()` prints the table with a `printf` per row of the list; the two usage errors (`--capabilities` with a scene, `--json` without `--capabilities`: status 1, one line on stderr naming the option, also with `-q`, nothing rendered). `man/orender.1` EXIT STATUS gains 130, 143, the unreadable RIB and display text under 255, the precedence rule and the two usage errors; the existing words are unchanged. `reference/help-additions.txt` gains the table block (a blank line, `Exit status:`, five rows).

M6 (T065), and why the first fix did not work: the damaged-gzip failure was never the `YY_FATAL_ERROR` of `YY_INPUT`. flex's count `yy_n_chars` is `yy_size_t` (unsigned), so `(retval = gzread(...)) < 0` was never true; the -1 became a huge count and the scanner stopped on its own consistency check (`end of buffer missed`, status 2). `YY_INPUT` now keeps the result in an `int`, and a negative one calls `fatal(CODE_BADFILE, "Cannot read the RIB input: %s")` through the diagnostic path and ends the scene with a zero count. Now: `./damaged.rib.gz (3): Cannot read the RIB input: ./damaged.rib.gz: invalid distance too far back`, status 255, with `-q` the status is 255 and stderr empty. Before: status 2 and `fatal flex scanner internal error--end of buffer missed` on every damage offset that made `gzread` fail (T056).

Green (macOS, cpujob): `-L '^machine_interface$'` 13 of 13 (both new tests out of the guard; `MachineInterface_InertText` passes with the help block); `--repeat until-fail:50` on `MachineInterface_ExitStatus` and `MachineInterface_UsageErrors` passes; `-L '^version$'` 1 of 1, `-R 'RibParse_'` 3 of 3, `-R 'Sloinfo_|ShaderMetadata_Shipped'` 6 of 6, `-L registry` 24 of 24, `-L plugin_abi` 74 of 74 (run because `rendererDisplay.cpp` changed; its display cases render with display modules the host rejects, and the cases assert on "the display plug-in" diagnostics and a crash-free run, and on the status only under `EXIT_ZERO`, which only cases with `STARTS` of 1 or more pass, so a display starts and the new error is not reported; the rejected-module cases (`STARTS 0`: `check_versions_reject`, three modules) assert no status, and those renders now exit 255 and print one more line (by reading the code, not measured), `Frame 1: every display failed to start, no image is written`, which the test does not count because it counts only the text "the display plug-in"), `-L architecture` 51 of 51 (the count of T006).

Mutations (each seen failing, then reverted; the tree was staged first so `git diff` showed only the mutation):
- ExitStatus, "swap two rows": `X(usage, 255, ...)` and `X(error, 1, ...)` in `exitStatus.h`: 9 of 47 fail (`table: usage is 1`, `table: error is 255`, and the `table` check of each of the seven rows whose status is 255).
- ExitStatus, "restore flex's own exit" (`rib.l` as on the starting tree): `damaged gzip scene` fails three checks (status 2, no file name, flex text on stderr).
- ExitStatus, "no error when every display failed" (`numStartFailures > 1000`): `every display failing: status` (0) and `a message on stderr` fail.
- UsageErrors, "let `--json` alone pass" (`&& FALSE`): 6 of 27 fail (both `--json` cases: status 0, no message, `one_frame.tif` written).
The three source mutations were built together in one tree and run once; each failing check names its own row.

### Phase 4, after the merge of master (CI of 3d5bffb9): the frame number, and the tests that refuse a display on purpose

CI on the Linux validation host failed `SceneInterface_IfCharacterization`: it installs an `RiCustomDisplay` whose start returns null so that no frame renders, and it compares every diagnostic with `tests/unit/scene_interface/reference/if_branches.txt`; the new error added the line `code=2 severity=2 Frame -1: every display failed to start, no image is written`. Two decisions of the maintainer:
1. The test filters that one diagnostic, as it already leaves out the file-resolution lines; the reference is unchanged. The edit (the only change of an existing test, approved):
```
-    // The file-resolution info lines (CODE_RESOLUTION) carry absolute paths of the machine: they say nothing about the evaluator
+    // The file-resolution info lines (CODE_RESOLUTION) carry absolute paths of the machine: they say nothing about the evaluator. Nor does
+    // the error of a frame whose displays have all failed (spec 067): the display above refuses on purpose, so no frame renders
     std::string diagnostics;
     for (const std::string &line : sink.lines)
-        if (line.rfind("code=" + std::to_string((int)CODE_RESOLUTION) + " ", 0) != 0)
+        if (line.rfind("code=" + std::to_string((int)CODE_RESOLUTION) + " ", 0) != 0 &&
+            line.find("isplay failed to start, no image is written") == std::string::npos)
             diagnostics += line + "\n";
```
(`isplay` covers both forms of the message, "Every display ..." and "Frame <n>: every display ...".)
2. A scene with no `FrameBegin` has the frame number -1 (`COptions::frame`, set by `RiFrameBegin`, default -1; the renderer copies it to `CRenderer::frame`): the message then names no frame, `Every display failed to start, no image is written` (and `Every display failed, the image is not complete` for a data call); a scene that numbers its frames keeps `Frame <n>: ...`. `reportAllDisplaysFailed()` in `rendererDisplay.cpp` does it. Why the Phase 4 measurement said "Frame 1": `tests/machine_interface/scenes/one_frame.rib` has `FrameBegin 1`, the characterization scene has none; it is the same code path and only the scene differs. `MachineInterface_ExitStatus` has one row for each form (`every display failing`: `Frame 1: ...`, one line on stderr; `every display failing, no FrameBegin`: `Every display failed to start, no image is written`, no `Frame`, one line). The contract (`exit-status.md`), `spec.md` (FR-001 exception 5) carry the two forms.

The other tests that install a refusing display (`RiCustomDisplay` with a start that returns null), found by searching `tests/` for `RiCustomDisplay` and for start functions that return null: `test_rib_parser_sessions` (`RibParse_SessionsReadArchives`), `test_gzip_rib` (`GzipRib_parse`, `_archive`, `_write`, `_OrenderRender`), `test_surface_params` (`Blobby_SurfaceParams`), `tests/unit/motion/replay_capture.h` (`Motion_ReplayRecord`, `Motion_Replay_*`, and `CellMap_RoundTrip_*` through `test_cellmap_roundtrip.cpp`), `test_session_release` (`State_SessionRelease_*`). All were run on macOS after the change and pass unchanged (36 tests). The other `RiCustomDisplay` users (`tests/direct/test_aov_channels.cpp`, `tests/plugins/procedures/*`, `tests/plugins/display/test_custom_display.cpp`, `tests/shading_contract/case_*.cpp`, `trace_replay.h`, `tests/closures/*`, `tests/lights/lightHarness.cpp`) install a display that starts.

Run on macOS (cpujob) after the change: `-L '^machine_interface$'` 13 of 13, `-R 'SceneInterface_'` 10 of 10, `-L plugin_abi` 74 of 74, `-L architecture` 51 of 51, and the 36 tests above.

## Phase 5: cancelling a frame (the tests, before the code)

macOS, Release build, `build/` tree. Jobs went through `cpujob`; the guarded tests are registered only with `-DOPENRENDER_067_RED_TESTS=ON` (the default is OFF and the cache was checked to read OFF at the end of this section).

### T070 (R20, T-b and T-c): the starting behaviour of a frame that stops early

Measured with a throwaway patch (reverted, `git diff` of `src/` empty afterwards) that set `HIDER_BREAK` in `dispatchReyes` after the first bucket and moved the photon pass's cursor to its last 1000 photons, selected by an environment variable, with scenes of 64 x 64 and 20000 photons, driven by a `cmake -P` script under `cpujob`:

| Case | Result |
|---|---|
| reyes, zbuffer, raytrace, 1 and 4 threads, a TIFF display, stopped after the first bucket | status 0, no crash; a 389-byte TIFF (header only, no strips; a full run is 4567 bytes) |
| photon, 1 and 4 threads, stopped near the start | status 0, no file (the photon hider starts no display) |
| deep shadow (`tsm`, reyes, bucket 16, 64 x 64), 1 and 4 threads, stopped after the first bucket | status 0, 17283 bytes (a full run is 455091) |
| a PNG display, stopped after the first bucket (R10) | `libpng error: No IDATs written into file`, then `Subprocess aborted`: SIGABRT, a 64-byte file left (a full PNG is 3883 bytes) |

So no hider's or display's destructor was unsafe after an early stop (T071's stop was not opened), and the starting behaviour has the one defect R10 names: the PNG writer aborts when it is closed without rows. The deep shadow index (exception 4) is looked at by the new test `DeepShadow_IndexInitialised`, whose red run below already finds 64 index entries that are neither 0 nor a place in the file.

`-p` with the photon hider prints no progress text, so a photon pass has no in-frame event a test can wait for before phase 8; `MachineInterface_CancelFrame_photon` sends its signal one second into the pass instead (see the question in the report).

### T072 to T080: the fixture, the driver and the tests

| Piece | What it is |
|---|---|
| `tests/machine_interface/fixtures/display_fixture.c` | behaviours `ok`, `fail` (start), `faildata` (the first data call), `slow` (a delay per tile), `hold` (waits for a `release` file at tile N); parameters `started`, `finished`, `release`, `tiles`, `delay` |
| `tests/machine_interface/mi_driver.{h,cpp}` | `onTick`, `SDriverOptions::stdinPipe`, `writeStdin`, `closeStdin` (additions to the phase 1 driver) |
| `tests/machine_interface/test_exit_status.cmake` | two rows for a display that fails at its data call (with and without `FrameBegin`): the carried item of phase 4 |
| `tests/machine_interface/test_cancel.cpp` | `MachineInterface_CancelFrame_{reyes,zbuffer,raytrace,photon}` (1 and 4 threads, SIGINT and SIGTERM), `_CancelParse` (open attribute and motion, solid, object blocks, between frames, inside a nested archive that is a named pipe), `_CancelTwice`, `_CancelAfterLast` (end to end), `_CancelStartup` (a server that accepts and never answers), `_CancelAfterError`, `_CancelImages` (PNG, TIFF, RGBE, OpenEXR; cancelled after the first tile and after 17 tiles of 192), `DeepShadow_IndexInitialised` |
| `tests/machine_interface/test_cancel_rule.cpp` | `MachineInterface_CancelAfterLast_Rule`: links `orender_core`, the real handlers and `finalExitStatus`, six cases each in a child process of its own |

Two facts about the test scenes that were found by running them and are kept in the sources: a second `Display` of a frame needs the name `"+..."`, or it replaces the first; and a scene on standard input is read by flex in blocks of 8 kB (`fread` waits for a full block on a pipe), so a scene on a pipe is followed by comment lines until its statements have been delivered.

### T081: red evidence (the starting code, `-DOPENRENDER_067_RED_TESTS=ON`)

`cmake --build build --target test_cancel test_cancel_rule -- -k`: `test_cancel` builds; `test_cancel_rule` fails to compile (`cancelSignals.h` and `common/cancel.h` do not exist). `ctest -R '^(MachineInterface_Cancel|DeepShadow_IndexInitialised)'`: 12 of 12 fail.

| Test | Why it is red |
|---|---|
| `CancelFrame_{reyes,zbuffer,raytrace}` | the process is ended by the signal (no handler): `signal=2` or `15`, no exit status, the display never finished, the cancelled frame's file does not exist |
| `CancelFrame_photon` | the same, one second into the pass |
| `CancelParse` | the process is ended by the signal in all five cases; the displays are not finished |
| `CancelTwice` | the first signal already ends the process |
| `CancelAfterLast`, `CancelAfterError` | the process is ended by SIGINT instead of exiting 130 |
| `CancelStartup` | both runs are ended by the signal |
| `CancelImages` | the process is ended by the signal; no PNG, TIFF, RGBE or OpenEXR file is finished |
| `DeepShadow_IndexInitialised` | the process is ended by the signal; the file it leaves holds 64 index entries that are neither 0 nor a place in the file |
| `CancelAfterLast_Rule` | not built (the missing headers) |

The three exception tests (`CancelImages`, `DeepShadow_IndexInitialised`, and the PNG case in it) fail on the starting behaviour for this first reason (the signal ends the process); the PNG abort and the undefined index bytes themselves show once the handlers exist and a signal cuts a frame, which the mutations of T091 (remove the PNG change, remove the index initialisation) pin.

The two new rows of `MachineInterface_ExitStatus` are green on arrival (the phase 4 code reports a data-call failure); the mutation that removes the `reportAllDisplaysFailed` call of the data path fails exactly those two rows (`status got 0, wanted 255`, the message missing, no line on stderr), and the restored tree passes `-R '^MachineInterface_ExitStatus$'` again.

### Answers recorded with the approval (2026-12-24)

- **CancelAfterLast, the limit.** The tests cover the rule in-process (`MachineInterface_CancelAfterLast_Rule`: the real handlers, the flag and `finalExitStatus`, a signal just before and just after the read) and, end to end, a signal after the last frame ended while the scene still comes from an open pipe (130). They cannot time a signal between the one read of `cancelSignal()` at the end of the scene input and the exit of the process, so the mutation "read the flag again at the exit" is not caught by any test; the read happens in one place in `orender.cpp` and is reviewed there (T085).
- **`.orenderrc` "read whole" (D3).** There is no test: reading the file is not observable from outside. No message, file or status says whether the file was read to its end, and a start-up that is cut short by a signal still ends with 130 with or without it. `MachineInterface_CancelStartup` tests what is observable: a first signal during start-up starts no frame (130 once the server answers) and a second signal ends the process at once.
- **A cancelled PNG.** It is checked structurally (signature, IHDR of the image's size, an IDAT, IEND last, every chunk inside the file). The byte-identity of a finished PNG against the starting tree is covered by the byte oracle at converge, with no per-platform reference.
- **Self-test rows for the new driver hooks** (`MachineInterface_DriverSelfTest`: `rowTick`, `rowStdinPipe`). Green on arrival (the hooks exist); mutations: with the tick loop disabled both rows fail by the driver's time limit (the tick row and, because the stdin test closes its pipe from a tick, the stdin row too); with `closeStdin` a no-op the stdin row fails by the time limit and the line it expects. Restored: 1 of 1.
- **The photon test checks that no `cancelled.gpm` is left** (the scene names a global map). Data files of a cancelled frame are phase 6's (M1, T104): if the phase 5 code leaves the file, this check is red until then and I will report it as a question and not weaken it.

### T084 to T089: the code (2026-12-24)

| Task | Change |
|---|---|
| T084 | `src/orender/cancelSignals.{h,cpp}` (in `orender_core`): `installCancelHandlers()`, `sigaction` with `SA_RESTART` for SIGINT and SIGTERM; the first signal calls `requestCancel(sig)`, a later one `_exit(128 + sig)` with its own number (an atomic exchange, `requestCancel` and `_exit`: all async-signal-safe) |
| T085 | `src/orender/orender.cpp`: the handlers are installed after the `-r` branch and the stdin check, only when `clientport == 0 && killservers != TRUE`, before the `localChildren` block and before `RiBegin`; `armCancelChecks()` after `RiBegin`; no later scene file is read once a request is set; `cancelSignal()` is read once, at the end of the scene input (O2); after a cut-short parse `riEndOpenBlocks()` runs before `RiEnd()`; the status is `finalExitStatus(signalAtEnd, RiLastError)`. SIGHUP and SIGINFO keep their statistics handler |
| T086 | `rib.y`: at the start of each statement, with a request set, the parser leaves the files a `ReadArchive` stacked (`ribAbandonArchives`, the lexer's end-of-file steps, the stacked file's input saved in `TRibFile::ribIn` in `rib.l`) and accepts; `riberror` is silent once a request is set; `ri.cpp`: `riEndOpenBlocks()` (declared in `rib.h`, which `orender.cpp` already reaches through `ri/parse`), the matching public `Ri...End` for the current block, innermost first, until the block is `RiBegin`'s, compared by block-stack depth (an attribute inside an attribute has the same kind) |
| T087 | `rendererJobs.cpp`: `dispatchReyes` (no-client branch, under `jobMutex`) and `dispatchPhoton` (before each bundle of 1000 photons) set `HIDER_BREAK` and end the work; `renderer.cpp`: `renderFrame()` returns at once when a request is set, as for a refused frame, so `endFrame()` still finishes every started display. The `-P:N` server thread is phase 6 |
| T088 | `file_png.cpp`: when rows are missing at close, `lastSavedLine .. height - 1` are written as zero rows before `png_write_end`; a finished image has none and takes the same path as before |
| T089 | `rendererDisplay.cpp`: `deepShadowIndex = new int[xBuckets * yBuckets * 2]()` |

**Q5 (the deep shadow map's layout, answered with the code).** The file starts with the file resource's own prefix that `ropen` writes (a magic number, the type name `TransparencyShadow` and its length: 43 bytes), then `CDeepShadowHeader` (six ints, two 4 x 4 float matrices: 152 bytes), then the index (`xBuckets * yBuckets` offsets, then as many lengths, offsets absolute in the file). The test had read the header from byte 0; it now finds the type name and reads from the end of it (`xTiles` and `yTiles` are 8 and 8 for 128 x 128 with 16-pixel buckets, as the test expected). The end-of-frame rewrite of the index (`endDisplays`) runs on a cancelled frame (the index of a cut frame has zeros and places).

**Changes to the approved tests, found by running them** (all in `test_cancel.cpp` and the fixture; no threshold widened, nothing disabled; the maintainer is told in the report):

1. `CancelTwice` and `CancelStartup` (second signal): the two signals were sent back to back. A multi-threaded process handles two pending signals on different threads in either order, and the order decides which is "first" (130 got where 143 was wanted). The second signal is now sent 200 ms after the first (`kSecondSignalDelay`; the delay is a stimulus, not an assertion).
2. `CancelStartup` (first signal): the server hung up (`close`) to end start-up. That is a failed start-up (`-s` then ends the program with SIGPIPE on its next write, or 255), not an answer. The server now answers the client's handshake (the RIB file's name, four 32-bit words, `NET_ACK`) and says nothing more; the test asserts that the answer was made, start-up ends, and no frame starts.
3. `DeepShadow_IndexInitialised`: reads the header after the file resource's prefix (Q5 above).
4. `CancelFrame_{reyes,zbuffer,raytrace}`: found by the mutation run. With the dispatcher check removed the three tests still passed (the frame ran to its end, status 130, the file opened): nothing asserted that the frame was cut. The fixture's `finished` file now holds the number of tiles the display received, and the test checks `1 <= received < 192` (the frame's bucket size is set to 16 x 16: 16 x 12 tiles). With the check removed all three fail (`192 of 192 tiles`).
5. `CancelFrame_photon`: no `.gpm` check any more (it moved to phase 6, below); the same scenario with the check is `test_cancel frame photon-gpm`, registered as `MachineInterface_CancelFrame_photon_Gpm` behind `OPENRENDER_067_RED_TESTS` until T099.
6. `CancelFrame_*` print, never assert, the time from the first signal to the end of the process (T090).

**The `.gpm` check (maintainer's answer: if red after the phase 5 code, move it to phase 6, T099).** With the phase 5 code the photon pass ends with 130 or 143 and `cancelled.gpm` is left on disk (measured: the four photon runs failed only that check). The rule that a cancelled frame writes no data file is M1 (T104). The check is not weakened: it is the same assertion in the same scene, in a second registration (`MachineInterface_CancelFrame_photon_Gpm`) that is guarded and red until T104; the T099 line of `tasks.md` records the carry.

### T091: build and run (macOS, cpujob, `OPENRENDER_067_RED_TESTS` OFF)

The tests left the guard (the block of `tests/machine_interface/CMakeLists.txt` is now registered outright, except `MachineInterface_CancelFrame_photon_Gpm`). `cmake --build build --config Release -j4`: exit 0, no warning of ours. `ctest -L '^machine_interface$'`: **25 of 25 passed** (the 14 of phases 1 to 4 and the 11 of this phase: `CancelFrame_{reyes,zbuffer,raytrace,photon}`, `CancelParse`, `CancelTwice`, `CancelAfterLast`, `CancelAfterLast_Rule`, `CancelStartup`, `CancelAfterError`, `CancelImages`, `DeepShadow_IndexInitialised`). `--repeat until-fail:100` (`-j2`) passed for `CancelFrame_{reyes,zbuffer,raytrace}`, `CancelParse`, `CancelTwice`, `CancelAfterLast`, `CancelAfterLast_Rule`, `CancelStartup`, `CancelAfterError`, `CancelImages` and `DeepShadow_IndexInitialised`; `CancelFrame_photon` (9 s a run) passed `until-fail:10`. Existing, unchanged: `-L '^version$|^libshader$'` 49 of 49, `-R 'RibParse_'` 3 of 3, `-L '^common$'` 34 of 34.

**Mutations** (each one patched, rebuilt, run, reverted; the tree was compared with a copy taken before the first mutation and a final rebuild passed 25 of 25):

| Mutation | Result |
|---|---|
| remove the checks in `dispatchReyes` and `dispatchPhoton` | `CancelFrame_{reyes,zbuffer,raytrace}` fail in all four runs each (`192 of 192 tiles reached the display`); `CancelFrame_photon` fails in all four runs (the pass is never cut: the 20 s limit, killed) |
| `requestCancel(SIGINT)` for every signal (130 for both) | `CancelFrame_reyes` SIGTERM runs (got 130, wanted 143) and `CancelAfterLast_Rule` `before_sigterm` fail |
| no `riEndOpenBlocks()` | `CancelParse`: the four cases with an open block fail (displays not finished, "Bad scope for RiEnd") |
| a second signal ignored | `CancelTwice` and `CancelStartup` (second signal) fail by the time limit (status -1) |
| no `armCancelChecks()` | `CancelStartup`: "no frame started" fails |
| the status prefers 255 to the signal | `CancelAfterError`: got 255, wanted 130 |
| the PNG change removed (the starting `file_png.cpp`) | `CancelImages`: the PNG runs end by SIGABRT, no abort allowed, the file does not open |
| the index not initialised | `DeepShadow_IndexInitialised`: 63 and 60 index entries that are neither 0 nor a place in the file, and the unreached tile check |
| `CancelAfterLast`: read the signal again at exit | not testable (stated in the answers above): a signal between the read and `RiEnd` cannot be timed from outside |

Exceptions 2, 3 and 4 of FR-001 each have a test that fails on the starting behaviour: the PNG close (`CancelImages`, a SIGABRT and a file that does not open without the change), the deep shadow index (`DeepShadow_IndexInitialised`, undefined bytes without the initialisation) and the cancellation exit (`CancelFrame_*`, 130 and 143 only with the handlers).

### T090: the first signal to the end of the process (R20 T-f; macOS, inside cpujob; recorded, never asserted)

The cancelled frame of `CancelFrame_<hider>` is 256 x 192 with 16 x 16 buckets and a display that takes 25 ms a tile; the signal comes when the display has received its first tile. From the signal to the end of the process: reyes, zbuffer and raytrace **0.03 to 0.06 s** at 1 and 4 threads (the display received 1 tile at -t:1 and 4 at -t:4 of 192: the buckets in progress finish, none starts). The photon pass (50 million photons, a bundle of 1000 at a time): **0.65 s** at -t:1 and **1.3 to 2.5 s** at -t:4. The time is the cost of the bucket or bundle in progress; a scene whose buckets take longer takes longer, and no document promises a figure.

### T092: the architecture label

`ctest --test-dir build -L architecture -j4`: **51 of 51 passed**. `Common_StateOwnership` (not in that label) passed on its own: the six cancel symbols are defined once, by `libRIBCommon`. No allowlist, residual-list, metrics-baseline or domain-map line changed.

### The end of phase 5

`OPENRENDER_067_RED_TESTS` is OFF in the cache; no throwaway patch is applied; everything is staged and nothing is committed. A job of mine was started once with a plain `&` (the mutation script of the test-writing step, `selftest.sh`); each build and test step inside it went through `cpujob`.

## Phase 6: cancellation at the edges (the tests, before the code)

### T094 (R20, T-d): what a `-P:2` child does when the parent goes, and what it leaves behind

Throwaway measurement (not staged), inside cpujob, on the phase 5 tree: a raytrace frame of 256 x 192 with 16 x 16 buckets and a display that takes 40 ms a tile, `orender -t:1 -P:2` (the two children are `orender -q -c <port> <rib>`, in the parent's process group), `TMPDIR` in a directory of its own.

| What is done | What follows |
|---|---|
| `SIGKILL` to the parent | both children end by themselves within 4 s, each printing `Connection broken` (end of file on the socket); the temporary directory is empty |
| `SIGKILL` to one child | the parent ends with 255 and `Connection broken`; no child is left; the temporary directory is empty |
| `SIGINT` to the whole group (a terminal's Ctrl-C) | the parent ends with **255** and `Connection broken`, not 130: the children die of the same signal under it; no process is left; the temporary directory is empty |
| `SIGINT` to the parent alone | 130; the display finished; no child left 4 s later; no `Connection broken` |

Result: a local `-P:N` child finds the scene and its files where the parent finds them, so it downloads nothing and **leaves nothing in the temporary directory**; the parent therefore removes no file after a cancel. A parent that is gone ends its children by end of file (R18's reading is right); the case to fix is the group's signal (the red `CancelSubprocesses` rows).

### T095 to T099: the tests (new file, no existing test edited)

`tests/machine_interface/test_cancel_edges.cpp` (a new program; `test_cancel.cpp` is not touched), registered through `mi_edge_test` inside `if(OPENRENDER_067_RED_TESTS)` (the tests leave the guard at T105; so does `MachineInterface_CancelFrame_photon_Gpm`, which T099 says moves out now: outside the guard it would turn CI red before T104).

| Test | What it checks | Mutation planned (T105) |
|---|---|---|
| `MachineInterface_CancelStdin` | the scene comes from a pipe the driver keeps open, plain, gzip and (maintainer's addition) by a `|3` stream (a shell moves the pipe to descriptor 3 and gives the program no standard input); the frame ends; the program waits for the next statement; `SIGINT` gives 130 at once (nothing more is written, the pipe stays open) | keep `SA_RESTART` in the read scope |
| `MachineInterface_CancelSubprocesses` | `-P:2` raytrace; `SIGINT` and `SIGTERM`, each to the parent alone and to the whole group of the driver: 130 or 143, the display finished, three processes in the group while it runs and none after, no `Connection broken` | do not ignore the signal in the `-c` child |
| `MachineInterface_IgnoredSignals` | `sh -c "trap '' INT TERM; exec orender ..."` (an ignored disposition survives `exec`), both signals sent while a frame is in progress: status 0, all 192 tiles, the next frame written | install the handlers always |
| `MachineInterface_CancelDataFiles` | photon map, irradiance cache and point cloud, deep shadow map, baked shadow map: a control run first (the files exist, the shadow map is tiled), then a cancelled second frame: no file of the second frame (the shadow map not baked and no attempt to read the cut image; the deep shadow file deleted), the first frame's files kept, an older file of the cancelled frame's name byte-identical | drop one check |
| `MachineInterface_CancelFrame_<hider>_Data` (reyes, zbuffer, raytrace, photon) | -t:1 and -t:4, `SIGINT` and `SIGTERM`: no irradiance cache, no point cloud, no baked shadow map (a shadow-map frame of its own), no `.gpm`; the image of the cancelled frame is kept; for photon the file of the finished frame before it is kept | skip the check in one destructor |

Two facts found while writing them: a frame whose **first display is not the shadow display** makes no shadow map (the shadow display after a `file` display writes only the display's own file), so the shadow-map case is a frame of its own with the `shadow` display first and the test display after it; and a stale `started*` marker of an earlier run in the same directory would send the signal at once, so a run removes the markers first.

### T100: red evidence (macOS, `OPENRENDER_067_RED_TESTS=ON`, the phase 5 code)

All eight fail, for the reasons the phase's code must remove:

| Test | Result on the phase 5 tree |
|---|---|
| `CancelStdin` | all three runs (plain, gzip, `|3`) time out at 25 s and the child is killed: the read restarts after the signal (12 of 25 checks fail) |
| `CancelSubprocesses` | the two group rows end 255 with `Connection broken` (the parent-alone rows pass: they are the control) |
| `IgnoredSignals` | status 130 after the first signal; the handlers replace the inherited "ignored" |
| `CancelDataFiles` | `two.gpm`, `two.icache`, the point cloud and `two.tsm` of the cancelled frame exist or were rewritten; the cut shadow map is baked (`Failed to read the source image "./two.shd"`); the control rows (every file written by a finished frame, the shadow map tiled) pass |
| `CancelFrame_reyes_Data`, `_zbuffer_`, `_raytrace_` | the icache and the point cloud exist, the shadow map is baked (the stderr line above), 8 of 72 checks fail in each |
| `CancelFrame_photon_Data` | `two.gpm` exists after a cancelled pass, 4 of 36 |

`MachineInterface_CancelFrame_photon_Gpm` (phase 5, same guard) is red for the same reason.

### T095 addition: the `|3` row

Maintainer's addition: `CancelStdin` has a third run, the scene on a `|3` stream (`sh -c 'exec orender ... "|3" 3<&0 </dev/null'`: the pipe is descriptor 3 and the program has no standard input), cancelled while waiting for the next statement. Red on the phase 5 tree with the other two: 12 of 25 checks fail, each run times out at 25 s.

## Phase 6: the code (T101 to T104), green

- **T101** `CInterruptibleRead` (`src/common/cancel.cpp`): when the checks are armed it takes `SA_RESTART` off the SIGINT and SIGTERM actions for the length of the scope and puts the saved actions back; it does nothing for an action that is default, ignored or not restartable. `YY_INPUT` (`rib.l`) runs `gzread` inside the scope, reads nothing when a request is already set, and takes a failed read with a request set as the end of the input (no `ribInputFailed`). The same function reads standard input (`-`), a `|fd` stream and a file, so one place covers all three. zlib's `gz_load` ends a blocked read with an error on EINTR, which `gzread` returns as -1. The scope has one narrow window (a signal between the flag test and the `read` call finds nothing to interrupt): the second signal ends the process (D3).
- **T102** `-P:N`: a `-c` client ignores SIGINT and SIGTERM (before `rndrc`); the parent keeps the process ids of the children (`localServerPids`); `serverThread` treats a request as "no bucket left", so the `NET_FINISH_FRAME` exchange ends the frame; after `RiEnd`, a cancelled render sends SIGKILL to the children and waits (`ECHILD` counts as done). The children get no `--events`: their argument list is built by hand and still is. `-r` and `-k` are unchanged (M3). `-s`: the same `serverThread` path.
- **T103** `installCancelHandlers`: an action that is "ignored" stays ignored.
- **T104** M1: `CRenderer::frameCutByCancel`, decided in the dispatchers (`dispatchReyes`: a request with fewer buckets handed out than `xBuckets * yBuckets`; `dispatchPhoton`: photons left; `serverThread`: the same count) and in `renderFrame` (a request before the frame starts), read once when the render threads are joined (`setDiscardFrameData`), cleared by `beginFrame`. The photon hider's destructor, `~CIrradianceCache`, `~CPointCloud` skip the write; `endDisplays` bakes no shadow map and deletes the deep shadow file after its index is written. A request that comes after the last bucket was handed out is not a cut: the frame's files are written.

Green on macOS (`OPENRENDER_067_RED_TESTS` OFF): `-L '^machine_interface$'` 33 of 34; `-L architecture` 51 of 51; `Common_StateOwnership` 1 of 1; `-L gi_split` 11 of 11, `-L texture_tile` 22 of 22, `-L '^version$'` 1 of 1. Linux (GCC 13, `-Werror`, no warning): `-L '^machine_interface$'` 33 of 34. The one failure on both is `DeepShadow_IndexInitialised` (see the report: M1 deletes the file that test reads). One run of `CancelFrame_photon_Gpm` at -j2 on macOS failed its "first frame's file is unchanged" check and passed six times in a row afterwards; the test snapshots `f1.tif` when the file first exists, which a loaded machine can catch while the display is still writing it.

### T105: the mutations (macOS, each built, run, restored byte-exact with `cmp`, then the tree rebuilt)

| Mutation | Test | Result |
|---|---|---|
| T095: keep `SA_RESTART` in `CInterruptibleRead` (the line `sa_flags &= ~SA_RESTART` removed) | `CancelStdin` | fails (75 s: all three runs time out) |
| T096: a `-c` child does not ignore SIGINT and SIGTERM | `CancelSubprocesses` | fails (the group rows end 255 with `Connection broken`) |
| T098: the handlers are installed over an "ignored" action | `IgnoredSignals` | fails (130 after the first signal) |
| T097/T099: the photon hider's destructor writes the map whatever the discard flag says | `CancelDataFiles`, `CancelFrame_photon_Data`, `CancelFrame_photon_Gpm` | all three fail |

### Edits of two approved tests (maintainer, 2026-12-25)

- **`DeepShadow_IndexInitialised`** (`test_cancel.cpp`, `runDeepShadow`) now checks that the cancelled frame leaves no `map.tsm`. Why the index bytes are no longer observable: T104 (M1) deletes the deep shadow file of a cancelled frame after `endDisplays()` has written the index and closed it, and the map of a frame that was not cut is complete, so no run leaves a partly written index to read. The initialisation of the index (FR-001 exception 4) stays in the code and is the reason the file that is deleted is well formed when it is closed; the check that its unreached tiles read zero is gone with the file. The helpers for it (the tiles-across and tiles-down reads, the tile loop) were removed from the test; the end-to-end check of the cancelled-frame status stays.
- **`CancelFrame_photon_Gpm`** (the photon case of `runFrame`) took its snapshot of `f1.tif` as soon as the file existed, which a loaded machine can catch while the display is still writing it (one failure in a run at -j2). The first frame of the photon case now carries a test display of its own (markers `started1`, `finished1`, behaviour `ok`, listed after the file display), and the snapshot is taken after `finished1` exists. The check itself ("the first frame's file is unchanged") is as it was. `--repeat until-fail:20 -j2` of the four tests that run a cancelled frame under load (`CancelFrame_photon_Gpm`, `CancelFrame_{reyes,zbuffer,raytrace}_Data`): 80 of 80 passes.

### The end of phase 6 (after the two test edits and the mutations)

macOS: `-L '^machine_interface$'` **34 of 34**, `-L architecture` **51 of 51** (earlier in the phase: `Common_StateOwnership` 1 of 1, `-L gi_split` 11 of 11, `-L texture_tile` 22 of 22, `-L '^version$'` 1 of 1). The Linux validation host (GCC 13, `-Werror`, full build with no warning): `-L '^machine_interface$'` **34 of 34**. `OPENRENDER_067_RED_TESTS` is OFF; the tests of this phase are registered outright. No allowlist, residual-list, metrics-baseline or domain-map line changed.

## Phase 7: the event stream, diagnostics and the end of the session

### T108 to T117: the tests, before the code

Eight new tests and one new schema copy; no existing test, reference or fixture was edited. `DEVNOTES_DETAILS/machine-interface/events.schema.json` is a byte copy of `contracts/schema/events.schema.json` (`cmp`). The tests, all registered inside `OPENRENDER_067_RED_TESTS` until T123: `MachineInterface_Diagnostics` (in-process, one fork for each case C1 to C9 plus an information message and a report outside any RIB, under the print, ignore and abort handlers; the observer and the handler get the same reports), `MachineInterface_ArgumentDiagnostics` (23 command-line rows of the table of `contracts/events.md`), `MachineInterface_SevereEnd`, `MachineInterface_Destinations`, `MachineInterface_NoChildEvents`, `MachineInterface_Interleave` (8 writer threads and 4 noise threads, to `-` and to a pipe), `MachineInterface_StatsSignal` (up to 600 `SIGHUP` while 4000 diagnostics are written), `MachineInterface_Diagnostics_Cli` (C10) and `MachineInterface_UsageErrors_events` (a `.cmake` test).

Red evidence (macOS, cpujob, the starting code of the phase, `OPENRENDER_067_RED_TESTS=ON`): `test_diagnostics` and `test_interleave` did not compile (`'diagnosticObserver.h' file not found`); the others ran and failed because `--events` was an unknown option: `ArgumentDiagnostics` 42 of 94 checks, `SevereEnd` 12 of 25, `Destinations` 22 of 47, `NoChildEvents` 5 of 6, `StatsSignal` 3 of 7, `Diagnostics_Cli` 4 of 6, `UsageErrors_events` 36 of 75. The Linux validation host (GCC 13, `-Werror`) compiled `test_events` red as well.

Answers recorded with the approval (2026-12-25): the row "an integer above 2^53 arrives whole" of `Destinations` moves to T131 (the stats events of phase 8; no phase 7 event carries such a number); `ErrorHandler "abort"` on a render thread, triggered by a missing texture, is enough for the severe error on a render thread; two message sites have no test row: `-r` with `-P` or `-s` (unreachable with `--events`: `-r --events` is already a usage error) and "Failed to launch subprocesses" (cannot be provoked); the test names `MachineInterface_Interleave`, `MachineInterface_Diagnostics_Cli` and (phase 8) `MachineInterface_Interleave_Render` stay; if the SIGPIPE bug (#460) forces a change of the `SevereEnd` row "a signal followed by a severe error" it is reported before it is changed (it was not needed); a mutation the timing cannot see is reported as such.

### T118 to T122: the code

- **T118** `src/ri/parse/diagnosticObserver.h`: `SDiagnosticReport`, `IDiagnosticObserver`, `installDiagnosticObserver`/`diagnosticObserver` (an atomic pointer, release and acquire), `rieCodeName`, `rieSeverityName`, and `rieCodeFor`/`rieSeverityFor` (the two translation functions of `error.cpp`, no longer `static`: the pre-context sink of `orender` uses them). The observer is in the Scene Interface, so no allowlist line.
- **T119** `CRendererContext::RiError`: the observer is called with the code, severity, text and the file and line of the prefix just before the handler, for every report that is not `RIE_LOG`, whatever the handler is (`print`, `ignore`, `abort`).
- **T120** `src/orender/eventStream.{h,cpp}`: `CEventStream`, a leaked singleton in `orender_core`: states closed, held, open, ended, failed; one mutex and one whole-line `write` loop; `-` duplicates stderr (and holds `flockfile(stderr)` while it writes), `fd:N` is checked with `fcntl(F_GETFD)` and duplicated with close-on-exec (the original descriptor above 2 is made close-on-exec too), a path is opened `O_CREAT | O_TRUNC`, mode 0666; SIGPIPE, SIGHUP and SIGINFO are blocked in the writing thread, an EPIPE takes its pending SIGPIPE with `sigwait`; a first failed open or write prints one line that names the event stream and drops every later event; a forked child writes nothing (owner process id); reports with `RIE_STATS`, `RIE_PROGRESS` and `RIE_LOG` are dropped before the lock is asked for; JSON from `CJsonWriter`, built outside the lock. `session` carries `build` from `collectBuildInfo()`, the new function of `capabilities.{h,cpp}` that the capability report's `collectBuild` now shares (the two objects are the same code).
- **T121** `orender.cpp`: `--events <dest>`; the options loop holds the diagnostics; `session` is written after the check that can drop `-t:N`; every exit goes through `orenderExit`, which records the status; an `atexit` function (registered after `exitFunction`, so it runs before it) writes `session` and the held diagnostics for a process that ended inside the loop (`threads` null) and `session_end` for every end; a first signal followed by a severe error writes `session_end` with 128 + the signal, flushes both streams and calls `_exit`; a process-wide `CStartupSink` (only with `--events`) reports to the stream and then applies the default rules, so a report raised while the renderer starts (C10) reaches the stream; the `-c` children are not given the option. Every message of the command line goes through `argDiagnostic`, which prints the text as before (with `-q` as before) and sends the event with the code and severity of the table D7.
- **T122** the `--events <dest>` line of `--help` (after `-x`, before `--capabilities`), the block of phase 7 of `reference/help-additions.txt`, and the option, the destinations and the warning about `fd:1` in `man/orender.1`.

The wording of the new texts of `--events` (the tests match only the option name): `Was expecting a destination after --events`, `--events can be given only once`, `Cannot read the destination '<d>' of --events: use -, fd:<number> or a file name`, `--events cannot be used with -r` (or `-c`, `-k`), `--capabilities does not take --events`; a destination that cannot be used: `Cannot use '<d>' for the event stream: <reason>`, a write that fails: `Cannot write the event stream: <reason>`.

One behaviour is unchanged on purpose: with `-q`, `-s`/`-c` and a scene from standard input still go on (the text was never an error there); with `-q` and `-P:N` the run ended with status 1 at "Cannot find RIB file '-'", and now ends with status 1 at the standard-input message, whose event is sent (one event, as the test row expects).

### T123: build, green and mutations

Linux validation host (GCC 13, `-Werror`, no warning), `-L '^machine_interface$'` with the eight tests as approved: 39 of 43 passed. Four tests failed for faults of the tests, not of the code. The maintainer approved all seven fixes below on 2026-12-25 (and the `infoCallback` signature fix); they are applied, and `-L '^machine_interface$'` is then 43 of 43 on the Linux validation host:

| Test | Fault of the test | Proposed edit | With it |
|---|---|---|---|
| `Diagnostics` | C1 expects the text `Foo`; the parser's message is `RIB Parse error` and stops the read | the expected text of C1 is `RIB Parse error` | 3 checks green |
| `Diagnostics` | C8: the polygon lies in the plane y = 0 and is seen edge on, so nothing is shaded and no texture is looked up | C8 uses a polygon in the plane z = 1 | green |
| `Diagnostics` | "info while a RIB is read": the scene has `##...`; the callback is called for `#!...` only (`RIB_STRUCTURE_COMMENT`) | the scene line is `#!an information message here` | green |
| `Destinations` | the old content is gone: `content.find('x')` finds the x of `"exit"` in `session_end` | `content.find("xxxx")` | green |
| `Destinations` | a message of 100000 characters: the engine cuts every message at `OS_MAX_PATH_LENGTH` (512 bytes, newline included) in `dispatch()` before any handler or observer sees it, so no path gives such a message | a name of 5000 characters; the diagnostic holds it exactly as the handler printed it (511 characters, no newline); D11's no-limit rule is the writer's, which cuts nothing | green |
| `StatsSignal` | the scene is `Foo0`, `Foo1`, ...: the first unknown request is a parse error that ends the read, so the scene gives 1 diagnostic, not 4000 | 4000 lines `Surface "no_such_shader_067_<i>"` (one error each, parse goes on) | green (4000 diagnostics, 600 SIGHUP) |
| `UsageErrors_events` | an empty argument is dropped when a CMake list is expanded, so `--events ""` was never given | `run_in` starts the program through `sh -c`, which puts the empty argument back | green |

Mutations (the Linux validation host, each built with its target, run, restored byte-exact with `cmp`, the tree rebuilt; a mutation whose build failed is not counted):

| Mutation | Test | Result |
|---|---|---|
| M1 SIGPIPE unblocked at once after it was blocked | `Destinations` | fails |
| M2c the `-P` children are given `--events fd:3`, `--events` does not refuse `-c` and the original descriptor stays inheritable | `NoChildEvents` | fails |
| M2a the `-P` children are given `--events fd:3` | `NoChildEvents` | fails (the children end 1; the parent waits 4 s and ends 1) |
| M2 the original descriptor stays inheritable, children as before | `NoChildEvents` | **not caught**: the children end before the parent, so the pipe still closes; the test sees no difference. M2c is the mutation that matters |
| M3 no lock in `report()` and the line written in 8-byte pieces | `Interleave` | fails |
| M4 SIGHUP not blocked while the lock is held | `StatsSignal` | **cannot be observed any more**: since the stats-signal fix (section "The statistics signal" below) the handler takes no lock and writes no event; the writer's block of SIGHUP and SIGINFO stays, harmless |
| M5 an empty destination is accepted | `UsageErrors_events` | fails |
| M6 a second `--events` is accepted | `UsageErrors_events` | fails |
| M7 `RiError` does not call the observer | `Diagnostics`, `SevereEnd` | both fail (`Diagnostics_Cli` passes: its report comes through the start-up sink) |
| M8 the held diagnostics are written in reverse | `ArgumentDiagnostics` | fails |
| M9 no function at exit | `ArgumentDiagnostics`, `SevereEnd` | both fail |
| M10 a signal then a severe error keeps 255 | `SevereEnd` | fails |
| M11 `-q` also prints the unknown option | `ArgumentDiagnostics` | fails |
| M12 `--capabilities` with `--events` is accepted | `UsageErrors_events` | fails |
| M13 `--events` with `-r`, `-c`, `-k` is accepted | `UsageErrors_events` | fails |

The signal-then-severe row of `SevereEnd` passed as written: the fake server's close after the client sent its file name is enough, and #460 did not interfere. Also green on the Linux validation host: `RibParse_*` (3 of 3), `-L '^version$'` (1 of 1), `-L registry`.

An observation for the report: the `session` event of `orender` with `--events -` shows the stream and the text interleaved on stderr, as the man page says.

### Approved edits applied, the writer-level long message, and two decisions

- The seven fixes of the table above are in `test_diagnostics.cpp`, `test_events.cpp` and `test_usage_errors_events.cmake`, together with the `infoCallback` signature fix.
- **Added at the maintainer's request:** `MachineInterface_Interleave` has one more child (`long`) that sends one diagnostic of 100000 characters through `CEventStream::report` to a pipe; the parent checks three lines (session, diagnostic, session_end) and that the message holds all 100000 characters, newline included. This is the writer's own property (D11), since the engine cuts a message at 512 bytes before any handler. Red evidence: the mutation M14 (the writer cuts a message at 4096 characters) makes `MachineInterface_Interleave` fail; with the code as written the test passes. Linux validation host: `-L '^machine_interface$'` 43 of 43, no warning at GCC 13 `-Werror`.
- **`-q` and standard input (decision of the maintainer, 2026-12-25: keep the old rule).** With `-q`, `-s` and `-c` with a scene on standard input carry on, with no event and no exit; `-q -P:N` with standard input still exits 1, now with the STDIN event (`RIE_CONSISTENCY`) and no text.
- **Mutation M4 ("SIGHUP is not blocked while the lock is held") can no longer be observed:** the signal handler of the statistics report takes no lock and writes no event (see "The statistics signal"), so no signal can meet the writer's lock. The writer still blocks SIGHUP and SIGINFO while it writes (kept: harmless); no later phase needs a test for it. The other uncaught mutation (the original `fd:N` stays inheritable, alone) is covered by the combined mutation M2c.
- Pending: the macOS build, the macOS phase labels (`-L '^machine_interface$'`, `-L '^version$'`, `-L registry`, `RibParse_*`) and `-L architecture` wait for the maintainer's "timing done" for spec 063's Mac timing run; T123 and T124 are ticked when they have run.

### macOS results (2026-12-25, cpujob, Release build, no warning of ours; `OPENRENDER_067_RED_TESTS=OFF`)

First run, before the two corrections below: `-L '^machine_interface$'` 38 of 43 (the five failures are the three findings that follow), `RibParse_*` 3 of 3, `-L '^version$'` 1 of 1, `-L registry` 24 of 24, `-L architecture` 51 of 51.

Three findings, two corrected:

1. **`session.threads` was null on macOS** (corrected in `orender.cpp`). `osAvailableCPUs()` answers -1 on macOS (its `sysctl` test is inverted: it returns `ncpu` only when the call failed), and `COptions` then takes `DEFAULT_NUM_THREADS`. `threadsInEffect()` now applies the same rule (`ri/core/ri_config.h`), so the `session` event carries the number the renderer uses. `osAvailableCPUs()` itself is not changed (filed: #474).
2. **The damaged gzip fixture of the approved tests did not fail on macOS** (corrected in the tests, new header `tests/machine_interface/mi_damaged_gzip.h`, used by `test_events.cpp` and `test_diagnostics.cpp`). The header plus sixteen 0xff bytes is an error to the Linux zlib at once, but on macOS `gzread` answers 0 without an error and the scene is read as empty (status 0, no message; damage at the start of the stream behaves the same on macOS, as T056 found). The fixture is now the 359 bytes of `gzip -n` of `scenes/one_frame.rib` with eight bytes of 0xff at half the file, the damage T056 used; `gzip -t` rejects it. The macOS failures of `SevereEnd` (severe on the main thread), `Diagnostics` C9 and the dependent `session.threads` checks are gone with the two corrections: `-L '^machine_interface$'` is 42 of 43, `-L architecture` 51 of 51, `RibParse_*`, `-L '^version$'`, `-L registry` as before.
3. **`MachineInterface_StatsSignal` fails on macOS in 7 of 10 runs (corrected afterwards: see "The statistics signal" at the end).** The program ends with SIGKILL after about 400 of the 4000 diagnostics. The crash report shows `os_unfair_lock_recursive_abort` in `localeconv_l` called from `vsnprintf`, from `info()`, from `CStats::printStats()`, from `_sigtramp`, with the interrupted frames below it `localeconv_l`, `__vfprintf`, `vsnprintf`, `snprintf`: `printStatsHandler` formats text in the signal handler, and macOS's C library takes a non-recursive lock inside `vsnprintf`, so a SIGHUP that lands inside the main thread's own `snprintf` aborts the process. The handler is the existing one (`stats.cpp:37`; `plan.md` says "`printStats` is not changed"), not the code of this phase; the event writer is not in the stack (it blocks SIGHUP while it holds its lock, and stats reports are dropped before the lock). Linux (glibc) survives it: 600 SIGHUP and 4000 diagnostics, 43 of 43. T123 stayed unticked until that fix.

Not run on macOS in this phase: the mutations (run on the Linux validation host, above). The Linux validation host was unreachable when the two corrections were made, so they have not been rebuilt or run there yet.

## The statistics signal (T123, decision of the maintainer, 2026-12-25)

`printStats` now runs from a thread, not from the signal handler. This reverses the sentence of `plan.md` "`printStats` is not changed": its body is still unedited, but the existing handler (`stats.cpp:37`) formatted text inside the handler, which macOS's C library does not survive (finding 3 above).

- **Handler.** `printStatsHandler` saves `errno`, writes one byte to a self-pipe with `write()` (async-signal-safe) and restores `errno`. It writes only in the process that started the thread (`getpid() == statsOwner`).
- **Thread.** `startStatsSignalThread()` (declared in `stats.h`, empty on `_WINDOWS`; `orender` calls it from `installStatsSignals()`, which replaces the three identical `signal(SIGHUP/SIGINFO, printStatsHandler)` blocks and keeps their install points) creates the pipe (both ends close-on-exec, the write end non-blocking) and one pthread, created with every signal blocked so SIGINT and SIGTERM stay with the scene-reading thread. The thread reads up to 256 bytes at a time and prints ONE `stats.printStats(3)` for a batch of requests (a burst of signals is one report). `atexit(stopStatsSignalThread)` writes `q` and joins.
- **Why a thread and not a flag read at a safe point:** a flag needs polling in the parse loop and in every hider (a report would come late during a long bucket). The phase 8 `stats` event is built in `endFrame()` from `CStats::forEachQuantity` and does not depend on the signal; a signal only prints text, from an ordinary thread.
- **A forked child never joins the parent's thread (maintainer's addition).** In the `-P:N` path a failed `execvp` makes the child leave through `atexit(stopStatsSignalThread)`, with no thread to join. Chosen: record the pid that started the thread (`statsOwner = getpid()`), and `stopStatsSignalThread` does nothing when `getpid() != statsOwner`. Instead of `_exit` after the failed exec, because the guard covers every fork-without-exec path and any later fork, keeps the child's other `atexit` functions (`exitFunction`, the event stream's) running as before, and also stops a child's stray SIGHUP from waking the parent's printer through the shared pipe (the handler writes only in the owner). `_exit` would fix that one site only and would skip those functions.
- **Consequence for the report.** The lines of a statistics report can interleave line by line with other diagnostics (the thread prints while the render continues), each line whole (every line is one `info()` call). Nothing relies on the report being contiguous.
- **Consequence for the writer.** The event writer's block of SIGHUP and SIGINFO while it holds its lock is kept; mutation M4 can no longer be observed (the handler takes no lock).

Evidence (macOS, cpujob, Release):

| Run | Result |
| --- | --- |
| Before the fix (the handler formats text) | `MachineInterface_StatsSignal` failed 7 of 10 (SIGKILL; crash report with `os_unfair_lock_recursive_abort` under `printStats` under `_sigtramp`) |
| After the fix, repeated alone | 20 of 20 green |
| After the fix, `-L '^machine_interface$'` | 43 of 43 |
| `RibParse_*` 3 of 3, `-L '^version$'` 1 of 1, `-L registry` 24 of 24, `-L common` 34 of 34 (with `Common_StateOwnership`: `stats.cpp` is in `libRIBCommon`), `-L architecture` 51 of 51 (no allowlist, metrics or domain-map line) | green |
| Mutation: the handler calls `stats.printStats(3)` again (the old code) | `StatsSignal` fails 8 of 10; restored byte for byte (`cmp`), 10 of 10 green again |

The Linux validation host (GCC 13, `-Werror`, built with the fix and the two macOS corrections): `MachineInterface_StatsSignal` 10 of 10, `-L '^machine_interface$'` 43 of 43, `Common_StateOwnership` 1 of 1, `RibParse_*` 3 of 3, `-L '^version$'` 1 of 1, `-L registry` 24 of 24, `-L architecture` 51 of 51.

## Phase 8: frames, progress and statistics (T126 to T139)

The CLAUDE.md followed is the worktree's `## Spec-kit agent rules`. macOS only; the Linux validation host is not used per phase.

**What was built.**

- `src/ri/render/frameObserver.{h,cpp}`: `IFrameObserver` (`frameBegin`, `progress`, `stats`, `frameEnd`), the value types of data-model section 3 (`SFrameBegin`, `SFrameDisplay`, `SStatsQuantity` from `common/stats.h`, `SFrameEnd`, `SFrameOutput`, `EFrameStatus`) and an atomic slot (`installFrameObserver`, `frameObserver`). It is compiled into `ribRender` and not into `libRIBVector`.
- `CRenderer`: `numRenderedBuckets` is a `std::atomic<int>` and `commit()` increments it for every bucket (it was incremented only with `-p`), then calls the observer from the render thread; `beginFrame()` calls `frameBegin` after `beginDisplays()`; `endFrame()` calls `stats` and then `frameEnd` after `printStats` and after `endDisplays()` (R6, R8); the status is refused, aborted, cancelled, display-failed or complete in that order; the outputs are the displays that finished with a file or a deep shadow file, never the framebuffer (M5); a path is given only when the file exists.
- `CStats::forEachQuantity` (`stats.{h,cpp}`): the 64 quantities of the contract table and the 11 ratios (absent when the divisor is 0), one place for names and scopes. `printStats` is unchanged.
- `RiSkippedWorldBlocks()` (`parse/rib.h`, `ri.cpp`): counts the world blocks that `-f` leaves out, reset by `RiBegin`; `frame_begin.index` is the block's number in the process, so a skipped block still takes its index (decision of the maintainer, written into `contracts/events.md` "Order" and marked as added in phase 8). With `-f 2` on three frames, frame 2 has index 2.
- `CProgressLimiter` and the frame events in `src/orender/eventStream.{h,cpp}` (R9: a count that does not rise is dropped; the last event of a frame, count equals total, is never limited; otherwise 100 ms between two progress events, the clock being the process's); a diagnostic carries `index` and `frame` while a frame is open (between `frame_begin` and `frame_end`, D8). The observer is installed only with `--events`.
- `F_SETNOSIGPIPE` on the event descriptor (macOS): a write to a pipe whose reader has gone raises SIGPIPE for the process, not for the writing thread, so the writer's mask did not keep a render thread's progress write from ending the process (`MachineInterface_Destinations_Stream` found it; Linux sends the signal to the writing thread, where the mask and `sigwait` take it).

**Differences from the assumed APIs of the tests.** None in the code's names. Four defects of the approved tests were corrected, each keeping every assertion: `test_frames.cpp` read the boolean `started` through `.text` (`mi_json.h` keeps booleans in `.flag`); the framebuffer display was named `fbwindow` and the driver took it as a file name (`+fbwindow` is the fixture's own naming, no file); the output-file check looked for a file of an output with no path; the "frame 4, an empty world" row ran after three frames, whose session totals (`numRasterGridsCreated`, the splits, the textures and the shading counters are scope `session`) make a divisor non-zero, so the row runs the empty world as the first frame of its own process (`emptyScene()`, the same text and the same assertions; the four-frame run keeps comparing the ratios with the text). The `.tsm` row at `-t:4` stays a size check with a comment citing #413; the `-t:1` row is byte for byte.

**Red evidence (T132, before the code).** 14 of the 16 `test_frames` scenarios failed on their own assertions (no `frame_begin`, no `progress`, no `stats`, no `frame_end`); `MachineInterface_CancelStartup_Stream` and `MachineInterface_CancelTwice_Stream` were already green (they check what phases 5 to 7 deliver: a stream that begins with `session`, no `session_end` after a second signal, no frame event before the first frame); the photon cancel row failed after 160 s; `test_progress` and `test_frames_inproc` did not compile (no `IFrameObserver`, no `CProgressLimiter`).

**Green (macOS, Release, cpujob).**

| Run | Result |
| --- | --- |
| `-L '^machine_interface$'` (all phases) | 63 of 63 |
| the phase 8 tests (Stream_t1, Stream_t4, Stats, Stats_BigInteger, FrameStatus, FrameStatus_Aborted, FrameStatus_AfterStats, SameImage, the four CancelFrame_*_Stream, the five other Cancel*_Stream, Destinations_Stream, Interleave_Render, Progress) | all green; first run 16 of 21, the five failures were the four test defects above and the SIGPIPE defect of the code |
| `-L '^version$'` | 1 of 1 |
| `-L architecture` | 51 of 51 (no allowlist, residual, domain-map or metrics line) |

**Mutations (each seen failing, restored byte for byte, `cmp` 0).**

| Mutation | Failing tests |
| --- | --- |
| A: the limiter also holds back the last progress of a frame (count equals total) | Stream_t1, Stream_t4, Progress, Interleave_Render |
| B: `numGprims` left out of the stats event | Stream_t1, Stream_t4, Stats, Progress (schema: the event no longer fits) |
| C: `overdraw` written as `overDraw` | Stats (the event has no `overdraw`; a name outside the schema) |
| D: `endDisplays()` after `frame_end` | Stream_t1, FrameStatus (the outputs are missing, the finished marker) |
| E: `frame_begin.threads` one more than the threads asked for | Stream_t1, Stream_t4 |
| F: `session_end` not written | Stream_t1, Progress, CancelFrame_reyes_Stream, CancelStartup_Stream |
| G: the second signal does not end the process | CancelTwice_Stream (timeout after 15 s, status -1) |
| H: `stats` sent after `frame_end` | Stream_t1, Stream_t4, Stats, FrameStatus, FrameStatus_Aborted |
| J: the event writer closes the frame at `stats` | FrameStatus_AfterStats |

`CancelStartup_Stream` is caught by F and `CancelTwice_Stream` by G, the two tests that were green before the code.

**Finding, not changed here: #413.** A deep shadow `.tsm` at `-t:4` differs between two runs on master; the test compares its size only and cites #413.

## Phase 9: the close (T140 to T149; the CLAUDE.md text waits at T150)

(2026-12-26, macOS, Apple Silicon. Rules followed: the `## Spec-kit agent rules` section of the worktree's CLAUDE.md.)

**The tests, before the documents (T140 to T142; approved by the maintainer).** Registered behind `OPENRENDER_067_RED_TESTS`; the red build configured with it ON.

- `MachineInterface_SchemaMutation` (`test_schema_mutation.cpp`, 11 instances in `tests/machine_interface/schema_instances/`): green on arrival, 457 checks, 204 mutated copies (a renamed required field of each of the 7 event kinds, the capability report and the 3 shader instances; for `stats` the 64 names of `values.required`), each refused by `mi_schema` with status 1. Mutation evidence: the test run against an altered schema copy fails. With `numGprims` taken out of `values.required` of the events schema: 1 of 455 checks failed ("values.required lists at least the 64 quantities (63)"). With the `required` list of the `frame_end` branch deleted: the frame_end copies are no longer refused and the test fails (5 "type renamed is refused" lines among them). Both runs exited 1 and the schema files themselves were not touched.
- `MachineInterface_DocPaths` and `MachineInterface_DocPaths_Mutation` (`test_doc_paths.cpp`): red because `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` did not exist: 286 checks, 246 failed, every failure about the guide (its existence, the exit-status table "0 rows read", the options, one "names the field" line per schema property, one scope line per stats quantity, "states one schema version (0 distinct)", the three schema titles, the paths). The code side was green: the programs write 1.0.0 (the session event is read from standard error: `-` is stderr), the help table and the man page's EXIT STATUS section equal `exitStatus.h`, the schema files are byte for byte the tests' files, and each of the 5 statuses has a test (the witnesses are the ctest names, `MachineInterface_CancelFrame_` for 130 and 143 by prefix). The `_Mutation` run failed with its control (the unchanged copy) for the same reason.

**The documents (T143 to T147).**

- `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` (new): options, the stream (destinations, order, rules for consumers, every event, the command-line error codes, the 75 stats quantities with scope, unit and meaning, an example), the exit-status table, cancellation, the capability report, `sloinfo --json`, the versions of the schema and the schema subset. It names no spec path and no site page.
- `man/orender.1`: the `--events` entry now names the frame events (`frame_begin`, `progress`, `stats`, `frame_end`) and the guide; the options, the EXIT STATUS section and the signal behaviour were already in. `man/sloinfo.1` already has `--json`, `--rslo`, `--slo` and the no-file behaviour: nothing to change.
- `DEVNOTES_DETAILS/RIB_GUIDE.md`: it had no statistics entry; the maintainer decided on a short "Statistics and machine output" paragraph that points to the guide.
- `NEWS.md`: one entry (the four named changes, the fifth of the display failures, the new options). **`ChangeLog.md` is not touched** (new rule of the maintainer, 2026-12-26: spec PRs never edit it; the docs session writes it from the landing notice), and T145 and T152 were amended in tasks.md.
- `DEVNOTES.md`: the row "Machine interface (spec 067)" and a line for the guide in the table of guides. No marker number in either.
- **Release files and tests (new rule, docs PR 481, not merged when this was written):** no 067 test reads `NEWS.md`, `ChangeLog.md`, `DEVNOTES.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md` or `LICENSE.md` (checked with `grep -rnE` over `tests/machine_interface`). `MachineInterface_DocPaths` reads `man/`, the `DEVNOTES_DETAILS` guide, the three schema files and the programs' own output.
- `quickstart.md` updated (the paths of the schema files and the guide, the environment of a render from a build tree, what each row prints). The twelve rows were checked by hand under `cpujob` (a Python script that starts the programs, reads their streams and sends the signals; `SIGINT` is sent from a program because a shell `&` makes a process ignore it, which `orender` keeps, M2): rows 1 to 11 held as written (row 1 two frames, `session` first and `session_end` last, the last `progress` of both frames 1; row 2 images, standard output and standard error equal with and without `--events`; row 3 one line and the message `Cannot write the event stream: Broken pipe`, the render finished; row 4 `RIE_SYNTAX`, 255; row 5 130 with `cancelled`; row 6 130; row 7 143 with `-P:2` and no process left in the group; row 8 the report in text and JSON, status 0, no new file; row 9 `matte.rslo` with `Ka` and `Kd`; row 10 status 1 with the message; row 11 status 1, `session`, `diagnostic` (`RIE_CONSISTENCY`), `session_end`). Row 12 (`orender -v`) is checked after the version marker (T152).

**The run (T148, T149).** The two tests left the guard (the build was re-configured with `OPENRENDER_067_RED_TESTS=OFF`).

- `-R 'MachineInterface_(SchemaMutation|DocPaths)'`: 3 of 3 pass (SchemaMutation 457 checks, DocPaths 304 checks, `_Mutation` 8 of 8 changes detected).
- Mutations of the real documents, one at a time, each restored byte for byte afterwards (the staged copies are unchanged: `git diff` is empty): the guide's `| 255 |` row to `| 254 |` fails "the guide's exit status table equals the rows of exitStatus.h"; `defaultFloats` unquoted in the guide fails "the guide names the field `defaultFloats`"; `.B 143` to `.B 144` in `man/orender.1` fails "the EXIT STATUS entries are the numbers of exitStatus.h"; the meaning of the `terminated` row changed in the guide fails the table check. Each run: 1 failure.
- `-L '^machine_interface$'`: 66 of 66 pass, 16.6 s of real time on `-j4`. The slowest tests: `MachineInterface_CancelDataFiles` 7.3 s, the three `CancelFrame_*_Data` 6.4 to 6.5 s, `IgnoredSignals` 4.6 s. All new tests are under 14 s, so T151 does not open.

**Open at this point.** T150 (the CLAUDE.md text, in `specs/067-machine-interface/claude-md-addition.md`) waits for the maintainer; T152 (the version marker) and T153 (the build after it, the phase labels, `-L architecture`) follow it.

### Phase 9 close: the merge of master, CLAUDE.md, the version marker, T153 (macOS)

- The maintainer's decision: the coordinator ran `git merge --no-ff --no-commit origin/master` (master at the merge of PR 480) and the agent resolved. Four conflicts, resolved without any change to a behaviour: `.specify/feature.json` (067's value), `src/ri/hiders/photon.cpp` (067's cancel guard around the `.gpm` write, with spec 063's `hiderFrameValue().world` where it had `CRenderer::world`), `src/ri/render/renderer.cpp` (both includes, `frameObserver.h` and `hiderFrameValue.h`), `NEWS.md` (master's entries and the 067 entry, the 067 entry first).
- T150: `CLAUDE.md` of the merged tree has the layout lines, the Testing line, gotcha 59 after master's gotcha 58 and the Recent Changes entry, as in `claude-md-addition.md`; `claude-md-announcement.md` tells the other sessions.
- T152: the marker default of the root `CMakeLists.txt` was master's value; it is now the next one by the rule of `DEVELOPMENT_PROCESS.md` ("a spec's completion pull request raises `S` by one and sets `F` to 0"); the sentence about the marker is in the 067 entry of `NEWS.md` (no `ChangeLog.md`). Quickstart row 12 (`orender -v` under `cpujob`): the banner line shows the new marker. `Version_Banner` (`-L '^version$'`) 1 of 1 pass; `MachineInterface_InertText` pass (it masks the version string): no image, file or hash moved with the marker.
- T153, after a full build of the merged tree (configure with the red tests off, `-j4`, no warning-as-error, 4.2 GB free after it):
  - `-L '^machine_interface$'`, first run: 65 of 66 pass; `MachineInterface_Stats` fails 4 of 1924 checks (frames 3 and 4: `Cell grids` has 4 numbers in the text, 3 names in the list). Cause: master's GitHub #279 added a fourth number to the `Cell grids:` line of `-t` (`(reshaded)`, `numCellGridsReshaded`); `CStats::forEachQuantity` does not list it yet. Open question to the maintainer (see the report).
  - `-L '^hider_frame$'`: 3 of 3. Master's zbuffer matte tests (`ZbufferMatte_*` 5, `ZbufferPoints_*` 2, `Direct_Holdout_*` and the `Direct_Emission*_zbuffer` ones; 17 in all): 17 of 17.
  - `ctest --test-dir build -L architecture -j4`: 53 of 53 pass, 10.3 s.
- The quantity `numCellGridsReshaded` (session, count, "cells shaded again for more of their quads") was added with the maintainer's approval, as the fourth number of the `Cell grids:` line from the merge of GitHub #279: one line in `CStats::forEachQuantity` (`stats.cpp`), the events schema file and its contract copy (byte-equal, schema version still 1.0.0), the guide's quantity table, `contracts/events.md` (marked as added in phase 9), the table of `test_frames.cpp` and `schema_instances/stats.json`. After a rebuild: `-L '^machine_interface$'` 66 of 66 pass (`MachineInterface_Stats`, `_SchemaMutation`, `_DocPaths` and its `_Mutation` among them), `-L architecture` 53 of 53 pass.

## Phase 10: converge validation (T154 to T163)

Run on the branch tip `4f8b9c1f` (phase 9 plus the merge of master `47d84cd2`), on macOS and on the Linux validation host, with a base tree built from the exact starting point (`git archive 47d84cd2`: the branch's tree without the spec; the spec tree was never rebuilt as the base), the shared `tools/oracle.py` run from the spec tree. Every job went through `cpujob`; the Linux stages through the remote `cpujob`.

### T154: master

`git fetch origin master` showed master moved after the first merge: `e2a814da` (PR 482, "a .slo local that shadows another keeps its own slot", GitHub #461). The coordinator committed this phase (`119dbcbd`) and started the merge (`git merge --no-ff --no-commit origin/master`); two files conflicted and were resolved by hand, without ending the merge:

- `CMakeLists.txt`: master's marker default is `dev.1.2` (a fix raised `F`); the spec's completion still gives `dev.2.0`, so 067's line is kept.
- `NEWS.md`: master's #461 entry and the 067 entry are both kept, newest first with the 067 entry on top; its marker sentence stays "`1.4.0-dev.2.0`".

The merge brings in `llvmEmitter.cpp`, the bytes of four `.slo` objects (their reference lines in both `shaders.sha256` files), `BUG_QUEUE.md` and a new rslshade test; none is a file of this spec, so the oracle is not re-run (the coordinator's decision). After a build of the merged tree on macOS (`-j4`, no warning-as-error, 4.3 GB free afterwards): `-L '^machine_interface$'` 66 of 66 (18.7 s), `-L '^version$'` 1 of 1, `MachineInterface_InertText` 1 of 1, `-L architecture` 53 of 53 (14.0 s). The oracle was recorded at master `47d84cd2` and checked on the branch before this second merge. The two base trees (macOS and Linux) were removed afterwards, as the coordinator asked.

### The byte oracle (T157, T159)

Records, in `oracle/`: `base-47d84cd2-macos.{json,txt}` and `base-47d84cd2-linux.{json,txt}` (the phase 1 file `base-macos.*` is kept, stale since the merge). Recorded on the base tree (`t1` once; `t4` and `p2` with `--twice`, which asserts two renders agree); checked on the spec tree.

| Case | Scenes (macOS) | Scenes (Linux) | Check, macOS | Check, Linux |
|---|---|---|---|---|
| t1, `-t:1` | 1364 (photon 22, raytrace 485, reyes 651, zbuffer 206); 1482 files; 28 scenes whose status is exit 255 on the base | 1364 (the same split); 1482 files; the same 28 | 1 differing | 1 differing |
| t4, `-t:4` | 73 scenes, 117 files, 2 excluded | 73, 117, 2 | 0 differing | 0 differing |
| p2, `-P:2` | 4 scenes, 6 files | 4, 6 | 0 differing | 0 differing |

The 1364 scenes of t1 include the 81 scenes of `examples/rib/tests/parity/` that the oracle of every earlier spec missed (the maintainer's change to T007): 81 of the 1364 on each platform, and every one of them renders (status `exit 0` and at least one file, on both platforms).

The one difference, the same on both platforms: `examples/rib/nurbs-trim-sample.rib`, status `exit 0 -> exit 255`, no file on either side. It is the fifth named exception to FR-001, decided by the maintainer on 2026-12-23 (a frame whose displays all fail reports one error and exits 255), and the coordinator confirmed on 2026-12-26 that it is recorded as that decided exception: `oracle/excluded-scenes.txt` is unchanged and the scene stays in the record with its base status `exit 0`. The scene has one `Display ... "framebuffer"`; in an oracle run the frame-buffer program (`orender-fb`) is not installed, so the display cannot start. Run once through `cpujob` on both macOS builds: the base prints `framebuffer display unavailable ... No such file or directory` and exits 0 with no image; the spec tree prints the same line and then `nurbs-trim-sample.rib (10): Frame 1: every display failed to start, no image is written` and exits 255. It is the only scene of the t1 record that has a `framebuffer` display, no output file and exit 0. Nothing was changed; the record keeps the base's `exit 0` and the tool reports the difference. `MachineInterface_ExitStatus` ("every display failing") is the test of that exception.

On Linux the t1 check was interrupted once at render 1225 of 1364 (the connection from the driving machine closed; the remote job had written its resume file) and finished with `--resume` (1325 renders already done, 39 rendered): `checked 1364 renders (1364 scenes, case t1) against base-47d84cd2: 1 differing`. A first Linux attempt asked for `--jobs 4`, which the tool refuses (it never renders more than two scenes at once); it was re-run with `--jobs 2`. No file differs in any other scene on either platform.

### The tests of `tests/ci/nightly-only.txt` (T155, T159)

The 18 names, anchored with `-R`, `-j2` on macOS and `-j4` on the Linux validation host (the maintainer raised its limit during this phase): macOS 18 of 18 pass (418 s of real time); Linux 18 of 18 pass (289 s). No failure, so no re-run alone.

### The determinism sweep (T156, T159)

`-L '^determinism-sweep$'`: macOS 1067 of 1067 pass at `-j2` (1318 s of real time); Linux 1067 of 1067 pass (`-j4`, 956 s). The count equals the starting tree's 1067 (`CLAUDE.md`, Testing): no entry added.

### The JIT-less row (T160)

In a tree of its own on the Linux validation host (the branch tip, `-DOPENRENDER_ENABLE_JIT=OFF -DOPENRENDER_067_RED_TESTS=OFF`; targets `sloinfo`, `mi_schema` and the shaders only, no renderer): `Sloinfo_JsonFailures` passes (the row for a `.slo` in a JIT-less build asserts status `unsupported`, no invented parameters, exit status 1; 114 checks). Mutation: `src/sloinfo/sloinfoJson.cpp` changed to report `found` for it: the test fails (4 of 114 checks, among them `forced_slo: status: got [found], wanted [unsupported]` and the schema check of the object). The mutation was undone (the tree was built from a copy of the tip) and the test passes again; the tree was then removed. The saved copy of the original file used for the restore had already been removed when I wanted to compare it byte for byte, so the restore is shown by the second green run, not by a comparison.

### Comparison with the baselines (T161)

Every result equals the baseline except the one scene named above, which is an exception of FR-001. The failing set of the nightly-only tests, of the sweep and of the oracle checks is otherwise empty on both platforms. The Linux run of the tests of phases 3 and 5 is the CI's (green on the tip) and is not repeated.

### Counts (T163)

`ctest -N -L '^machine_interface$'` is 66 tests (the Testing line and the Recent Changes entry of `CLAUDE.md` say 66; `DEVNOTES.md`'s row and `MACHINE_INTERFACE.md` name no test count, and none of the three names the count of stats quantities, which is 76 since the phase 9 close). No count changed, so there is no second approval point: `CLAUDE.md` is unchanged by this phase. The one edit outside this file is the status words of the `DEVNOTES.md` row ("Implemented through Phase 10").

### The text of the final commit and of the pull request (T162)

The final converge commit message ends with the line:

    Closes #349

The body of the pull request lists, each on its own line:

    Closes #349

The spec's own issue is #349; no other issue is closed. Every other issue named in this spec's documents is written without a closing word next to it. No registry entry of `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` moves. No task depends on the merge.
