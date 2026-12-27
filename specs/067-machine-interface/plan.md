# Implementation Plan: A Machine Interface for orender and sloinfo

**Branch**: `067-machine-interface` | **Date**: 2026-12-20 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/067-machine-interface/spec.md` (Q1 to Q17, M1 to M6 and D1 to D15 and O1 to O6 settled). Written on master `f35d5193`. The starting tree, against which "unchanged" is measured, is this branch after master (`bf193bb5` or newer) is merged into it, before phase 1.

**Status**: planned. The six items M1 to M6 below are answered: on 2026-12-20 the maintainer accepted the recommendation (A) of each, which is the answer the plan is written with (spec.md, Clarifications). On 2026-12-21 the maintainer accepted the fifteen decisions D1 to D15 that the checklist asked for; they are applied here and in the contracts. The five questions that came out of them, O1 to O5, were answered the same day by accepting each recommendation (spec.md, Clarifications); O2 adjusts D2. O6 (`-sizereport`) was answered after them. No question is open, and none changed the phases.

## Summary

Give `orender` an opt-in stream of JSON Lines events, a capability report and a documented exit-status table with cancellation by signal, and give `sloinfo` a JSON form. With none of the new options every byte stays as it is, apart from the exceptions FR-001 names.

Technical approach (details and evidence in [research.md](research.md), R1 to R20):

- **One JSON appender in `libRIBCommon`** (`common/jsonWriter.{h,cpp}`): it builds a string and does no I/O. `orender`, `sloinfo` and later specs 069 and 070 use it (R1).
- **Events come from three null-by-default hooks**: an observer in the Scene Interface for diagnostics, an observer in the renderer core for frames, and `orender`'s own code for the session. With nothing installed each hook is one pointer test (R2, R6).
- **A diagnostic carries the RIB file and line in schema 1.0** (Q7). The renderer already has both values where the message is formatted, so no signature of the diagnostic path changes (R3).
- **Every way out of `orender` goes through one exit helper or one `atexit` function**, so `session_end` carries the real status. A severe error in the default sink and `ErrorHandler "abort"` are covered without touching the sink (R4).
- **Cancellation is a process flag in Infra** (`common/cancel.h`) that `orender`'s handlers set. `HIDER_BREAK` stays the in-frame stop flag, but it cannot be the only one: `beginFrame()` clears it and normal completion sets it (R7).
- **Progress** uses the bucket commits, counted by an atomic counter; the total is read through one accessor that spec 063 can retarget (R8, R9).
- **The capability report** reads the registries, `COptions` for the search paths, and each `*.dsply` file on the display path (R11, R12).
- **`sloinfo --json`** is a second printer over `describeShaderFile`; the text printers are not touched (R14).

## Technical Context

**Language/Version**: C++20, CMake 3.19 or newer, `-Werror` (Clang on macOS, GCC 13 on Linux)

**Primary Dependencies**: none new. `std::to_chars` for `float` needs macOS 13.3, which is the deployment target

**Storage**: N/A. New recorded files: the pre-change text of `orender --help`, `-v` and the statistics report's line names; three JSON Schema files

**Testing**: CTest, new label `machine_interface`, in a new directory `tests/machine_interface/`; a small C++ driver program for pipes, signals and closed readers (Python is optional in this tree, so no test of this spec needs it)

**Target Platform**: macOS 13.3 and newer, Linux (Ubuntu 24.04)

**Project Type**: command-line tools and the libraries under them

**Performance Goals**: with no option, one relaxed atomic load per RIB statement and per bucket and one atomic increment per bucket; with events, at most 10 progress events per second

**Constraints**: byte-identical images, files, stdout and stderr with the options absent, except the five changes FR-001 names, the new lines of `--help` and the version marker; no plug-in interface change and no `kRendererServicesVersion` step (FR-028); no allowlist line added; no test calls `git`; no test or developer document depends on the documentation site

**Scale/Scope**: 7 event kinds, 2 reports, 5 exit-status rows; about 12 new source files and 12 edited ones

## Constitution Check

*GATE: passed before Phase 0 and again after Phase 1 design.*

| Principle | Verdict |
|---|---|
| I Clean code | Each new file has one job: JSON text, cancel flag, event stream, signals, capability query, report printer. |
| II Language standards | C++20; no C interface is added. |
| III Test-driven | Every test is seen red first and has a recorded mutation ([contracts/checks-and-tests.md](contracts/checks-and-tests.md)). |
| IV CLI interface | This spec closes the gap: JSON next to text, and a documented exit-status table. |
| V Minimal dependencies | None added. The schema checker is a project program for a stated subset of JSON Schema. |
| VI Compatibility | Existing text, statuses 0, 1 and 255, and images do not change. FR-001 names what does, each with a test: 255 for an unreadable RIB, the clean stop on a signal (Q17, D2, D3), the PNG close, the deep shadow index. |

**Principle VII — Documentation and Site Management**:

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site; `MachineInterface_DocPaths` reads `man/` and `DEVNOTES_DETAILS/`

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] Domains touched: Infra (`jsonWriter`, `cancel`), Scene Interface (diagnostic observer, the parser's cancel check, closing open blocks), Shading (one read-only enumerator on the Bxdf registry), Hiders (photon maps of a cancelled frame, M1), Texturing (irradiance caches and point clouds of a cancelled frame, M1), Display Outputs (the PNG driver's close), renderer core (frame observer, capability query, cancel checks), and the Consumers `orender` and `sloinfo`
- [x] No new cross-domain dependency outside the allowed table: every domain may use Infra, the renderer core may use every domain and the Image I/O library, and the consumers may use any. No domain names `orender` or the core
- [x] Every new interface is specified in [data-model.md](data-model.md) and [contracts/](contracts/)
- [x] No hider-specific case: the cancel check is in the two dispatchers and `serverThread`, not in a hider; the photon hider's map writing (its destructor) asks the same Infra question as the other data-file writers
- [x] No plug-in interface changes. The PNG driver changes behind the unchanged display interface 2.0.0
- [x] No registered violation is extended; DB-011's 142 lines stay as they are

## Project Structure

### Documentation (this feature)

```text
specs/067-machine-interface/
├── plan.md
├── research.md                      R1 to R20: decisions with evidence
├── data-model.md                    types, hooks, states
├── quickstart.md                    how to try and validate it
└── contracts/
    ├── events.md                    the event stream
    ├── capabilities.md              the capability report
    ├── sloinfo-json.md              sloinfo --json
    ├── exit-status.md               the table and the cancellation rules
    ├── schema/                      events, capabilities and sloinfo JSON Schemas
    └── checks-and-tests.md          every requirement mapped to a test
