# Data model: A Machine Interface for orender and sloinfo

Names may change in implement; owners, fields and rules may not. Published formats are in [contracts/](contracts/).

## 1. Infra

### `CJsonWriter` (`common/jsonWriter.h`)

Appends one JSON value to a `std::string`.

| Operation | Rule |
|---|---|
| `beginObject`/`endObject`, `beginArray`/`endArray`, `key` | commas are the writer's; the nesting is checked in debug builds |
| `value` for text, `int64_t`, `uint64_t`, `float`, `double`, `bool`, null | research R1 for bad UTF-8 and numbers that are not finite |

No I/O, no global state, nothing of the project outside Infra.

### Cancel flag (`common/cancel.h`)

| Name | Type | Rule |
|---|---|---|
| `requestCancel(int signal)` | function, async-signal-safe | stores the first number only |
| `cancelRequested()` | `bool` | one relaxed load; false until `armCancelChecks()` was called |
| `armCancelChecks()` | function | called once by `orender`, when start-up has ended (D3) |
| `cancelSignal()` | `int` | 0 when none |
| `CInterruptibleRead` | scope | removes `SA_RESTART` from the two signals while a blocking read runs; does nothing when the handlers are not armed |
| `setDiscardFrameData(bool)`, `discardFrameData()` | flag (M1) | written by the renderer core on the main thread when the render threads are joined, cleared at the next frame begin; read by the three destructors that write data files |

The atomics are lock-free (`static_assert`). Only `orender` calls `requestCancel`.

## 2. Scene Interface

### `IDiagnosticObserver` (`src/ri/parse/diagnosticObserver.h`)

```cpp
struct SDiagnosticReport {
        int code;            // RIE_*
        int severity;        // RIE_INFO .. RIE_SEVERE
        const char *message; // the handler's text; valid during the call
        const char *file;    // nullptr when no RIB is being read
        int line;            // meaningful when file is set
};
```

`installDiagnosticObserver(IDiagnosticObserver *)` returns the previous one; null by default. Set on the main thread before rendering. `report` is called on any thread, before the handler, and must not raise a diagnostic or throw. `rieCodeName(int)` and `rieSeverityName(int)` return the `ri.h` names, or null. `rieCodeFor(EErrorCode)` and `rieSeverityFor(EDiagnosticSeverity)` are the existing mappings of `error.cpp`, made callable for the sink `orender` uses before a context exists.

### `riEndOpenBlocks()` (`src/ri/parse/ri.cpp`)

Calls the matching end of every open block, innermost first, until the block is `RiBegin`'s. No block open: no effect.

## 3. Renderer core

### `IFrameObserver` (`src/ri/render/frameObserver.h`)

| Call | When, thread | Data |
|---|---|---|
| `frameBegin` | end of display set-up; main | index, RIB frame number, size, threads, hider and integrator names, displays |
| `progress` | after a bucket is counted; any render thread | index, done, total |
| `stats` | where the text report prints, after the displays and data files are closed; main | index, the list of quantities |
| `frameEnd` | after `stats`; main | index, status, wall and CPU time, outputs |

