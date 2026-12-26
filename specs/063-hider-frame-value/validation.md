# Validation record: Hider Frame Value (spec 063)

Spec 063, branch `063-hider-frame-value`. **Starting tree: `f35d5193`** (master, 2026-12-20). Phase 1 started 2026-12-20. Every command
below was run on 2026-12-20 on macOS unless it says otherwise. The paths are relative to the worktree.

The branch's history was rewritten on 2026-12-22 to remove the Linux validation host's name, address and home path (the maintainer's decision). The commit hashes below are the rewritten ones; the CI runs named here ran on the earlier commits, whose source trees are the same.

## Phase 1, part one (the tasks that need no build: T001, T003, T004, T011, T013, T017)

### T001: the baseline identity

- `git rev-parse HEAD`: `65f6f340899dbba4cf7958e86f159cec17b1fdf8` (the starting tree plus the spec's documents).
- `git merge-base HEAD f35d5193...`: `f35d51933314402da8b2e4219b17f68083a19c31`: the starting tree is the branch point.
- `git diff --name-only f35d5193 -- src tests CMake shaders CMakeLists.txt`: **empty** (no file under `src`, `tests`, `CMake`, `shaders` or the root
  `CMakeLists.txt` differs from the starting tree). `git diff --stat` of the work tree: clean.
- `git log --oneline HEAD..origin/master`: **0 commits** (`-- src tests`: 0 as well). `origin/master` is `f35d5193`. The local `master` ref is stale
  (`aefb3efe`, an ancestor of `HEAD`): `HEAD..master` is empty only for that reason and says nothing about master; use `origin/master`. Nothing was merged.
- `oracle/start-index.txt`: `git hash-object` of 65 files (every `src/ri/hiders/*.{cpp,h}`, `hiderAbi.hpp`, `src/precomp/precomp.cpp`,
  `src/ri/render/{renderer.cpp,rendererFrame.cpp,rendererFrame.h}`, `tests/architecture/{allowlist.txt,metrics-baseline.txt}`,
  `tests/precomp/reference/stochasticPrimitives.raw.h`, `tests/direct/fixtures/stochasticPrimitives.sha256`).
- **`build-base` is configured and built once from this source (T002) and is never rebuilt, never reconfigured and never touched again.** It
  holds the baselines and is the starting tree's binary for the timing gate. (T002 itself is the coordinator's job in the background.)

### T011: B-6 and B-9, read only (`gh`, nothing run locally)

- **B-6**: the `Master gate` run of `f35d5193`: <https://github.com/juvenal/openrender/actions/runs/50585336896> (event `push`, "Merge pull request #401 from
  juvenal/ci/retire-release-workflow", created 2026-12-20 05:19 UTC), conclusion **success**. Jobs: `suite / macos` success (05:20 to 05:29), `suite / linux`
  success (05:20 to 05:31), `suite / changes` success, `suite / site` skipped, `suite / result` success, `master-gate` success. The failing set of the
  gate's tests on the starting tree is **empty on both platforms**.
- **B-9**: the `Nightly` workflow (`.github/workflows/nightly.yml`, cron `17 3 * * *`, workflow id 460989885) has **no run at all**
  (`gh api repos/juvenal/openrender/actions/workflows/460989885/runs`: `total_count` 0; `gh run list --workflow Nightly`: `[]`). So there is no nightly
  failing set for the starting tree: **a failure at converge in a test of `tests/ci/nightly-only.txt` is repeated on a build of the starting tree
  (`build-base`)**, as `contracts/tests.md` B-9 says.

### T003: `tools/oracle.py`

Copied from `specs/042-direct-integrator/tools/oracle.py` and changed as the task says, plus the changes the copy needed (listed in the report):
`SPEC` and the docstring name spec 063; `--build DIR` (default `build`) replaces the module constant and also feeds `env_for_render()`; the cases
`t1` (`-t:1`, the whole set), `t4` (`-t:4`, `tools/scenes-t4.txt`) and `p2` (`-P:2`, `tools/scenes-p2.txt`, no `-t`: `orender` turns threads off for a
network render, `orender.cpp:774`); the 042 cases B and C are gone; one record file `oracle/<label>-<platform>.json` holds the three cases (`cases.{t1,t4,p2}`)
and `<label>-<platform>.txt` is its summary; `--twice`, `--pair`, `--dry-run`, `--filter photon|reyes|zbuffer`; exclusions with case and platform tags;
`SCENE_GLOBS` gained the five entries of the task (the `photon_refraction` one matches nothing: see the report) and `tests/direct/{scenes,matrix,parity,sweep}`;
`SHADERS` gained `build/tests/*/shaders` (after the shipped directories), among them `tests/direct/shaders` and `tests/closures/shaders` that the direct
scenes bind. `--jobs` defaults to 2 for `t1` and 1 for `t4` and `p2` (never above 2).

Run now (text only, no render):

- `python3 -I specs/063-hider-frame-value/tools/oracle.py --help`: prints the usage.
- `python3 -I ... --list-traces-rays`: `284 reyes/zbuffer scenes trace rays`, written to `oracle/traces-rays.txt` (so `--filter traces-rays` works).
- `python3 -I ... --build build-base --case t1 --dry-run`: 1290 scenes (`photon` 28, `raytrace` 443, `reyes` 613, `zbuffer` 206 by first hider); `--case t4`: 82 scenes;
  `--case p2`: 5 scenes; `--filter photon`: 29 (28 by first hider plus the two-frame scene whose first frame is a reyes frame).
- **The tool's own self-test against a stand-in `orender`** (a shell script in the scratchpad that writes the first `Display` file with the checksum of the RIB text
  and the flags; the real self-test T006 needs the renderer): record of three scenes (3 files); `--check` unchanged: 0 differing, exit 0; `--check --override
  tsm-mixed.rib=<one number changed>`: `DIFF specs/063-hider-frame-value/tools/scenes/tsm-mixed.rib [case t1]  tsm-mixed.tsm: differs`, exit 1; `--check` of a case the record
  does not hold: exit 2; `--record --case p2 --twice` into the same file with one scene failing: the file then holds `{p2: 1, t1: 3}` scenes and the failing scene is
  written to `oracle/selftest-p2-macos-leftout.txt` with its reason (`status exit 3`); `--pair` prints one verdict per file name (`only in A`/`identical`/`DIFFERS`);
  `--diff selftest selftest`: 0 moved. The `oracle/selftest-*` files were deleted. The self-test found one defect of the 042 copy, fixed here: `--scenes` resolved a relative
  path against the **working directory** (`os.path.abspath`), so run from another checkout it would have rendered that checkout's scene; a scene path is now relative to the root of the
  worktree the tool lives in, and a path that does not exist stops the tool.

### T004: `tools/gen_scenes.py` and what it wrote

`python3 -I specs/063-hider-frame-value/tools/gen_scenes.py` (stdlib only, no git, no render) wrote:

- `tools/scenes/tsm-mixed.rib` (reyes, `"tsm"` display, 16 x 16 buckets, an opaque, a translucent and a moving sphere, no thread count set);
- `tools/scenes/lights-two-frames.rib` and `lights-two-frames-alone.rib`, `light-from-procedural.rib` (with `archives/light-b.rib`) and `light-from-procedural-direct.rib` (B-3);
- `tools/scenes/photon-refraction-{entry-glass,exit-water,focus-dielectric,dispersion}.rib`: the `tests/photon_refraction/scenes/*.rib.in` templates filled in with the values of
  `test_photon_refraction.cpp` (including the paraxial `imagePlane()` and the 20 degree tilted face);
- `tools/timing/timing-photon.rib` (600000 photons, provisional; `--timing-photons N`), outside the oracle's globs;
- `tools/scenes-p2.txt` (5), `tools/scenes-t4.txt` (82: 36 named with what each exercises, 27 photon, 19 GI), `tools/scenes-tsm.txt` (2: the fixture and `tsm-mixed.rib`).

B-3 design (`research.md` R5): two narrow spotlights, A aimed at receiver X and B at receiver Y, each receiver storing into a global map of its own (`recvA.gpm`, `recvB.gpm`);
a map is written only when photons were stored, so **the existence of the file is the evidence** and the list position that seeds the photons cannot confound it. With
`lights-two-frames.rib`: `recvA.gpm` present = frame 2's pass emitted from frame 1's light; `lights-two-frames-alone.rib` is the comparison. With `light-from-procedural.rib`:
`recvB.gpm` present = a light created by the procedural while the pass ran reached the photon hider (the pass has 20 bundles of 1000 photons, so a light that joins the list during the first
bundle can emit in the later ones); `light-from-procedural-direct.rib` shows what a pass with both lights writes.

### T005 pre-research (read only; the live comparison is part two)

- `tests/precomp/check_precomp_output.cmake` takes `-DMODE=compare -DPRECOMP=<precomp> -DWORK=<dir> -DREFERENCE=<raw reference>`; it runs precomp in `<WORK>/run`, leaves the raw output at
  `<WORK>/ri/hiders/stochasticPrimitives.h` and compares it with the reference. precomp itself is `add_executable(precomp ...)` in `src/precomp/CMakeLists.txt`.
- The tracked header is the raw output with the 18-line licence header of the tracked file, one blank line and `clang-format` with the repo's `.clang-format` (commit `aa3c684d`;
  `specs/038-scene-interface-untangle/research.md` M13). **Checked now on the committed raw reference** with `tools/format_precomp.sh` (head -18 of the tracked header, a blank line, the raw
  text, `clang-format -style=file:.clang-format --assume-filename=src/ri/hiders/stochasticPrimitives.h`, clang-format 23.1.7): the result is **byte identical to the tracked
  `src/ri/hiders/stochasticPrimitives.h`** (13248 lines). Part two repeats it on the live output of `build-base`'s `precomp` (T005) and T095 repeats it on the new one.

### The coverage of the moved members by the oracle's scenes (`gen_scenes.py --coverage`, a report and never a gate)

```
1290 scenes in the oracle's set, 82 in the -t:4 list
group (the statement that sets it to a non-default value)                                         all     -t:4
pixelXsamples, pixelYsamples (PixelSamples with x != y)                                             0        0   <-- none
PixelSamples (any)                                                                                946       62
sampleClip*, xSampleOffset, ySampleOffset, xPixels, yPixels, pixelLeft, pixelTop (CropWindow)        4        2
xBuckets ... yBucketsMinusOne, bucketWidth, bucketHeight (Option limits bucketsize)                 7        4
depthFilter (depthfilter)                                                                          12        2
opacityThreshold (othreshold)                                                                       0        0   <-- none
zvisibilityThreshold (zthreshold)                                                                   2        1
clipPlanes (ClippingPlane)                                                                          0        0   <-- none
clipMin, clipMax (Clipping)                                                                       993       38
imagePlane, invImagePlane (ScreenWindow)                                                          294        7
numExtraSamples (a secondary Display)                                                              67        4
shootStep, maxRayDepth (Option trace)                                                               0        0   <-- none
numThreads (Option limits numthreads)                                                              93        6
flags, hierarchyMutex (a tsm display)                                                               2        2
numEmitPhotons, world, allLights (Hider photon)                                                    29       29
a moving camera or object (MotionBegin)                                                            64       14
projection (orthographic)                                                                         600        9
projection (perspective)                                                                          684       73
```

### T013 and T017

- `tools/sync_linux.sh`: written, **not run**. `bash -n` and `shellcheck` (only the SC2029 notes of the 042 original: the client-side expansion is intended).
- `tools/timing.py`: written; `--list`, `--dry-run` and a run against the stand-in `orender` (spread mode, two thread counts, JSON written) work; **no timing run was made**.

## Phase 1, part two (macOS, `build-base`)

### T005: B-2 live (PASSED, no stop)

- `cpujob 063-b2 cmake -DMODE=compare -DPRECOMP=build-base/src/precomp/precomp -DWORK=build-base/063-b2-work -DREFERENCE=tests/precomp/reference/stochasticPrimitives.raw.h -P tests/precomp/check_precomp_output.cmake`
  printed `Precomp_OutputUnchanged: identical to the reference` (the unmodified `precomp` reproduces the raw reference byte for byte; never `-DRECAPTURE=ON`).
- Then, the procedure T095 repeats on the new raw output:
  `specs/063-hider-frame-value/tools/format_precomp.sh build-base/063-b2-work/ri/hiders/stochasticPrimitives.h build-base/063-b2-work/formatted.h`
  (the first 18 lines of the tracked header, one blank line, the raw text, then `clang-format 23.1.7 -style=file:.clang-format --assume-filename=src/ri/hiders/stochasticPrimitives.h`), and
  `cmp build-base/063-b2-work/formatted.h src/ri/hiders/stochasticPrimitives.h`: **byte identical**.

### The coverage scenes (the coordinator's answer 3)

`gen_scenes.py` writes five scenes into `tools/scenes/` (so into case t1 by the glob) and the two paths of `oracle.py`'s `EXPLICIT_SCENES` are added by path (no glob: `tests/shadow` is 570 scenes):

| Scene | Hider | Sets |
|---|---|---|
| `pixelsamples-nonsquare-{reyes,zbuffer,raytrace}.rib` | each | `PixelSamples 3 2` (`pixelXsamples` != `pixelYsamples`), 48 x 36, one AOV display (`"P"`, `numExtraSamples` 3) on reyes and raytrace; **none on zbuffer**: its first version exited 255 on the starting tree (`Hider "zbuffer" cannot handle arbitrary output variables`), so the AOV was dropped from that scene and its record re-rendered |
| `clip-othreshold-{reyes,raytrace}.rib` | reyes, raytrace | `ClippingPlane -0.7 0 0 1 0 0` (`clipPlanes`) and `Option "limits" "othreshold" [0.3 0.3 0.3]` (`opacityThreshold`), a sphere of opacity 0.8 in front of one that the plane cuts |
| `tests/shadow/scenes/four_maxdepth_surface_reyes_rslo.rib`, `..._raytrace_rslo.rib` | reyes, raytrace | `Option "trace" "int maxdepth" [0]` (`maxRayDepth`) |