```

### Source Code (repository root)

New files:

```text
src/common/jsonWriter.{h,cpp}        a JSON text appender (no I/O)
src/common/cancel.{h,cpp}            the process's cancel flag, the interruptible-read scope
src/ri/parse/diagnosticObserver.h    the diagnostic hook, RIE_* names (bodies in error.cpp)
src/ri/render/frameObserver.{h,cpp}  the frame hook
src/ri/render/capabilities.{h,cpp}   the build's capabilities as a value
src/orender/exitStatus.h             the one exit-status table
src/orender/eventStream.{h,cpp}      the event writer, implements both hooks
src/orender/cancelSignals.{h,cpp}    the SIGINT and SIGTERM handlers
src/orender/capabilityReport.{h,cpp} text and JSON printers of SCapabilities
src/orender/CMakeLists.txt           the internal library `orender_core` (every `orender` source but orender.cpp; not installed)
src/sloinfo/sloinfoJson.{h,cpp}      ShaderMetadata as JSON
DEVNOTES_DETAILS/MACHINE_INTERFACE.md
DEVNOTES_DETAILS/machine-interface/{events,capabilities,sloinfo}.schema.json
tests/machine_interface/             driver, schema checker, scenes, checks
```

Edited files:

| File | Change |
|---|---|
| `src/orender/orender.cpp`, `src/orender/CMakeLists.txt` | options, hook installation, exit status, child process ids, `--help`; the new internal static library `orender_core` (created in phase 3 with `capabilityReport`, then `cancelSignals` and `eventStream`) so tests can link the real classes; `orender` links `orender_core`, which links `ribRender` and `openrendercommon` only |
| `src/ri/render/rendererContext.cpp` | `RiError` calls the diagnostic observer |
| `src/ri/parse/error.cpp`, `riDiagnostics.h` | the observer slot, names of codes and severities |
| `src/ri/parse/rib.y`, `rib.l`, `ri.cpp` | stop at a statement when cancelled; an interrupted read is an end of file; `riEndOpenBlocks()` |
| `src/ri/render/renderer.{h,cpp}`, `rendererDisplay.cpp`, `rendererJobs.cpp`, `rendererStatics.cpp` | frame hook calls, atomic commit counter, bucket-total accessor, cancel checks, initialised deep shadow index |
| `src/common/stats.{h,cpp}` | a list of the report's quantities as values; `printStats` itself is not edited, but it no longer runs in the signal handler (decision of 2026-12-25, phase 7): `printStatsHandler` writes a byte to a pipe and a thread of `stats.cpp` (`startStatsSignalThread()`, started by `orender`) prints the report, so a report's lines can interleave with other diagnostics, line by line, each line whole; this reverses the earlier "`printStats` is not changed" |
| `src/orender/orender.cpp` (stats signals) | the three `signal(SIGHUP/SIGINFO, printStatsHandler)` blocks become `installStatsSignals()`, which starts the stats thread first |
| `src/common/CMakeLists.txt`, `src/ri/CMakeLists.txt`, `src/sloinfo/CMakeLists.txt` | new sources |
| `src/libshader/closures/bxdfRegistry.{h,cpp}` | `registeredBxdfs()`, read-only |
| `src/ri/hiders/photon.cpp`, `src/ri/texture/irradianceCache.cpp`, `pointCloud.cpp` | a cancelled frame writes no data file (M1) |
| `src/display/file/file_png.{h,cpp}` | closing an image with missing rows does not abort |
| `src/sloinfo/sloinfo.cpp` | `--json` |
| `man/orender.1`, `man/sloinfo.1`, `DEVNOTES_DETAILS/RIB_GUIDE.md`, `NEWS.md`, `ChangeLog.md`, `DEVNOTES.md` (a status row), `CLAUDE.md` | documents (`man/rsloinfo.1` is not edited here); `man/orender.1`'s EXIT STATUS section gains rows, and `man/sloinfo.1` loses the listing and the options the program does not have (O3) |
| `CMakeLists.txt` (root) | the version marker, written as a spec's completion PR does (`dev.S.F`: S is master's S plus one, F is 0, read when the task runs; D15) |
| `tests/CMakeLists.txt`, `tests/unit/common/{CMakeLists.txt,owned-symbols.txt}` | the new directory; the cancel flag's process-wide symbols (the JSON writer keeps no state); the architecture label gets a discovery check of `orender_core` at the phase 3 gate, where the library first exists (tasks T054) |

**Structure Decision**: the printers and the stream live in `orender` (a Consumer), the facts in the library that owns them, the JSON text and the flag in Infra. `orender` links only `ribRender` and `openrendercommon` today (`src/orender/CMakeLists.txt`) and keeps doing so.

## Phases for implement

Each phase is one commit, builds and passes alone on macOS and Linux, and leaves `orender` usable.

| Phase | Content | Delivers |
|---|---|---|
| 1 Ground | The measurements of R20; recorded text of `--help`, `-v` and the statistics report; `jsonWriter`; the schema checker and its own red tests; the test driver | FR-003, FR-006 (text), SC-008 (tool) |
| 2 sloinfo | `sloinfo --json`, its schema, and the corrected man page: no directory listing (O3) | US4: FR-021 to FR-023, SC-007 |
| 3 Capabilities | the Bxdf enumerator, `capabilities.{h,cpp}`, `--capabilities [--json]` with stdout protected while modules load and the message for an unreadable directory (D12, D13), its schema | US2: FR-013 to FR-016, SC-006 |
| 4 Exit status | `exitStatus.h`, one exit helper in `orender.cpp`, the `--help` table, the new rows in the EXIT STATUS section of `man/orender.1`, the usage errors of `--capabilities` and `--json`, M6 | US3: FR-017, FR-018, FR-024 and FR-019 without `--events` |
| 5 Cancelling a frame | `cancel.{h,cpp}`, the handlers for a render only and the start-up rule (D3), the status rule after the last frame (D2, O2), the checks in the dispatchers and the parser, `riEndOpenBlocks()`, the second signal; the rows 130 and 143; the PNG close; the deep shadow index | FR-020 for one process, SC-011 |
| 6 Cancellation at the edges | standard input and pipes, `-P:N` children, data files of a cancelled frame, the signal dispositions decided by M2 and M3 | the rest of FR-020; SC-010, whose stream part is tested in phase 8 |
| 7 Stream | `--events` and its usage errors, the writer, `session` with the held diagnostics, `threads` `null` when the options loop did not finish (D9, O1), the codes of the command-line errors (D7), `diagnostic`, `session_end` on every way out, a closed reader | FR-004, the rest of FR-019, FR-006, FR-008, FR-009, FR-012, SC-002, SC-004 |
| 8 Frames | `frame_begin`, `progress`, `stats`, `frame_end`; the events schema | US1: FR-005, FR-007, FR-010, FR-011, SC-001, SC-009 |
| 9 Close | `MACHINE_INTERFACE.md`, the document tests, schema mutations for every kind, NEWS, CLAUDE.md, quickstart, the `NEWS.md` and `ChangeLog.md` entries and the `DEVNOTES.md` row; last, the version marker written from master's values then (`dev.S.F`: S plus one, F 0; D15; the `NEWS.md` and `ChangeLog.md` entries may name it), and set again after any later merge of master into the branch (FR-029) | FR-025, FR-026, FR-029, SC-003, SC-005, SC-008 |

Before phase 1: master is merged into the branch. It has the fix of GitHub #373 (`0d60c15d`) and the EXIT STATUS section of `man/orender.1` (PR #402, `d117147a`). The records of phase 1 are made on that tree. If master is merged again later and changes a recorded text or image, the record is made again from master's own build, not from the branch. The determinism sweep, the byte oracle and the nightly-only tests run once at the end of converge, as the project rules say.

## Risks

| Risk | Handling |
|---|---|
| A PNG image cancelled before its first data block ends the process with `SIGABRT` (R10) | Fix in phase 5, before any test sends a signal during a PNG render |
| A hider's destructor is not safe after an early stop | An early stop already happens today when every display fails (`rendererDisplay.cpp:356`); phase 1 measures it for the four hiders |
| `-P:N`: the parent waits for a child that is still reading its RIB, so the first signal can take as long as that reading | Documented; the second signal ends the process at once |
| `orender` learns that a frame was the last only at the end of the scene input (O2), so a signal just after the last `frame_end` still gives 130 or 143 | Documented: that `frame_end` says `complete`, and its images can be used |
| A signal between the flag check and a blocking `read` of standard input is seen only when data arrives | Documented; the second signal covers it |
| A later spec moves the bucket members (063 keeps the statics) | One accessor, `CRenderer::numBuckets()`; the hook is called from `commit()` only |
| Spec 044 adds metadata fields | The `sloinfo` schema allows unknown fields; a new field is a MINOR step |
| Interleaving with text on stderr that has no newline | A stream of its own (`fd:N` or a path) is the documented choice for programs |

## Items for the maintainer

Answered 2026-12-20: the maintainer accepted every recommendation (A). M1: a cancelled frame writes no data files. M2: an inherited "ignored" signal stays ignored (narrows Q17). M3: `--events` with `-r`, `-c` or `-k` exits with status 1; spec 070 adds it. M4: the report shows the built-in defaults and names `.orenderrc`. M5: `frame_end` lists display outputs only. M6: an unreadable RIB exits with status 255.

| # | Question | Recommendation (planned for) |
|---|---|---|
| M1 | What happens to the data files of a **cancelled** frame: photon maps, irradiance caches, point clouds, the deep shadow map and the baked shadow map? | A. Do not write them, and delete the unfinished deep shadow map, so no file looks complete. The files of finished frames stay. B. Write what exists, as a finished frame does. C. Write them with a marker name. |
| M2 | Q17 says the handlers are installed in every run. A shell script that starts `orender` with `&` gives it `SIGINT` set to "ignored" on purpose, so that Ctrl-C does not reach background work. | A. Respect an inherited "ignored" for `SIGINT` and `SIGTERM`, the usual Unix rule. B. Install always, as Q17 reads literally. |
| M3 | The render server (`-r`) starts itself again after a failure, with the same options, and spec 070 redesigns it. Does this spec cover it? | A. `--events` with `-r`, `-c` or `-k` is a command-line error (status 1), and a server keeps today's signal behaviour: the signal ends it, and the shell shows 130 or 143. Spec 070 adds both. B. Cover it now: append to the file across restarts, and stop the accept loop on a signal. |
| M4 | The report must not call `RiBegin` (FR-016), but `$ORENDERHOME/.orenderrc` is read by `RiBegin` and can change search paths. | A. Report the built-in defaults with the environment expanded, and name the `.orenderrc` file when there is one, so a reader knows it can differ. B. Parse it in a light session. |
| M5 | `frame_end` lists the files written (FR-005). Display drivers do not tell the renderer the final file name (the `rgbe` driver adds `.pic` to a name with no extension). | A. Schema 1.0 lists display outputs only, with the display's name, and `path` only when a file of that name exists after the display finished. Data files are a later MINOR addition. B. Also list the data files now. |
| M6 | A RIB that cannot be read (a damaged compressed file) ends `orender` with status 2, flex's own exit, which neither PR #402 nor this spec's table has. | A. Report it as a severe error through the normal path: status 255, the text goes to stderr as a RIB error, and `session_end` is right. This changes one undocumented status. B. Leave it, and document that `session_end` is wrong in this case. |

## Complexity Tracking

No constitution violation to justify.