`endFrame()` runs for every frame that `beginFrame()` began, also for a refused, aborted, cancelled or display-failed one (`RiWorldEnd` calls it after `renderFrame()`, `rendererContext.cpp:1230-1233`), and has no early return before the report (`renderer.cpp:1060-1064`). So `stats` and `frameEnd` always come as a pair. Both are missing when the process ends inside the frame or the scene ends in an open world block (GitHub #329). A diagnostic can be reported between the two.

`installFrameObserver` returns the previous one; null by default. Strings are valid during the call. An observer must not change the renderer's state (FR-002).

### Frame status

```text
begun ──refused by the pair check──────────────► refused
begun ──hider or integrator could not start────► aborted
begun ──signal, and work left when joined──────► cancelled
begun ──no display working at the end──────────► display-failed
begun ─────────────────────────────────────────► complete
```

Decided once, after the render threads are joined. "Work left" is: the world block was cut, buckets not committed, or photons not emitted.

### Progress members

`CRenderer::numRenderedBuckets` becomes `std::atomic<int>`. `CRenderer::numBuckets()` is the only reader of `xBuckets * yBuckets` this spec adds.

### `SCapabilities` (`src/ri/render/capabilities.h`)

A plain value with the fields of [contracts/capabilities.md](contracts/capabilities.md), filled by `collectCapabilities()`. Needs no session. Two calls give equal values in one process unless a registration happened between them. `shaderFormats` is sorted as research R12 says. The value also holds the display directories that could not be read, which are not a field of the report: `orender` prints a message for each on stderr (D13). A directory that does not exist is not in that list (O4).

## 4. Infra: statistics as values

`CStats::forEachQuantity(visitor)` gives each quantity's name, value and scope (`frame` or `session`). One entry for every number `printStats(3)` prints; `printStats` itself is not edited.

The names, their groups and their scopes are the table in [contracts/events.md](contracts/events.md); it is the only copy, and the schema requires each name. Only `frameCpuTime`, the four CSG counters and `tesselationOverhead` have the scope `frame`: they are the ones the renderer resets with each frame (`renderer.cpp:304`, `rendererContext.cpp:1155`, `surface.cpp:2292`). Everything else is reset once, at `RiBegin` (`renderer.cpp:108`).

The names are `CStats`'s members, except the two network totals, the CPU time and the elapsed time, which are named for their unit. The ratios the text prints are added under the names of that table and are absent when their divisor is 0.

## 5. orender

### `CEventStream` (`src/orender/eventStream.h`)

Implements both observers. States: `closed` (no option) → `held` (the destination is open, options are still being read) → `open` → `ended`, or `failed` after the first write error. It has the descriptor, the mutex, the owner's process id, the diagnostics held so far, the last progress count of the current frame, the time of the last `progress` of the process, and the open frame's `index` and `frame`. In `failed` and `ended` every event is dropped. It is never destroyed. `start(threads)` writes `session` and then the held diagnostics, in order; `orender` calls it when all options are read, and the exit function calls it when the process ends while the stream is `held` (D9). In that second case `threads` is `null` when a usage error, `-h`, `-v` or `-sizereport` ended the options loop (O1, O6). While a thread holds the mutex, `SIGPIPE`, `SIGHUP` and `SIGINFO` are blocked in it; statistics and progress text reports are dropped before the mutex is asked for.

`CProgressLimiter(clock)` is the rule of research R9 alone, without I/O.

### Exit status (`src/orender/exitStatus.h`)

One list: name, number, meaning ([contracts/exit-status.md](contracts/exit-status.md)). `int finalExitStatus(int cancelSignal, int lastError)` is the precedence rule. `cancelSignal` is `cancelSignal()` read once, when no frame is left to run; a later signal is not seen (D2). The moment is the end of the scene input (O2). `orenderExit(int)` records the status for `session_end` and ends the process; no other `exit` call stays in `orender.cpp`.

### Signal handlers (`src/orender/cancelSignals.h`)

`installCancelHandlers()` is called for a render only, after the options are read and before start-up, and keeps an inherited "ignored" (M2, D3). `armCancelChecks()` is called when `RiBegin` has returned: from then on the parser and the dispatchers act on the flag, a request made during start-up included. The first signal calls `requestCancel`, a later one `_exit(128 + n)`. **Where in `main()` (tasks stage, 2026-12-22)**: the handlers are installed after the `-r` daemon branch (`port != 0`, which exits) and the stdin check, only when the run is neither a `-c` child (`clientport == 0`: that branch comes after `runLocalServers` in the code, so the guard is needed) nor a `-k` run, and before the `localChildren != 0` block that calls `runLocalServers` and before `RiBegin`.

### Standard output during the capability query

A scope around `collectCapabilities()` sends descriptor 1 to stderr and restores it (D12).

## 6. Shading

`std::vector<const OrBxdfTable *> registeredBxdfs()` in `bxdfRegistry.h`: the accepted tables in registration order.
