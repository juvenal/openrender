# Contract: the event stream (schema 1.0.0)

`orender --events <dest>` writes JSON Lines: one JSON object per line, UTF-8 (RFC 8259), each line ended by one newline. The machine-readable form of this document is [schema/events.schema.json](schema/events.schema.json); implement copies both to `DEVNOTES_DETAILS/`.

## Destination

| `<dest>` | Meaning |
|---|---|
| `-` | stderr. Always this, never "read the scene from standard input" |
| `fd:N` | the open file descriptor `N`. `fd:1` is accepted; other text can reach stdout |
| anything else | a file path. A new file is created with the user's normal permissions (mode 0666 less the umask). An existing file is overwritten from its start and keeps its permissions **(D10)** |

- A missing value, an empty string and `fd:` without a number are command-line errors (status 1). So is `--events` given twice, with the same destination or not **(D4)**.
- The path is opened like any file opened for writing (a symbolic link is followed), as soon as the option is read. Do not give the name of an image or a scene.
- A well-formed destination that cannot be opened or written is reported once on stderr. The render and its status do not change.
- `--events` with `-r`, `-c` or `-k` is a command-line error (status 1) **(M3)**.
- A program should use `fd:N` or a path. On `-`, text of the renderer or of a helper process shares the stream: an event is never cut by other text of `orender`, but text with no newline can stand before it.
- The reader must keep reading. A full pipe makes the render wait.

## Rules for consumers

- Ignore fields and event types you do not know. A MINOR version adds them; a MAJOR version removes or changes one; a PATCH version changes no shape.
- A MINOR version can add a value to a list of names (a status, a severity, an exit status). Treat a value you do not know as "unknown", not as an error. The schema files list the values of their own version, so validate a stream with the schema of its version.
- `job` is a reserved optional string on every event (spec 070). Version 1.0 never writes it.
- A field with no value is absent, except where this document says null.
- Numbers are finite. Integers are written in full, with no limit. A consumer that reads every JSON number as a double, as JavaScript does, loses precision above 2^53 **(D11)**.
- A `message` is written in full, whatever its length, and every report gives one line: nothing is cut and no two reports are merged **(D11)**. A reader must not assume a longest line.
- Text that is not valid UTF-8 has each bad byte written as `\u00xx`.

## Order

```text
session
  { diagnostic | frame }*
session_end
frame := frame_begin { progress | diagnostic }* stats { diagnostic }* frame_end
```

