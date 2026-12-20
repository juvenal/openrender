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
| `cancelRequested()` | `bool` | one relaxed load |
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
| `stats` | where the text report prints; main | index, the list of quantities |
| `frameEnd` | after the displays and data files are closed; main | index, status, wall and CPU time, outputs |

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

A plain value with the fields of [contracts/capabilities.md](contracts/capabilities.md), filled by `collectCapabilities()`. Needs no session. Two calls give equal values in one process unless a registration happened between them.

## 4. Infra: statistics as values

`CStats::forEachQuantity(visitor)` gives each quantity's name, value and scope (`frame` or `session`). One entry for every number `printStats(3)` prints; `printStats` itself is not edited.

| Group | Names |
|---|---|
| Frame | `frameCpuTime`, the CSG group |
| Process | `elapsedTime`, `zoneMemory`, `peakZoneMemory`, `netBytesReceived`, `netBytesSent` |
| Objects | `numXforms`, `numAttributes`, `numGprims`, `numOptions`, `textureMemory`, `numTextures` |
| Rasterizer | `numRasterGridsCreated`, `numRasterGridsShaded`, `numRasterVerticesCreated`, `numRasterGridsRendered`, `numPeakSurfaces`, `numSplits`, `numUsplits`, `numVsplits`, `numUVsplits` |
| Cells | `numCellGridsShaded`, `numCellLayouts`, `numCellFallbackHits` |
| Blobby | `numBlobbies`, `numBlobbyLeaves`, `numBlobbyFieldEvals`, `numBlobbyWeightedEvals`, `numBlobbyCellsVisited`, `numBlobbySurfaceCells`, `numBlobbyTriangles`, `numBlobbyLatticeCells` |
| CSG | `numCsgClassifications`, `numCsgSeamSplits`, `numCsgInstancesResolved`, `numCsgProceduralExpansions` |
| Rays | `numTracedRays`, `numReflectionRays`, `numTransmissionRays`, `numGatherRays`, `numIndirectDiffuseRays`, `numOcclusionRays`, `numPhotonRays` |
| Textures | `numPeakTextures`, `numPeakEnvironments`, `peakTextureSize`, `numTextureMisses`, `transferredTextureData` |
| Shading | `numSampled`, `numShaded`, `numShade` |
| Global illumination | `numIndirectDiffuseSamples`, `numOcclusionSamples`, `numIndirectDiffusePhotonmapLookups` |
| 3D textures | `brickmapPeakMem`, `numBrickmapLookups`, `numBrickmapCacheHits`, `numBrickmapCachePageins`, `numBrickmapCachePageouts` |
| Tessellation | `tesselationPeakMemory`, `tesselationMemory`, `tesselationCacheHits`, `tesselationCacheMisses`, `tesselationOverhead` |

The names are `CStats`'s members, except the two network totals, the CPU time and the elapsed time, which are named for their unit. Derived numbers of the text are added under clear names (`gridCullingPercent`, `verticesPerGrid`, `overdraw`, `uSplitPercent`, `vSplitPercent`, `uvSplitPercent`, `surfaceCellPercent`, `visitedCellPercent`, `bytesPerTextureMiss`, `averageSampling`, `averageShading`) and are absent when their divisor is 0.

## 5. orender

### `CEventStream` (`src/orender/eventStream.h`)

Implements both observers. States: `closed` (no option) → `open` → `ended`, or `failed` after the first write error. It has the descriptor, the mutex, the owner's process id, the last progress count and time of the current frame, and the open frame's `index` and `frame`. In `failed` and `ended` every event is dropped. It is never destroyed. `session` is written with the first event. While a thread holds the mutex, `SIGPIPE`, `SIGHUP` and `SIGINFO` are blocked in it; statistics and progress text reports are dropped before the mutex is asked for.

`CProgressLimiter(clock)` is the rule of research R9 alone, without I/O.

### Exit status (`src/orender/exitStatus.h`)

One list: name, number, meaning ([contracts/exit-status.md](contracts/exit-status.md)). `int finalExitStatus(int cancelSignal, int lastError)` is the precedence rule. `orenderExit(int)` records the status for `session_end` and ends the process; no other `exit` call stays in `orender.cpp`.

## 6. Shading

`std::vector<const OrBxdfTable *> registeredBxdfs()` in `bxdfRegistry.h`: the accepted tables in registration order.
