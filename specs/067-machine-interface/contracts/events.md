# Contract: the event stream (schema 1.0.0)

`orender --events <dest>` writes JSON Lines: one JSON object per line, UTF-8 (RFC 8259), each line ended by one newline. The machine-readable form of this document is [schema/events.schema.json](schema/events.schema.json); implement copies both to `DEVNOTES_DETAILS/`.

## Destination

| `<dest>` | Meaning |
|---|---|
| `-` | stderr. Always this, never "read the scene from standard input" |
| `fd:N` | the open file descriptor `N`. `fd:1` is accepted; other text can reach stdout |
| anything else | a file path, created or truncated |

- A missing value, an empty string and `fd:` without a number are command-line errors (status 1).
- A destination that cannot be opened or written is reported once on stderr. The render and its status do not change.
- `--events` with `-r`, `-c` or `-k` is a command-line error (status 1) **(M3)**.
- A program should use `fd:N` or a path. On `-`, text of the renderer or of a helper process shares the stream: an event is never cut by other text of `orender`, but text with no newline can stand before it.
- The reader must keep reading. A full pipe makes the render wait.

## Rules for consumers

- Ignore fields and event types you do not know. A MINOR version adds them; a MAJOR version removes or changes one; a PATCH version changes no shape.
- A MINOR version can add a value to a list of names (a status, a severity, an exit status). Treat a value you do not know as "unknown", not as an error. The schema files list the values of their own version, so validate a stream with the schema of its version.
- `job` is a reserved optional string on every event (spec 070). Version 1.0 never writes it.
- A field with no value is absent, except where this document says null.
- Numbers are finite. Text that is not valid UTF-8 has each bad byte written as `\u00xx`.

## Order

```text
session
  { diagnostic | frame }*
session_end
frame := frame_begin { progress | diagnostic }* [ stats ] frame_end
```

- The stream starts when the command line's `--events` is read. An argument error found before that is text only. `session` is first and is sent before the renderer starts. `session_end` is last and is sent once, also when a severe error ends the process.
- A frame that was begun always has a `frame_end`, with two exceptions: the process ended by a severe error, or the scene ended inside an open world block (GitHub #329). `session_end` then closes it.
- Nothing follows a second `SIGINT` or `SIGTERM`, a crash or `SIGKILL`: a stream without `session_end` was cut.
- A "frame" is one world block. `index` counts them from 1 in this process. `frame` is the number of `FrameBegin`, or null when there is none. Two world blocks in one `FrameBegin` have the same `frame` and different `index`.
- A frame that the `-f` range leaves out has no events.

## Events

### `session`

| Field | Type | Meaning |
|---|---|---|
| `type` | `"session"` | |
| `schema` | string | `"1.0.0"` |
| `version` | string | the version `orender -v` prints |
| `build` | object | the same object as `build` in [capabilities.md](capabilities.md) |
| `threads` | integer | render threads asked for by `-t:N`, else the number of CPUs. The scene can change it: see `frame_begin` |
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

- `done` increases from one event to the next of the same frame. At most 10 events per second per process; the event with `done` equal to `total` is always sent.
- A frame that did not finish may end below 1. A frame that commits no bucket (a photon pass, no active display) has none.

### `diagnostic`

| Field | Type | Meaning |
|---|---|---|
| `code`, `codeName` | integer, string | the `RIE_*` number and name of `ri.h`. 11 is `RIE_INCAPABLE` |
| `severity`, `severityName` | integer, string | 0 `RIE_INFO`, 1 `RIE_WARNING`, 2 `RIE_ERROR`, 3 `RIE_SEVERE` |
| `message` | string | exactly the text the error handler receives, with its prefix and its newline |
| `file`, `line` | string, integer | the RIB file and the line where the current statement starts. Absent when no RIB is being read |
| `index`, `frame` | | present while a frame is open |

- One event per report that reaches the error handler, whatever the handler is and with or without `-q`.
- While a frame renders, `line` is the line of its `WorldEnd`. After a nested archive ends it can be that archive's last statement until the next statement begins. It equals the prefix of the text.
- Before the renderer starts, the code is the one the same report would have later, and there is no prefix. Argument errors are sent too: `RIE_BADTOKEN` (a missing or bad value, an unknown option), `RIE_CONSISTENCY` (options that exclude each other), `RIE_NOFILE`, `RIE_SYSTEM`. An unknown option is a warning: it does not change the status.
- Not sent: `RIE_LOG` messages, which go to the log file and never to the handler, and the text forms of progress and statistics.
- An error raised while the renderer starts, such as a failed connection to a render server, is a `diagnostic` with severity 2 while the exit status can still be 0.

### `stats`

| Field | Type | Meaning |
|---|---|---|
| `index`, `frame` | | see Order |
| `values` | object | the quantities of the end-of-frame report of `-t`, as numbers |

- Every quantity is sent, whatever the statistics level. Values are the raw ones; the text rounds them.
- A quantity that the text computes by dividing is sent as its parts, and the ratio is absent when the divisor is 0.
- The counters belong to the session, not to the frame, unless the table in `MACHINE_INTERFACE.md` says "frame". They grow from one frame to the next, as in the text. The names are in [../data-model.md](../data-model.md).
- A refused or aborted frame has `stats` too, because the text report prints for it.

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
{"type":"session","schema":"1.0.0","version":"1.0.0-dev.3","build":{"jit":true,"llvm":"21.1","oiio":null,"openexr":"3.4.1"},"threads":8,"pid":4711}
{"type":"frame_begin","index":1,"frame":1,"width":640,"height":480,"threads":8,"hider":"reyes","integrator":"classic","displays":[{"name":"a.tif","type":"file","mode":"rgba","started":true}]}
{"type":"progress","index":1,"frame":1,"done":120,"total":1200,"fraction":0.1}
{"type":"diagnostic","index":1,"frame":1,"code":45,"codeName":"RIE_NOSHADER","severity":2,"severityName":"RIE_ERROR","message":"a.rib (12): Failed to find shader \"foo\"\n","file":"a.rib","line":12}
{"type":"progress","index":1,"frame":1,"done":1200,"total":1200,"fraction":1}
{"type":"stats","index":1,"frame":1,"values":{"frameCpuTime":3.2,"numTracedRays":0}}
{"type":"frame_end","index":1,"frame":1,"status":"complete","wallTime":1.9,"cpuTime":3.2,"outputs":[{"name":"a.tif","type":"file","path":"a.tif"}]}
{"type":"session_end","exit":255,"exitName":"error"}
```

## Schema files

The schema files use this subset of JSON Schema only: `type` (one name or a list of names), `required`, `properties`, `items`, `enum`, `const` and `oneOf`, with `$schema` and `title` as annotations. The project's checker implements exactly this subset and fails on any other keyword, so a rule can never be skipped in silence.
