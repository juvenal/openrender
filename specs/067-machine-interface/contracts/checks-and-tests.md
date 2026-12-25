# Contract: checks and tests

New tests live in `tests/machine_interface/` with the label `machine_interface`, except where another directory owns the check. All run in the everyday suite and in the CI gate; each is meant to stay under 14 s, the limit of `tests/ci/nightly-only.txt`. No test calls `git`, needs Python or reads a site page. A check that reads nothing fails (gotcha 43). Each test is seen red before its code exists, and its mutation is run and recorded in `validation.md`. "The starting tree" is the branch after master is merged into it, before phase 1 (spec.md, Overview).

## Tools

- **`mi_driver`** (C++): starts a program with pipes or a path, reads the stream while it runs, and can send a signal or close the reader when a given event arrives, never after a sleep. It sets `SIGINT`, `SIGTERM` and `SIGPIPE` to their defaults in the child first, because a background job may have them ignored. It has its own time limit and kills only the child it started.
- **Fixture modules** for `--capabilities`: one that prints on stdout from its initialiser, next to the version fixtures.
- **`mi_schema`** (C++): checks JSON against a schema file. It reads the subset named in events.md and fails on any other keyword.
- **Test-double display** (C, a fixture module): slow, failing or silent by a parameter, so that "a frame is in progress" does not depend on the speed of the machine.

## New tests

