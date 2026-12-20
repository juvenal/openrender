# Contract: checks and tests

New tests live in `tests/machine_interface/` with the label `machine_interface`, except where another directory owns the check. All run in the everyday suite and in the CI gate; each is meant to stay under 14 s, the limit of `tests/ci/nightly-only.txt`. No test calls `git`, needs Python or reads a site page. A check that reads nothing fails (gotcha 43). Each test is seen red before its code exists, and its mutation is run and recorded in `validation.md`.

## Tools

- **`mi_driver`** (C++): starts a program with pipes or a path, reads the stream while it runs, and can send a signal or close the reader when a given event arrives, never after a sleep. It sets `SIGINT`, `SIGTERM` and `SIGPIPE` to their defaults in the child first, because a background job may have them ignored. It has its own time limit and kills only the child it started.
- **`mi_schema`** (C++): checks JSON against a schema file. It reads the subset named in events.md and fails on any other keyword.
- **Test-double display** (C, a fixture module): slow, failing or silent by a parameter, so that "a frame is in progress" does not depend on the speed of the machine.

## New tests

| Test | Requirement | What it does | Red first because | Mutation |
|---|---|---|---|---|
| `Common_JsonWriter` | FR-003, FR-006 | nesting, commas, escapes, each control byte, good and bad UTF-8, shortest floats read back equal, infinity and NaN | no writer | drop the escape of `"` |
| `MachineInterface_SchemaChecker` | SC-008 | accepts and refuses fixtures for each keyword; an unknown keyword is an error | no checker | ignore `required` |
| `MachineInterface_InertText` | FR-001, FR-024, SC-003 | `-v`, an error scene, `-t` and `-p` at one thread equal the recorded text (numbers that depend on time or memory are masked); `--help` equals the recorded text plus the new lines | recorded on the starting tree with `-x 3` for `-t` and `-p`, which print nothing without it; red when a new line is missing from `--help` | change one word of the statistics text |
| `Sloinfo_JsonEqualsApi` | FR-021, FR-022, SC-007 | the 138 shaders in each format the build has: the JSON is compared member by member with `describeShaderFile`, and with the schema | no `--json` | omit `space` |
| `Sloinfo_JsonFailures` | FR-021, Q10 | missing file, a `.slo` without metadata, a `.slo` in a JIT-less build, two files with one bad: objects, array, status 1 | no `--json` | exit 0 |
| `MachineInterface_Capabilities` | FR-013 to FR-016, SC-006 | a program that registers a test-double hider, integrator and Bxdf compares each list of the report with the registries; the directory listing before and after is equal | no report | skip the last registry entry |
| `MachineInterface_CapabilitiesCli` | FR-013, FR-014 | text and JSON, status 0, schema, no file written; `build` agrees with the CMake options of the tree; run twice, equal | no option | print a fixed LLVM version |
| `MachineInterface_CapabilitiesDisplays` | FR-014, Q6 | a path with a v2 module, a module with no version, one with version 9.0.0, a shadeop `.dsply`, a text file named `x.dsply`: the right rows, nothing on stderr | no report | report every `.dsply` |
| `MachineInterface_UsageErrors` | FR-019 | each case of exit-status.md: status 1, a message on stderr also with `-q`, nothing rendered | options unknown | accept an empty value |
| `MachineInterface_ExitStatus` | FR-017, FR-018, SC-005 | success; parse error; refused frame; every display failing; `ErrorHandler "abort"`; `-q` with an error; a start-up error that stays 0 | no table; the 0, 1 and 255 rows are green on the starting tree and are guarded by the mutation | swap two rows |
| `MachineInterface_CancelFrame_<hider>` | FR-020 | reyes, zbuffer, raytrace and photon, at 1 and 4 threads: a signal in the frame gives 130 or 143, finished displays, no second frame | the process dies at once | remove the check in the dispatcher |
| `MachineInterface_CancelParse` | FR-020 | a signal while a long RIB is read, inside and outside the world block, in a nested archive, with attribute, motion, solid and object blocks open | as above | do not close the blocks |
| `MachineInterface_CancelStdin` | FR-020 | the scene comes from a pipe that stays open | as above | keep `SA_RESTART` in the scope |
| `MachineInterface_CancelTwice` | FR-020, Q17 | the fixture display blocks: the second signal ends the process with its number | as above | ignore the second |
| `MachineInterface_CancelAfterError` | FR-020, Q15 | an error, then a signal: 130, and the error is in the stream | as above | prefer 255 |
| `MachineInterface_CancelSubprocesses` | FR-020, Q12 | `-P:2`, signal to the parent alone and to the group: 130, no child left, no "Connection broken" | children stay or the status is 255 | do not ignore the signal in the child |
| `MachineInterface_CancelDataFiles` | FR-020, M1 | photon map, irradiance cache, point cloud, deep shadow, baked shadow: no file after a cancelled frame, an older file untouched, files of a finished earlier frame kept | files are written | drop one of the checks |
| `MachineInterface_CancelImages` | FR-020 | PNG, TIFF, RGBE and OpenEXR cancelled before the first row and after some: no abort, the file opens | PNG ends with `SIGABRT` | remove the PNG change |
| `DeepShadow_IndexInitialised` | R7 | two cancelled or display-failed runs leave no undefined bytes in the index; a finished map is byte-identical to the starting tree | undefined bytes | remove the initialisation |
| `MachineInterface_IgnoredSignals` | M2 | an inherited "ignored" stays ignored | handler installed | install always |
| `MachineInterface_Stream_t<n>` | FR-004 to FR-007, FR-011, SC-001 | three frames at 1 and 4 threads: schema for each line, the grammar of events.md, increasing `done`, last equal to `total` | no option | send `stats` after `frame_end` |
| `MachineInterface_Interleave` | FR-006, SC-002 | in one process, 8 threads send diagnostics and progress to the stream while others use `fprintf(stderr)`, to `-` and to a pipe, 20 runs: every event line parses and none is lost; then one render at 8 threads whose missing textures report from the render threads. RSL `printf` is no source: it goes to stdout and never to the handler | no option | write in two pieces |
| `MachineInterface_StatsSignal` | FR-006, FR-020 | `SIGHUP` many times while events are written: no deadlock, every line whole | no option | drop the signal block |
| `MachineInterface_Progress` | FR-007, Q3, Q8 | unit test of `CProgressLimiter` with a fake clock: out-of-order counts, the limit, the final event; a photon frame has no event | no class | apply the limit to the final event |
| `MachineInterface_Diagnostics` | FR-008, FR-009, Q4, Q7, SC-004 | a program with its own error handler and an observer compares the two for a corpus of scenes: code, severity, message; `file` and `line` equal the prefix; with `-q`, `"ignore"`, `"print"` and `"abort"`; a report with no RIB; a start-up error with status 0 | no observer | swap two codes |
| `MachineInterface_Stats` | FR-010, Q5 | each number of the `-t -x 3` text equals the event's value to the printed precision (the elapsed time is excluded: it is read twice); the event is there without `-t`; every quantity the text can print is in the list | no event | drop one quantity |
| `MachineInterface_FrameStatus` | FR-005, FR-011 | refused, aborted, display-failed, cancelled, complete; outputs exist when the event arrives; no `FrameBegin` gives null; two worlds in a frame | no event | send `frame_end` before the displays finish |
| `MachineInterface_SevereEnd` | FR-011 | a severe error on the main thread and on a render thread, and `"abort"`: one `session_end`, the last line, 255; `--events fd:3 -h` gives 0 and a usage error after `--events` gives 1 and a `diagnostic`; a signal followed by a severe error gives 130 | no `session_end` | do not register the function |
| `MachineInterface_Destinations` | FR-004, FR-012, SC-009 | `-`, `fd:3`, `fd:1`, a path, a directory that does not exist, a closed descriptor, a reader that closes after `session`, and (phase 8) after the first `progress`, a full disk where the platform has one: image equal, status equal, one message | `SIGPIPE` ends the process | remove the `SIGPIPE` handling |
| `MachineInterface_NoChildEvents` | Q12 | `-P:2` with `--events fd:3`: one session, one process id, and the children do not hold the descriptor | no option | pass the option on |
| `MachineInterface_SameImage` | FR-002, SC-003 | the images and files of five scenes (one per hider, one deep shadow) are equal with and without `--events`, at 1 and 4 threads | no option | start one more thread when events are on |
| `MachineInterface_SchemaMutation` | FR-025, SC-008 | for each event kind and each report, a copy with a renamed required field fails | no schema | this is the mutation |
| `MachineInterface_DocPaths` | FR-017, FR-024 to FR-026, SC-005 | the rows of `exitStatus.h` equal the table in `--help`, `man/orender.1` and `MACHINE_INTERFACE.md`; every schema field is in `MACHINE_INTERFACE.md`; the options are in both man pages; the schema version is the same everywhere; paths named exist. A `_Mutation` run must fail | no documents | changed status in a copy |

