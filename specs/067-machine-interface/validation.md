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

**A finding, not changed: the `.rslo` reader on a file that is not `.rslo`.** I first wrote one more row, `--json --rslo F.slo` expecting `notFound`. The `.rslo` reader (libRSLInfo, `rsloGet`) reads the bitcode, prints `syntax error` on stdout, and answers `found` with the file's name and no parameters; the text form does the same (`sloinfo --rslo matte.slo` prints `syntax error` and `surface "matte.slo"`, status 0). The row was removed: it tests a defect of the reader that is not this spec's, and in `--json` mode its text on stdout breaks the JSON. The maintainer had it filed as GitHub #442; spec 067 leaves it alone, does not test `--rslo` on a `.slo`, and records it as a known limitation in `contracts/sloinfo-json.md`.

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

- GitHub #442 (the `.rslo` reader on a file that is not `.rslo`) is a known limitation of `--json --rslo`, written in `contracts/sloinfo-json.md`.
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
