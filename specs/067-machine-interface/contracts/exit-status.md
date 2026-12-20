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

The meaning of 0, 1 and 255 is the one PR #402 documents, in every case it names: `-q` hides messages, not the status; `ErrorHandler "abort"` ends with 255 at the first error; an error raised while the renderer starts does not change the status; an unknown option is a message and not an error.

A refused frame, an aborted frame and the failure of every display are 255. The `frame_end` event tells them apart.

Precedence: 130 or 143 when a first signal was received before the status was decided, whatever was reported earlier; else 255; else 0.

**M6**: a RIB that cannot be read (damaged compressed data) becomes a severe error, 255. Today it is 2.

## Errors of the new options (status 1, message on stderr, also with `-q`)

- `--events` without a value, with an empty value, or with `fd:` and no number
- `--events` with `-r`, `-c` or `-k` (M3)
- `--capabilities` with a scene, or with `--events`
- `--json` without `--capabilities`

A destination that is well formed but cannot be opened is not in this list: the render runs (events.md).

## `--help`

Two option lines are added after `-x`, before `-h`, and the table after the options. No existing line changes.

```text
    --events <dest> Write JSON events to <dest>: - (stderr), fd:<n> or a file
    --capabilities  Print what this build can do; with --json, as JSON
```

## Cancellation

1. Handlers for `SIGINT` and `SIGTERM` are installed before the scene is read, with or without `--events`. An inherited "ignored" disposition is kept **(M2)**. `SIGHUP` and `SIGINFO` keep their statistics handler.
2. The first signal only records its number. The render then stops: buckets or photon bundles in progress finish, no new one starts; the parser stops at the next statement; a frame about to render does not start.
3. The frame in progress is closed: every started display is finished, so a partial image stays on disk. Its data files are not written, and an unfinished deep shadow map is deleted **(M1)**. Files of earlier frames stay.
4. `frame_end` has the status `cancelled`. A frame whose work was already done when the signal came is `complete`.
5. No later frame or scene file starts. `session_end` is written. The status is 128 + the signal number.
6. A second `SIGINT` or `SIGTERM` ends the process at once with 128 + its own number. Displays, files and the stream may be incomplete.

Status 130 or 143 means: do not use the images of the last frame. There is no promise about the time the first signal takes; a slow bucket, a large statement or a subprocess that is still reading its scene can delay it.

| Mode | Behaviour |
|---|---|
| one process | as above |
| `-P:N` | the parent does the above and then ends its subprocesses; a subprocess ignores both signals |
| `-s` | the same; the remote servers are released as when a client goes away |
| `-c` | ignores both signals: its parent ends it |
| `-r` | unchanged (M3): the signal ends the server, with no restart |
