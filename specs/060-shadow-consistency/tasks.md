---

description: "Task list for spec 060, one traced shadow() for every shader type (GitHub #286)"
---

# Tasks: shadow() Consistent with the RISpec, Pixar's Ray-Tracing Note and Pixie

**Input**: Design documents from `specs/060-shadow-consistency/` (spec.md, plan.md, research.md, data-model.md, quickstart.md,
contracts/shadow-builtin.md, contracts/solar.md, contracts/compiler-diagnostics.md, contracts/internal-interfaces.md, checklists/requirements.md)

**Prerequisites**: spec.md and plan.md are done. The maintainer's decisions 1 to 7 (#286), the clarify answers (2026-12-02) and the plan's Q1 to Q6
(2026-12-03, all as recommended) are settled and are not reopened here. Design rule R17 (approved): every ray 060 adds goes through
`traceTransmission`'s bundle path (`libshader::traceBundle`, gated by `enterRayLevel()`), and any single-ray probe uses the gated
`libshader::traceRay`/`ITracer::traceRay` or `occluded`, never `CHider::traceRayImpl`.

**Starting tree**: master `13f58c75` (#288's probe-depth gate and #291's scale-free `Ng` fallback included) merged into this branch; the branch is that tree plus the spec 060 artifacts. T001 checks it by
ancestry of `13f58c75` and by an empty source diff against it, and records the baseline hash in validation.md (T162 and T164 read it from there), never by a hash of the branch tip. "The starting tree" below means the tree of T001 with no 060 source
change; the artifacts kept at T008 and the records of T010 to T013 stand for it.

**Tests**: requested by the spec (SC-001 to SC-010) and by constitution Principle III. Every behaviour change has its test written first and
seen red on the code without the change; the exceptions are named where they occur (#148's nested test and the guards, which are expected green).

**Organization**: the ten phases of plan.md's outline are kept as phase boundaries (the maintainer pauses at every phase), with one split and one
move (see "Reordered against the plan"). Phase 1 Baselines, Phase 2 Foundational, Phases 3 to 10 one per user story group, Phase 11 Validation and
closing. Story labels: US1 a surface traces toward the light; US2 solar length and cone; US3 parameters and forms; US4 deprecations and the compiler
warning; US5 still frames; US6 maps; US7 the probes and #148; US8 documents. Phases 1, 2 and 11 carry no story label.

**Decisions approved at the tasks stage (2026-12-04, all as recommended)**: D1 red tests behind `OPENRENDER_060_RED_TESTS`; D2 two trace-replay re-records; D3 the Linux baseline and then the final tree in `openrender-060`; D4 `test_libshader_compiler_table_drift --emit` through `cpujob` after the maintainer confirms (a named exception); D5 no OIIO-on tree; D6 `otexmake`'s exit status unchanged, #172 and #174 named only; D7 the fix/276 shaders copied read-only with SHA-256s; D8 the document fixes (SC-004 limited to the 59 shipped shaders and the 78 probes, `"sampleBase"` per research F5, the base tree, the shader count, the 40 `Shadow276_*` probes without `hits` variants, the oracle records in `oracle/`, the page-image step, the nested test names); D9 helper extraction into `solarCone.h` allowed; D10 the compatibility rule as a pure function.

**Decisions approved at the analyze stage (2026-12-04, all as recommended)**: A1 the base is master `13f58c75` (T001, T162, T164; `-L smallscale` joins the guard lists T010 and T159); H1 `cl_gate_probe`'s redefinition moves to the end of Phase 3 (T049 to T051) so the Phase 6 compiler warning meets no unnamed shader; H2 the two #236 exceptions print one warning per call site, two each (T093); H3 the Linux baseline export keeps `specs/` except `specs/060-shadow-consistency` (T164); H4 approving this tasks.md satisfies Constitution III's "User approved" (plan.md, Constitution Check), no extra pause; M1 one precedence for the `solar` direction (research R4, contracts/solar.md, data-model section 3; a volume step takes `axis`); M2 the R17 grep repeats at the Phase 5 gate and T162, the four-point `maxdepth` case is in T071; M3 a confirmation pause before the `--emit` run (T076); M4 a test that cannot compile yet lives in its own guarded executable (T020); M5 #273 is a recorded risk with a two-loop case (T056); M6 zbuffer joins the `surface_*` and `solarcone` pixel cases (T022, T055); L1 to L3 wording.

**Reordered against the plan** (plan.md "Implementation outline", step 1):
- The `Shadow276_*` port and its red run (M1) move from "Baselines" to Phase 2, because the suite directory `tests/shadow/` (Q5) has to exist to
  host them; Phase 1 stays free of any test or source change.
- #148's nested test (M7) is written and run on the starting tree's production code in Phase 2 (test-only change, Debug JIT-off tree built in
  Phase 1); Phase 9 only re-runs it and writes the record.
- The spec 026 trace-replay re-record happens twice, each after approval: at the end of Phase 3 (the far end and the origin) and of Phase 5 (the
  ignored `"bias"`), so that every phase ends green.
- The plan's "the interior-and-exterior wording to the docs session" and the site page images stay as in the spec's clarify answer: measured here,
  re-rendered by the docs session (T145).
- `cl_gate_probe`'s redefinition (its approval pause, its edit and its run) moves from Phase 9 to the end of Phase 3 (T049 to T051): the compiler warning of Phase 6 would otherwise meet it unfixed. The mutation run of both probes stays in Phase 9 (T133).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run alongside the other [P] tasks of its group (different files, no dependency, no build between them).
- **PAUSE**: the agent stops and reports; it continues only on the maintainer's go-ahead. Every phase ends with one; so does every reference or
  expectation change (the diff is shown first) and every `CLAUDE.md` edit (drafted, paused, applied in a separate task).
- Paths are relative to the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/060-shadow-consistency`. Line numbers are not given:
  find an anchor by its name (T003 records where each is). Files named in plan.md's "Source code" list are the edit list.

## Conventions every task follows

- **Builds and tests** run only as `~/.claude/bin/cpujob s060-<label> <command>` (one machine-wide lock, `nice -n 19`). `-j4` at most; `-j2` for the
  determinism sweep, the oracle and every Linux job. Never `-j8`, never a bare `-j`. Never change `CPUJOB_TIMEOUT`: a job that exits 124 is split
  smaller and re-run alone. A foreground job stays under 10 minutes: split a long build by `cmake --build ... --target <t>` groups and a long ctest
  by `-I <start>,<end>` index ranges (read the count with `ctest -N`), measure the first chunk and size the rest from it. A job that cannot be split
  below 10 minutes (the first full build, the Debug build, the Linux jobs) is marked **(long)**: run it with `run_in_background`, output
  redirected to the log the task names, and wait for the completion notice; do not poll it.
- **Swap gate (heavy Mac jobs)**: a task marked **(heavy)** first runs `sh specs/054-shading-rate-all-hiders/tools/swapcheck.sh` (exit 1 = less than
  1 GiB of swap free: `--wait 30`, then stop and report if still short). Heavy: every build that compiles more than one object, the everyday run,
  the sweep, the oracle, the Debug tree, any chunk of those.
- (corrected 2026-12-05 at implement: the sweep tests are named `DeterminismSweep_shadow060-<scene>-<hider>-<format>`, so every selector `-R Determinism_shadow060` of this file, which matched nothing, now reads `-R DeterminismSweep_shadow060`.)
- Never run a test binary directly (use `ctest`), never a debugger, never `nohup`. No git command inside a test or a build step.
- **Never commit, merge or push.** A phase ends with `git add` of its files and a PAUSE; the maintainer commits. Decline any spec-kit auto-commit hook.
- **Never widen a threshold, never disable or relabel a test** to get green. A reference or an expectation that must change is a PAUSE task: the diff
  is shown, the maintainer approves it (one scene or one file at a time), and only then is it re-captured.
- **No task names a hash it expects HEAD to be, or depends on the merge of this spec.** No closing keyword is written next to an issue number in any
  file this spec touches. Issues this spec covers are named in `(GitHub #NN)` form only; #271 (its `L`/`Cl`/`Ol` half is out of scope, FR-022), #279
  and #174 are named, never closed. Registry entries (`DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`) move to Resolved with the spec number and the date
  if one moves (none is expected).
- Clang-format: only on a file recorded as clang-format clean at T004, with the repo's `.clang-format`; any other file is edited by hand in its own style.
- Principle VIII: no include or link edge outside the allowed table; `tests/architecture/allowlist.txt` is never edited (FR-033).
- **Phase gate** (named G1 to G4 where a phase cites it): G1 `~/.claude/bin/cpujob s060-<p>-arch ctest --test-dir build -L architecture -j4
  --output-on-failure` (needs a complete build); G2 the pinned-byte checks `-R 'Shaders_BytesUnchanged|ShaderCompilerImmutability|Compiler_Bytes137|
  Sloinfo_Output137|ShaderMetadata_Shipped'`; G3 `-L probe_depth` (8 tests) and `-L shadow236` green and unchanged; G4 the oracle's `--check`/`--diff`
  against the T013 record, every moved scene listed in validation.md.

---

## Phase 1: Baselines and inventory (setup, no story, no source or test change)

**Purpose**: keep the starting tree's outputs before the first source edit, record its failing sets, and write the scripts the later phases use.

**Pause**: the maintainer reviews the baseline.

- [X] T001 Confirm the starting tree: `git merge-base --is-ancestor 13f58c75 HEAD` succeeds and
  `git diff --stat 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'` is empty (the branch is master `13f58c75`, with #288 and #291, plus the 060 artifacts). Keep the output of `git rev-parse 13f58c75`
  and `git rev-parse HEAD` as "the baseline hash" for T002 to write into validation.md (T162 and T164 read it from there), and record `git status --short` (clean apart from `specs/060-shadow-consistency/`).
  A failed check is reported before anything else is done.
- [X] T002 Create `specs/060-shadow-consistency/validation.md` with empty sections: starting tree, baseline hash and overlap state; clang-format table; baseline failing sets (macOS everyday run, sweep, Linux);
  red evidence per phase; FR-006 and FR-010 inventories; moved-image and moved-reference lists (one subsection per scene or file, with cause and approval);
  new sweep entries and counts; M1 to M10 results; #148 record; #279 shadow-ray share (M8); Linux results; findings reported; SC-001 to SC-010 table.
- [X] T003 [P] Re-check the plan's anchors in this tree by name and record file and function in validation.md (read-only greps; no edit): `SHADOWEXPR_PRE`/`SHADOWEXPR`/`SHADOWEXPR_POST`
  (`src/libshader/shading/shaderFunctions.h`), `CShadingContext::jitEnvironment`, `op_shadow_f_v3`/`op_shadow_c_v3` (`shading.cpp`, `rslOps.{h,cpp}`), `traceTransmission`
  (`executeMisc.cpp`), `CShadedLight` (`shading.h`), the five light-save sites of research R2 (`saveLighting` and the ambient entry in `execute.cpp`, `ILLUMINATEEND_PRE`/`SOLAREND_PRE`
  in `shaderOpcodes.h`, `jitIlluminateEnd`/`jitSolarEnd`, the two ambient sites in `shading.cpp`, `photon.cpp`), `SOLAR1EXPR_PRE`/`SOLAR2EXPR_PRE`/`jitSolar0Begin`/`jitSolarBegin`,
  `CEnvironmentLookup`/`CTraceLookup` (`shaderPl.{h,cpp}`), `textureOptions()`, `TextureOpt` (`src/ri/texture/textureSystem.h`), `noteObject` (`src/ri/render/rendererFrame.cpp`),
  `SShaderParameterHooks` (`src/ri/state/shaderParameterHooks.h`), `CTextureSystem::handle`, `CTiffImageInput::readImage`, `sourceFormat`, `CIlluminationLoop::getCode`,
  `CBuiltinExpression::getCode`, `SLO_FORMAT_MINOR` (`src/common/sloFormat.h`), the `kRendererServicesVersion` value (expect 2.7.0), and the callers of `CHider::traceRayImpl`
  (R17: bundle continuation rays, `CRaytracer::probeDepth`, the photon bounce only). Also read, without editing, spec 058's state (`git -C ../058-camera-ray-type log -1`,
  `git diff --stat master...058-camera-ray-type -- src/libshader/shading/shading.cpp src/libshader/shading/executeMisc.cpp`) for the overlap note of plan.md. A missing anchor is reported.
- [X] T004 [P] Record in validation.md the clang-format status of every file on the edit list, by `clang-format --dry-run -Werror` on the HEAD version of each (`rslo.y` and the
  generated parsers are noted, not formatted). A file that is not clean is edited by hand and never reformatted.
- [X] T005 Linux tree check, read-only: `ssh -o HostKeyAlias=ubuntu-2404-desktop.v2-labs.io juvenal@172.16.32.138 'ls -d /home/juvenal/Projects/Development/CLI/openrender-060'` must report the tree
  absent. Record the answer. If the tree exists, stop and report. Nothing on the host is created, changed or deleted here, and `openrender`, `openrender-029` and `openrender-038` are never touched.
- [X] T006 **(heavy)** Configure the build. This worktree has no `build/`: `~/.claude/bin/cpujob s060-config cmake -B build -S . -DCMAKE_BUILD_TYPE=Release` with the shared vcpkg environment of CLAUDE.md
  (`VCPKG_ROOT`, `VCPKG_INSTALLED_DIR` as in the maintainer's profile; the profile is never edited; the main checkout's `build/` is never configured or touched). If the variables are not set, report
  before configuring.
- [X] T007 **(heavy, long)** Build the starting tree in the background, log `build/start-tree-build.log`, chunked by `--target` groups from `cmake --build build --target help` (libraries, then `orender`,
  `oshader` and the CLIs, then the test executables) so no chunk reaches `CPUJOB_TIMEOUT`: `~/.claude/bin/cpujob s060-build0-<chunk> cmake --build build --target <t...> -j4`, ending with a plain
  `cmake --build build --config Release -j4`. Zero errors and zero first-party warnings; a failure is reported before going on.
- [X] T008 Keep the starting tree's artifacts (plain `cp` and `nm`, light commands) before any source edit: `build/start-tree/` holds `build/shaders/*.slo` and `*.rslo`, a copy of `build/src/oshader/oshader`,
  the sorted exported `op_*`/`rsl_*` symbols of `libRSLRuntime` (`op_symbols.txt`), and the values of `kRendererServicesVersion` and `SLO_FORMAT_MINOR`. The copied `oshader` is the reference compiler
  of the one-off byte comparison at T092 and the "bytes equal to a compile without the check" reference of the compiler tests.
- [X] T009 Write `specs/060-shadow-consistency/tools/oshader_all.py` (standard library only, run as `python3 -I`, no git): compiles every `.sl` under `shaders/` and `tests/` (not `includes/`, not `build*`) with a
  given `oshader`, `-I shaders/includes`, the shader's own directory and `tests/shaders/probes` as include paths, `.rslo` and `.slo`, into a scratch directory, and writes stderr and exit status per shader to a JSON
  file; a shader that fails for a reason other than a warning is recorded as such, not hidden. Run it with `build/start-tree/oshader` (M9 "before"): `specs/060-shadow-consistency/tools/m9-before.json`. It is a light job (about 200 compiles of a second or so each) and runs outside `cpujob`, like any single `oshader` compile; never run it alongside a build.
- [X] T010 **(heavy)** Record the starting tree's guards, each as `~/.claude/bin/cpujob s060-base-<x> ctest --test-dir build ... --output-on-failure`, in validation.md with the failing set by name: G1 `-L architecture`;
  G2 the pinned-byte tests; G3 `-L probe_depth` and `-L shadow236`; `-L smallscale` (#291's tests); `-L volume`; `-L light_globals`; `-L arealight`; `-L cellshading`; `-L closuremode`; `-L shading_parity`; and `-R 'ShadingContract_TraceReplay_'`
  (spec 026's replay: the baseline M5 compares with).
- [X] T011 **(heavy)** Everyday run on the starting tree, chunked by `-I` ranges: `~/.claude/bin/cpujob s060-base-all-<n> ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -I <a>,<b> -j4 --output-on-failure`.
  Record the test count and the failing set by name (known so far: GitHub #45 `TextureTile_RenderByteIdentical`; the intermittent `ShadingContract_RealAnswersInterp_Messages`/`_MessageRequests` crashes are
  re-run alone, see CLAUDE.md). This is the "starting tree's known failures" of SC-009.
- [X] T012 **(heavy)** Determinism sweep on the starting tree, in chunks of at most 320 entries: `~/.claude/bin/cpujob s060-base-sweep-<n> ctest --test-dir build -L '^determinism-sweep$' -I <a>,<b> -j2 --output-on-failure`.
  Record the entry count (915 expected: the `add_determinism_sweep(` calls of `tests/visual/determinism-scenes.cmake`) and the failing set.
- [X] T013 **(heavy)** Spec 054's oracle on the starting tree (M3). Copy `specs/054-shading-rate-all-hiders/tools/oracle.py` to `specs/060-shadow-consistency/tools/oracle.py` and `specs/054-shading-rate-all-hiders/oracle/excluded-scenes.txt`
  to `specs/060-shadow-consistency/oracle/excluded-scenes.txt` (copies; nothing in spec 054's directory is edited), change the copy's spec-directory constant to 060 so its records land in `specs/060-shadow-consistency/oracle/`,
  and record case A: `~/.claude/bin/cpujob s060-oracle-before python3 -I specs/060-shadow-consistency/tools/oracle.py --record before --jobs 2 --resume specs/060-shadow-consistency/oracle/before.resume`
  (925 scenes expected; split with `--scenes` lists into chunks under 10 minutes; a render that times out is recorded, never hidden). Note in validation.md that records live under `oracle/`, not `tools/oracle-before/`.
- [X] T014 Write `specs/060-shadow-consistency/tools/inventory.py` (FR-006 and FR-010; standard library only): scans every `.sl` and `.slh` under `shaders/`, `tests/`, `examples/`, `docs/` and every generated scene
  source (`.rib.in`, `gen_scenes.py` outputs) for (a) a `shadow(` whose point argument is not `Ps` or the `P` of `illuminance(P)`, (b) a `solar` block that reads `length(L)` or `L` as a length, (c) `solar(axis, angle)`
  with a non-zero angle or `solar()` with none, (d) a traced `shadow()` call outside an `illuminance` of a non-light shader. Run it and put the output in validation.md; compare it with plan.md's inventory
  (only `tests/shading_contract/replay/shaders/replay_shadow.sl` shape 2 passes another point; every `solar` angle 0 on the camera path; `solar()` only in the photon tests). A difference is reported.
- [X] T015 **(heavy)** Baseline of the site page images the spec's clarify answer names (`raytraced-shadow-opaque.png`, `raytraced-shadow-opacity.png`, `soft-shadow-1-sample.png`, `soft-shadow-64-samples.png`): find the scene
  source of each under `docs/site/` (the scenes their pages show), render each on the starting tree with `~/.claude/bin/cpujob s060-page-before build/src/orender/orender ...` (the environment of CLAUDE.md "Running a render"),
  and write the SHA-256 of each output to `specs/060-shadow-consistency/tools/page-images-before.sha256`. If a scene source cannot be found, report it; the docs session renders what exists.
- [X] T016 **(heavy, long)** Debug JIT-off tree for #148 (M7): `~/.claude/bin/cpujob s060-dbg-config cmake -B build-debug -S . -DCMAKE_BUILD_TYPE=Debug -DOPENRENDER_ENABLE_JIT=OFF` (same shared vcpkg environment), then build it in the
  background, log `build-debug/build.log`, chunked by `--target` groups as T007, at `-j4`. Record the build state.
- [X] T017 Phase 1 gate: validation.md holds T001 to T016 (baseline failing sets, inventories, the starting-tree artifact list). Stage with `git add specs/060-shadow-consistency/validation.md
  specs/060-shadow-consistency/tools specs/060-shadow-consistency/oracle`. No production file or test has changed.
- [X] T018 PAUSE: report the baselines (counts, failing sets, the inventory against the plan, the page-image list, anything unexpected) and wait for the maintainer's review and commit.

**Checkpoint**: baseline recorded; waiting for the maintainer.

---

## Phase 2: Foundational (the test suite, the red set, #148 on the starting tree; no story)

**Purpose**: the suite-local directory every later phase adds to (Q5), the ported `Shadow276_*` probes run red on the starting production code (M1), and #148's nested test run on the starting tree (M7).
Only tests, test shaders and tooling change; no production file.

**Pause**: the maintainer reviews the red evidence.

- [X] T019 Create the suite `tests/shadow/CMakeLists.txt` and add `add_subdirectory(shadow)` to `tests/CMakeLists.txt` next to the other spec suites. Model it on `tests/visual/light-globals-scenes.cmake` and
  `tests/visual/shadow-nolight-scenes.cmake` (how `.sl` files are compiled with `oshader` into the build tree, how `SHADERS`/`ORENDERHOME`/`DISPLAYS` are set, how `test_pixel_probe` from `tests/visual` is called and
  how a stderr warning count is checked): a macro `shadow_compile(<dir> <name> <rslo|slo>)` into `${CMAKE_BINARY_DIR}/tests/shadow/shaders/<dir>` with the dirs `rslo`, `slo`, `mix-slolight` (lights `.slo`, receivers
  `.rslo`) and `mix-rslolight` (the reverse) (R13b, R14, Q5); each test's `SHADERS` is its directory first, then `${OPENRENDER_TEST_SHADERPATH}`; labels `visual;regression;shading_parity;shadow276` or `shadow060`.
  Nothing is added to `tests/shaders/probes/`, so the 137-shader set and its references do not change (R14).
- [X] T020 Add the option `OPENRENDER_060_RED_TESTS` (default OFF, as specs 030 and 040) to `tests/CMakeLists.txt` next to the other specs' options, before `add_subdirectory(shadow)`: tests of a phase that are red on the starting production code are registered behind it until the phase
  that makes them green removes the guard, so the committed tree is green at every phase end. Every test a later phase writes first is registered behind it the same way until that phase's green run. A test that cannot compile until its production header or member exists (the unit tests of T034, T054 and T105) lives in its own executable inside `if(OPENRENDER_060_RED_TESTS)`, as in specs 035, 054 and 057 (`tests/closures/CMakeLists.txt`, `tests/cellshading/CMakeLists.txt`, `tests/arealight/CMakeLists.txt`); "red" for it means "not built yet" and is recorded as such, so a red-evidence build never fails for the other tests. The option is deleted at T138. Record this convention in validation.md. (Maintainer decision D1, approved 2026-12-04; M4 of the analyze stage.)
- [X] T021 Port the fix/276 material (read-only copy; nothing in `../fix-276-surface-shadow-direction` is edited): its five untracked shaders under `tests/visual/shaders/` (`shadow_flat_point.sl`, `shadow_flat_solar.sl`,
  `shadow_solar_light.sl`, `shadow_surface_probe.sl`, `shadow_surface_trans_probe.sl`), `tests/visual/shadow-surface-scenes.cmake` and the `tests/visual/CMakeLists.txt` hunk (`git -C ../fix-276-surface-shadow-direction diff`),
  into `tests/shadow/shaders/` and `tests/shadow/`. Record in validation.md the SHA-256 of every source file as found (that material is unstaged in the other worktree; maintainer decision D7, approved 2026-12-04: copy read-only). The 40 probes of that set are raytrace and reyes x two formats and have no `hits` dimension. The `tests/visual/CMakeLists.txt` hunk is not applied: the suite replaces it.
- [X] T022 Write `specs/060-shadow-consistency/tools/gen_scenes.py` (standard library only; the pattern of `specs/057-area-light-geometry/tools/gen_scenes.py` and `probe_expected.py`): generates the 8 x 8 receiver-and-occluder scenes and
  computes each probe pixel's expected value from the scene's geometry, never from a render. For the `Shadow276_*` set (spec SC-001): `surface_*` cases re-derived under decision 1 (1 toward the light, 0 away from it; point and solar
  light; occluder 0.5, 1.5, 10 units; `.rslo` and `.slo`; raytrace with `camerahits` `cells` and `hits`, reyes and zbuffer: the zbuffer variants are added by 060 like the `hits` ones, and zbuffer shades at time 0, spec 054 RQ5), `trans_*` carried over (these 40 have no `camerahits` dimension: the raytrace `hits` variants and the zbuffer variants are added by 060 as further tests, and the generator records the total), `solarlen_*` (a scene 0.35 across with the occluder 0.2 toward the light; 1.5 across with an axis
  0.1 long and the occluder 0.6 away; the repro scene; the far-side control). The same tool gets one function per later scene family (offset, volume, area, side, maxdepth, solar cone, params, four-point, deprecated, makeshadow,
  samename, mix), added by the phase that needs it.
- [X] T023 Register the `Shadow276_*` tests from `gen_scenes.py` in `tests/shadow/CMakeLists.txt` with label `shadow276`: the `surface_*` and `trans_*` cases behind `OPENRENDER_060_RED_TESTS` until Phase 3, the `solarlen_*`
  cases behind it until Phase 4. Every probe uses `test_pixel_probe` with its exact expected pixel and the existing `-slo` JIT gate where the visual suite uses one.
- [X] T024 **(heavy)** Build the tests only, then run the set red on the starting production code (M1): `~/.claude/bin/cpujob s060-m1-config cmake -B build -S . -DOPENRENDER_060_RED_TESTS=ON`, `~/.claude/bin/cpujob s060-m1-build cmake --build build -j4` and
  `~/.claude/bin/cpujob s060-m1 ctest --test-dir build -L shadow276 -j4 --output-on-failure` (the option stays ON while a phase's red evidence is taken and is switched OFF for its green run). Record every test by
  name as red or green in validation.md. Expected red: the `surface_*` toward-the-light cases and the `solarlen_*` short-scene cases; green: `trans_*`, the far-side controls. A result that differs from that is reported at the phase pause.
- [X] T025 [P] Write #148's nested test (FR-029, R12). Shaders in `tests/shading_contract/shaders/`: reuse `sit_transmit` for the `transmission()` case and add its twin `sit_traced_shadow.sl` whose hit shader calls a traced
  `shadow("raytrace", P)` inside `illuminance`; a case file `tests/shading_contract/case_nested_shadow.cpp` that renders a shadow hit with `transmissionhitmode` `"shader"` through each, checks that the outer call's remaining hits are
  shadow hits and that nothing aborts; register `ShadingContract_NestedTransmission` and `ShadingContract_NestedShadow` in `tests/shading_contract/CMakeLists.txt` (find how `sit_transmit` is used in `case_situations.cpp`/`cases.h`
  and mirror it). Both are expected green on the starting tree (spec 056's save and restore of `inShadow`).
- [X] T026 **(heavy)** Build `build-debug` with the new test and run it on the starting production code (M7): `~/.claude/bin/cpujob s060-m7-build cmake --build build-debug -j4` (chunked if needed) and
  `~/.claude/bin/cpujob s060-m7 ctest --test-dir build-debug -R 'ShadingContract_Situations|ShadingContract_NestedTransmission|ShadingContract_NestedShadow' --output-on-failure`. Record the result. If both pass, #148 is verified fixed on the
  starting tree (the record is written at T134). If either fails, stop and report: the fix then becomes a task of this spec (a conditional task is added to Phase 9 after the maintainer decides).
- [X] T027 **(heavy)** Phase 2 gate: G1, G2 and G3 on `build` (only tests and tooling changed, so every result equals T010's), then `git add tests/shadow tests/CMakeLists.txt tests/shading_contract specs/060-shadow-consistency/tools
  specs/060-shadow-consistency/validation.md`.
- [X] T028 PAUSE: report the red set of T024 by test name, the #148 result of T026, and the shape of the suite; wait for review and commit.

**Checkpoint**: the red set is on record; the starting tree's behaviour is measured.

---

## Phase 3: User Story 1 - A surface traces its own shadows toward the light (Priority: P1)

**Goal**: a traced `shadow()` called by a surface or a volume shader inside `illuminance` ends at the light's position (`Ps + L`, or `Ps + L * D_w` for a distant light); a light's own call is unchanged; outside every light state the call answers 0 with one warning (FR-001 to FR-007, decision 1, #276). The redefinition of `cl_gate_probe` (US7, FR-030) closes the phase (T049 to T051; analyze finding H1).

**Independent Test**: the `Shadow276_surface_*` scenes (one receiver, one occluder, one probe pixel) in both formats on raytrace (`cells` and `hits`) and reyes; the offset, volume, area-light and mixed-format cases.

### Tests for User Story 1 (written first, red on the starting production code)

- [X] T029 [P] [US1] `tests/shadow/shaders/shadow_offset_light.sl` (a light calling `shadow("raytrace", Ps + offset * normalize(N))`, FR-006) and the `Shadow060_offset_*` scenes in `gen_scenes.py` (an argument offset along `N`:
  the origin moves and the far end does not; expected pixel by hand), both formats, raytrace `cells` and reyes; registered behind `OPENRENDER_060_RED_TESTS`.
- [X] T030 [P] [US1] `tests/shadow/shaders/shadow_volume_probe.sl` (an `Exterior` volume shader whose `illuminance` calls a traced `shadow()`, US1-4) and the `Shadow060_volume_*` scenes: the ray ends at the light's position as a
  surface's does; the spec 056 side rule on the corrected direction (`Exterior` when `dot(dir, N) > 0`, else `Interior`) is tested with a scene that has both an `Interior` and an `Exterior` shader, expected value by hand; both formats.
- [X] T031 [P] [US1] `Shadow060_area_*` (FR-007, a light bound by `AreaLightSource`: a surface's traced call ends at the emitter point sampled for each pass; a closed-form case with a quad emitter and an occluder that covers
  half of it, so the answer is 0.5 within the sampling tolerance the spec 057 probes use) and `Shadow060_distant_*` (a distant light seen from a receiver: ends past the world bound at 0.5, 1.5 and 10 units, any scene scale).
- [X] T032 [P] [US1] `Shadow060_footprint_*` (FR-005): a light-side and a surface-side traced shadow over the same geometry, with an occluder whose edge lies inside the ray footprint, give the same value; and `Shadow060_maxdepth_*`
  (R17, the contract): a traced `shadow()` at `Option "trace" "maxdepth" 0` answers 0 from a light and from a surface, in both formats (it does not edit any `-L probe_depth` test).
- [X] T033 [P] [US1] `Shadow060_mix_*` (FR-032, R13b): `shadow_flat_point`, `shadow_flat_solar` and `shadow_surface_probe` compiled into `mix-slolight` and `mix-rslolight`, a point light and a distant light, the occluder toward and
  away, raytrace `cells` and reyes: the same pixels as the single-format cases. The "old `.slo` gets the fix" claim (data-model section 9) is a one-off check at T044, not a registered test: it needs the starting `oshader`, which is a build artifact and not part of the repository.
- [X] T034 [P] [US1] Unit test `src/libshader/tests/test_shadow_endpoints.cpp` (label `libshader`, registered in `src/libshader/tests/CMakeLists.txt`) for `libshader::shadowEndpoints`: the side decision table of research R1 in its order
  (executing shader a light: `Light`; else `currentLight` set: `Receiver`; neither: `None`), including F3 (a light run while `currentLight` still points at the loop's light is `Light`), `Ps - L`, `Ps + L`, `Ps + L * D_w` for a distant
  light, the grid derivatives of the far end, and that it traces nothing. Expected red: the helper does not exist, so the test is its own executable inside the red-option guard (T020) and is "not built yet" until T036.
- [X] T035 [US1] **(heavy)** Build and record red evidence: `~/.claude/bin/cpujob s060-p3-red ctest --test-dir build -R 'Shadow060_(offset|volume|area|distant|footprint|maxdepth|mix)|Shadow276_(surface|trans)'` configured with the
  red option ON, in validation.md by test name. `Shadow060_maxdepth_*` and the far-side controls may be green already (a refused bundle answers 0): say so.

### Implementation for User Story 1

- [X] T036 [US1] New `src/libshader/shading/shadowRay.h` and `shadowRay.cpp` (add to the `libRSLRuntime` source list in `src/libshader/shading/CMakeLists.txt`): `libshader::shadowEndpoints` (research R1, data-model section 1: the side from
  the executing shader's type first, `currentLight` second; far ends `Ps - L`, `Ps + L`, `Ps + L * D_w` for a distant light; none outside every light state; derivatives of the far end for the footprint) and `libshader::worldDiagonal()`
  (`D_w`, 1 for an empty bound; reuse the world-bound read `solar` uses today; Phase 4 reuses it). It computes and traces nothing (R17). Include nothing from Hiders, Geometry or Core.
- [X] T037 [US1] `src/libshader/shading/shading.h`: add `bool distant` to `CShadedLight` next to `savedOl` (data-model.md `CShadedLight.distant`, section 2: `true` only for an entry saved by the end of a `solar` block).
- [X] T038 [P] [US1] Write `distant` at every interpreter save site (data-model.md `CShadedLight.distant`): `saveLighting` and the ambient entry in `src/libshader/shading/execute.cpp`, `ILLUMINATEEND_PRE` (false) and `SOLAREND_PRE`
  (true) in `src/libshader/shading/shaderOpcodes.h`; `ralloc` does not zero, so fresh and recycled entries both write it.
- [X] T039 [P] [US1] Write `distant` at every JIT save site and the photon hook (data-model.md `CShadedLight.distant`): `jitIlluminateEnd` (false), `jitSolarEnd` (true), the two ambient entries in `shading.cpp` (`callAmbient` and the
  second ambient site), and the one line in `src/ri/hiders/photon.cpp` that initialises the field on the `CShadedLight` it already allocates (false).
- [X] T040 [US1] Interpreter: `SHADOWEXPR_PRE`/`SHADOWEXPR`/`SHADOWEXPR_POST` in `src/libshader/shading/shaderFunctions.h` take the far end, the side and the footprint from `shadowEndpoints` (data-model.md traced shadow ray, section 1: origin
  stays the argument point, `N` stays (0, 0, 0), `sideN` keeps spec 056's rule). `None` keeps #236's answer 0, no ray, no read of `L`, one warning with its present text. Every ray still goes to `traceTransmission` (R17); call
  `traceRayImpl` nowhere. `shadowEndpoints` replaces `CShadingContext::shadowLightState()` (its two callers are `SHADOWEXPR_PRE` and `jitEnvironment`): the #236 answer, the "outside a light shader and outside illuminance" warning text and its once-per-process flag (a function-local static atomic) move into `shadowRay.cpp` unchanged, and the member is removed from `shading.h` and `shading.cpp`; `Shadow236_*` stays green unchanged (G3).
- [X] T041 [US1] JIT: `CShadingContext::jitEnvironment` in `src/libshader/shading/shading.cpp`, the `shadow == true` path only (`environment()` is untouched), takes the same helper in the same way; `op_shadow_f_v3`/`op_shadow_c_v3` keep
  their signatures (contracts/internal-interfaces.md).
- [X] T042 [US1] **(heavy)** Build and run the unit and the scenes: `~/.claude/bin/cpujob s060-p3-build cmake --build build -j4` (chunked if over 10 minutes), then `~/.claude/bin/cpujob s060-p3-green ctest --test-dir build -R 'Shadow060_|Shadow276_(surface|trans)|ShadowEndpoints|test_shadow_endpoints' -j4 --output-on-failure`
  with the red option ON. All green, `.rslo` and `.slo`, raytrace `cells` and `hits`, reyes. A red test is a bug in the change, never a reason to touch an expectation.
- [X] T043 [US1] Remove the `OPENRENDER_060_RED_TESTS` guard from the `surface_*`, `trans_*` and every `Shadow060_*` test of this phase in `tests/shadow/CMakeLists.txt` (the `solarlen_*` cases stay guarded until Phase 4), reconfigure with the option
  OFF and re-run T042's selection: green with the option OFF.
- [X] T044 [US1] R17 audit: `git diff --cached`/the working diff for this phase contains no call of `traceRayImpl` (the one banned entry; a single-ray probe, none is planned, would use the gated `libshader::traceRay`/`ITracer::traceRay` or `occluded`) and no ray built outside `traceTransmission`'s bundles (a grep recorded in validation.md; repeated at T089 and T162); `-L probe_depth` (G3) green and unchanged. One-off check (recorded in validation.md, not a registered test): compile `shadow_surface_probe.sl` with `build/start-tree/oshader` (T008) into a scratch directory and render the `surface_*` scene with that `.slo`: it gets the new far end under the new runtime (`op_shadow_*_v3` keep their signature).
- [X] T045 [P] [US1] **(heavy)** Add the surface-side and distant-light scenes to the determinism sweep as a `# BEGIN spec 060` / `# END spec 060` block in `tests/visual/determinism-scenes.cmake` (after the last spec block): `DeterminismSweep_shadow060-<scene>-<hider>-<format>`
  for the Phase 3 scenes, 3 hiders x 2 formats. Count the new entries and record N in validation.md (the sweep is 915 + N). Run only the new entries now: `~/.claude/bin/cpujob s060-p3-det ctest --test-dir build -R 'DeterminismSweep_shadow060' -j2`.
- [X] T046 [US1] **(heavy)** Trace replay (M5): `~/.claude/bin/cpujob s060-p3-replay ctest --test-dir build -R 'ShadingContract_TraceReplay_' --output-on-failure`. Expected: `replay_shadow` shape 2 moves (its point is `Ps + vector(0.1, 0.2, -0.3)`, FR-006: its far end moves from `D - L` to `Ps - L`; its origin is the argument point, as before), shape 1 stays. Show
  the differing records (`ShadingContract_TraceReplayRecord` writes `replay-fresh.txt` into the build tree) in validation.md.
- [X] T047 [US1] PAUSE (approval): show the diff between `tests/shading_contract/replay/macos.txt` and the fresh record for the shapes that moved, with the cause (FR-006: the far end is `Ps - L`, not `D - L`; the origin is unchanged). Re-record only on the maintainer's approval, on macOS; the Linux
  record is T167.
- [X] T048 [US1] After approval, re-record the macOS replay (`ShadingContract_TraceReplayRecord` as its comment in `tests/shading_contract/CMakeLists.txt` describes) and re-run `-R 'ShadingContract_TraceReplay_'`: green.
- [X] T049 [US7] PAUSE (approval): show the proposed change to `tests/closures/shaders/cl_gate_probe.sl` and its scene in `tests/closures/` before it is made (analyze finding H1: it moves here from Phase 9 so that the compiler warning of Phase 6 meets no unnamed shader):
  `r_shadow` moves inside an `illuminance(P, Nf, PI / 2)` loop that sums the traced `shadow("raytrace", P)` over the lights, and the `ClosureMode_Gate_*` scene gets a light whose traced shadow is non-zero at the probe point, so "not gated" is distinguishable from "gated".
  `cl_gate_probe`'s bytes are not pinned. Wait for the maintainer's approval of the redefinition.
- [X] T050 [US7] Edit `tests/closures/shaders/cl_gate_probe.sl` and its scene in `tests/closures/` as approved at T049; `ClosureMode_Gate_interp` and `ClosureMode_Gate_jit` keep their names and checks.
- [X] T051 [US7] **(heavy)** Build and run `~/.claude/bin/cpujob s060-p3-gateprobe ctest --test-dir build -R 'ClosureMode_Gate_' --output-on-failure`, then `-L closuremode` and `-L closures`: green; the traced shadow channel engages in the interpreter and under the JIT (non-zero where the light is unoccluded at the probe point). The mutation run that makes the probe fail is T133 (Phase 9).
- [X] T052 [US1] **(heavy)** Phase 3 gate: G1, G2 (the compiler is untouched, so no byte moves), G3; `-L volume`, `-L light_globals`, `-L arealight`, `-L closuremode`, `-L closures`, `-L shadow276` and `-L shadow060` (option OFF) green; G4 the oracle `--check after-p3 --case A` against `before` and
  `--diff before after-p3`: expected no scene moves. List any scene that moved with its cause (decision 1, the volume side, a light that passes a point other than `Ps`) in validation.md. `git add` the phase's files.
- [X] T053 [US1] PAUSE: report US1 (red evidence, green results, the replay re-record, the `cl_gate_probe` redefinition, the oracle diff, N new sweep entries); a moved image or reference waits for the maintainer's approval (one scene at a time) before it is re-captured.

**Checkpoint**: a surface and a volume shader trace toward the light; a light is unchanged.

---

## Phase 4: User Story 2 - A solar light's shadow reaches the occluder at any scale, and its cone is a cone (Priority: P1)

**Goal**: `L` inside `solar` is at least the world-bound diagonal long, bit-identical to today wherever today's vector already reached; `solar(axis, angle)` takes the direction in its cone closest to the receiver's head-on direction; `solar()` is a cone of PI
(FR-008 to FR-011, decision 3, #274; contracts/solar.md).

**Independent Test**: the `Shadow276_solarlen_*` cases and a parity scene lighting a plane with `solar(D, 0)` and `solar(D, PI)`.

### Tests for User Story 2

- [X] T054 [P] [US2] `src/libshader/tests/test_solar_pow2.cpp` (`Solar_PowerOfTwoBitIdentity`, label `libshader`; research R3, written first): both save paths (the interpreter's `normalizev` in `SOLAREND_PRE` and `jitSolarEnd`'s `1/sqrtf` loop)
  over oblique axes (random directions, short and long), world bounds from 1e-3 to 1e4 and every `k` the rule produces, compared bit for bit with the vector the old `axis * dot(R, R)` gives. It must call the real code: through the shading-contract harness
  if that reaches both save paths, otherwise through the normalisation expressions exposed in the one helper header `solarCone.h` that the save sites call (never a copy of the expression in the test); that minimal helper extraction is allowed (maintainer decision D9, approved 2026-12-04). Expected red until `solarCone.h` exists.
- [X] T055 [P] [US2] `tests/shadow/shaders/shadow_cone_light.sl` (`solar(dir, angle)` with `angle` a parameter) and the `Shadow060_solarcone_*` scenes: `solar(D, 0)` gives 0 and `solar(D, PI)` gives 1 on a receiver whose normal is perpendicular to `D` (SC-002, hand-computed),
  a mid angle that lights a receiver inside the cone and not one outside, `angle` PI with a receiver behind, a zero-length axis, `solar()` with no arguments (a defined end point past the bound for its own traced shadow, US2-3), a volume-step case (an `Exterior` shader whose `illuminance(P)` runs the light: `Ns` is exactly zero there, so `solar()` and `solar(axis, PI)` take `axis`, rule 2 of contracts/solar.md; an occluder on the axis side shadows, one on the other side does not; no NaN, stderr clean), both formats, raytrace `cells`, reyes and zbuffer (the `solarcone` pixel cases run on all three camera hiders).
  (corrected 2026-12-05 at implement: `illuminance(P)` in a volume lands on rule 4, not rule 2: the axis-less form passes N = (0, 0, 1) and the whole-sphere cone in a volume step too (interpreter `ILLUMINATION1EXPR_PRE`, JIT `llvmEmitter.cpp` short form), so the `illuminance(P)` volume cases test rule 4; the cone form `illuminance(P, N, PI / 2)` reads the step's global N, exactly zero, and reaches rule 2 end to end: the `solarcone_vol_n_*` and `solarcone_vol_n0_*` cases with `shadow_cone_volume_n.sl`, on raytrace `cells`, reyes and zbuffer, both formats. Maintainer decision, 2026-12-05.)
- [X] T056 [P] [US2] Mixed-format cone case `Shadow060_mix_solarcone_*` (`mix-slolight`, `mix-rslolight`): the light computes the direction from the receiver's `Ns`/`costheta`, which the other backend set; including the receiver whose cone is the whole sphere
  (the axis-less `illuminance(P)`, exactly -1 in the interpreter, `cosf((float)PI)` in the JIT; the test uses the tolerance rule of research R4). Plus a two-loop case (GitHub #273, research R4): one receiver shader with two `illuminance` loops of different cone angles over the same axis (`illuminance(P, N, PI / 4)` then `illuminance(P, N, PI)`), lit by `solar(axis, angle > 0)`: each loop sees the light as its own cone makes it, whatever the light cache holds from the first loop, both formats. #273 is open: if this case is red on the final code, report it; widen nothing.
- [X] T057 [US2] **(heavy)** Red evidence: build the tests and run `~/.claude/bin/cpujob s060-p4-red ctest --test-dir build -R 'Solar_PowerOfTwoBitIdentity|Shadow060_(mix_)?solarcone|Shadow276_solarlen'` with the red option ON; record by name. A passing `Solar_PowerOfTwoBitIdentity` on the final code is a gate
  (T060), not a red expectation.

### Implementation for User Story 2

- [X] T058 [US2] New `src/libshader/shading/solarCone.h`: `libshader::solarDirection` (research R3 and R4, data-model section 3): `solar(axis, 0)` gives `axis * (dot(R,R) * 2^k)` with `k >= 0` the smallest power that makes `|L| >= D_w` (bit-identical to today at `k = 0`);
  a cone gives `u * D_w` with `u` the direction of R4; `solar()` and a zero axis are a cone of PI; the whole-sphere test is `costheta <= -1 + 1e-6`, never an exact comparison; `D_w = libshader::worldDiagonal()` from T036.
- [X] T059 [US2] Call it from the four entries: `SOLAR1EXPR_PRE` and `SOLAR2EXPR_PRE` (`src/libshader/shading/shaderOpcodes.h`) and `jitSolar0Begin` and `jitSolarBegin` (`shading.cpp`). The illumination hook path (photon emission) receives the same operands as today; the
  receiver's `illuminance` cone test runs on the chosen `L`; `lightsource()`, `__nondiffuse`, `__nonspecular` and the parameter layout are untouched (FR-004).
- [X] T060 [US2] **(heavy)** Build and run `~/.claude/bin/cpujob s060-p4-green ctest --test-dir build -R 'Solar_PowerOfTwoBitIdentity|Shadow060_(mix_)?solarcone|Shadow276_|Shadow060_' -j4 --output-on-failure` with the option ON. If `Solar_PowerOfTwoBitIdentity` is red, STOP and report to the
  maintainer: the alternative is research R3's fallback (`normalize(axis) * D_w`, which can move oblique-light images); do not continue with either rule on this task's own authority.
- [X] T061 [US2] Remove the `OPENRENDER_060_RED_TESTS` guard from the remaining `Shadow276_*` and this phase's tests in `tests/shadow/CMakeLists.txt`; reconfigure with the option OFF. Re-run T060's selection green.
- [X] T062 [P] [US2] **(heavy)** Sweep entries for the solar-length and cone scenes (3 hiders x 2 formats) in the `spec 060` block of `tests/visual/determinism-scenes.cmake`; record the new count; run `-R 'DeterminismSweep_shadow060'` at `-j2`.
- [X] T063 [US2] **(heavy)** `-L volume` and the photon solar tests (`-R 'photon_solar0|Photon.*[Ss]olar|ShadingParity.*[Ss]olar|cm_hook_solar'` as found by `ctest -N`): green and unchanged (FR-009: the hook path is untouched); `-L light_globals` (`lg_light_solar_cl` sums `Cl * length(L)` on a unit `L`): green.
- [X] T064 [US2] Run `tools/inventory.py` again (FR-010) and write into validation.md, for every shipped light, test light and sweep scene whose `solar` block reads `length(L)` or uses a non-zero angle, its image effect after the change (expected: none, plan.md).
- [X] T065 [US2] PAUSE (approval, conditional): if any image or reference moved because of FR-008 to FR-010 (the oracle, the sweep, a visual test), list each scene with its cause and measured difference and wait for the maintainer's approval one scene at a time; re-capture a
  reference only afterwards, never widening its threshold. If nothing moved, say so in validation.md and skip to the gate.
- [X] T066 [US2] **(heavy)** Phase 4 gate: G1, G2, G3, G4 (`--check after-p4`, `--diff after-p3 after-p4`); `-L shadow276` and `-L shadow060` green; `git add` the phase's files.
- [X] T067 [US2] PAUSE: report US2 (the power-of-two result, red and green evidence, the inventory, any moved scene) and wait for review and commit.

**Checkpoint**: solar lights shadow at any scale; the cone is a cone.

---

## Phase 5: User Story 3 - Every standard parameter and form is accepted (Priority: P1)

**Goal**: both forms accept every Table 15.2 parameter and `transmission()`'s set, none refused; `"bias"` reaches the map's depth comparison only; `sblur`/`tblur` honoured by the map lookups; the four-point form for maps and traced calls (FR-012 to FR-018, decisions 2 and 4).

**Independent Test**: the parameter matrix compiled and run in both formats; a traced call with `"bias"` 0 and 100 gives the same pixel while `Attribute "trace" "bias"` changes it.

### Tests for User Story 3

- [X] T068 [P] [US3] `tests/shadow/shaders/shadow_params_probe.sl` and the `Shadow060_params_*` scenes: each of the nine Table 15.2 parameters, `transmission()`'s eight (`samples`, `minsamples`, `samplecone`, `samplebase`, `label`, `subset`, `hitmode`, `hitsides`), `maxdist`, `fill`, map and traced, float
  and colour, one- and four-point, both formats: no `Unknown parameter` on stderr (SC-003; a stderr check as the suite's macro does), and the table of contracts/shadow-builtin.md's "effect or ignored" asserted where an effect exists (`samples`, `samplecone`, `samplebase`, `maxdist`, `label`).
  (amended 2026-12-05, maintainer-approved at implement: the effects asserted are `maxdist`, `samplebase` and `samplecone` (the last two as `differ` pairs of images: a footprint at an edge is interpolated from the grid, so no single-pixel number follows from the geometry); `label` has no pixel effect and is tested as accepted only (no `Unknown parameter`); `samples` is exercised by the 1024-sample cases of the four-point and footprint scenes. Recorded in validation.md.)
- [X] T069 [P] [US3] `Shadow060_tracebias_*` (decision 2, FR-014): a traced call with `"bias"` 0 and 100 gives the same pixel; `Attribute "trace" "bias"` changes it (an occluder at a distance between the two bias values); a map call's `"bias"` biases the comparison (a small shadow map made at test time: find an existing
  test that renders a `"shadow"` display and runs `MakeShadow` under `tests/` and reuse its pattern, no checked-in map).
- [X] T070 [P] [US3] `Shadow060_sblur_*`: algebraic checks on a map lookup, byte-exact: `"sblur" b, "tblur" b` equals `"blur" b`; `"sblur" 0, "tblur" 0` equals no blur even when `"blur"` is given; a call without them equals the starting tree's pixel (data-model section 7: no extra draw).
- [X] T071 [P] [US3] `Shadow060_four_*`: the four-point map form equals the one-point form when given the corners `environmentCorners` would derive (byte-exact); the four-point traced form from a surface and from a light: a hand-computed pixel for the centroid origin and the extent footprint (R8); float equals the mean of the colour channels; result in [0, 1]. Plus `Shadow060_four_maxdepth_*` (R17): the four-point traced form, float and colour, from a light and from a surface, at `Option "trace" "maxdepth" 0` answers 0 in both formats (it edits no `-L probe_depth` test).
- [X] T072 [P] [US3] Compiler and engine tests in `src/libshader/tests/`: `LibShader_CompilerTableDrift` must pass with the regenerated `builtinTables.cpp`; a new `Compiler_ShadowFourPointEmitter` (the emitter dispatches one-point and four-point by the point operands; a malformed shape fails the compile and names the call; both forms under `--jit` and the
  interpreter); `Compiler_ShadowFourPointBits` (the two new rows carry the one-point rows' bits exactly, so every existing `.slo` stored mask is unchanged).
- [X] T073 [US3] **(heavy)** Red evidence: build the tests and run `-R 'Shadow060_(params|tracebias|sblur|four)|Compiler_ShadowFourPoint'` with the red option ON; record by name.

### Implementation for User Story 3

- [X] T074 [US3] Compiler: `addBuiltInFunction("shadow", "f=SFpppp!", 0)` and `"c=SFpppp!"` in `src/libshader/compiler/rslo.cpp` (R8; plus the matching declaration in `rslo.h` if the table needs it).
- [X] T075 [US3] Engine rows `DEFSHORTFUNC(ShadowFloat4, "shadow", "f=SFpppp!", ...)` and `ShadowColor4` in `src/libshader/shading/shaderFunctions.h` with exactly the bits of the one-point rows (`PARAMETER_DU | PARAMETER_DV | PARAMETER_TIME | PARAMETER_DERIVATIVE`), and their interpreter macros (the four points as the map's corners; the traced origin the centroid and the extent footprint, data-model section 1).
- [X] T076 [US3] PAUSE (confirmation, maintainer decision D4): ask the maintainer to confirm the run of `test_libshader_compiler_table_drift --emit` of the next task before it is made. Find the binary with read-only commands (`ctest --test-dir build -N -V -R LibShader_CompilerTableDrift` prints its command line; `find build -name test_libshader_compiler_table_drift -type f` finds the file) and state its absolute path in the request. Nothing is run before the confirmation.
- [X] T077 [US3] Regenerate `src/libshader/compiler/builtinTables.cpp` with `test_libshader_compiler_table_drift --emit` (gotcha 32; never hand-edited). That binary is run only after the maintainer's confirmation at T076 (a named exception to "never run a test binary directly", approved 2026-12-04, decision D4: it is the generator mode of gotcha 32 and runs under the `cpujob` timeout), and then only through `~/.claude/bin/cpujob s060-table-emit <the absolute path found at T076> --emit` (it has a timeout there). Then `-R LibShader_CompilerTableDrift`.
- [X] T078 [US3] Runtime entries `op_shadow4_f` and `op_shadow4_c` in `src/libshader/shading/rslOps.{h,cpp}` with the signature of contracts/internal-interfaces.md, additive, sharing the traced and map paths with the one-point code; declare them where the emitter declares the other runtime entries (`src/libshader/compiler/llvmEmitter.cpp`).
- [X] T079 [US3] Emitter: the `shadow` branch of `src/libshader/compiler/llvmEmitter.cpp` dispatches on the number of point operands (operands 2 to 5 resolving as point variables: four-point; else one-point), emits `op_shadow4_{f,c}`, and fails the compile naming the call on any other shape.
- [X] T080 [US3] `src/libshader/shading/shaderPl.{h,cpp}`: new `CShadowLookup : CEnvironmentLookup` (data-model.md `textureParams.bias`, `textureParams.sblur`, `textureParams.tblur`, `traceParams.bias`, section 4; research R6 and R7 parameter table) binding `"bias"` to the new scratch slot, `"sblur"`, `"tblur"`, and accepting every name of the table;
  `CTraceLookup::bind` gains `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides` (accepted; the ignored ones documented in the contract); `traceBias()` moves from a file-static to `shaderPl.h` as `libshader::traceBias` so the traced rays read the attribute's value (contracts/internal-interfaces.md).
- [X] T081 [US3] Initialise the three new scratch slots in every texture-family `init` (data-model section 4): `CTextureLookup::init`, `CTextureLookup::staticInit`, `CEnvironmentLookup::init`, `CShadowLookup::init` (bias the trace-bias attribute, 0.01 with no attributes by `traceBias`'s rule; `sblur`, `tblur` -1), so no lookup reads an indeterminate value.
- [X] T082 [US3] `src/ri/texture/textureSystem.h`: two trailing fields `float sblur, tblur` in `TextureOpt` (data-model.md `TextureOpt.sblur`, `TextureOpt.tblur`, section 7); `textureOptions()` in `shading.cpp` fills `bias`, `sblur`, `tblur` from the scratch (each of `sblur`/`tblur` equal to `blur` when not given); `src/ri/texture/texture.cpp`: the shadow-map and
  deep-shadow lookups jitter `s` by `sblur` and `t` by `tblur` where they jittered both by `blur`, with no extra draw.
- [X] T083 [US3] Use the new class: `SHADOWEXPR_PRE` (`plBegin(CShadowLookup, ...)`) and `jitEnvironment` for `shadow == true` (`jitParameterList<CShadowLookup>`); the traced rays take `traceParams.bias` (the attribute's value), so a call's `"bias"` reaches only the map lookup; `environment()` keeps `CEnvironmentLookup` and its traced `"bias"`.
- [X] T084 [US3] **(heavy)** Build and run `~/.claude/bin/cpujob s060-p5-green ctest --test-dir build -R 'Shadow060_|Compiler_ShadowFourPoint|LibShader_CompilerTableDrift' -j4 --output-on-failure`: green; remove the red-option guard from this phase's tests, reconfigure OFF, re-run.
- [X] T085 [US3] **(heavy)** Map images must be byte-identical for every unchanged call: run `ctest -N` for the existing shadow-map, environment and texture visual tests and run them (`-R 'Visual_.*(shadow|environ|tsm)|Parity_.*(shadow|environ)'`, read from `-N`), then G2: the `.slo` stored masks are unchanged (`Shaders_BytesUnchanged`).
- [X] T086 [US3] Trace replay again: `~/.claude/bin/cpujob s060-p5-replay ctest --test-dir build -R 'ShadingContract_TraceReplay_'`. Expected: `replay_shadow` shape 2 moves again (its `"bias", 0.03` no longer reaches the traced ray, decision 2). Show the differing records in validation.md.
- [X] T087 [US3] PAUSE (approval): the second diff of `tests/shading_contract/replay/macos.txt` with its cause (decision 2). Re-record only on approval; then re-run: green. The Linux record is T167.
- [X] T088 [P] [US3] **(heavy)** Sweep entries for the parameter and four-point scenes in the `spec 060` block of `tests/visual/determinism-scenes.cmake`; record the new count; run `-R 'DeterminismSweep_shadow060'` at `-j2`.
- [X] T089 [US3] **(heavy)** Phase 5 gate: G1, G2, G3, G4 (`--check after-p5`, `--diff after-p4 after-p5`); the R17 grep of T044 repeated over this phase's diff (the four-point path is new ray-building code: `traceRayImpl` appears in none of it and every ray goes through `traceTransmission`'s bundles); `-L shadow060`, `-L shadow276`, `-L libshader`, `-L rslcompile` green; `git add` the phase's files.
- [X] T090 [US3] PAUSE: report US3 (the matrix result, the ignored-parameter list for the documents, the replay re-record, the oracle diff); wait for review and commit.

**Checkpoint**: every standard parameter and the four-point form are accepted in both formats.

---

## Phase 6: User Story 4 - Deprecated spellings and misplaced calls say so, once (Priority: P2)

**Goal**: `shadow("shadow", ...)` and `"sampleBase"` keep working and warn once per shader; `oshader` warns, once per call site, about a literal traced `shadow()` outside `illuminance` in a non-light shader; no compiled byte moves (FR-019 to FR-022, decision 5, #271's shadow half).

**Independent Test**: a shader per deprecated spelling (image equal to the new spelling's, one warning on stderr) and `oshader` over a surface calling a traced `shadow()` outside `illuminance`.

### Tests for User Story 4

- [X] T091 [P] [US4] `tests/shadow/shaders/shadow_deprecated_probe.sl` and `Shadow060_deprecated_*`: `shadow("shadow", P)` and `"sampleBase"` inside `illuminance`, in both formats, one warning per spelling per shader (a call in a loop and per vertex still warns once), the image equal to the one with `"raytrace"` and `"samplebase"`;
  the warning text is contracts/shadow-builtin.md's, naming the replacement and the shader.
- [X] T092 [P] [US4] `Compiler_ShadowOutsideIlluminance` in `src/libshader/tests/` (or `tests/rslcompile/`, wherever `Compiler_*` cases that shell out to `oshader` live: see `test_oshader_cli_args.cpp`): outside `illuminance` in a surface, a volume, a displacement and an imager shader: one warning with file and line (contracts/compiler-diagnostics.md text);
  inside `illuminance`, in a light, a non-literal map name, a map name: none; a function called only inside `illuminance`: none; the same function called inside and outside: one warning at the call's location; `--diagnostics=json` carries it; exit 0. The byte guard is G2 plus a one-off `cmp` (recorded in validation.md, not a registered test, since it needs the starting `oshader` of T008) of the `.rslo` and `.slo` of the warning shader against `build/start-tree/oshader`'s output.
- [X] T093 [P] [US4] `Compiler_NoNewShadowWarnings`: `oshader` over every shipped and test shader (the set and include paths of `tools/oshader_all.py`) prints the new warning for exactly `tests/visual/shaders/shadow_nolight_surface.sl` and `shadow_afterloop_surface.sl` (the named exceptions of Q2: one warning per call site, so two each, at lines 7 and 8 of the first and lines 8 and 9 of the second, four in all; `tests/closures/shaders/cl_gate_probe.sl` no longer warns because it was edited at T050) and nothing new for any other; the
  shaders `oshader_all.py` recorded as not compiling at T009 are on a named skip list generated from that record.
- [X] T094 [US4] **(heavy)** Red evidence: build and run `-R 'Shadow060_deprecated|Compiler_ShadowOutsideIlluminance|Compiler_NoNewShadowWarnings'` with the red option ON; by name.

### Implementation for User Story 4

- [X] T095 [P] [US4] `src/libshader/shading/shader.h` and `shader.cpp`: `std::atomic<unsigned> deprecationWarned` on `CShader`, one bit per spelling, `fetch_or` so the warning is once per shader description (data-model.md `CShader.deprecationWarned`, section 5).
- [X] T096 [US4] Runtime warnings (research R7): `"sampleBase"` from `CTraceLookup::bind` and `CShadowLookup::bind` in `shaderPl.cpp` (per research F5, the callers that accept the old spelling today: `trace()`, `transmission()`, `environment()`, `shadow()`; `occlusion()`, `indirectdiffuse()` and `gather()` spell `samplebase` only and are unchanged, as spec US4-2 says), and the map name `"shadow"`
  in `SHADOWEXPR_PRE` and `jitEnvironment`; text per contracts/shadow-builtin.md; behaviour unchanged (the old spelling and the name still trace as before).
- [X] T097 [P] [US4] Compiler: `CScriptContext::illuminanceDepth` in `src/libshader/compiler/rslo.h`, incremented and decremented by `CIlluminationLoop::getCode` around the body in `expression.cpp` (user functions are inlined at their call sites, so the depth follows calls, FR-021), and a warning-at-location helper in `rslo.cpp` that raises a warning
  record (not an error) through the library's diagnostics.
- [X] T098 [US4] `CBuiltinExpression::getCode` (`expression.cpp`), in the `collectingVariables` traversal spec 059 uses: warn when the function is `shadow` (any of the four signatures), the first argument is the literal `"raytrace"` or `"shadow"`, the shader type is not `light` and `illuminanceDepth == 0`; once per (node, source location); text per
  contracts/compiler-diagnostics.md; status stays success; nothing is written into the object. Do not diagnose `L`, `Cl` or `Ol` outside a block (FR-022).
- [X] T099 [US4] **(heavy)** Build and run the three test groups: green; remove the red-option guard from this phase's tests; reconfigure OFF; re-run. Then `oshader_all.py` with the new `oshader` (`specs/060-shadow-consistency/tools/m9-after.json`) and diff against `m9-before.json`: only the two named exceptions differ, four warnings in all (M9).
- [X] T100 [US4] **(heavy)** Warning side effects (plan.md "Runtime warnings that will appear in existing tests"): `jit_pl_trace_probe` and `convergence_arealight` use `"sampleBase"` and now print the warning. Run `-L shading_parity` and `-R Convergence` (as found by `ctest -N`) and every test that checks a stderr or log for emptiness; list each test that now fails because of
  the warning in validation.md. Do not edit those pinned probes.
- [X] T101 [US4] PAUSE (approval, conditional): for every test T100 found whose expectation must change (an assertion of empty stderr), show the one-line change and wait for approval before it is made; with none found, say so. No threshold is widened and no test disabled.
- [X] T102 [US4] **(heavy)** Phase 6 gate: G1; G2 (no compiled byte moves because of the warning; `Compiler_Bytes137`, `Sloinfo_Output137` too); G3; G4 (`--check after-p6`; expected no image moves); `-L rslcompile`, `-L libshader`, `-L shadow060` green; `git add` the phase's files.
- [X] T103 [US4] PAUSE: report US4 (the M9 diff, the warning side effects, any approval); wait for review and commit.

**Checkpoint**: the deprecations and the compiler warning are in; no byte moved.

---

## Phase 7: User Story 5 - A shader that calls shadow() does not slow a still frame (Priority: P2)

**Goal**: calling `shadow()`, `environment()`, `transmission()` or `visibility()` no longer makes a still frame non-static for shading; an explicit read of `time`, `dtime` or `dPdtime` and any motion still do (FR-023 to FR-025, decision 6; research R5).

**Independent Test**: the grid-shade observer on a still, open-shutter scene with a plain surface and with a `shadow()`-calling light: the same number of grids shaded.

### Tests for User Story 5

- [X] T104 [P] [US5] `ShadingTime_ShadowStill_*` in `tests/cellshading/` (extend `test_static_decision.cpp`'s harness and register in `tests/cellshading/CMakeLists.txt` with `cell_test`; shaders added to `tests/cellshading/shaders/` by `cell_shader`): a still open-shutter scene with a plain surface, and one with each of the four
  builtins called from a shader (light and surface): the same grid count (1 stratum, not 17, SC-005); an explicit `time`, `dtime` and `dPdtime` reader: 17; a moving object, a moving transform, a moving camera with one of the builtins: 17 as today; both formats. `ShadingTime_StaticDecision` is not edited.
- [X] T105 [P] [US5] `State_TimeGlobalsHook` in `tests/unit/state/` (no hooks installed: 0; the OR of the bound shaders' and active lights' `timeGlobals`; `CAttributes::timeGlobals` recomputed where `usedParameters` is and copied with the attributes) and `Shading_TimeGlobalsLoaders` in `src/libshader/tests/`: `.rslo` from global operands only (a shader that only calls `shadow()` has 0,
  one that reads `time` has `PARAMETER_TIME`), `.slo` from the node and, with the compatibility rule factored into one pure function (research R5, contracts/internal-interfaces.md: a stored mask with a time bit and no declaration of `op_shadow*`, `op_environment*`, `op_transmission*`, `op_visibility*` is an explicit reader; both: not), the rule tested on its inputs. (Maintainer decision D10, approved 2026-12-04.)
- [X] T106 [P] [US5] `Compiler_TimeGlobalsNode` in `src/libshader/tests/`: `oshader --jit` writes `openrender.shader.timeglobals` only when the IR names `time`, `dtime` or `dPdtime` as an operand or a result (never for the emitter's own load of `time` for `transmission()` or `visibility()`), records `.slo` format 2.2.0 only for such a module and 2.0.0 or 2.1.0 as today for every other;
  no shipped and no probe shader gains the node (the pinned set is checked by G2 and by this test's own scan).
- [X] T107 [US5] **(heavy)** Red evidence: build and run `-R 'ShadingTime_ShadowStill|State_TimeGlobalsHook|Shading_TimeGlobalsLoaders|Compiler_TimeGlobalsNode'` with the red option ON (M2: record the grid counts of the starting code); by name.

### Implementation for User Story 5

- [X] T108 [US5] `src/libshader/shading/shader.h`/`shader.cpp`: `unsigned timeGlobals` on `CShader` and the accessor `CShaderInstance::timeGlobals()` (data-model.md `CShader.timeGlobals`, section 5), as `requiredParameters()` is exposed.
- [X] T109 [US5] `.rslo` loader (`src/libshader/shading/rslo.y`): OR `var->usageMarker & (PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME)` of every global operand into `timeGlobals` (never from a builtin row); `.slo`: `src/libshader/compiler/llvmEmitter.cpp` writes the optional named metadata `openrender.shader.timeglobals` (decimal bitmask, only when non-zero, the
  same name scan as `computeUsedParameters`' global half), `src/libshader/shading/sloLoader.cpp` reads it and applies the compatibility rule through the pure function of T105, and `src/common/sloFormat.h` takes `SLO_FORMAT_MINOR` 2 with its history line (2.2.0, only for a module carrying the node, cumulative with 2.1.0; every other module keeps its bytes and its recorded version, Q3).
- [X] T110 [US5] Graphics State: `SShaderParameterHooks::timeGlobals` (data-model.md `SShaderParameterHooks.timeGlobals`, section 6, `src/ri/state/shaderParameterHooks.h`), `CAttributes::timeGlobals` in `src/ri/state/attributes.{h,cpp}` recomputed on every path that recomputes `usedParameters` (the `bind*()` path and the light-list changes) and copied with the attributes (data-model.md
  `CAttributes.timeGlobals`); Shading implements the member in `src/libshader/shading/shaderParameters.cpp` next to `usedParameters` and it is installed by `rendererShadingServicesInit()` (never from `rendererDeclarations.cpp`, gotcha 24); the core's `noteObject` in `src/ri/render/rendererFrame.cpp` reads `attributes->timeGlobals` in place of `usedParameters & (TIME|DTIME|DPDTIME)`.
  The decision stays one value decided once before the render threads start (FR-024); no include or link edge is added.
- [X] T111 [US5] **(heavy)** Build and run T104 to T106's tests: green; remove the red-option guard from this phase's tests (reconfigure OFF, re-run); then `-L cellshading` and `-L state`: green, `ShadingTime_StaticDecision` unchanged.
- [X] T112 [US5] **(heavy)** G2 (no pinned shader gained the node: `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`) and `-L shading_system`, `-L shaderformat`; list in validation.md the unpinned test shaders whose `.slo` gained the node (`cell_time_*`, `cell_space_surface`, `cv_globals`, `cm_bind_*`, `sit_marker`, `implicit_hit_time`, `probe_init`
  as plan.md expects, or as measured) with the 2.2.0 record.
- [X] T113 [US5] Measure which images move (US5-5, FR-025): run G4 (`--check after-p7`, `--diff after-p6 after-p7`), `-R 'Determinism_'` over the entries whose scene has an open shutter and a `shadow()`/`environment()`/`transmission()`/`visibility()` caller (found by `inventory.py`), and the grid-shade observer on the scenes built in C++ or by generators that the spec's RIB scan could not cover.
  Expected: none. List each image that moved, with the stratum change as its cause, in validation.md.
- [X] T114 [US5] PAUSE (approval, conditional): for each reference that moves because a frame became static, show the diff and wait for the maintainer's approval one scene at a time; re-capture only afterwards (a single-stratum image replaces the strata image, SC-006). With an empty list, say so and continue.
- [X] T115 [P] [US5] **(heavy)** Sweep entries for the still-frame scenes (the `ShadingTime_ShadowStill` scenes that render a file) in the `spec 060` block; record the new count; `-R 'DeterminismSweep_shadow060'` at `-j2`.
- [X] T116 [US5] **(heavy)** Phase 7 gate: G1, G2, G3, G4; `-L cellshading`, `-L state`, `-L shadow060` green; `git add` the phase's files.
- [X] T117 [US5] PAUSE: report US5 (grid counts before and after, the unpinned `.slo` list, the moved-image list); wait for review and commit.

**Checkpoint**: a still frame whose shaders only call the four builtins is shaded once.

---

## Phase 8: User Story 6 - A shadow map name reaches a shadow map, and MakeShadow reads what the renderer writes (Priority: P2)

**Goal**: one file name never yields an object of the wrong kind (#104); `MakeShadow` reads the tiled TIFF the depth displays write without an error, and recognises a TIFF depth image by content whatever its name (#256, #265; FR-026 to FR-028).

**Independent Test**: `MakeShadow` on the repro scenes of #256 and #265; one RIB that uses one file name for `texture()` and `shadow()`.

### Tests for User Story 6

- [X] T118 [P] [US6] Read the reproductions (`gh issue view 256` and `gh issue view 265`, read-only) and write the scenes into `gen_scenes.py` and `tests/shadow/`: `Shadow060_makeshadow_256_*` (a `"shadow"`/`"zfile"` display writes the depth file; `MakeShadow` reads it: no scanline-read error on stderr, a valid map written; the map equals the map made from the same depth data read as strips, compared
  byte for byte with `cmake -E compare_files`, where the strip copy is written by a small test helper using libtiff, not by `tiffcp`; Q4, M6), `Shadow060_makeshadow_265_*` (a TIFF depth file named `spot-depth.z`: `MakeShadow` and `otexmake` recognise it by content and write the map; a name holding no recognisable image keeps the "Unsupported or unrecognized source image format" refusal, once), and
  `Shadow060_samename_*` (one name used by `texture()` and by `shadow()`/`environment()` in one frame, in both orders, both formats: each its own kind or a clear error; `textureinfo` type `"shadow"` unchanged).
- [X] T119 [P] [US6] Unit tests in `tests/unit/image_input/` and `tests/unit/texture_tile/`: `ImageInput_TiledTiffRead` (a tiled TIFF reads equal to the same data as strips, partial edge tiles included, every sample format the depth displays write: read the display driver for them); `ImageInput_TiffMagicByContent` (`II*\0`, `MM\0*`, BigTIFF `II+\0`/`MM\0+` give TIFF under an unknown suffix; a known suffix is never second-guessed, so a PNG under `.tif` stays an
  ordinary TIFF read error; the `fmt.jpg`, `fmt.tga`, `fmt.bmp`, `fmt.webp` refusal fixtures stay refused); `Texmake_FailedReadWritesNothing` (a failed `readImage` is an error and no output file); `TextureSystem_FamiliesByKind` (two families, `Info` searches both and inserts into the family of what it loaded).
- [X] T120 [US6] **(heavy)** Red evidence: build and run `-R 'Shadow060_(makeshadow|samename)|ImageInput_Tiled|ImageInput_TiffMagic|Texmake_FailedRead|TextureSystem_Families'` with the red option ON; by name.

### Implementation for User Story 6

- [X] T121 [P] [US6] `src/ri/texture/textureSystem.cpp`: two name families (research R10): `handle(name, Texture)` searches and inserts the first, `handle(name, Environment)` the second, `Info` searches environments then textures and inserts into the family of what it loaded; a load that cannot give the kind asked for is the existing "Failed open ..." error with its dummy; the frame-end release walks both families.
  Texturing only; no new edge; the load lock rule of gotcha 25 holds (nothing holding it calls `handle()`).
- [X] T122 [P] [US6] `src/ri/texture/imageInputTiff.cpp`: `CTiffImageInput::readImage` reads a tiled TIFF tile by tile (`TIFFIsTiled`, `TIFFReadTile`, copied into the scanline layout); a strip TIFF keeps the scanline path (research R11).
- [X] T123 [P] [US6] `src/ri/texture/imageInput.cpp`: `sourceFormat()` gains the content test for a suffix the table does not know only (TIFF magic numbers); one table for both backends (spec 048 FR-023); an unknown-suffix file that is not a TIFF keeps the refusal, once.
- [X] T124 [US6] `src/ri/texture/texmake.cpp`: every `readImage` caller (`makeTexture`, `makeSideEnvironment`, `makeShadow` and the others in the file) treats `false` as a failed read: one error, no output file. `otexmake`'s exit status is not changed here: GitHub #174 (exit 0 for undecodable sources) and #172 stay open and are named only
  (maintainer decision D6, approved 2026-12-04: #172 and #174 are named only).
- [X] T125 [US6] **(heavy)** Build and run T118 and T119's tests: green; remove the red-option guard from this phase's tests; reconfigure OFF; re-run. Then `-L texture_tile`, `-L texture_only`, `-L imageio` (the OIIO-off registrations of this tree), `-L state`, `-L image_input` as found by `ctest -N`: green.
- [X] T126 [US6] Record M6 in validation.md: the `MakeShadow` output of the #256 reproduction against the strip-copy map (identical), and that the OIIO-on registrations (`build-oiio`) were not run (the content test sits in the one table both backends share; maintainer decision D5, approved 2026-12-04: skip the OIIO-on tree).
- [X] T127 [P] [US6] **(heavy)** Sweep entry for the same-name scene (3 hiders x 2 formats) in the `spec 060` block; record the new count; `-R 'DeterminismSweep_shadow060'` at `-j2`.
- [X] T128 [US6] **(heavy)** Phase 8 gate: G1, G2, G3, G4 (baked textures are among the oracle's outputs: expected no scene moves); `git add` the phase's files.
- [X] T129 [US6] PAUSE: report US6 (M6, the same-name result, the #174 overlap, the OIIO-on note); wait for review and commit.

**Checkpoint**: maps resolve by kind and `MakeShadow` reads what the displays write.

---

## Phase 9: User Story 7 - The tests that stand for traced shadows test them (Priority: P3)

**Goal**: `jit_pl_envshadow_probe`'s `raytrace_*` cases and `cl_gate_probe`'s `r_shadow` check call the traced form where it traces, with controls that engage; #148 is recorded (FR-029, FR-030, decision 7). `cl_gate_probe`'s half was done at the end of Phase 3 (T049 to T051); this phase does `jit_pl_envshadow_probe`, the mutation runs of both probes and the #148 record.

**Independent Test**: the two probes with their traced calls inside `illuminance`; the mutation run makes them fail.

- [X] T130 [US7] PAUSE (approval): show the proposed change to the existing tests before any is made: the new `jit_pl_envshadow_probe.sl` body (the call inside an `illuminance(P)` loop summing it over the lights), the `ShadingParity_JitPL_envshadow_*` scene changes in `tests/visual/CMakeLists.txt` (a point light and a camera-invisible, transmission-visible occluder; `raytrace_bias` engaging 0 and 1 only
  because `environment()` keeps `"bias"`; the new case `raytrace_tracebias` setting `Attribute "trace" "bias"` and engaging 2). (`cl_gate_probe` was approved and redefined in Phase 3, T049 to T051.) Wait for the maintainer's approval of the redefinition.
- [X] T131 [P] [US7] Edit `tests/shaders/probes/jit_pl_envshadow_probe.sl` and its scenes in `tests/visual/CMakeLists.txt` as approved; the engaged-channel lists change as approved; the `ShadingParity_JitPL_envshadow_*` parity (`.rslo` against `.slo`) stays as its own check.
- [X] T132 [US7] **(heavy)** Build and run `~/.claude/bin/cpujob s060-p9-green ctest --test-dir build -R 'ShadingParity_JitPL_envshadow_|ClosureMode_Gate_' --output-on-failure`: green, the traced shadow channel engages in `.rslo` and `.slo`. The `jit_pl_envshadow_probe` bytes moved, so `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` are red for that one shader until T136; say so.
- [X] T133 [US7] Mutation run (SC-008), local and never staged: temporarily make the traced `shadow()` answer 0 again (a one-line edit forcing `shadowEndpoints`'s side to `None` in `src/libshader/shading/shadowRay.cpp`), rebuild, run T132's selection: both probes must FAIL. Then reverse the edit with the Edit tool (not `git checkout`), rebuild, and confirm the working file equals the staged one
  (`git diff -- src/libshader/shading/shadowRay.cpp` empty) and T132 is green again. Record both runs in validation.md.
- [X] T134 [US7] **(heavy)** #148 record (FR-029, R12): re-run `~/.claude/bin/cpujob s060-p9-nested ctest --test-dir build-debug -R 'ShadingContract_Situations|ShadingContract_NestedTransmission|ShadingContract_NestedShadow' --output-on-failure` on the final production code (rebuild `build-debug` first, chunked) and write in validation.md that #148 was verified fixed on the starting tree (T026) by the save and
  restore of `inShadow` that came with commit `ba7a51ca` (spec 056; check `git cat-file -t ba7a51ca` and `git merge-base --is-ancestor ba7a51ca HEAD` first and record both). The spec does not claim the fix. If T026 failed, this task is replaced by the fix the maintainer decided on at T028.
- [X] T135 [US7] PAUSE (approval, references): show the diff of `tests/shaders/references/jit_pl_envshadow_probe.rslo` and the macOS lines of `jit_pl_envshadow_probe` in `src/libshader/tests/reference/macos/shaders.sha256` (and `tests/shaders/references/sloinfo137/{rslo,slo}.txt` only if its parameter list changed; it need not),
  with the cause (decision 7, FR-030), as the re-capture would write them. Wait for approval.
- [X] T136 [US7] After approval, re-capture on macOS with `check_shaders_bytes.cmake` and `-DRECAPTURE=ON` (as CLAUDE.md describes, through `~/.claude/bin/cpujob s060-recapture ...`), for `jit_pl_envshadow_probe` only; confirm that no other line moved (`git diff` of the three reference files shows that shader's lines only) and that `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`,
  `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped` are green. The Linux lines are T167.
- [X] T137 [P] [US7] **(heavy)** Sweep: the envshadow and gate scenes already in the sweep keep their names; add `DeterminismSweep_shadow060-envshadow-*` only if the redefined scenes are not already covered; run the sweep entries whose scene changed (`ctest -N` for the names) at `-j2`.
- [X] T138 [US7] **(heavy)** Phase 9 gate: G1, G2 (only `jit_pl_envshadow_probe` moved, and it is re-captured), G3, G4; `-L shading_parity`, `-L closuremode`, `-L closures` green; delete `OPENRENDER_060_RED_TESTS` and its `if()` blocks from `tests/CMakeLists.txt`, `tests/shadow/CMakeLists.txt` and every other CMakeLists that guards a 060 test, now that no test is behind it (the Phase 11 run is without it); `git add` the phase's files.
- [X] T139 [US7] PAUSE: report US7 (the redefined cases, both mutation runs, #148's record, the re-captured macOS lines); wait for review and commit.

**Checkpoint**: the two probes test the traced form; #148 is on record.

---

## Phase 10: User Story 8 - The documents say what shadow() does (Priority: P3)

**Goal**: the site pages, `CLAUDE.md`, `DEVNOTES.md` and spec 059's text state the new rules; no document says the traced form is defined only in a light (FR-031, SC-010).

**Independent Test**: the documentation checks pass and a grep for the stale statements finds none.

- [X] T140 [P] [US8] `docs/site/content/manual/reference/sl-functions.md`: the four `shadow()` prototypes, both parameter sets (contracts/shadow-builtin.md's table, including which parameters are ignored and why), the traced result (`1 - transmission`, the float form the mean), the four-point form, the `"bias"` rule, the deprecations, and the named shadow modes (`"raytrace"`, `"shadow"`, `"reflection"`,
  documented for the first time); and where `solar` is documented (find it with a grep under `docs/site/content/manual`), the length of `L`, the cone and `solar()`, marked as openRender's own definition where RISpec 3.2 leaves it open (contracts/solar.md).
- [X] T141 [P] [US8] `docs/site/content/manual/reference/attributes.md`: `Attribute "trace" "bias"` applies to a traced `shadow()`; the call's `"bias"` applies to maps only.
- [X] T142 [P] [US8] `docs/site/content/manual/reference/raytraced-shadows-and-reflections.md` and `docs/site/content/manual/reference/raytracing-in-sl.md`: the traced form from every shader type, its far end in a light, in a surface (marked as an extension in a volume shader's `illuminance`, spec 059) and for a distant and a bound area light, the result, the maximum-depth rule, what blocks a traced shadow; none says
  the traced form is defined only in a light.
- [X] T143 [P] [US8] `docs/site/content/manual/tutorials/raytraced-shadows.md` and `docs/site/content/manual/tutorials/soft-raytraced-shadows.md`: the end point and the result, the `"bias"` rule, the named modes, the deprecations; replace the statement that one ray runs "straight at the light" from each shaded point with the rule of FR-006.
- [X] T144 [P] [US8] `docs/site/content/references/renderman-rispec.md` (the Volume Shading row) and `docs/site/content/manual/reference/solid-csg-operations.md` (the Interior & Exterior section): the shaders that may spawn a traced `shadow()` under decision 1 and where its segment ends, for a light and for a surface. Edit no other branch; `docs/hugo-viewport` is not touched.
- [X] T145 [P] [US8] Write `specs/060-shadow-consistency/docs-handoff.md`: the wording for `interior-and-exterior-shaders.md` line 30 (the rays listed: a surface's and a light's traced `shadow()`) and line 40 (a segment ends "at the light or destination", with the light's position for a surface-side ray) for the docs session, and the four page images with their before and after hashes
  (T015 and T146). No task depends on that branch's merge.
- [X] T146 [US8] **(heavy)** Page images after: render the four scenes of T015 with the final build to the same names, write `specs/060-shadow-consistency/tools/page-images-after.sha256`, compare with the before file and record in validation.md which moved (FR-006's rule may leave them unchanged since they pass `Ps`). A moved image is reported to the docs session through `docs-handoff.md`; this spec does not re-render a page image.
- [X] T147 [US8] **(heavy)** Documentation checks: run the existing doc-path tests (`-R '_DocPaths'` as found by `ctest -N`) and the docs site's own gate and doc tests (`reference_docs_site_tools` in the maintainer's memory: they live in `openrender-worktrees/docs-tools`; run them from there without editing it, and report if they cannot run); then a grep audit over `docs/site/content`, `CLAUDE.md`,
  `DEVNOTES.md` and `specs/059-light-globals-in-blocks/` for the stale statements (a traced `shadow()` "defined only in a light", `shadow("shadow"` presented as current, "straight at the light", "spawns" a traced `shadow()` by a surface only) and record the result.
- [X] T148 [US8] Draft `specs/060-shadow-consistency/claude-md-draft.md` (a draft only; `CLAUDE.md` is not edited in this task): the edits to gotcha 25 (the traced `shadow()` names; `"shadow"` deprecated), 36 (the side of a surface-side traced ray), 48 (the traced `shadow()` from a surface inside `illuminance`, the receiver side; `shadowLightState()` is gone, its #236 answer and once-warning live in `shadowEndpoints`), 50 (the static-for-shading decision reads `timeGlobals`,
  not the four builtins' time bit), a new gotcha only if the maintainer wants one (default: none, as spec 059 did), the Recent Changes entry for spec 060 and the Active Technologies bullet, the determinism sweep entry count of the `-L '^determinism-sweep$'` line (915 + N, N from the sweep tasks), and the `solar` and `kRendererServicesVersion` statements (unchanged at 2.8.0). Also draft the `DEVNOTES.md` status
  lines and the text changes to spec 059's documents that FR-031 names (`specs/059-light-globals-in-blocks/` only where it says the traced form is light-only). No closing keyword next to an issue number.
- [X] T149 [US8] PAUSE (authorization): show `claude-md-draft.md` and wait for the maintainer's authorization of the `CLAUDE.md` edit. No `CLAUDE.md` edit is made before it.
- [X] T150 [US8] After authorization, apply the `CLAUDE.md` edit in this worktree only (never in the main checkout), exactly as drafted.
- [X] T151 [P] [US8] Apply the `DEVNOTES.md` lines and the spec 059 text changes of the draft (these are not `CLAUDE.md`; they follow the same authorization).
- [X] T152 [US8] Announce the `CLAUDE.md` edit: write a 3 to 5 line announcement in validation.md (which gotchas changed, the sweep count, the new Recent Changes entry) for the coordinator to pass to the other sessions (specs 058 and 034 rebase their own documents; nothing is edited in their worktrees).
- [X] T153 [US8] NEWS.md: one dated entry under "Unreleased" in the style of the entries there, covering what a user sees: a traced `shadow()` from a surface and from a volume shader traces toward the light; the traced form's far end and origin rule; `solar` length and cone; `"bias"` ignored on a traced call; `sblur`/`tblur` and the four-point form; the deprecations and the `oshader` warning;
  still frames; `MakeShadow` on tiled depth files and TIFF by content; one file name per kind; the changed probes. Name the issues in `(GitHub #276, #274, #148, #104, #256, #265)` form and #271 as the shadow half only; no verb of closing or fixing next to a number.
- [X] T154 [US8] Phase 10 gate: `git add` the docs, `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, `docs-handoff.md`, `claude-md-draft.md` and the page-image files; G1 (documents change no code, so it equals the last gate).
- [X] T155 [US8] PAUSE: report US8 (the pages changed, the page-image result, the grep audit, the announcement); wait for review and commit.

**Checkpoint**: the documents state the new rules.

---

## Phase 11: Validation and closing (Polish and cross-cutting; no story)

**Purpose**: the full macOS run against the starting tree's outputs, the Linux GCC 13 `-Werror` run, the architecture check, the audits and the closing record.

- [X] T156 **(heavy)** Full build of the final tree: `~/.claude/bin/cpujob s060-final-build cmake --build build --config Release -j4` (chunked if over 10 minutes); zero warnings (`-Werror`).
- [X] T157 **(heavy)** Everyday run, chunked as T011: `-LE 'determinism-sweep|gi_determinism_long'` at `-j4`; the failing set equals T011's by name (SC-009); a crash of the intermittent kind is re-run alone and recorded.
- [X] T158 **(heavy)** Determinism sweep in chunks of at most 320 entries at `-j2`: the full set, 915 + N entries (N from T045, T062, T088, T115, T127, T137), all green (SC-006); `-L volume` green.
- [X] T159 **(heavy)** Final guards: `-L architecture` (G1, allowlist and ribvector residual list untouched, FR-033), G2, G3, `-L smallscale`, `-L shadow276`, `-L shadow060`, `-L light_globals`, `-L arealight`, `-L cellshading`, `-L closuremode`, `-L libshader`, `-L rslcompile`, `-L shading_parity`, `-L state`, `-L texture_tile`, `-R 'ShadingContract_'`: green.
- [X] T160 **(heavy)** Final oracle (M3): `--check final --case A` and `--diff before final`; every scene that differs is listed in validation.md with its cause (decision 1, 2, 3, 6, #274, #104) and its measured difference, and appears in an approval already given (T047, T065, T087, T114); an unlisted difference is a defect, reported.
- [X] T161 **(heavy)** M8, #279's shadow-ray share: on a cell-shaded scene with a `shadow()` light and one with a surface calling a traced `shadow()`, read the end-of-frame transmission-ray statistics (`numTransmissionRays`) with `camerahits` `cells` against `hits` and write the share into validation.md. Measured, not fixed; the workarounds are `camerahits` `hits` and `Attribute "visibility" "int transmission" [0]` on non-casters.
- [X] T162 Audit (SC-006, FR-033, SC-009): `git diff <the baseline hash recorded at T001 in validation.md> HEAD -- tests src/libshader/tests` plus the untracked and staged files, read for a widened threshold, a `DISABLED` property, a removed or relabelled test, a reference other than `jit_pl_envshadow_probe`'s and the approved replay and image re-captures; `tests/architecture/allowlist.txt` unchanged; no new include or link edge
  (`DOMAIN_BOUNDARIES.md` needs no entry; if one does move, it goes to Resolved with spec 060 and the date). Repeat T044's R17 grep over the whole diff of `src/` (no added line calls `traceRayImpl`; every ray 060 adds goes through `traceTransmission`'s bundles). Record the result.
- [X] T163 Linux sync script: copy `specs/057-area-light-geometry/tools/sync_linux.sh` to `specs/060-shadow-consistency/tools/sync_linux.sh` with `R=/home/juvenal/Projects/Development/CLI/openrender-060`, its `case` guards pointing at the 060 tree (keep the refusal of `openrender`, `cellar`, `shrimp`, `openrender-029`, `openrender-038`, `openrender-057`), the host reached as
  `ssh -o HostKeyAlias=ubuntu-2404-desktop.v2-labs.io juvenal@172.16.32.138` (rsync with `-e` of the same), and in zsh every host-path pair written `"${H}:path"`. T005 showed the tree absent; the script creates it. Verify the copy on the host with `sha256sum -c` (a copy that reports success is not evidence).
- [X] T164 **(long)** Linux baseline of the starting tree, in the one authorized tree and before the final tree is put on it: export the starting tree (`git archive` of the baseline hash recorded at T001 in validation.md, with `.specify/` and `specs/060-shadow-consistency` left out and the rest of `specs/` kept: 25 test CMake files read files under `specs/`, so a baseline without it fails tests that have nothing to do with 060) over ssh into `openrender-060`, verified by a sha256 manifest, configure with the host's environment as the last Linux validation did (GCC 13, `-Werror`), build and run the everyday run in chunks, all through the remote
  `~/.claude/bin/cpujob s060-lbase-<x> ... -j2` (one chain at a time on the host; a timeout is re-run alone; never `-j4`). Record the failing set (known: GitHub #45 `TextureTile_RenderByteIdentical`). (Maintainer decision D3, approved 2026-12-04.)
- [X] T165 **(long)** Sync the final tree over it with `tools/sync_linux.sh --remove <retired paths>` (the sync never deletes; name every file the spec removed or renamed), then the remote build: `ssh ... '~/.claude/bin/cpujob s060-linux-build cmake --build build -j2'`. Any new GCC 13 warning (array-bounds, sign-compare, `-Wnull-dereference`, gotcha 4a) is fixed in the source, never suppressed.
- [X] T166 **(long)** Linux everyday run and sweep, remote, `-j2`, one after the other and chunked: `-LE 'determinism-sweep|gi_determinism_long'`, then `-L '^determinism-sweep$'` (about 26 minutes, in chunks); the failing set equals T164's (SC-009). Then `-L shadow276`, `-L shadow060`, `-L volume`, `-L light_globals`, `-L arealight`, `-L cellshading`, `-L architecture`, `-L probe_depth` and `-L shadow236`, each as its own remote cpujob.
- [X] T167 PAUSE (approval, references): the Linux `shaders.sha256` lines of `jit_pl_envshadow_probe` and the Linux trace-replay record (`tests/shading_contract/replay/linux.txt`) as the Linux run produced them (`check_shaders_bytes.cmake -DRECAPTURE=ON -DPLATFORM=linux` and `ShadingContract_TraceReplayRecord`, remote), with the causes (FR-030; FR-006 and decision 2). Show each diff; wait for approval; the `.rslo` reference is the same file as macOS's.
- [X] T168 After approval, write the Linux lines and the Linux replay record, bring the files back with `rsync` (no other Linux line moves: `git diff` of `src/libshader/tests/reference/linux/shaders.sha256` shows that shader's lines only), re-run `Shaders_BytesUnchanged`, `ShaderCompilerImmutability` and `ShadingContract_TraceReplay_` remote: green.
- [X] T169 Closing-keyword audit: over every file this spec touched or added (`git diff --cached --name-only`, the untracked files, the commit messages' drafts if any), `grep -nEi '(fix|fixes|fixed|clos|resolv)[a-z]*[ :]+#[0-9]+'` and a read of every line that names #286, #276, #274, #271, #148, #104, #256, #265, #279, #174: none carries a closing or fixing verb; #271, #279 and #174 are named as open. Record the grep and its empty result in validation.md.
- [X] T170 Complete `specs/060-shadow-consistency/validation.md`: the moved-image and moved-reference lists with approvals, the red evidence per phase, M1 to M10, the #148 and #279 records, the macOS and Linux results with failing sets, the new sweep entries, the architecture results, the findings reported, and an SC-001 to SC-010 table naming the task or result that closes each. Draft the merge-message notes for the maintainer
  (which issues the spec covers; #271, #279 and #174 are not closed) without a closing keyword.
- [X] T171 Final `git add` of every file of the spec; confirm `git status --short` shows no unstaged change to a tracked file and no stray file (`build*/` is ignored).
- [X] T172 PAUSE: final report to the maintainer: SC-001 to SC-010, the full lists, the Linux result, the open items; wait for the maintainer's review, commit and merge. Nothing in this file depends on that merge.

**Checkpoint**: validated on macOS and Linux; documents written; waiting for the maintainer.

---

## Dependencies and execution order

- **Phase order**: 1 → 2 → 3 → 4 → 5 → 6 → 7 → 8 → 9 → 10 → 11, with a PAUSE and a `git add` at each end.
- **Phase 2 depends on Phase 1** (the built starting tree, `build/start-tree/oshader`, the Debug tree) and blocks every story phase (the suite, `gen_scenes.py`, the red-option convention).
- **US1 (Phase 3) first**: it introduces `shadowEndpoints`, `worldDiagonal()` and `CShadedLight::distant`, which US2 reuses (`worldDiagonal()` in `solarCone.h`) and US7's mutation run edits.
- **US2 after US1**: the solar cone rule reads the receiver state the US1 helper already uses; the `solarlen_*` cases stay guarded until it lands.
- **US3 after US1**: `CShadowLookup` and the traced bias sit on the US1 helper's call sites; the second replay re-record (T086 to T087) needs the first (T046 to T048).
- **US4 after US3**: the deprecation warning for `"sampleBase"` lives in the lookup classes US3 creates; the compiler warning is independent of the runtime and could run alongside, but the phase order is kept.
- **US5, US6 independent** of US1 to US4 in code (the core and State, Texturing); they are ordered after them to keep one chain on the CPU. US6's tests use `Shadow060_samename` with both formats, so they follow Phase 5's parameter work only through the shared `gen_scenes.py`.
- **US7**: `cl_gate_probe` needs only the receiver-side traced call (US1) and is redefined at the end of Phase 3 (before the compiler warning of Phase 6); `jit_pl_envshadow_probe` also needs the trace-bias rule (US3) and stays in Phase 9; #148's verification already ran in Phase 2.
- **US8 after US1 to US7**: the documents describe what was built; the `CLAUDE.md` draft needs the final sweep count N and the moved lists.
- **Phase 11 last.** T164 (the Linux baseline) must run before T165 puts the final tree on the host.
- Inside a phase: tests first (red evidence recorded), then implementation, then green run, then the guard removal, then the gate.

### Parallel opportunities

- Phase 1: T003 and T004 (read-only); T009 to T015 are sequenced by the one CPU lock, not by data.
- Phase 3: T029 to T034 (different test files); T038 and T039 (different files); T045 with T043.
- Phase 4: T054 to T056; T062 with T061.
- Phase 5: T068 to T072.
- Phase 6: T091 to T093; T095 with T097.
- Phase 7: T104 to T106.
- Phase 8: T118 and T119; T121 to T123.
- Phase 9: T131 alone; the `cl_gate_probe` tasks of Phase 3 (T049 to T051) are sequential.
- Phase 10: T140 to T145 (separate documents), T151 with T150.
- Every build, test, render and sweep goes through the single `cpujob` lock one at a time: [P] means "can be written in parallel", never "can be run in parallel".

## Implementation strategy

- **MVP**: Phase 1, Phase 2 and Phase 3 (US1): the receiver-side traced `shadow()` toward the light, which is the defect of #276 and the one wrong picture a shader author sees. Phase 4 (US2) completes the P1 distant-light case; Phase 5 (US3) completes the P1 set.
- **Incremental delivery**: each phase is reviewed and committed by the maintainer before the next starts; the red option keeps every committed tree green; a moved image or reference never lands without its one-by-one approval.
- **Risk first**: `Solar_PowerOfTwoBitIdentity` (T060) can stop the work and go back to the maintainer; the first Linux build (T165) is the place a GCC 13 `-Werror` problem shows; the oracle diffs at every gate catch an image that moved for a reason no phase predicted.

---

## Phase 12: Convergence

**Purpose**: the converge stage (2026-12-06) checked the code, tests and documents against spec.md, plan.md and this file; Phases 1 to 11 are built and verified in the tree. What remains is documentation that still states the starting tree's behaviour or an earlier status (FR-031's "none says the traced form ...", FR-034's recording of the `.slo` format step). No source, test or reference changes. No task depends on the merge.

- [X] T173 Bring `DEVNOTES.md` row 42 (spec 060) up to the validated state per FR-031 (partial): the row says "Implemented through Phase 10 on macOS (the Linux run is Phase 11)", but Phase 11 is done (macOS 3061 everyday tests, sweep 995 of 995, Linux 3062 tests, sweep 995 of 995, `-L architecture` 47 of 47 on both; see validation.md "Linux results"). Reword it as row 41 (spec 059) words its own status ("Implemented and validated on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`; the Linux failing set is the baseline's: #45)", awaiting the maintainer's review), and add #295 (the Debug `numXforms` abort) and #297 (the one-channel texture over-read) to the row's "Open:" list, which now stops at #271, #279, #174 and #172 although the `CLAUDE.md` Recent Changes entry and validation.md name all six. No other line of `DEVNOTES.md` changes; no closing keyword next to an issue number.
- [X] T174 [P] Correct two deep-dive statements that spec 060 made stale, each as a dated correction in the file's own style, per FR-031 and FR-034 (partial): (a) `DEVNOTES_DETAILS/PLUGIN_ABI.md` (the paragraph "In a JIT (`.slo`) shader", about line 162) says "every other `.slo` still records 2.0.0"; since spec 060 a module that carries the named metadata `openrender.shader.timeglobals` (written only for a shader that names `time`, `dtime` or `dPdtime`) records 2.2.0 (`SLO_FORMAT_MINOR_TIMEGLOBALS`, `src/common/sloFormat.h`), whether or not it calls a DSO operand, and a renderer that reads only 2.0 or 2.1 refuses it before it links it; shipped `.slo` keep their bytes. (b) `DEVNOTES_DETAILS/OSHADER_UPDATES.md` (the `op_solar0_begin` bullet, about line 330) says the begin call "mirrors `SOLAR1EXPR_PRE` (`L = Ps` for active points ...)"; since spec 060 a no-argument `solar()` sets `L` through `solarCone.h` (a cone of PI around the placeholder axis `(0, 0, 1)`, `L` the world-bound diagonal long, along the direction nearest the receiver's `illuminance` axis). Read what `PluginAbi_DocPaths` and the other `*_DocPaths` tests parse from these two files first (version strings and paths), so the new wording keeps them green; then, after the coordinator confirms, `~/.claude/bin/cpujob s060-p12-docpaths ctest --test-dir build -R '_DocPaths' --output-on-failure`.
- [X] T175 [P] Remove the stale name from `tests/visual/shaders/shadow_maxdist_light.sl` line 3, per FR-031 and plan: Project Structure ("`shadowLightState()` removed") (partial): the comment still reads "which now answers 0, shadowLightState()", and the member is gone (its answer and once-warning live in `libshader::shadowSide`, `shadowRay.cpp`). Edit the comment only and keep the line count so the source lines of every diagnostic stay put; the shader is a test shader outside the 137-shader set, so no pinned byte may move. Check it with `oshader` (a light job, no lock) on the file before and after, in `.rslo` and `--jit`, and compare the output files with `cmp`; a byte difference stops the task and is reported.
