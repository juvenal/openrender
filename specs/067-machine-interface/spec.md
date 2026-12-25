# Feature Specification: A Machine Interface for orender and sloinfo

**Feature Branch**: `067-machine-interface`

**Created**: 2026-12-20

**Status**: specified, clarified, planned and checked (checklist of 2026-12-21; its answers D1 to D15 are applied). The answers O1 to O6 that followed are applied too. No question is open. Next: tasks

**Input**: GitHub issue #349, "Spec 067: machine interface: JSON progress, statistics and diagnostics, a capability report, exit codes, sloinfo --json". The feature description is the block the issue marks for this stage; the rest of the issue is research. The spec was written on master `f35d5193`; the issue on master `3a332e31`. **The starting tree**, the one every "unchanged" in this spec is measured against, is this branch after master is merged into it and before phase 1. That master is `bf193bb5` or newer, so it has PR #402 (`d117147a`) and the fix of GitHub #373 (PR #416, `0d60c15d`).

## Measured starting point

Read from the source on master `f35d5193` and from the text of PR #402; nothing was built or run for this stage. Statements about #402 and #373 were checked again on 2026-12-21 against `origin/master` `bf193bb5`, where `src/orender`, `src/sloinfo`, `src/common` and `src/ri/render` are the same files as in `f35d5193`.

- **`orender` offers no machine-readable output.** Constitution Principle IV requires "both human-readable and machine-parseable (e.g., JSON) output" for every CLI, and Unix exit codes. `orender` has neither.
  - Progress is the text `Done %3.2f\r`, written by `CRenderer::commit` (`src/ri/render/rendererDisplay.cpp:395-406`) only under `-p` or `Option "statistics" "progress"`. The counter is marked "FIXME: This is not thread safe" (`:398`).
  - End-of-frame statistics are text lines from `CStats::printStats` (`src/common/stats.cpp:137`), called from `src/ri/render/renderer.cpp:1058` only when the `endofframe` level is above 0 (`-t` sets level 3, `orender.cpp:736`, `:888-891`; `-t:N` is the thread count).
  - Diagnostics go through `CDiagnosticSink` (`src/common/diagnostics.h:98`). `CRiDiagnosticSink` (`src/ri/parse/error.cpp:182`) forwards each one to the active `RiErrorHandler` with the `RIE_*` numbers of `translate()` (`:42`) and `toRIE()` (`:159`). Those two functions are private to Scene Interface.
  - The default printing rules (`diagnosticsPrintDefault`, `src/common/diagnostics.cpp:82`) write errors to stderr, and warnings and information to **stdout**. A severe error prints and calls `exit(-1)` on the spot.
  - What `CDiagnosticSink` receives is a code, a severity and formatted text, with no file and no line. The text the **error handler** receives does have both: `CRendererContext::RiError` puts `"scene.rib (12): "` in front of every message that is not information (`src/ri/render/rendererContext.cpp:7325`).
- **Exit status today** (`orender.cpp:919` and the `exit(1)` calls at `:663`, `:669`, `:692`, `:704`, `:713`, `:770`, `:804`, `:818`, `:837`, `:849`): `return (RiLastError != RIE_NOERROR) ? -1 : 0`, so 255 for any error or severe error reported while the RIB was read or rendered; 1 for a command-line error; 0 otherwise. `-h` and `-v` exit 0. A stray character in a RIB (`@`, `^`, `~`) is a syntax error since GitHub #373 was fixed, so it ends in 255 too; it used to be printed on stdout and end in 0.
- **PR #402 (merged) documents exactly this behaviour** (the EXIT STATUS section of `man/orender.1`, and "Installing and Running"). Its statements are the baseline of this spec: 0 means no error, and warnings never change it; 1 is a command-line error found before anything is rendered; 255 is at least one error or severe error reported while the RIB files were read or rendered. The status is set at the end, so the frames are still rendered and their images written. `-q` hides the messages, not the status. With `ErrorHandler "abort"` the renderer stops at the first error with 255. **An error reported while the renderer starts, before the RIB files are read (a failed connection to a render server), does not change the status.** GitHub #369 (a parse error exited 0) is closed and is the reason the 255 case holds.
- **Capabilities are in registries and queries.**
  - The hider registry (`hiderRegistry()`, `src/ri/hiders/hiderRegistry.h:57`) and the integrator registry (`integratorRegistry()`, `src/ri/transport/integratorRegistry.h:58`) hold names, aliases and provided capabilities with versions. `display-channels` (`src/ri/transport/capability.h:42`) is provided by the reyes/stochastic hider (`src/ri/hiders/stochastic.cpp:1426`) and the raytrace hider (`src/ri/hiders/raytracer.cpp:816`). Each registry registers its built-ins, then the pending static registrations, on its first call (`std::call_once`, `hiderRegistry.cpp:99`, `integratorRegistry.cpp:94`), so a report can read both before `RiBegin` with no session and no new entry point.
  - The Bxdf registry (`src/libshader/closures/bxdfRegistry.h`; four built-ins plus `emissive`, gotcha 56).
  - Display drivers are `<type>.dsply` modules on the display search path, each exporting `orDisplayAbiVersion`.
  - The version is `openrender_version_string()` (`src/common/global.h:33`). The JIT is `OPENRENDER_HAVE_LLVM` and the LLVM version (`config-cmake.h.in:24-27`). OpenImageIO is **not** visible to `orender` as a macro (`HAVE_OIIO` is defined on `ribRender_obj` only, gotcha 45), so the library must be asked at run time.
- **`sloinfo`** (`src/sloinfo/sloinfo.cpp`, 238 lines) reads shaders only through `describeShaderFile` (`src/libshader/include/openrender/ShaderMetadata.h:66`; `Sloinfo_MetadataApiOnly`). The structure already holds format, language and format versions, type, name, `usedParameters`, `hasJitEntry` and, per parameter, name, type, storage, array size, output flag, space, typed defaults (`.rslo`) or default text (`.slo`). Its text output is pinned by `Sloinfo_Output137`. The `locals` member is unused.
- **Precedent:** `oshader --diagnostics=json` (spec 043; `src/oshader/oshader.cpp:114`, `:237`) prints one JSON object per diagnostic on stderr, written by hand. There is no JSON writer in `src/common`.
- **Signals today:** `orender` installs `printStatsHandler` for `SIGHUP` and `SIGINFO` (`orender.cpp:177`, `:268`, `:880`) and ignores `SIGPIPE` only on its network-server paths (`:220`, `:313`, `:488`). The cancel flag is `HIDER_BREAK` (`src/ri/render/renderer.h:41`), read by the job threads (`rendererJobs.cpp:82`) and set when every display has failed (`rendererDisplay.cpp:356`).

