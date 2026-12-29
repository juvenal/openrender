# Machine interface of `orender` and `sloinfo`

This guide describes what a program can read from openRender instead of scraping its text: the event stream of `orender --events`, the capability report of `orender --capabilities --json`, `sloinfo --json`, the exit status and the clean stop on `SIGINT` and `SIGTERM`. It is the reference for a front end, a render farm dispatcher or a test harness. The text output of the programs is unchanged and has no fixed format; only what this guide describes is a promise.

Schema version of orender (the event stream and the capability report): 1.0.0

Schema version of sloinfo: 1.1.0

Each program has its own version, written in every object it produces (`schema`) and in the title of its schema file (`events` and `capabilities` carry orender's, `sloinfo` its own). The rules for changing it are in the section on versions. Three schema files are the machine-readable form of this guide, in the JSON Schema subset described at the end:

- `DEVNOTES_DETAILS/machine-interface/events.schema.json`: one line of the event stream
- `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json`: the capability report
- `DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json`: one object of `sloinfo --json`

The programs and tests named here are `orender` and `sloinfo` (`src/orender/orender.cpp`, `src/sloinfo/sloinfo.cpp`); the options are also in `man/orender.1` and `man/sloinfo.1`.

## Options

| Option | Program | What it does |
|---|---|---|
| `--events <dest>` | `orender` | writes the event stream to `<dest>` while the run goes on |
| `--capabilities` | `orender` | prints what this build can do, as text, and exits 0 |
| `--capabilities --json` | `orender` | the same report as one JSON object on one line |
| `--json` | `sloinfo` | prints the description of each shader as JSON |

Without these options nothing a program writes changes, with four exceptions that this work made on purpose: an unreadable RIB ends with status 255, `SIGINT` and `SIGTERM` stop a render cleanly with 130 and 143, a PNG closed early is a valid file, and a deep shadow index has no undefined bytes.

Errors of the options themselves end with status 1 and a message on standard error, also with `-q`: `--events` without a value, with an empty value, with `fd:` and no number, given twice, or together with `-r`, `-c` or `-k`; `--capabilities` together with a scene or with `--events`; `--json` for `orender` without `--capabilities`.

## The event stream

`orender --events <dest>` writes JSON Lines: one JSON object per line, UTF-8, each line ended by one newline. The first member of an object is `type`, which names the event.

### Destination

| `<dest>` | Meaning |
|---|---|
| `-` | standard error. Never "read the scene from standard input" |
| `fd:N` | the open file descriptor `N` (`fd:1` is accepted, and other text can then reach standard output) |
| anything else | a file path. A new file is created with the user's normal permissions; an existing file is overwritten from its start and keeps its permissions |

- A program should use `fd:N` or a path. On `-` the text of the renderer or of a helper process shares the stream: an event is never cut by other text of `orender`, but text with no newline can stand before it.
- The path is opened like any file opened for writing, as soon as the option is read. Do not give the name of an image or a scene.
- A destination that is well formed and cannot be opened or written is reported once on standard error. The render and its status do not change.
- The reader must keep reading. A full pipe makes the render wait.
- `-q` does not silence the events. A render started with `-P:N` writes events from the parent only; its subprocesses write none.

### Order

```text
session
  { diagnostic | frame }*
session_end
frame := frame_begin { progress | diagnostic }* stats { diagnostic }* frame_end
```

- `session` is the first line. It is written when all options have been read, before the renderer starts, so its `threads` is the number in effect.
- A diagnostic raised while the options are read, after `--events`, is held and sent right after `session`, in order. An argument error found before `--events` is text only.
- When a command-line error ends the process and `--events` was already read, the stream still has `session`, the held diagnostics and `session_end` with 1. The same holds for `--events` followed by `-h`, `-v` or `-sizereport`, with 0.
- `session_end` is last and is sent once, also when a severe error ends the process.
- A `diagnostic` can come anywhere in a frame, after `stats` too, up to `frame_end`.
- A frame that was begun has exactly one `stats` and one `frame_end`, whatever its status, with two exceptions: the process ended by a severe error, or the scene ended inside an open world block. `stats` can be missing in those two cases only, and `session_end` closes the stream.
- Nothing follows a second `SIGINT` or `SIGTERM`, a crash or `SIGKILL`: a stream without `session_end` was cut.
- A "frame" is one world block. `index` counts the world blocks from 1 in this process, and a world block that the `-f` range leaves out has no events but still takes its `index`, so indexes can have gaps: with `-f 2` on a scene of three frames, frame 2 has `index` 2. `frame` is the number of `FrameBegin`, or null when there is none. Two world blocks in one `FrameBegin` have the same `frame` and different `index`.

### Rules for consumers

- Ignore fields and event types you do not know. A MINOR version adds them; a MAJOR version removes or changes one; a PATCH version changes no shape.
- A MINOR version can add a value to a list of names (a status, a severity, an exit status). Treat a value you do not know as "unknown", not as an error. The schema files list the values of their own version, so validate a stream with the schema of its version.
- `job` is a reserved optional string on every event. Versions 1.0 and 1.1 never write it.
- A field with no value is absent, except where this guide says null.
- Numbers are finite. Integers are written in full, with no limit. A consumer that reads every JSON number as a double, as JavaScript does, loses precision above 2^53.
- A `message` is written in full, whatever its length, and every report gives one line: nothing is cut and no two reports are merged. A reader must not assume a longest line. (A message that the renderer itself cuts, at 512 bytes, is cut before the stream sees it.)
- Text that is not valid UTF-8 has each bad byte written as `\u00xx`.

### `session`

| Field | Type | Meaning |
|---|---|---|
| `type` | `"session"` | |
| `schema` | string | the schema version of orender, `"1.0.0"` |
| `version` | string | the version `orender -v` prints |
| `build` | object | the same object as `build` of the capability report |
| `threads` | integer or null | the `-t:N` in effect once all options are read, else the number of CPUs. `-P`, `-s` and `-c` drop `-t:N`. The scene can change it: see `frame_begin`. null only when a usage error, `-h`, `-v` or `-sizereport` ends the process before all options are read |
| `pid` | integer | the process id |
| `job` | string | reserved; absent in versions 1.0 and 1.1 |

### `frame_begin`

Sent when the world block begins, after the displays have started.

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | integer; integer or null | see Order |
| `width`, `height` | integer | the size of the rendered window in pixels, after the crop |
| `threads` | integer | render threads of this frame |
| `hider`, `integrator` | string | the names the frame resolved to |
| `displays` | array | one object per display, in the order the renderer keeps them |

A display has `name` (the resolved output name), `type` (as the scene gives it, such as `"file"` or `"shadow"`), `mode` (such as `"rgba"`) and `started` (boolean).

### `progress`

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `done`, `total` | integer | buckets |
| `fraction` | number | `done` over `total` |

- `done` increases from one event to the next of the same frame. The last event of a frame that completes has `fraction` 1; a frame that was cancelled, or whose displays all failed, may end lower.
- At most 10 events per second for the whole process, not for each frame; the event with `done` equal to `total` is always sent.
- A frame that commits no bucket (a photon pass, no active display) has none.

### `diagnostic`

| Field | Type | Meaning |
|---|---|---|
| `code`, `codeName` | integer, string | the `RIE_*` number and name of `ri.h` |
| `severity`, `severityName` | integer, string | 0 `RIE_INFO`, 1 `RIE_WARNING`, 2 `RIE_ERROR`, 3 `RIE_SEVERE` |
| `message` | string | exactly the text the error handler receives, with its prefix and its newline |
| `file`, `line` | string, integer | the RIB file and the line where the current statement starts. Absent when no RIB is being read |
| `index`, `frame` | | present while a frame is open |

- One event per report that reaches the error handler, whatever the handler is and with or without `-q`. Its code and severity are the ones the handler receives.
- While a frame renders, `line` is the line of its `WorldEnd`. An `RIE_INFO` message has no prefix, and its event still has `file` and `line` while a RIB is being read.
- Not sent: `RIE_LOG` messages, which go to the log file and never to the handler, and the text forms of progress and statistics.
- An error raised while the renderer starts, such as a failed connection to a render server, is a `diagnostic` with severity 2 while the exit status can still be 0.
- Command-line errors are sent too, when `--events` was already read. No error handler sees them, so the codes are assigned here:

| Situation | Code | Severity |
|---|---|---|
| an option without its value, or with a value that cannot be read (`-c`, `-s`, `-k`, `-f`, `--events`) | `RIE_BADTOKEN` | `RIE_ERROR` |
| an unknown option | `RIE_BADTOKEN` | `RIE_WARNING` |
| options that exclude each other (client and server options together, several processes for a server, standard input with a network or multiprocess render, `--events` twice or with `-r`, `-c` or `-k`, `--capabilities` with a scene or with `--events`, `--json` without `--capabilities`) | `RIE_CONSISTENCY` | `RIE_ERROR` |
| `-t:N` dropped because of a network or multiprocess render | `RIE_CONSISTENCY` | `RIE_WARNING` |
| more processes asked for than `-P` allows; the number is lowered | `RIE_LIMIT` | `RIE_WARNING` |
| a RIB file that does not exist, with `-P:N` | `RIE_NOFILE` | `RIE_ERROR` |
| subprocesses that could not be started | `RIE_SYSTEM` | `RIE_ERROR` |

An error of `--events` itself is an event only when an earlier `--events` opened the stream; otherwise it is text on standard error.

### `stats`

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `values` | object | the quantities of the end-of-frame report of `-t`, as numbers |

- Every quantity is sent, whatever the statistics level (the text report needs `-x 3`; the event does not). Values are the raw ones; the text rounds them.
- Every quantity of the table below that is not a ratio is present in every `stats` event, and the schema requires each one. A ratio is absent when its divisor is 0 and is optional in the schema: the JSON never carries `inf` or `NaN`.
- A refused, aborted, cancelled or display-failed frame has `stats` too.

The scope tells how to read a value. `frame`: the value starts again with each frame. `session`: a total, a peak or a number of live objects that the renderer never resets between frames, so subtract two events to get one frame's share of a total. A ratio is computed from the values of the same event and has their scope.

| Quantity | Scope | Unit | Meaning |
|---|---|---|---|
| `frameCpuTime` | frame | seconds | CPU time of the process spent on this frame |
| `elapsedTime` | session | seconds | time since the renderer started |
| `zoneMemory` | session | bytes | memory in use in the renderer zones now |
| `peakZoneMemory` | session | bytes | the peak of `zoneMemory` |
| `netBytesReceived` | session | bytes | received from render servers or the client |
| `netBytesSent` | session | bytes | sent to render servers or the client |
| `numXforms` | session | count | transform instances alive |
| `numAttributes` | session | count | attribute instances alive |
| `numGprims` | session | count | geometric primitive instances alive |
| `numOptions` | session | count | option instances alive |
| `textureMemory` | session | bytes | memory held by textures |
| `numTextures` | session | count | textures alive |
| `numRasterGridsCreated` | session | count | grids created by the rasterizer |
| `numRasterGridsShaded` | session | count | grids shaded |
| `numRasterVerticesCreated` | session | count | vertices created |
| `numRasterGridsRendered` | session | count | grids rendered (a grid in several buckets counts for each) |
| `numPeakSurfaces` | session | count | the peak number of surfaces |
| `numSplits` | session | count | surface splits |
| `numUsplits` | session | count | splits in u |
| `numVsplits` | session | count | splits in v |
| `numUVsplits` | session | count | splits in u and v |
| `numCellGridsShaded` | session | count | cell grids shaded for the raytrace hider |
| `numCellLayouts` | session | count | cell layouts built |
| `numCellFallbackHits` | session | count | camera hits that fell back to per-hit shading |
| `numCellGridsReshaded` | session | count | cells shaded again for more of their quads |
| `numBlobbies` | session | count | blobby primitives |
| `numBlobbyLeaves` | session | count | blobby primitive fields |
| `numBlobbyFieldEvals` | session | count | field evaluations |
| `numBlobbyWeightedEvals` | session | count | weighted evaluations |
| `numBlobbyCellsVisited` | session | count | lattice cells visited |
| `numBlobbySurfaceCells` | session | count | cells the surface crosses |
| `numBlobbyTriangles` | session | count | triangles made |
| `numBlobbyLatticeCells` | session | count | cells of a dense lattice over the extent |
| `numCsgClassifications` | frame | count | CSG point classifications |
| `numCsgSeamSplits` | frame | count | CSG seam splits |
| `numCsgInstancesResolved` | frame | count | CSG instances resolved |
| `numCsgProceduralExpansions` | frame | count | CSG procedural expansions |
| `numTracedRays` | session | count | rays traced, all kinds |
| `numReflectionRays` | session | count | reflection rays |
| `numTransmissionRays` | session | count | transmission rays |
| `numGatherRays` | session | count | gather rays |
| `numIndirectDiffuseRays` | session | count | indirect diffuse rays |
| `numOcclusionRays` | session | count | occlusion rays |
| `numPhotonRays` | session | count | photon rays |
| `numPeakTextures` | session | count | the peak number of texture instances |
| `numPeakEnvironments` | session | count | the peak number of environment instances |
| `peakTextureSize` | session | bytes | the peak texture memory |
| `numTextureMisses` | session | count | texture cache misses |
| `transferredTextureData` | session | bytes | texture data transferred on misses |
| `numSampled` | session | count | points sampled |
| `numShaded` | session | count | points shaded |
| `numShade` | session | count | shading calls |
| `numIndirectDiffuseSamples` | session | count | samples of `indirectdiffuse` |
| `numOcclusionSamples` | session | count | samples of `occlusion` |
| `numIndirectDiffusePhotonmapLookups` | session | count | photon map lookups |
| `brickmapPeakMem` | session | bytes | the peak brick map memory |
| `numBrickmapLookups` | session | count | brick map lookups |
| `numBrickmapCacheHits` | session | count | brick cache hits |
| `numBrickmapCachePageins` | session | count | bricks paged in |
| `numBrickmapCachePageouts` | session | count | bricks paged out |
| `tesselationPeakMemory` | session | bytes | the peak tessellation cache memory |
| `tesselationMemory` | session | bytes | tessellation cache memory |
| `tesselationCacheHits` | session | count | tessellation cache hits |
| `tesselationCacheMisses` | session | count | tessellation cache misses |
| `tesselationOverhead` | frame | bytes | tessellation overhead |
| `gridCullingPercent` | session | percent | grids created and not shaded, of the grids created (a ratio: absent when its divisor is 0) |
| `verticesPerGrid` | session | ratio | `numRasterVerticesCreated` over `numRasterGridsCreated` (a ratio: absent when its divisor is 0) |
| `overdraw` | session | ratio | `numRasterGridsRendered` over `numRasterGridsCreated` (a ratio: absent when its divisor is 0) |
| `uSplitPercent` | session | percent | `numUsplits` of `numSplits` (a ratio: absent when its divisor is 0) |
| `vSplitPercent` | session | percent | `numVsplits` of `numSplits` (a ratio: absent when its divisor is 0) |
| `uvSplitPercent` | session | percent | `numUVsplits` of `numSplits` (a ratio: absent when its divisor is 0) |
| `surfaceCellPercent` | session | percent | `numBlobbySurfaceCells` of `numBlobbyCellsVisited` (a ratio: absent when its divisor is 0) |
| `visitedCellPercent` | session | percent | `numBlobbyCellsVisited` of `numBlobbyLatticeCells` (a ratio: absent when its divisor is 0) |
| `bytesPerTextureMiss` | session | bytes | `transferredTextureData` over `numTextureMisses` (a ratio: absent when its divisor is 0) |
| `averageSampling` | session | ratio | `numSampled` over `numShade` (a ratio: absent when its divisor is 0) |
| `averageShading` | session | ratio | `numShaded` over `numShade` (a ratio: absent when its divisor is 0) |

### `frame_end`

Sent after every started display has finished.

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `status` | string | `complete`, `refused`, `aborted`, `display-failed`, `cancelled` |
| `wallTime`, `cpuTime` | number | seconds from the start of the world block to this event; `cpuTime` is the process's |
| `outputs` | array | the displays that were still working when they were finished, except `framebuffer` |

An output has `name`, `type` and, when a file of that name exists after the display finished, `path`. A driver that changes the name (the `rgbe` driver adds `.pic` to a name with no extension) gives no `path`. With status `cancelled` or `display-failed` the files are incomplete images.

When several statuses fit, the first of this list is sent: `refused`, `aborted`, `cancelled`, `display-failed`, `complete`. Errors in the scene do not change the status of a frame: look at the `diagnostic` events and at `exit`.

### `session_end`

| Field | Type | Meaning |
|---|---|---|
| `exit` | integer | the exit status of the process, as a shell shows it |
| `exitName` | string | the name of the row of the exit status table |

### Example

```json
{"type":"session","schema":"1.0.0","version":"1.0.0-dev.S.F","build":{"jit":true,"llvm":"21.1","oiio":null,"openexr":"3.4.1"},"threads":8,"pid":4711}
{"type":"frame_begin","index":1,"frame":1,"width":640,"height":480,"threads":8,"hider":"reyes","integrator":"classic","displays":[{"name":"a.tif","type":"file","mode":"rgba","started":true}]}
{"type":"progress","index":1,"frame":1,"done":120,"total":1200,"fraction":0.1}
{"type":"diagnostic","index":1,"frame":1,"code":45,"codeName":"RIE_NOSHADER","severity":2,"severityName":"RIE_ERROR","message":"a.rib (12): Failed to find shader \"foo\"\n","file":"a.rib","line":12}
{"type":"progress","index":1,"frame":1,"done":1200,"total":1200,"fraction":1}
{"type":"stats","index":1,"frame":1,"values":{"frameCpuTime":3.2,"numTracedRays":0,"...":0}}
{"type":"frame_end","index":1,"frame":1,"status":"complete","wallTime":1.9,"cpuTime":3.2,"outputs":[{"name":"a.tif","type":"file","path":"a.tif"}]}
{"type":"session_end","exit":255,"exitName":"error"}
```

In a real stream the version is the one `orender -v` prints, and `values` holds every quantity of the table; the `"..."` member stands for the rest.

## Exit status

`src/orender/exitStatus.h` holds the rows. `orender -h` prints them and a test compares the header, the help, `man/orender.1` and this table.

| Status | Name | Meaning |
|---|---|---|
| 0 | `success` | No error was reported; warnings do not change the status |
| 1 | `usage` | A command-line error, found before anything is rendered |
| 255 | `error` | At least one error or severe error was reported while the RIB files were read or rendered |
| 130 | `interrupted` | SIGINT stopped the render |
| 143 | `terminated` | SIGTERM stopped the render |

- `-q` hides messages, not the status. `ErrorHandler "abort"` ends with 255 at the first error. An error raised while the renderer starts does not change the status. An unknown option is a message and not an error. A stray character in a RIB is a syntax error, 255.
- A refused frame, an aborted frame and the failure of every display are 255; the `frame_end` event tells them apart. A frame in which at least one display still works reports nothing and keeps its status.
- A RIB that cannot be read (damaged compressed data) is a severe error, 255.
- 130 and 143 are 128 plus the signal number. They win over an error reported earlier when the first signal was received before the last frame completed, which `orender` knows only once it has read the scene input to its end; else 255 if an error was reported, else 0. A signal that comes after that moment does not change the status, because the images are complete.

## Cancellation

1. The handlers for `SIGINT` and `SIGTERM` are installed for a render only, with or without `--events`, when the options have been read and before start-up begins. A run that renders nothing (`--capabilities`, `-h`, `-v`, `-k`) and `sloinfo` keep the default behaviour of a signal. An inherited "ignored" disposition is kept. `SIGHUP` and `SIGINFO` keep their statistics handler.
2. The first signal only records its number. During start-up nothing else happens until start-up ends; then the run stops before the first frame. After start-up the render stops: buckets or photon bundles in progress finish, no new one starts, the parser stops at the next statement, and a frame about to render does not start.
3. The frame in progress is closed: every started display is finished, so a partial image stays on disk. Its data files are not written, and an unfinished deep shadow map is deleted. Files of earlier frames stay.
4. `frame_end` has the status `cancelled`. A frame whose work was already done when the signal came is `complete`.
5. No later frame or scene file starts. `session_end` is written, with 128 plus the signal number unless the signal came after the last frame had completed.
6. A second `SIGINT` or `SIGTERM` ends the process at once with 128 plus its own number. Displays, files and the stream may be incomplete.

Status 130 or 143 means: do not use the images of a frame whose `frame_end` is not `complete`; without the stream, do not use those of the last frame. There is no promise about the time the first signal takes.

| Mode | Behaviour |
|---|---|
| one process | as above |
| `-P:N` | the parent does the above and then ends its subprocesses; a subprocess ignores both signals |
| `-s` | the same; the remote servers are released as when a client goes away |
| `-c` | ignores both signals: its parent ends it |
| `-r` | unchanged: the signal ends the server, with no restart |
| `-k` | unchanged: it renders nothing |

## The capability report

`orender --capabilities` prints text for people, with no fixed format. `orender --capabilities --json` prints one JSON object on one line on standard output. Both exit 0, need no scene, start no renderer, open no display and write no file, and nothing but the report reaches standard output. No signal handler is installed.

| Field | Type | Content |
|---|---|---|
| `type` | `"capabilities"` | |
| `schema` | string | the schema version of orender, `"1.0.0"` |
| `version` | string | the openRender version |
| `build` | object | `jit` (boolean); `llvm`, `oiio`, `openexr`: a version string, or null when the build has none |
| `shaderFormats` | array of string | the formats this build loads, in the order a render tries them when a scene states no preference |
| `hiders` | array | `name`, `aliases` (array of `name`, `deprecated`), `provides` (array of `name`, `version`) |
| `integrators` | array | `name`, `aliases`, `requires`, `optional` (as `provides`) |
| `bxdfs` | array | `name`, `parameters` (array of `name`, `type`, `default`, `connectable`, and `min`, `max` where the table limits them) |
| `displays` | array | `name`, `path`, `version` (string), `versioned` (boolean), `status` |
| `searchPaths` | object | `shader`, `texture`, `display`, `procedural`: arrays of directories |
| `rcFile` | string | the `.orenderrc` a render would read; absent when there is none |
| `interfaces` | object | `display`, `shadeop`, `dlo`, `implicit`, `rendererServices`, `closure`, `bxdf`, `hider`, `integrator`, `light`: version strings |

- `default` is a number, an array of three numbers (a colour) or a string. `type` is `float`, `int`, `color` or `string`.
- `shaderFormats` has the default format first (`rslo`), then the others by the priority they registered with: `["rslo","slo"]` with the JIT and `["rslo"]` without it. `Option` and `Attribute "shaderformat"` change the order for a scene, and the report has no scene.
- `displays`: every `*.dsply` file in the directories of the display path is loaded, read and unloaded, and a file that is not a display is left out. The first file of a name wins, as in a render. `status` is `ok`, `unversioned` (an old driver with no version symbol, taken as 1.0.0, `versioned` false), `unsupported` (a version this build refuses) or `load-failed` (the file has the header of an executable image and the loader refuses it; then there is no `version` and `versioned` is false). What a module prints on standard output while it is loaded goes to standard error. A directory that cannot be read is skipped with one message on standard error and the status is still 0; a directory that does not exist is skipped in silence.
- `bxdfs`: `min` is reported for every `float`, `int` and `color` parameter; `max` only where the table's maximum is not below its minimum; a `string` parameter has neither and its `default` is `""` when the table gives none. `connectable` is true only for a `float` or `color` parameter of a table that declares connectable members.
- Version strings: an interface version is `MAJOR.MINOR.PATCH`; `build.llvm` is `MAJOR.MINOR` of the LLVM the build was made with; `build.openexr` is the version the build was made with; `build.oiio` is the version of OpenImageIO the build links.
- `searchPaths` are the built-in defaults with the environment expanded, each directory with its trailing `/`. A scene or the `.orenderrc` file can change them, and the report never parses `.orenderrc`.

## `sloinfo --json`

`sloinfo --json <file>` prints one JSON object on standard output; several files print one array, in the order given. The exit status is 0 when every file has status `found`, else 1. Without `--json` nothing changes. With no file argument it prints an empty array on standard output and the usage text on standard error, and exits 1. `--json` combines with `--rslo` and `--slo`, in any order, before or after the file names. No signal handler is installed.

| Field | Type | Present |
|---|---|---|
| `type` | `"shader"` | always |
| `schema` | string | always: the schema version of sloinfo, `"1.1.0"` |
| `file` | string | always: as given |
| `status` | string | always: `found`, `notFound`, `noMetadata`, `unsupported` |
| `format` | `"rslo"` or `"slo"` | `found`; else when the reader gives it |
| `typeName`, `name` | string | `found`: the shader's type and name |
| `formatVersion` | string | when the file records it |
| `languageVersion` | string | `found`: the language level of the object, `"1.0"` or `"2.0"` (an object with no marker says `"1.0"`) |
| `usedParameters` | integer | when the format records it |
| `hasJitEntry` | boolean | `found` and `.slo` |
| `parameters` | array | `found`: in the order of the file |

| Parameter field | Type | Present |
|---|---|---|
| `name`, `storage` | string | always |
| `type` | string | always: `float`, `color`, `point`, `vector`, `normal`, `matrix` or `string` |
| `typeName` | string | always: the type as the file spells it |
| `arraySize` | integer | always; 1 for a scalar |
| `output` | boolean | always |
| `space` | string | when the default records one |
| `defaultFloats` | array of number | `.rslo`, numeric types: item after item, flat (3 per colour, point, vector or normal, 16 per matrix) |
| `defaultStrings` | array of string | `.rslo`, strings |
| `defaultText` | string | `.slo`: the stored text |

- A `float` is written so that it reads back to the same `float`. A value that is not finite is the string `"Infinity"`, `"-Infinity"` or `"NaN"`.
- The `type` of the object itself is its kind (`"shader"`); the shader's type is `typeName`.

## Versions of the schema

The schema version is `MAJOR.MINOR.PATCH`: a MAJOR step removes or changes a field or a meaning, a MINOR step adds fields, event types or values of a list of names, and a PATCH step changes no shape. Each program has its own number, in `schema` of each object it writes: the event stream and the capability report of `orender` share one, and `sloinfo` has another. Reading rules are those for consumers above. Version 1.0 reserves `job` on every event and never writes it. Version 1.1 (GitHub #405) makes `languageVersion` a required member of a `sloinfo --json` object whose status is `found`, because every compiled object now states its language level and an older object with no marker is reported as `"1.0"`; only `sloinfo`'s number moves to 1.1.0; the version of `orender` stays 1.0.0 because its output is unchanged.

The schema files use this subset of JSON Schema only: `type` (one name or a list of names), `required`, `properties`, `items`, `enum`, `const` and `oneOf`, with `$schema` and `title` as annotations. A keyword applies together with the others of the same object. The checker of the tests implements exactly this subset and fails on any other keyword, so a rule can never be skipped in silence.
