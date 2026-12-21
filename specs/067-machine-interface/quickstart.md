# Quickstart: validating the machine interface

Formats: [contracts/](contracts/). Run everything from the worktree; builds and tests go through `cpujob`.

```bash
~/.claude/bin/cpujob 067-build cmake --build build --config Release -j4
~/.claude/bin/cpujob 067-test  ctest --test-dir build -L machine_interface -j4 --output-on-failure
~/.claude/bin/cpujob 067-arch  ctest --test-dir build -L architecture -j4 --output-on-failure
```

Set the environment of a render from a build tree, with a scene of at least two frames as `scene.rib`:

```bash
export SHADERS="$PWD/build/shaders" ORENDERHOME="$PWD/openrender" DISPLAYS="<directory of the built .dsply files>"
ORENDER=build/src/orender/orender
```

| # | Do | Expect |
|---|---|---|
| 1 | `$ORENDER --events fd:3 scene.rib 3>events.jsonl` | `session` first, `session_end` last, one `frame_begin` and one `frame_end` per frame, the last `progress` of each frame has `fraction` 1 (each frame completes here) |
| 2 | the same scene without the option; compare the images | identical files, identical text |
| 3 | `$ORENDER --events fd:3 scene.rib 3>&1 >/dev/null \| head -1` | one line, and the render still finishes and writes its images; one message on stderr |
| 4 | a scene with an unknown request | a `diagnostic` with `RIE_SYNTAX`, the same text on stderr, `"exit":255`, and `echo $?` gives 255 |
| 5 | Ctrl-C during a long frame | the open images are closed, `frame_end` is `cancelled`, `$?` is 130 |
| 6 | Ctrl-C twice | the process ends at once, 130 |
| 7 | `kill -TERM <pid>` with `-P:2` | 143, and no `orender` process is left |
| 8 | `$ORENDER --capabilities` and `--capabilities --json` | hiders, integrators, Bxdfs, drivers, paths; status 0; no new file |
| 9 | `build/src/sloinfo/sloinfo --json build/shaders/matte.rslo` | one object with the parameters and their defaults |
| 10 | `$ORENDER --events fd: scene.rib; echo $?` | a message and 1 |
| 11 | `$ORENDER --events fd:3 --events - scene.rib 3>events.jsonl; echo $?` | a message and 1; the file has `session`, one `diagnostic` with `RIE_CONSISTENCY` and `session_end` |
| 12 | `$ORENDER -v` | the raised version marker, the one change of `-v` |

At the end of converge, once on each platform: the tests of `tests/ci/nightly-only.txt`, the determinism sweep at `-j2` and the byte oracle, all equal to the starting tree (spec.md, Overview, says which tree that is), apart from what FR-001 names.