### What moved since issue #349 was written

All the issue's line numbers for `orender.cpp`, `rendererDisplay.cpp`, `stats.cpp`, `renderer.cpp`, `diagnostics.h`, `error.cpp`, `hiderRegistry.h`, `integratorRegistry.h`, `global.h`, `ShaderMetadata.h`, `domain-map.txt` and `oshader.cpp` still hold. Three references moved because spec 042 was merged: the capability constant is at `capability.h:42` (was `:39`), the stochastic hider provides it at `stochastic.cpp:1426` (was `:1331`) and the raytrace hider at `raytracer.cpp:816` (was `:808`). The Bxdf registry has a fifth built-in, `emissive`. New facts: PR #402 (above) is merged, and GitHub #369 and #373 are fixed. #373 also removed the action of the parser's dead `error` rule and moved the lines of `src/ri/parse/rib.y` below its token list by one.

## What RISpec 3.2 says, and where this spec goes past it

- **Section 7.2 and Appendix C.1:** `RiErrorHandler`, `RiErrorIgnore`, `RiErrorPrint`, `RiErrorAbort`, `RiLastError`; the handler receives `(code, severity, message)` with the `RIE_*` values of `ri.h`. A JSON diagnostic carries these two numbers and their names and invents no second classification.
- **Appendix C.2.2 and Table C.2:** the three ways to handle errors (ignore, print to standard error, abort) and the RIB syntax error names. They keep their behaviour; the text on stderr stays the default.
- **Not in RISpec 3.2:** progress, a statistics format, a command line, an exit status. All of this spec's output formats are **openRender extensions**. The model is RISpec 3.3's split of text from structured data: PRMan's `-progress`/`-Progress` and `Option "statistics" "filename"`/`"xmlfilename"`, where text stays as it is and structured data goes to a stream of its own (the 3.3 xmlstats note warns that XML on stdout can be corrupted by plug-ins that also print there). RISpec 3.3 has no JSON; JSON is the extension Principle IV asks for.

## Clarifications

### Session 2026-12-20

The maintainer accepted the recommendation of all 14 open questions as written. They are settled and are worked into the requirements below.

- Q1: The option is `--events <dest>`. `<dest>` is `-` (stderr), `fd:N` or a path. Events never go to stdout by default.
- Q2: Option A. 0, 1 and 255 keep the meaning PR #402 documents. The only new status is for cancellation (Q13). A refused or aborted frame, and every display failing, stay 255; the events say what happened. PR #402's documented behaviour does not change.
- Q3: At most 10 `progress` events per second, plus a final one at 1.
- Q4: `-q` does not silence events.
- Q5: Events do not depend on `-p` or `-t`.
- Q6: The capability report loads each display module, reads its version symbol, unloads it, after the plan checks that no module does work at load.
- Q7: A diagnostic carries file and line if the plan measures carrying them through the diagnostic path as small; otherwise the fields are left out of schema 1.0. The message text is never parsed. (Decided by the plan, research R3: the cost is small, so `file` and `line` **are in schema 1.0**.)
- Q8: A frame with no buckets has `frame_begin` and `frame_end` and no `progress` event.
- Q9: A failing destination is reported once on stderr; the render and its status are unaffected.
- Q10: `sloinfo --json` of a file that fails prints an object with the metadata status and exits 1.
- Q11: Consumers ignore unknown fields. An optional `job` field is reserved in the contract for spec 070.
- Q12: Only the process given the option emits. Subprocesses started with `-P:N` are given no events option.
- Q13: Cancellation by `SIGINT` and `SIGTERM` is in this spec. The status is 128 plus the signal number.
- Q14: The JSON writer lives in `libRIBCommon`.
- Q15 (raised by the clarify scan): when an error was already reported and the render is then cancelled, the signal wins: the status is 128 plus the signal number. The earlier errors stay in the stream as `diagnostic` events.
- Q16 (raised by the clarify scan): `--events fd:1` (stdout) is accepted. The man page warns that other text can reach stdout.
- Q17 (raised by the clarify scan): the `SIGINT` and `SIGTERM` handlers are active in every run, with or without `--events`. A second signal ends the process at once. This changes what Ctrl-C does today: the open displays are finished before the process ends.

### Session 2026-12-20 (maintainer answers to the plan's questions)

The maintainer accepted the recommendation of each of M1 to M6 (plan.md, "Items for the maintainer"). They are worked into the requirements below.

- M1: a cancelled frame writes no data files (photon maps, irradiance caches, point clouds, the baked shadow map); an unfinished deep shadow map is deleted. Display images and the files of finished frames stay.
- M2: an inherited "ignored" disposition of `SIGINT` or `SIGTERM` stays ignored. This narrows Q17: `orender` keeps ignoring Ctrl-C when the script that started it in the background asked for that.
- M3: `--events` together with `-r`, `-c` or `-k` exits with status 1; a render server keeps today's signal behaviour. Spec 070 adds that combination later.
- M4: the capability report shows the built-in search paths with the environment expanded, and names the `.orenderrc` file when there is one.
- M5: `frame_end` lists display outputs only; data files are a later MINOR addition.
- M6: a RIB that cannot be read (a damaged compressed file) is a severe error and exits with status 255, not flex's 2.

### Session 2026-12-21 (maintainer answers to the checklist)

The maintainer accepted the recommendation for each of the fifteen decisions the checklist (`checklists/interface-contract.md`) asked for. They are worked into the requirements below. Where one narrows an earlier answer, it says so.