## Changed tests

| Test | Change |
|---|---|
| `Common_StateOwnership` | `owned-symbols.txt` gains the cancel flag and the JSON writer |

`Sloinfo_Output137`, `Sloinfo_MetadataApiOnly`, `Version_Banner`, `RibParse_*` and the whole `architecture` label run unchanged.

## Requirements with no test of their own

| Requirement | Covered by |
|---|---|
| FR-003, no dependency | review of the CMake files; `Link_*` and `ImageIO_SingleCopy` unchanged |
| FR-015, no hand-kept list | `MachineInterface_Capabilities` with test doubles |
| FR-023, no UI hints | `Sloinfo_JsonEqualsApi` (no extra field) |
| FR-027, architecture | `ctest -L architecture`; `allowlist.txt` unchanged |
| FR-028, no interface change | the `plugin_abi` and `shading_contract` labels unchanged |
| SC-003, whole suite | once at the end of converge, on both platforms: the everyday suite in CI, the nightly-only tests, the determinism sweep (no entry added) and the byte oracle |

## Timing

A signal test waits for a frame event from phase 8 on. Phases 5 and 6 come first, so there the fixture display creates a file when it receives its first data, and the driver waits for that file. The assertions do not depend on speed: the fixture display holds the frame open until the driver has sent the signal.

`--events` does not exist before phase 7, so its usage errors, its `--help` line and its man page entry are added there; phase 4 tests those of `--capabilities`.
