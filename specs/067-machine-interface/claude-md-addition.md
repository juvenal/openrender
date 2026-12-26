# CLAUDE.md addition for spec 067 (the machine interface)

Text to paste into the worktree copy of `CLAUDE.md`, after the maintainer's answer (tasks.md T150). Four places. No version number is written in any of them.

**The gotcha number.** The worktree copy of `CLAUDE.md` ends at gotcha 57; master's copy has 58 since spec 063 (`grep -n '^[0-9]*\. ' CLAUDE.md` in each). The text below is numbered **59**, so it does not collide when master is merged into the branch. Applied before that merge, the worktree copy goes 57, 59 for a while. If master gains another gotcha first, the number moves.

## 1. Repository layout

Replace the line

```
│   ├── orender/            Main renderer executable
```

by

```
│   ├── orender/            Main renderer executable; the machine interface (spec 067): eventStream.{h,cpp} (`--events`), capabilityReport.{h,cpp} (`--capabilities`), cancelSignals.{h,cpp} (SIGINT and SIGTERM), exitStatus.h (the exit-status table)
```

and replace the line

```
│   ├── rslo/, rsloinfo/, sloinfo/   Shader inspection CLIs (rslo/ holds only the ALIAS targets `rslo`/`rslo_static`; sloinfo reads shaders through ShaderMetadata.h only)
```

by

```
│   ├── rslo/, rsloinfo/, sloinfo/   Shader inspection CLIs (rslo/ holds only the ALIAS targets `rslo`/`rslo_static`; sloinfo reads shaders through ShaderMetadata.h only; src/sloinfo/sloinfoJson.{h,cpp} writes its `--json`, spec 067)
```

## 2. Testing

The line goes in the list of `ctest` examples of the Testing section, after the `-L cellshading` line:

```
ctest --test-dir build -L '^machine_interface$' -j4      # spec 067: --events (the stream, frames, progress, stats, diagnostics, the interleave), --capabilities, sloinfo --json, the exit-status table, SIGINT and SIGTERM, the schema mutations and MachineInterface_DocPaths (66 tests; the slowest 7.3 s)
```

## 3. Gotcha 59

Add after gotcha 58:

```
59. **The machine interface: a stream written under one lock, a process cancel flag, an exit-status table and three schema files (spec 067, GitHub #349).** `orender --events <dest>`, `orender --capabilities [--json]` and `sloinfo --json` write JSON that a program reads; the guide is `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`, the schema files are `DEVNOTES_DETAILS/machine-interface/{events,capabilities,sloinfo}.schema.json`, schema version 1.0.0 (one number for the three programs, written in `schema` of every object and in the title of each file).
   - *The stream.* `CEventStream` (`src/orender/eventStream.{h,cpp}`) is allocated once and never destroyed: one mutex and one whole-line `write()` per event, SIGPIPE, SIGHUP and SIGINFO blocked in a thread that holds the lock (a closed reader ends in EPIPE and one line on stderr, never in the death of the process; macOS needs `F_SETNOSIGPIPE`), `flockfile(stderr)` held when the destination is `-`, and `RIE_STATS` and `RIE_PROGRESS` reports dropped before the lock is asked for (the statistics signal reports through the same path). A forked child writes nothing, so `-P:N` children have no events. Messages reach it through the Scene Interface's diagnostic observer (`ri/parse/diagnosticObserver.h`: the code, severity, text and RIB file and line the handler gets; the handler, `RiLastError` and the text on stderr are untouched), frames through the frame observer (`ri/render/frameObserver.h`, null by default, called only by `CRenderer`: `frame_begin` after the displays start, `progress` from any render thread, `stats` then `frame_end` on the main thread). A new event or field is a schema change: `MachineInterface_SchemaMutation` renames each required field in turn and `mi_schema` must refuse every copy.
   - *Counting.* `index` counts world blocks from 1 in the process and a block the `-f` range skips still takes its index (gaps are normal); `frame` is the `FrameBegin` number or null. The `stats` quantities come from `CStats::forEachQuantity` (`common/stats.cpp`; 64 required names, 11 optional ratios that are absent when their divisor is 0, `frame` or `session` scope each); `printStats()` is unchanged, `-t` prints nothing without `-x 3` and the event does not need it.
   - *Cancellation.* The cancel flag is `common/cancel.h` (`libRIBCommon`; `requestCancel` is async-signal-safe), not `HIDER_BREAK`, which `beginFrame()` clears. `installCancelHandlers()` runs for a render only (`clientport == 0 && !killservers`, after the `-r` branch and the standard-input check, before `runLocalServers`), a signal that was ignored stays ignored, the first `SIGINT` or `SIGTERM` stops the run at the next bucket, statement or frame boundary and the second ends the process with `_exit`. A cancelled frame has `frame_end` `cancelled`, its data files are not written and an unfinished deep shadow map is deleted. A `-c` child ignores both signals; its parent ends it. A shell script that starts `orender` with `&` makes it ignore `SIGINT` (POSIX), so a test sends signals from a program (`mi_driver`).
   - *Exit status.* The rows are `src/orender/exitStatus.h` (`OR_EXIT_STATUS_TABLE`: 0 success, 1 usage, 255 error, 130 interrupted, 143 terminated); `orender -h`, `man/orender.1` and the guide are compared with it by `MachineInterface_DocPaths` (its `_Mutation` run changes one status in a copy and must fail), and a test produced each row. A frame whose displays all failed reports one error and so ends with 255.
   - *Four changes with no option*, with the options absent every other image, file and hash equals the starting tree (the byte oracle): an unreadable RIB (damaged gzip) is a severe error and ends with 255, `SIGINT` and `SIGTERM` stop a render cleanly (130, 143), a PNG closed early is a valid file, and a deep shadow index has no undefined bytes.
   - *Rules for the tests.* `MachineInterface_DocPaths` reads only `man/`, the guide, the schema files and the help, never `specs/`, the site, `NEWS.md`, `ChangeLog.md` or `DEVNOTES.md`. macOS differences that a test absorbs: zlib reads a gzip damaged right after its header as an empty scene (the fixture `mi_damaged_gzip.h` is a real gzip with 8 bytes of 0xff in the middle) and `osAvailableCPUs()` returns -1 (a separate bug, so `threads` of `session` uses the same fallback as `COptions`).
```

## 4. Recent Changes

Add as the first entry of the list (the newest on top):

```
- 067-machine-interface: a machine interface for `orender` and `sloinfo` (GitHub #349): `orender --events <dest>` (`-`, `fd:N` or a file) writes JSON Lines (`session`, `frame_begin`, `progress`, `stats` with every quantity of the end-of-frame statistics, `diagnostic` for every message the error handler gets, `frame_end` with its status and outputs, `session_end` with the exit status), `orender --capabilities [--json]` reports the build (JIT, LLVM, OIIO and OpenEXR versions, shader formats, hiders, integrators, Bxdfs with parameters, display drivers, search paths, interface versions) and `sloinfo --json` describes compiled shaders; three schema files with schema version 1.0.0 and a guide, `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`. The exit statuses are a table (0, 1, 255, 130, 143), `SIGINT` and `SIGTERM` stop a render cleanly. Four changes with no option (an unreadable RIB exits 255, a cancelled render exits 130 or 143, a PNG closed early is valid, a deep shadow index has no undefined bytes) and one more of the same kind (a frame whose displays all failed reports an error and exits 255); every image, file and hash of a render without the options equals the starting tree (the byte oracle). No services, format or `op_*` step; no allowlist, residual or metrics line changed. `-L '^machine_interface$'` has 66 tests. See `specs/067-machine-interface/` and gotcha 59.
```
