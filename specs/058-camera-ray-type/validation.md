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

### Where Phase 1 stopped (coordinator instruction, 2026-12-05)

Master moved to `e1d623b0` (#285, services 2.8.0). The maintainer wants each spec
to merge master at its next phase boundary and re-take its baselines on the merged
tree, so **T011 (Linux oracle) and T012 (Linux failing sets) were not run on the
old base, and T013 is not complete**: the macOS baselines above and the Linux
tree are recorded; the Linux baselines, and the macOS ones, are to be re-taken on
the merged tree (the coordinator's re-baseline brief follows the merge). The
architecture check run before this report: `ctest --test-dir build -L architecture`
47 of 47 passed.

## Phase 2

## Phase 3

## Phase 4

## Phase 5

## Phase 6

## Phase 7

## Phase 8

## Known coverage limits (analyze stage, kept and closed at T080)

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
