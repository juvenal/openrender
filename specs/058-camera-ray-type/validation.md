# Validation: The Camera Ray Type at the Source

Spec 058 (GitHub #267). The implement stage fills this file: every
checkpoint appends its commands, counts and what is still red (tasks
T001, T013, T033, T053, T059, T066, T079, T080).

- Spec: 058-camera-ray-type, branch `058-camera-ray-type`
- Starting commit: `275b1103` (worktree HEAD; differs from master
  `13f58c75` only under `specs/` and `.specify/`)
- Date of Phase 1: 2026-12-04
- Platform (macOS): Darwin 27.2.0 (macOS 27.2.1), arm64, Apple clang
  21.0.0, cmake 4.4.5, Python 3.15.2, vcpkg via `VCPKG_ROOT`
  (`/Users/juvenal/.vcpkg`), `VCPKG_INSTALLED_DIR`
  (`/Users/juvenal/.cache/vcpkg-installed/openrender`)
- CLAUDE.md "Spec-kit agent rules": identical in the worktree and the main
  checkout (diff empty); the worktree copy was followed.

Baseline: 13f58c75

## Phase 1: Setup and baselines

macOS part (T001 to T009), 2026-12-04, tree `275b1103` (no `src/` or `tests/`
edit: `git status --short src tests` and `git diff --stat 13f58c75 -- src tests`
printed nothing before the oracle run). Every job ran through `cpujob`
(`-j4`; `-j2` for the sweep and the oracle); the Mac swap gate was met before
each heavy job (free 1.1 to 1.6 GiB; it dipped to 0.94 GiB once, between jobs,
and the next job waited until it was back above 1 GiB).

| Task | Command | Result |
|---|---|---|
| T001 | `git status --short` clean; `git merge-base --is-ancestor 13f58c75 HEAD`; `git diff --stat 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'` empty; branch `058-camera-ray-type`; `diff CLAUDE.md <main>/CLAUDE.md` empty | pass; header and `Baseline: 13f58c75` written above |
| T002 | `cpujob 058-configure cmake -B build -S .` | exit 0 (vcpkg from `VCPKG_ROOT`, JIT on) |
| T003 | `cpujob 058-base-build cmake --build build --config Release -j4 > build/058-base-build.log` | exit 0 (24 lines of the log match "warning": third-party/vcpkg text, no first-party `-Werror` failure) |
| T004 | `oracle.py` and `oracle/excluded-scenes.txt` copied from spec 054; only `SPEC` (line 44), the docstring (line 2) and the scratch prefix (line 209) changed | done; `diff` against 054's copy shows exactly those three lines |
| T005 | `cpujob 058-oracle-base python3 -I specs/058-camera-ray-type/tools/oracle.py --record base --jobs 2 --resume build/058-oracle-base.resume` | exit 0, 233 s; `oracle/base-macos.json`, 1038 scenes (reyes 475, raytrace 390, zbuffer 156, photon 17); sidecar `oracle/base-macos.commit.txt` (HEAD `275b1103658f4c9337f7896f4fcb97ee2e12044d`, sha256 `a4238b9a571d45c2644b680a9a63b83911cb376fbd194cb7037179058d24487a`) |
| T006 | `cpujob 058-sweep-base ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure --output-junit 058-sweep-base.xml` | 915 of 915 passed, 743 s; `oracle/sweep-base-macos.txt` (name and status per entry) |
| T007 | `cpujob 058-everyday-base ctest --test-dir build -LE 'determinism-sweep\|gi_determinism_long' -j4 --output-on-failure --output-junit build/058-everyday-base.xml` | 2449 of 2449 passed, 381 s, no failure to classify (so no known-intermittent re-run was needed); the 10 `SmallScale_*` tests passed; `oracle/everyday-base-macos.txt` |
| T008 | `cpujob 058-arch-base ctest --test-dir build -L architecture -j4 --output-on-failure` | 47 of 47 passed |
| T009 | `tools/sync_linux.sh` written from spec 054's (R ends in `openrender-058`, forbidden list adds `openrender-054`, snapshot `build/sync-058`); `bash -n` clean; not run | done |

(ctest resolves a relative `--output-junit` against the test directory, so the
sweep's XML is `build/058-sweep-base.xml` and the everyday run's is
`build/build/058-everyday-base.xml`; both are under the ignored `build/`.)

### Oracle coverage gap found at T005: fixed and re-recorded (deviation from T004, approved by the maintainer)

The first record (sha256 `a4238b9a...`) had 82 scenes at `exit 255`: the 14 that
spec 054's baseline records as failing too, and 68 `examples/rib/tests/lightglobals-*`
scenes (spec 059) whose `lg_*` shaders are built into
`build/tests/visual/lightglobals/{rslo,slo,mix-rslolight,mix-slolight}/`, which the
copied tool did not put on `SHADERS`. **This deviates from T004's "no other
change" and was approved by the maintainer** (answer relayed by the coordinator,
2026-12-04): `env_for_render()` of `tools/oracle.py` now lists those four
directories (each behind the existing `os.path.isdir` filter), after the
cellshading directory and before the shipped `build/shaders`. No other line of the
tool changed.

- Proof the shader is found, before re-recording: `oracle.py --record probe --scenes <5 scenes> --jobs 2`
  (`lightglobals-ol-reyes`, `-ol-reyes-slo`, `-ol-mix-rslolight-reyes`,
  `-ol-mix-slolight-reyes`, `-volume-atmosphere-raytrace`): 5 of 5 `exit 0`, each
  wrote its `.tif`. The scratch record was deleted.
- Re-record: `cpujob 058-oracle-base2 python3 -I specs/058-camera-ray-type/tools/oracle.py --record base --jobs 2 --resume build/058-oracle-base2.resume`
  (fresh resume file): exit 0, 353 s, 1038 scenes (reyes 475, raytrace 390,
  zbuffer 156, photon 17). **14 scenes with a non-zero status, all `exit 255`, and
  the set equals spec 054's 14 exactly** (`bowl`, `bunny`, `gumbo`, `killeroo`,
  `teapot`, `vasegallery`, `woodpot`, the three `csg-malformed-*`, `csg-procedural-missing-archive`,
  `tests/gi_determinism/scenes/miss-probe{,-slo}`, `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive`).
  Every scene that is not a `lightglobals-*` one has the same file hashes
  as the first record (no non-lightglobals scene moved between the two runs: the
  render is deterministic).
- `oracle/base-macos.json` is now the second record; its sidecar
  `oracle/base-macos.commit.txt` was rewritten (HEAD `275b1103658f4c9337f7896f4fcb97ee2e12044d`,
  sha256 `3de2b2e3e500497d9b105ac0526314ea3bc3ab9390dfcbb0b918c306af91ec49`).

### T010: the Linux tree (maintainer-confirmed path)

`R=/home/juvenal/Projects/Development/CLI/openrender-058` on `juvenal@172.16.32.138`
(Ubuntu 24.04, 2 cores, 7 GiB RAM), confirmed by the maintainer (relayed
2026-12-04). The tree did not exist. `/home` had 6.9 GB free before and 6.8 GB
after the sync (98 MB tree); 6.7 GB at 76% of the build and 7.1 GB after it
(tree 315 MB); always above the 2 GB limit.

- `tools/sync_linux.sh`: 6137 files synced, `sha256sum -c` passed on the host. The
  remote `specs/058-camera-ray-type/tools/oracle.py` is byte-identical to the local
  fixed one (sha256 `fbd767753eada9f5f251b6224199a6986ed3250ca6a8fa3da02c47ca3cf41a5d`
  on both; 5 matches of `lightglobals`): the Linux oracle will run the fixed tool.
- `ssh ... "cd R && mkdir -p build && ~/.claude/bin/cpujob 058-linux-configure cmake -B build -S ."`
  (the tasks omit the `mkdir`): exit 0 (the project sets Release itself, as on macOS).
- `~/.claude/bin/cpujob 058-linux-base-build cmake --build build --config Release -j2`
  on the host: the ssh session was reset (`Connection reset by peer`) after the log
  reached 100%, so no exit code came back; an incremental re-run
  (`058-linux-base-build2`) did no work (0 compile or link lines) and exited 0. The
  tree is built at the starting tree `275b1103` (no 058 source edit).
- Only `${R}` was touched; no other tree of the host.

### Re-baseline on e1d623b0 (supersedes every 275b1103 row above)

