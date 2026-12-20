# Feature Specification: A Machine Interface for orender and sloinfo

**Feature Branch**: `067-machine-interface`

**Created**: 2026-12-20

**Status**: Draft (specify and clarify done; plan next)

**Input**: GitHub issue #349, "Spec 067: machine interface: JSON progress, statistics and diagnostics, a capability report, exit codes, sloinfo --json". The feature description is the block the issue marks for this stage; the rest of the issue is research. The starting tree is master `f35d5193`. The issue was written on master `3a332e31`.

## Measured starting point

Read from the source on master `f35d5193` and from the text of open PR #402; nothing was built or run for this stage.

- **`orender` offers no machine-readable output.** Constitution Principle IV requires "both human-readable and machine-parseable (e.g., JSON) output" for every CLI, and Unix exit codes. `orender` has neither.
  - Progress is the text `Done %3.2f\r`, written by `CRenderer::commit` (`src/ri/render/rendererDisplay.cpp:395-406`) only under `-p` or `Option "statistics" "progress"`. The counter is marked "FIXME: This is not thread safe" (`:398`).
  - End-of-frame statistics are text lines from `CStats::printStats` (`src/common/stats.cpp:137`), called from `src/ri/render/renderer.cpp:1058` only when the `endofframe` level is above 0 (`-t` sets level 3, `orender.cpp:736`, `:888-891`; `-t:N` is the thread count).
  - Diagnostics go through `CDiagnosticSink` (`src/common/diagnostics.h:98`). `CRiDiagnosticSink` (`src/ri/parse/error.cpp:182`) forwards each one to the active `RiErrorHandler` with the `RIE_*` numbers of `translate()` (`:42`) and `toRIE()` (`:159`). Those two functions are private to Scene Interface.
  - The default printing rules (`diagnosticsPrintDefault`, `src/common/diagnostics.cpp:82`) write errors to stderr, and warnings and information to **stdout**. A severe error prints and calls `exit(-1)` on the spot.
  - A diagnostic carries a code, a severity and formatted text. It carries **no file and no line**.
- **Exit status today** (`orender.cpp:919` and the `exit(1)` calls at `:663`, `:669`, `:692`, `:704`, `:713`, `:770`, `:804`, `:818`, `:837`, `:849`): `return (RiLastError != RIE_NOERROR) ? -1 : 0`, so 255 for any error or severe error reported while the RIB was read or rendered; 1 for a command-line error; 0 otherwise. `-h` and `-v` exit 0.
- **PR #402 documents exactly this behaviour** (`man/orender.1`, "Installing and Running"). Its statements are the baseline of this spec: 0 means no error, and warnings never change it; 1 is a command-line error found before anything is rendered; 255 is at least one error or severe error reported while the RIB files were read or rendered. The status is set at the end, so the frames are still rendered and their images written. `-q` hides the messages, not the status. With `ErrorHandler "abort"` the renderer stops at the first error with 255. **An error reported while the renderer starts, before the RIB files are read (a failed connection to a render server), does not change the status.** GitHub #369 (a parse error exited 0) is closed and is the reason the 255 case holds.
- **Capabilities are in registries and queries.**
  - The hider registry (`hiderRegistry()`, `src/ri/hiders/hiderRegistry.h:57`) and the integrator registry (`integratorRegistry()`, `src/ri/transport/integratorRegistry.h:58`) hold names, aliases and provided capabilities with versions. `display-channels` (`src/ri/transport/capability.h:42`) is provided by the reyes/stochastic hider (`src/ri/hiders/stochastic.cpp:1426`) and the raytrace hider (`src/ri/hiders/raytracer.cpp:816`). Each registry registers its built-ins, then the pending static registrations, on its first call (`std::call_once`, `hiderRegistry.cpp:99`, `integratorRegistry.cpp:94`), so a report can read both before `RiBegin` with no session and no new entry point.
  - The Bxdf registry (`src/libshader/closures/bxdfRegistry.h`; four built-ins plus `emissive`, gotcha 56).
  - Display drivers are `<type>.dsply` modules on the display search path, each exporting `orDisplayAbiVersion`.
  - The version is `openrender_version_string()` (`src/common/global.h:33`). The JIT is `OPENRENDER_HAVE_LLVM` and the LLVM version (`config-cmake.h.in:24-27`). OpenImageIO is **not** visible to `orender` as a macro (`HAVE_OIIO` is defined on `ribRender_obj` only, gotcha 45), so the library must be asked at run time.