- D1: the byte-identity promise stays, with five named exceptions, each with its own test: status 255 for an unreadable RIB (M6), the clean stop on `SIGINT` and `SIGTERM`, the PNG close fix, the initialised deep shadow index, and status 255 with one error for a frame whose displays all failed. An internal change with no visible effect, such as the atomic bucket counter, is not an exception.
- D2: a signal that arrives after the last frame has completed does not change the status, because the images are complete: the normal status is used. A signal before that gives 128 plus the signal number. (Narrows Q13 and Q15. Adjusted by O2: the point is the end of the scene input.)
- D3: the signal handlers are installed for a render only: `--capabilities` and `sloinfo` keep the default behaviour of a signal. During start-up the first signal is acted on as soon as start-up ends. A second signal always ends the process at once: the handler calls `_exit`. (Narrows Q17.)
- D4: `--events` given twice is a command-line error, status 1.
- D5: the last `progress` of a frame is 1 only for a frame that completes; a cancelled or failed frame may end lower. (Narrows Q3.)
- D6: the limit of 10 `progress` events per second is per process, and the final event of a frame is always sent.
- D7: command-line errors get codes that this spec assigns, because no error handler ever sees them.
- D8: a `diagnostic` may come after `stats`, at any point before `frame_end`.
- D9: diagnostics raised while the options are read are held and sent after `session`, which is written once all options are read, so `session.threads` is always right. When a command-line error ends the process and `--events` was read, `session`, the held diagnostics and `session_end` are still written.
- D10: an existing events file is overwritten; a new one gets the user's normal permissions (the umask).
- D11: integers and messages are written in full, with no limit. The contract warns that a consumer that reads numbers as doubles loses precision above 2^53.
- D12: while `--capabilities` loads display modules, anything they print on stdout goes to stderr, so the JSON stays valid.
- D13: an unreadable display directory is skipped with a message on stderr.
- D14: `sloinfo.schema.json` requires `name`, `parameters` and the other "present when found" fields of a `found` object, through `oneOf`.
- D15: this spec's last phase writes the version marker, because the Blender add-on depends on the interface, as the completion PR of any spec does under the rule of PR #447: the marker is `<major>.<minor>.0-dev.S.F`, where S counts the spec merges since the last minor's spec and F counts the fix PRs since the last spec; the spec's completion PR sets S to master's S plus one and F to 0, both taken from master's values when the task runs. 067 is not a milestone spec (047, 049, 050 and 051 move the minor instead).

### Session 2026-12-22, analyze stage (maintainer answers; they change no requirement)

The maintainer accepted all the recommendations of the analyze stage:

- A check that needs code from a later phase is its own new test, kept off until that code lands (`MachineInterface_UsageErrors_events`, `MachineInterface_CancelFrame_<hider>_Data`, the `_Stream` tests, `MachineInterface_Interleave_Render`), not an assertion added to an earlier test.
- The JSON writer keeps no state, so `owned-symbols.txt` gains only the cancel flag's symbols; the exact change is shown first.
- `orender_core` (the internal library every `orender` source but `orender.cpp` goes into) is in the plan, with an architecture discovery check at the gate of the phase that creates it.
- The CLAUDE.md count change at the end of converge is a second approval point.
- The JSON leaves out a `stats` ratio whenever its divisor is zero; the text report keeps printing `inf`.
- `MachineInterface_InertText` is green on arrival and is not kept off.
- The cancel handlers are installed in `main()` after the `-r` daemon branch and the stdin check, only for a run that is neither a `-c` child nor a `-k` run, and before `runLocalServers` and `RiBegin`.
- The exact `--help` insertion points are in `printUsage()` (contracts/exit-status.md).

### Session 2026-12-21, tasks stage (maintainer answers; they change no requirement)

The maintainer accepted all eleven recommendations of the tasks stage:

- The byte oracle hashes only the files a scene writes; stdout and stderr stay covered by `MachineInterface_InertText`'s named cases.
- `NEWS.md` and `ChangeLog.md` both get the entry, and either may name the version marker, as older entries do. Only the files under this spec's directory never name the number.
- `DEVNOTES.md` gets a status row for this spec.
- `man/rsloinfo.1` is not corrected here, and #252 stays open; #231 is not claimed.
- The `Sloinfo_JsonFailures` row for a `.slo` in a JIT-less build runs once, at converge, in a small JIT-less tree on the Linux validation host.
- The Linux oracle base is taken at converge, in a separate tree at the merged starting point, never in the spec tree rebuilt.
- `MachineInterface_DriverSelfTest` is accepted as an addition to the test list.
- The `##Creator` line of a written RIB is masked in this spec's oracle copy, and the masking is recorded in `validation.md`.
- The phase and test placements of the tasks stage stand.

### Session 2026-12-21, later (maintainer answers to the questions D1 to D15 raised)

The maintainer accepted the recommendation of each of the five questions O1 to O5.

- O1: `session.threads` is `null` only when a usage error, `-h` or `-v` ends the program before all options are read; otherwise it is the thread count. (Completes D9.)
- O2: the last frame is known only at the end of the scene input, the last scene file when there are several. A signal after that point gives the normal status. A signal before it gives the interrupted status (130 or 143), and a frame that had already finished is still reported `complete`. **This adjusts D2**: "after the last frame has completed" means after the end of the scene input, not after the last `frame_end`.
- O3: `sloinfo` with no file keeps its behaviour: the usage on stderr and status 1. With `--json` it also prints `[]` on stdout. It lists no directory; `man/sloinfo.1`, which says it lists the current directory, is corrected.
- O4: a display directory that does not exist is skipped in silence, as a render does. The message of D13 is only for a directory that exists and cannot be read.
- O5: the eleven ratios of `stats.values` stay optional in the schema; `MachineInterface_Stats` catches a renamed one.
- O6: `-sizereport` is treated like `-h` and `-v`: it ends the program inside the options loop, so `session.threads` is `null`. The wording of O2 above stays as written.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A host follows a render through structured events (Priority: P1)

A host (a Blender add-on, a farm adapter, a CI job) starts `orender` with the opt-in events option and reads one JSON object per line from a stream of its own. It learns the session, each frame's start and displays, how far the frame has got, every diagnostic with its RISpec code and severity, the end-of-frame statistics, and how each frame and the session ended, with no scraping of text.