Master moved to `e1d623b0` (GitHub #285; services 2.8.0) after the rows above
were taken. The maintainer's rule is that each spec merges master at its phase
boundary and re-takes its baselines on the merged tree, so the macOS and Linux
baselines below were taken on the merge commit `e4507479` (HEAD `88b6c9a1` plus
master `e1d623b0`; `src/` and `tests/` otherwise as master). **Base: `e1d623b0`.
Services version at the start of 058: 2.8.0; 058 steps it to 2.9.0** (the
planned step in tasks, plan and contracts was renumbered from 2.8.0 to 2.9.0 at
the merge). **The macOS rows of the "Phase 1" table and the Linux tree built on
`275b1103` are superseded**: the 275b1103 numbers (oracle sha256
`3de2b2e3...`, sweep 915, everyday 2449, architecture 47) stay above only as
history. Every run went through `cpujob` (macOS `-j4`, `-j2` for the sweep and
the oracle; Linux `-j2`) with the swap gate checked (free 1.09 to 1.65 GiB).

macOS (Darwin 27.2.0, arm64, Apple clang 21), tree `e4507479`:

| Baseline | Command | Result |
|---|---|---|
| build | `cmake --build build --config Release -j4` (the tree was already built at the merge) | exit 0, nothing to rebuild |
| oracle | `oracle.py --record base --jobs 2 --resume build/058-oracle-base3.resume` (fresh file, `oracle/base-macos.json` overwritten) | exit 0; 1038 scenes (reyes 475, raytrace 390, zbuffer 156, photon 17); **14 scenes `exit 255`, the same 14 as before and as spec 054's**; sha256 `5cd1c258379924f4140aace1a7df10b3c2bf5411465ae060a8dc27e3aff38b88`; sidecar names HEAD `e45074791546566b16d38bd6f9897dd9ea7555e8` |
| sweep | `ctest -L '^determinism-sweep$' -j2` | 915 of 915 passed, 829 s; same 915 names as the 275b1103 run |
| everyday | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j4` | **2473 of 2473 passed**, 415 s (2449 + #285's 24 new tests); 10 `SmallScale_*` passed; 40 tests match `ShutterSpace` |
| architecture | `ctest -L architecture -j4` | 47 of 47 passed |

**The oracle recorded no image change from #285**: every one of the 1038 scenes
has exactly the same output file hashes as in the 275b1103 record (0 moved, no
scene added or removed; the JSON differs only in its recorded timings, hence the
new sha256). The expectation that #285's image changes would show was not met:
#285 changes the bind-time init of a parameter default written in a named space
under shutter motion, and no scene of the oracle's set (examples, GI and
shading-contract scenes) exercises that; its own 24 tests carry their scenes.
Reported to the coordinator; the baseline stands as the starting point of 058's
inertness check.

Linux (Ubuntu 24.04, GCC 13 `-Werror`, tree `${R}` = `/home/juvenal/Projects/Development/CLI/openrender-058`, 2 cores):

| Baseline | Command | Result |
|---|---|---|
| sync | `tools/sync_linux.sh` | 6164 files synced, `sha256sum -c` passed; no retired file to remove; remote `oracle.py` byte-identical to the local one (sha256 `fbd76775...`) |
| configure and build | `cmake -B build -S .`, `cmake --build build --config Release -j2` through the host's `cpujob` | both exit 0 |
| oracle (T011) | `oracle.py --record base --jobs 2 --resume build/058-oracle-base-linux.resume` on the host (fresh resume), `oracle/base-linux.json` copied back | exit 0; 1038 scenes (same split); **the same 14 scenes `exit 255`** (also the set of the macOS record); sha256 `d86c095cf17943f8830fc62db07f5db41420955446b959e2ce265bb78187e8a9`; sidecar `oracle/base-linux.commit.txt` |
| architecture (T012) | `ctest -L architecture -j2` | 47 of 47 passed |
| everyday (T012) | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j2` | 2474 tests (Linux registers `IPCDisplayTests`, macOS does not), 956 s; 2 failed, 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77) |
| sweep (T012) | `ctest -L '^determinism-sweep$' -j2` | 915 entries, 1589 s; 1 failed |

