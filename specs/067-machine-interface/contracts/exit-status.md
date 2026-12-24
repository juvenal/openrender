# Contract: exit statuses and cancellation of `orender`

## The table

`src/orender/exitStatus.h` holds these rows. `--help` prints them; the man page and `MACHINE_INTERFACE.md` are compared with them by a test.

| Status | Name | Meaning |
|---|---|---|
| 0 | `success` | No error was reported. Warnings do not change the status. |
| 1 | `usage` | A command-line error, found before anything is rendered. |
| 255 | `error` | At least one error or severe error was reported while the RIB files were read or rendered. |
| 130 | `interrupted` | `SIGINT` stopped the render (128 + 2). |
| 143 | `terminated` | `SIGTERM` stopped the render (128 + 15). |

The meaning of 0, 1 and 255 is the one the man page has since PR #402, in every case it names: `-q` hides messages, not the status; `ErrorHandler "abort"` ends with 255 at the first error; an error raised while the renderer starts does not change the status; an unknown option is a message and not an error. A stray character in a RIB (`@`, `^`) is a syntax error, 255, since GitHub #373 was fixed on master; before that it was dropped with status 0.

A refused frame, an aborted frame and the failure of every display are 255. The `frame_end` event tells them apart.

**The failure of every display is the fifth exception to FR-001's list (decided 2026-12-23).** On the starting tree a frame whose displays all fail, at start (the driver's `start` returns an error) or while data is sent, reports nothing and the run ends with 0. The renderer now reports one error, on one line that names the frame when the scene numbers its frames (`Frame <n>: every display failed to start, no image is written` or `Frame <n>: every display failed, the image is not complete`) and names none when it does not (`FrameBegin` was not given, the renderer holds -1: `Every display failed to start, no image is written` or `Every display failed, the image is not complete`), so the status is 255: a script that reads the status would otherwise take a frame with no image for a success. A frame in which at least one display still works reports nothing and keeps its status, as before. A display whose driver cannot be found already reports its own error and is not counted again.

Precedence: 130 or 143 when a first signal was received before the last frame completed, whatever was reported earlier (Q15); else 255; else 0. A signal received after the last frame has completed does not change the status, because the images are complete **(D2)**.

**When the last frame has completed (O2, which adjusts D2)**: `orender` knows that a frame was the last one only when it has read the scene input to its end, the last scene file when there are several. That is the moment: a signal before it gives 130 or 143, also when the last `frame_end` already says `complete`; a signal after it gives the normal status.

**M6**: a RIB that cannot be read (damaged compressed data) becomes a severe error, 255. Today it is 2.

## Errors of the new options (status 1, message on stderr, also with `-q`)

- `--events` without a value, with an empty value, or with `fd:` and no number
- `--events` given twice, with the same destination or not (D4)
- `--events` with `-r`, `-c` or `-k` (M3)
- `--capabilities` with a scene, or with `--events`
- `--json` without `--capabilities`

A destination that is well formed but cannot be opened is not in this list: the render runs (events.md). When a stream is already open, each of these errors is also a `diagnostic` with the code of the table in events.md, and `session_end` carries 1.

## `--help`

All insertions are in `printUsage()` of `src/orender/orender.cpp`. The two option lines are new `printf`s after the `-x <level>` printf and before the `-h` printf, `--events` first and `--capabilities` second (phase 3 adds `--capabilities`; phase 7 adds `--events` before it). The table is a new block of `printf`s after the `-h` printf (which ends the options with a blank line) and before the `Environment variables:` printf. No existing line changes.

```text
    --events <dest> Write JSON events to <dest>: - (stderr), fd:<n> or a file
    --capabilities  Print what this build can do; with --json, as JSON
```

## Cancellation

1. Handlers for `SIGINT` and `SIGTERM` are installed for a render only, with or without `--events`, when the options have been read and before start-up begins **(D3)**. A run that renders nothing (`--capabilities`, `-h`, `-v`, `-k`) and `sloinfo` keep the default behaviour of a signal. An inherited "ignored" disposition is kept **(M2)**. `SIGHUP` and `SIGINFO` keep their statistics handler. **Where in `main()` (tasks stage, 2026-12-22)**: the handlers are installed after the `-r` daemon branch (`port != 0`, which exits) and the stdin check, only when the run is neither a `-c` child (`clientport == 0`: that branch comes after `runLocalServers` in the code, so the guard is needed) nor a `-k` run, and before the `localChildren != 0` block that calls `runLocalServers` and before `RiBegin`.
2. The first signal only records its number. During start-up (starting subprocesses, connecting to render servers, reading `.orenderrc`) nothing else happens until start-up ends; then the run stops before the first frame **(D3)**. After start-up the render stops: buckets or photon bundles in progress finish, no new one starts; the parser stops at the next statement; a frame about to render does not start.
3. The frame in progress is closed: every started display is finished, so a partial image stays on disk. Its data files are not written, and an unfinished deep shadow map is deleted **(M1)**. Files of earlier frames stay.
4. `frame_end` has the status `cancelled`. A frame whose work was already done when the signal came is `complete`.
5. No later frame or scene file starts. `session_end` is written. The status is 128 + the signal number, unless the signal came after the last frame had completed (D2, above).
6. A second `SIGINT` or `SIGTERM` ends the process at once with 128 + its own number, at any time after the handlers are installed: the handler calls `_exit` **(D3)**. Displays, files and the stream may be incomplete.

Status 130 or 143 means: do not use the images of a frame whose `frame_end` is not `complete`; without the stream, do not use those of the last frame. There is no promise about the time the first signal takes; a slow bucket, a large statement or a subprocess that is still reading its scene can delay it.

| Mode | Behaviour |
|---|---|
| one process | as above |
| `-P:N` | the parent does the above and then ends its subprocesses; a subprocess ignores both signals |
| `-s` | the same; the remote servers are released as when a client goes away |
| `-c` | ignores both signals: its parent ends it |
| `-r` | unchanged (M3): the signal ends the server, with no restart |
| `-k` | unchanged: it renders nothing (D3) |