| Test | Requirement | What it does | Red first because | Mutation |
|---|---|---|---|---|
| `Common_JsonWriter` | FR-003, FR-006 | nesting, commas, escapes, each control byte, good and bad UTF-8, shortest floats read back equal, infinity and NaN | no writer | drop the escape of `"` |
| `MachineInterface_SchemaChecker` | SC-008 | accepts and refuses fixtures for each keyword; an unknown keyword is an error | no checker | ignore `required` |
| `MachineInterface_InertText` | FR-001, FR-024, SC-003 | `-v`, an error scene, `-t` and `-p` at one thread equal the recorded text with the fields of "Masked fields" below replaced, and no other; `--help` equals the recorded text plus the new lines | recorded on the starting tree with `-x 3` for `-t` and `-p`, which print nothing without it; red when a new line is missing from `--help` | change one word of the statistics text |
| `Sloinfo_JsonEqualsApi` | FR-021, FR-022, SC-007 | the 138 shaders in each format the build has: the JSON is compared member by member with `describeShaderFile`, and with the schema; a copy of a `found` object without `name`, without `parameters`, and of a `.slo` one without `hasJitEntry` is refused by the schema (D14) | no `--json` | omit `space` |
| `Sloinfo_JsonFailures` | FR-021, Q10 | missing file, a `.slo` without metadata, a `.slo` in a JIT-less build (that row runs once, at converge, in a small JIT-less tree on the Linux validation host), two files with one bad: objects, array, status 1; no file argument, in an empty directory and in one with shaders: `[]` on stdout, the usage on stderr, status 1, and without `--json` the usage and status 1 as on the starting tree (O3) | no `--json` | exit 0 |
| `MachineInterface_Capabilities` | FR-013 to FR-016, SC-006 | a program that registers a test-double hider, integrator and Bxdf compares each list of the report with the registries, and `shaderFormats` with the order in which `ShadingSystem` tries the formats; the directory listing before and after is equal; no context is active before, during or after the query, so `RiBegin` was not called | no report | skip the last registry entry; list the formats in registration order |
| `MachineInterface_CapabilitiesCli` | FR-013, FR-014 | text and JSON, status 0, schema, no file written; `build` agrees with the CMake options of the tree; run twice, equal; a signal during it has the default effect (D3) | no option | print a fixed LLVM version |
| `MachineInterface_CapabilitiesRcFile` | FR-016, M4 | `ORENDERHOME` is a fixture directory: with an `.orenderrc` that sets a search path and has a syntax error, `rcFile` names it, the search paths are the defaults and stderr is empty, so the file was not read; without the file, and without `ORENDERHOME`, there is no `rcFile` | no report | call `RiBegin` |
| `MachineInterface_CapabilitiesDisplays` | FR-014, Q6 | a path with a v2 module, a module with no version, one with version 9.0.0, a shadeop `.dsply`, a text file named `x.dsply`: the right rows, nothing on stderr | no report | report every `.dsply` |
| `MachineInterface_CapabilitiesNoise` | FR-013, FR-014, D12, D13 | a module that prints on stdout: the JSON parses and the text is on stderr; a directory with no read permission on the path: one message on stderr, the other rows, status 0 (skipped with a stated reason when the test runs as root). A directory of the path that does not exist: no message (O4) | no report | do not redirect descriptor 1 |
| `MachineInterface_UsageErrors` | FR-019, D4 | each case of FR-019, one by one, `--events` twice with equal and with different destinations included: status 1, a message on stderr also with `-q`, nothing rendered. The `--capabilities` and `--json` cases come in phase 4, the `--events` cases in phase 7 | options unknown | accept an empty value; let the second `--events` win |
| `MachineInterface_ExitStatus` | FR-017, FR-018, SC-005, M6 | success; parse error; a stray character in the RIB (255); refused frame; every display failing; `ErrorHandler "abort"`; `-q` with an error; a start-up error that stays 0; **a gzip scene with damaged bytes: 255 and a RIB error on stderr (M6)** | no table; the damaged scene gives 2; the other rows are green on the starting tree and are guarded by the mutation | swap two rows; restore flex's own exit |
| `MachineInterface_CancelFrame_<hider>` | FR-020 | reyes, zbuffer, raytrace and photon, at 1 and 4 threads, once with `SIGINT` and once with `SIGTERM`: 130 for the first and 143 for the second; every started display is finished and its file opens; no data file of the frame; the files of the frame before it are unchanged; no later frame (SC-010) | the process dies at once | remove the check in the dispatcher; return 130 for both |
| `MachineInterface_CancelParse` | FR-020 | a signal while a long RIB is read, inside and outside the world block, in a nested archive, with attribute, motion, solid and object blocks open | as above | do not close the blocks |
| `MachineInterface_CancelStdin` | FR-020 | the scene comes from a pipe that stays open | as above | keep `SA_RESTART` in the scope |
| `MachineInterface_CancelTwice` | FR-020, Q17, D3, SC-011 | the fixture display blocks: the second signal ends the process with its number, `SIGINT` then `SIGTERM` gives 143 | as above | ignore the second |
| `MachineInterface_CancelAfterLast` | FR-020, D2, SC-011 | a program with the real handlers and the real status rule raises the signal just before and just after the point where no frame is left: 130 before, the normal 0 or 255 after. The point is the end of the scene input (O2). End to end: a signal between two frames gives 130, and a signal after the last `frame_end` while the scene still comes from an open pipe gives 130 with that `frame_end` still `complete` | no rule | read the flag again at the exit |
| `MachineInterface_CancelStartup` | FR-020, D3 | a render server that accepts and does not answer holds start-up (`-s`), and the driver plays that server: the first signal starts no frame and gives 130 once the server answers; a second one ends the process at once; `.orenderrc` is read whole | the process dies at once | arm the check before `RiBegin` |
| `MachineInterface_CancelAfterError` | FR-020, Q15 | an error, then a signal: 130, and the error is in the stream | as above | prefer 255 |
| `MachineInterface_CancelSubprocesses` | FR-020, Q12 | `-P:2`, signal to the parent alone and to the group: 130, no child left, no "Connection broken" | children stay or the status is 255 | do not ignore the signal in the child |
| `MachineInterface_CancelDataFiles` | FR-020, M1 | photon map, irradiance cache, point cloud, deep shadow, baked shadow: no file after a cancelled frame, an older file untouched, files of a finished earlier frame kept | files are written | drop one of the checks |
| `MachineInterface_CancelImages` | FR-020 | PNG, TIFF, RGBE and OpenEXR cancelled before the first row and after some: no abort, the file opens; a finished PNG is byte-identical to the starting tree (FR-001, exception 3) | PNG ends with `SIGABRT` | remove the PNG change |
| `DeepShadow_IndexInitialised` | R7 | two cancelled or display-failed runs leave no undefined bytes in the index; a finished map is byte-identical to the starting tree (FR-001, exception 4) | undefined bytes | remove the initialisation |
| `MachineInterface_IgnoredSignals` | M2 | an inherited "ignored" stays ignored | handler installed | install always |
| `MachineInterface_Stream_t<n>` | FR-004 to FR-007, FR-011, SC-001 | three frames at 1 and 4 threads: schema for each line, the grammar of events.md (one `stats` in every frame), increasing `done`, last equal to `total`, the thread count of `session` equal to `-t:N` with the option before and after `--events` | no option | send `stats` after `frame_end` |
| `MachineInterface_Interleave` | FR-006, SC-002 | in one process, 8 threads send diagnostics and progress to the stream while others use `fprintf(stderr)`, to `-` and to a pipe, 20 runs: every event line parses and none is lost; then one render at 8 threads whose missing textures report from the render threads. RSL `printf` is no source: it goes to stdout and never to the handler | no option | write in two pieces |
| `MachineInterface_StatsSignal` | FR-006, FR-020 | `SIGHUP` many times while events are written: no deadlock, every line whole | no option | drop the signal block |
| `MachineInterface_Progress` | FR-007, Q3, Q8 | unit test of `CProgressLimiter` with a fake clock: out-of-order counts, the limit across two frames (the time is the process's, the count the frame's), the final event always sent (D6); a photon frame has no event; a cancelled frame's last fraction is below 1 (D5) | no class | apply the limit to the final event |
| `MachineInterface_Diagnostics` | FR-008, FR-009, Q4, Q7, SC-004 | a program with its own error handler and an observer compares the two for the cases C1 to C9 below: code, severity, message; `file` and `line` equal the prefix, and an information message has them without a prefix; with `-q`, `"ignore"`, `"print"` and `"abort"`; a report with no RIB. C10 is run through `orender` | no observer | swap two codes |
| `MachineInterface_ArgumentDiagnostics` | FR-005, FR-008, D7, D9, SC-004 | each row of the command-line table of events.md, with `--events` before the error: `session`, then the `diagnostic` with the table's code and severity, in the order raised, then the rest; for an error, `session_end` with 1. With `--events` after the error: text only. `threads` is `null` when the error ends the process inside the options loop, and for `-h`, `-v` and `-sizereport` after `--events` (O1, O6); it is the thread count for an error found after the loop | no option | send the held events before `session` |
| `MachineInterface_Stats` | FR-010, Q5 | each number of the `-t -x 3` text equals the event's value to the printed precision (the elapsed time is excluded: it is read twice); the event is there without `-t`; every quantity the text can print is in the list; every name sent is a property in the schema, so a renamed ratio fails too; two frames show that a `frame` quantity starts again and a `session` total does not | no event | drop one quantity; rename `overdraw` |
| `MachineInterface_FrameStatus` | FR-005, FR-011 | refused, aborted, display-failed, cancelled, complete; outputs exist when the event arrives; `framebuffer` is not in `outputs`; no `FrameBegin` gives null; two worlds in a frame; each of the five statuses has one `stats` before `frame_end`; a diagnostic raised after `stats` is in the frame and before `frame_end` (D8) | no event | send `frame_end` before the displays finish |
| `MachineInterface_SevereEnd` | FR-011 | a severe error on the main thread and on a render thread, and `"abort"`: one `session_end`, the last line, 255; `--events fd:3 -h` gives 0 and a usage error after `--events` gives 1 and a `diagnostic`; a signal followed by a severe error gives 130 | no `session_end` | do not register the function |
| `MachineInterface_Destinations` | FR-004, FR-012, SC-009 | `-`, `fd:3`, `fd:1`, a path, a directory that does not exist, a closed descriptor, a reader that closes after `session`, and (phase 8) after the first `progress`, a full disk where the platform has one: image equal, status equal, one message. An existing longer file is overwritten and keeps its mode; a new one has 0666 less the umask, tried with 022 and 077 (D10); a message of 100000 characters and an integer above 2^53 arrive whole (D11) | `SIGPIPE` ends the process | remove the `SIGPIPE` handling |
| `MachineInterface_NoChildEvents` | Q12 | `-P:2` with `--events fd:3`: one session, one process id, and the children do not hold the descriptor | no option | pass the option on |
| `MachineInterface_SameImage` | FR-002, SC-003 | the images and files of five scenes (one per hider, one deep shadow) are equal with and without `--events`, at 1 and 4 threads | no option | start one more thread when events are on |
| `MachineInterface_SchemaMutation` | FR-025, SC-008 | for each event kind and each report, a copy with a renamed required field fails; for `stats`, a copy with any one name of `values.required` renamed fails | no schema | this is the mutation |
| `MachineInterface_DocPaths` | FR-017, FR-024 to FR-026, SC-005 | the rows of `exitStatus.h` equal the table in `--help`, `man/orender.1` and `MACHINE_INTERFACE.md`; every schema field is in `MACHINE_INTERFACE.md`; the options are in both man pages; the schema version is the same everywhere; paths named exist. A `_Mutation` run must fail | no documents | changed status in a copy |