- `session` is the first line. It is written when all options have been read, before the renderer starts, so its `threads` is the number in effect **(D9)**.
- A diagnostic raised while the options are read, after `--events`, is held and sent right after `session`, in order. An argument error found before `--events` is text only.
- When a command-line error ends the process and `--events` was already read, the stream still has `session`, the held diagnostics and `session_end` with 1. The same holds for `--events` followed by `-h`, `-v` or `-sizereport`, with 0.
- `session_end` is last and is sent once, also when a severe error ends the process.
- A `diagnostic` can come anywhere in a frame, after `stats` too, up to `frame_end` **(D8)**.
- A frame that was begun always has exactly one `stats` and one `frame_end`, whatever its status, with two exceptions: the process ended by a severe error, or the scene ended inside an open world block (GitHub #329). `stats` can be missing in those two cases only, and `session_end` closes the stream.
- Nothing follows a second `SIGINT` or `SIGTERM`, a crash or `SIGKILL`: a stream without `session_end` was cut.
- A "frame" is one world block. `index` counts them from 1 in this process. `frame` is the number of `FrameBegin`, or null when there is none. Two world blocks in one `FrameBegin` have the same `frame` and different `index`.
- A frame that the `-f` range leaves out has no events, and its world block still takes its `index` (added in phase 8, decided by the maintainer): there is one index per world block of the scene, so indexes can have gaps. With `-f 2` on a scene of three frames, frame 2 has `index` 2.

## Events

### `session`

| Field | Type | Meaning |
|---|---|---|
| `type` | `"session"` | |
| `schema` | string | `"1.0.0"` |
| `version` | string | the version `orender -v` prints |
| `build` | object | the same object as `build` in [capabilities.md](capabilities.md) |
| `threads` | integer or null | the `-t:N` in effect once all options are read, else the number of CPUs. `-P`, `-s` and `-c` drop `-t:N`. The scene can change it: see `frame_begin`. `null` only when a usage error, `-h`, `-v` or `-sizereport` ends the process before all options are read **(O1, O6)** |
| `pid` | integer | process id |

### `frame_begin`

Sent when the world block begins, after the displays have started.

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | integer; integer or null | see Order |
| `width`, `height` | integer | size of the rendered window in pixels, after the crop |
| `threads` | integer | render threads of this frame |
| `hider`, `integrator` | string | the names the frame resolved to |
| `displays` | array | one object per display, in the order the renderer keeps them |

A display has `name` (the resolved output name), `type` (as the scene gives it, such as `"file"` or `"shadow"`), `mode` (such as `"rgba"`) and `started` (boolean).

### `progress`

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `done`, `total` | integer | buckets |
| `fraction` | number | `done / total` |

- `done` increases from one event to the next of the same frame. The last event of a frame that completes has `fraction` 1; a frame that was cancelled, or whose displays all failed, may end lower **(D5)**.
- At most 10 events per second for the whole process, not for each frame: the first event of a frame can be dropped because the frame before it has just sent one. The event with `done` equal to `total` is always sent **(D6)**.
- A frame that commits no bucket (a photon pass, no active display) has none.

### `diagnostic`

| Field | Type | Meaning |
|---|---|---|
| `code`, `codeName` | integer, string | the `RIE_*` number and name of `ri.h`. 11 is `RIE_INCAPABLE` |
| `severity`, `severityName` | integer, string | 0 `RIE_INFO`, 1 `RIE_WARNING`, 2 `RIE_ERROR`, 3 `RIE_SEVERE` |
| `message` | string | exactly the text the error handler receives, with its prefix and its newline |
| `file`, `line` | string, integer | the RIB file and the line where the current statement starts. Absent when no RIB is being read |
| `index`, `frame` | | present while a frame is open |

- One event per report that reaches the error handler, whatever the handler is and with or without `-q`. Its code and severity are the ones the handler receives.
- While a frame renders, `line` is the line of its `WorldEnd`. After a nested archive ends it can be that archive's last statement until the next statement begins. It equals the prefix of the text. An `RIE_INFO` message has no prefix, and its event still has `file` and `line` while a RIB is being read.
- Before the renderer starts, the code is the one the same report would have later, and there is no prefix. Command-line errors are sent too, with the codes of the table below.
- Not sent: `RIE_LOG` messages, which go to the log file and never to the handler, and the text forms of progress and statistics.
- An error raised while the renderer starts, such as a failed connection to a render server, is a `diagnostic` with severity 2 while the exit status can still be 0.

**Command-line errors (D7).** No error handler sees these, so this document assigns their code and severity. `message` is the text `orender` prints; with `-q` the text of some of them is not printed and the event is still sent. A warning does not end the process and does not change the status.

| Situation | Code | Severity |
|---|---|---|
| an option without its value, or with a value that cannot be read (`-c`, `-s`, `-k`, `-f`, `--events`) | `RIE_BADTOKEN` | `RIE_ERROR` |
| an unknown option | `RIE_BADTOKEN` | `RIE_WARNING` |
| options that exclude each other: client and server options together, several processes for a server, standard input with a network or multiprocess render, `--events` twice or with `-r`, `-c` or `-k`, `--capabilities` with a scene or with `--events`, `--json` without `--capabilities` | `RIE_CONSISTENCY` | `RIE_ERROR` |
| `-t:N` dropped because of a network or multiprocess render | `RIE_CONSISTENCY` | `RIE_WARNING` |
| more processes asked for than `-P` allows; the number is lowered | `RIE_LIMIT` | `RIE_WARNING` |
| a RIB file that does not exist, with `-P:N` | `RIE_NOFILE` | `RIE_ERROR` |
| subprocesses that could not be started | `RIE_SYSTEM` | `RIE_ERROR` |

An error of `--events` itself is an event only when an earlier `--events` opened the stream; otherwise it is text on stderr.

### `stats`

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `values` | object | the quantities of the end-of-frame report of `-t`, as numbers |

- Every quantity is sent, whatever the statistics level. Values are the raw ones; the text rounds them.
- Every name of the table is present in every `stats` event, and the schema requires each one, so a renamed quantity fails the schema test. The ratios under the table are the exception: a ratio is absent when its divisor is 0 and is optional in the schema, so a renamed ratio is caught by `MachineInterface_Stats` and not by the schema **(O5)**.
- A refused, aborted, cancelled or display-failed frame has `stats` too: all of them end through the code that prints the text report (`CRenderer::endFrame()`).

**Scope.** `frame`: the value starts again with each frame. `session`: a total, a peak or a number of live objects that the renderer never resets between frames, so subtract two events to get one frame's share of a total. Every name not marked "frame" below is `session`.

| Group | Names |
|---|---|
| Time | `frameCpuTime` (**frame**, seconds of the process), `elapsedTime` (seconds since the renderer started) |
| Memory and network, bytes | `zoneMemory`, `peakZoneMemory`, `netBytesReceived`, `netBytesSent` |
| Live objects | `numXforms`, `numAttributes`, `numGprims`, `numOptions`, `textureMemory` (bytes), `numTextures` |
| Rasterizer | `numRasterGridsCreated`, `numRasterGridsShaded`, `numRasterVerticesCreated`, `numRasterGridsRendered`, `numPeakSurfaces`, `numSplits`, `numUsplits`, `numVsplits`, `numUVsplits` |
| Cells | `numCellGridsShaded`, `numCellLayouts`, `numCellFallbackHits`, `numCellGridsReshaded` (added in phase 9, from the merge of GitHub #279: the fourth number of the `Cell grids:` line) |
| Blobby | `numBlobbies`, `numBlobbyLeaves`, `numBlobbyFieldEvals`, `numBlobbyWeightedEvals`, `numBlobbyCellsVisited`, `numBlobbySurfaceCells`, `numBlobbyTriangles`, `numBlobbyLatticeCells` |
| CSG (**frame**, all four) | `numCsgClassifications`, `numCsgSeamSplits`, `numCsgInstancesResolved`, `numCsgProceduralExpansions` |
| Rays | `numTracedRays`, `numReflectionRays`, `numTransmissionRays`, `numGatherRays`, `numIndirectDiffuseRays`, `numOcclusionRays`, `numPhotonRays` |
| Textures | `numPeakTextures`, `numPeakEnvironments`, `peakTextureSize` (bytes), `numTextureMisses`, `transferredTextureData` (bytes) |
| Shading | `numSampled`, `numShaded`, `numShade` |
| Global illumination | `numIndirectDiffuseSamples`, `numOcclusionSamples`, `numIndirectDiffusePhotonmapLookups` |
| 3D textures | `brickmapPeakMem` (bytes), `numBrickmapLookups`, `numBrickmapCacheHits`, `numBrickmapCachePageins`, `numBrickmapCachePageouts` |
| Tessellation | `tesselationPeakMemory`, `tesselationMemory` (bytes), `tesselationCacheHits`, `tesselationCacheMisses`, `tesselationOverhead` (**frame**, bytes) |

Ratios, each absent from the JSON whenever its divisor is 0 (the JSON never carries `inf` or `NaN` for a ratio; the text report keeps printing what it prints, `inf` included): `gridCullingPercent`, `verticesPerGrid`, `overdraw`, `uSplitPercent`, `vSplitPercent`, `uvSplitPercent`, `surfaceCellPercent`, `visitedCellPercent`, `bytesPerTextureMiss`, `averageSampling`, `averageShading`. They are computed from the values of the same event and have their scope.

### `frame_end`

Sent after every started display has finished.

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `status` | string | `complete`, `refused`, `aborted`, `display-failed`, `cancelled` |
| `wallTime`, `cpuTime` | number | seconds from the start of the world block to this event; `cpuTime` is the process's |
| `outputs` | array | the displays that were still working when they were finished, except `framebuffer` **(M5)** |

An output has `name`, `type` and, when a file of that name exists after the display finished, `path`. A driver that changes the name (the `rgbe` driver adds `.pic` to a name with no extension) gives no `path`. With status `cancelled` or `display-failed` the files are incomplete images.

When several statuses fit, the first of this list is sent: `refused`, `aborted`, `cancelled`, `display-failed`, `complete`. Errors in the scene do not change the status of a frame: look at the `diagnostic` events and at `exit`.

### `session_end`

| Field | Type | Meaning |
|---|---|---|
| `exit` | integer | the exit status of the process, as a shell shows it: see [exit-status.md](exit-status.md) |
| `exitName` | string | the row's name |

## Example

```json
{"type":"session","schema":"1.0.0","version":"1.0.0-dev.S.F","build":{"jit":true,"llvm":"21.1","oiio":null,"openexr":"3.4.1"},"threads":8,"pid":4711}
{"type":"frame_begin","index":1,"frame":1,"width":640,"height":480,"threads":8,"hider":"reyes","integrator":"classic","displays":[{"name":"a.tif","type":"file","mode":"rgba","started":true}]}
{"type":"progress","index":1,"frame":1,"done":120,"total":1200,"fraction":0.1}
{"type":"diagnostic","index":1,"frame":1,"code":45,"codeName":"RIE_NOSHADER","severity":2,"severityName":"RIE_ERROR","message":"a.rib (12): Failed to find shader \"foo\"\n","file":"a.rib","line":12}
{"type":"progress","index":1,"frame":1,"done":1200,"total":1200,"fraction":1}
{"type":"stats","index":1,"frame":1,"values":{"frameCpuTime":3.2,"numTracedRays":0,...}}
{"type":"frame_end","index":1,"frame":1,"status":"complete","wallTime":1.9,"cpuTime":3.2,"outputs":[{"name":"a.tif","type":"file","path":"a.tif"}]}
{"type":"session_end","exit":255,"exitName":"error"}
```

In a real stream `S` and `F` are numbers and `values` holds every quantity of the table; the `...` stands for the rest.

## Schema files

The schema files use this subset of JSON Schema only: `type` (one name or a list of names), `required`, `properties`, `items`, `enum`, `const` and `oneOf`, with `$schema` and `title` as annotations. A keyword applies together with the others of the same object, so `oneOf` can add conditions to `required` and `properties` (the `sloinfo` schema does). The project's checker implements exactly this subset and fails on any other keyword, so a rule can never be skipped in silence.