**Why this priority**: it is the point of the spec and what every outside consumer (openrender-blender, orender-dispatch, specs 069 and 070) needs first.

**Independent Test**: render a multi-frame scene at 1 and 4 threads with the option on; every line parses as JSON; each frame has one `frame_begin` and one `frame_end`; progress is monotonic and ends at 1 for each frame that completes; the stream ends with `session_end`.

**Acceptance Scenarios**:

1. **Given** a valid scene and the events option, **When** it renders, **Then** the stream is `session`, then per frame `frame_begin`, `progress`..., `stats`, `frame_end`, then `session_end`, every line valid JSON.
2. **Given** a scene with a known error, **When** it renders with the option, **Then** a `diagnostic` event carries the `RIE_*` code number and name, the severity number and name and the message, and the stderr text is what it was without the option.
3. **Given** 8 render threads, **When** the stream is read, **Then** no line is interleaved or truncated and the progress counter never goes backwards.
4. **Given** the option absent, **When** `orender` runs any scene, **Then** its stdout, stderr and every output file are byte-identical to the starting tree, apart from what FR-001 names.
5. **Given** a frame that is cancelled or whose displays all fail, **When** the stream is read, **Then** its last `progress` may be below 1 and its `frame_end` says `cancelled` or `display-failed` (D5).

---

### User Story 2 - A host asks what a build can do (Priority: P1)

A host runs `orender --capabilities` (text) or `orender --capabilities --json` and learns the version, build options, shader formats, hiders with aliases and provided capabilities, integrators, Bxdfs with parameters, display drivers found, search paths and interface versions, without rendering and with exit status 0.

**Why this priority**: an add-on must decide which hider, display channels or shader format to offer before it builds a scene; today it can only guess from the version string.

**Independent Test**: register a test-double hider, run `--capabilities --json`, and find it in the output; compare every list with the registries.

**Acceptance Scenarios**:

1. **Given** any build, **When** `orender --capabilities --json` runs, **Then** one JSON object is printed, the process exits 0 and no image or file is written.
2. **Given** a build without the JIT, **When** the report is read, **Then** it lists no `slo` format and no LLVM version; a build with OpenImageIO lists it, found by asking the library.
3. **Given** a hider registered by a program outside the core, **When** the report is read, **Then** that hider appears with its aliases and capabilities.

---

### User Story 3 - A script tells outcomes apart by exit status (Priority: P1)

A script or job manager reads a documented table of exit statuses, printed by `--help`, and can tell success (0), a command-line error (1), an error reported while reading or rendering (255) and a cancellation by signal (128 plus the signal number). A refused or aborted frame and a display failure are not separate statuses: they end in 255, and the `frame_end` and `diagnostic` events say which it was.

**Why this priority**: Principle IV requires it, and farm schedulers must decide retry or fail from the status alone.

**Independent Test**: one scene per table row (0, 1, 255 for a parse error, 255 for a refused frame, 255 for every display failing, 130, 143); each ends with that status; the `session_end` event carries the same status.

**Acceptance Scenarios**:

1. **Given** the documented statuses 0, 1 and 255 of PR #402, **When** the spec is implemented, **Then** every situation PR #402 describes ends with the status it describes, and a refused or aborted frame and every display failing still end in 255 (Q2).
2. **Given** `--help`, **When** it prints, **Then** the table is in it and is the table the tests read.
3. **Given** a render stopped by `SIGINT` or `SIGTERM`, **When** it ends, **Then** the status is 128 plus the signal number (130 for `SIGINT`, 143 for `SIGTERM`) and `session_end` carries the same number.
4. **Given** a signal that arrives after the last frame has completed, **When** the process ends, **Then** the status is the one the run would have had without the signal (D2).

---

### User Story 4 - A tool reads shader metadata as JSON (Priority: P1)

A tool runs `sloinfo --json <file>...` and receives the metadata of each shader: one JSON object per file, or an array for several, from the metadata API only.

**Why this priority**: the Blender add-on builds shader UIs from parameter lists and cannot parse the text form reliably.

**Independent Test**: on all 138 shaders, in both formats, the JSON equals the metadata API's fields one for one.

**Acceptance Scenarios**:

1. **Given** a `.rslo` shader, **When** `sloinfo --json` runs, **Then** it prints status, format, type, name, versions, `usedParameters` and each parameter with typed defaults.
2. **Given** a `.slo` shader, **When** it runs, **Then** each parameter carries the stored default text, and a field the format does not record is absent, never invented.
3. **Given** a file that cannot be read, **When** it runs, **Then** an object with the metadata status is printed for it and the exit status is 1 (Q10).
4. **Given** no `--json`, **When** `sloinfo` runs, **Then** its text output is byte-identical (`Sloinfo_Output137`).

---

### User Story 5 - A consumer can rely on the schema (Priority: P2)

A developer of openrender-blender, orender-dispatch or specs 069 and 070 reads a contract file and a JSON Schema and builds against a versioned vocabulary that later MINOR releases extend without breaking them.

**Why this priority**: others reuse the vocabulary; a break costs more than a missing field.

**Independent Test**: the tests validate every event kind and the capability and `sloinfo` objects against the schema; a mutation that renames a field fails them.

**Acceptance Scenarios**:

1. **Given** the schema version in `session`, **When** a later release adds a field, **Then** consumers that ignore unknown fields keep working and the version's MINOR is stepped.
2. **Given** spec 070's job id, **When** it is added, **Then** it is the optional `job` field the contract reserves, not a new event kind (Q11).

---

### Edge Cases

