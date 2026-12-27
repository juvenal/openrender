# Research: A Machine Interface for orender and sloinfo

**Date**: 2026-12-20 | **Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

Method: reading the worktree at `68dd8463` (code equal to master `f35d5193`). Nothing was built or run. Line numbers of `src/ri/parse/rib.y` are those of `origin/master` `bf193bb5`, checked on 2026-12-21 (the fix of GitHub #373 moved them by one); the other files cited here are the same on both. What only a run can settle is in R20, as the first implement tasks. Entries marked **(D*n*)** or **(O*n*)** apply the decisions of 2026-12-21, or name a question that is still open (both in spec.md). Entries marked **(M*n*)** rest on an item of plan.md that the maintainer answered on 2026-12-20, accepting each recommendation.

## R1. One JSON appender in libRIBCommon; `oshader` keeps its own

- **Decision**: `src/common/jsonWriter.{h,cpp}`, a class that appends to a `std::string`: objects, arrays, strings, integers, `float`, `double`, booleans, null. It performs no I/O and includes only the standard library. `oshader`'s 37-line function stays as it is.
- **Evidence**: `appendJsonString` (`src/oshader/oshader.cpp:199-235`) escapes `"`, `\`, the five short escapes and other controls as `\u00xx`, and copies every other byte as it is. It writes strings only, into one flat object (`printRecord`, `:237`). It has no numbers, arrays or nesting, and a byte that is not UTF-8 makes invalid JSON.
- **Rules of the new one**: valid UTF-8 is copied; a byte that is not part of valid UTF-8 is written as `\u00xx` with the byte's value, so nothing is dropped (spec, Assumptions). A `float` is written with `std::to_chars`, the shortest text that reads back to the same `float`. JSON has no infinity or NaN: these are the strings `"Infinity"`, `"-Infinity"` and `"NaN"`.
- **Why not move `oshader` to it now**: its output is pinned byte for byte by spec 043's tests and is not in this spec's scope. For valid UTF-8 both writers give the same string text, so a later change is small.
- **Checks it must pass**: archcheck (`src/common/` is Infra, `domain-map.txt:18`, so it may include nothing of the project outside Infra); `Common_StateOwnership` (one definer per process-wide symbol: the new symbols are added to `tests/unit/common/owned-symbols.txt`); the Linux link with `--no-undefined`. `libRIBCommon` has no export list, so nothing else is needed for `orender` and `sloinfo` to call it. `Sloinfo_MetadataApiOnly` forbids headers under `libshader/` other than `ShaderMetadata.h` and the inspection parser's (`tests/architecture/check_sloinfo_api_only.cmake`), so `common/jsonWriter.h` passes it as it is. `sloinfo` must link `openrendercommon` itself (it gets it through `libRSLInfo` today).
- **Alternatives**: a header-only writer in each tool (two copies drift); a third-party JSON library (Principle V).

## R2. The diagnostic hook is an observer called where the handler is called

- **Decision**: the Scene Interface owns `IDiagnosticObserver` and a slot that is null by default. `CRendererContext::RiError` calls it just before `errorHandler(code, severity, tmp)`. Before a context exists, `orender` installs its own `CDiagnosticSink`, which reports to the same observer and then calls `diagnosticsPrintDefault`. It is installed only with `--events`.
- **Evidence**: every report goes `error()` → `dispatch` (`src/common/diagnostics.cpp:110`) → `CRiDiagnosticSink::report` (`src/ri/parse/error.cpp:184`) → `renderMan->RiError` → the handler (`src/ri/render/rendererContext.cpp:7349`). A sink placed in front is not enough: `riDiagnosticsAttach` (`error.cpp:203`) replaces the installed sink and does not forward to it, and the final text is only known inside `RiError`. The handler itself cannot be the hook: the scene can replace it (`ErrorHandler`, `rib.y:3141`), and `-q` does (`orender.cpp:887`).
- **Consequence**: the handler, `RiLastError` and the text on stderr are untouched (FR-009), and `-q` does not silence events (Q4).
- **`RIE_LOG` is not reported**: `RiError` appends those messages to the `filelog` option's file and never calls the handler. An event means "what the handler receives", so there is none.
- **Progress and statistics text is not repeated**: reports with `RIE_PROGRESS` and `RIE_STATS` are the text form of the `progress` and `stats` events.
- `orender`'s sink receives an `EErrorCode`, so `error.cpp` offers the two private mappings as `rieCodeFor(EErrorCode)` and `rieSeverityFor(EDiagnosticSeverity)`, and adds `rieCodeName(int)` and `rieSeverityName(int)`. Code 11 has two names in `ri.h:798-799`; the event uses `RIE_INCAPABLE`.

## R3. Q7: file and line are in schema 1.0

- **Decision**: `diagnostic` has the optional fields `file` and `line`.
- **Evidence**: the parser already keeps both (`ribFile`, `ribCommandLineno`, `src/ri/parse/rib.y:134-136`, set at the start of every statement), and `RiError` already reads them to build the text `"scene.rib (12): "` (`rendererContext.cpp:7326`). The cost is passing two existing values to the observer. `CDiagnosticSink::report`, `error()` and the parser keep their signatures.
- **What the numbers mean** (in the contract): the line where the current statement starts. During a render that is the `WorldEnd` line, because rendering happens inside that statement. After a nested archive ends, the line can stay at the archive's last statement until the next statement starts, because `ribParse` does not restore `ribCommandLineno`. The event always equals the text's prefix.
- `message` is the exact text the handler receives, prefix and newline included (SC-004). It is never parsed.
- An `RIE_INFO` message has no prefix (`rendererContext.cpp:7325`), but its event has `file` and `line` while a RIB is being read. The event equals the prefix where there is one.
- The spec's starting point said that a diagnostic carries no file and no line. That is true of `CDiagnosticSink` only; the spec is corrected (2026-12-21).

## R4. Severe errors: an `atexit` function writes `session_end`

- **Decision**: every `exit` in `orender.cpp` goes through one helper, `orenderExit(status)`, which records the status. An `atexit` function writes `session_end` with the recorded status if none was written yet; the recorded status starts as 255, the number of the two exits that are not `orender`'s own. So `-h` gives 0, a usage error gives 1 and a severe error gives 255.
- **When the stream opens**: when the options loop reads `--events`. Errors found before that are text only. `session` is written once, after the loop and after the check that can drop `-t:N` (`orender.cpp:774-777`), so its thread count is the one in effect. Until then every diagnostic is held in order in the stream object **(D9)**.
- **A process that ends before that** (a usage error, `-h`, `-v`, `-sizereport`): the function at exit writes `session`, the held diagnostics and `session_end`. The errors after the loop (`:768`, `:802`, `:816`, `:835`, `:847`) know all options. The exits **inside** the loop (`:630-713`) do not: a later `-t:N` is never seen, so no thread count is right there. There `threads` is `null` for a usage error, `-h`, `-v` and `-sizereport` **(O1, O6)**.
- **`--events` twice (D4)**: the first one keeps the stream; the second is a usage error, status 1, and is itself an event.
- **Argument errors as events**: they never reach an error handler, so this spec gives them a code: a missing or bad value and an unknown option `RIE_BADTOKEN`, options that exclude each other `RIE_CONSISTENCY`, too many processes for `-P` `RIE_LIMIT`, a RIB file that does not exist `RIE_NOFILE`, subprocesses that do not start `RIE_SYSTEM`. The severity is `RIE_ERROR`, except for an unknown option (`:744`), the lowered process count (`:725`) and the "turning off threads" notice (`:775`), which do not change the status and are `RIE_WARNING`. The full table is in events.md **(D7)**; it covers every message between `orender.cpp:660` and `:850`.
- **A signal and then a severe error** while the render closes down: the status must still be 128 + n (Q15), but `exit(-1)` has already chosen 255. The `atexit` function then writes `session_end` with the signal's status, flushes the standard streams and calls `_exit(128 + n)`. This is the only case where it ends the process itself.
- **Evidence**: the process ends in two places, both with `exit(-1)`: `diagnosticsPrintDefault` for a severe report (`src/common/diagnostics.cpp:87`, reached from `RiErrorPrint`, `src/ri/parse/ri.cpp:2165`), and `RiErrorAbort` for an error or a severe one (`ri.cpp:2182`). `RiErrorIgnore` does not end the process, so with `-q` the render goes on after a severe error, as today. `orender` already uses `atexit` (`orender.cpp:621`).
- **Order**: functions run in reverse order of registration, so registering after `exitFunction` writes the event before a server closes its sockets.
- **Threads**: `exit()` can run on a render thread while others still write. The writer is allocated once and never destroyed, its mutex is not held while the handler is called, and nothing is written after `session_end`.
- **A forked child** (`RunProgram`, a failed `exec` in `runLocalServers`) must not write: the function and the writer compare the process id with the one that opened the stream.
- **Not covered**: `_exit` (the second signal) and a crash.
- **A third way out, M6**: when a RIB cannot be read (`gzread` fails, for example on a damaged compressed file), `YY_INPUT` calls flex's `YY_FATAL_ERROR` (`src/ri/parse/rib.l:27-30`), which prints flex's text and calls `exit(2)`. No table row has the number 2, and an `atexit` function cannot learn it, so `session_end` would say 255 while the process ends with 2. Answered (M6, 2026-12-20): report it as a severe error through the diagnostic path, as `rslo.l:11` does for the compiler, which gives 255.
- **Alternative**: a hook inside the default sink. Rejected: it would not cover `ErrorHandler "abort"` and changes an Infra rule every program uses.

## R5. The writer: one mutex, one whole line

- **Decision**: an event is formatted outside the lock, except `progress`, then written with one `write` loop under one mutex. The stream's descriptor is a private duplicate with close-on-exec, so helper processes do not inherit it.
- **Destinations**: `-` duplicates stderr; `fd:N` checks `N` with `fcntl(F_GETFD)` and duplicates it; anything else is a path opened with `O_CREAT | O_TRUNC` and mode 0666, so the umask gives a new file its permissions and an existing one keeps its own **(D10)**. `-` after `--events` is always this value, never the "read the scene from standard input" argument (`orender.cpp:814`).
- **stderr**: the writer also takes `flockfile(stderr)`, because the diagnostic text uses `fprintf(stderr, ...)`. Lines are then whole. Text from other processes or text without a newline can still precede an event on the same line, so a program should use `fd:N` or a path; the contract says so.
- **`SIGPIPE`**: ignoring it for the whole process would change what helper processes inherit. The writer blocks it in the calling thread, writes, and on `EPIPE` takes the pending signal with `sigpending` and `sigwait` (macOS has no `sigtimedwait`) unless one was already pending.
- **The statistics signal**: `SIGHUP` and `SIGINFO` run `printStats` inside the handler (`stats.cpp:37`), which reports through the same path. If that happened while the thread held the writer's mutex, the thread would wait for itself. Two rules prevent it: reports with `RIE_STATS` and `RIE_PROGRESS` are dropped before the lock is asked for, and `SIGHUP` and `SIGINFO` are blocked in the thread while it holds the mutex.
- **No limits (D11)**: a message and a number are written in full and no report is merged with another. Known cost: an error reported for every shading point gives one line each, as the text does. The documents warn about integers above 2^53.
- **Failure**: the first failed open or write prints one line on stderr, and the writer drops every later event. A destination that cannot be opened **at start** is the same case: the render runs (Q9). FR-019's "unknown destination" is a malformed one: `fd:` without a number, or an empty string.
- **Flow control**: a reader that does not read fills the pipe and the render waits, as with any pipe. The contract tells readers to drain the stream.

## R6. The frame hook is an observer in the renderer core

- **Decision**: `src/ri/render/frameObserver.h` declares `IFrameObserver` with `frameBegin`, `progress`, `stats` and `frameEnd`, and a process-wide slot that is null by default. Only `CRenderer` calls it; only `orender` and tests install one.
- **Where**: `frameBegin` after `beginDisplays()` in `beginFrame()` (`renderer.cpp:825`), so displays and resolution are known; `progress` from `commit()`; `stats` in `endFrame()` next to `printStats` (`:1063`), so both read the same values; `frameEnd` before `endFrameTransport()` (`:1071`), after `endDisplays()` has called every driver's `finish` (`displayHost.cpp:286`).
- **A frame is a world block**. Displays start at `WorldBegin`, before the world is read, not when rendering starts. A `FrameBegin` without a world gives no event; two worlds in one frame give two. Events therefore carry `index`, counted from 1 in this process, next to `frame`, the RIB's number (null without `FrameBegin`; the option's internal value is -1, `options.cpp:329`).
- **Status of a frame**: `refused` and `aborted` from `frameTransport()`, `display-failed` when no display was active at the end, `cancelled`, else `complete`. Errors do not change it: they are `diagnostic` events.
- **Known gap**: a RIB that ends inside an open world block leaks the frame (GitHub #329); it has a `frame_begin` and no `frame_end`, and `session_end` follows.
- **Alternative**: let `orender` derive frames from the diagnostics or from RI calls. Rejected: it sees neither the resolution nor the end of the displays.

- **`-t` and `-p` print nothing on their own today**: `orender` sets the log level to `NONE` (`orender.cpp:612`), and `diagnosticsPrintDefault` prints information only at level `INFO` or lower (`diagnostics.cpp:101`). The text appears with `-x 3` (the tests that read it pass it: `tests/visual/csg_metric_test.cmake:22`). The spec and the man page read as if `-t` were enough. This spec does not change it; events do not depend on any of the three options (Q5), and the tests that compare text and events pass `-t -x 3`.

## R7. Cancellation: a sticky flag beside `HIDER_BREAK`

- **Decision**: `common/cancel.h` holds one lock-free atomic with the signal number. The handler stores it and does nothing else. Code asks `cancelRequested()`.
- **Why `HIDER_BREAK` is not enough**: `beginFrame()` clears it (`renderer.cpp:761`), so a signal between frames or during parsing would be lost; normal completion sets it too (`rendererJobs.cpp:136`), so it cannot say why a frame stopped. It stays the stop flag inside a frame: the dispatcher that sees the request sets it. This keeps FR-020's wording true for a frame in progress.
- **Who stops, and what is added**:

| Where | Today | Added |
|---|---|---|
| reyes, zbuffer, raytrace | `dispatchReyes` reads `hiderFlags` before each bucket (`rendererJobs.cpp:82`); stops after the buckets in progress | the request sets `HIDER_BREAK` there |
| photon | `dispatchPhoton` (`:150`) never reads the flags | the same check before each bundle of 1000 photons |
| deep shadow | a reyes frame: stops as reyes does; its index is uninitialised for tiles not reached (`rendererDisplay.cpp:801`) | initialise the index to zero |
| `-P:N` and `-s` parent | `serverThread` (`:277`) never reads the flags | treat the request as "no bucket left": the existing `NET_FINISH_FRAME` exchange ends the frame cleanly |
| between frames, reading a RIB | nothing stops | the parser ends at the next statement (`ribCommands`, `rib.y:962-965`), in nested archives too |
| start-up: subprocesses, `RiBegin` with its server connections and `.orenderrc` | nothing stops | nothing is stopped: `orender` asks once `RiBegin` has returned, and starts no frame (D3). The parser's check is armed at that point, so reading `.orenderrc` inside `RiBegin` (`ri.cpp:466-497`) is not cut |
| a frame about to render | nothing stops | `renderFrame()` (`renderer.cpp:1147`) returns at once, as it does for a refused frame |
| waiting for standard input | blocks | R15 |

- **What still finishes first**: the buckets or bundles in progress, one RIB statement, and the work of `endFrame()`.
- **Which runs install the handlers (D3)**: a render only, after the options are read and before start-up. `--capabilities`, `-h`, `-v`, `-k` and `sloinfo` never install them. `-k` is this document's reading of "for a render only": it reads no RIB (`orender.cpp:902`). **Where in `main()` (tasks stage, 2026-12-22)**: the handlers are installed after the `-r` daemon branch (`port != 0`, which exits) and the stdin check, only when the run is neither a `-c` child (`clientport == 0`: that branch comes after `runLocalServers` in the code, so the guard is needed) nor a `-k` run, and before the `localChildren != 0` block that calls `runLocalServers` and before `RiBegin`.
- **No reply to the signal in a library host**: only `orender` installs handlers, so a program that links the renderer sees no change.
- **When a frame is "cancelled"**: decided once, when its render threads are joined: the request is set and the frame did not finish its work (buckets or photons left, or the world block was cut). A frame that had just finished stays `complete`, and its files are kept.
- **A signal after the last frame (D2)**: the status rule reads the flag once, at the moment `orender` knows that no frame is left, and ignores it afterwards. That moment is the end of the scene input **(O2, which adjusts D2)**: `orender` learns it only when the last scene file has been read to its end (the loop at `orender.cpp:902-914`), because `WorldEnd` is not the last text of a scene. A signal before it gives 128 + n even when the last frame already reports `complete`.

## R8. The progress counter

- **Decision**: `numRenderedBuckets` becomes `std::atomic<int>` and is incremented in `commit()` always, not only with the progress option. The text uses the value the increment returned and the accessor below.
- **Evidence**: today it is a plain `int` behind `OPTIONS_FLAGS_PROGRESS`, with a FIXME (`rendererDisplay.cpp:395-406`). Each bucket is committed once: `reyes.cpp:562` (empty buckets included), `raytracer.cpp:494`; a bucket that belongs to another thread is skipped, not committed (`reyes.cpp:366`); with `-P:N` the parent commits each received bucket (`rendererJobs.cpp`, `serverThread`). So the count reaches the total exactly once in a finished frame. The photon hider never commits, and no bucket is committed when no display is active (`rendererDisplay.cpp:929` sets `HIDER_BREAK` first), so those frames have no `progress` (Q8).
- **The total**: `CRenderer::numBuckets()`, the one new accessor of `xBuckets * yBuckets`; spec 063 changes its body only.

## R9. Ten per second, and the final event, with no timer

- **Decision**: the rule runs inside the writer's mutex when a bucket is committed. An event is dropped when its count is not above the last one sent for the frame; otherwise it is sent when at least 100 ms have passed on the steady clock since the last `progress` of the process, whichever frame it belonged to, or when the count equals the total **(D6)**. So the last count is per frame and the last time is per process.
- A frame that does not complete has no commit that reaches the total, so its last fraction can be below 1 **(D5)**.
- **Why this is enough**: progress changes only at a commit, so there is nothing to report between two. The commit that reaches the total always runs the rule and is exempt from the limit, so the final event is always sent. The mutex makes the sequence monotonic even when threads arrive out of order.
- The clock is a parameter of the class, so the limit has a unit test with a fake clock; the end-to-end tests never assert a rate.

## R10. Closing a display early

- **Decision**: fix the PNG writer of the `file` driver in phase 5. When rows are missing at close, it writes them (zeros for rows never received), so the file is a valid PNG.
- **Evidence**: `~CFileFramebufferPNG` calls `png_write_end` (`src/display/file/file_png.cpp`), and the driver installs no error function and no `setjmp`. libpng reports "No IDATs written into file" as an error when no data block was written, and its default error path then ends the process with `abort()`. A cancelled frame with no finished row meets this; so does, today, a frame aborted after its displays started. A finished image takes the same path as before, so its bytes do not change.
- TIFF, OpenEXR and RGBE close without that check; the cancellation tests open each result (R20 measures the TIFF case).
- The framebuffer helper is in a process group of its own (`fbipc_display.cpp:165`), so a terminal's Ctrl-C does not reach it.

## R11. Q6: loading display modules is safe

- **Decision**: load, read, unload, as Q6 says.
- **Evidence**: the five in-tree drivers (`file`, `framebuffer`, `openexr`, `rgbe`, `oiio`) have no file-scope object with a constructor, no `constructor` attribute and no thread or connection at load; each exports a version function and a `const` function table. Connections and helper processes start in `start` or `data`. The renderer already loads and unloads them every frame. Two things are outside our source: initialisers of the OpenEXR and OpenImageIO libraries, and a third-party module's own constructors. The second is the same trust a `Display` statement gives.
- **Which files are opened**: only `*.dsply` (`osModuleExtension`, `src/common/os.h:327`) in the directories of the display path, the pattern the shadeop scan uses (`src/shadeop/shadeopModule.cpp:51`). Shared libraries of the build do not match. The path starts with `.` (`options.cpp:374`), so the current directory is scanned, because a render would look there too.
- **Not every `.dsply` is a display**: shadeop and procedural modules have the same extension. A file is reported when it exports `orDisplayAbiVersion`, or `displayStart` (an old driver with no version symbol); others are left out.
- **No message**: the check uses the quiet overload of `checkPluginVersion` (`common/pluginAbi.h:79`), which prints nothing and keeps nothing.
- The first file of a name wins, as `locateFileEx` would find it.
- **What a module prints (D12)**: an initialiser that prints on stdout would break the JSON. `orender` therefore puts a small scope around `collectCapabilities()`: it flushes `stdout`, points descriptor 1 at stderr with `dup2`, and restores it after flushing again. The report is printed after the scope, so the text form gains the same protection. The query itself stays free of I/O on the standard streams.
- **A directory that cannot be read (D13)**: `osEnumerate` uses `glob` and says nothing for a directory it cannot read (`src/common/os.cpp:335-347`), so the query needs a check of its own. It lists such directories in the value it returns, outside the published fields, and `orender` prints one message for each on stderr. A directory that does not exist is skipped in silence, as a render does **(O4)**: the check tells the two apart.

## R12. Q for FR-016: where the report's facts come from

- **Decision**: `src/ri/render/capabilities.{h,cpp}` fills a value, `SCapabilities`; `orender` prints it as text or JSON. It must be compiled in `ribRender`, because `HAVE_OIIO` and `HAVE_OPENEXR` are defined there only (`src/ri/CMakeLists.txt:244-253`).

| Item | Source |
|---|---|
| version | `openrender_version_string()` |
| JIT, LLVM version | `OPENRENDER_HAVE_LLVM`, `OPENRENDER_LLVM_VERSION_*` |
| OpenImageIO | `HAVE_OIIO` and `orimageio::oiioVersion()` (`orImageIO.h:160`). The constitution lets the renderer core use the Image I/O library (Principle VIII, "Utility libraries"), and `ribRender` links it already; `OpenImageIO` stays in that library alone |
| OpenEXR | `HAVE_OPENEXR` and the library's version macro |
| shader formats | `shaderBackendEntries()`, in the order of `ShadingSystem` when nothing states a preference: `OPENRENDER_DEFAULT_FORMAT` first (`rslo`, `config-cmake.h.in:38`; `shadingSystem.cpp:43-45`), then the others by priority (`shadingSystem.cpp:33-36`, `:71-80`; `rslo` 0, `slo` 10). The table itself is in registration order, so the query sorts. An entry with no backend is not available and is left out (a build without the JIT registers `slo` that way, `sloBackend.cpp:252`): `["rslo","slo"]` with the JIT, `["rslo"]` without |
| hiders, integrators | `hiderRegistry()`, `integratorRegistry()`: `size()` and `at(i)` (`common/kindRegistry.h:112-113`) |
| Bxdfs | `bxdfRegistry.h` offers only `registerBxdf` and `findBxdf`, so it gains `registeredBxdfs()`, the tables in registration order |
| search paths | a `COptions` object: its constructor only sets members and expands the environment (`options.cpp:323-470`), and needs no session |
| interface versions | the macros of `dsply.h`, `shadeop.h`, `dlo.h`, `implicit.h`, `closureAbi.h`, `bxdfAbi.h`, and `kRendererServicesVersion`; also hider, integrator and light, at no cost |

- `stats.numOptions` is counted in the constructor and the destructor, so the object leaves no trace.
- **`.orenderrc` (M4)**: `RiBegin` parses `$ORENDERHOME/.orenderrc` (`ri.cpp:466-492`), which may hold `Option "searchpath"`. Answered (M4, 2026-12-20): the report shows the defaults and names the file when it exists; without `ORENDERHOME`, or without the file, the field is absent.

## R13. Exit statuses in one header

- **Decision**: `src/orender/exitStatus.h`, a list macro with one row per status: name, number, meaning. `--help` prints the rows, `main` and the events use the names, and a test compares the man page and `MACHINE_INTERFACE.md` with the rows. The cancellation rows are computed from `SIGINT` and `SIGTERM`.
- The status is 128 + n if a signal was received before the last frame completed (D2, R7), whatever was reported before (Q15); else 255 if `RiLastError` is set; else 0.
- The man page already has an EXIT STATUS section with 0, 1 and 255 (PR #402, merged); phase 4 adds rows to it.
- **Found**: an unknown option prints a message and goes on (`orender.cpp:741-745`). It is not a status-1 error today, and the man page documents that. Only the new options get strict errors (FR-019). Their messages are printed even with `-q`.

## R14. sloinfo --json

- **Decision**: a separate printer over `describeShaderFile(path, nullptr, nullptr)`. No text path changes. The exit status is 1 if any file's status is not `found` (Q10).
- Field names are the metadata API's own names, so the mapping is one for one. Fields that a format does not record are left out: `usedParameters` when -1, empty version strings, `space` when empty, `defaultFloats` and `defaultStrings` unless `hasTypedDefault`, `defaultText` for `.slo` only, `hasJitEntry` for `.slo` only.
- **Schema (D14)**: a `found` object must have `format`, `typeName`, `name` and `parameters`, and `hasJitEntry` when the format is `slo`. The schema says it with `oneOf` over `status` and `format`, which the checker's subset has. The readers support it: both set the format before the file is opened, and fill the rest before they set `Found` (`rsloMetadataReader.cpp:55`, `:163`; `sloMetadataReader.cpp:50`, `:65-80`).
- **No file argument (corrected 2026-12-21)**: an earlier text said that `sloinfo` lists the current directory. It does not. With no argument it prints its usage on stderr and returns 1, in any directory (`src/sloinfo/sloinfo.cpp:203-210`), and it reads one file only (`:217-228`). The error came from `man/sloinfo.1`, which also names options the program does not have (`-v`, `-h`, `-version`). With `--json` and no file: the usage on stderr, `[]` on stdout, status 1. No listing is added, and phase 2 corrects the man page **(O3)**.
- `rsloinfo` is the same program, so it accepts the option too.

## R15. Reading standard input and pipes

- **Decision**: the handlers are installed with `SA_RESTART`. Around the blocking read of standard input and of a `|fd` stream, a small scope removes `SA_RESTART`, checks the flag, reads, and restores it. An interrupted read with the flag set is an end of input.
- **Why `SA_RESTART`**: `rcSend` and `rcRecv` treat any failed call, an interrupted one included, as "Connection broken", a severe error (`rendererNetwork.cpp:105`, `:137`); libtiff and the drivers do not expect interrupted writes either.
- **Why the scope**: with restart on, a render waiting for the next line of a pipe would not notice the first signal.
- **Why not `poll` before the read**: zlib's `gzread` keeps reading until its buffer is full, so it can block after `poll` said "ready".
- `YY_INPUT` turns a negative `gzread` into a fatal flex error (`rib.l:27-30`); with the flag set it returns "no more input" instead. `riberror` reports nothing once the request is set, because the cut statement is our doing.
- **Limits**: a signal in the few instructions between the check and the read, or delivered to another thread, is seen at the next data. The second signal covers both.

## R16. Closing what is open

- **Decision**: after a cancelled parse, `orender` calls a new Scene Interface function, `riEndOpenBlocks()` (`src/ri/parse/ri.cpp`), then `RiEnd`.
- **Evidence**: `RiEnd` returns early when a block is open (`check("RiEnd", RENDERMAN_BLOCK)`, `ri.cpp:520`), so the frame, its displays and its files would never be closed. The block stack is private to `ri.cpp`; only code there can unwind it. The function calls the matching `Ri...End` for each block; `RiWorldEnd` then runs `renderFrame()`, which returns at once, and `endFrame()`, which finishes the displays.
- It does nothing when no block is open, and nothing calls it without a cancellation, so GitHub #329 is neither fixed nor changed.

## R17. The second signal

- **Decision (D3)**: the handler counts. The first signal stores the number; any later `SIGINT` or `SIGTERM` calls `_exit(128 + n)` with its own number. Only async-signal-safe calls are used.
- Nothing is finished or written after it (Q17): no `session_end`, and displays may be incomplete. It is the answer to every wait the first signal cannot interrupt.

## R18. `-P:N`, `-s`, `-c`, `-r`

- **`-P:N` children**: a terminal's Ctrl-C reaches the whole process group, children included. If a child died first, the parent's next `rcRecv` would report "Connection broken" and end with 255 instead of 130. So a `-c` child ignores `SIGINT` and `SIGTERM`, and the parent ends them.
- **How the parent ends them**: the child reads the whole RIB itself (`rndrc`, `orender.cpp:202`), so after the cancelled frame it would go on to the next one. The parent keeps the process ids that `fork` returns (today they are dropped, `:370`), closes the sockets after `RiEnd`, sends `SIGKILL` to those ids and waits for them. `waitpid` can answer `ECHILD` because the framebuffer driver sets `SIGCHLD` to ignored (`fbipc_display.cpp:190`); that counts as done.
- **If the parent disappears** (second signal, `SIGKILL`), a child gets end-of-file at its next receive and ends with 255, as today.
- **Events**: the child's argument list is built by hand (`:370`) and gets no `--events` (Q12).
- **`-s`**: the same `serverThread` path ends the frame; closing the connection later makes each remote server restart itself, as it does for any client that goes away.
- **`-r` (M3)**: the server re-executes itself with the same arguments after a failure (`exitFunction`, `orender.cpp:75-96`), which would truncate an events file, and it blocks in `accept`. Answered (M3, 2026-12-20): refuse `--events` there (status 1) and leave its signals alone; spec 070 adds both. Death by a signal does not run `atexit` functions, so the server is not restarted, and a shell shows 130 or 143.

## R19. The data files of a cancelled frame (M1)

- **Evidence**: photon maps are written by the photon hider's destructor (`photon.cpp:97`), irradiance caches and point clouds by their own destructors when `frameFiles` is destroyed (`irradianceCache.cpp:178-203`, `pointCloud.cpp:125`), the deep shadow index and the baked shadow map in `endDisplays()` (`rendererDisplay.cpp:243`, `:270-274`). After an early stop each would be a valid file with part of the content, and a later frame or job that reads it would give a wrong image with no message.
- **Decision (answered, M1, 2026-12-20)**: for a cancelled frame, `CRenderer` sets a second Infra value, `setDiscardFrameData(true)`; the three destructors skip the write when it is set, the shadow map is not baked, and the deep shadow file is closed and deleted. An older irradiance cache or point cloud of that name stays as it was, because those files are opened only when written. Display images are kept: a partial image is useful and its status says what it is.
- Initialising the deep shadow index is done in any case.

## R20. First implement tasks: what only a run can settle

| # | Measure | Why |
|---|---|---|
| T-a | `--capabilities`-style load, read and unload of each built driver, on both platforms, twice in one process | R11: initialisers of the OpenEXR and OpenImageIO libraries |
| T-b | An early stop (forced `HIDER_BREAK` after the first bucket) with each of the four hiders and a deep shadow display, at 1 and 4 threads | R7: destructors after an early stop |
| T-c | A PNG and a TIFF image with no finished row and with some rows | R10 |
| T-d | `-P:2`: a child's behaviour when the parent closes its socket, and what a killed child leaves in the temporary directory | R18; if files stay, the parent removes them |
| T-e | The recorded text of `--help`, `-v` and the statistics report on the starting tree, two runs of each at one thread. A number that differs between the two and is not in the mask list of checks-and-tests.md is reported to the maintainer, not masked | FR-001, FR-010, FR-024 |
| T-f | The time from a first signal to the end of the process, on a scene with slow buckets, recorded and not asserted | what the documents may promise |
| T-g | Whether `find_package`d OpenEXR's version macro is visible in `ribRender_obj` | R12 |
| T-h | Which damage of a gzip scene makes `gzread` fail: a truncated file may only return less data, so the fixture of M6 needs damaged bytes | R4, M6 |