## Named cases of the diagnostics test (SC-004)

| Case | Scene | Code | Severity |
|---|---|---|---|
| C1 | an unknown request | `RIE_SYNTAX` | error |
| C2 | a stray character (`@`) | `RIE_SYNTAX` | error |
| C3 | a `Surface` with no such shader | `RIE_NOSHADER` | error |
| C4 | `ReadArchive` of a file that does not exist | `RIE_NOFILE` | error |
| C5 | the deprecated hider name `stochastic` | as the handler receives it | warning |
| C6 | `Hider "photon"` with `Integrator "direct"`: a refused frame | `RIE_LIMIT` | error |
| C7 | C1 inside an archive read by another archive: the inner file's name and line | `RIE_SYNTAX` | error |
| C8 | a texture that does not exist, reported from a render thread | as the handler receives it | as the handler receives it |
| C9 | a gzip scene with damaged bytes (M6) | as the handler receives it | severe |
| C10 | a render server that cannot be reached (`-s`), reported while the renderer starts: no handler sees it, status 0 | `RIE_SYSTEM` | error |

The expected value is always what the handler receives; a code written here is a check of the case itself.

## Masked fields

`MachineInterface_InertText` replaces these numbers of the `-t -x 3` text (`src/common/stats.cpp:137-265`) before it compares, and nothing else:

- times: the elapsed time and the end-of-frame time;
- memory: both numbers of the zone memory line, the texture bytes, the zone peak, the peak memory of textures, of 3D textures and of the tessellation, the tessellation memory and its overhead;
- the version string of `-v`, because the marker is written in phase 9 (FR-029). For the same reason this spec's copy of the byte oracle hashes a written RIB without its `##Creator` line (decision of 2026-12-21; the masking is recorded in `validation.md`). The oracle hashes files only: the text on stdout and stderr is guarded by `MachineInterface_InertText`'s named cases.

The record is made at one thread. Phase 1 records twice; another number that differs is reported to the maintainer and is not added to this list.

## The exceptions of FR-001

| Exception | Test |
|---|---|
| 1, status 255 for an unreadable RIB | `MachineInterface_ExitStatus`, the damaged gzip row |
| 2, the clean stop on a signal | `MachineInterface_CancelFrame_<hider>` |
| 3, the PNG close | `MachineInterface_CancelImages` |
| 4, the deep shadow index | `DeepShadow_IndexInitialised` |
| 5, status 255 and one error for a frame whose displays all failed | `MachineInterface_ExitStatus`, the every-display-failing row |
| `--help`, the version string | `MachineInterface_InertText`, `Version_Banner` |

The atomic bucket counter is not an exception: it has no visible effect, and the `-p` text of `MachineInterface_InertText` shows that.

## Tests split by phase (tasks stage, 2026-12-22)

A check that needs code from a later phase is a new test of its own, kept off until that code lands, and not an assertion added to an earlier test: `MachineInterface_UsageErrors_events` (the `--events` cases of FR-019, phase 7; the `--capabilities` and `--json` cases stay in `MachineInterface_UsageErrors`, phase 4), `MachineInterface_CancelFrame_<hider>_Data` (no data file after a cancelled frame, phase 6), `MachineInterface_CancelFrame_<hider>_Stream`, `MachineInterface_CancelParse_Stream`, `MachineInterface_CancelAfterLast_Stream`, `MachineInterface_CancelAfterError_Stream`, `MachineInterface_CancelStartup_Stream`, `MachineInterface_CancelTwice_Stream`, `MachineInterface_Destinations_Stream` and `MachineInterface_Interleave_Render` (the stream parts, phase 8). Each has the requirements and the mutations of the test it was cut from.

## Changed tests

| Test | Change |
|---|---|
| `Common_StateOwnership` | `owned-symbols.txt` gains the cancel flag's symbols (the JSON writer keeps no state and adds none) |

`Sloinfo_Output137`, `Sloinfo_MetadataApiOnly`, `Version_Banner`, `RibParse_*` and the whole `architecture` label run unchanged.

## Requirements with no test of their own

| Requirement | Covered by |
|---|---|
| FR-003, no dependency | review of the CMake files; `Link_*` and `ImageIO_SingleCopy` unchanged |
| FR-015, no hand-kept list | `MachineInterface_Capabilities` with test doubles |
| FR-023, no UI hints | `Sloinfo_JsonEqualsApi` (no extra field) |
| FR-027, architecture | `ctest -L architecture`; `allowlist.txt` unchanged |
| FR-028, no interface change | the `plugin_abi` and `shading_contract` labels unchanged |
| FR-029, the version marker | `Version_Banner` reads the default of `CMakeLists.txt`; that the marker follows the rule of PR #447 (S plus one, F 0, from master's values) is checked by reading in phase 9, because no test may call `git` |
| SC-003, whole suite | once at the end of converge, on both platforms: the everyday suite in CI, the nightly-only tests, the determinism sweep (no entry added) and the byte oracle |

## Timing

A signal test waits for a frame event from phase 8 on. Phases 5 and 6 come first, so there the fixture display creates a file when it receives its first data, and the driver waits for that file. The assertions do not depend on speed: the fixture display holds the frame open until the driver has sent the signal.

`--events` does not exist before phase 7, so its usage errors, its `--help` line and its man page entry are added there; phase 4 tests those of `--capabilities`. The assertions of the phase 5 and 6 tests that read the stream (`cancelled`, `session_end` last) are added in phase 8.