- **`sloinfo`** (`src/sloinfo/sloinfo.cpp`, 238 lines) reads shaders only through `describeShaderFile` (`src/libshader/include/openrender/ShaderMetadata.h:66`; `Sloinfo_MetadataApiOnly`). The structure already holds format, language and format versions, type, name, `usedParameters`, `hasJitEntry` and, per parameter, name, type, storage, array size, output flag, space, typed defaults (`.rslo`) or default text (`.slo`). Its text output is pinned by `Sloinfo_Output137`. The `locals` member is unused.
- **Precedent:** `oshader --diagnostics=json` (spec 043; `src/oshader/oshader.cpp:114`, `:237`) prints one JSON object per diagnostic on stderr, written by hand. There is no JSON writer in `src/common`.
- **Signals today:** `orender` installs `printStatsHandler` for `SIGHUP` and `SIGINFO` (`orender.cpp:177`, `:268`, `:880`) and ignores `SIGPIPE` only on its network-server paths (`:220`, `:313`, `:488`). The cancel flag is `HIDER_BREAK` (`src/ri/render/renderer.h:41`), read by the job threads (`rendererJobs.cpp:82`) and set when every display has failed (`rendererDisplay.cpp:356`).

### What moved since issue #349 was written

All the issue's line numbers for `orender.cpp`, `rendererDisplay.cpp`, `stats.cpp`, `renderer.cpp`, `diagnostics.h`, `error.cpp`, `hiderRegistry.h`, `integratorRegistry.h`, `global.h`, `ShaderMetadata.h`, `domain-map.txt` and `oshader.cpp` still hold. Three references moved because spec 042 was merged: the capability constant is at `capability.h:42` (was `:39`), the stochastic hider provides it at `stochastic.cpp:1426` (was `:1331`) and the raytrace hider at `raytracer.cpp:816` (was `:808`). The Bxdf registry has a fifth built-in, `emissive`. New facts: PR #402 (above), GitHub #369 closed, and #373 still open.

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
- Q7: A diagnostic carries file and line if the plan measures carrying them through the diagnostic path as small; otherwise the fields are left out of schema 1.0. The message text is never parsed.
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

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A host follows a render through structured events (Priority: P1)

A host (a Blender add-on, a farm adapter, a CI job) starts `orender` with the opt-in events option and reads one JSON object per line from a stream of its own. It learns the session, each frame's start and displays, how far the frame has got, every diagnostic with its RISpec code and severity, the end-of-frame statistics, and how each frame and the session ended, with no scraping of text.

**Why this priority**: it is the point of the spec and what every outside consumer (openrender-blender, orender-dispatch, specs 069 and 070) needs first.

**Independent Test**: render a multi-frame scene at 1 and 4 threads with the option on; every line parses as JSON; each frame has one `frame_begin` and one `frame_end`; progress is monotonic and ends at 1 per frame; the stream ends with `session_end`.

**Acceptance Scenarios**:

1. **Given** a valid scene and the events option, **When** it renders, **Then** the stream is `session`, then per frame `frame_begin`, `progress`..., `stats`, `frame_end`, then `session_end`, every line valid JSON.
2. **Given** a scene with a known error, **When** it renders with the option, **Then** a `diagnostic` event carries the `RIE_*` code number and name, the severity number and name and the message, and the stderr text is what it was without the option.
3. **Given** 8 render threads, **When** the stream is read, **Then** no line is interleaved or truncated and the progress counter never goes backwards.
4. **Given** the option absent, **When** `orender` runs any scene, **Then** its stdout, stderr and every output file are byte-identical to the starting tree.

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
3. **Given** a render stopped by `SIGINT` or `SIGTERM`, **When** it ends, **Then** the status is 128 plus the signal number (130 or 143) and `session_end` carries the same number.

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
- A frame with no buckets (a photon pass, a hider that never commits): `frame_begin` and `frame_end` with no `progress` event (Q8).
- A parse error before any frame: `session`, `diagnostic` events and `session_end`, with no frame events.
- A severe error calls `exit(-1)` inside the default sink: the stream must still end with a `session_end` carrying 255.
- An error raised while the renderer starts (a failed connection to a render server) does not set the exit status today. It is a `diagnostic` event with error severity while `session_end` carries 0; the contract says so and the spec does not change the status.
- Network rendering (`-P:N`, `-s`) and the daemon (`-r`): only the process given the option emits; subprocesses started with `-P:N` are given no events option (Q12). `--events` with `-r`, `-c` or `-k` is a command-line error, status 1 (M3). The text `-q` and `RiErrorIgnore` hide messages but not the status, and `-q` does not hide events (Q4).
- A signal during a frame: the cancel flag stops the frame through `HIDER_BREAK`, every started display finishes, the frame's data files are not written and an unfinished deep shadow map is deleted (M1), `frame_end` has status `cancelled`, later frames are not started, and `session_end` carries 128 plus the signal number (Q13).
- A second `SIGINT` or `SIGTERM`: the process ends at once; the displays and the stream may be left unfinished (Q17).
- `orender` started in the background by a script that set `SIGINT` or `SIGTERM` to "ignored": the signal stays ignored and the render is not cancelled by it (M2).
- A RIB that cannot be read (a damaged compressed file): a severe error, status 255, and `session_end` carries 255 (M6).
- An error reported before the cancellation: the status is still 128 plus the signal number (Q15).
- A signal when no frame is open (reading the RIB, before the first frame): the stream still ends with `session_end` carrying 128 plus the signal number.
- Messages raised before `RiBegin` (argument errors) are events too when the option is already known. A command-line error in the events option itself has no stream to go to and is text on stderr (FR-019).
- A destination that is `-` (stderr) shares the stream with the diagnostic text: lines of both must not interleave within a line.
- Text on stdout that no diagnostic produced (GitHub #373, the RIB lexer's default echo) can corrupt a stream sent to stdout; see Dependencies.
- `sloinfo --json` of a file with no embedded metadata (`NoMetadata`), a `.slo` in a JIT-less build (`Unsupported`): status says so, no parameters are invented.
- Several `sloinfo` files where one fails: one object per file, each with its own status.

## Requirements *(mandatory)*

### Functional Requirements

**Inertness**

- **FR-001**: With none of the new options, every image, file, key and hash, and the bytes `orender` and `sloinfo` write to stdout and stderr, MUST equal the starting tree's. The existing text formats and `Sloinfo_Output137` do not change. `orender --help` is the one text that does change (FR-024), and the change is limited to the new options and the exit-status table.
- **FR-002**: Nothing the new code reads or writes may feed rendering: no sampling, key, bucket order, thread count or output byte depends on whether events are enabled.
- **FR-003**: The spec adds no dependency (Principle V). The JSON writer and the schema check are written in the project.

**Event stream**

- **FR-004**: An opt-in option makes `orender` write JSON Lines (one JSON object per line, UTF-8, RFC 8259) to a destination of its own. The option is `--events <dest>`; `<dest>` is `-` (stderr), `fd:N` (an open file descriptor) or a file path (Q1). `fd:1` is accepted, and the man page warns that other text can reach stdout (Q16). `-` means stderr, not stdout, so plug-in text on stdout does not reach a stream sent there by default.
- **FR-005**: The stream carries these event kinds, each with a `type` field and the schema version where stated: `session` (schema version, openRender version, build options, thread count), `frame_begin` (frame number, resolution, each display's name, type and mode), `progress` (frame, buckets done, buckets total, fraction), `diagnostic`, `stats`, `frame_end` (frame, status, wall and CPU time, output files written) and `session_end` (exit status). The outputs of `frame_end` are the frame's display outputs only, each with its name and type, and a `path` only when a file of that name exists after the display finished; data files (photon maps, caches, shadow maps) are not listed in schema 1.0 (M5).
- **FR-006**: Every line is complete JSON. One writer serialises the events of all threads; a line is never interleaved or cut, at 1 and at 8 threads.
- **FR-007**: Per frame, `progress` fractions never decrease and the last one is 1 for a frame that has buckets. The counter behind them is thread-safe (the current `commit` counter is not). The rate is at most 10 `progress` events per second per process, and the final event of a frame (fraction 1) is always sent (Q3). A frame with no buckets has no `progress` event (Q8).
- **FR-008**: A `diagnostic` carries the `RIE_*` code number and name, the severity number and name, the message, the frame when one is open, and, when the plan measures the carriage as small, the RIB file and line (Q7); otherwise those fields are not in schema 1.0. The message text is never parsed to find them. It never defines a classification of its own. The numbers are the ones the error handler would receive.
- **FR-009**: The events writer is installed beside the existing diagnostic path, never in place of it. `ErrorHandler "ignore"`, `"print"` and `"abort"`, `RiLastError` and the text on stderr behave as before. `-q` does not silence the events (Q4).
- **FR-010**: `stats` carries, as one object, the quantities the end-of-frame text report prints, with the same values. It does not depend on `-p`, the statistics level or `-t`: with events on, every `progress` and `stats` event is sent (Q5).
- **FR-011**: A frame's `frame_end` is written after every started display has finished and carries its display outputs as FR-005 states (M5). The order for a frame is `frame_begin`, `progress`..., `stats`, `frame_end`; the session ends with exactly one `session_end`, written even when the exit is a severe error.
- **FR-012**: A failure to write events (an unopenable destination, a closed pipe) never stops or changes a render, never raises `SIGPIPE` in `orender`, and is reported once on stderr. The exit status does not depend on it, and the render is not failed (Q9).

**Capability report**

- **FR-013**: `orender --capabilities` prints a text report and `orender --capabilities --json` one JSON object, then exits 0 without rendering, writing no image and needing no scene.
- **FR-014**: The report lists: the version; the build options (JIT and the LLVM version, OpenImageIO, OpenEXR, and OpenColorIO once spec 061 lands) and the shader formats this build loads; the hiders with aliases and provided capabilities with versions; the integrators; the Bxdfs with parameter name, type, default and `connectable`; the display drivers found on the display search path with their interface version, read by loading each module, reading `orDisplayAbiVersion` and unloading it (Q6); the shader, texture, display and procedural search paths, as the built-in defaults with the environment expanded, and the `$ORENDERHOME/.orenderrc` file when there is one, because it can change them (M4); and the interface versions (display, shadeop, dlo, implicit, `kRendererServicesVersion`, closure ABI, Bxdf).
- **FR-015**: Every item is read from a registry, the build or a library query at run time. No list is kept by hand, and a hider registered outside the core appears in it.
- **FR-016**: The report can be produced with no `RiBegin` and no renderer session, and does not render, open a display or write outside its own output. It does not parse `.orenderrc` (M4).

**Exit status**

- **FR-017**: One header holds the table of exit statuses, with one name, one number and one meaning per row. The table is printed by `--help`, is the source of the man page text and of the `session_end` `exit` field, and is read by the tests.
- **FR-018**: The statuses documented by PR #402 keep their meaning: 0 no error, 1 command-line error, 255 an error or severe error reported while reading or rendering. Warnings, `-q`, `ErrorHandler "abort"` and the start-up case behave as PR #402 states. A refused or aborted frame and every display failing stay 255 (Q2); the only new status is the cancellation status of FR-020. A RIB that cannot be read (a damaged compressed file), which ends `orender` with flex's status 2 today, is reported as a severe error and ends with 255, so `session_end` carries the real status (M6).
- **FR-019**: A command-line error in the new options (an unknown destination, `--capabilities` with a scene, `--events` with `-r`, `-c` or `-k`) exits 1 and says why on stderr. `--events` with the render server is left to spec 070 (M3).

**Cancellation**

- **FR-020**: `SIGINT` and `SIGTERM` cancel the render (Q13). The handlers are `orender`'s and do no more than set a process cancel flag, which the plan adds in Infra (`src/common/cancel.h`). `HIDER_BREAK` cannot be that flag: `beginFrame()` clears it (`src/ri/render/renderer.cpp:761`), so a signal between frames or while the RIB is read would be lost, and normal completion sets it (`src/ri/render/rendererJobs.cpp:136`), so it cannot say why a frame stopped. It stays the stop flag inside a frame: the dispatcher that sees the cancel flag sets `HIDER_BREAK`, and the parser and a frame about to render read the cancel flag. Then every started display finishes; the frame writes no data files (photon maps, irradiance caches, point clouds, the baked shadow map) and an unfinished deep shadow map is deleted, while the files of finished frames stay (M1); `frame_end` has status `cancelled`; no later frame starts; `session_end` is written; the status is 128 plus the signal number (130 for `SIGINT`, 143 for `SIGTERM`). The handlers are installed in every run, with or without `--events`, except that a `SIGINT` or `SIGTERM` disposition inherited as "ignored" stays ignored (M2, which narrows Q17); a second signal ends the process at once (Q17). A render server (`-r`) keeps today's signal behaviour (M3). The cancellation status wins over an error reported earlier (Q15). The existing `SIGHUP` and `SIGINFO` statistics handlers keep working. Spec 070 reuses this.

**sloinfo**

- **FR-021**: `sloinfo --json` prints, for each file, one JSON object built from `describeShaderFile` alone: status, format, type, name, format and language versions, `usedParameters`, `hasJitEntry`, and per parameter name, type, type name, storage, array size, output flag, space, and typed defaults (`.rslo`) or the stored default text (`.slo`). A field the format does not record is absent. Several files give an array. No new reader is added and no engine library is linked (`Sloinfo_MetadataApiOnly`).
- **FR-022**: The JSON of every shader of the 138 (59 shipped and 79 test shaders) equals the metadata API's structure field for field, in both formats where both exist.
- **FR-023**: UI hints (labels, ranges, widgets) are not shader metadata and are not added.

**Contract and documentation**

- **FR-024**: `orender --help` gains the new options and the exit-status table. No existing line of it changes.
- **FR-025**: The schema is versioned MAJOR.MINOR.PATCH by the constitution's Principle VIII, rule 4 policy applied by analogy: MAJOR breaks, MINOR adds, PATCH fixes without a shape change. `session` carries the schema version; the capability and `sloinfo` objects carry theirs. A contract file and a JSON Schema document every event and are the source the tests validate against (consumers ignore unknown fields, and the optional `job` field is reserved for spec 070, Q11).
- **FR-026**: The documents are: the `orender` and `sloinfo` man pages, `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` (the schema and the exit-status table) and the RIB guide's statistics entry. Documentation-site pages are for the docs session and are not edited here (Principle VII, one-way dependency).

**Architecture**

- **FR-027**: `orender` and `sloinfo` are Consumers and may use any domain (`tests/architecture/domain-map.txt:78`, `:83`). The renderer core gains read-only queries (a progress hook, a capability query and a diagnostic location if Q7's measurement allows it) and two Infra flags it writes and reads: the cancel request and the discard of a cancelled frame's data files (M1). No domain gains an include or link edge, no domain names `orender`, `ctest -L architecture` passes and the allowlist does not grow. A JSON writer shared by `orender`, `sloinfo`, and later specs 069 and 070 lives in `libRIBCommon` (Q14) and depends on nothing.
- **FR-028**: A hider, display or other plug-in interface does not change, and no `kRendererServicesVersion` step is needed unless the plan shows a services member is required, in which case it is a MINOR step with a history entry.

### Key Entities

- **Event**: one JSON object on one line with a `type`; the vocabulary is the contract that specs 069 and 070 reuse.
- **Schema version**: MAJOR.MINOR.PATCH carried by the `session` event and by the capability and `sloinfo` objects.
- **Exit status table**: the one list of numbers, names and meanings.
- **Capability report**: one object describing a build, read from its registries.
- **Shader metadata record**: `ShaderMetadata` of the metadata API, rendered as JSON.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A host reads a complete render of a multi-frame scene, at 1 and at 4 threads, and 100% of lines parse as JSON, each frame has exactly one start and one end, and progress per frame is monotonic and ends at 1.
- **SC-002**: With 8 threads and a diagnostic-heavy scene, 0 lines are interleaved or truncated over repeated runs.
- **SC-003**: With the new options absent, `orender` and `sloinfo` output and every image and file are byte-identical to the starting tree on macOS and Linux (the byte oracle, the everyday suite and the determinism sweep, no entry added).
- **SC-004**: A scene with a known error yields a `diagnostic` whose code, severity and message (and file and line, if Q7's measurement admits them) equal what the error handler receives, in 100% of the table's cases tried.
- **SC-005**: Every row of the exit-status table (0, 1, 255, and 128 plus the signal for `SIGINT` and `SIGTERM`) is produced by a test scene and the same number appears in the man page, `--help` and `session_end`.
- **SC-006**: `orender --capabilities --json` equals the registries in every list, including a test-double hider; `--capabilities` exits 0 and writes nothing else.
- **SC-007**: `sloinfo --json` equals the metadata API on all 138 shaders, in both formats.
- **SC-008**: Every event kind and both reports validate against the published schema, and a renamed field fails the validation.
- **SC-009**: A reader that closes the stream mid-render does not stop the render: the image is written and the render's status is the one it would have had.

## Assumptions

- The starting tree is master `f35d5193`. PR #402 is open (as of 2026-12-20); the spec treats its text as the documented baseline and does not edit what it edits (see Dependencies).
- The text printed by `orender` and `sloinfo` is not changed, with the single exception of `orender --help`, which a test of this spec's choosing may pin; no test of `orender --help` was found in `tests/`.
- The events option implies nothing about the text options: `-p`, `-t` and `-q` keep their present effects on the text. Settled by Q4 and Q5.
- The determinism sweep gains no entry: nothing here changes an image.
- JSON strings are UTF-8; a message with other bytes is escaped as the contract states, never dropped.
- A schema check needs no external validator; the tests use CMake's `string(JSON)` or a small project checker.

## Dependencies

- **GitHub #373** (the RIB lexer echoes unmatched text to stdout) belongs to the bug-fix session. It must be fixed **before implement**, not here, because it can write stray text into a stream sent to stdout. It is a dependency of this spec, not part of its scope.
- **PR #402** documents `orender`'s exit status in `man/orender.1` and in the Installing and Running page. This spec edits `man/orender.1` too (the exit-status table and the new options), so it merges after #402 or resolves a conflict in that file.
- Specs 030 (registries), 033 (the metadata API), 034 and 035 (the Bxdf registry), 037 (plug-in versions) and 043 (the `oshader` JSON precedent) are merged.
- Specs 069 (#351) and 070 (#352) are blocked by this one: they reuse the event vocabulary, the exit statuses and the cancellation.
- openrender-blender and orender-dispatch read this output.

## Open questions

None. Q1 to Q17 and the plan's M1 to M6 are settled in Clarifications above.

## Out of scope

- A network control protocol (spec 070), pixels on a socket (spec 069), XML statistics, any change to the existing text formats, a JSON form of `oshader` beyond spec 043, UI hints in shader metadata, and the Python binding (`prman.py`) reading events.
- Changing the exit-status behaviour PR #402 documents (Q2): a refused or aborted frame and every display failing stay 255; the start-up error that does not set the status is recorded, not fixed. Only the cancellation status is new.
- `--events` with the render server (`-r`) or its child modes (`-c`, `-k`), and the server's signal handling: spec 070 (M3).
- Data files in `frame_end` (M5): a later MINOR addition.
- Forwarding the events of render servers to the client. A process emits only if it was itself given the option (Q12), so a client started with `-s` and `--events` emits its own events and not its servers'.
- Fixing GitHub #373 or the dead `error` rule in `rib.y`.

## Likely overlap with specs 063 and 044

- **Spec 063** (hider frame value) rewrites how `beginFrame()` and the hiders share per-frame state and stops the hiders from reading the bucket-grid members (`xBuckets`, `yBuckets`, the bucket sizes, cluster C) from `CRenderer`. The statics themselves stay, and 063 edits neither `rendererDisplay.cpp` nor `renderer.h`. The progress hook sits in `CRenderer::commit`, which reads `xBuckets`, `yBuckets` and `numRenderedBuckets`; the frame events sit near `beginFrame()` and `endFrame()`. Shared files: `src/ri/render/rendererDisplay.cpp`, `src/ri/render/renderer.cpp`, `src/ri/render/renderer.h`, and `tests/architecture/allowlist.txt` if a line moves. Merge order decides; the hook should read the bucket total through one accessor.
- **Spec 044** (RSL 2.0 structs and arrays) may extend the shader metadata for struct members and arrays. Shared files: `src/libshader/include/openrender/ShaderMetadata.h`, the `.rslo` and `.slo` metadata readers, `src/sloinfo/sloinfo.cpp` and the 138-shader references (`Sloinfo_Output137`, `ShaderMetadata_Shipped`). The `sloinfo --json` schema must allow new optional fields (FR-025, Q11), so a 044 field is a MINOR addition.