- The events destination cannot be opened, or is closed by the reader (a broken pipe) mid-render: the render must finish and the image must be written; the failure is reported once on stderr, and the status is the one the render would have had (Q9). A broken pipe must not kill `orender` with `SIGPIPE`.
- A scene with no `FrameBegin`: one implicit frame; its frame number is defined in the contract.
- A frame with no buckets (a photon pass, a hider that never commits): `frame_begin`, `stats` and `frame_end` with no `progress` event (Q8).
- A parse error before any frame: `session`, `diagnostic` events and `session_end`, with no frame events.
- A severe error calls `exit(-1)` inside the default sink: the stream must still end with a `session_end` carrying 255.
- An error raised while the renderer starts (a failed connection to a render server) does not set the exit status today. It is a `diagnostic` event with error severity while `session_end` carries 0; the contract says so and the spec does not change the status.
- Network rendering (`-P:N`, `-s`) and the daemon (`-r`): only the process given the option emits; subprocesses started with `-P:N` are given no events option (Q12). `--events` with `-r`, `-c` or `-k` is a command-line error, status 1 (M3). So is `--events` given twice (D4): the first one keeps the stream. The text `-q` and `RiErrorIgnore` hide messages but not the status, and `-q` does not hide events (Q4).
- A signal during a frame: the cancel flag stops the frame through `HIDER_BREAK`, every started display finishes, the frame's data files are not written and an unfinished deep shadow map is deleted (M1), `frame_end` has status `cancelled`, later frames are not started, and `session_end` carries 128 plus the signal number (Q13).
- A second `SIGINT` or `SIGTERM`: the process ends at once; the displays and the stream may be left unfinished (Q17, D3).
- A signal during start-up (starting subprocesses, connecting to render servers, reading `.orenderrc`): it is acted on as soon as start-up ends, and no frame starts (D3).
- A signal while the options are read, or in a run that renders nothing (`--capabilities`, `-h`, `-v`, `-sizereport`, `-k`, `sloinfo`): the default behaviour, because no handler is installed (D3).
- A signal after the last frame has completed: the normal status (D2), once the scene input has been read to its end (O2). A signal after the last `frame_end` but before the end of the input gives 130 or 143, and that `frame_end` stays `complete`.
- `orender` started in the background by a script that set `SIGINT` or `SIGTERM` to "ignored": the signal stays ignored and the render is not cancelled by it (M2).
- A RIB that cannot be read (a damaged compressed file): a severe error, status 255, and `session_end` carries 255 (M6).
- A stray character in a RIB: a syntax error like any other, status 255 (GitHub #373, fixed before this spec).
- An error reported before the cancellation: the status is still 128 plus the signal number (Q15), unless D2 applies.
- A signal when no frame is open (reading the RIB, before the first frame): the stream still ends with `session_end` carrying 128 plus the signal number.
- Messages raised before `RiBegin` (argument errors) are events too when `--events` was already read. They are held and sent after `session` (D9). A malformed value of the events option itself has no stream to go to and is text on stderr (FR-019).
- A diagnostic raised after the frame's `stats`: it comes before `frame_end` (D8).
- An events path that names an existing file: it is overwritten (D10).
- A display module that prints when it is loaded, or a display directory that cannot be read, during `--capabilities`: the JSON on stdout stays one valid object, the text goes to stderr and the status is 0 (D12, D13).
- A destination that is `-` (stderr) shares the stream with the diagnostic text: lines of both must not interleave within a line.
- Text on stdout that no diagnostic produced (a shader's `printf`, a plug-in) can corrupt a stream sent to stdout with `fd:1`. The RIB lexer no longer adds any (GitHub #373 is fixed).
- `sloinfo --json` of a file with no embedded metadata (`NoMetadata`), a `.slo` in a JIT-less build (`Unsupported`): status says so, no parameters are invented. The `Unsupported` case is exercised once, at converge, in a small JIT-less tree on the Linux validation host (tasks stage, 2026-12-21).
- Several `sloinfo` files where one fails: one object per file, each with its own status.

## Requirements *(mandatory)*

### Functional Requirements

**Inertness**

- **FR-001**: With none of the new options, every image, file, key and hash, and the bytes `orender` and `sloinfo` write to stdout and stderr, MUST equal the starting tree's. The existing text formats and `Sloinfo_Output137` do not change. The exceptions are named here and there are no others.
  - Five changes happen without any new option, each with its own test (D1; the tests are in `contracts/checks-and-tests.md`):
    1. a RIB that cannot be read ends with 255 and a RIB error message, where flex printed its own text and ended with 2 (M6);
    2. `SIGINT` and `SIGTERM` stop a render cleanly and give 130 or 143, where the process died at once (FR-020);
    3. a PNG image closed before all its rows were written is a valid file, where libpng ended the process with `abort()`;
    4. a deep shadow map closed before all its tiles were written has zeros in its index, where the bytes were undefined.
    5. a frame whose displays have all failed, at start or while data was sent, reports one error and ends the run with 255, naming the frame when the scene numbers its frames and no frame when it does not (no `FrameBegin`), where it reported nothing and ended with 0: a script that reads the status would otherwise take a frame with no image for a success (decided by the maintainer, 2026-12-23; a frame with some displays still working reports nothing, as before).
  - `orender --help` gains the new options and the exit-status table (FR-024).
  - The version string carries the new marker wherever it is written as text: `orender -v`, `oshader -v`, `orender-wire`, the `##Creator` line of a written RIB (`src/ri/output/ribOut.cpp:151`), the host information given to a display driver, and package names (FR-029, D15; `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md`, "Version marker").
  - A change inside the program that nothing outside can see is not an exception. The bucket counter that becomes atomic is one: the text of `-p` stays the same.
- **FR-002**: Nothing the new code reads or writes may feed rendering: no sampling, key, bucket order, thread count or output byte depends on whether events are enabled.
- **FR-003**: The spec adds no dependency (Principle V). The JSON writer and the schema check are written in the project.

**Event stream**

- **FR-004**: An opt-in option makes `orender` write JSON Lines (one JSON object per line, UTF-8, RFC 8259) to a destination of its own. The option is `--events <dest>`; `<dest>` is `-` (stderr), `fd:N` (an open file descriptor) or a file path (Q1). An existing file is overwritten and a new one gets the user's normal permissions, those the umask leaves (D10). `fd:1` is accepted, and the man page warns that other text can reach stdout (Q16). `-` means stderr, not stdout, so plug-in text on stdout does not reach a stream sent there by default.
- **FR-005**: The stream carries these event kinds, each with a `type` field and the schema version where stated: `session` (schema version, openRender version, build options, thread count), `frame_begin` (frame number, resolution, each display's name, type and mode), `progress` (frame, buckets done, buckets total, fraction), `diagnostic`, `stats`, `frame_end` (frame, status, wall and CPU time, output files written) and `session_end` (exit status). The outputs of `frame_end` are the frame's display outputs only, without the `framebuffer` display, which writes no file, each with its name and type, and a `path` only when a file of that name exists after the display finished; data files (photon maps, caches, shadow maps) are not listed in schema 1.0 (M5). `session` is the first line; it is written once all options are read, so its thread count is the one in effect. Diagnostics raised while the options are read are held and follow it. When a command-line error ends the process after `--events` was read, `session`, the held diagnostics and `session_end` are still written (D9). `threads` is then `null` when a usage error, `-h`, `-v` or `-sizereport` ended the process before all options were read (O1, O6), and the thread count otherwise.
- **FR-006**: Every line is complete JSON. One writer serialises the events of all threads; a line is never interleaved or cut, at 1 and at 8 threads. Integers and messages are written in full: there is no limit on a value or on a length, and no two reports are merged (D11).
- **FR-007**: Per frame, `progress` fractions never decrease. The last one is 1 for a frame that has buckets and completes; a cancelled frame, or one whose displays all failed, may end lower (D5). The counter behind them is thread-safe (the current `commit` counter is not). The rate is at most 10 `progress` events per second for the whole process, not for each frame, and the final event of a frame (fraction 1) is always sent (Q3, D6). A frame with no buckets has no `progress` event (Q8).
- **FR-008**: A `diagnostic` carries the `RIE_*` code number and name, the severity number and name, the message, the frame when one is open, and the RIB file and line when a RIB is being read (Q7, research R3). The message text is never parsed to find them. The numbers are the ones the error handler receives, and the event never defines a classification of its own. Command-line errors are the one case no error handler sees: this spec assigns each of them a `RIE_*` code and a severity from the same list, in the table of `contracts/events.md` (D7).
- **FR-009**: The events writer is installed beside the existing diagnostic path, never in place of it. `ErrorHandler "ignore"`, `"print"` and `"abort"`, `RiLastError` and the text on stderr behave as before. `-q` does not silence the events (Q4).
- **FR-010**: `stats` carries, as one object, the quantities the end-of-frame text report prints, with the same values. It does not depend on `-p`, the statistics level or `-t`: with events on, they are sent whatever those options say (Q5). Every frame that has a `frame_end` has exactly one `stats`, whatever its status. The names of the quantities, and whether each one belongs to the frame or to the session, are part of the contract. The schema requires every quantity that is always present, so a renamed one fails it. A ratio is absent from the JSON whenever its divisor is 0 (never `inf` or `NaN`; the text report keeps printing what it prints, `inf` included) and stays optional in the schema: a renamed ratio fails `MachineInterface_Stats` (O5).
- **FR-011**: A frame's `frame_end` is written after every started display has finished and carries its display outputs as FR-005 states, `framebuffer` left out (M5). The order for a frame is `frame_begin`, `progress`..., `stats`, `frame_end`; a `diagnostic` may come anywhere between `frame_begin` and `frame_end`, after `stats` too (D8). The session ends with exactly one `session_end`, written even when the exit is a severe error.
- **FR-012**: A failure to write events (a well-formed destination that cannot be opened, a closed pipe, a full disk) never stops or changes a render, never raises `SIGPIPE` in `orender`, and is reported once on stderr. The exit status does not depend on it, and the render is not failed (Q9).

**Capability report**

- **FR-013**: `orender --capabilities` prints a text report and `orender --capabilities --json` one JSON object, then exits 0 without rendering, writing no image and needing no scene. Nothing but the report reaches stdout: while display modules are loaded, what they print on stdout goes to stderr (D12).
- **FR-014**: The report lists: the version; the build options (JIT and the LLVM version, OpenImageIO, OpenEXR, and OpenColorIO once spec 061 lands) and the shader formats this build loads, in the order the renderer tries them when a scene states no preference; the hiders with aliases and provided capabilities with versions; the integrators; the Bxdfs with parameter name, type, default and `connectable`; the display drivers found on the display search path with their interface version, read by loading each module, reading `orDisplayAbiVersion` and unloading it (Q6), where a directory that exists and cannot be read is skipped with a message on stderr (D13) and one that does not exist is skipped in silence, as a render does (O4); the shader, texture, display and procedural search paths, as the built-in defaults with the environment expanded, and the `$ORENDERHOME/.orenderrc` file when there is one, because it can change them (M4); and the interface versions (display, shadeop, dlo, implicit, `kRendererServicesVersion`, closure ABI, Bxdf).
- **FR-015**: Every item is read from a registry, the build or a library query at run time. No list is kept by hand, and a hider registered outside the core appears in it.
- **FR-016**: The report can be produced with no `RiBegin` and no renderer session, and does not render, open a display or write outside its own output. It does not parse `.orenderrc` (M4).

**Exit status**

- **FR-017**: One header holds the table of exit statuses, with one name, one number and one meaning per row. The table is printed by `--help`, is the source of the man page text and of the `session_end` `exit` field, and is read by the tests.
- **FR-018**: The statuses documented by PR #402 keep their meaning: 0 no error, 1 command-line error, 255 an error or severe error reported while reading or rendering (a stray RIB character included, since GitHub #373). Warnings, `-q`, `ErrorHandler "abort"` and the start-up case behave as PR #402 states. A refused or aborted frame and every display failing stay 255 (Q2); the only new status is the cancellation status of FR-020. A RIB that cannot be read (a damaged compressed file), which ends `orender` with flex's status 2 today, is reported as a severe error and ends with 255, so `session_end` carries the real status (M6).
- **FR-019**: A command-line error in the new options exits 1 and says why on stderr, also with `-q`. The errors are:
  - `--events` with no value, with an empty value, or with `fd:` and no number (a malformed destination);
  - `--events` given twice, with the same destination or not (D4);
  - `--events` with `-r`, `-c` or `-k` (M3; the render server is left to spec 070);
  - `--capabilities` with a scene, or with `--events`;
  - `--json` without `--capabilities`.

  A destination that is well formed but cannot be opened is not one of them: it is FR-012's case, and the render runs.

**Cancellation**

- **FR-020**: `SIGINT` and `SIGTERM` cancel the render (Q13). The handlers are `orender`'s. For the first signal a handler does no more than record its number in a process cancel flag, which the plan adds in Infra (`src/common/cancel.h`). For a second signal, the handler calls `_exit` with 128 plus that signal's number, so the process ends at once (Q17, D3). `HIDER_BREAK` cannot be that flag: `beginFrame()` clears it (`src/ri/render/renderer.cpp:761`), so a signal between frames or while the RIB is read would be lost, and normal completion sets it (`src/ri/render/rendererJobs.cpp:136`), so it cannot say why a frame stopped. It stays the stop flag inside a frame: the dispatcher that sees the cancel flag sets `HIDER_BREAK`, and the parser and a frame about to render read the cancel flag. Then every started display finishes; the frame writes no data files (photon maps, irradiance caches, point clouds, the baked shadow map) and an unfinished deep shadow map is deleted, while the files of finished frames stay (M1); `frame_end` has status `cancelled`; no later frame starts; `session_end` is written; the status is 128 plus the signal number (130 for `SIGINT`, 143 for `SIGTERM`). The cancellation status wins over an error reported earlier (Q15).

  A signal that arrives after the last frame has completed does not change the status: the images are complete, so the normal status is used (D2). `orender` knows that the last frame has completed only at the end of the scene input, the last scene file when there are several (O2): a signal before that point gives 128 plus the signal number, and a frame that had already finished keeps `frame_end` status `complete`.

  The handlers are installed for a render only, with or without `--events`, once the options are read and before start-up begins (D3). Start-up is the starting of subprocesses and `RiBegin`, which connects to render servers and reads `.orenderrc`; a first signal during it is acted on as soon as it ends. A run that renders nothing (`--capabilities`, `-h`, `-v`, `-k`) and `sloinfo` keep the default behaviour of a signal. A `SIGINT` or `SIGTERM` disposition inherited as "ignored" stays ignored (M2, which narrows Q17). A render server (`-r`) keeps today's signal behaviour (M3). The existing `SIGHUP` and `SIGINFO` statistics handlers keep working. Spec 070 reuses this.

**sloinfo**

- **FR-021**: `sloinfo --json` prints, for each file, one JSON object built from `describeShaderFile` alone: status, format, type, name, format and language versions, `usedParameters`, `hasJitEntry`, and per parameter name, type, type name, storage, array size, output flag, space, and typed defaults (`.rslo`) or the stored default text (`.slo`). A field the format does not record is absent. Several files give an array. With no file argument `sloinfo` keeps its behaviour, the usage on stderr and status 1, and with `--json` it also prints an empty array; it lists no directory, and `man/sloinfo.1` is corrected where it says it does (O3). No new reader is added and no engine library is linked (`Sloinfo_MetadataApiOnly`).
- **FR-022**: The JSON of every shader of the 138 (59 shipped and 79 test shaders) equals the metadata API's structure field for field, in both formats where both exist.
- **FR-023**: UI hints (labels, ranges, widgets) are not shader metadata and are not added.

**Contract and documentation**

- **FR-024**: `orender --help` gains the new options and the exit-status table. No existing line of it changes. `man/orender.1` already has an EXIT STATUS section (PR #402): it gains the cancellation rows and the unreadable RIB.
- **FR-025**: The schema is versioned MAJOR.MINOR.PATCH by the constitution's Principle VIII, rule 4 policy applied by analogy: MAJOR breaks, MINOR adds, PATCH fixes without a shape change. `session` carries the schema version; the capability and `sloinfo` objects carry theirs. A contract file and a JSON Schema document every event and are the source the tests validate against (consumers ignore unknown fields, and the optional `job` field is reserved for spec 070, Q11).
- **FR-026**: The documents are: the `orender` and `sloinfo` man pages, `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` (the schema and the exit-status table) and the RIB guide's statistics entry. Documentation-site pages are for the docs session and are not edited here (Principle VII, one-way dependency).

**Architecture**

- **FR-027**: `orender` and `sloinfo` are Consumers and may use any domain (`tests/architecture/domain-map.txt:78`, `:83`). The renderer core gains read-only queries (a progress hook, a capability query and the location of a diagnostic, Q7) and two Infra flags it writes and reads: the cancel request and the discard of a cancelled frame's data files (M1). No domain gains an include or link edge, no domain names `orender`, `ctest -L architecture` passes and the allowlist does not grow. A JSON writer shared by `orender`, `sloinfo`, and later specs 069 and 070 lives in `libRIBCommon` (Q14) and depends on nothing.
- **FR-028**: A hider, display or other plug-in interface does not change, and no `kRendererServicesVersion` step is needed unless the plan shows a services member is required, in which case it is a MINOR step with a history entry.

**Version marker**

- **FR-029**: The last implement phase writes the version marker (the default of `OPENRENDER_VERSION_PRERELEASE` in the root `CMakeLists.txt`) as the completion PR of a spec does, under the rule of PR #447 in `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` for a change the Blender add-on must pin (D15): the marker is `dev.S.F`, S goes up by one and F is set to 0, both taken from master's values when the task runs. Until PR #447 is on master the default may still be a single number: the task reads whatever master has when it runs. No file under `specs/067-machine-interface/` names the number; the `NEWS.md` and `ChangeLog.md` entries may name it, as older entries do (tasks stage, 2026-12-21). Master's marker may have been moved by a minor-version bump or by fix PRs: S and F are still taken from whatever master has when the task runs. If master is merged into the branch after that phase, the marker is written again from master's new values (S plus one, F 0): when both sides have written the same value, git reports no conflict.

### Key Entities

- **Event**: one JSON object on one line with a `type`; the vocabulary is the contract that specs 069 and 070 reuse.
- **Schema version**: MAJOR.MINOR.PATCH carried by the `session` event and by the capability and `sloinfo` objects.
- **Exit status table**: the one list of numbers, names and meanings.
- **Capability report**: one object describing a build, read from its registries.
- **Shader metadata record**: `ShaderMetadata` of the metadata API, rendered as JSON.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A host reads a complete render of a multi-frame scene, at 1 and at 4 threads, and 100% of lines parse as JSON, each frame has exactly one start and one end, and progress per frame is monotonic and ends at 1 (each of these frames completes; a cancelled or failed frame may end lower, D5).
- **SC-002**: With 8 threads and a diagnostic-heavy load, 0 lines are interleaved, truncated or lost in 20 runs.
- **SC-003**: With the new options absent, `orender` and `sloinfo` output and every image and file are byte-identical to the starting tree on macOS and Linux (the byte oracle, the everyday suite and the determinism sweep, no entry added), apart from what FR-001 names. Each of its five exceptions has a test that fails on the starting tree. The recorded text of the statistics report is compared with only its times, its memory figures and the version string masked; `contracts/checks-and-tests.md` lists each masked field.
- **SC-004**: For every one of the named cases C1 to C10 of `contracts/checks-and-tests.md` (syntax error, stray character, missing shader, missing file, warning, refused frame, error in a nested archive, report from a render thread, severe error, start-up error), the `diagnostic` has the code, severity and message the error handler receives, and the file and line of the message's prefix. For C10, which is reported before a handler exists, they are the values the case states. Every command-line error of the table in `contracts/events.md` yields the code and severity that table assigns, because no handler sees it (D7).
- **SC-005**: Every row of the exit-status table (0, 1, 255, 130 for `SIGINT` and 143 for `SIGTERM`, both signals tested) is produced by a test and the same number appears in the man page, `--help` and `session_end`.
- **SC-006**: `orender --capabilities --json` equals the registries in every list, including a test-double hider; `--capabilities` exits 0 and writes nothing else.
- **SC-007**: `sloinfo --json` equals the metadata API on all 138 shaders, in both formats.
- **SC-008**: Every event kind and both reports validate against the published schema, and a renamed field fails the validation, an always-present quantity in `stats.values` included. A renamed ratio, optional in the schema, fails `MachineInterface_Stats` instead (O5).
- **SC-009**: A reader that closes the stream mid-render does not stop the render: the image is written and the render's status is the one it would have had.
- **SC-010**: A first `SIGINT` or `SIGTERM` during a frame, under each of the four hiders and at 1 and 4 threads: every started display is finished and its file opens, the frame's `frame_end` says `cancelled`, none of its data files is written, the files of the frames before it are unchanged, no later frame starts, and `session_end` is the last line.
- **SC-011**: A signal sent after the last frame has completed leaves the status the run would have had, and a second signal during a render ends the process without waiting for the frame.

## Assumptions

- PR #402 is merged; its text is the documented baseline, and this spec adds to it (see Dependencies).
- The text printed by `orender` and `sloinfo` is not changed apart from what FR-001 names. No test of `orender --help` was found in `tests/`; `MachineInterface_InertText` pins it.
- The events option implies nothing about the text options: `-p`, `-t` and `-q` keep their present effects on the text. Settled by Q4 and Q5.
- The determinism sweep gains no entry: nothing here changes an image.
- JSON strings are UTF-8; a message with other bytes is escaped as the contract states, never dropped.
- A schema check needs no external validator; the tests use CMake's `string(JSON)` or a small project checker.

## Dependencies

- **GitHub #373** (the RIB lexer echoed unmatched text to stdout) is fixed on master (PR #416, `0d60c15d`). Nothing stray reaches a stream sent to stdout from the lexer any more, and a stray character is a syntax error that ends in 255.
- **PR #402** (merged, `d117147a`) documents `orender`'s exit status in `man/orender.1` and in the Installing and Running page. This spec extends the EXIT STATUS section of `man/orender.1`.
- Both come into this branch when master is merged into it, before phase 1.
- Specs 030 (registries), 033 (the metadata API), 034 and 035 (the Bxdf registry), 037 (plug-in versions) and 043 (the `oshader` JSON precedent) are merged.
- Specs 069 (#351) and 070 (#352) are blocked by this one: they reuse the event vocabulary, the exit statuses and the cancellation.
- openrender-blender and orender-dispatch read this output.

## Open questions

None. Q1 to Q17, M1 to M6, D1 to D15 and O1 to O6 are settled in Clarifications above.

## Out of scope

- A network control protocol (spec 070), pixels on a socket (spec 069), XML statistics, any change to the existing text formats, a JSON form of `oshader` beyond spec 043, UI hints in shader metadata, and the Python binding (`prman.py`) reading events.
- Changing the exit-status behaviour PR #402 documents (Q2): a refused or aborted frame and every display failing stay 255; the start-up error that does not set the status is recorded, not fixed. Only the cancellation status is new.
- `--events` with the render server (`-r`) or with `-c` and `-k`, and the server's signal handling: spec 070 (M3).
- Data files in `frame_end` (M5): a later MINOR addition.
- Forwarding the events of render servers to the client. A process emits only if it was itself given the option (Q12), so a client started with `-s` and `--events` emits its own events and not its servers'.
- Any further change to the RIB lexer or grammar beyond stopping at a statement; GitHub #373 is fixed on master.

## Likely overlap with specs 063 and 044

- **Spec 063** (hider frame value) rewrites how `beginFrame()` and the hiders share per-frame state and stops the hiders from reading the bucket-grid members (`xBuckets`, `yBuckets`, the bucket sizes, cluster C) from `CRenderer`. The statics themselves stay, and 063 edits neither `rendererDisplay.cpp` nor `renderer.h`. The progress hook sits in `CRenderer::commit`, which reads `xBuckets`, `yBuckets` and `numRenderedBuckets`; the frame events sit near `beginFrame()` and `endFrame()`. Shared files: `src/ri/render/rendererDisplay.cpp`, `src/ri/render/renderer.cpp`, `src/ri/render/renderer.h`, and `tests/architecture/allowlist.txt` if a line moves. Merge order decides; the hook should read the bucket total through one accessor.
- **Spec 044** (RSL 2.0 structs and arrays) may extend the shader metadata for struct members and arrays. Shared files: `src/libshader/include/openrender/ShaderMetadata.h`, the `.rslo` and `.slo` metadata readers, `src/sloinfo/sloinfo.cpp` and the 138-shader references (`Sloinfo_Output137`, `ShaderMetadata_Shipped`). The `sloinfo --json` schema must allow new optional fields (FR-025, Q11), so a 044 field is a MINOR addition.
