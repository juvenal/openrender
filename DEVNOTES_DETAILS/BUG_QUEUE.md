# Bug Queue

The order in which the open bugs are fixed. This file is the record of that
order: the maintainer sets it, and the bug-fix session updates this file in
its own pull request each time the order changes (an issue added, moved,
finished or set aside). The GitHub Bug Tracker (project 2) shows only whether
an issue is in progress or done, not its place in the queue.

The full list of open defects is on GitHub; [BUGS.md](BUGS.md) keeps the
older notes and the resolved bugs with their fix rationale.

Updated 2026-12-31, master `78a77e9f`.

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
| 1 | [#512](https://github.com/juvenal/openrender/issues/512) | A `texture3d()`/`bake3d()` channel output into an array element fails to compile. | Before 045 implements: found with #503, filed 2026-12-29. |
<<<<<<< HEAD
| 2 | [#541](https://github.com/juvenal/openrender/issues/541) | `gather()` takes its sample count and cone from point 0, which may be inactive in the enclosing branch. | Found with #536; wrong gather counts in any branch, both formats. A runtime fix needs new JIT entries, or a compiler fix. |
| 3 | [#312](https://github.com/juvenal/openrender/issues/312) | `Registry_TestDoubleHider` sometimes counts the wrong number of bucket jobs (Linux and macOS). | An intermittent gate failure, possibly a bucket-dispatch race; placed 2026-12-29. |
| 4 | [#261](https://github.com/juvenal/openrender/issues/261) | Under `.slo` an output parameter does not reach the AOV of the same name. | Before 045's JIT phase: class shaders deliver outputs. |
| 5 | [#330](https://github.com/juvenal/openrender/issues/330) | A `.slo` shader whose parameter default calls `texture3d()` crashes at bind. | Before 045's JIT phase: a JIT crash. |
| 6 | [#325](https://github.com/juvenal/openrender/issues/325) | JIT `smoothstep()` with equal edges answers 0 everywhere (`uberlight` black under `.slo`). | Before 045's JIT phase: format parity. |
| 7 | [#331](https://github.com/juvenal/openrender/issues/331) | `pow()` of a negative base: NaN under the JIT, 0 in the interpreter. | Before 045's JIT phase: format parity. |
| 8 | [#332](https://github.com/juvenal/openrender/issues/332) | JIT `transform()` with a string variable as the space looks up the variable's name. | Before 045's JIT phase: format parity. |
| 9 | [#262](https://github.com/juvenal/openrender/issues/262) | Under `.slo`, `filterstep()` is an unfiltered `step()`. | Before 045's JIT phase: format parity. |
| 10 | [#97](https://github.com/juvenal/openrender/issues/97) | The JIT ignores the optional lists of `texture3d`/`bake3d`, `photonmap` and `filterstep`. | Before 045's JIT phase: format parity. |
| 11 | [#145](https://github.com/juvenal/openrender/issues/145) | JIT `photonmap()` ignores `"estimator"`. | Before 045's JIT phase: format parity. |
| 12 | [#296](https://github.com/juvenal/openrender/issues/296) | A JIT shader reads the uniform `ncomps` per point, past its buffer. | Before 045's JIT phase: memory safety. |
| 13 | [#114](https://github.com/juvenal/openrender/issues/114) | A one-sample JIT/interpreter difference in `teapot-wood-reyes`. | Before 045's JIT phase: format parity. |
| 14 | [#513](https://github.com/juvenal/openrender/issues/513) | Under `.slo`, `spline()` with a whole array of values fails to compile. | Before 045's JIT phase: format parity, found with #503. |
| 15 | [#468](https://github.com/juvenal/openrender/issues/468) | Interpreter: `mneql` answers 1 for equal matrices. | Compiler and binding: 045's members and defaults meet it. |
| 16 | [#139](https://github.com/juvenal/openrender/issues/139) | CSE reuses a uniform DSO call's result across calls with different arguments. | Compiler and binding. |
| 17 | [#303](https://github.com/juvenal/openrender/issues/303) | A malformed parameter list compiles to a `.rslo` the renderer cannot load. | Compiler and binding. |
| 18 | [#175](https://github.com/juvenal/openrender/issues/175) | The `.rslo` loader rejects a matrix default written in a named space. | Compiler and binding. |
| 19 | [#264](https://github.com/juvenal/openrender/issues/264) | A declaration with no storage class is `vertex`; RISpec 3.2 makes it `uniform`. | Compiler and binding. |
| 20 | [#302](https://github.com/juvenal/openrender/issues/302) | A pre-world shader instance shares its key with the default surface. | Compiler and binding. |
| 21 | [#292](https://github.com/juvenal/openrender/issues/292) | Parameter defaults in `"object"` space are converted with the identity. | Compiler and binding. |
| 22 | [#293](https://github.com/juvenal/openrender/issues/293) | RIB-given parameters in a named space are converted at shutter open only. | Compiler and binding. |
| 23 | [#406](https://github.com/juvenal/openrender/issues/406) | An RSL array index outside the array is not detected. | Compiler and binding. |
| 24 | [#99](https://github.com/juvenal/openrender/issues/99) | `visibility()` and float `trace()` reject optional parameter lists. | Compiler and binding. |
| 25 | [#329](https://github.com/juvenal/openrender/issues/329) | `RiEnd` inside an open world block leaks the frame. | A leak on an error path; a Debug build aborts in `CStats::check()`. |
| 26 | [#460](https://github.com/juvenal/openrender/issues/460) | `orender -s` is killed by SIGPIPE when the server hangs up at once. | A crash with no message. |
| 27 | [#486](https://github.com/juvenal/openrender/issues/486) | A start-up cancelled during `connect()` reports `Interrupted system call` and `Failed to connect`. | Low priority: the status is right (130, no frame); only the message is misleading. |
| 28 | [#534](https://github.com/juvenal/openrender/issues/534) | A `-P:N` server sends an unset word after `NET_NACK`. | Held until spec 064 merges: it moves 064's recorded `net-reyes.bin`; the 045 session sees the diff first. |
| 29 | [#540](https://github.com/juvenal/openrender/issues/540) | `dispatchReyes` reads `jobAssignment` one row past its end after the last bucket. | Low priority: the value is discarded, no image changes; found with #312. |
=======
| 2 | [#536](https://github.com/juvenal/openrender/issues/536) | A `gather()` nested in another `gather()`'s hit block crashes under `.rslo` and gives wrong values under `.slo`. | Before 045's JIT phase: a crash and format parity, found with #511, filed 2026-12-31. |
| 3 | [#261](https://github.com/juvenal/openrender/issues/261) | Under `.slo` an output parameter does not reach the AOV of the same name. | Before 045's JIT phase: class shaders deliver outputs. |
| 4 | [#330](https://github.com/juvenal/openrender/issues/330) | A `.slo` shader whose parameter default calls `texture3d()` crashes at bind. | Before 045's JIT phase: a JIT crash. |
| 5 | [#325](https://github.com/juvenal/openrender/issues/325) | JIT `smoothstep()` with equal edges answers 0 everywhere (`uberlight` black under `.slo`). | Before 045's JIT phase: format parity. |
| 6 | [#331](https://github.com/juvenal/openrender/issues/331) | `pow()` of a negative base: NaN under the JIT, 0 in the interpreter. | Before 045's JIT phase: format parity. |
| 7 | [#332](https://github.com/juvenal/openrender/issues/332) | JIT `transform()` with a string variable as the space looks up the variable's name. | Before 045's JIT phase: format parity. |
| 8 | [#262](https://github.com/juvenal/openrender/issues/262) | Under `.slo`, `filterstep()` is an unfiltered `step()`. | Before 045's JIT phase: format parity. |
| 9 | [#97](https://github.com/juvenal/openrender/issues/97) | The JIT ignores the optional lists of `texture3d`/`bake3d`, `photonmap` and `filterstep`. | Before 045's JIT phase: format parity. |
| 10 | [#145](https://github.com/juvenal/openrender/issues/145) | JIT `photonmap()` ignores `"estimator"`. | Before 045's JIT phase: format parity. |
| 11 | [#296](https://github.com/juvenal/openrender/issues/296) | A JIT shader reads the uniform `ncomps` per point, past its buffer. | Before 045's JIT phase: memory safety. |
| 12 | [#114](https://github.com/juvenal/openrender/issues/114) | A one-sample JIT/interpreter difference in `teapot-wood-reyes`. | Before 045's JIT phase: format parity. |
| 13 | [#513](https://github.com/juvenal/openrender/issues/513) | Under `.slo`, `spline()` with a whole array of values fails to compile. | Before 045's JIT phase: format parity, found with #503. |
| 14 | [#468](https://github.com/juvenal/openrender/issues/468) | Interpreter: `mneql` answers 1 for equal matrices. | Compiler and binding: 045's members and defaults meet it. |
| 15 | [#139](https://github.com/juvenal/openrender/issues/139) | CSE reuses a uniform DSO call's result across calls with different arguments. | Compiler and binding. |
| 16 | [#303](https://github.com/juvenal/openrender/issues/303) | A malformed parameter list compiles to a `.rslo` the renderer cannot load. | Compiler and binding. |
| 17 | [#175](https://github.com/juvenal/openrender/issues/175) | The `.rslo` loader rejects a matrix default written in a named space. | Compiler and binding. |
| 18 | [#264](https://github.com/juvenal/openrender/issues/264) | A declaration with no storage class is `vertex`; RISpec 3.2 makes it `uniform`. | Compiler and binding. |
| 19 | [#302](https://github.com/juvenal/openrender/issues/302) | A pre-world shader instance shares its key with the default surface. | Compiler and binding. |
| 20 | [#292](https://github.com/juvenal/openrender/issues/292) | Parameter defaults in `"object"` space are converted with the identity. | Compiler and binding. |
| 21 | [#293](https://github.com/juvenal/openrender/issues/293) | RIB-given parameters in a named space are converted at shutter open only. | Compiler and binding. |
| 22 | [#406](https://github.com/juvenal/openrender/issues/406) | An RSL array index outside the array is not detected. | Compiler and binding. |
| 23 | [#99](https://github.com/juvenal/openrender/issues/99) | `visibility()` and float `trace()` reject optional parameter lists. | Compiler and binding. |
| 24 | [#329](https://github.com/juvenal/openrender/issues/329) | `RiEnd` inside an open world block leaks the frame. | A leak on an error path; a Debug build aborts in `CStats::check()`. |
| 25 | [#460](https://github.com/juvenal/openrender/issues/460) | `orender -s` is killed by SIGPIPE when the server hangs up at once. | A crash with no message. |
| 26 | [#486](https://github.com/juvenal/openrender/issues/486) | A start-up cancelled during `connect()` reports `Interrupted system call` and `Failed to connect`. | Low priority: the status is right (130, no frame); only the message is misleading. |
| 27 | [#534](https://github.com/juvenal/openrender/issues/534) | A `-P:N` server sends an unset word after `NET_NACK`. | Held until spec 064 merges: it moves 064's recorded `net-reyes.bin`; the 045 session sees the diff first. |
>>>>>>> origin/master

The queue the maintainer approved on 2026-12-07, with #362, #364 and #368
to #370 added on 2026-12-17, gives #294, #157, #167, #279 and #107 (all five are fixed). #367, #146, #330
and #329 were added on 2026-12-17, with #365, which is fixed. #418 (the flaky
`ShadeopAbi_Jit_PerThread8`, a test that can cancel a nightly) was taken out of
turn on 2026-12-21 and is fixed. #155 was placed first on 2026-12-20 (orthographic depth of field turned on) and is fixed. #167 was taken next on 2026-12-22 and is fixed. #433 was placed first on 2026-12-22: it blocks spec 045. #437 and #438, found while working on #433, were placed ahead of it the same day, in that order. #442 (found by spec 067) was placed after #433 the same day. #459, #405, #461 and #460 were added on 2026-12-24, in that order; #405 and #461 are the RSL issues fixed before spec 045 starts. On 2026-12-28 the maintainer set the order above so that the bugs spec 045 (RSL 2.0 layer 2) builds on land first: before 045 implements, then before its JIT phase, then the compiler and binding defects it meets; #490 and #489 were added and fixed that day, and at least two bugs are worked in parallel. On 2026-12-29 #289 item 1 was placed after #408, before spec 064 implements. Every change was the maintainer's.

Not yet placed; the maintainer decides where they go:

- [#409](https://github.com/juvenal/openrender/issues/409): a shader parameter of unspecified array length does not parse (held for spec 044, which has merged).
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
- [#167](https://github.com/juvenal/openrender/issues/167), merged as `6fc8df6a` (PR #435).
- [#437](https://github.com/juvenal/openrender/issues/437), merged as `a5bb6463` (PR #440).
- [#438](https://github.com/juvenal/openrender/issues/438), merged as `3e2933e4` (PR #443).
- [#433](https://github.com/juvenal/openrender/issues/433), merged as `42aec4ca` (PR #446).
- [#442](https://github.com/juvenal/openrender/issues/442), merged as `110d0f35` (PR #454).
- [#279](https://github.com/juvenal/openrender/issues/279), merged as `97e633a8` (PR #457).
- [#107](https://github.com/juvenal/openrender/issues/107), merged as `5c30db09` (PR #467).
- [#367](https://github.com/juvenal/openrender/issues/367), fixed by the change that removes it from this queue.
- [#461](https://github.com/juvenal/openrender/issues/461), fixed by the change that removes it from this queue.
- [#146](https://github.com/juvenal/openrender/issues/146), fixed by the change that removes it from this queue.
- [#485](https://github.com/juvenal/openrender/issues/485), fixed by the change that removes it from this queue.
- [#490](https://github.com/juvenal/openrender/issues/490), fixed by the change that removes it from this queue.
- [#489](https://github.com/juvenal/openrender/issues/489), fixed by the change that removes it from this queue.
- [#444](https://github.com/juvenal/openrender/issues/444), fixed by the change that removes it from this queue.
- [#405](https://github.com/juvenal/openrender/issues/405) and [#408](https://github.com/juvenal/openrender/issues/408), fixed by the change that removes them from this queue.
- [#289](https://github.com/juvenal/openrender/issues/289) item 1, by the change that removes the three files from libRIBVector and its row from this queue; item 2 stays open.
- [#326](https://github.com/juvenal/openrender/issues/326), fixed by the change that removes it from this queue.
- [#439](https://github.com/juvenal/openrender/issues/439), fixed by the change that removes it from this queue.
- [#407](https://github.com/juvenal/openrender/issues/407), fixed by the change that removes it from this queue.
- [#121](https://github.com/juvenal/openrender/issues/121), fixed by the change that removes it from this queue.
- [#499](https://github.com/juvenal/openrender/issues/499), fixed by the change that removes it from this queue.
- [#503](https://github.com/juvenal/openrender/issues/503), fixed by the change that removes it from this queue.
- [#504](https://github.com/juvenal/openrender/issues/504), fixed by the change that removes it from this queue.
- [#505](https://github.com/juvenal/openrender/issues/505), fixed by the change that removes it from this queue.
- [#511](https://github.com/juvenal/openrender/issues/511), fixed by the change that removes it from this queue.
<<<<<<< HEAD
- [#536](https://github.com/juvenal/openrender/issues/536), fixed by the change that removes it from this queue.
=======
- [#312](https://github.com/juvenal/openrender/issues/312), fixed by the change that removes it from this queue.
>>>>>>> origin/master