All seven are in `tools/scenes-t4.txt` (89 scenes before the oracle's exclusions) and in the t1 set (1297 scenes: 1290 before, plus these seven). The two shadow scenes bind `shadow_*` shaders from `build/tests/shadow/shaders/rslo`, which `oracle.py` now adds to `SHADERS`;
**both also set `Option "limits" "numthreads" [1]` themselves**, so under the `t4` case they render on one thread whatever `-t:4` says (their value is the `maxRayDepth` coverage, not the thread count).
**`shootStep`: default only, no RIB statement** (`CRenderer::shootStep` has no token; it keeps 1000 on every scene). Coverage after the additions:

```
1295 scenes in the oracle's set, 89 in the -t:4 list
group (the statement that sets it to a non-default value)                                         all     -t:4
pixelXsamples, pixelYsamples (PixelSamples with x != y)                                             3        3
PixelSamples (any)                                                                                951       69
sampleClip*, xSampleOffset, ySampleOffset, xPixels, yPixels, pixelLeft, pixelTop (CropWindow)        4        2
xBuckets ... yBucketsMinusOne, bucketWidth, bucketHeight (Option limits bucketsize)                 7        4
depthFilter (depthfilter)                                                                          12        2
opacityThreshold (othreshold)                                                                       2        2
zvisibilityThreshold (zthreshold)                                                                   2        1
clipPlanes (ClippingPlane)                                                                          2        2
clipMin, clipMax (Clipping)                                                                       998       45
imagePlane, invImagePlane (ScreenWindow)                                                          294        7
numExtraSamples (a secondary Display)                                                              70        7
shootStep, maxRayDepth (Option trace)                                                               0        2
numThreads (Option limits numthreads)                                                              93        8
flags, hierarchyMutex (a tsm display)                                                               2        2
numEmitPhotons, world, allLights (Hider photon)                                                    29       29
a moving camera or object (MotionBegin)                                                            64       14
projection (orthographic)                                                                         600        9
projection (perspective)                                                                          689       80
```

### T006: the oracle's self-test with the real renderer

- `oracle.py --build build-base --case t1 --sample 12 --dry-run` lists 12 scenes (7 raytrace, 3 reyes, 2 zbuffer). `--record selftest --sample 12 --jobs 2` rendered 12/12 and wrote `oracle/selftest-macos.json`.
- `--check selftest --sample 12 --jobs 2`: `checked 12 renders (12 scenes, case t1) against selftest: 0 differing`, exit 0.
- `--check ... --override examples/rib/csg-cone-sphere.rib=<copy with one 0.012-radius magenta sphere added>`: `DIFF  examples/rib/csg-cone-sphere.rib [case t1]` / `hero.tif: differs`, `1 differing`, **exit 1**.
  (A first sabotage with a `Points` primitive of width 0.001 changed no byte and was rightly not reported: it drew nothing.)
- One of the 12 sampled scenes, `tests/direct/scenes/dr-vh-edf-os.rib`, exits 255: `RiBxdf: unknown Bxdf "dr_edf"`. The `dr_*` Bxdfs are registered by the direct tests' own C++ (`tests/direct/test_*.cpp`), not by `orender`, so ten scenes
  of `tests/direct` fail the same way on every tree (the `dr_edf`, `dr_half_present`, `dr_holdout_*` and `dr_diffuse_edf` scenes). The record keeps their status (a deterministic exit 255 and the files written before it); they say nothing
  about the hiders. They are left in the set; the question is in the report.
- `oracle/selftest-*` deleted.

### T009 and T010: B-1 on macOS (the figures equal the plan's; no stop)

`ctest --test-dir build-base -L architecture -j4`: 51 of 51 tests passed. Report: `oracle/arch-base-macos.txt` (`Architecture_DomainBoundaries -V`).

| Figure | Plan | Measured |
|---|---|---|
| DB-011 allowlist lines (`ALLOWED DB-011 x 142`) | 142 | **142** (7 include, 135 link: from `tests/architecture/allowlist.txt`) |
| per-object link lines: compositor, photon, raytracer, reyes, stochastic, trace, zbuffer | 6, 9, 34, 38, 34, 5, 9 | **6, 9, 34, 38, 34, 5, 9** |
| Hiders row | 503 references, 68 members | **503, 68** (baseline file says 488: `WARNING metric Hiders refs 503 > baseline 488 (+15)`, the expected difference in the old baseline) |
| TOTAL row | 503 / 68 | **503 / 68** (same warning) |
| archcheck | | platform=macos objects=426 sources=297 edges=3332 (include=2309 link=1023); the one allowlisted cycle Core -> Hiders -> Core |

The raw count of `CRenderer::<name>` for the 45 moved names over `src/ri/hiders/` (a word-bounded count, split into code and comment hits by a small C/C++ lexer, so a `*` continuation line is not mistaken for code):

| File | Contract (moved) | Code | Comment |
|---|---|---|---|
| compositor.cpp | 2 | 2 | 1 (line 204) |
| compositor.h | | 0 | 1 (line 59) |
| photon.cpp | 12 | 12 | 0 |
| pixelFilter.h | | 0 | 1 (line 19: `CRenderer::numSamples`, a block-comment line) |
| raytracer.cpp | 56 | 56 | 0 |
| reyes.cpp | 134 | 134 | 0 |
| reyes.h | 36 | 36 | 0 |
| stochastic.cpp | 136 | 136 | 5 (lines **445**, 805, 835, 863, 911) |
| stochasticPoint.h | 3 | 3 | 0 |
| stochasticPrimitives.h | 1 | 1 | 0 |
| stochasticQuad.h | 6 | 6 | 0 |
| trace.cpp | 10 | 10 | 0 |
| zbuffer.cpp | 23 | 23 | 0 |
| zbufferPoint.h | 1 | 1 | 0 |
| zbufferQuad.h | 5 | 5 | 0 |
| **Total** | **425** | **425** | **8** (raw 433) |

The 425 code references equal the contract file by file. **There are 8 comment hits where the plan named 7.** The seven of the Conventions and R9 (`pixelFilter.h:19`, `compositor.h:59`, `compositor.cpp:204`,
`stochastic.cpp:805, 835, 863, 911`) are all in the list below, one hit per line, none twice. The one the plan did not name is **`stochastic.cpp:445`**:
`/*pixel->last.z = CRenderer::clipMax;		*/`, commented-out code inside a `#define` (its line ends in `\`), which a search for `//` comments passes over. (The first version of this note wrongly named `pixelFilter.h:19`
as the extra one; it is among the seven.) Line 445 is in the first third of the file, so **T090 (Phase 6, pass 1)** rewords it. `tasks.md` (Conventions, T090, T106) now says 8; `research.md` R9 and `plan.md`'s R9 row still say seven and were not touched.
`HiderFrame_MovedNames` scans comments, so T106's red run on the starting tree expects 425 code references and 8 comment hits. Not a STOP (no archcheck figure differs).

### T018: B-3 (`oracle.py --pair`, `build-base`, `--jobs 1`)

Pair 1: `lights-two-frames.rib` (A) against `lights-two-frames-alone.rib` (B, frame 2 alone), both exit 0.

```
A lights-two-frames.rib: exit 0, 3 files     B lights-two-frames-alone.rib: exit 0, 1 files
  lights-two-frames-f1.tif    only in A        (frame 1's image: expected)
  recvA.gpm                   only in A        <-- R5 CONFIRMED
  recvB.gpm                   DIFFERS
```

Frame 1 (reyes) declares light A; frame 2 (photon) declares only light B, aimed at receiver Y. Frame 1 writes no map. `recvA.gpm` exists after the two-frame scene and not after frame 2 alone, so **frame 2's photon pass emitted
from frame 1's light A** onto receiver X; and `recvB.gpm` (receiver Y, lit by B) differs between the two (the cause is not measured; a pass that emits from two lights instead of one is the likely one).
**A later frame's photon pass emits from an earlier frame's lights (M-4).** 063 keeps the behaviour and changes nothing. Filed by the coordinator as **GitHub #412**, "Photon hider emits from lights of earlier frames" (research R5 cites it). Scene: `specs/063-hider-frame-value/tools/scenes/lights-two-frames.rib`.

Pair 2: `light-from-procedural.rib` (A, light B created by `DelayedReadArchive` while the pass runs) against `light-from-procedural-direct.rib` (B, light B declared in the world), both exit 0, 2 files each.

```
  recvA.gpm   identical
  recvB.gpm   DIFFERS
```

`recvB.gpm` exists in A, so **a light created by a procedural while the pass runs does reach the photon pass** (R5's second case confirmed). Its map differs from the one made when light B is declared up front. The cause is not established
(the photon counts and the light order are the candidates); the comparison tool reports identical or differing and not why. Both scenes are in the photon list (`--filter photon`) and the t4 list.

### T007: B-4, the macOS base of case t1 (`oracle/base-macos.json`, `oracle/base-macos.txt`)

`cpujob 063-oracle-base-t1 oracle.py --build build-base --record base --case t1 --jobs 2 --resume build-base/063-oracle-base-t1.resume` (background, exit 0, no 124): **1297 scenes, 1420 files** (first hider: reyes 616, raytrace 446, zbuffer 207,
photon 28), `orender` hash `d6aab26e5e3c4e23`. The first run's zbuffer non-square scene exited 255 (AOV, above); after the scene was changed its line was removed from the resume file and the same command rendered that one scene: 28 scenes now have a status other than `exit 0`,
all deterministic on the starting tree and about the scene's environment, none about the hiders: the ten `dr_*`/`direct-spy` scenes of `tests/direct` (Bxdfs and an integrator that only the test binary registers; `dr-fb-error-orender.rib` is an intended error), `bowl`/`bunny`/`gumbo`/`killeroo`/`teapot`/`woodpot`/`vasegallery`
(named geometry and shaders that the repository's `geometry/` and the shipped shaders do not hold), four `csg-malformed-*`/missing-archive scenes (intended errors), two `dr-vh-holdout-implicit*` and `sit_row5_shadow_implicit_primitive` (`good.dsply` is a plug-in the tests build) and the two `miss-probe` scenes (`gidet-miss-fixed.icache` is a fixture
the GI test makes). They stay in the set with their status, as the coordinator decided for the `dr_*` ones. Two scenes exit 0 and write no file (`nurbs-trim-sample.rib`, `sit_photon_emission_trace.rib`).
**Time**: the run took 4645 s by the oracle's counter. `dr-secondary-environment.rib` alone took 3958 s on the loaded machine (about 6 minutes of CPU time; load average 58 to 68 with nothing of mine running but this one job, and the clock covered a stretch the machine spent starved or asleep), then
`direct-diffuse-zbuffer-slo.rib` 1012 s, `dr-secondary-gather.rib` 911 s, `dr-spot-wall.rib` 797 s, `dr-mis-dielectric.rib` 418 s, `dr-quad-occ-clear.rib` 391 s. Every other scene took 39 s or less. Each phase's full t1 check pays these six scenes again.

### T008: B-5, the macOS bases of cases t4 and p2 (same record file)

- **t4** (`--twice --jobs 1`): **86 scenes, 136 files** (reyes 29, raytrace 19, zbuffer 10, photon 28), every one rendered twice and identical, none with a non-zero status. Three scenes of the 89 were left out (`oracle/base-t4-macos-leftout.txt`), each now a line of `oracle/excluded-scenes.txt`:
  - `tests/gi_determinism/scenes/miss-probe.rib` and `miss-probe-slo.rib`: exit 255 (`Failed to open gidet-miss-fixed.icache`, a fixture file); they are rendered in t1, where their status is recorded.
  - `specs/063-hider-frame-value/tools/scenes/tsm-mixed.rib`: **not stable at `-t:4`** on the starting tree. The first t4 run recorded it (both renders equal); the second left it out (`tsm-mixed.tsm` differs); a probe of 8 more pairs at `-t:4` found 3 unstable, and 6 pairs at `-t:1` found none. The deep-shadow
    file is written differently from run to run when four threads render it. No issue was found (`gh issue list --search "tsm"`, `"deep shadow tsm nondeterministic threads"`, `"miss-probe"`, `"gidet-miss-fixed"`); none was filed. Consequence: `tsm-mixed.rib` is verified by t1 and p2, not t4. The other tsm scene
    (`tests/unit/texture_tile/deep-shadow-fixture.rib`, one still sphere) is in the t4 record and stable, so t4 still has a deep-shadow scene.
  - The record's check: `--check base --case t4`: `checked 86 renders (86 scenes, case t4) against base: 0 differing`.
- **p2** (`--twice --jobs 1`): **5 scenes, 7 files**, all stable, all exit 0, none excluded: `camera-motion-small-reyes`, `csg-coincident-union-zbuffer`, `camera-motion-small-raytrace`, `gi-cache-extend-reyes-slo` (writes the irradiance cache) and **`tsm-mixed.rib`, which runs under `-P:2` and writes
  `tsm-mixed.tsm`**, so the fixture substitution was not needed. No photon scene in p2. `--check base --case p2`: 0 differing.

### T019: B-8, the starting tree's timing spread (all 9 scenes, `oracle/timing-base-macos.json`)

- **Photon calibration**: `timing-photon.rib` ran 1.371 s at `-t:1` with the provisional 600000 photons (load 4.63) and **8.014 s with 3000000** (load 2.79, `cpujob 063-timing-cal`), so the committed count is 3000000 (`gen_scenes.py --timing-photons` default; the scene is regenerated). The measured `-t:1` time of the finished record is 8.641 s (median), above the 5 s minimum.
- **Procedure**: one `cpujob 063-timing-base python3 -I tools/timing.py --spread build-base --repeat 3 --only <scene> --out oracle/timing-base-macos.json` per scene, `-t:1` and `-t:4`, three runs each, the scenes in the table's order, through the scratch drivers `build-base/063-timing-run.sh` (the first three scenes) and `build-base/063-timing-one.sh` (the other six), which are not deliverables.
- **The gate on the machine's state (a change approved by the maintainer on 2026-12-20)**: the first three scenes were started when the 1-minute load was below 3 (one run of `motion-3-reyes` and its `-t:4` runs began at 3.4 to 3.7, after the check). From 20:23 to 21:50 the load on this Mac then swung between 2.6 and 23 with no cpujob of this agent running, driven by macOS background services
  (`mediaanalysisd` at 160% for half an hour, `AMPLibraryAgent`, `contactsd`, `duetexpertd`), while `top` showed 84.7% of the CPU idle at a load of 11: the load average was inflated by non-CPU waits. The remaining six scenes therefore started when `cpujob --status` showed the lock free **and** a 3 s `top -l 2` sample showed at least 80% idle.
  `timing.py` now records, beside each run's load, the idle percentage of a 3 s `top` sample taken just before the timer starts (outside the timed section); the first three scenes were timed before that field existed and have none (`-`). A run's own sample can read below the gate's (74 to 79 appear): it is a second sample, taken after the render's directory is staged.
- **Reading the table**: each cell is `seconds [1-minute load / CPU idle %]` at the run's start; spread is max minus min of the three runs; every run exited 0.

| Scene | `-t:1` three runs | median | spread | `-t:4` three runs | median | spread |
|---|---|---|---|---|---|---|
| `csg-sphere-cube-difference-reyes-1600` | 7.146 [2.97 / -], 7.014 [2.97 / -], 7.000 [2.90 / -] | 7.014 | 0.146 | 2.655 [2.91 / -], 2.667 [2.92 / -], 2.993 [2.92 / -] | 2.667 | 0.338 |
| `camera-motion-huge-reyes` | 7.187 [2.94 / -], 7.394 [2.78 / -], 7.389 [2.59 / -] | 7.389 | 0.207 | 2.205 [2.62 / -], 2.263 [2.97 / -], 2.117 [2.97 / -] | 2.205 | 0.146 |
| `motion-3-reyes` | 5.251 [2.99 / -], 5.669 [2.91 / -], 5.330 [3.40 / -] | 5.330 | 0.418 | 1.483 [3.37 / -], 1.563 [3.66 / -], 1.432 [3.66 / -] | 1.483 | 0.131 |
| `csg-sphere-cube-difference-zbuffer-1600` | 6.165 [2.90 / 78], 6.057 [2.91 / 74], 6.133 [3.08 / 77] | 6.133 | 0.108 | 2.620 [3.24 / 75], 2.581 [3.28 / 79], 2.678 [3.02 / 77] | 2.620 | 0.097 |
| `csg-open-quadric-caps-zbuffer` | 3.558 [3.23 / 76], 3.410 [3.28 / 82], 3.442 [3.25 / 81] | 3.442 | 0.148 | 1.796 [3.06 / 84], 1.822 [2.90 / 79], 1.832 [2.82 / 78] | 1.822 | 0.036 |
| `teapot-motion-raytrace` | 37.926 [2.63 / 83], 37.829 [3.24 / 80], 39.303 [2.94 / 81] | 37.926 | 1.474 | 11.680 [3.16 / 74], 11.900 [4.00 / 78], 11.839 [4.48 / 76] | 11.839 | 0.220 |
| `csg-sphere-cube-difference-raytrace-1600` | 7.967 [2.98 / 80], 7.850 [3.08 / 84], 7.851 [3.07 / 85] | 7.851 | 0.117 | 2.667 [3.16 / 84], 2.589 [3.23 / 84], 2.554 [3.13 / 86] | 2.589 | 0.113 |
| `cell-perf-displaced-raytrace` | 6.084 [3.22 / 80], 5.924 [3.26 / 83], 5.948 [2.83 / 85] | 5.948 | 0.160 | 1.670 [2.70 / 84], 1.678 [2.56 / 81], 1.660 [2.44 / 86] | 1.670 | 0.018 |
| `timing-photon` | 8.641 [2.26 / 84], 9.031 [2.30 / 56], 8.223 [2.59 / 62] | 8.641 | 0.808 | 6.805 [2.88 / 65], 6.583 [3.19 / 83], 7.344 [3.30 / 77] | 6.805 | 0.761 |

- The widest spreads relative to the time are the photon scene (`-t:1` 0.808 s of 8.6 s; `-t:4` 0.761 s of 6.8 s: its runs 2 and 3 at `-t:1` started at 56 and 62% idle, so its spread is the least clean figure here) and `teapot-motion-raytrace` at `-t:1` (1.474 s of 37.9 s, runs started at 80 to 83% idle). The photon scene scales little from `-t:1` to `-t:4` (8.6 s to 6.8 s): the photon pass is largely serial.
  The Phase 7 gate compares a finished-tree median with the range of these three runs; a scene whose range here is the least clean is the one to repeat on the base before reading a miss.

## Found, not fixed

- `tests/photon_refraction/scenes/` holds only `.rib.in` templates (`@NAME@` fields filled in by the test binary), so the glob the task gives for it matches nothing; `gen_scenes.py` writes four filled-in scenes instead.
- The oracle's 042 scene set (kept) does not contain `tests/shadow/scenes/*.rib` (570 scenes of spec 060, among them the ones that set `Option "trace" "maxdepth"`), the only scenes that
  set `maxRayDepth`; `ClippingPlane` and `othreshold` appear in no scene of the repository and `PixelSamples` with x != y in none. `shootStep` has no RIB token. See the report's questions.

### Maintainer decisions, 2026-12-20

- `tsm-mixed.rib`'s instability at `-t:4` is filed as **GitHub #413** ("Deep-shadow tsm output differs between runs at -t:4"); its line in `oracle/excluded-scenes.txt` now applies on both platforms and cites the issue.
- The six slow `tests/direct` scenes (`tools/scenes-slow.txt`) are left out of the per-phase oracle checks with `oracle.py --skip-slow`; converge's complete runs (T122) render them.
- T019's gate is CPU idle (at least 80% in a 3 s `top -l 2` sample, the lock free) in place of a 1-minute load below 3.

## Phase 2 (in progress)

### T030: the working tree, built from the unmodified source

- `~/.claude/bin/cpujob 063-p2-configure cmake -S . -B build`: configured (vcpkg toolchain from `VCPKG_ROOT`, installed tree `~/.cache/vcpkg-installed/openrender`).
- `~/.claude/bin/cpujob 063-p2-base cmake --build build --config Release -j4`: exit 0, **361 s** wall clock (the first build of `build`, from the unmodified source at `2f27311a`). Only linker warnings (duplicate libraries, a macOS 13.0 deployment-target note on `orender-wire-macos`); no compiler warning.
- `build-base` was not touched.

### T038: test approval

Approved by the coordinator (delegated by the maintainer), 2026-12-21. Questions and answers:

- **Q1** yes: `setEmitterRegistryObserver` is the frame-end read point (P6). The double saves the previous observer and restores it on every exit (`CFrameEndObserverGuard`); the use site says it is a test seam reused only to observe the frame end. No `src` change.
- **Q2** yes: every comparison is member by member, never a `memcmp` of the whole object.
- **Q3** yes: mutation 6 (the `SHiderFrame::value` initialiser left null) is added as **T054a**; `HiderFrame_EqualsCore` must fail.
- **Q4**: the real tsm display is tried first with `hfdouble-tsm`; the plain `file` fallback only if it fails or errors. Result below (T049): the real tsm display ran and passed, so no fallback was used.
- **Q5** yes: the shape count is fine.
- **D2**: `max` for the depth-filter shape, and `midpoint` with a `z` display as a second shape; the coverage table must show `depthFilter` leaving `DEPTH_MIN`.

### T039 to T042: the tests

Files (all new): `tests/unit/hider_frame/{CMakeLists.txt,frame_double.h,frame_double.cpp,test_hider_frame_default.cpp,test_hider_frame_equals_core.cpp,test_hider_frame_lifetime.cpp}`; `tests/CMakeLists.txt` gains `add_subdirectory(unit/hider_frame)` after `unit/registry`. Label `hider_frame;unit` on all three; each test has its own work directory.

- The double (`frame_double.cpp`) registers `hfdouble`, `hfdouble-tsm` (adds `display-channels` and `deep-shadow-output`) and `hfdouble-null1` (its `create` returns null for thread 1) with `OR_REGISTER_HIDER`. It records, per (frame, point, thread), a copy of `hiderFrameValue()` and a member-by-member comparison with the statics: the constructor, `prepareToRender()`, loop start, loop end, the destructor, `preDisplaySetup` (P_PRE: the value must be the default, 38 members compared) and the frame end (the emitter observer: 42 members, no late comparison). Every record counts the members it compared (45 at the thread points), and the tests assert the count.
- `HiderFrame_EqualsCore`: 14 shapes (defaults, crop, bucketsize, pixelsamples, depthfilter-max, depthfilter-mid with a `z` display, clipplane, aov, deepshadow, motion, orthographic, limits, threads4, second-frame), each with an independent effect check; a coverage check that every one of the 45 members was non-zero in some shape, that 24 named members took at least 2 values at `prepareToRender()`, and that `depthFilter` took at least 3 values (so it left `DEPTH_MIN`).
- `HiderFrame_Lifetime`: a session of two rendering frames, a session with a refused frame (`Integrator "direct"` on a hider with no `light-sampling`: one `CODE_LIMIT` error, no hider built, the early value installed at the frame end, the late members default) and a session with an aborted frame (`hfdouble-null1` at 2 threads: one error, the thread 0 hider is built and destroyed with the early value installed and the late members default); each followed by a normal frame whose `preDisplaySetup` must see the default, and each ending with the value at the default after `RiEnd`.
- `HiderFrame_Default`: nothing installed (all 38 members default, `depthFilter == DEPTH_MIN`, the slot address non-null); `installHiderFrameValue` (early members read back, late members still default); `installHiderFrameScene` (all 38 read back); `uninstallHiderFrameValue` (default again, same address); a second install and uninstall.

Deviation from the approved design, found when it first ran: the `aov` shape (`Display "+hf_aov_p.tif" "file" "P"`) was refused on `hfdouble` (`Hider "hfdouble" cannot handle arbitrary output variables`, a missing `display-channels` capability). The shape now runs on `hfdouble-tsm`, which declares it. Nothing else about the shape changed.

### T043: red evidence

`~/.claude/bin/cpujob 063-p2-red cmake --build build --target test_hider_frame_default test_hider_frame_equals_core test_hider_frame_lifetime -j4 -- -k` (log `build/063-p2-red.log`), exit 2, with `hiderFrameValue.h` not yet written:

```
tests/unit/hider_frame/frame_double.h:46:10: fatal error: 'hiderFrameValue.h' file not found
```

for each of `frame_double.cpp` and the three `test_hider_frame_*.cpp` (the three targets: not remade because of errors).

### T044 to T048: the source

- `src/ri/hiders/hiderFrameValue.{h,cpp}` (new): `CHiderFrameValue` (38 members), `installHiderFrameValue` (copies the value and resets the three late members), `installHiderFrameScene`, `uninstallHiderFrameValue`, `detail::hiderFrameSlot` (not `const`, constant-initialised to zero), the inline never-null `hiderFrameValue()`; two `static_assert`s (trivially copyable, `DEPTH_MIN == 0`). The header includes `common/algebra.h`, `common/containers.h`, `common/os.h` and `state/options.h` only, and names no `CRenderer` member.
- `src/ri/hiders/hiderAbi.hpp`: `SHiderFrame` gains the last field `const CHiderFrameValue *value;`, `renderer.cpp:864` initialises it to `&hiderFrameValue()`.
- `src/ri/render/rendererFrame.{h,cpp}`: `beginHiderFrame()` (35 early members copied from the statics, `hierarchyMutex` as `&CRenderer::hierarchyMutex`), `completeHiderFrame()`, `endHiderFrame()`.
- `src/ri/render/renderer.cpp`, three call sites: `beginHiderFrame()` directly after `beginFrameParams(...)` in `beginFrame()` (after `beginDisplays()`, before the hider loop); `completeHiderFrame()` in `renderFrame()` after the emitter resolve and before `installFrameShadingTime()`; `endHiderFrame()` directly after `endFrameParams()` in `endFrame()` (after the hiders are destroyed).
- `src/ri/CMakeLists.txt`: `hiders/hiderFrameValue.cpp` added to `ri_sources` after `hiders/hider.cpp`; it is not in the `REMOVE_ITEM` list of `ribVector_sources`.

**`endHiderFrame()` on every path of `endFrame()` (T047).** `CRenderer::endFrame()` has one `endFrameParams()` call (at the top level of the function, `renderer.cpp:942`) and no early `return` before it (the only `return`-bearing branches of the function are the network and temporary-file tails after it); `endHiderFrame()` is the statement directly after it, so it runs wherever `endFrameParams()` runs. `endFrame()` is called from one place (`rendererContext.cpp:1233`, `RiWorldEnd`'s frame end), and `beginFrame()` from one place (`rendererContext.cpp:1189`); `beginFrameParams`/`endFrameParams` have no other caller. `HiderFrame_Lifetime` runs the refused and the aborted frame (both go through `beginHiderFrame()` and `endFrame()`) and sees the default at the next frame's `preDisplaySetup` and after `RiEnd`.

**`CCompositor::evaluateDepth` and `libRIBVector` (T048).** The callers are `raytracer.cpp` and `stochastic.cpp` (and `compositor.cpp` itself); none of the three is in `ribVector_sources` (the `REMOVE_ITEM` list, `src/ri/CMakeLists.txt` near line 427, keeps its contents). No stop needed.

### T049: the build and the three tests, green

- `~/.claude/bin/cpujob 063-p2-build cmake --build build --config Release -j4`: exit 0; no compiler warning (linker warnings only).
- First run of `ctest -L '^hider_frame$'`: `HiderFrame_Default` and `HiderFrame_Lifetime` passed, `HiderFrame_EqualsCore` failed with the `aov` refusal above and the coverage checks that depended on it (`numExtraSamples` never non-zero). After moving the shape to `hfdouble-tsm`: 

```
~/.claude/bin/cpujob 063-p2-frame2 ctest --test-dir build -L '^hider_frame$' -j4 --output-on-failure
100% tests passed, 0 tests failed out of 3   (HiderFrame_Default, HiderFrame_Lifetime, HiderFrame_EqualsCore)
```

- The real tsm display (Q4): the `deepshadow` shape ran on `hfdouble-tsm` with `Display "hf_deepshadow.tsm" "tsm" "z"`, the file was written, and the effect check `flags & OPTIONS_FLAGS_DEEP_SHADOW_RENDERING` passed. The fallback was not needed and nothing was weakened.
- Every comparison point compared something: each point's record is asserted at its member count (38 at `preDisplaySetup`, 42 at the frame end, 45 at the five thread points) once per thread and per frame.
- clang-format: the four edited existing files were checked on their starting blobs (`renderer.cpp` 9 and `rendererFrame.cpp` 3 warnings, so left unformatted; `rendererFrame.h` and `hiderAbi.hpp` clean, still clean after the edit); the new files were formatted with the repo's `.clang-format`. Rebuilt and rerun after the formatting: 3 of 3 passed.

### T050 to T054a: the mutations

Each mutation was applied to the source, the three test targets rebuilt (`cpujob 063-p2-mutN-build`), `ctest -L '^hider_frame$'` run (`063-p2-mutN-ctest`, logs in `build/`), and the source restored from a saved copy before the next one. A mutation is caught when at least one test fails.

| # | mutation | HiderFrame_Default | HiderFrame_EqualsCore | HiderFrame_Lifetime | first failing lines |
|---|---|---|---|---|---|
| 1 (T050) | `uninstallHiderFrameValue()` does nothing | FAILED, 2 checks | FAILED, 13 | FAILED, 7 | Default: `the value is not the default after the uninstall` (`flags`, `numThreads`, ... not the default); Lifetime: `[two frames, frame 2] preDisplaySetup: the value of an earlier frame is still installed`, `[two frames] the value is not the default after RiEnd` |
| 2 (T051) | `xSampleOffset` not copied in `beginHiderFrame()` | passed | FAILED, 15 | FAILED, 32 | `[defaults frame 0] frame end: differs from its static: xSampleOffset`; `... constructor thread 0 member xSampleOffset` (and prepareToRender, loop start, loop end, destructor) |
| 3 (T052) | `beginHiderFrame()` moved after the hider loop | passed | FAILED, 14 | FAILED, 38 | `[defaults frame 0] differs from its static: constructor thread 0 member flags` (every early member) |
| 4 (T053) | the `completeHiderFrame()` call left out | passed | FAILED, 17 | FAILED, 29 | `[defaults frame 0] frame end: the late members are not the statics`; `differs from its static: prepareToRender thread 0 member worldBmin` / `worldBmax` |
| 5 (T054) | `endHiderFrame()` moved before the hiders are destroyed | passed | FAILED, 14 | FAILED, 16 | `[defaults frame 0] differs from its static: destructor thread 0 member flags` (all 35 early members at the destructor); Lifetime: `destructor thread 0: 35 member(s) differ`, `d.value.xPixels > 0 && ...` |
| 6 (T054a) | `SHiderFrame::value` initialiser null | passed | FAILED, 14 | FAILED, 1 | EqualsCore: `a frame did not record what it should` (`createValueOk` 0, every shape); Lifetime: `f.created[0] == 1 && ... createValueOk ...` |

`HiderFrame_Default` is the only one that catches mutation 1 by itself; mutations 2 to 6 leave it green, as designed (it never runs a frame).

Clean state after the six: `grep -rn MUTATION src tests/unit/hider_frame` prints nothing, `diff` of `renderer.cpp`, `rendererFrame.cpp` and `hiderFrameValue.cpp` against the copies saved before the first mutation is empty, and `git diff --stat -- src` is:

```
 src/ri/CMakeLists.txt           |  1 +
 src/ri/hiders/hiderAbi.hpp      |  2 ++
 src/ri/render/renderer.cpp      | 14 ++++++++++-
 src/ri/render/rendererFrame.cpp | 53 +++++++++++++++++++++++++++++++++++++++++
 src/ri/render/rendererFrame.h   |  9 +++++++
 5 files changed, 78 insertions(+), 1 deletion(-)
```

(plus the two new files `src/ri/hiders/hiderFrameValue.{h,cpp}`). After the last restore the tree was rebuilt (`063-p2-build-final`, exit 0) and the three tests passed again.

### T055: existing guards

- `~/.claude/bin/cpujob 063-p2-guards ctest --test-dir build -L '^registry$|^geometry_contract$|preview' -j4 --output-on-failure`: **100% tests passed, 0 failed out of 72**.
- `~/.claude/bin/cpujob 063-p2-oracle python3 -I specs/063-hider-frame-value/tools/oracle.py --build build --check base --case t1 --sample 20 --skip-slow --jobs 2`: `checked 20 renders (20 scenes, case t1) against base: 0 differing`. (Note: the task text writes `--check phase2`; there is no `phase2` record, the baseline record is `base`.)

### T056: the Phase 2 gate

- G1 the build: exit 0 (T049; rebuilt after the last source change, `063-p2-build-fmt`).
- G2 the phase label: `ctest -L '^hider_frame$'`: 3 of 3 passed (red evidence T043, mutation evidence T050 to T054a).
- G3 `~/.claude/bin/cpujob 063-p2-arch2 ctest --test-dir build -L '^architecture$' -j4`: **100% tests passed, 0 failed out of 51**. The allowlist file is unchanged (`git diff --name-only HEAD` lists no file under `tests/architecture/`: no line deleted, none added, none stale, so DB-011 stays 142 lines), and so are `metrics-baseline.txt` and the Hiders row (503 / 68): nothing in the new files adds a `CRenderer::` reference in `src/ri/hiders` (the header names none, and `rendererFrame.cpp` is Core).
- G4 `git diff --name-only HEAD` plus the untracked files list only the allowed files: `specs/063-hider-frame-value/{tasks.md,validation.md}`, `src/ri/CMakeLists.txt`, `src/ri/hiders/{hiderAbi.hpp,hiderFrameValue.h,hiderFrameValue.cpp}`, `src/ri/render/{renderer.cpp,rendererFrame.cpp,rendererFrame.h}`, `tests/CMakeLists.txt`, `tests/unit/hider_frame/**`.
- G5 this section; every file written is staged.

## Phase 3: `trace.cpp`, `photon.cpp`, `compositor.cpp`

Starting point: the Phase 2 commit `e045dc24` on PR #414 (CI green); master was not merged.

### T060: `trace.cpp`

- The names the file used through `#include "renderer.h"` (`common/containers.h`, `common/global.h`, `common/os.h`, `common/memory.h`, `options.h`, `shader.h`) are reached by its other includes (`hider.h`, `options.h`, `shading.h`, `common/memory.h`, `geometryFrame.h`); the file includes `hiderFrameValue.h` directly and compiles with `#include "renderer.h"` removed. **No core declaration turned up, so the STOP of T060 did not apply** and the target stays 49 lines. The include was removed by substitution only; `osLock`/`osUnlock` read `*hiderFrameValue().hierarchyMutex` (the value holds the pointer to the core's `pthread_mutex_t`).
- Substituted (10 references): `clipPlanes` (1), `maxGridSize` (2), `maxRayDepth` (2), `root` (3), `hierarchyMutex` (2).

### T061, T062

- `photon.cpp`: 12 references substituted (`world` in the constructor and the destructor, `maxGridSize` 2, `numEmitPhotons` 1, `flags` 2 (lines 388 and 541), `allLights` 2, `worldBmin` 1, `worldBmax` 2). The per-job reads of `allLights` and the world bound are where they were. Kept: `CRenderer::raytracingFlags |= ...` (a write), `CRenderer::CJob`, `CRenderer::dispatchJob` and the `renderer.h` include.
- `compositor.cpp`: the two `clipMax` reads. The comment at `compositor.cpp:204` and the one at `compositor.h:59` (`CRenderer::numExtraSamples`) now say "the frame's clipMax" / "the frame's numExtraSamples". The file keeps its other `CRenderer` names and its include.

### T063: text check

`grep -nE 'CRenderer::(<the 45 names>)\b' src/ri/hiders/{trace.cpp,photon.cpp,compositor.cpp,compositor.h}` prints nothing. `grep -n 'CRenderer::' src/ri/hiders/photon.cpp` shows `raytracingFlags` (line 78), `CJob` (122), `dispatchJob` (128), `CJob::TERMINATE` and `CJob::PHOTON_BUNDLE` (130, 133) only. `git diff --stat`: `compositor.cpp` 7, `compositor.h` 2, `photon.cpp` 23, `trace.cpp` 20 lines, each a textual substitution plus the new include (and, in `trace.cpp`, the removed one).

### T064: the allowlist and the baseline

- 14 DB-011 lines deleted from `tests/architecture/allowlist.txt`, block header `(142)` to `(128)`: `trace.cpp` the include and `clipPlanes`, `maxGridSize`, `maxRayDepth`, `hierarchyMutex`, `root` (6); `photon.cpp` `maxGridSize`, `numEmitPhotons`, `flags`, `world`, `allLights`, `worldBmin`, `worldBmax` (7); `compositor.cpp` `clipMax` (1). `photon.cpp`'s and `compositor.cpp`'s include lines and their other link lines stay.
- After the build archcheck reported `METRIC Hiders refs 479 (baseline 488) distinct 59 (baseline 68)` and the same for TOTAL; the two rows of `tests/architecture/metrics-baseline.txt` were set to **479 / 59** (they had been 488 / 68; archcheck reported 503 / 68 on the Phase 2 tree, so this phase's own delta is 503 to 479 = 24 references and 68 to 59 = 9 members, the 9 members being `clipPlanes`, `hierarchyMutex`, `root`, `numEmitPhotons`, `world`, `allLights`, `worldBmin`, `worldBmax`, `clipMax`).
- No stale line, no new edge: `-L '^architecture$'` 51 of 51 passed (`063-p3-arch`, and again after the mutation was undone, `063-p3-final-arch`).

### T065: the byte oracle (macOS, `--check base --case t1 --skip-slow --jobs 2`, against `oracle/base-macos.json`)

- `--filter photon` (the photon scenes, with the B-3 scenes): `checked 29 renders (29 scenes, case t1) against base: 0 differing`.
- `--filter traces-rays`: `checked 279 renders (279 scenes, case t1) against base: 0 differing`.

(The task text says `--check p3`; there is no such record, `base` is the baseline record.)

### T066: labels (all through cpujob, `-j4`)

| command | result |
|---|---|
| `ctest -L '^hider_frame$'` | 3 of 3 passed |
| `ctest -L '^gi_split$'` | 10 of 10 passed |
| `ctest -L '^gi_determinism$'` | 23 of 23 passed |
| `ctest -L '^arealight$' -R '(Photon\|photon)'` | 2 of 2 passed (`AreaLight_PhotonSmoke`, `AreaLight_PhotonSmoke-slo`) |
| `ctest -L '^shading_contract$'` | 111 of 111 passed |
| `ctest -L '^architecture$'` | 51 of 51 passed |

Mutation (red then green): `CShaderInstance **lights = hiderFrameValue().allLights->array;` in `photon.cpp` changed back to `CRenderer::allLights->array;`, rebuilt, `-L architecture`:

```
VIOLATION link    src/ri/hiders/photon.cpp -> _ZN9CRenderer9allLightsE (CRenderer::allLights)  [Hiders -> Core] rule: allowed-dependency table ...
98% tests passed, 1 tests failed out of 51   (5034 - Architecture_DomainBoundaries (Failed))
```

The line was restored from a saved copy, the tree rebuilt (exit 0) and `-L architecture` is 51 of 51 again; `grep -rn MUTATION src` prints nothing.

### T067: the gate

- G1 the build exits 0 (`063-p3-build`, and after the undo `063-p3-final-build`).
- G2 the labels of T066, all green.
- G3 allowlist 128 lines of DB-011, Hiders 479 / 59, no stale line, no new edge.
- G4 `git diff --name-only HEAD`: `src/ri/hiders/{trace.cpp,photon.cpp,compositor.cpp,compositor.h}`, `tests/architecture/{allowlist.txt,metrics-baseline.txt}`, `specs/063-hider-frame-value/{tasks.md,validation.md}`; nothing else. (The DB-011 Size/Evidence lines were not touched: T064's rule did not require it.)
- G5 this section; everything is staged.
- clang-format: `compositor.cpp` and `compositor.h` were clean on their starting blobs and still are; `trace.cpp` (1 warning) and `photon.cpp` (2) were not clean, so left unformatted.

## Phase 4: `raytracer.cpp`

Starting point: the Phase 3 commit `8159a68d` on PR #414 (CI green); master was not merged.

### T070, T071: the substitution

- `raytracer.cpp` includes `hiderFrameValue.h` and `state/frameParams.h`; its `renderer.h` include stays (the hand-off names below).
- Read through `hiderFrameValue().<name>`: `numSamples`, `numExtraSamples`, `bucketWidth`, `bucketHeight`, `xBuckets`, `depthFilter`, `xSampleOffset`, `ySampleOffset`, `opacityThreshold`, `zvisibilityThreshold`, `flags`, `clipMax`, `xPixels`, `yPixels`, `shootStep`, and **`yBuckets`** (one more than the task lists: the `assert(y < ...)` of the bucket loop, line 468; it has no link edge in a Release build, so it is not an allowlist line, but it is a moved member and the text check and the metric count it).
- `pixelXsamples` and `pixelYsamples` are `fp.sampling.nx` and `fp.sampling.ny`, with `const openrender::FrameParams &fp = openrender::frameParams();` bound once at the top of `sample()` and of `splatSamples()`, outside every loop. The constructor needs neither.
- Kept: `CRenderer::raytracingFlags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;` (a write).

### T072: text check

No `CRenderer::` read of any of the 45 moved names is left in `raytracer.cpp`. What is left is the hand-off's set: `CJob` (3), `commit`, `compChannelOrder`, `dispatchJob`, `FILTER_MODE_PRECOMPUTED`, `netClient`, `nonCompChannelOrder` (2), `numExtraChannels`, `numExtraCompChannels`, `numExtraNonCompChannels` (3), `pixelFilter`, `pixelFilterHeight` (3), `pixelFilterMode`, `pixelFilterWidth` (3), `raytracingFlags`, `sampleDefaults` (3, one of them in the comment at line 92), `sampleOrder`, `sendBucketDataChannels`: 29 text occurrences, 28 in code (the task counts 28).

### T073: the allowlist and the baseline

- 17 DB-011 link lines of `raytracer.cpp` deleted (`numSamples`, `numExtraSamples`, `bucketWidth`, `bucketHeight`, `xBuckets`, `depthFilter`, `pixelXsamples`, `pixelYsamples`, `xSampleOffset`, `ySampleOffset`, `opacityThreshold`, `zvisibilityThreshold`, `flags`, `clipMax`, `xPixels`, `yPixels`, `shootStep`); the block header is `(111)`. The include line and the other `raytracer.cpp` lines stay. `-L '^architecture$'` 51 of 51: no stale line, no new edge.
- archcheck after the build: `METRIC Hiders refs 423 (baseline 479) distinct 58 (baseline 59)`, TOTAL the same. (The first measurement was 424 because `assert(y < CRenderer::yBuckets)` was still there; it is substituted.) The Hiders and TOTAL rows of `metrics-baseline.txt` are **423 / 58**.

### T074: oracle, labels, mutation

- `~/.claude/bin/cpujob 063-p4-oracle python3 -I specs/063-hider-frame-value/tools/oracle.py --build build --check base --case t1 --filter raytrace --skip-slow --jobs 2`: `checked 446 renders (446 scenes, case t1) against base: 0 differing` (the task text says `--check p4`; the record is `base`).
- Labels (all green, cpujob `-j4`): `^hider_frame$` 3 of 3; `^camera$` 8 of 8; `^points_curves$` 36 of 36; `^shading_contract$` 111 of 111 (`case_hider_tracer.cpp` builds a raytracer by hand); `^cellshading$` 139 of 139; `^architecture$` 51 of 51.
- Mutation (red then green): `fbPixels = new float[xpixels * ypixels * hiderFrameValue().numSamples];` put back to `CRenderer::numSamples` in the constructor, rebuilt, `-L architecture`:

```
VIOLATION link    src/ri/hiders/raytracer.cpp -> _ZN9CRenderer10numSamplesE (CRenderer::numSamples)  [Hiders -> Core] ...
98% tests passed, 1 tests failed out of 51   (5034 - Architecture_DomainBoundaries (Failed))
```

  Restored from a saved copy and rebuilt (exit 0); `-L '^architecture$|^hider_frame$'` is 54 of 54 again; `grep -rn MUTATION src` prints nothing.

### T075: the gate

- G1 the build exits 0 (`063-p4-build2`, and after the undo `063-p4-final-build`). G2 the labels above. G3 allowlist 111, Hiders 423 / 58, no stale line, no new edge.
- G4 `git diff --name-only HEAD`: `src/ri/hiders/raytracer.cpp`, `tests/architecture/{allowlist.txt,metrics-baseline.txt}`, `specs/063-hider-frame-value/{tasks.md,validation.md}`; nothing else.
- G5 this section; staged.
- clang-format: `raytracer.cpp` was not clean on its starting blob (3 warnings), so it is left unformatted.

## Phase 5: `reyes.h`, `reyes.cpp`, `zbuffer.cpp`, `zbufferQuad.h`, `zbufferPoint.h`

Starting point: the Phase 4 commit `d6ec588e` on PR #414 (CI green); master was not merged.

### T080 to T084: `reyes.h` and `reyes.cpp`

- `reyes.h`: `rasterTimeStrata(const openrender::FrameParams &fp)` (reads `fp.sampling.nx * fp.sampling.ny`) and `rasterCameraMotionTransform(..., const float tz, const openrender::FrameParams &fp)` (`fp` last; `pixelLeft`/`pixelTop` from the value, `dSampledx/y`, `imagePlane`, `invImagePlane` from `fp`). `distance2samples()` and the two `camera2samples()` bind `fp` at entry, outside their vertex loops. The include of `renderer.h` is not touched (it comes through `hider.h`; no allowlist line moved). `reyes.h` now includes `hiderFrameValue.h` and `state/frameParams.h`.
- `reyes.cpp`: the moved reads are `hiderFrameValue().<name>`; `pixelXsamples`/`pixelYsamples`, `dSampledx/y`, `imagePlane`, `invImagePlane`, `projection` are `fp.<...>` (`fp` was bound already in the constructor, `inFrustum`'s function, and the two per-grid functions; one new binding at the top of `renderingLoop()` for the `computeExtends` macro). Callers of the two changed signatures updated (`rasterTimeStrata(fp)`, `rasterCameraMotionTransform(..., fp)`). The `\` continuation columns of the touched macro lines were kept.
- **One change beyond a textual substitution, for the maintainer's attention.** `-Werror` (`-Wbitwise-instead-of-logical`) rejects `(Oi[0] < hiderFrameValue().opacityThreshold[0]) | (Oi[1] < ...) | (Oi[2] < ...)` at three places of `reyes.cpp` (`reyes.cpp:1019`, `1179`, `1396`): the same expression over `CRenderer::opacityThreshold` did not warn because clang treats a read of a static as possibly having effects, an inline accessor call as free of them. The compiler's own suggestion is applied: the first operand is cast, `(int)(Oi[0] < hiderFrameValue().opacityThreshold[0]) | (Oi[1] < ...)`. The result and the evaluation of all three comparisons are unchanged (the `|` is kept, no short-circuit); `||` was not used because the `|` was chosen as branch-free. Phase 6 (`stochastic.cpp`) will hit the same warning wherever it has the same `|` form; `raytracer.cpp` (Phase 4) already used `||`.
- Text check: the `CRenderer::` names left in `reyes.cpp` are `CJob` (3), `dispatchJob`, `commit`, `netClient`, `sendBucketDataChannels`, `sampleOrder`, `numExtraChannels` (9 references) and the word `CRenderer::inFrustrum` in a comment at line 637 (it was there before). No moved name is left in `reyes.cpp`, `reyes.h`, `zbuffer.cpp`, `zbufferQuad.h`, `zbufferPoint.h` (the grep of the 45 names prints nothing).

### T081: the five call sites in the `stochastic` files (the only edits there)

`fp` was in scope at all five (`stochastic.cpp:173`, `stochasticQuad.h:490`, the latter inside `#ifdef STOCHASTIC_MOVING`, which both call sites are in), so nothing stopped.
- `stochastic.cpp:210`: `rasterTimeStrata()` is now `rasterTimeStrata(fp)`.
- `stochasticQuad.h:654-657` and `940-943`: each of the eight `rasterCameraMotionTransform(...)` calls gets a trailing `, fp`.

`stochasticPrimitives.h` is unchanged (`git status` does not list it): `precomp` only writes `#include "stochasticQuad.h"` into it. `-L '^precomp$'` (`Precomp_OutputUnchanged`, `Precomp_NoHiderCore`) 2 of 2 passed. The T096 STOP is therefore not triggered.

### T085: `zbuffer.cpp`, `zbufferQuad.h`, `zbufferPoint.h`

`fp` bound in the constructor, `rasterBegin()`, `rasterDrawPrimitives()` (once per grid, before the includes) and `rasterEnd()`; `zbufferQuad.h` (the `degenerateEdgeSq` of its one per-grid use and the `clipMin` of the macro) and `zbufferPoint.h` (`clipMin`) read the value or the including function's `fp`, no new binding inside a loop. The only `CRenderer::` left in these files is `pixelFilterKernel` (`zbuffer.cpp:276`).

### T086: the allowlist and the baseline

- 40 DB-011 link lines deleted (32 of `reyes.cpp`: every one except `dispatchJob`, `commit`, `sampleOrder`, `numExtraChannels`, `netClient`, `sendBucketDataChannels`; 8 of `zbuffer.cpp`: `bucketWidth`, `bucketHeight`, `pixelXsamples`, `pixelYsamples`, `xSampleOffset`, `ySampleOffset`, `clipMin`, `clipMax`); the block header is `(71)`; `reyes.h`'s include line stays. `-L '^architecture$'` 51 of 51, `RESULT PASS violations=0 stale=0`.
- archcheck: `METRIC Hiders refs 224 (baseline 423) distinct 45 (baseline 58)`, TOTAL the same; the baseline rows are **224 / 45**.

### T087: oracle and labels (macOS, cpujob, `-j4`; the oracle `-j` is its own `--jobs 2`)

- `oracle.py --build build --check base --case t1 --filter non-raytrace --skip-slow --jobs 2`: `checked 845 renders (845 scenes, case t1) against base: 0 differing` (3138 s). (The task text says `--check p5`; the record is `base`.)
- Labels: `^hider_frame$` 3 of 3; `^cellshading$` 139 of 139; `^hiders$` 3 of 3; `^shading_interpolation$` 15 of 15; `^dof_shading_rate$` 6 of 6; `-R '^CellShade_ReyesByteIdentical$'` 1 of 1 (15 s); `^precomp$` 2 of 2; `^architecture$` 51 of 51.

### T088: mutation

`zbuffer.cpp` has no `xBuckets` read, so the `zbuffer.cpp` mutation uses `clipMax` (`cNode->zmax = CRenderer::clipMax;`, line 154); the `reyes.cpp` one is the task's `xBuckets` (`buckets[cy] = new CBucket *[CRenderer::xBuckets];`, line 164). After the rebuild, `-L architecture`:

```
VIOLATION link    src/ri/hiders/reyes.cpp -> _ZN9CRenderer8xBucketsE (CRenderer::xBuckets)  [Hiders -> Core] ...
VIOLATION link    src/ri/hiders/zbuffer.cpp -> _ZN9CRenderer7clipMaxE (CRenderer::clipMax)  [Hiders -> Core] ...
98% tests passed, 1 tests failed out of 51   (5034 - Architecture_DomainBoundaries (Failed))
```

Both lines were restored from saved copies; the tree rebuilt (exit 0); `-L '^architecture$|^hider_frame$|^precomp$|^hiders$'` is 58 of 58; `grep -rn MUTATION src` prints nothing.

### T089: the gate

- G1 the build exits 0. G2 the labels above. G3 allowlist 71, Hiders 224 / 45, no stale line, no new edge.
- G4 `git diff --name-only HEAD`: `src/ri/hiders/{reyes.h,reyes.cpp,zbuffer.cpp,zbufferQuad.h,zbufferPoint.h,stochastic.cpp,stochasticQuad.h}`, `tests/architecture/{allowlist.txt,metrics-baseline.txt}`, `specs/063-hider-frame-value/{tasks.md,validation.md}`. `stochastic.cpp` and `stochasticQuad.h` carry the five call-site edits above and nothing else.
- G5 this section; staged.
- clang-format: `zbufferPoint.h` was clean and still is; `reyes.cpp`, `reyes.h`, `zbuffer.cpp`, `zbufferQuad.h`, `stochastic.cpp` and `stochasticQuad.h` were not clean on their starting blobs, so left unformatted.

## Phase 6 (macOS; up to the T096 maintainer STOP)

### T090 to T092: `stochastic.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `pixelFilter.h`

- The 22 moved names became `hiderFrameValue().X`; `imagePlane`, `invImagePlane`, `dSampledx`, `dSampledy` became `fp.X` and `pixelXsamples`/`pixelYsamples` became `fp.sampling.nx`/`fp.sampling.ny`. `fp` is bound once at the top of the constructor, `rasterBegin()` (moved up from the middle of the function, where it was already bound), `rasterEnd()` and `deepShadowCompute()`; `stochasticQuad.h` and `stochasticPoint.h` read only `hiderFrameValue()` (`numExtraSamples`, `clipMin`) and need no `fp`, so no new binding exists inside a quad or sample loop.
- The `CRenderer::` names left in `stochastic.cpp` are exactly the thirteen of T092, 29 references (`deepShadowFile` 5, `deepShadowIndex` 2, `deepShadowMutex` 4, `FILTER_MODE_PRECOMPUTED` 1, `nonCompChannelOrder` 4, `numExtraNonCompChannels` 1, `pixelFilter` 2, `pixelFilterHeight` 2, `pixelFilterKernel` 1, `pixelFilterMode` 1, `pixelFilterWidth` 2, `sampleDefaults` 3, `tsmThreshold` 1); `stochasticQuad.h` 0 (6 before), `stochasticPoint.h` 0 (3 before).
- The five comments (the `/*pixel->last.z = ...*/` line in `updateTransparent` and the four `// cSample += ...*pixelSize;` lines) and the `pixelFilter.h:19` comment name no moved member any more.
- **`-Wbitwise-instead-of-logical`: no site.** The opacity tests of `stochastic.cpp` (`updateOpaque`/`updateTransparent`, `opacityThreshold`) are `&&` chains, not `|` chains, so the `(int)(...)` cast of `reyes.cpp` was not needed anywhere in this phase and none was added (the build, `-Werror`, exit 0).
- The lines that end in a macro backslash keep the backslash column of the original (padded); a line longer than the column takes one space before the backslash. None of the four files was clang-format clean at its starting blob (2, 75, 2 and 0 warnings for `stochastic.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `pixelFilter.h`: only the last is clean and it has no code change), so clang-format was not run.

### T093: the allowlist and the baseline

- 21 DB-011 link lines of `stochastic.cpp` deleted; **the `depthFilter` line is kept** (the still-unregenerated `stochasticPrimitives.h`, compiled into `stochastic.cpp`'s object, reads `CRenderer::depthFilter` until T097); header `(71)` to `(50)`.
- archcheck: `METRIC Hiders refs 79 (baseline 224) distinct 24 (baseline 45)`, TOTAL the same; the baseline rows are **79 / 24**.

### T094: build, oracle, labels, mutation

- `cmake --build build --config Release -j4`: exit 0.
- `oracle.py --build build --check base --case t1 --filter non-raytrace --skip-slow --jobs 2`: `checked 845 renders (845 scenes, case t1) against base: 0 differing` (193 s; Phase 5 recorded 3138 s for the same set. The coordinator checked: the base record's own render seconds for these 845 scenes sum to 270 s, so 193 s at two jobs is the expected figure and Phase 5's run was the slow one; the reason for that slow run was not measured). `--scenes tools/scenes-tsm.txt`: `checked 2 renders ... 0 differing`; `--scenes tools/scenes-p2.txt --jobs 1`: 5 renders, 0 differing; `--case t4 --scenes tools/scenes-t4.txt`: `checked 86 renders (86 scenes, case t4) against base: 0 differing` (the stochastic rasterizer is threaded). (The task text says `--check p6`; the record is `base`.)
- Labels: `^hider_frame$` 3 of 3; `^cellshading$` 139 of 139; `^hiders$` 3 of 3; `^shading_interpolation$` 15 of 15; `^dof_shading_rate$` 6 of 6; `-R '^CellShade_ReyesByteIdentical$'` 1 of 1; `^direct$` 281 of 281; `^texture_tile$` 22 of 22; `^precomp$` 2 of 2; `^architecture$` 51 of 51.
- Mutation: `zoldStart = hiderFrameValue().clipMax;` in `rasterBegin()` put back to `CRenderer::clipMax`; after the rebuild `-L architecture` failed (`50 of 51`, exit 8): `VIOLATION link    src/ri/hiders/stochastic.cpp -> _ZN9CRenderer7clipMaxE (CRenderer::clipMax)  [Hiders -> Core]`. Undone (`cmp` against the saved clean file: identical), rebuilt, `-L architecture` 51 of 51; `git diff` shows the intended edits only.
- After the comment rewording of T090 to T092 (comment text only) the build, `^architecture$`, `^hider_frame$`, `^hiders$` and `^precomp$` were run again: 58 of 58.

### T095: the generated-header change, in scratch only

- `src/precomp/precomp.cpp:398` edited (the one literal: `((CRenderer::depthFilter == DEPTH_MID)` to `((hiderFrameValue().depthFilter == DEPTH_MID)`), `precomp` built, the capture run into scratch with `check_precomp_output.cmake -DMODE=capture -DREFERENCE=<scratch>` (never the tracked reference, never `-DRECAPTURE=ON`), then `tools/format_precomp.sh` into scratch. The edit was then **reverted** (`git checkout -- src/precomp/precomp.cpp`, `precomp` rebuilt, `-L '^precomp$'` 2 of 2) so the staged Phase 6 tree is green with the old header; the patch is kept in the scratchpad (`precomp-depthfilter.patch`) for T097.
- (a) raw output against `tests/precomp/reference/stochasticPrimitives.raw.h`: **one line** (5): `-switch((grid->flags & RASTER_GLOBAL_MASK) | ((CRenderer::depthFilter == DEPTH_MID) << RASTER_HIGHBITS_SHIFT)) {` / `+switch((grid->flags & RASTER_GLOBAL_MASK) | ((hiderFrameValue().depthFilter == DEPTH_MID) << RASTER_HIGHBITS_SHIFT)) {`.
- (b) tracked form against `src/ri/hiders/stochasticPrimitives.h`: **one line** (24), the same token, clang-format 23.1.7 spacing (`switch ((grid->...`).
- sha256 of the regenerated tracked-form header: `0a49d25b7260449cbe8004523f2e5d4c0d3f437a507aca32570d39458f5ac004` (the current file and `tests/direct/fixtures/stochasticPrimitives.sha256`: `10ad7faa37257959563cfd5f5a91ead6be965784c3a79bebdaac0b8a5bc34961`). `D20_HookClassicInert` computes the same SHA-256 of the file's bytes (`gitest::sha256Hex`).
- Nothing was written under `src/ri/hiders/stochasticPrimitives.h`, `tests/precomp/reference/` or `tests/direct/fixtures/`.

### T096: the maintainer's approval

The maintainer approved the header change on 2026-12-21 ("yes, approve the 063 header change and accept both for 044"), relayed by the coordinator as covering exactly the three files and contents of the T096 report: `src/ri/hiders/stochasticPrimitives.h` line 24, `tests/precomp/reference/stochasticPrimitives.raw.h` line 5 and `tests/direct/fixtures/stochasticPrimitives.sha256` (`0a49d25b7260449cbe8004523f2e5d4c0d3f437a507aca32570d39458f5ac004`). No other reference is covered. The scratch files of the T095 run had been cleared from the scratchpad by the time of the go, so `precomp` was rebuilt with the same one-line edit and the capture and `format_precomp.sh` repeated: the two diffs (line 5 of the raw output, line 24 of the tracked form) and the sha256 `0a49d25b...c004` are **byte for byte those of the T096 report**.

### T097: the header installed, the red evidence

- `src/precomp/precomp.cpp:398` edited (the literal), `src/ri/hiders/stochasticPrimitives.h` replaced by the regenerated tracked form (`shasum -a 256` `0a49d25b7260449cbe8004523f2e5d4c0d3f437a507aca32570d39458f5ac004`), build exit 0.
- The `stochastic.cpp` `depthFilter` allowlist line deleted, header `(50)` to `(49)`; archcheck: `METRIC Hiders refs 78 (baseline 79) distinct 23 (baseline 24)`, TOTAL the same; the baseline rows are **78 / 23**; `-L architecture` 51 of 51.
- Red, before the raw reference and the hash were replaced (`ctest -R '^(D20_HookClassicInert|Precomp_OutputUnchanged)$'`, 2 of 2 failed):
  - `HookClassicInert: stochasticPrimitives.h 0a49d25b7260449cbe8004523f2e5d4c0d3f437a507aca32570d39458f5ac004 (fixture 10ad7faa37257959563cfd5f5a91ead6be965784c3a79bebdaac0b8a5bc34961)` then `FAIL .../tests/direct/test_d20_grids.cpp:143: check: !want.empty() && sum == want`;
  - `Precomp_OutputUnchanged: precomp's output (350922 bytes) differs from the reference (350915 bytes)`.
- Note: an earlier attempt of the same step ran its later commands after a failed `git apply` of a patch file that had not been written (the shell variable of the scratch directory was unset in the call that should have written it), so for one build the allowlist line was already deleted while the header was still the old one; `-L architecture` failed 50 of 51 on it, as it should. That state was never staged; the real step above followed.

### T098: the raw reference and the hash

`tests/precomp/reference/stochasticPrimitives.raw.h` replaced by the capture of the new `precomp` (scratch work directory; one line changed) and `tests/direct/fixtures/stochasticPrimitives.sha256` by `0a49d25b7260449cbe8004523f2e5d4c0d3f437a507aca32570d39458f5ac004  stochasticPrimitives.h` (the file's format kept). `git diff --stat f35d5193 -- tests/precomp/reference tests/direct/fixtures`: exactly those two files, 1 line each (`2 +-`).

### T099: green evidence

- Build exit 0. `^precomp$` 2 of 2; `-R '^D20_HookClassicInert$'` 1 of 1; `^direct$` 281 of 281; `^architecture$` 51 of 51.
- Text check of `src/ri/hiders/*.{cpp,h}` (lines naming `CRenderer::`): `stochastic.cpp` 29 references, `raytracer.cpp` 29, `reyes.cpp` 10, `compositor.cpp` 5, `photon.cpp` 5, `zbuffer.cpp` 1, `pixelFilter.h` 4, and comments only in `compositor.h` (2) and `hider.h` (1). Against the hand-off's counts (`raytracer.cpp` 28, `reyes.cpp` 9, `pixelFilter.h` 1) the difference is comments that name a member that did not move (`raytracer.cpp:94` `sampleDefaults`, `reyes.cpp:637` `inFrustrum`, `pixelFilter.h` 53, 60 and 64 `pixelFilterKernel`); none names a moved member and archcheck's own count (Hiders 78 references) is the figure of record. `reyes.h`, `trace.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `zbufferQuad.h`, `zbufferPoint.h` and `stochasticPrimitives.h` name none.
- Oracle against `base` with `--skip-slow` (the task text says `--check p6b`; the record is `base`): `--case t1 --filter non-raytrace`: `checked 845 renders (845 scenes, case t1) against base: 0 differing`; tsm scenes 2 renders, 0 differing; p2 scenes 5, 0 differing; `--case t4` over `scenes-t4.txt` 86 renders, 0 differing.

### T100: the early timing check (NOT a clean measurement)

`timing.py build-base build --repeat 3 --only camera-motion-huge-reyes motion-3-reyes csg-sphere-cube-difference-reyes-1600 --against oracle/timing-base-macos.json` (alternating base and new, `cpujob 063-p6-timing`, exit 1 because two verdicts say SLOWER). It was started at 81% idle with the lock free, and then **another session's work loaded the machine during the run**: the runs' loads were 4 to 62 and their idle 22 to 84% (the 80% gate was held at the start only). Medians (seconds), this session's base against the new build, with the verdicts the harness printed:

| Scene | thr | base median | new median | vs this session's base | vs recorded B-8 range |
|---|---|---|---|---|---|
| `csg-sphere-cube-difference-reyes-1600` | `-t:1` | 7.791 | 7.634 | faster than the base range | SLOWER ([7.0, 7.146]; this session's base is itself 7.791) |
| `csg-sphere-cube-difference-reyes-1600` | `-t:4` | 2.995 | 3.112 | SLOWER (one new run at 4.464 s, load 9.6, idle 79%) | SLOWER ([2.655, 2.993]) |
| `camera-motion-huge-reyes` | `-t:1` | 7.241 | 7.179 | faster | faster |
| `camera-motion-huge-reyes` | `-t:4` | 2.051 | 2.041 | within | faster |
| `motion-3-reyes` | `-t:1` | 5.525 | 5.675 | within | SLOWER ([5.251, 5.669]; runs at load 21 to 62) |
| `motion-3-reyes` | `-t:4` | 1.673 | 1.768 | within | SLOWER ([1.432, 1.563]; runs at load 52 to 62) |

The base build of this session is itself slower than the recorded B-8 range on three of the six rows (`csg-sphere-cube-difference-reyes-1600 -t:1` 7.791 against the recorded median 7.014; `motion-3-reyes` 5.525 and 1.673 against the recorded medians 5.330 and 1.483), so the comparison against the recorded range reads the machine, not the tree. Against this session's own base only `csg-sphere-cube-difference-reyes-1600 -t:4` is slower (+3.9% on the median, one outlier run). **This is not a valid timing result**; it was not repeated because the cpujob lock was held by another session's validation for the rest of the time. Reported to the coordinator as an open item: repeat the three scenes when the machine is idle (the Phase 7 gate is the real check).

### T101: the Phase 6 gate

Build and architecture 51 of 51 (G1/G2), the phase's labels and the oracle sets above green with red/green evidence (G3), the architecture mutation of T094 red then green (G4), the allowlist 49 lines and Hiders 78 references / 23 members, the baseline 78 / 23, and SC-002's check: the staged files are the Phase 6 allowed ones only (the stochastic sources and headers, `pixelFilter.h`, `precomp.cpp`, `stochasticPrimitives.h`, the one raw reference, the one hash, `allowlist.txt`, `metrics-baseline.txt`, `tasks.md`, `validation.md`), and of the references only the raw reference and the hash changed, one line each.

## Phase 7 (macOS)

### T104: the test design, approved

The design of `HiderFrame_MovedNames` and `HiderFrame_MovedNames_Fixture` was approved by the **coordinator** (not the maintainer), who holds the maintainer's delegation for new-test approvals of spec 063, with two conditions: whole identifiers (a name that is a prefix of a member that stays gives no hit, shown with one unseeded line in the fixture) and a fixture that fails for each of the four violations by itself, shown once. Both are met below. The design is the task text's, with these concrete choices only:
- the scan is `tests/architecture/check_hider_frame_moved_names.cmake` (`-DHIDERS_DIR`, `-DNAMES_FILE`, and `-DSRC_DIR` with `-DTESTS_DIR` for the slot rule), the list `hider_frame_moved_names.txt` (45 names, grouped by cluster);
- the fixture test is a driver, `run_hider_frame_moved_fixture.cmake` (as `run_fixture.cmake` drives archcheck), not a bare `WILL_FAIL`: it passes only if the scan fails, prints a `VIOLATION` line for each of the four seeded files and for no other, and counts exactly four offences in the five files of the fixture's `src/ri/hiders/`, so a scan that stops at its first offence fails it;
- the fixture's "copy of the generated header" is a trimmed copy (licence lines and the one switch line with the restored read; the real file is 350 KB);
- the slot rule reads every file under `src/` and `tests/` whatever its extension (about 4000 files, 1 s) and excludes `src/ri/hiders/hiderFrameValue.{h,cpp}` and `tests/architecture/`.

### T105: the files

`tests/architecture/hider_frame_moved_names.txt`, `check_hider_frame_moved_names.cmake`, `run_hider_frame_moved_fixture.cmake`, `fixtures/hider_frame_moved/` (`src/ri/hiders/` with `seeded_source.cpp`, `seeded_header.h`, `stochasticPrimitives.h` (trimmed copy), `unseeded.cpp` (`CRenderer::worldToNDC`, a member that stays and begins with the moved name `world`) and `hiderFrameValue.h` (the allowed file that names the slot); `src/ri/render/rogue.cpp` (the write of the slot); `tests/clean_test.cpp`), and the two tests registered in `tests/architecture/CMakeLists.txt` after `Geometry_NoHiderShadingNames` (label `architecture`, timeout 120 as theirs).

### T106: red on the starting tree

`git archive f35d5193 src/ri/hiders | tar -x -C <scratch>`, then the scan with `-DHIDERS_DIR=<scratch>/src/ri/hiders` (names only): exit 1, **433 offences in 56 files**, the 425 code references and the **8** comment hits: `pixelFilter.h`, `compositor.h`, `compositor.cpp` and `stochastic.cpp` five times (the lines of research R9, plus `stochastic.cpp:445`, which R9 had not counted). Per file: `stochastic.cpp` 141, `reyes.cpp` 134, `raytracer.cpp` 56, `reyes.h` 36, `zbuffer.cpp` 23, `photon.cpp` 12, `trace.cpp` 10, `stochasticQuad.h` 6, `zbufferQuad.h` 5, `stochasticPoint.h` 3, `compositor.cpp` 3, `zbufferPoint.h` 1, `stochasticPrimitives.h` 1, `pixelFilter.h` 1, `compositor.h` 1. (The 425 and the per-file numbers of the contract are archcheck's, which does not count comments: 141 against 136 in `stochastic.cpp` is the five comments.) R9 and the R9 row of `plan.md` said seven comments; they now say eight, and `contracts/tests.md` too.

### T107 and T108: mutations (each undone; `git diff` of the file clean afterwards)

| Mutation | `ctest -R '^HiderFrame_MovedNames$'` |
|---|---|
| `compositor.cpp:249`: `hiderFrameValue().clipMax` back to `CRenderer::clipMax` | failed: `VIOLATION src/ri/hiders/compositor.cpp:249: CRenderer::clipMax` |
| `reyes.h:78`: `hiderFrameValue().pixelLeft` back to `CRenderer::pixelLeft` | failed: `VIOLATION src/ri/hiders/reyes.h:78: CRenderer::pixelLeft` |
| `stochasticPrimitives.h:24`: `hiderFrameValue().depthFilter` back to `CRenderer::depthFilter` | failed: `VIOLATION src/ri/hiders/stochasticPrimitives.h:24: CRenderer::depthFilter` |
| `compositor.cpp:249`: a line `detail::hiderFrameSlot.clipMax = 0;` added | failed: `VIOLATION src/ri/hiders/compositor.cpp:249: hiderFrameSlot (only the three install functions of hiderFrameValue.cpp write it)` |

On the finished tree: `HiderFrame_MovedNames` and `HiderFrame_MovedNames_Fixture` pass, `-L architecture` is 53 of 53 (the 51 and the two new ones).

The fixture, each violation by itself (scratch copies of the fixture with only one seeded file left; exit 1 each, one `VIOLATION` line each): `seeded_source.cpp:5: CRenderer::clipMax`; `seeded_header.h:5: CRenderer::xBuckets`; `stochasticPrimitives.h:7: CRenderer::depthFilter`; `src/ri/render/rogue.cpp:3: hiderFrameSlot`. With all seeded files removed and the unseeded `CRenderer::worldToNDC` line, the allowed `hiderFrameValue.h` and the clean test left: exit 0 (`45 names, 2 file(s) ..., no offence`). An empty `HIDERS_DIR` ("no file under ...") and a missing name list ("NAMES_FILE does not exist") are errors (exit 1), also with no `-DNAMES_FILE` at all.

### T109: `DOMAIN_BOUNDARIES.md` DB-011

Tracking, Evidence (78 references in 7 files, 6 include files, the old "489 ... a raw grep counts 573" text replaced), Size (49 lines: 6 include, 43 link), a History entry for spec 063 (2026-12-21; 93 lines deleted, 142 to 49; metric 503 to 78, members 68 to 23). The entry stays Open. The allowlist block header `(49)` equals the DB-011 lines (`grep -c '^DB-011'`: 49).

### T111: the notes

`DEVNOTES_DETAILS/HIDER_FRAME.md` (new) and the spec's row in `DEVNOTES.md` (plus a "See Also" line). No link to the documentation site.

### T112: the baseline's comment and the hand-off check

`tests/architecture/metrics-baseline.txt` has the comment with research R10's table; its Hiders and TOTAL rows are **78 / 23**, as archcheck reports on the finished tree. The one-off comparison (a script, not a test) of the allowlist's DB-011 lines with the two tables of `contracts/allowlist-and-handoff.md`:

```
link: table 43 allowlist 43 equal True
include: table 6 allowlist 6 equal True
```

### T110: the CLAUDE.md draft (applied by the coordinator, 2026-12-21, under FR-015)

**Not applied by the agent.** To be applied to the worktree copy only, by the maintainer or by the coordinator with the maintainer's authority, and announced to the other sessions after the commit. No change to "Spec-kit agent rules". One line for the Architecture section (after "Hider and integrator registries, the Transport domain"), and the next gotcha:

> ### The hiders' frame value (spec 063)
>
> The hiders read 45 former `CRenderer` statics through `hiderFrameValue()` (`src/ri/hiders/hiderFrameValue.{h,cpp}`; 38 members) and `frameParams()` (7), never through `CRenderer::`. `HiderFrame_MovedNames` (`-L architecture`) fails on a `CRenderer::<name>` for any of the 45 names of `tests/architecture/hider_frame_moved_names.txt` in any file of `src/ri/hiders/`, comments included. See `DEVNOTES_DETAILS/HIDER_FRAME.md` and gotcha 58.

> 58. **The hiders' frame value: a per-frame, immutable copy of the options, installed by the renderer core (spec 063, GitHub #344).** `CHiderFrameValue` (`src/ri/hiders/hiderFrameValue.h`, a trivially copyable aggregate in the global namespace) holds 35 early members (the options and raster window, the bucket grid, the scene pointers) and 3 late ones (`worldBmin`, `worldBmax`, `allLights`); `hiderFrameValue()` is an inline accessor that never returns null (all zero outside a frame). It is installed by `beginHiderFrame()` in `CRenderer::beginFrame()` directly after `beginFrameParams()` (so after `beginDisplays()`, which writes the last of the early members, and before the first hider is built; a refused and an aborted frame install it too), completed by `completeHiderFrame()` in `renderFrame()` after the emitter resolve, and cleared by `endHiderFrame()` in `endFrame()` on every path; the three functions are the only writers of `detail::hiderFrameSlot` (`HiderFrame_MovedNames` fails on any other file naming it). The value is installed while the hiders are destroyed, so a destructor may read it (`HiderFrame_Lifetime`). **The `CRenderer` statics stay** (the renderer core and the other domains read them; the value is a copy): a change to one of the 45 must also change its copy, and `HiderFrame_EqualsCore` compares them at the constructor, `prepareToRender()`, the loop and the destructor. Seven more moved members (`pixelXsamples`/`pixelYsamples` as `fp.sampling.nx`/`ny`, `imagePlane`, `invImagePlane`, `dSampledx`, `dSampledy`, `projection`) are read from `FrameParams` through a `const openrender::FrameParams &fp` bound once per function or grid, never inside a per-vertex or per-sample loop (gotcha 26: keep each expression, operand order, cast and number of reads). Where `-Wbitwise-instead-of-logical` fires on an opacity chain of `|` (an inline call is not a static load to the compiler), cast the first operand, `(int)(...) | (...)`. What the value does **not** hold, and spec 064 inherits: the film's channel layout (`sampleDefaults`, `compChannelOrder`, `nonCompChannelOrder`, `sampleOrder`, `numExtra*Channels`), the pixel filter, work dispatch and commit (`CJob`, `dispatchJob`, `commit`), the `-P:N` send, the deep-shadow output and `raytracingFlags` (two writes stay on the static); DB-011 stays Open with 49 allowlist lines. `libRIBVector` holds its own slot, never installed and never read. The generated `stochasticPrimitives.h` writes `hiderFrameValue().depthFilter` (its source is `src/precomp/precomp.cpp:398`; the raw reference and the hash in `tests/direct/fixtures` moved with it, approved). No image, file or hash changed (the byte oracle). Tests: `-L '^hider_frame$'` and the two `HiderFrame_MovedNames*` of `-L architecture`.

### T113: the timing gate is NOT run (open)

The gate needs the lock free and at least 80% CPU idle in a 3 s `top -l 2` sample. `cpujob --status` said `free`, but the machine was never idle for this agent: about 25 minutes of samples every 24 s (a script requiring two consecutive samples at 80% or more) read between 2% and 78% idle, mostly 20 to 65%. The load was not a job of this agent or a cpujob holder; `ps` showed system daemons (`fileproviderd` at 134% CPU, `spindump`, `ScreenTimeAgent`, `deleted`), the terminal app and a sync client. No scene was timed and no figure is claimed; nothing was judged on a loaded machine. **T113 stays open.** It is to be run alone, as `~/.claude/bin/cpujob 063-timing-final python3 -I specs/063-hider-frame-value/tools/timing.py build-base build --repeat 3 --against specs/063-hider-frame-value/oracle/timing-base-macos.json --out specs/063-hider-frame-value/oracle/timing-final-macos.json`, when the machine is idle (the usual instructions: check idle again after each scene and re-run one that ran loaded; a scene outside the spread on an idle machine is a stop). `build` is at the Phase 6 source plus Phase 7's documents and the new tests, which change no compiled hider code. T100 is closed as superseded by T113 (the coordinator allowed it; its unclean Phase 6 figures stay above).

### T114: the consistency pass

- SC-003: `grep -c '^DB-011' tests/architecture/allowlist.txt` = **49**; of them `include` lines = **6** (the allowlist block header says `(49)`); the 43 link lines and 6 include lines equal the two tables of `contracts/allowlist-and-handoff.md` (T112).
- SC-004 and SC-008: archcheck (`Architecture_DomainBoundaries`, `-V`): `METRIC Hiders refs 78 (baseline 78) distinct 23 (baseline 23)`, `TOTAL refs 78 (baseline 78) distinct 23 (baseline 23)`, the other rows 0; no warning. DB-011's text, the allowlist header, the baseline's comment and `HIDER_FRAME.md` all say 49 lines (6 include, 43 link), 78 references in 7 files, 23 members, 503 to 78 and 68 to 23.
- SC-005: the seven files and archcheck's counts (code references; `grep -o` counts comments too, 78 in code): `stochastic.cpp` 29, `raytracer.cpp` 28, `reyes.cpp` 9, `compositor.cpp` 5, `photon.cpp` 5, `zbuffer.cpp` 1, `pixelFilter.h` 1 = 78 (the sum is archcheck's); no other file of `src/ri/hiders/` names `CRenderer::` in code (`compositor.h`, `hider.h` hold comment text only, which the scan's name list does not flag because the names there are not moved ones).
- FR-012: `hiderAbi.h` and `OR_HIDER_ABI_VERSION` (2.0.0) are unchanged; no version step anywhere.
- FR-018: `grep -n -i 'after the merge\|merge commit'` over `HIDER_FRAME.md`, `DOMAIN_BOUNDARIES.md` and `DEVNOTES.md`: the only lines are the existing `DOMAIN_BOUNDARIES.md:15` (the process rule) and `:306` ("#25 is closed after the merge", spec 022's text); none was added by this spec (`git diff` shows none). No task depends on the merge.
- SC-002: `git diff --stat f35d5193 -- tests/precomp/reference tests/direct/fixtures`: **only** `tests/precomp/reference/stochasticPrimitives.raw.h` (1 line) and `tests/direct/fixtures/stochasticPrimitives.sha256` (1 line), the two approved files. No threshold was widened and no test disabled in this phase.
- Every ticked task of Phase 7 has its evidence above; T100 is closed as superseded and T113 is open.
- PR body: `Closes #344` is the only closing line. The lookup (`gh issue list --search "Spec 063"`, and `#344` read) finds #344, "Spec 063: hider frame value ... (DB-011, part 1)" (open) and nothing else the spec closes: #345 (spec 064) is open and stays open (DB-011 resolves there), #412 (the photon hider emits from lights of earlier frames) and #413 (the `tsm` output differs between runs at `-t:4`) are found issues the spec records and does not fix. Nothing was changed on GitHub.

### T115: the Phase 7 gate

- G1: `cpujob 063-p7-gate cmake --build build --config Release -j4`: exit 0, nothing to rebuild beyond the documents.
- G2: `ctest -L '^hider_frame$'`: 100% passed, 3 of 3.
- G3: `ctest -L architecture`: **100% passed, 53 of 53**, including `HiderFrame_MovedNames` and `HiderFrame_MovedNames_Fixture`.
- G4: failing set equals the starting tree's: nothing outside the two labels was run (the everyday suite runs in CI).
- G5: everything staged with `git add`; nothing committed. `CLAUDE.md` was not edited by the agent (the draft is above).

## Phase 8: converge validation (macOS and Linux)

Starting point: the merge commit `5e475c52` (master `ad02c752` merged into the branch; CI `Master gate` run 50918830985 green on macOS and Linux). Master moved again to `fe71e4ca` (PR #429) afterwards: see "The base moved again" below, which gives the current oracle base and macOS results. Phase 7 staged and uncommitted on top of it.

### The new base (the starting tree moved)

Master's #404 (the JIT fresnel fix, `.slo` bytes), the RIB lexer and the #403 passes moved after Phase 1, so the Phase 1 base, a build of `f35d5193`, no longer describes the starting point of what is merged. **The starting tree for the converge runs is master `ad02c752`**, built and recorded again:

- **macOS**: a detached worktree of `ad02c752` (`git worktree add --detach <worktree dir> ad02c752`, a sibling of this worktree; the old `build-base` was deleted first, 738 MB, because its source directory was this worktree: it was never to be rebuilt in place). `cmake -B build -S .` then `cmake --build build --config Release -j4` through `cpujob`, exit 0 (the vcpkg toolchain and installed tree of the 063 build; 737 MB). `orender` hash `5f36148386005835`. The record is `oracle/base-macos.json` / `base-macos.txt`: **t1 1297 scenes, 1420 files; t4 86 scenes, 136 files (`--twice`: every render twice, identical, no scene left out); p2 5 scenes, 7 files (`--twice`)**, the scenes with a non-zero status the same 28 as before (they are about the scene's environment, not the hiders).
- **Linux**: R had no `build-base` any more and the Phase 1 base was recorded from a tree that no longer exists on the host, so a separate source tree of `ad02c752` was made inside the 063 tree on the host (`git archive ad02c752` extracted there, never touching the synced tree) and built at `-j2` through the host's `cpujob` (exit 0). `orender` hash `4923b81b5a5204d5`. The record is `oracle/base-linux.json` / `base-linux.txt` (copied back): t1 1297 scenes, 1420 files; t4 86, 136 (`tsm-mixed.rib` is left out of t4 by `--twice` on Linux as before: `base-t4-linux-leftout.txt`, GitHub #413); p2 5, 7.
- **The Phase 1 records are kept, not replaced**: `oracle/base-f35d5193-{macos,linux}.{json,txt}`, `base-f35d5193-t4-{macos,linux}-leftout.txt` and `timing-base-f35d5193-macos.json` (renamed with `git mv`; every phase's `--check base` between Phase 2 and Phase 7 was against those, and the text of those phases still says `base`).
- **What moved between the two bases** (`oracle.py --diff base-f35d5193 base`, and the same comparison of the Linux records by file hash): macOS **3 scenes of 1297** and Linux the same 3: `volume-interior-fog-glass-sphere-{raytrace,reyes,zbuffer}-slo.tif`, the three `.slo` glass scenes that bind the fresnel shader #404 changed. t4 and p2: 0 on both platforms. Nothing else on master changed an image the oracle covers.
- The failing sets the converge runs compare against (B-7, B-9): the nightly-only tests and the sweep were not run on the new base, because the finished tree had **no failure in either on either platform**, so there is nothing to compare (the repeat on the base is only for a failing test).

### The base moved again: master `fe71e4ca` (PR #429, GitHub #155)

After the runs below, master moved to `fe71e4ca` (PR #429, orthographic depth of field: `circleOfConfusion` has an orthographic branch in `src/ri/state/camera.h`, `src/ri/hiders/reyesLensBounds.h` has the `+inf` `zMax` and NaN guards, and the orthographic aperture override of `src/ri/render/renderer.cpp` is removed), and the coordinator merged it into the branch (`4967ef48`, clean; CI re-running). **The starting tree of the byte oracle is therefore `fe71e4ca`, not `ad02c752`.** Everything below that says "the new base" or `ad02c752` was true for the merge commit `5e475c52` / `cb73bece`; the oracle rows are superseded by this section, which gives the current ones.

- **macOS**: the base worktree was moved (`git worktree move`, `063-base-ad02c752` to `063-base-fe71e4ca`) and checked out detached at `fe71e4ca`. A moved tree cannot be built incrementally (its `CMakeCache.txt` names the old directory: `CMake Error: The current CMakeCache.txt directory ... is different`), so its `build` was removed and configured and built again (`cmake -B build -S .`, `cmake --build build --config Release -j4`, through `cpujob`, exit 0). The 063 tree was built at `4967ef48` (`cpujob`, `-j4`, exit 0). `orender` sha256 (first 16 hex): base **`6cc0c8846448a4df`**, finished tree **`c65a628b07cf8ebc`**.
- **Records**: the `ad02c752` base records are kept as `oracle/base-ad02c752-{macos,linux}.{json,txt}`, `oracle/base-ad02c752-t4-linux-leftout.txt` and the old result summary `oracle/final-ad02c752-macos.txt` (all with `git mv`; the Phase 1 base is still `oracle/base-f35d5193-*`). The new macOS base is `oracle/base-macos.{json,txt}`: **t1 1297 scenes, 1420 files; t4 86 scenes, 136 files (`--twice`, none left out); p2 5 scenes, 7 files (`--twice`)**; 28 t1 scenes with a non-zero status, the same as before.
- **What moved between the bases** (`oracle.py --diff base-ad02c752 base`): **0 scenes** in every case. #429 changes no image the oracle's scene set covers: its scene globs (`examples/rib/*.rib`, `examples/rib/tests/*.rib`, ...) do not reach `examples/rib/tests/parity/`, where #429 added ten `dof-ortho-*` scenes.
- **Supplementary check of those scenes** (not an oracle case and not in the globs; label `ortho429`, `oracle/ortho429-macos.{json,txt}`): `--scenes` over the ten `dof-ortho-*` scenes and the four existing `parity/dof*` scenes (`dof-raytrace`, `dof-reyes`, `dof-motion-raytrace`, `dof-motion-reyes`), rendered at `fe71e4ca` and at `4967ef48`: **14 scenes, 0 differing at `-t:1` and 0 differing at `-t:4`** (`--twice` at the base: none left out). Hiders read `fp.aperture` from `FrameParams` (063 moves no lens value), so the merge has no textual or semantic overlap with #429; this check is the evidence.
- **macOS results against the `fe71e4ca` base** (`oracle.py --build build --check base`, `cpujob`, `--jobs 2` for t1 and `--jobs 1` for t4 and p2): **t1 1297 renders, 0 differing; t4 86, 0 differing; p2 5, 0 differing** (`oracle/final-macos.txt`; t1 took 886 s on an idle machine). `ctest --test-dir build -L architecture`: **53 of 53 passed** (`HiderFrame_MovedNames`, `HiderFrame_MovedNames_Fixture` included), `METRIC Hiders refs 78 (baseline 78) distinct 23 (baseline 23)`, `TOTAL` the same; `ctest --test-dir build -L '^hider_frame$'`: **3 of 3 passed**.
- **Linux** (the Linux validation host, GCC 13; every job through the host's `cpujob` at `-j2`, `/home` never below 7.6 GB free): the source tree of the base (`base-src` of the validation tree) was moved to `fe71e4ca` by exporting that commit (`git archive`) and syncing it with `rsync --checksum` (32 files changed; its `build` kept), the validation tree was re-synced to `4967ef48` plus the staged records with `tools/sync_linux.sh` (9619 files verified), and both were built at `-j2` (exit 0 each; 355 of 356 objects of `src/ri` and `src/libshader` of the base were rebuilt, so the base is not stale). The `orender` sha256 is `4923b81b5a5204d5` for both: it is a 35 KB front end whose code is in the shared libraries, so the hash identifies the executable, not the code. The new base is `oracle/base-linux.{json,txt}`: **t1 1297 scenes, 1420 files; t4 86 scenes, 136 files (`--twice`, none left out; `tsm-mixed.rib` is excluded from t4 by `oracle/excluded-scenes.txt`, GitHub #413); p2 5 scenes, 7 files (`--twice`)**, 28 t1 scenes with a non-zero status (the same as before). Against it: **t1 1297 renders, 0 differing; t4 86, 0 differing; p2 5, 0 differing** (`oracle/final-linux.txt`; t1 took 794 s). The supplementary check of the 14 `parity/dof*` scenes (`oracle/ortho429-linux.{json,txt}`): **0 differing at `-t:1` and at `-t:4`**. `ctest -L architecture`: **53 of 53 passed**, archcheck `Hiders refs 78 (baseline 78) distinct 23 (baseline 23)`, `TOTAL` the same; `ctest -L '^hider_frame$'`: **3 of 3 passed**.
- **The end-of-converge checks on `4967ef48`** (the final tree, which includes #429), one platform's chain at a time on each machine: the tests of `tests/ci/nightly-only.txt` (18 names): **macOS 18 of 18 passed** (295.1 s), **Linux 18 of 18 passed** (359.7 s); the determinism sweep `-L '^determinism-sweep$' -j2`: **macOS 1067 of 1067 passed** (1063.2 s), **Linux 1067 of 1067 passed** in one run (1162.5 s; `CPUJOB_TIMEOUT=5400`, the earlier three slices are no longer needed). Records: `oracle/{nightly,sweep}-final-{macos,linux}.txt`; the same records for the merge commit `cb73bece` (the section's earlier runs) are kept as `oracle/{nightly,sweep}-final-cb73bece-{macos,linux}.txt`. #429 added no sweep entry (1067 before and after). No failing set, so no repeat on a base.
- **The rows of the tables below** (T120 to T125) are for the merge commit `5e475c52` / `cb73bece` against the `ad02c752` base; the rows of this section replace them for the oracle, the labels, the nightly-only tests and the sweep.

### T122 and T124: the byte oracle, every case, finished tree against the new base

`oracle.py --build build --check base --case <c> --resume ...` through `cpujob`, `--jobs 2` (t1) and `--jobs 1` (t4, p2):

| Platform | t1 (`-t:1`) | t4 (`-t:4`) | p2 (`-P:2`) |
|---|---|---|---|
| macOS | 1297 renders (1297 scenes), **0 differing** | 86 renders (86 scenes), **0 differing** | 5 renders (5 scenes), **0 differing** |
| Linux | 1297 renders (1297 scenes), **0 differing** | 86 renders (86 scenes), **0 differing** | 5 renders (5 scenes), **0 differing** |

The six slow `tests/direct` scenes are rendered here (no `--skip-slow`); t1 on macOS took 1066 s. **Excluded scenes** (`oracle/excluded-scenes.txt`, unchanged): `tests/gi_determinism/scenes/miss-probe.rib` and `miss-probe-slo.rib` at t4 (a fixture file the GI test makes: exit 255; rendered in t1 with their status recorded), and `specs/063-hider-frame-value/tools/scenes/tsm-mixed.rib` at t4 (not stable at `-t:4`, GitHub #413; verified by t1 and p2). Records: `oracle/final-macos.txt`, `oracle/final-linux.txt`.

### T120 and T124: the nightly-only tests

`tests/ci/nightly-only.txt` now lists **18** names (the task text said 22; the file moved on master), taken from the file by the task's command. `ctest -R '^(names)$' -j2 --output-on-failure`: **macOS 18 of 18 passed** (345.8 s), **Linux 18 of 18 passed** (392.0 s). No failing set, so no repeat on a base. Records: `oracle/nightly-final-{macos,linux}.txt`.

### T121 and T124: the determinism sweep

`ctest -L '^determinism-sweep$' -j2`, **1067 tests** (the sweep grew with master): **macOS 1067 of 1067 passed** in one run (1088 s); **Linux 1067 of 1067 passed**, in three slices by family prefix (428 + 262 + 377; 691 s, 201 s, 321 s). Records: `oracle/sweep-final-{macos,linux}.txt`.

### T123: the ThreadSanitizer run (approved by the maintainer)

A separate tree `build-tsan` (`cmake -B build-tsan -S . -DOPENRENDER_TSAN=ON`, which sets `OPENRENDER_ENABLE_JIT=OFF`), built at `-j4` through `cpujob` (exit 0), `ctest --test-dir build-tsan -L '^hider_frame$' -j2`: **3 of 3 passed** (`HiderFrame_Default`, `HiderFrame_EqualsCore`, `HiderFrame_Lifetime`), **no `ThreadSanitizer` report** in the output. This is evidence of the ordering the install argues for (R3), not a claim that the code is race-free: the three tests install and read the value from a single thread plus the lifetime paths. `build-tsan` was deleted afterwards (disk).

### The architecture label on the merged tree

`ctest -L architecture` on the merged tree (`5e475c52` plus the staged Phase 7): **macOS 53 of 53**, **Linux 53 of 53**; `ctest -L '^hider_frame$'`: macOS 3 of 3, Linux 3 of 3. archcheck on both: `METRIC Hiders refs 78 (baseline 78) distinct 23 (baseline 23)`, `TOTAL refs 78 (baseline 78) distinct 23 (baseline 23)`, no warning.

### T125: SC-001 to SC-008, each with its evidence

| SC | Result | Evidence |
|---|---|---|
| SC-001 zero differing bytes, both platforms, `-P:N`, deep-shadow and photon scenes | met: 0 differing in t1 (1297 scenes), t4 (86) and p2 (5) on macOS and on Linux, against a base built from master `ad02c752` | "T122 and T124" above; `oracle/final-{macos,linux}.txt`; the deep-shadow and photon scenes are in t1, `tsm-mixed.rib` in p2 (`-P:2`), `--filter photon` in each phase's check |
| SC-002 the failing sets equal the starting tree's; no threshold widened, no test disabled, no reference re-captured but the two approved | met: the `Master gate` of the merge commit is green on both platforms (run 50918830985); the nightly-only tests 18 of 18 and the sweep 1067 of 1067 pass on both, so the failing set is empty; `git diff ad02c752 -- tests/precomp/reference tests/direct/fixtures` shows only `stochasticPrimitives.raw.h` and `stochasticPrimitives.sha256`, 1 line each | the runs above; no file under `tests/` other than the new tests, their CMake registration, `allowlist.txt` and `metrics-baseline.txt` differs from master except those two |
| SC-003 DB-011 142 to 49 (43 link, 6 include) | met | `grep -c '^DB-011' tests/architecture/allowlist.txt` is 49, `include` 6; the mechanical comparison with `contracts/allowlist-and-handoff.md` (T112) |
| SC-004 Hiders metric 503 to 78, the baseline replaced and accounted for | met | archcheck above (78 / 23 on both platforms); the baseline's comment holds R10's table |
| SC-005 seven files still name `CRenderer::` | met | Phase 7 T114: `stochastic.cpp` 29, `raytracer.cpp` 28, `reyes.cpp` 9, `compositor.cpp` 5, `photon.cpp` 5, `zbuffer.cpp` 1, `pixelFilter.h` 1 = 78; `HiderFrame_MovedNames` passes on both platforms |
| SC-006 no slower than the starting tree's spread | **not shown: T113 is open.** One scene of nine ran clean and is within the base range; six ran only on a loaded machine and are not judged; two (`motion-3-reyes`, `cell-perf-displaced-raytrace`) were never timed | "T113" below |
| SC-007 each field equals its static; default and lifetime tests; each new test red on a broken change; the scan fails on a restored read | met | `-L '^hider_frame$'` 3 of 3 on both platforms and under TSAN; red evidence in Phases 2 to 7 (`HiderFrame_*` red runs, the scan's 433 offences on `f35d5193`, its four mutations) |
| SC-008 `-L architecture` green on both platforms; DB-011, the allowlist header and the baseline agree with archcheck | met | 53 of 53 on both; the four records agree (Phase 7, T114) |

### T113: the timing gate (OPEN: the machine was not idle)

The gate is run against the new base (this session's `ad02c752` build, `<base worktree>/build`, against `build`), the two builds alternately in one session, three runs each, at `-t:1` and `-t:4`. **The recorded B-8 range (`oracle/timing-base-f35d5193-macos.json`) came from the old base (`f35d5193`) and no longer applies**: each scene is judged against this session's own base runs only. The rules were the coordinator's: lock free, a 3 s `top -l 2` sample at least 80% idle before every run, the sample read again after each scene, a scene with any run taken below 80% idle repeated and never judged.

A driver (kept in the scratch area, not part of the repository) ran the scenes one by one, up to 12 attempts of about a minute each per scene, and accepted a scene only if the idle sample before each of its 12 runs and the one after it were all at least 80%. Other sessions' work (a render and oracle of another spec holding the `cpujob` lock for 45 minutes at a time, system daemons) kept the machine at 20 to 80% idle for the whole 2 hours of the attempts.

| Scene | Outcome |
|---|---|
| `timing-photon` | **ACCEPTED**, attempt 4: the idle before every run was 81.9% to 85.3% (load at most 4.4). `-t:1`: base median 8.556 s (min 8.482, spread 2.167), new 8.470 s (min 8.288, spread 1.496): faster than the base range. `-t:4`: base 7.822 s (min 7.656, spread 2.784), new 8.101 s (min 7.636, spread 2.177): **within the base range**. No slower than the starting tree. |
| `csg-sphere-cube-difference-reyes-1600`, `camera-motion-huge-reyes`, `csg-sphere-cube-difference-zbuffer-1600`, `csg-open-quadric-caps-zbuffer`, `teapot-motion-raytrace`, `csg-sphere-cube-difference-raytrace-1600` | **not judged**: after 12 attempts each, at least one of the 12 runs of the last attempt was taken between 34% and 80% idle (`oracle/timing-final-macos.json` holds that last, loaded attempt: its `idle` field per run says so). The medians of that attempt (new against base, seconds, `-t:1` / `-t:4`) are given for the record and are not a result: reyes-1600 7.394 vs 7.408 / 2.991 vs 2.999; camera-motion-huge 7.548 vs 7.135 / 2.062 vs 2.056; zbuffer-1600 6.323 vs 6.374 / 2.468 vs 2.591; open-quadric-caps 3.809 vs 3.970 / 1.932 vs 1.925; teapot-motion 38.892 vs 44.294 / 17.344 vs 16.898; raytrace-1600 8.332 vs 8.341 / 2.950 vs 2.835 |
| `motion-3-reyes`, `cell-perf-displaced-raytrace` | **never timed**: the idle sample before every one of the 12 attempts was below 80%, so no run was started (they have no entry in the JSON) |

No scene is outside this session's base spread on an idle machine (the one clean scene is inside it), so no stop is raised, but **SC-006 is not shown for eight of the nine scenes and T113 stays open**. To finish it: on an idle machine (no other session rendering), `cpujob 063-timing-final python3 -I specs/063-hider-frame-value/tools/timing.py <base worktree>/build build --repeat 3 --only <the eight scenes> --out specs/063-hider-frame-value/oracle/timing-final-macos.json`, a scene at a time. The base worktree and its build are left in place for that. T100 was closed as superseded by T113 in Phase 7; it is therefore not shown either.

### T113: the timing gate, second attempt (idle machine, one scene at a time; one scene OUTSIDE the recorded spread)

Run by the coordinator on an idle machine, one scene at a time: `timing.py <base worktree>/build build --repeat 3 --against oracle/timing-base-f35d5193-macos.json --out oracle/timing-final-macos.json`, the base build (master `fe71e4ca`) and the branch build (the branch before this merge, HEAD `4967ef48`) alternating, three runs each at `-t:1` and `-t:4`. The branch build is the tree **before** the merge of master `5c30db09`; this attempt does not time the merge. The full log (load and idle before each run) is the coordinator's scratch file `063-timing2.log`; `oracle/timing-final-macos.json` holds the runs. Times in seconds: median (spread = max - min) of three runs. "T019" is the recorded range of `oracle/timing-base-f35d5193-macos.json` (median-spread the rule of T113 names); "session base" is the interleaved base of this session. The rule (Q6, SC-006) is: the branch median lies within the starting tree's spread.

| Scene | thr | base median (spread) | branch median (spread) | T019 range | vs T019 | vs session base | clean? (lowest idle, highest load) |
|---|---|---|---|---|---|---|---|
| `csg-sphere-cube-difference-reyes-1600` | 1 | 7.023 (0.176) | 7.121 (0.039) | 7.000 to 7.146 | within | within | yes (86.5%, 2.5) |
| | 4 | 2.680 (0.114) | 2.668 (0.024) | 2.655 to 2.993 | within | faster | yes (84.2%, 3.2) |
| `camera-motion-huge-reyes` | 1 | 7.349 (0.504) | 7.293 (0.262) | 7.187 to 7.394 | within | within | the branch runs yes; one base run 52.8% idle (it is the base's fastest, 7.018, so the base spread is wider than clean) |
| | 4 | 1.902 (0.108) | 1.902 (0.045) | 2.117 to 2.263 | faster | within | yes (84.4%, 3.1) |
| `motion-3-reyes` | 1 | 5.319 (0.328) | 5.310 (0.263) | 5.251 to 5.669 | within | within | yes (83.4%, 1.7) |
| | 4 | 1.429 (0.141) | 1.517 (0.179) | 1.432 to 1.563 | within | within | yes (86.3%, 1.8) |
| `csg-sphere-cube-difference-zbuffer-1600` | 1 | 6.198 (0.179) | 6.148 (0.077) | 6.057 to 6.165 | within | faster | yes (84.9%, 1.9) |
| | 4 | 2.467 (0.195) | 2.436 (0.101) | 2.581 to 2.678 | faster | within | **no**: 3 of 6 runs at 65.6% to 75.2% idle |
| `csg-open-quadric-caps-zbuffer` | 1 | 3.497 (0.091) | 3.489 (0.175) | 3.410 to 3.558 | within | within | yes (82.3%, 1.6) |
| | 4 | 1.827 (0.101) | **1.862** (0.213) | **1.796 to 1.832** | **OUTSIDE (slower, by 0.030 s = 1.6% over the range's top)** | within | yes (87.6%, 1.9) |
| `teapot-motion-raytrace` | 1 | 38.799 (0.365) | 38.806 (0.355) | 37.829 to 39.303 | within | within | yes (80.6%, 2.4) |
| | 4 | 11.528 (0.305) | 11.460 (0.110) | 11.680 to 11.900 | faster | within | one branch run at 67.5% idle, load 4.72 (its time, 11.460, is the median) |
| `csg-sphere-cube-difference-raytrace-1600` | 1 | 7.939 (0.452) | 7.868 (0.355) | 7.850 to 7.967 | within | within | yes (85.6%, 2.1) |
| | 4 | 2.694 (0.083) | 2.531 (0.192) | 2.554 to 2.667 | faster | faster | yes (82.5%, 2.3) |
| `cell-perf-displaced-raytrace` | 1 | 6.103 (0.411) | 6.070 (0.494) | 5.924 to 6.084 | within | within | yes (83.3%, 1.8) |
| | 4 | 1.641 (0.100) | 1.647 (0.022) | 1.660 to 1.678 | faster | within | yes (85.4%, 2.9) |
| `timing-photon` | 1 | 7.522 (0.641) | 7.278 (0.174) | 8.223 to 9.031 | faster | within | no: one base run at 75.8% idle |
| | 4 | 7.111 (1.268) | 6.355 (0.651) | 6.583 to 7.344 | faster | faster | **no**: 4 of 6 runs at 52.9% to 73.6% idle, load up to 6.4 |

Load: `top`'s load average includes the render's own threads, so 2.5 to 4 at `-t:4` is mostly the run itself; the idle sample taken before each run is the judge. 98 of the 108 runs were taken at 80% idle or more; the other 10 are the ones named above (`camera-motion-huge-reyes -t:1` 1 base run, `zbuffer-1600 -t:4` 3, `teapot-motion-raytrace -t:4` 1, `timing-photon -t:1` 1 and `-t:4` 4).

**Verdict, as the rule of T113 reads.** 17 of 18 scene/thread cells have the branch median within the T019 range or faster. **One cell is outside it: `csg-open-quadric-caps-zbuffer` at `-t:4`**, branch median 1.862 s against a recorded range of 1.796 to 1.832 s. That run was clean (every idle sample 87.6% to 91.0%, load at most 1.9). Two things bear on it, and neither is an explanation of the number: (a) against this session's own interleaved base it is **within** the base range (base runs 1.788, 1.889 and 1.827; branch runs 1.862, 1.688 and 1.901: the branch has both the fastest and the slowest run of the six, the spread of the scene at this length is 0.1 to 0.2 s), and (b) the recorded T019 ranges come from the old base `f35d5193` and do not reproduce for the current base in five other cells (`camera-motion-huge-reyes -t:4`, `zbuffer-1600 -t:4`, `teapot-motion-raytrace -t:4`, `timing-photon -t:1` the base itself is faster than the recorded range, `raytrace-1600 -t:4` slower). The rule nevertheless says a scene outside the spread is a defect to find, so **T113 stays open** and the scene is reported to the coordinator (stop and ask): the next step proposed is a longer alternating run of this one scene (for example `--repeat 7`, both thread counts) and, if it persists, a look at the generated code of the zbuffer hot loops (`zbufferQuad.h`, `zbuffer.cpp`: the `fp` bindings 063 changed there) before anything else.

**Re-runs needed for a clean judgement** (none changes a verdict by its figures, which are far from their edges): `csg-sphere-cube-difference-zbuffer-1600 -t:4`, `timing-photon` (both thread counts), `teapot-motion-raytrace -t:4` (one run), `camera-motion-huge-reyes -t:1` (the base's low run). The merge of master `5c30db09` (below) is not covered by these timings.

### The merge of master `5c30db09` (T126 and the labels on the merged tree)

`git merge --no-commit origin/master` into `4967ef48` (master moved from `fe71e4ca`: #457 cell shading traces only from quads holding a camera hit, #467 `time` on a shutter of any length (GitHub #107), #447 the version scheme, #442, #427, #433 and docs): clean, no conflict, **no edit of any existing test or reference was needed** (the merge staged master's 193 files unchanged; the 063 files staged before it are unchanged except this file, `tasks.md` and the new `oracle/timing-final-macos.json`). Not committed. (A merge refuses a dirty index, so the staged files were recorded with `git write-tree`, the index was reset, the merge was made and `git add -A specs/063-hider-frame-value` staged them again; the result was compared with the recorded tree: only `timing-final-macos.json` is new.)

**Semantic read.** The files master changed in the code 063 touches are `src/ri/hiders/cellShading.{h,cpp}`, `gridShading.cpp` and `hider.h` (#457), `src/libshader/shading/shading.{h,cpp}`, `rendererServices.h` (#457 and #467) and `src/ri/render/rendererNetwork.cpp` (#427). 063 changed none of those files (`git diff fe71e4ca 4967ef48 --stat -- src` lists `compositor`, `photon`, `raytracer`, `reyes`, `stochastic*`, `zbuffer*`, `trace.cpp`, `pixelFilter.h`, `hiderFrameValue.*`, `renderer.cpp`, `rendererFrame.*`, `precomp.cpp`). #457's new code in the hiders (`CCellShader::ensure` with corner masks, `gridTraceSuppress`, `lastTraceSuppressed`, `lastMaskSensitive`, `CHider` members) names no `CRenderer::` static and no moved name, and reads `hider.integratorRenders()` and the shading state only; #467 changes how Shading derives `time` from `dtime` and no hider reads `invShutterTime`. So the two sets of changes are independent in the text and in the data they read. What they share is a behaviour, not a line: 063's byte-identity claim (SC-001) was measured against a base without #457 and #467, and those two change images (below).

**Results on the merged tree** (`cmake --build build --config Release -j4` through `cpujob`, exit 0, twice: once for the merge, once after the marker):
- `ctest -L '^hider_frame$|^version$|^architecture$|cellshading|^hiders$|^registry$' -j4`: **232 of 232 passed** (`HiderFrame_Default`, `_EqualsCore`, `_Lifetime`, `_MovedNames`, `_MovedNames_Fixture`; `Version_Banner`; architecture 53 tests, archcheck unchanged; cellshading 148 tests, `CellHidden_TraceBound` and the eight `shutter-time` scenes of master included).
- `ctest -L '^direct$|^direct_d20$|^direct_parity$|shading_contract|shading_parity|^determinism$|camera_ray_type|points_curves|^volume$|^photon' -j4`: **2419 of 2419 passed** (the default determinism set included; labels chosen because #457 changes how the raytrace cells are shaded and the direct integrator and the volume and photon hiders use the same hider members 063 moved).
- Records: the coordinator's scratch logs `063-merge-tests1.log`, `063-merge-tests2.log`, `063-merge-build.log`, `063-merge-build2.log`.

**Version marker (T126).** The default of `OPENRENDER_VERSION_PRERELEASE` in the root `CMakeLists.txt` was `dev.0.19` after the merge (master's value) and is now **`dev.1.0`**: a spec's completion PR raises `S` and sets `F` to 0 (`DEVELOPMENT_PROCESS.md`, "Version marker"). `X.Y.Z` stays 1.4.0 (not a milestone). `Version_Banner` builds its expectation from `OPENRENDER_VERSION_STRING` and accepts any `dev.S.F`: passed, and `orender -v` prints `1.4.0-dev.1.0`. No other test or file reads the number (`NEWS.md` has a dated entry that names `1.4.0-dev.0.18` as history, left). Read master's value again before the final commit: a fix merged meanwhile raises `F` only, so `dev.1.0` stays right unless another spec merges first.

### Re-validation of the merged tree (`0f1ea799`): IN PROGRESS, status as of this record

The maintainer's decisions (timing first, then the byte oracle, the sweep and the nightly-only tests on both platforms, against a base built from master `5c30db09`). Nothing below is a result unless a number is given.

- **Bases.** macOS: worktree `../063-base-5c30db09` (detached `5c30db09`, `cmake -B build -S .` and a full `-j4` build through `cpujob`, exit 0). Linux: a tree on the Linux validation host built from `git archive 5c30db09`, configured and built at `-j2` through the host's `cpujob`, exit 0; a first remote build stalled when its ssh connection hung and was resumed incrementally). The 063 tree on the host was re-synced to the merged tree (`sync_linux.sh`, 9657 files verified) and built (exit 0).
- **Linux base record** (`oracle/base-5c30db09-linux.{json,txt}`, label `base-5c30db09`, 063's own `oracle.py`): t1 1297 scenes, 1420 files, 28 with a non-zero status; t4 86 scenes (`--twice`, none left out); p2 5 scenes (`--twice`). **Compared with the `fe71e4ca` base record (`oracle/base-linux.json`): 0 scenes moved in t1, t4 and p2.** #457 and #467 change no image the oracle's scene set covers on Linux, so the merged tree's comparison with either base is the same question.
- **Linux results** (host `cpujob`, one job at a time, merged tree `0f1ea799` plus the staged records, built at `-j2`; summary `oracle/final-5c30db09-linux.txt`): `--check base-5c30db09`: **t1 1297 renders, 0 differing; t4 86, 0 differing; p2 5, 0 differing**. The tests of `tests/ci/nightly-only.txt`: **18 of 18 passed** (385.9 s). The determinism sweep `-L '^determinism-sweep$' -j2`: **1067 of 1067 passed** (1214.4 s). No failing set, so no repeat on a base.
- **macOS timing: done, see "T113: the timing gate, third attempt" below.**
- **Why the T019 ranges are replaced.** `oracle/timing-base-f35d5193-macos.json` was recorded on the old base `f35d5193`; a later base build of master moved (JIT fresnel, orthographic depth of field, #457, #467), so the recorded ranges do not describe the tree the branch is merged with. The gate is judged against the interleaved runs of the new base in the same session.
- **macOS oracle, nightly-only tests and sweep: done, see "The macOS checks of the merged tree" below.**


### T113: the timing gate, third attempt (the merged tree against a base of master `5c30db09`, on the idle-percentage gate)

**Why the T019 ranges are replaced.** T019's ranges were recorded for the base `f35d5193`. The merged tree contains master `5c30db09` (#457, #467, #427), so its starting tree is `5c30db09`, built at `../063-base-5c30db09/build`; and the T019 ranges do not reproduce for later bases (in five cells of the second attempt the base itself was outside them). The judgment is therefore against the interleaved runs of the 5c30db09 base in this session, which is the same measure `timing.py` prints (the new median against the base's range).

**The gate.** The maintainer replaced "load under 1.5" (the machine never reached it: macOS background daemons held the load at 2 to 89 for hours) with an idle gate. `timing.py --min-idle 80`: before every run a 3 s CPU sample must show at least 80% idle and `cpujob --status` must be free (or held by the harness's own job, `--lock-label`); a wait that lasts more than `--max-wait` seconds stops the job instead of timing a loaded machine. Each run records `idle` (the sample before it) and `idle_after` (a sample after it, recorded, not gated), `load` and `tries`. The first driver version also repeated a run whose after-sample was below 80%; that rule was removed before the figures below (a run's own render takes four cores, so the sample taken right after it is not a measure of the machine). Base and branch alternate run by run. Every run below had 80.2% to 91.5% idle before it. The records: `oracle/timing-final-5c30db09-macos.json` (all scenes, one pass), `oracle/timing-photon-t4-r9-5c30db09-macos.json` (the nine-run photon re-time). The log's driver is `scratchpad/063-timing4.sh`; the `timing-photon` cell of that run was stopped by the gate's own 3600 s limit (the machine stayed under 80% idle) and was re-run alone on the then idle machine.

| scene, threads (runs) | base median (s) | branch median (s) | verdict (new median against the interleaved base range) |
|---|---|---|---|
| `csg-open-quadric-caps-zbuffer` -t:1 (7) | 3.700 | 3.496 | within |
| `csg-open-quadric-caps-zbuffer` -t:4 (7) | 1.796 | 1.780 | faster than the base range (the cell the second attempt found outside is not reproduced: it was 1.862 s against 1.796 to 1.832 s of another base) |
| `csg-sphere-cube-difference-zbuffer-1600` -t:4 (5) | 2.438 | 2.555 | within |
| `teapot-motion-raytrace` -t:4 (5) | 11.674 | 11.746 | within |
| `camera-motion-huge-reyes` -t:1 (5) | 7.292 | 7.233 | within |
| `timing-photon` -t:1 (5) | 7.538 | 7.306 | faster than the base range |
| `timing-photon` -t:4, first pass (5) | 6.733 | 7.282 | **outside, slower** (branch 6.632 to 7.361 s against base 6.516 to 6.842 s; four of five branch runs above the whole base range) |
| `timing-photon` -t:4, second pass (9) | 6.779 | 7.045 | within (branch 6.755 to 7.849 s, base 6.563 to 7.850 s: each build had one run near 7.85 s) |

The cells not listed (the second attempt's other scenes at both thread counts) were within the T019 ranges or faster, were clean, and were not repeated.

**Photon, -t:4.** Pooled over both passes (14 runs each, all at least 80% idle): base median 6.738 s, branch median 7.140 s, +6%. The direction held in both passes (+8% and +4%). The ranges overlap (the branch's fastest, 6.632 s, is inside the base's range), so the interleaved-range rule does not flag the second pass, but the first pass did, and this record does not call the cell clean. Not seen at -t:1, where the branch is faster (-3%).

**Hypothesis (not tested, nothing changed).** 063's edits in the photon path are plain loads of `hiderFrameValue()` fields in place of loads of `CRenderer::` statics (`photon.cpp`: `world`, `worldBmin`/`worldBmax`, `allLights`, `numEmitPhotons`, `maxGridSize`, `flags`; `trace.cpp`: `root`, `hierarchyMutex`, `maxRayDepth`, `clipPlanes`): the instruction count per use is unchanged, which cannot make only the four-thread run slower. What fits is false sharing: `detail::hiderFrameSlot` is a 250-byte global written once per frame and read by every thread in the trace loop; if the linker puts it in a cache line with a global that the render threads write often, each write evicts the line on the other cores. Test, without changing behaviour: `alignas(64)` on the slot (and the same on its trailing neighbour) and re-time `-t:4`, or read the neighbouring symbols with `nm -n`. Reported to the coordinator for the maintainer's decision.

**T113 was open at this point** (see "T113: decision" below): every cell is within the base's interleaved range or faster in its last reading, but `timing-photon -t:4` was outside in its first, clean, reading and shows a 4 to 6% higher median in both.

### The macOS checks of the merged tree (`0f1ea799`) against the 5c30db09 base

Run by `scratchpad/063-mac-final.sh` through cpujob after the timing; summary lines in `oracle/final-5c30db09-macos.txt`, the base record in `oracle/base-5c30db09-macos.{json,txt}` (t1 `--jobs 2`, t4 and p2 `--twice --jobs 1`, built from `../063-base-5c30db09/build`).
- **Byte oracle:** t1 1297 renders, 0 differing; t4 86 renders, 0 differing; p2 5 renders, 0 differing (1388 renders). `--diff base-ad02c752 base-5c30db09` shows 0 scenes moved in t1, t4 and p2: #457 and #467 move no image of the oracle's scene set on macOS either (as on Linux).
- **Nightly-only tests (`tests/ci/nightly-only.txt`):** 18 of 18 passed (247.7 s).
- **Determinism sweep (`-L '^determinism-sweep$' -j2`):** 1067 of 1067 passed (960.5 s).
- These and the Linux results (oracle 0 differing of 1388, nightly-only 18 of 18, sweep 1067 of 1067) cover the re-runs the merge required.

### T113: the false-sharing hypothesis, symbols read (no change made)

`nm -n` of `build/src/ri/libRIBRender.1.4.0.dylib` of the merged tree (the slot is defined in `hiderFrameValue.cpp`, which is in this library; every hider reads it from the same image):
- `detail::hiderFrameSlot` is at `0x89f490`, 208 bytes (`0xd0`) to `0x89f560`, so it spans the 64-byte lines `0x89f480`, `0x4c0`, `0x500`, `0x540` (it starts 16 bytes into the first line). From the struct, the members the photon and trace loops read are `maxGridSize` (offset 8), `maxRayDepth` (12), `root` (152), `world` (160) and `hierarchyMutex` (168), in the first and the third line.
- Neighbours in the first line: `CBrickMap::referenceNumber`, `currentMemory`, `maxMemory` (`0x89f480` to `0x89f48c`), written only by the brick-map loader; none is touched by the photon scene. Neighbours in the last line (`0x89f560` to `0x89f57c`): `CBrickMapView::drawType`, `drawChannel`, `CDataView::sink`, `CPointCloudView::drawChannel`, `CReyes::extraPrimitiveFlags`, `numVertexSamples`, `strataFrame`: the data viewer's and the Reyes frame setup's, not written by a render thread of a photon frame. The globals the render threads do write (`CRenderer::dispatchJob` at `0x89f580`, `jobMutex` at `0x89f588`, and the other mutexes after it) start in the next line, `0x89f580` and later: not shared with the slot.
- So the linked layout does not show a frequently written global in a line of the slot, and the hypothesis is **not supported by the symbols**. The base's `CRenderer::hierarchyMutex` is at `0x8a3678` and the merged tree's at `0x89f748`; the mutex object is the same symbol in both.
- Not tried: `alignas(64)` and a re-time (it would test the layout, but the symbols give no reason to expect a change). A profile of `timing-photon -t:4` on both builds (cpu samples of the trace loop) is the next evidence to take if the maintainer wants the +4 to 6% explained.

### T113: decision

The maintainer closed T113 as passing on the second pass of `timing-photon -t:4` (9 runs each, 6.779 s against 7.045 s, within the base's range 6.563 to 7.850 s), with every other cell within the interleaved base range or faster. The gap that remains is recorded, not hidden: pooled over both passes (14 runs each) the branch median is 7.140 s against the base's 6.738 s (+6%), in the same direction in both passes, with the ranges overlapping; at `-t:1` the branch is faster. The false-sharing hypothesis was ruled out by `nm -n` (section above: nothing the render threads write often shares a 64-byte line with `detail::hiderFrameSlot`). The next evidence is a CPU profile of `timing-photon -t:4` on both builds. Filed: #473.

### Converge close-out checks

- `scripts/ci/check-format.sh` (against the merge base with origin/master) named one file: `tests/architecture/fixtures/hider_frame_moved/src/ri/hiders/stochasticPrimitives.h`, a new fixture of this spec whose third line read `//Internally generated header file.` (copied from the generated header). One space added (`// Internally`); no line number moves, and the fixture is seeded by line (`stochasticPrimitives.h:7`). `-L architecture` after it: 53 of 53 passed (`HiderFrame_MovedNames`, `HiderFrame_MovedNames_Fixture` included).
- The version marker is still `dev.1.0` against origin/master `2ec57dfb` (master's is `dev.0.19`; the two commits since the merge are release notes in `docs/`).
- tasks.md: no task is open.
