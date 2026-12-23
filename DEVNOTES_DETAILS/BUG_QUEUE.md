# Bug Queue

The order in which the open bugs are fixed. This file is the record of that
order: the maintainer sets it, and the bug-fix session updates this file in
its own pull request each time the order changes (an issue added, moved,
finished or set aside). The GitHub Bug Tracker (project 2) shows only whether
an issue is in progress or done, not its place in the queue.

The full list of open defects is on GitHub; [BUGS.md](BUGS.md) keeps the
older notes and the resolved bugs with their fix rationale.

Updated 2026-12-22, master `fe71e4ca`.

## How the order is set

- Wrong output and crashes come before cost and cleanup.
- An issue that blocks other work moves up: a spec on the roadmap, or the
  Blender add-on.
- A fix that changes images, or a test expectation the maintainer approved,
  comes after the fixes that do not. It waits for approval of each moved
  reference.
- An issue that a spec will change waits for that spec to merge.

## The next issues

| # | Issue | What is wrong | Why it is here |
|---|---|---|---|
| 1 | [#437](https://github.com/juvenal/openrender/issues/437) | `continue` followed by more code in a loop body runs that code (`.rslo`) or fails IR verification (`.slo`). | Wrong output; #433's `continue N` needs it. Blocks spec 045. **Next.** |
| 2 | [#438](https://github.com/juvenal/openrender/issues/438) | `break` in a uniform `if` runs the rest of the iteration before the loop exits. | Wrong output in both formats; #433's `break N` builds on it. Blocks spec 045. |
| 3 | [#433](https://github.com/juvenal/openrender/issues/433) | `oshader`: `break N` and `continue N` with N > 1 never find their target. | Blocks spec 045. It builds on #437 and #438. |
| 4 | [#442](https://github.com/juvenal/openrender/issues/442) | `sloinfo --rslo` on a file that is not a `.rslo` prints a parse error on stdout, reports the shader as found and exits 0. | Wrong exit status of a tool; found by spec 067, which leaves it alone. |
| 5 | [#279](https://github.com/juvenal/openrender/issues/279) | Cell shading traces from hidden and back-facing grid vertices, down to the ray-depth limit. | Cost (wasted rays), not wrong output. Late on purpose: the fix changes images. |
| 6 | [#107](https://github.com/juvenal/openrender/issues/107) | The `time` variable is `shutterOpen + fraction / shutterTime` instead of `* shutterTime`. | Wrong for a shutter that is not one unit long. Late with #279: the fix changes images. |
| 7 | [#367](https://github.com/juvenal/openrender/issues/367) | The zbuffer hider writes alpha 1 for matte pixels; RISpec 3.2 section 4.2.9 makes them transparent. | Wrong output in the same code as #364. The fix changes the approved expectation of `ZbufferPoints_matte-points-zbuffer`. |
| 8 | [#146](https://github.com/juvenal/openrender/issues/146) | `ambient()` in an imager shader segfaults: the GI builtins read a null shaded object. | A crash a scene can reach. `gather()` and `photonmap()` have the same unguarded read. |
| 9 | [#330](https://github.com/juvenal/openrender/issues/330) | A `.slo` shader whose parameter default calls `texture3d()` crashes at bind. | A crash under the JIT; the `.rslo` binds. |
| 10 | [#329](https://github.com/juvenal/openrender/issues/329) | `RiEnd` inside an open world block leaks the frame. | A leak on an error path; a Debug build aborts in `CStats::check()`. |

The queue the maintainer approved on 2026-12-07, with #362, #364 and #368
to #370 added on 2026-12-17, gives #294, #157, #167, #279 and #107 (its first three are fixed). #367, #146, #330
and #329 were added on 2026-12-17, with #365, which is fixed. #418 (the flaky
`ShadeopAbi_Jit_PerThread8`, a test that can cancel a nightly) was taken out of
turn on 2026-12-21 and is fixed. #155 was placed first on 2026-12-20 (orthographic depth of field turned on) and is fixed. #167 was taken next on 2026-12-22 and is fixed. #433 was placed first on 2026-12-22: it blocks spec 045. #437 and #438, found while working on #433, were placed ahead of it the same day, in that order. #442 (found by spec 067) was placed after #433 the same day. Every change was the maintainer's.

Held until spec 044 ([#83](https://github.com/juvenal/openrender/issues/83)) merges: they overlap 044's front-end edits, so
they are ordered after it merges:

- [#405](https://github.com/juvenal/openrender/issues/405)
- [#406](https://github.com/juvenal/openrender/issues/406)
- [#407](https://github.com/juvenal/openrender/issues/407)
- [#408](https://github.com/juvenal/openrender/issues/408)
- [#409](https://github.com/juvenal/openrender/issues/409)

#279 and #367 overlap spec 063 (the hider frame value): order them against it.

Not yet placed; the maintainer decides where they go:

- [#378](https://github.com/juvenal/openrender/issues/378): `ReadArchive` in
  the RIB lexer copies the file name into a 256-byte buffer with no length
  check (memory safety).
- [#380](https://github.com/juvenal/openrender/issues/380): the RIB writer reads past its 1000-byte scratch buffer for a
  long statement (memory safety).
- [#384](https://github.com/juvenal/openrender/issues/384): the cell-set nurbs-trimmed scenes put their trim hole outside
  the camera view.
- [#387](https://github.com/juvenal/openrender/issues/387): the Python and Lua
  bindings write RIB strings without escaping them (a follow-up to #370).
- [#392](https://github.com/juvenal/openrender/issues/392): reyes renders a
  bound area light about 2.4% darker than raytrace under camera motion.

## Done since the last update

- [#364](https://github.com/juvenal/openrender/issues/364), merged as `c9954338`.
- [#368](https://github.com/juvenal/openrender/issues/368), merged as `3c2a7151`.
- [#369](https://github.com/juvenal/openrender/issues/369), merged as `ee2d74fc`, which raised the version marker to `1.0.0-dev.2`.
- [#370](https://github.com/juvenal/openrender/issues/370), merged as `4bba1256`.
- [#381](https://github.com/juvenal/openrender/issues/381), merged as `ed25fc0d`.
- [#383](https://github.com/juvenal/openrender/issues/383), merged as `b07e567b`.
- [#166](https://github.com/juvenal/openrender/issues/166), merged as `31fc261e`; the default `PixelFilter` is now `gaussian 2 2`.
- [#294](https://github.com/juvenal/openrender/issues/294), merged as `2d5eb09d`.
- [#157](https://github.com/juvenal/openrender/issues/157), merged as `c1ddf059` (PR #404).
- [#365](https://github.com/juvenal/openrender/issues/365), fixed by the change that removes it from this queue.
- [#373](https://github.com/juvenal/openrender/issues/373), merged as `0d60c15d` (PR #416), which raised the version marker to `1.0.0-dev.4`.
- [#403](https://github.com/juvenal/openrender/issues/403), merged as `ad02c752` (PR #424).
- [#155](https://github.com/juvenal/openrender/issues/155), merged as `fe71e4ca` (PR #429).
- [#167](https://github.com/juvenal/openrender/issues/167), fixed by the change that removes it from this queue.