Linux failing sets, each re-run alone (T012): `TextureTile_RenderByteIdentical`
fails alone 3 of 3 (known, #45; the reproducible one);
`Visual_sphere-texture3d-bake3d-reyes-slo` (everyday) and
`DeterminismSweep_sphere-texture3d-bake3d-reyes` (sweep) each crashed in the full
run with `Segmentation fault (core dumped)` and pass alone 3 of 3 and 5 of 5
(known, #122, the intermittent texture3d `bake3d` crash). `Registry_IntegratorImageIdentity`
(#163) did not recur. Files: `oracle/{everyday,sweep}-base-linux.txt`. `/home` on
the host: 6.9 to 7.1 GB free before and after every step (never below 2 GB);
the tree is 315 MB plus the build.

T011, T012 and T013 are done on the merged tree; Phase 1 closes with this record.

## Phase 2

Tests first, red (2026-12-05; tree `e4507479` plus the Phase 2 tests; no `src/` edit).

**Swap gate decision (maintainer, relayed 2026-12-05).** The Mac swap gate is lowered from 1 GiB to **512 MB free** for every job until the end of
round 4. Every Phase 2 job checked it in the same command as the job (free swap at the jobs: 0.79 to 1.4 GiB). One earlier command of this phase
(`cmake --build ... --target test_shading_contract_camera_ray_type`, label `058-red-build`) ran without the check at 788 MB, under the old 1 GiB
rule; it failed at once with "No rule to make target" (the tree had not been reconfigured), so it did no CPU work. Reported to the coordinator.

### Red evidence (T028, T029, T031)

Build: `cmake -B build -S .` (reconfigure), then
`cpujob 058-red-build cmake --build build --config Release -j4 --target test_shading_contract_camera_ray_type test_shading_contract_producer_situations test_shading_contract_situations test_shading_contract_point_source test_shading_contract_standalone test_mode_step test_mode_det`
(the first try stopped on a `-Wcomment` error in my own header comment of `case_camera_ray_type.cpp`, fixed; second try exit 0).

Run: `cpujob 058-red ctest --test-dir build -R 'ShadingContract_CameraRayType|ClosureMode_RayType|CameraRayType_SourceScan|ShadingContract_ProducerSituations|ShadingContract_Situations|ClosureMode_Both|ClosureDet_HiderParity|ShadingContract_PointSource|ShadingContract_ShaderGlobalsDouble' -j1 --output-on-failure`
(log: `specs/058-camera-ray-type/red-runtime.log`): **18 tests, 12 failed, 6 passed**, exactly the table of tasks.md:

| Test | Result | Failure line (each is the stated reason: a camera batch reports `None`, or the scan finds the old test) |
|---|---|---|
| `ShadingContract_CameraRayType_reyes` | red | `reyes polygon_mesh rate 0.25: a camera batch (full pass, depth 0, no shadow) reports None`; `FAIL: wrongCamera == 0` (case_camera_ray_type.cpp:247); 9 of the 11 scenes (not implicit, not dso) |
| `..._zbuffer` | red | same, 9 scenes |
| `..._raytrace-cells` | red | same for 8 scenes (the points scene is shaded per hit under `cells`, as `Camera` already; implicit and DSO have no cell: per-hit fallback, `Camera`) |
| `..._raytrace-cells-slo` | red | same as `raytrace-cells`, under the JIT |
| `..._reyes-threads` | red | same as `reyes`, `-t:4` |
| `..._raytrace-hits` | **passed** (green on arrival) | mutation evidence below |
| `ClosureMode_RayType_raytrace-cells` | red | `test_mode_step.cpp:78: check: r.rayTypes.size() == 1 && r.rayTypes.count((int)RayType::Camera) == 1` |
| `ShadingContract_ProducerSituations` | red | `row 1: producer filled None/0/0/0, expected Camera/0/0/0` (43 batches) and `missing batch: Camera/0/shape 0` (case_producer_situations.cpp:237, :251) |
| `ShadingContract_Situations` | red | `row 1: classified None/0/0/0, expected Camera/0/0/0` (44 reports, case_situations.cpp:259) and row 14 `c.rayType == RayType::None` (:340, the starting classifier says Camera) |
| `ClosureMode_Both_zbuffer`, `ClosureMode_Both_reyes` | red | `test_mode_step.cpp:97: both.rayTypes.count(Camera) == 1` and `:98: ... count(None) == 0` |
| `ClosureMode_Both_raytrace` | passed | its hits are per-hit camera hits: `Camera` already |
| `ClosureDet_HiderParity` | red | `test_mode_det.cpp:79`, `:80` (the same two checks) |
| `CameraRayType_SourceScan` | red | `the old camera test ... remains in: src/libshader/shading/shading.cpp (2 match(es) ...)` |
| `CameraRayType_SourceScan_Fixture` (`WILL_FAIL`) | passed | the script fails over the fixture, as it must |
| `ShadingContract_PointSourceInterp`, `..._PointSourceJit`, `ShadingContract_ShaderGlobalsDouble` | passed | documentary edits (D2, and the approved `case_globals_double.cpp` edit): green before and after |

Nothing else failed in any matrix log: the only assertion that failed is `wrongCamera == 0` (129 lines). So on the starting tree the other assertions
already hold and stay as guards: the displacement batches are all `None` (SC-002), implicit and DSO under reyes and zbuffer report no batch at all, every
other cell reports at least one camera batch, the displaced scene reports displacement batches, the moving patch has 17 camera batches per grid on reyes
and the cells (one per time stratum), and the `camerahitmode "primitive"` scene takes `SHADEBRANCH_CAMERA_PRIMITIVE` on every camera batch (green on
arrival, by design).

One departure from the task text, in my own new test: the moving-patch assertion first read "the camera batches carry more than one time"; the batch
has no per-point time for a grid (`ShaderGlobals::time` absent, printed -1), so it failed for a second reason. It now counts the strata
(`camera >= 17` for the one grid, which reyes and the cells meet: 17 Full batches at rate 1). Not an approved test: it is this spec's own.

**Compile-red (T029, `red-compile.log`).** `cmake -S . -B build -DOPENRENDER_058_RED_TESTS=ON`, then
`cpujob 058-red-compile-build cmake --build build --config Release -j4 --target test_shading_contract_origin_classification`: exit 2,
`case_origin_classification.cpp:35:18: error: no member named 'BatchOrigin' in namespace 'libshader'`, `:63:15: error: no member named 'origin' in 'libshader::ShadingSituation'`,
and the invariant 2 `static_assert` (`ShadingSituation must not carry the hider kind`) fails too (the member `rasterHider` exists). Reconfigured with the option OFF
(same tree); `ctest -N -L camera_ray_type` then lists the nine tests of this phase (the six `ShadingContract_CameraRayType_*`, the two `CameraRayType_SourceScan*`
and `ClosureMode_RayType_raytrace-cells`), none `DISABLED` and no placeholder; `ShadingContract_OriginClassification` is absent until T045.

**Mutation evidence for the green-on-arrival test (T031, `red-mutation-hits.log`).** In `case_camera_ray_type.cpp` the expected camera type was changed to
`Secondary` (one line), the target built and `-R ShadingContract_CameraRayType_raytrace-hits` run: **red** (`raytrace-hits polygon_mesh rate 0.25: a camera
batch ... reports Camera`, 0 of 1 passed). The line was reverted (`git checkout --`; byte-identical to the saved copy, `git diff` empty), the target rebuilt and
the run repeated: **green** (1 of 1 passed). The `camerahitmode "primitive"` case is green before and after by design; its mutation evidence is T049 (it needs the
changed source).

### Checkpoint 2 approvals (maintainer, relayed 2026-12-05; Phase 2 committed as `22711d6f`)

Checkpoint 2 (TEST-APPROVAL) is approved. The maintainer also approved, by name: (1) the moving-patch assertion of `case_camera_ray_type.cpp` counting the
time strata (at least 17 camera batches for the one grid on reyes and the cells) in place of T023/T024's "more than one distinct time"; (2) the collapsed
rows 1 to 3 of `expectedRow()` in `case_producer_situations.cpp` ("depth 0, outside a shadow, not a pass: `Camera`", the row numbers kept as labels).

### Leak check (T030)

`ctest -N -L '^determinism-sweep$'`: **915 tests**, the baseline's count (the new tests carry no `determinism-sweep` label). The four oracle globs list 32 + 968 + 25 + 15 =
1040 files; two of them (`tests/gi_determinism/scenes/repeat-point{,-slo}.rib`) are templates with an `@NAME@` placeholder that the oracle skips, so the oracle sees **1038
scenes, the baseline's count**, and the eleven new archives (in `tests/shading_contract/scenes/camera_ray_type/`, a subdirectory) are in none of the globs.

### Phase 2 tree (T032)

`cpujob 058-p2-build cmake --build build --config Release -j4` (option OFF): exit 0, no error or warning line. `cpujob 058-p2-arch ctest --test-dir build -L architecture -j4 --output-on-failure`: **47 of 47 passed** (allowlist and metrics baseline untouched; nothing under `tests/architecture/`).

### Approval table (T033; Checkpoint 2, TEST-APPROVAL)

Edits of existing tests (file: edit; approval):

| File | Line(s) | Old | New | Approval |
|---|---|---|---|---|
| `tests/shading_contract/case_producer_situations.cpp` | `expectedRow()` | rows 1 and 2: `None`; rows 3/4 `Camera`/`Secondary` | depth 0, outside a shadow, not a pass: `Camera` (rows 1 to 3 kept as labels); depth >= 1: `Secondary` | 2026-12-02 |
| same | scene table | `sit_row1_camera_shaded`, `sit_row1_camera_primitive`, `sit_row2_points`: required `None` | required `Camera` | 2026-12-02 |
| same | scene table | `sit_row8_displace` requires `(None, Shade, Grid)` | keeps it and also requires `(Camera, Shade, Grid)` | D1 |
| `tests/shading_contract/case_situations.cpp` | `expectedRow()` | rows 1 and 2 expect `None` | expect `Camera` | 2026-12-02 |
| same | `classifyOnly()` row 14 | `pass == Full && transport == Radiance` | also `rayType == None` | D1 |
| `tests/shading_contract/case_globals_double.cpp` | 259 | the "camera grid (row 1)" batch is `RayType::None` | `RayType::Camera` (documentary; green before and after) | 2026-12-02 |
| `tests/shading_contract/case_point_source.cpp` | 177, 196 | `g.rayType = RayType::None` (the grid, the 0-D point set) | `RayType::Camera` (documentary; green before and after) | D2 |
| `tests/closures/test_mode_step.cpp` | `sectionBoth()` | `hider == "raytrace" ? Camera : None` | `Camera` for every hider, plus `count(None) == 0`; comment rewritten | 2026-12-02, D1 |
| `tests/closures/test_mode_det.cpp` | header, `:77-80` | same ternary | `Camera` for every hider, plus `count(None) == 0`; header and comment rewritten | 2026-12-02, D1 |
| `tests/closures/mode_support.h` | `SScene`, the raytrace pin | no field; pin `"hits"` | `cameraHits` field (default `"hits"`, so every existing scene is unchanged), applied at the pin; comment names the new test | D5 |
| `tests/closures/bxdf_support.h`, `tests/closures/test_harness.cpp` | the pin comment | "spec 058 (#267) adds the cells coverage" | names `ClosureMode_RayType_raytrace-cells`; the `"hits"` pins unchanged | D5 |
| `tests/closures/test_mode_step.cpp`, `tests/closures/CMakeLists.txt` | new section and `cl_test` | none | `RayType_raytrace-cells` section; `ClosureMode_RayType_raytrace-cells` (labels `closuremode camera_ray_type`) | D5 |
| `tests/shading_contract/CMakeLists.txt`, `cases_029.h` | | | `SHADING_CONTRACT_DLO_DIR`; the matrix program and six tests (`TIMEOUT 900`); the option-guarded origin test; the two scan tests; declarations | this spec's own new registrations |

Planned for Phase 3 (T034, pre-approved, D1; not made yet): `case_situations.cpp`'s input edits: `checkScene()` states per report the origin the scene's producer
states (`displaceOnly != 0` -> `Displacement`; depth 0, outside a shadow and a grid or a raster frame -> `CameraVisibility`; otherwise `TracedRay`), and `classifyOnly()`'s
`situation(...)` helper states `TracedRay` and loses its `raster` argument. No expected value changes.

New tests and their red kind: `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-cells-slo,reyes-threads}` runtime-red; `_raytrace-hits` green on arrival (mutation evidence
above); `ClosureMode_RayType_raytrace-cells` runtime-red; `CameraRayType_SourceScan` runtime-red; `CameraRayType_SourceScan_Fixture` (`WILL_FAIL`) passes; `ShadingContract_OriginClassification` compile-red
(behind `OPENRENDER_058_RED_TESTS`).

SC-005 check: `git diff -U0 HEAD -- tests | grep -nE 'DISABLED|TIMEOUT|threshold|tolerance'` matches only the new registrations' own `TIMEOUT` (900 for the matrix tests, 120 for the two scan
tests); no existing test's timeout, threshold, tolerance or `DISABLED` changed and none was disabled.

## Phase 3

The source change (2026-12-05; tree `22711d6f`, Phase 2 committed). Every job through `cpujob` with the 512 MB swap gate (maintainer's decision, Phase 2 section)
checked in the same command (free swap 0.78 to 1.6 GiB). `<BASE>` for this phase's `src/` diff is `22711d6f` (the Phase 2 commit): `git diff 22711d6f -- src` is the change.

**T034 and its compile-red.** `case_situations.cpp` input edits made (the origin per report: `displaceOnly != 0` -> `Displacement`; depth 0, outside a shadow and a
grid or a raster frame -> `CameraVisibility`; otherwise `TracedRay`; `classifyOnly()`'s helper states `TracedRay` and lost its `raster` argument; row 14 is classified with the
default origin; no `rasterHider` use left). `cpujob 058-red-sit-build cmake --build build --config Release -j4 --target test_shading_contract_situations` on the unmodified source:
exit 2, `case_situations.cpp:256:21: error: no member named 'origin' in 'libshader::ShadingSituation'`, `:256:41: error: no member named 'BatchOrigin' in namespace 'libshader'`
(`red-compile-situations.log`).

**The change: 11 files of `src/`, exactly the plan's list** (`git diff --stat 22711d6f -- src`, 82 insertions, 39 deletions): `libshader/shading/{situation.h, situation.cpp, shading.cpp,
shaderGlobals.h, rendererServices.h}` and `ri/hiders/{hider.h, shadingProducer.cpp, gridShading.cpp, reyes.h, reyes.cpp, cellShading.cpp}`.
- `situation.h`: `libshader::BatchOrigin`, `ShadingSituation::origin` (trailing, default `None`), `rasterHider` removed.
- `situation.cpp`: the rules of `contracts/classification.md` in order (passes; no-ray return for `None` and `Displacement`; photon only for a traced ray; shadow; `CameraVisibility` -> `Camera`;
  `TracedRay` -> `Camera` at depth 0, `Secondary` deeper); the grid rule and the raster rule are gone.
- `shading.cpp`: the two `rayType == None || rayType == Camera` tests (`:1138`, `:1672` now) are `rayType == Camera`; nothing else in the file.
- `shaderGlobals.h`: the `RayType` comment of `contracts/services-version.md`; no enumerator, member or value changed.
- `rendererServices.h`: `kRendererServicesVersion{2, 9, 0}` and the 2.9.0 history entry above 2.8.0, "Breaking within 2.x" in so many words.
- `hider.h`: includes `situation.h`; `shadeSurface(..., libshader::BatchOrigin origin)` (no default); `shade` states `TracedRay`, `displace` states `Displacement`; comments of `shadeSurface`, `shadeGridVertices` and `rasterizes()`.
- `shadingProducer.cpp`: the parameter, `situation.origin = origin`, the `rasterHider` assignment removed, the two debug `assert`s (and `#include <cassert>`).
- `gridShading.cpp`: `displaceOnly ? Displacement : CameraVisibility`. `reyes.h` and `cellShading.cpp`: the two probes state `Displacement`. `reyes.cpp`: `:802`, `:882`, `:948` state `Displacement`, `:919`, `:980` state `CameraVisibility`.
- `tests/shading_contract/CMakeLists.txt` (T045): `OPENRENDER_058_RED_TESTS` and its two `if`s removed; the origin program and `ShadingContract_OriginClassification` are registered unconditionally; the comment in `case_origin_classification.cpp` says so.

**T046 build.** `cpujob 058-build cmake --build build --config Release -j4`: exit 0, the whole tree under `-Werror`, no compile error anywhere else (no producer path was missed: Risk 1 did not occur).

**T047 label run.** `cpujob 058-label ctest --test-dir build -R 'ShadingContract_|ClosureMode_|ClosureDet_|CameraRayType_|ShadingContext_|HiderTracer_|Closure_Interim' -j4 --output-on-failure`: **145 of 145 passed**.
The Phase 2 red set is green exactly as the table predicted: the five `ShadingContract_CameraRayType_*` that were red, `_raytrace-hits` (still green), `ClosureMode_RayType_raytrace-cells`, `ShadingContract_ProducerSituations`,
`ShadingContract_Situations`, `ClosureMode_Both_{zbuffer,reyes}`, `ClosureDet_HiderParity`, `CameraRayType_SourceScan`; `CameraRayType_SourceScan_Fixture` still passes; the point-source tests still pass;
`ShadingContract_OriginClassification` (compile-red until now) passes. `cpujob 058-label-small ctest --test-dir build -L smallscale -j4`: 10 of 10 (#291's `SmallScale_*`).
The matrix's per-(setting, scene) camera-batch counts at the three rates are in `green-matrix-counts.txt` (from `ctest -V`, 198 cells): non-zero in every cell that draws, and zero exactly in the six named
cells (implicit and DSO under reyes, zbuffer and reyes-threads); no camera batch reports `None` (the test fails on one).

**T048.** `ctest -N -L camera_ray_type` lists **10 tests** (the six `ShadingContract_CameraRayType_*`, `ShadingContract_OriginClassification`, `CameraRayType_SourceScan`, `CameraRayType_SourceScan_Fixture`,
`ClosureMode_RayType_raytrace-cells`); no registration carries `DISABLED` (`grep DISABLED` over the build's `CTestTestfile.cmake` files: none; `ctest -N | grep -ci disabled` is 1, the test *named* `SloGates_JitlessDisabled`, as on the starting tree).

**T049 mutation evidence** (`git diff 22711d6f -- src` saved before the first mutation; byte-identical after every revert, checked with `cmp`; after the last revert the tree was rebuilt and the label run repeated: 145 of 145).
1. The observer branch: `shading.cpp:1138`'s test changed to `g.rayType == RayType::None && ...`; built; `-R ShadingContract_CameraRayType`: **6 of 6 red** (`reyes polygon_camerahitmode_primitive rate 0.25: a camera batch took branch 0, expected SHADEBRANCH_CAMERA_PRIMITIVE`; every setting reaches it, the per-hit ones too). `mutation1-branch.log`.
2. The opacity overwrite: `shading.cpp:1672` changed the same way; built; `oracle.py --check base --case A --scenes <the six camerahitmode-primitive-* scenes> --jobs 2` (fresh resume file, deleted after): exit 1, **4 of 6 scenes differ** (`disk-raytrace`, `disk-reyes`, `points-raytrace`, `points-reyes`; the two zbuffer scenes write no opacity, so they cannot). `mutation2-opacity.log`.
3. One REYES point call (`reyes.cpp:919`) stating `BatchOrigin::None`; built; matrix: **3 red** (`reyes`, `reyes-threads`, `zbuffer`: `... points ... reports None`, 3 rates each); the raytrace settings pass (their points are shaded per hit). `mutation3-points.log`.

**T050 clang-format.** `clang-format --dry-run` on the pre-edit versions (`git show HEAD:<file>`) and the edited ones: `situation.cpp` and `cellShading.cpp` were clean and stay clean (0 warnings); every other edited file was
not clean before (the same warning count after), so none was reformatted.

**T051.** `cpujob 058-p3-arch ctest --test-dir build -L architecture -j4 --output-on-failure`: **47 of 47 passed**; `git diff --stat 22711d6f -- tests/architecture` is empty (no allowlist line, metrics baseline untouched).

**T052 (optional Debug-build run of the producer asserts): skipped** (default; the ask-point is open). Without it the two `assert`s of `shadeSurface()` are untested by the suite (plan Risk 1); the required parameter and the matrix's counts are the Release-effective guard.

## Phase 4

Nothing else moved, macOS (2026-12-05; tree `b96ac436` = the Phase 1 to 3 commits on the merge `e4507479` of master `e1d623b0`; no edit since). Every job through `cpujob` with the 512 MB swap gate
(free swap 0.83 to 1.3 GiB). Baselines compared: the macOS records of the "Re-baseline on e1d623b0" section (oracle sha256 `5cd1c258...`, sweep 915, everyday 2473, architecture 47).

| Task | Command | Result | Against the baseline |
|---|---|---|---|
| T054 | `cpujob 058-oracle-check python3 -I specs/058-camera-ray-type/tools/oracle.py --check base --case A --jobs 2 --resume build/058-oracle-check.resume` (fresh resume file, deleted after) | exit 0, 232 s, `checked 1038 renders (1038 scenes) against base: 0 differing` | 1038 scenes, as T005's second record: **0 differing outputs, no "new" scene** (the eleven new archives are in none of the oracle's globs); the same 14 scenes at `exit 255` |
| T055 | `cpujob 058-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure --output-junit 058-sweep.xml` | 915 of 915 passed, 644 s | the (name, status) list is identical to `oracle/sweep-base-macos.txt` (915 entries, no entry added or removed, every state the same) |
| T056 | `cpujob 058-full ctest --test-dir build -LE 'determinism-sweep\|gi_determinism_long' -j4 --output-on-failure --output-junit 058-full.xml` | **2483 of 2483 passed**, 336 s | the baseline run had 2473: the difference is exactly **10 added tests, all passing**, none removed, no status changed: `CameraRayType_SourceScan`, `CameraRayType_SourceScan_Fixture`, `ClosureMode_RayType_raytrace-cells`, `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-hits,raytrace-cells-slo,reyes-threads}`, `ShadingContract_OriginClassification`. The 10 `SmallScale_*` passed; the one skipped test of the baseline (`LibShader_Format_rslo_lower_minor`, exit code 77) is skipped in both. The edited tests (`ProducerSituations`, `Situations`, `ClosureMode_Both_*`, `ClosureDet_HiderParity`, ...) pass |
| T058 | `cpujob 058-p4-arch ctest --test-dir build -L architecture -j4 --output-on-failure` | 47 of 47 passed | `git diff --stat e4507479 -- tests/architecture` is empty: no allowlist line, metrics baseline unchanged |

**T057, the SC-005 audit** (`git diff` against `e4507479`, the merge that starts 058): `git diff --stat e4507479 -- tests` lists 29 files, 942 insertions and 54 deletions; each edited existing test is a row of the Phase 2 approval table
(T033) plus the pre-approved T034 input edits of `case_situations.cpp` (the rest are new files). `git diff -U0 e4507479 -- tests | grep -E 'DISABLED|TIMEOUT|THRESHOLD|threshold|tolerance'` matches only the new tests' own registrations
(the six matrix tests' `TIMEOUT 900`, the two scan tests' `TIMEOUT 120`); no existing test's timeout, threshold, tolerance or `DISABLED` changed and no test was disabled. No reference file changed:
`git diff --stat e4507479 -- 'tests/**/reference*' tests/shaders/references` is empty and no `.sha256`, reference or baseline file appears in the diff.

**Result.** Zero differing oracle outputs, the sweep and the everyday set equal to the baseline (the everyday differences are the ten new passing tests), the architecture check green and unchanged. Nothing differed from the prediction.

## Phase 5

Linux validation (2026-12-05; tree `openrender-058` synced from `5dcd60b1`; Ubuntu 24.04, GCC 13 `-Werror`, 2 cores; every job through the host's `cpujob` at `-j2`, one chain at a time; only `${R}` touched).
`/home` free space: 6.9 GB before the sync, 6.8 to 6.9 GB after it and the build, 6.6 GB at the end (never near the 2 GB limit).

| Task | Command (label) | Result | Against the Linux baseline (`oracle/*-base-linux.*`, T011 and T012) |
|---|---|---|---|
| T060 | `tools/sync_linux.sh` | 6186 files synced, `sha256sum -c` passed; no file retired | |
| T061 | `cmake -B build -S .`, then `cmake --build build --config Release -j2` (`058-linux-build`) | both exit 0; **0 lines match `warning:` or `error:`** in the log: GCC 13 `-Werror` clean | |
| T062 | `ctest -R 'ShadingContract_\|ClosureMode_\|ClosureDet_\|CameraRayType_\|ShadingContext_\|HiderTracer_\|Closure_Interim' -j2` (`058-linux-label`), then `-L smallscale -j2` (`058-linux-label-small`) | **145 of 145 passed; 10 of 10 passed**; `ctest -N -L camera_ray_type` lists 10 tests, no `DISABLED` | same 145 and 10 as macOS |
| T063 | `oracle.py --check base --case A --jobs 2 --resume build/058-oracle-check.resume` (`058-linux-oracle-check`, fresh resume file, deleted after) | exit 0, 374 s, `checked 1038 renders (1038 scenes) against base: 0 differing` | zero differences against `oracle/base-linux.json` |
| T064 | `ctest -L '^determinism-sweep$' -j2 --output-junit 058-p5-sweep.xml` (`058-linux-sweep`, one job, 1591 s: it fits 2700 s, so no slices) | 915 entries, **1 failed**: `DeterminismSweep_sphere-texture3d-bake3d-reyes` (`Segmentation fault (core dumped)` in the run) | the same 915 names as `oracle/sweep-base-linux.txt` and the **same single failure** as the baseline (#122, the intermittent texture3d `bake3d` crash); run alone 5 of 5 passed |
| T065 | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j2 --output-junit 058-p5-everyday.xml` (`058-linux-full`, 980 s) | **2484 tests, 1 failed**: `TextureTile_RenderByteIdentical` (#45; fails alone 3 of 3: reproducible) | the baseline had 2474 tests and 2 failures (#45 and `Visual_sphere-texture3d-bake3d-reyes-slo`, #122). The difference: **10 added tests, all passing, none removed**; the #122 `-slo` crash did not recur this time (intermittent, so one failure fewer, inside the known set). The skipped test (`LibShader_Format_rslo_lower_minor`, exit code 77) is skipped in both |
| T065 | `ctest -L architecture -j2` (`058-linux-arch`) | **47 of 47 passed** | allowlist and metrics baseline unchanged (nothing under `tests/architecture/` changed) |

The ten added tests are the same ten as on macOS (`CameraRayType_SourceScan`, `CameraRayType_SourceScan_Fixture`, `ClosureMode_RayType_raytrace-cells`, `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-hits,raytrace-cells-slo,reyes-threads}`,
`ShadingContract_OriginClassification`). The Linux results equal the macOS ones: the label is platform-independent. The only failures are the known #45 and #122; no other test, scene or count differs from the Linux baseline.

**A network outage during T065.** The ssh session of the everyday run reset ("Connection reset by peer") and the host was unreachable for a while. The remote `cpujob` job itself survived and finished with a complete log (2484 tests, junit XML written);
the architecture step that was chained after it in the same ssh command did not run (no log existed). After the host answered again, `cpujob --status` on it said `free`, and I ran only what had not finished: the architecture check, and the #45 re-runs.
No job that had a complete log was repeated. Results copied back with `rsync`: `build/058-linux-p5/058-p5-{sweep,everyday}.xml` (under the ignored `build/`).

## Phase 6

The documents (2026-12-05; tree `018c3e86`, Phase 5 committed). Every job through `cpujob` with the 512 MB swap gate (free swap 0.66 to 1.14 GiB).

**T068, the `CLAUDE.md` authorization.** The maintainer pre-authorized, at the start of round 4's implement stage, the `CLAUDE.md` edits that the tasks plan, in the worktree only (relayed by the coordinator, 2026-12-05). T069 was therefore applied; the draft
(`claude-md-draft.md`, T067) is the diff of what was applied. The main checkout's `CLAUDE.md` was not touched. The nine hunks (line numbers of the edited file): the Testing list line for `-L camera_ray_type` (424); gotcha 28's opening sentence
`CRendererServices is version 2.9.0` (863: it still said 2.7.0 after #285's merge, a stale figure on the same sentence as the version history, corrected with it) and the 2.9.0 sentence at the end of the version list (910); gotcha 35's origin sentence (970-972); gotcha 49's replacement sentence (1204);
gotcha 50's last item, "(ray type `Camera`, ...) ... see gotcha 49" (1246); the Active Technologies bullets of 058 (1388-1391); the Recent Changes entry of 058 (1393-1399); spec 035's Recent Changes entry, "filed then: #267 ... which spec 058 addresses" (1429).
No entry names a merge hash or puts a closing keyword next to an issue number.

**Other documents** (each amended passage of a merged spec followed by `*Amended by spec 058 (2026-12-05): ...*`): `specs/029-hider-shading-separation/contracts/point-source-and-globals.md` (the producer's table row, the branch-table row, the corrected rules: camera visibility is one rule,
the traced ray is `Camera` at depth 0, the photon rule is for a traced ray, a no-ray rule after the passes); `specs/029-hider-shading-separation/data-model.md` rows 1 and 2 (`None` to `Camera`); `specs/035-closure-tree-bsdf/contracts/consumer-and-backend.md` (the interim-rule paragraph replaced);
`DEVNOTES_DETAILS/CLOSURES.md` (the consumer's sentence and the "Left to later specs" list); `DEVNOTES.md` (a status row); `NEWS.md` (one dated entry under Unreleased, no closing keyword). Spec 026 was not edited. The code comments were corrected with their files in Phases 2 and 3.

**T076, registry.** `git diff --stat e4507479 -- DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md tests/architecture` is empty: no entry needed an edit (DB-018's Direction is not extended) and none was moved to Resolved.

**T077, the SC-006 search** (the quickstart's pattern, over `src tests DEVNOTES.md DEVNOTES_DETAILS CLAUDE.md NEWS.md docs specs/029-hider-shading-separation/contracts specs/029-hider-shading-separation/data-model.md specs/035-closure-tree-bsdf/contracts`): **two hits, both allowed**:
`src/libshader/shading/rendererServices.h:91` (inside the 2.9.0 history entry) and `specs/035-closure-tree-bsdf/contracts/consumer-and-backend.md:40` (the dated amendment line). One more hit, a comment in `tests/closures/test_mode_step.cpp` that said "None for a grid, is gone", was reworded
to stop matching. No statement of the old rule remains. Output: `build/058-sc006-search.txt` (before the reword of the test comment).

**T078, doc tests and architecture.** macOS: `cpujob 058-p6-build cmake --build build --config Release -j4` exit 0; `cpujob 058-p6-docs ctest --test-dir build -R 'DocPaths|CameraRayType_SourceScan|PluginAbi_DocPaths|ClosureMode_Both' -j4`: **10 of 10 passed**
(`AreaLight_DocPaths`, `Compiler_DocPaths`, `PluginAbi_DocPaths`, `Cell_DocPaths`, `Closure_DocPaths`, the two scan tests and `ClosureMode_Both_*`); `cpujob 058-p6-arch ctest --test-dir build -L architecture -j4`: **47 of 47**.
Linux (`tools/sync_linux.sh`, 6186 files, manifest verified; remote `cpujob -j2`; `/home` 6.6 GB free before and after): build exit 0 with 0 warning lines, the same doc-test command **10 of 10**, `-L architecture` **47 of 47**.

## Phase 7: Closing

Final state of spec 058 (GitHub #267), 2026-12-05. Phases 1 to 6 are committed on the branch `058-camera-ray-type`; this record is the last edit of the implement stage.
(The header's `Baseline: 13f58c75` is T001's line, the starting tree of the spec. The branch then merged master `e1d623b0`, and every baseline after Phase 1 is on that merged tree: see "Re-baseline on e1d623b0". These are
branch-internal sync commits, not the merge of the spec into master: no merge hash and no post-merge step appear anywhere, FR-015.)

### SC-001 to SC-008 and their evidence

| SC | Result | Evidence |
|---|---|---|
| SC-001 (every camera batch is `Camera`) | met | `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-hits,raytrace-cells-slo,reyes-threads}`: 198 cells (6 settings x 11 scenes x 3 rates), zero camera batches reporting `None` (the test fails on one: 129 failing assertions in `red-runtime.log` on the starting tree, 0 now), at least one camera batch in every cell that draws, the moving patch at 17 strata on reyes and the cells (`green-matrix-counts.txt`); 145 of 145 on macOS and on Linux |
| SC-002 (`None` stays `None`) | met | the same matrix: every displacement batch (the cells' layout-capture estimate included) is `None`; `ShadingContract_OriginClassification` invariant 4 (the default origin is a no-ray batch); `case_globals_double` rows 8, 9, 12, 14 |
| SC-003 (the other rows unchanged) | met | `ShadingContract_Situations` and `_ProducerSituations` (rows 3 to 7 and 10), `OriginClassification` invariant 5 (an in-test copy of the starting classifier); the `camerahitmode "primitive"` branch is guarded by the matrix (mutation 1: 6 of 6 red) and the opacity overwrite by the oracle's `camerahitmode-*` scenes (mutation 2: 4 of 6 differ; the zbuffer pair writes no opacity) |
| SC-004 (no image, file or hash moved) | met | the byte oracle `--check base --case A`: **0 differing of 1038 scenes on macOS and 0 of 1038 on Linux**; the 915-entry determinism sweep equals its baseline on both platforms (macOS 915 of 915; Linux the one known #122 failure, as in the baseline) |
| SC-005 (no test weakened) | met | the approval table below; the audit of Phase 4 (T057): no `DISABLED`, threshold, tolerance or existing `TIMEOUT` changed, no reference file touched |
| SC-006 (no document states the old rule) | met | `CameraRayType_SourceScan` (the scan of `src/`, red on the starting tree with 2 matches, green now; its fixture run is `WILL_FAIL` and passes); the document search of Phase 6: two hits, both the permitted ones (the 2.9.0 history entry and the dated amendment line) |
| SC-007 (shape and hider independence) | met | `ShadingContract_OriginClassification` (3456 situations, invariants 1 to 3, and `ShadingSituation` has no `rasterHider`: a `requires`-expression); the matrix across reyes, zbuffer and raytrace |
| SC-008 (the architecture) | met | `ctest -L architecture` 47 of 47 at every phase on both platforms; `git diff --stat e4507479 -- tests/architecture DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` is empty: no allowlist line, metrics baseline unchanged |

### The decisions as applied

- **D1** (input edits of `case_situations.cpp`; `count(None) == 0` in `test_mode_step.cpp` and `test_mode_det.cpp`; `sit_row8_displace` also requires `(Camera, Shade, Grid)`): applied as written (Phase 2 and T034).
- **D2** (`case_point_source.cpp`'s two doubles `None` to `Camera`): applied; documentary, green before and after.
- **D3** (spec 029's `data-model.md` rows 1 and 2 with the dated amendment line): applied (2026-12-05), together with the three amendments of spec 029's contract; spec 035's consumer contract amended too; spec 026 untouched.
- **D4** (`ShadingSituation::rasterHider` removed): applied; the structural half of SC-007 is a `static_assert` in `case_origin_classification.cpp`.
- **D5** (`ClosureMode_RayType_raytrace-cells`, `CameraRayType_SourceScan` and its `WILL_FAIL` fixture): applied.
- **D6** (SC-006 scope: current documents only): applied; the merged specs' plans, validations and drafts are not searched.
- **Services version**: 2.8.0 to 2.9.0 (a MINOR step that is breaking within 2.x), the history entry above 2.8.0; no implementer or double changed.

### The approval table and the results

The approval table is in "Approval table (T033)" under Phase 2 (five approved expectation edits `None` -> `Camera`, D1 and D2 additions, D5), with the Checkpoint 2 approvals (the strata-count assertion and the collapsed rows) recorded under it.
Baselines and results: "Re-baseline on e1d623b0" (macOS oracle `5cd1c258...`, sweep 915, everyday 2473, architecture 47; Linux oracle `d86c095c...`, sweep 915 with the #122 failure, everyday 2474 with #45 and #122, architecture 47),
Phase 4 (macOS: oracle 0 of 1038, sweep 915 of 915, everyday 2483 of 2483, architecture 47) and Phase 5 (Linux: GCC 13 `-Werror` clean, label run 145, oracle 0 of 1038, sweep 915 with only the known #122 failure, everyday 2484 with only #45, architecture 47).
The mutation runs are under Phase 3 (T049) and Phase 2 (T031): the branch test (6 of 6 red), the opacity overwrite (4 of 6 oracle scenes differ), a REYES point call stating `None` (3 of 6 red) and the expected-value mutation of `_raytrace-hits` (red, then green).

### The optional Debug run (T052): skipped

Not run (the task's default; the ask-point was never raised). The two debug `assert`s of `CHider::shadeSurface()` compile out in Release and are therefore untested by the suite (plan Risk 1). The Release-effective guards are the required `origin` parameter (a missing statement does not compile) and the matrix's non-zero counts.

### For spec 060's rebase (shared files; line numbers are the final ones)

The hunks are small and separable (research R11); whichever spec merges second rebases them (060's probes shade through cells and per hit, so its receivers meet the `Camera` label):
- `src/libshader/shading/situation.cpp`: `:9-10` (header comment), `:67-73` (the no-ray return and the photon rule's traced-ray condition), `:77-78`, `:92-98` and `:103` (the camera-visibility rule replaces the grid and raster rules; the shadow rule is untouched).
- `src/libshader/shading/situation.h`: `:12-15` (header), `:28-29` (`<cstdint>`), `:34-43` (`BatchOrigin`, the comment of `ShadingSituation`), `rasterHider` removed (old `:38`), `origin` appended (`:53`).
- `src/ri/hiders/shadingProducer.cpp`: `:19-20` (`#include <cassert>`), `:32` (the new parameter), `:35-37` (the two asserts), `:60` (`situation.origin = origin;`, the `rasterHider` line removed).
- `src/libshader/shading/rendererServices.h`: `:85-94` (the 2.9.0 history block above 2.8.0) and `:207` (the constant `{2, 9, 0}`).
- `src/libshader/shading/shading.cpp`: `:1138` and `:1672` (the two tests). Nothing else in the file.
- `tests/shading_contract/CMakeLists.txt`: `:108-111` (`SHADING_CONTRACT_DLO_DIR`), `:424-428` (the two programs), `:463-476` (the six matrix registrations and the origin test), `:600-609` (the two scan tests).
- `tests/shading_contract/case_producer_situations.cpp`: `:205-219` (`expectedRow()`: rows 1 to 3 collapsed to "depth 0, outside a shadow: Camera"), `:264-275` (the scene table: three `Camera` requirements and the extra `sit_row8_displace` tuple).
Spec 060 does not step the services version; this spec took 2.9.0.

### Known coverage limits: kept and closed

Both limits of the analyze stage stand as written below and are **closed**: neither is a gap that a task left open, they are covered by construction.
- **`-P:N`**: a server's batches are made by the same `CHider` producers as the client's and the label is computed per batch from the same inputs; `-P:N` carries images and GI records, never a batch label. No rendered `-P:N` check was made; the matrix and the oracle ran at `-t:1` and `-t:4`.
- **The imager and a bare execution**: neither builds a classified batch; their `None` is the default of an unclassified batch, checked through the classifier's default and the fabricated batches of `case_globals_double.cpp` (rows 12 and 14).

### Open items and for converge

- No issue was filed by this spec. GitHub #279 (a cell's grid includes vertices no camera ray sees) and #210 (a static micropolygon's extra samples read the wrong corner) are untouched and still open. #45 (`TextureTile_RenderByteIdentical`, Linux) and #122 (the intermittent texture3d `bake3d` segmentation fault) are the known failures on Linux; the baselines carry them.
- T052 (the run of the producer asserts, which compile out in Release) was skipped at Phase 3 and run afterwards; see the T052 record at the end of this file.
- The oracle tool deviates from T004's "no other change": `env_for_render()` lists the four `build/tests/visual/lightglobals/*` shader directories (spec 059's scenes), maintainer-approved; without them 68 scenes exited 255 and the check compared nothing for them.
- The moving-patch assertion counts the strata (at least 17 camera batches for the one grid) instead of the "2 distinct times" of T023: a grid batch carries no per-point time. Approved at Checkpoint 2.
- Extra `CLAUDE.md` hunk beyond the contract's list: gotcha 28's opening sentence `CRendererServices is version 2.7.0` now says 2.9.0 (stale since #285); the coordinator kept it.
- Staged-but-uncommitted at this record's end: this file only. The oracle records of the spec (`oracle/*.json`, sidecars, sweep and everyday lists) are committed with their phases.

## Known coverage limits (analyze stage; kept and closed at T080, see Phase 7)

- **-P:N (FR-002, the edge case "A -P:N network server").** No task
  renders a scene under `-P:N`. A server makes its batches with the same
  `CHider` producers as the client, and the label is computed per batch
  from the same inputs (research R8). The oracle and the matrix run
  `-t:1` and `-t:4`; the `-P:N` path carries images and GI records,
  never a batch label. Covered by construction, not by a test.
- **The imager and a bare execution (SC-002, US2 AS4).** Neither builds
  a classified batch: the imager builds no `ShaderGlobals`, and a bare
  execution is the library facade. Their `None` is the default of an
  unclassified batch. It is checked through the classifier's default
  (`ShadingContract_OriginClassification`, invariant 4) and the
  fabricated batches of `case_globals_double.cpp` (rows 12 and 14), not
  through a rendered producer.

## T052: the producer's debug asserts, run with assertions enabled (macOS, 2026-12-06)

Result: **both `shadeSurface()` asserts (`src/ri/hiders/shadingProducer.cpp:35-36`) were compiled in and neither fired.** Every check of the two programs passed except the child-exit-status check, which fails only on GitHub #295 (below).

- **Configure.** `build-debug`, same vcpkg environment as `build/` (`VCPKG_ROOT`, `VCPKG_INSTALLED_DIR`, triplet `arm64-osx-openrender`): `cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O1 -g" "-DCMAKE_C_FLAGS_RELWITHDEBINFO=-O1 -g"`. This is **not** the plain `Debug` the task names: a `Debug` tree (`-g -O0`) fails to link `libRSLRuntime` on the vcpkg LLVM 23.1.1 (`Undefined symbols ... typeinfo for llvm::ErrorInfoBase`, referenced from `llvmJit.cpp.o`; the `-O0` code keeps an `ErrorInfo` vtable that the Release `-O3` build drops, and the vcpkg LLVM carries no RTTI). `llvmJit.cpp` is not changed by this spec; filed as GitHub #299. `-O1 -g` with no `-DNDEBUG` keeps every `assert` live (`NDEBUG` appears in no `flags.make` of the tree) and is the nearest tree that links. The root `CMakeLists.txt` adds `-DNDEBUG` only under `CONFIG:Release`.
- **Build.** `cmake --build build-debug --target test_shading_contract_camera_ray_type test_shading_contract_producer_situations -j4` (about 1 minute), then `--target plugin_implicit_good plugin_dlo_good` (the two `good.dsply` fixtures that the implicit and DSO scenes load through `SHADING_CONTRACT_IMPLICIT_DIR` and `SHADING_CONTRACT_DLO_DIR`; the first run without them failed the implicit and DSO scenes with `Failed to find "good.dsply"`). The shaders come in through the two programs' `add_dependencies`.
- **Run.** `~/.claude/bin/cpujob 058-debug ctest --test-dir build-debug -R 'ShadingContract_CameraRayType|ShadingContract_ProducerSituations' -j4 --output-on-failure`: 7 tests (`ProducerSituations` and the six `CameraRayType_*` settings), 0 passed, 7 failed.
- **Evidence.** 213 `Assertion failed:` lines, every one `(numXforms == 0), function check, file stats.cpp, line 278` (GitHub #295, an in-process `RiEnd` in a Debug-style build). 213 = 15 scenes of `ProducerSituations` + 198 scene-and-rate children of the matrix (6 settings x 11 scenes x 3 rates), and each is one `FAIL: status == 0` (`case_producer_situations.cpp:293`, `case_camera_ray_type.cpp:296`: the child aborted at `RiEnd`). No other `FAIL` line, no `shadeSurface` or `shadingProducer.cpp` assertion text. The children report their batches before `RiEnd`, so every shading call had run: `ProducerSituations` 5416 passed, 15 failed (the 15 are the status checks); the matrix, per setting, 168 to 171 checks passed (reyes 171, zbuffer 168, raytrace-cells 171, raytrace-hits 168, reyes-threads 171, raytrace-cells-slo 171) with 33 failures each, all of them the `status` check. The implicit and DSO scenes report 1 camera batch each at rate 1.
- **Not done.** The tests were not made to pass: nothing was changed, no reference or threshold touched, and #295 is untouched.

## Master sync (7a4e2c9c)

Master `7a4e2c9c` (GitHub #297: texture lookups take a `fill`, probe shader `painted_grey.sl`, the shader count is 138, four texture-tile references re-captured; GitHub #282: the bilinear intersectors accept 0 <= u, v <= 1, 64 `SharedEdge282_*` tests) was merged into the branch with `--no-ff --no-commit` (merge not committed at this record; `MERGE_HEAD` untouched). The coordinator resolved `CLAUDE.md` (Testing block: the `camera_ray_type` line and master's 138-shader `rslcompile` line) and `NEWS.md` (date-ordered union). No conflict marker remains; no file is deleted by the merge. Master alone was validated by the bug-fix session: macOS everyday 2538 of 2538, sweep 915 of 915; Linux 2538 of 2539 (#45), sweep 915 of 915. CLAUDE.md "Spec-kit agent rules": the worktree's and the main checkout's copies of the section are identical; followed.

Every job ran through `cpujob` (macOS `-j4`, `-j2` for the sweep and the oracle; Linux `-j2`, one remote chain at a time) with the Mac swap gate (512 MB free) checked as a separate step before each job; Linux `/home` 6.0 to 6.3 GB free throughout. Only `openrender-058` of the host was touched.

### macOS (Darwin, arm64, Apple clang), tree = HEAD `e8dd1894` + master `7a4e2c9c`, staged

| Step | Command (label) | Result |
|---|---|---|
| build | `cmake --build build --config Release -j4` (`s058-sync-build`) | exit 0; 0 lines match `warning:` or `error:` |
| everyday | `ctest --test-dir build -LE 'determinism-sweep\|gi_determinism_long' -j4 --output-on-failure` (`s058-sync-everyday`) | **2548 of 2548 passed**, 307 s, 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77, as in every earlier run). 2548 = master's 2538 + the 10 `camera_ray_type` tests of 058 |
| sweep | `ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure` (`s058-sync-sweep`) | **915 of 915 passed**, 626 s; the 915 names are exactly those of `oracle/sweep-base-macos.txt` (058 adds none) |

**Byte oracle (the macOS baseline had to be re-taken on master).** The record of the "Re-baseline on e1d623b0" section (`oracle/base-macos.json`) is of the tree before master's #282 and #297, so a check against it also sees master's own changes:
`cpujob s058-sync-oracle-check python3 -I specs/058-camera-ray-type/tools/oracle.py --check base --case A --jobs 2 --resume build/s058-oracle-check.resume` gave **13 differing of 1038** (`subdiv-hierarchical-override-photon` and the twelve `volume-csg-fragment-*` scenes; the 12 are the `none`/default pair x `reyes`/`raytrace`/`zbuffer` x `.rslo`/`.slo`).
To attribute them, a baseline was taken on master itself: `oracle.py --record master-base --jobs 2 --resume ...` (`s058-sync-oracle-master`, 1038 scenes, reyes 475, raytrace 390, zbuffer 156, photon 17; **the same 14 scenes at `exit 255`** as every earlier record; sha256 `a7a925c8...`; `oracle/master-base-macos.json`, sidecar `oracle/master-base-macos.commit.txt`). It was recorded with the unchanged 058 `oracle.py`, rooted at a scratch directory of symlinks onto the clean master worktree `fix-257-gather-zero-samples` (HEAD `7a4e2c9c`, `git status` clean at the time, its `build/` not rebuilt during the run because the cpujob lock was held; `orender` sha256 `70b916da...`), so that no file of any other tree was written. Master's baseline differs from `base-macos.json` in exactly those same 13 scenes (checked by comparing the two records scene by scene: the other 1025 scenes' file hashes are equal): the 13 are master's (#282's shared-edge hits and the `subdiv-hierarchical-override-photon` scene and reference master changed), not 058's.
`cpujob s058-sync-oracle-check2 python3 -I specs/058-camera-ray-type/tools/oracle.py --check master-base --case A --jobs 2 --resume build/s058-oracle-check2.resume` (fresh resume file): exit 0, 222 s, **`checked 1038 renders (1038 scenes) against master-base: 0 differing`**; no scene added or removed.

### Linux (Ubuntu 24.04, GCC 13 `-Werror`, 2 cores), tree `openrender-058`

| Step | Command (label) | Result |
|---|---|---|
| sync | `tools/sync_linux.sh` | 6195 files synced, `sha256sum -c` passed; no file retired (the merge deletes none) |
| configure and build | `cmake -B build -S .`; `cmake --build build --config Release -j2` (`s058-sync-linux-cfg`, `-build`) | exit 0, 0 lines match `warning:` or `error:` |
| everyday | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j2 --output-on-failure` (`s058-sync-linux-everyday`) | 2549 tests (2538 + 10 + the Linux-only `IPCDisplayTests`), 1003 s; **2 failed, both known**: `TextureTile_RenderByteIdentical` (#45) and `Visual_sphere-texture3d-bake3d-reyes-slo` (`Segmentation fault (core dumped)`, #122); 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77) |
| #122 re-run alone | `ctest -R '^Visual_sphere-texture3d-bake3d-reyes-slo$' -j1` (`s058-sync-linux-bake3d`) | passed (1 of 1), as in every earlier Linux run |
| sweep | `ctest -L '^determinism-sweep$' -j2 --output-on-failure` (`s058-sync-linux-sweep`) | **915 of 915 passed**, 1589 s, no segmentation fault (the #122 `bake3d` sweep crash did not recur) |

**Linux byte oracle.** `oracle.py --check base --case A --jobs 2` against `oracle/base-linux.json` (the pre-master Linux record; `s058-sync-linux-oracle`): **23 differing of 1038**: the same 13 scenes as on macOS plus ten `subdiv-*` raytrace and photon scenes (`subdiv-facevarying-seam-{photon,raytrace}`, `subdiv-hierarchical-override-invalid-raytrace`, `subdiv-hierarchical-tag-override-precedence-raytrace`, `subdiv-new-tags-{badvalue-raytrace,photon,raytrace,with-hole-raytrace}`, `subdiv-tag-facevaryinginterpolateboundary-raytrace`, `subdiv-tag-facevaryingpropagatecorners-raytrace`); the list is `oracle/master-sync-linux-scenes.txt`. The Mac record shows none of the ten moving between the two baselines, so to attribute the 23 a Linux baseline on master was taken in the same tree, on those 23 scenes only:
(1) `git archive 7a4e2c9c` unpacked to `build/master-export` on the host, then `rsync -rlpc` over the tree excluding `/specs`, `/CLAUDE.md`, `/NEWS.md`, `/DEVNOTES*` (the files that differ are master's versions; the files only 058 has are not compiled by master's CMake lists); `cmake -B build -S .`, `cmake --build build --config Release -j2` (`s058-sync-linux-mcfg`, `-mbuild`, both exit 0); `oracle.py --record master-base-sub --scenes oracle/master-sync-linux-scenes.txt --jobs 2` (`s058-sync-linux-moracle`): 23 scenes (photon 3, raytrace 12, reyes 4, zbuffer 4), none with a non-zero status, `oracle/master-base-sub-linux.json` (sha256 `1828a0de...`);
(2) `tools/sync_linux.sh` again (6199 files, `sha256sum -c` passed: the tree is the merged tree again, `build/master-export` removed), configure and build (0 warning lines), then `oracle.py --check master-base-sub --case A --scenes oracle/master-sync-linux-scenes.txt --jobs 2` (`s058-sync-linux-rcheck`): **`checked 23 renders (23 scenes) against master-base-sub: 0 differing`**; `ctest -L 'camera_ray_type|smallscale' -j2` on the restored build: 20 of 20 passed.
So on Linux the other 1015 scenes equal `base-linux.json`, and the 23 that moved equal master's own output: **0 outputs differ from master on either platform**, and the ten Linux-only subdiv moves are master's (#282's edge hits on Linux), not 058's. The everyday and sweep runs above were taken on the merged build before the master baseline step; the tree and `src/` are the same files afterwards (`sha256sum -c`), and the restored build passed the oracle subset and the 20 label tests.

### Known failures
Only #45 (`TextureTile_RenderByteIdentical`, Linux) and #122 (the intermittent `bake3d` crash, Linux everyday; passed alone). Nothing else was red on either platform. No test, threshold or reference was changed; no commit was made.

### Files
`oracle/master-base-macos.{json,commit.txt}`, `oracle/master-base-sub-linux.json`, `oracle/master-sync-linux-scenes.txt` (new, staged).

## Master sync (94ef20f9)

Master `94ef20f9` (GitHub #298, `7958d706`: `CRibOut::RiOptionV` writes 7 more option classes and 10 more tokens, with `test_ribout_option_classes`; GitHub #257, `04fe49e9`: `gather()` with a sample count of 0 or less runs no pass, in `shading.cpp`, `bundles.{h,cpp}` and `giFunctions.h`, with the `gatherzero-scenes.cmake` visual scenes and the probe shader `gatherzero257_probe.sl`; a scene that gathers with 1 or more samples is byte-identical) was merged into the branch with `--no-ff --no-commit` on top of HEAD `1d406d6f` (merge not committed at this record; `MERGE_HEAD` untouched). The coordinator resolved `NEWS.md` (date order); no conflict marker remains and the merge deletes no file. Master alone was validated by the bug-fix session: macOS everyday 2571 of 2571, sweep 915 of 915; Linux everyday 2571 of 2572 (#45), sweep 915 of 915. CLAUDE.md "Spec-kit agent rules": the section is the same in the worktree's and the main checkout's copy (the merge brings no CLAUDE.md change); followed.

Every job ran through `cpujob` (macOS `-j4`, `-j2` for the sweep and the oracle; Linux `-j2`, one remote chain at a time) with the Mac swap gate (512 MB free) checked as a separate step before each job (free 848 to 1219 MB); Linux `/home` stayed at 5.1 to 5.9 GB free. `CPUJOB_TIMEOUT` untouched, no job timed out (the macOS architecture job and the Linux chain waited 55 to 85 minutes in the queue behind other specs' jobs and none was killed). Only `openrender-058` of the host was touched.

### macOS (Darwin, arm64, Apple clang), tree = HEAD `1d406d6f` + master `94ef20f9`, staged

| Step | Command (label) | Result |
|---|---|---|
| build | `cmake --build build --config Release -j4` (`s058-sync2-build`) | exit 0; no compiler `warning:` or `error:` (6 linker `ld: warning: ignoring duplicate libraries` lines, as in every build of the tree) |
| everyday | `ctest --test-dir build -LE 'determinism-sweep\|gi_determinism_long' -j4 --output-on-failure` (`s058-sync2-everyday`) | **2581 of 2581 passed**, 321 s, 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77, as in every earlier run). 2581 = master's 2571 + the 10 `camera_ray_type` tests of 058 |
| sweep | `ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure` (`s058-sync2-sweep`) | **915 of 915 passed**, 717 s (058 adds none; master's 915) |
| architecture and camera_ray_type | `ctest --test-dir build -L 'architecture\|camera_ray_type' -j4 --output-on-failure` (`s058-sync2-arch`) | **57 of 57 passed** (47 `architecture`, 10 `camera_ray_type`), 10 s |

**macOS byte oracle.** `python3 -I specs/058-camera-ray-type/tools/oracle.py --check master-base --case A --jobs 2` (`s058-sync2-oracle-check`; `master-base-macos.json` is the record on master `7a4e2c9c`, the last after-sync record): exit 0, 224 s, **`checked 1038 renders (1038 scenes) against master-base: 0 differing`**. So #298 and #257 move no scene of the 1038 on macOS, and no scene differs from master: nothing to attribute. (The tool has no check against a record on `94ef20f9` itself; none is needed, since the tree with master `94ef20f9` renders every scene as master `7a4e2c9c` did.)

### Linux (Ubuntu 24.04, GCC 13 `-Werror`, 2 cores), tree `openrender-058`

| Step | Command (label) | Result |
|---|---|---|
| sync | `tools/sync_linux.sh` | 6202 files synced, `sha256sum -c` passed; no file retired (the merge deletes none) |
| configure and build | `cmake -B build -S .`; `cmake --build build --config Release -j2` (`s058-sync2-linux-cfg`, `-build`) | exit 0, 0 lines match `warning:` or `error:` |
| everyday | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j2 --output-on-failure` (`s058-sync2-linux-everyday`) | 2582 tests (master's 2572 on Linux, which includes the Linux-only `IPCDisplayTests`, + the 10 `camera_ray_type` tests), 1033 s; **2581 passed, 1 failed, known**: `TextureTile_RenderByteIdentical` (#45); 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77). The #122 `bake3d` crash did not recur |
| sweep | `ctest -L '^determinism-sweep$' -j2 --output-on-failure` (`s058-sync2-linux-sweep`) | **915 of 915 passed**, 1614 s |

**Linux byte oracle.** `oracle.py --check base --case A --jobs 2` against `oracle/base-linux.json` (`s058-sync2-linux-oracle`): **23 differing of 1038**, the same 23 scenes as at the previous sync (the list is identical to `oracle/master-sync-linux-scenes.txt`, checked by `diff`: the 13 scenes that also moved on macOS plus the ten Linux-only `subdiv-*` raytrace and photon scenes); the other 1015 scenes equal `base-linux.json`, so #298 and #257 add no differing scene. The 23 were attributed at the previous sync to master `7a4e2c9c` (#282, #297): `oracle.py --check master-base-sub --case A --scenes oracle/master-sync-linux-scenes.txt --jobs 2` (`s058-sync2-linux-oracle2`, the record of master `7a4e2c9c` on those 23 scenes, taken then): **`checked 23 renders (23 scenes) against master-base-sub: 0 differing`**. So on Linux no output differs from master either; no new baseline had to be taken (the master worktree of `94ef20f9` is not needed: a scene of #257's reach would have shown as a 24th differing scene or a difference on one of the 23).

### Known failures
Only #45 (`TextureTile_RenderByteIdentical`, Linux everyday). #122 (the intermittent `bake3d` crash) did not recur on either run, so no re-run alone was needed. Nothing else was red on either platform. No test, threshold or reference was changed; no commit was made.

### Files
No new oracle record: `oracle/master-base-macos.{json,commit.txt}`, `oracle/master-base-sub-linux.json` and `oracle/master-sync-linux-scenes.txt` of the previous sync are the baselines used and are unchanged. This section of `validation.md` is the only file of 058 changed by this sync.

## Master sync (90ea94ed)

Master `90ea94ed` (GitHub #299, `f6013daa`: build flags only: `-fno-rtti` on `llvmJit.cpp` and `llvmJitMetadata.cpp` when LLVM reports `LLVM_ENABLE_RTTI` OFF in the root `CMakeLists.txt` and `src/libshader/shading/CMakeLists.txt`; the archcheck filter `isStdTypeinfo`; the new test `Link_JitRttiMatchesLLVM` in `tests/link`; NEWS and CLAUDE.md gotcha 53; no rendering code changes) was merged into the branch with `--no-ff --no-commit` on top of HEAD `89ea588d` (merge not committed at this record; `MERGE_HEAD` is `90ea94ed`, no conflict). This was a short round agreed with the maintainer: no determinism sweep and no byte oracle (a build-flag change moves no render; the previous sync's oracle records stay the baselines). CLAUDE.md "Spec-kit agent rules": the section is identical in the worktree's and the main checkout's copy; followed.

Every job ran through `cpujob` (macOS `-j4`; Linux `-j2`, one remote chain at a time) with the Mac swap gate (512 MB free) checked as a separate step before each job (free 1029 to 1457 MB); Linux `/home` stayed at 5.0 GB free. `CPUJOB_TIMEOUT` untouched and no job timed out (the macOS build and the Linux chain waited behind other specs' jobs; none was killed). Only `openrender-058` of the host was touched.

### macOS (Darwin, arm64, Apple clang), tree = HEAD `89ea588d` + master `90ea94ed`, staged

| Step | Command (label) | Result |
|---|---|---|
| build | `cmake --build build --config Release -j4` (`s058-sync3-build`; CMake re-configured itself for the changed `CMakeLists.txt`) | exit 0; no compiler `warning:` or `error:` (6 linker `ld: warning: ignoring duplicate libraries` lines, as in every build of the tree) |
| everyday | `ctest --test-dir build -LE 'determinism-sweep\|gi_determinism_long' -j4 --output-on-failure` (`s058-sync3-everyday`) | **2582 of 2582 passed** (100%), 414 s, 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77, as in every earlier run). 2582 = the previous sync's 2581 + `Link_JitRttiMatchesLLVM` |
| architecture | `ctest --test-dir build -L architecture -j4 --output-on-failure` (`s058-sync3-arch`) | **47 of 47 passed**, 9 s |
| link | `ctest --test-dir build -L link -j4 --output-on-failure` (`s058-sync3-link`) | **11 of 11 passed**, 9 s, `Link_JitRttiMatchesLLVM` among them (Passed) |
| camera_ray_type | `ctest --test-dir build -L camera_ray_type -j4 --output-on-failure` (`s058-sync3-cameraray`) | **10 of 10 passed**, 1 s |

### Linux (Ubuntu 24.04, GCC 13 `-Werror`, 2 cores), tree `openrender-058`

| Step | Command (label) | Result |
|---|---|---|
| sync | `tools/sync_linux.sh` | 6203 files synced, `sha256sum -c` passed; no file retired |
| configure and build | `cmake -B build -S .`; `cmake --build build --config Release -j2` (`s058-sync3-linux-cfg`, `-build`) | exit 0, 0 lines match `warning:` or `error:` |
| everyday | `ctest -LE 'determinism-sweep\|gi_determinism_long' -j2 --output-on-failure` (`s058-sync3-linux-everyday`) | 2583 tests (macOS's 2582 + the Linux-only `IPCDisplayTests`), 1054 s; **2580 passed, 3 failed, all known**: `TextureTile_RenderByteIdentical` (#45) and `Visual_sphere-texture3d-bake3d-reyes` and `-slo` (the intermittent `bake3d` crash, #122: a segfault); 1 skipped (`LibShader_Format_rslo_lower_minor`, exit code 77) |
| #122 re-run alone | `ctest -R '^Visual_sphere-texture3d-bake3d-reyes(-slo)?$' -j1 --output-on-failure` (`s058-sync3-linux-rerun122`) | **2 of 2 passed** (1.4 s and 0.4 s) |

### Known failures
Only #45 (`TextureTile_RenderByteIdentical`, Linux everyday) and #122 (the two `bake3d` visual tests, Linux everyday; both passed when re-run alone). Nothing else was red on either platform. No test, threshold or reference was changed; no commit was made. `Link_JitRttiMatchesLLVM` passes on macOS; on Linux it passed inside the everyday run (0.03 s).

### Files
This section of `validation.md` is the only file of 058 changed by this sync.
