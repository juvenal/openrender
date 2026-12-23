---

description: "Task list for spec 034, RIS-style Pattern and Bxdf shader networks for RSL"
---

# Tasks: RIS-style Pattern and Bxdf shader networks for RSL

**Input**: Design documents from `specs/034-pattern-bxdf-networks/` (spec.md, plan.md, research.md R1 to R21 and M1, data-model.md, quickstart.md,
contracts/pattern-statement.md, contracts/reference-parameters.md, contracts/shader-group.md, contracts/bxdf-1.1.md, contracts/hooks-and-messages.md,
contracts/checks-and-tests.md)

**Prerequisites**: spec.md and plan.md are done. The maintainer approved decisions O-1 to O-6 on 2026-12-03 and spec.md was corrected to match; they are not reopened here:
O-1 primitive variables bind to the terminal layer only; O-2 a connected `ior` at or below 0 clamps to `nextafterf(0, 1)`; O-3 `ColorSamples` converts RIB literals only;
O-4 test shaders live in `tests/networks/shaders/`, never in `tests/shaders/probes/`; O-5 a parameter given twice in one statement refuses the statement; O-6 a second
`shader()`/`node()` call in one builder group is `CODE_BUG`.

**Base**: the starting tree of every comparison is the branch before its first source edit: master `13f58c75` (#284, #288 and #291 included) plus the
`specs/034-pattern-bxdf-networks/` artifacts, so `git diff 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'` is empty (the maintainer's merge commits bring master in; the comparison base is
master's `13f58c75`, not a merge hash). T001 checks that. No task merges anything.

**Tests**: requested by the spec (SC-001 to SC-008) and by constitution Principle III. Every behaviour change has its test written first and seen red on the starting code
(the red-first convention of specs 035, 054 and 057: a test that cannot compile yet lives in its own executable inside `if(OPENRENDER_034_RED_TESTS)`, default OFF; the task
that creates the API moves the test out of the block). Exceptions, stated where they occur: characterisation tests (green on arrival, shown red by a scratch flip) and
byte-identity guards.

**Organization**: the seven phases of plan.md are the phase boundaries, because the maintainer pauses at every phase. Inside a phase a task carries the user story it serves:
US1 `Pattern` defines a node and `reference` names it (P1); US2 networks render the same on both backends and every camera hider (P1); US3 a Bxdf's parameters come from
patterns (P1); US4 refusals are clear and leave nothing behind (P2); US5 nothing changes that was not asked for (P2); US6 unread layers do not run (P3). Phase 1, the
infrastructure tasks of Phase 2 and Phase 7 carry no story label.

## Conventions (read before the first task)

- **Paths** are relative to the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/034-pattern-bxdf-networks` (`$WT`). Work only there; never touch the main checkout.
  Line numbers in the design documents are from the plan stage: find an anchor by its text and name.
- **`[P]`** marks a task that touches files no other open task of its phase touches. A task that registers a test in a shared `CMakeLists.txt` or `.cmake` file carries no `[P]`.
  Without `[P]` a task depends on the task before it.
- **Build, test and render jobs** all go through `~/.claude/bin/cpujob <label> <command>` (labels `s034-...`): `-j4` at most on macOS, `-j2` for the determinism sweep, the oracle
  and every Linux job; never `-j8` or a bare `-j`. Never run a test binary directly (a hung one has no timeout): every run is `ctest` or a spec-local script under a `cpujob` job.
  **Before the first build or test job of a phase, ask the coordinator.** A job expected to run longer than about 10 minutes is marked **(LONG)**: run it in the background with the
  output redirected to `build/<label>.log` and wait for the completion notice (no polling). Nothing sets `CPUJOB_TIMEOUT`; a job that may exceed 2700 s is split by label or by `-R`
  (the oracle is resumable with `--resume`); exit 124 is re-run, never read as a test failure.
- **Swap check**: before every (LONG) job run `specs/054-shading-rate-all-hiders/tools/swapcheck.sh` (free swap at least 1 GiB; `--wait <minutes>` polls) and record the reading in
  `validation.md`; if it fails, wait or stop and report, never run the job anyway. On the Linux host record `free -m` before each long remote job. (A maintainer rule of spec 054, kept
  here: confirm at the first long job that it still applies.)
- **Linux** (Ubuntu 24.04, GCC 13 `-Werror`): `SSHO` (the ssh options, with the host key alias of the Linux validation host), `H` (user@host of the Linux validation host), `R` (the `openrender-034` tree on the host).
  Every `ssh` is `ssh ${SSHO} "${H}" ...`, every `rsync` is `rsync -e "ssh ${SSHO}" ...`, a host path is always `"${H}:${R}/..."` (zsh reads `$H:path` as a modifier). Only `${R}` is touched:
  never `openrender`, `openrender-029`, `openrender-038`, `cellar`, `shrimp` or another spec's tree. Remote jobs run `~/.claude/bin/cpujob` on the host at `-j2`, one chain at a time;
  a timeout is re-run alone.
- **No git in tests or builds.** Nothing a test, a build step or a spec-local tool runs calls git; lists come from `file(GLOB)` or explicit lists. The agent may use `git status`,
  `git diff`, `git log` to look and `git add` to stage.
- **Formatting**: `clang-format` with the repo's `.clang-format` on an edited file only if T002 recorded it clean before the edit; never reformat a file that was not clean.
- **No threshold is widened, no test disabled, no reference re-captured.** A task that changes an expected value or a reference names the maintainer approval it rests on. Three
  expectations change in this spec and all are named where they occur: `ShadingSystem_GroupOneLayer` (FR-010, O-6; T045), the `Bxdf_Layout_*` offsets (FR-014, contracts/bxdf-1.1.md;
  T074) and the newer-minor case of `Bxdf_Registry_*` in `tests/closures/test_bxdf_registry.cpp` (a table of 1.1.0 is no longer newer than the host, so the case uses 1.2.0; T074). `tests/architecture/allowlist.txt` and `tests/architecture/metrics-baseline.txt` are not edited (SC-008); a result that seems to need it is a PAUSE.
- **Hooks**: the optional `speckit.git.commit` hooks (before and after tasks, before and after implement) are declined. Nothing is committed, merged or pushed by an agent; `git add`
  is allowed. Each phase ends with `git add` of its files, `ctest --test-dir build -L architecture` (through `cpujob`), a report and a stop. The maintainer commits.
- **No closing keyword** (fix, close, resolve) is written next to an issue number in any file this spec touches; issues close only through the maintainer's merge message.
  No task depends on the merge: no post-merge step, no merge hash.
- **Stops**: a **PAUSE** is one named maintainer approval; the agent writes the proposal (a diff or numbers) and reports, and does not apply it, or start a task that depends on it, until
  the maintainer approves. A **CHECKPOINT** is the end of a phase.
- **Environment for renders** (no deploy tree in the worktree): `SHADERS=$WT/build/tests/networks/shaders:$WT/build/shaders:$WT/build/tests/shaders/probes ORENDERHOME=$WT
  DISPLAYS=$WT/build/src/display/file GEOMETRIES=$WT/geometry` (quickstart.md section 3); the ctest registrations set it themselves through `OPENRENDER_TEST_SHADERPATH` with
  `tests/networks/shaders`'s build directory in front.
- **Citations**: a task that implements a constrained field cites `data-model.md` and its `Entity.field`; the canonical constraint is not restated unless the task narrows it.

## Test inventory (targets; the final list is what the tasks register)

`ctest -L networks` about 123 tests (95 + the 28 `NetworkShutterSpace_*` (amended 2026-12-05 at implement, F7: #285 moving defaults)): `Reference_*` (grammar, 8), `Network_Refusal_*` (declare, attribute, option, primitive, split, resolve, shape, shader type, six statements, about 22),
`Pattern_*` (grammar, scope, ribOut round trip, bindings x2, preview, net client, about 14), `NetworkProbe_*` (closed forms and equalities, about 25), `Network_Formats_*` (6),
`Network_Lazy_*` (3), `Network_Isolation_*` (3), hooks and messages (5), identity, keys and assembly (about 8), `NetworkBxdf_*` (about 14), `Network_DocPaths` (1). Also: `Parity_network-*` (6),
`Bxdf_Layout_*`, `Bxdf_Registry_*` (newer-minor case) and `ShadingSystem_GroupOneLayer` (changed), and 33 `DeterminismSweep_network-*` entries (30 plus 3 mixed-format).

---

## Phase 1: Baseline, skeleton and test shaders (setup, no story)

**Purpose**: keep the starting tree's outputs before any source edit (macOS and Linux), then add the suite skeleton and the test shaders. No production file changes in this phase.

**Pause**: the maintainer reviews the baseline numbers and the skeleton.

- [X] T001 Confirm the base. `git merge-base --is-ancestor 13f58c75 HEAD` succeeds and `git diff --stat 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'` is empty (the branch is the starting tree
  plus the spec artifacts). Record `13f58c75` as the base hash, with `git rev-parse HEAD` and `git rev-parse master`, in `validation.md`: T098 and T112 diff against that hash. The branch holds master
  `13f58c75`: #284's fix (the writer round-trip tests ignore the `##CreationDate` line), #288 and #291 (`shade()`'s `N` fallback and the `smallscale` tests, which the everyday set runs) are in it. If master has moved
  past `13f58c75` when the run starts, say so in `validation.md` and carry on: the branch is the starting tree of every comparison, no task merges master. T023's round-trip test ignores `##CreationDate` as the writer tests
  of #284 do. Create `specs/034-pattern-bxdf-networks/validation.md` with empty sections: base and master drift; clang-format
  table; baseline failing sets (macOS, Linux); starting numbers (shader hashes, versions, sweep count, oracle scene count); red evidence per phase; the three expectation changes with their
  approvals; sweep entry counts; byte-identity evidence; macOS and Linux results; perf; findings reported to the maintainer.
- [X] T002 [P] Record in `validation.md` the clang-format status (`clang-format --dry-run -Werror` on the unedited HEAD file) of every file the plan edits: `src/common/{rendererc.h,variable.h}` (and
  `variable.l`/`variable.y`: not clang-formatted, note only; there is no `variable.cpp`: the entry points are in the generated `variable.y`), `src/ri/parse/{rib.l,rib.y,ri.h,ri.cpp,riInterface.h,riInterface.cpp}`, `src/ri/output/ribOut.{h,cpp}`, `src/ri/state/patternTable.h`,
  `src/ri/render/rendererContext.{h,cpp}`, `src/libshader/shading/{shaderGroup.h,shaderGroup.cpp,shaderRefs.h,shading.h,shading.cpp,shaderParameters.cpp,CMakeLists.txt}`,
  `src/libshader/closures/{bxdfAbi.h,builtinBxdfs.cpp,bxdfInstance.h,closureStep.cpp}`, `src/python/prman.py`, `src/lua/prman.lua`, `tests/shading_system/test_group_one_layer.cpp`,
  `tests/closures/{bxdf_layout_c17.c,test_bxdf_layout.cpp}`. A file not clean is edited by hand in its own style.
- [X] T003 Ask the coordinator, then configure and build the starting tree: `build/` is absent in this worktree. **(LONG)** Configure per CLAUDE.md (the shared vcpkg environment, `VCPKG_ROOT` and
  `VCPKG_INSTALLED_DIR` from the maintainer's profile): `~/.claude/bin/cpujob s034-config cmake -B build -S .`, then in the background with the log in `build/start-build.log`
  `~/.claude/bin/cpujob s034-build0 cmake --build build --config Release -j4`. It must finish with no error; a failure is reported before going on. This is the starting tree's build.
- [X] T004 Keep the starting tree's artifacts before any source edit, with plain `cp`, `nm` and `grep` (light commands): `mkdir -p build/start-tree && cp build/shaders/*.rslo build/shaders/*.slo
  build/start-tree/`; copy `build/src/oshader/oshader` to `build/start-tree/oshader`; write the sorted exported `op_*` and `rsl_*` symbols of `libRSLRuntime` to `build/start-tree/op_symbols.txt`;
  record in `validation.md` `kRendererServicesVersion` (2.7.0 expected), `OR_BXDF_ABI_VERSION` (1.0.0), the closure ABI (1.0.0), `RSLO_FORMAT_*` and `SLO_FORMAT_MINOR*` (`src/common/rsloFormat.h`,
  `sloFormat.h`) and the count of `.rslo` and `.slo` files (59 shipped each plus the probes' under `build/tests/shaders/probes`).
- [X] T005 **(LONG)** Starting-tree everyday run, in the background, after the swap check: `~/.claude/bin/cpujob s034-baseline ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4
  --output-on-failure > build/start-tree/baseline-everyday.log 2>&1` (split by label if it exits 124). Record the failing set (not "all green"), the `-L architecture` result, the ten `SmallScale_*` tests of #291 (label `smallscale`, included in this everyday run by the `-LE` filter; the sweep stays 915 entries: #291 added none), and write each `Visual_*`
  test's wall time to `build/start-tree/visual-times.txt` (the "before" of `perf.md`, SC-007).
- [X] T006 **(LONG)** Starting-tree sweep baseline: `~/.claude/bin/cpujob s034-sweep0 ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure > build/start-tree/baseline-sweep.log 2>&1`.
  Record the entry count (915 expected: the figure CLAUDE.md states; the plan's 948 is this plus 33) and the failing set.
- [X] T007 **(LONG)** Record the byte oracle on the starting tree, in this worktree (its code is the starting tree's: T001), before the network scenes exist:
  `~/.claude/bin/cpujob s034-oracle-rec python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --record start-034 --jobs 2 --resume build/start-tree/oracle-rec.ckpt > build/start-tree/oracle-rec.log 2>&1`.
  The record is `specs/054-shading-rate-all-hiders/oracle/start-034-macos.json` (the tool's own directory; staged as 034's evidence). Write the scene list the record holds, one path per line, to
  `specs/034-pattern-bxdf-networks/oracle/start-scenes.txt`; record the count (925 at spec 054) and fail if the record or the list is empty (a check that reads nothing passes: gotcha 43).
  No detached starting-tree worktree is used (quickstart.md and contracts/checks-and-tests.md say so too): the oracle derives its root from its own location, and this tree equals the starting tree until T028, so one record serves.
- [X] T008 Linux sync script: copy `specs/054-shading-rate-all-hiders/tools/sync_linux.sh` to `specs/034-pattern-bxdf-networks/tools/sync_linux.sh` with `R=.../openrender-034`, `SNAP=build/sync-034`,
  the `case` guards naming `*/openrender-034` as the only accepted tree and refusing every other (`openrender`, `openrender-029`, `openrender-038`, `cellar`, `shrimp`, another spec's), the host key alias as
  in Conventions (do not copy 056's or 057's scripts: they use the bare hostname). It is a deployment tool run by hand, never by a test or a build. The coordinator confirms the host and the tree;
  Maestri is the fallback. Run it (nothing under `src/` has changed yet) and check its `sha256sum -c`.
- [X] T009 **(LONG)** Linux starting-tree build, remote: `ssh ${SSHO} "${H}" "cd ${R} && ~/.claude/bin/cpujob s034-lx-cfg cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF"`,
  then the build at `-j2` in the background with the log on the host (`s034-lx-build0`). Record `free -m` first. A GCC 13 warning in the unedited tree is recorded, not fixed.
- [X] T010 **(LONG)** Linux baseline failing sets of the starting tree, remote, `-j2`, one chain at a time: `-L architecture`, then the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`), then
  the sweep (`-L '^determinism-sweep$'`, about 26 minutes). Record the failing sets in `validation.md` (known: GitHub #45 `TextureTile_RenderByteIdentical`).
- [X] T011 **(LONG)** Linux oracle record of the starting tree: on the host `python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --record start-034 --jobs 2 --resume build/oracle-rec.ckpt` through
  the remote `cpujob`; copy `start-034-linux.json` back into `specs/054-shading-rate-all-hiders/oracle/` and its scene list next to T007's (verify with `sha256sum` on both sides: a copy that reports
  success is not evidence). The Linux tree is not edited before this finishes.
- [X] T012 Suite skeleton: `tests/networks/CMakeLists.txt` with `nw_executable(<target> <source>...)` (links `ribRender`, `libRSLRuntime`, `openrendercommon` as `cl_executable` of
  `tests/closures/CMakeLists.txt` does, includes the same `src/ri/*` and `src/libshader/*` directories), `nw_test(<name> <exe> [LABELS ...])` (label `networks` always, its own working directory under
  `build/tests/networks/work/<ctest name>`), `nw_shader(<name>)` and `nw_shader_copy(<source> <newname>)` (compile through `CMake/CompileShader.cmake` into `${CMAKE_CURRENT_BINARY_DIR}/shaders`, `.rslo`
  always and `.slo` with the JIT; the copy gives the same body a distinct name for mixed-format scenes, GitHub #167), target `networks_shaders`, `nw_render_pair_test` over a `tests/networks/render_pair.cmake`
  adapted from `tests/arealight/render_pair.cmake` (`EXPECT_EQUAL` / `EXPECT_DIFFERENT`, no git call), and the `OPENRENDER_034_RED_TESTS` option (default OFF) declared in `tests/CMakeLists.txt` next to
  spec 035's; one `add_subdirectory(networks)` line there. The 137-shader checks do not read this directory (O-4, contracts/checks-and-tests.md).
- [X] T013 [P] Test shaders, nodes, in `tests/networks/shaders/` (RSL 1, surface type, `output varying <type>` results; M1 measured that `varying matrix` compiles in both formats): `nw_s.sl` (`f = s`),
  `nw_square.sl` (`f = s * s`), `nw_scale.sl` (`varying float x`, `uniform float k`; `f = k * x`), `nw_two.sl` (`f` and a colour `c`), `nw_uniform.sl` (`output uniform float f`), `nw_time.sl` (`f = time`),
  `nw_random.sl` (`f = random()`), `nw_color.sl`, `nw_point.sl` (colour and point outputs: the conversion pair), `nw_matrix.sl` (`output varying matrix m`), `nw_aov.sl` (a parameter named and typed like a
  declared AOV, the R4 refusal). Register each with `nw_shader`.
- [X] T014 [P] Test shaders, isolation and non-surface nodes: `nw_globals.sl` (writes `Ci`, `Oi`, `N`, `P`, `s` and every other standard global a surface shader can name, from the list of `rslo.cpp`
  `VARIABLE_P` to `VARIABLE_ALPHA`; calls `illuminance`, `diffuse`, `ambient`, `gather`, `occlusion`; `output varying float f = s`), `nw_light.sl` (a light), `nw_disp.sl` (a displacement), plus
  `nw_atmos.sl` and `nw_imager.sl` for the node-type refusals.
- [X] T015 [P] Test shaders, consumers: `nw_surface_f.sl` (`varying float Kd`; `Ci = Kd; Oi = 1`), `nw_surface_c.sl` (`varying color Kd`), `nw_surface_m.sl` (`varying matrix M`, colour from a fixed point
  transformed by it), `nw_surface_uniform.sl` (`uniform float Kd`: the varying-into-uniform refusal), `nw_surface_deriv.sl` (writes `Du(Kd)`, `Dv(Kd)` and `Deriv(Kd, s)` into `Ci`),
  `nw_surface_local.sl` (the same three expressions over a local `varying float x = s * s`: the derivative oracle of contracts/checks-and-tests.md), `nw_displace.sl` (`varying float amount`) and
  `nw_displace_local.sl` (the same displacement over a local expression: the oracle of T056's displacement probe, an addition to the contract's shader table), and a consumer with a
  `varying point` and a `varying normal` parameter for the conversion pair. The `nw_*_slo` copies come from `nw_shader_copy`, not from copied text.
- [X] T016 Build `networks_shaders` and prove the 137 untouched: `~/.claude/bin/cpujob s034-nwshaders cmake --build build --target networks_shaders -j4`, then `~/.claude/bin/cpujob s034-137 ctest --test-dir build -R
  'ShaderCompilerImmutability|Shaders_BytesUnchanged|Compiler_Bytes137|Compiler_Detection|Compiler_MetadataEqualsReader|ShaderMetadata_Shipped|Sloinfo_Output137' -j4 --output-on-failure`: every
  shader of the new directory compiles in both formats and the seven checks stay green with their counts unchanged (O-4's reason, measured). Record it.
- [X] T017 Write `specs/034-pattern-bxdf-networks/tools/gen_scenes.py` (not run yet: the scenes would change the oracle's corpus; they are generated in Phase 4, after T007 and T011). It writes the probe,
  derivative, isolation, displacement, parity and sweep scenes of contracts/checks-and-tests.md into `examples/rib/tests/network-*.rib`: a unit `Patch "bilinear"` facing the camera, `PixelFilter "box" 1 1`,
  64 x 64, one sample per pixel, `ShadingRate` finer than a pixel (spec 054), a float display (`Quantize "rgba" 0 0 0 0`, a float TIFF, as the sweep's `FLOAT` entries need) so that a closed form
  above 1 (chain3's `2s`) is not clamped, with the scenes `network-{chain2,chain3,fanout,twooutput,displace}-{reyes,zbuffer,raytrace}{,-slo}`,
  `network-mixed-{reyes,zbuffer,raytrace}` (each layer's format chosen through distinct node names, GitHub #167), `network-broadcast-*`, `network-isolation-*`, `network-deriv-*` and
  `network-deriv-local-*` (reyes, zbuffer, raytrace cells, raytrace `camerahits "hits"`), `network-displace-local-*`. The header comment of each says it is generated. `gen_scenes.py --check` re-generates in memory
  and compares with the files on disk (a generator that is out of date fails; gotcha 21's rule).
- [X] T018 Run `~/.claude/bin/cpujob s034-arch1 ctest --test-dir build -L architecture -j4 --output-on-failure`: same result as the baseline (T005). The new `tests/networks` sources are test code and add no
  edge; if `archcheck` wants the directory classified, add the line to `tests/architecture/domain-map.txt` as the "Architecture check" section of `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` describes (a
  classification, not an allowlist line) and say so.
- [X] T019 Stage `specs/034-pattern-bxdf-networks/{validation.md,tools,oracle}`, `specs/054-shading-rate-all-hiders/oracle/start-034-*.json`, `tests/networks`, `tests/CMakeLists.txt` with `git add` (never commit).
  Report the baseline numbers (macOS and Linux failing sets, sweep count, oracle scene count, the 137 result) and stop. Remind the maintainer to commit.

**Checkpoint**: baselines recorded on both platforms; skeleton and shaders compile; no production file changed; architecture as baseline.

---

## Phase 2: Foundational, the `reference` class and the `Pattern` statement (Infra and Scene Interface; FR-001, FR-002, FR-005 in part)

**Purpose**: `reference` as an inline-declaration class reachable only through `parseReference()`, and `Pattern` carried through RIB, the C API, ribOut, the back-ends and the bindings. The core
parses and ignores `Pattern` until Phase 3 (the base `RiPatternV` ignores it, as for `Bxdf` in a light session): no scene without `Pattern` or `reference` can change.

**Independent test**: `ctest -L networks` for the grammar, round trip and bindings; the everyday set unchanged against T005.

### Tests first (red on the starting code)

- [X] T020 [P] [US1] Write `tests/networks/test_pattern_statement.cpp` (in-process, a recording `CRiInterface` back-end and `CRiStandardSession`, as `tests/closures/test_bxdf_statement.cpp` does):
  `Pattern_Grammar_Rib` (`Pattern "n" "h" "float f" [1]` reaches `RiPatternV` with the name, the handle and the list), `Pattern_Grammar_MissingHandle` (`Pattern "checker" "float frequency" [8]` is a syntax
  error at `[8]`), `Pattern_Grammar_CApi` (`RiPattern`/`RiPatternV`), `Pattern_Grammar_ObjectBegin` (an error inside `ObjectBegin`, RISpec 3.2 section 5.10, the `Bxdf` rule, GitHub #207, `VALID_BXDF_BLOCKS`),
  `Pattern_Grammar_BeforeWorldBegin` (valid wherever `Bxdf` is). Registered in the `OPENRENDER_034_RED_TESTS` block.
- [X] T021 [P] Write `tests/networks/test_reference_grammar.cpp` (links `openrendercommon` only): `Reference_Grammar_Accepts` (`parseReference` of `reference float|color|point|vector|normal|matrix <name>` answers
  `container == CONTAINER_REFERENCE`, the target `type`, `numItems` 1, `numFloats` 1: data-model.md `CVariable.container`, `CVariable.type`, `CVariable.numItems`, `CVariable.numFloats`),
  `Reference_Grammar_ParsesForLaterRefusal` (`reference string x` and `reference float[2] x` parse), `Reference_Grammar_Refuses` (`reference struct`, `reference bxdf`, `reference varying color x`, `reference` with no type),
  `Reference_ParseVariableRefuses` (`parseVariable()` answers FALSE for every `reference ...`, and still parses every class it parsed: a table of the existing declarations, which includes
  a parameter literally named `reference`: `"float reference"` and `"uniform color reference"` keep parsing, because `reference` is a keyword only in `parseReference()` mode, R7; and `parseReference()` of
  `"reference float reference"` answers the parameter name `reference`), `Reference_EnumAppended`
  (`CONTAINER_UNIFORM` to `CONTAINER_CONSTANT` keep their values 0 to 4 and `CONTAINER_REFERENCE` is 5: data-model.md `EVariableClass`). Label `common` as well.
- [X] T022 [P] Write `tests/networks/test_reference_sites.cpp`: `Network_Refusal_Declare`, `_Attribute`, `_Option`, `_DisplayChannel`, `_Hider` pin today's "not declared" text for a `reference` declaration at
  each existing call site (green on arrival: characterisation, K-6; shown red by a scratch flip), and `Network_Refusal_Primitive` pins the new wording of `parameterListCheck` ("a reference parameter is accepted
  only by Pattern, Bxdf, Surface and Displacement", `CODE_BADTOKEN`; red on the starting code).
- [X] T023 [P] [US1] Write `tests/networks/test_pattern_ribout.cpp`: `Pattern_RibOutRoundTrip` (a scene with `Pattern`, `Bxdf` and `reference` declarations, read, written by `CRibOut`, read again: the statements, handles,
  declarations and their order are identical, D5; the comparison skips the `##CreationDate` line, T001) and `Pattern_RibOutReference` (both `writePL` overloads write `"reference color Kd" ["chk:Cout"]` as one string,
  never as `%g %g %g`).
- [X] T024 [P] [US1] Bindings tests modelled on `tests/python/test_prman_bxdf.py` and `tests/lua/test_prman_bxdf.lua`: `tests/python/test_prman_pattern.py` and `tests/lua/test_prman_pattern.lua` (`Pattern(name, handle,
  parameterlist)` writes the statement; a reference entry `{"reference color Kd": "chk:Cout"}` writes `"reference color Kd" ["chk:Cout"]`; a missing or empty handle raises at the call, `ValueError` and `error()`),
  registered as `Pattern_Bindings_python` and `Pattern_Bindings_lua` the way spec 035 registered its two (skipped, not failed, where the interpreter is absent, with the same message). Both write the same
  scene (a `Pattern`, a `Bxdf` and a `Surface` with a reference entry) to a file, and a third check, `Pattern_Bindings_SameText` (skipped unless both interpreters exist), compares the two files byte for byte
  (SC-005: "the Python and Lua helpers produce the same RIB text").
- [X] T025 [P] [US1] Write `tests/networks/test_pattern_preview.cpp`: `Pattern_PreviewIgnores` (a scene with `Pattern` read through the preview back-end `"preview"` produces the same wireframe as the same scene
  without it and no diagnostic), modelled on `tests/preview/test_arealight_preview.cpp`.
- [X] T026 Red evidence (ask the coordinator first): configure `-DOPENRENDER_034_RED_TESTS=ON` (`~/.claude/bin/cpujob s034-p2-cfg cmake -B build -S . -DOPENRENDER_034_RED_TESTS=ON`; every configure and reconfigure
  of this spec is a `cpujob` job), build the red executables one by one (`~/.claude/bin/cpujob s034-p2-red cmake --build build --target <exe> -j4`) and run
  `-R 'Reference_|Pattern_|Network_Refusal_Primitive|Network_Refusal_Declare'`. Expected red: every `Pattern_*` and `Reference_*` test (the missing symbol or the parse error), `Network_Refusal_Primitive`;
  expected green: `Network_Refusal_Declare`, `_Attribute`, `_Option`, `_DisplayChannel`, `_Hider` and the existing-class half of `Reference_ParseVariableRefuses`. Record each failing assertion in `validation.md`,
  then reconfigure with the option OFF (`cpujob s034-p2-cfg0 cmake -B build -S . -DOPENRENDER_034_RED_TESTS=OFF`).
- [X] T027 Inventory before the first edit (light greps, recorded in `validation.md`): every `parseVariable(` call site (67 expected: R7; a different count is reported), every `switch` over a variable container, and every file that
  names `RiBxdfV`/`RiBxdf`. T028 and T032 work from this list.

### Implementation

- [X] T028 Infra: `src/common/rendererc.h` appends `CONTAINER_REFERENCE` after `CONTAINER_CONSTANT` (data-model.md `EVariableClass`); no RI token is added, so `Common_VocabularyConsistency` stays green.
  Before building, grep every `switch` over a container (`switch (.*container`, `->container`, `.container`) in `src/` and list them in `validation.md`: the plan (K-6) says none can meet the new value,
  and the `-Wswitch` result of the build (macOS here, GCC 13 in T037) is the check. A warning is fixed with an explicit `CONTAINER_REFERENCE` case that reports `CODE_BUG`, never with a suppression.
- [X] T029 Infra: `src/common/variable.l`, `variable.y`, `variable.h` (there is no `variable.cpp`; the entry points are in `variable.y`): the keyword `reference` (token `VAR_REFERENCE`), **recognised by the scanner only while `parseReference()` runs** (a
  scanner flag set and cleared by that entry point; in `parseVariable()` mode the word lexes as an ordinary identifier, so a parameter named `reference` parses exactly as today: FR-021), the rule `reference <type> <name>` and
  `reference <type>[n] <name>` filling data-model.md `CVariable.container`, `CVariable.type`, `CVariable.numItems`, `CVariable.numFloats` (1), and the new entry point `int parseReference(CVariable *, const char *)`
  (declared in `variable.h`); `parseVariable()` refuses the keyword and answers FALSE as for any unknown word, so none of the 67 call sites changes (R7). A class keyword combined with `reference`
  does not parse; `struct` and `bxdf` do not parse. flex and bison are mandatory; a new grammar conflict fails the build (the `%expect` check).
- [X] T030 Move the T021 and T022 tests out of the red block, build (`~/.claude/bin/cpujob s034-p2-b1 cmake --build build --config Release -j4`) and run `-R 'Reference_|Network_Refusal_(Declare|Attribute|Option|DisplayChannel|Hider)'`
  and `-L 'common|libshader|rslcompile'` (the compiler and the shader loaders call `parseVariable()` too): green, with `Network_Refusal_Primitive` still red until T031.
- [X] T031 [US1] Scene Interface grammar: `src/ri/parse/rib.l` (the keyword `Pattern` returns `RIB_PATTERN`) and `rib.y` (`RIB_PATTERN RIB_TEXT RIB_TEXT ribPL { RiPatternV($2, $3, ...) }`, one rule, no one-string form;
  contracts/pattern-statement.md). `parameterListCheck` (`rib.y`) words the error for a reference: after `parseVariable()` fails it tries `parseReference()` only to give the `CODE_BADTOKEN` text of
  contracts/reference-parameters.md "Who accepts it" (primitives row).
- [X] T032 [US1] C API and back-ends: `src/ri/parse/ri.h` and `ri.cpp` (`RiPattern(RtToken name, RtToken handle, ...)`, `RiPatternV`, `checkAttribute("RiPattern", VALID_BXDF_BLOCKS)`), `riInterface.{h,cpp}`
  (virtual `RiPatternV`, ignores, no diagnostic: the preview and every non-rendering back-end inherit it). Then `grep -rn "RiBxdfV\|RiBxdf\b" src tests CMake docs DEVNOTES_DETAILS` and give `RiPatternV` the same
  treatment at every other place that names `RiBxdfV` (export lists, header lists, wrappers, the bindings' C glue), recording the list in `validation.md`; a back-end that overrides `RiBxdfV` is
  recorded and decides whether `RiPatternV` is ignored on purpose.
- [X] T033 [US1] ribOut: `src/ri/output/ribOut.{h,cpp}` `RiPatternV` writes `Pattern "name" "handle"` and `writePL(...)` on one line in statement order (D5); both `writePL` overloads call `parseReference()`
  after `parseVariable()` fails and write a `CONTAINER_REFERENCE` value as one string (the overloads switch on `type`, so `reference color` would otherwise print a `char **` as `%g %g %g`). ribOut includes no
  renderer-core header (`SceneInterface_RibOutNoCore`).
- [X] T034 [P] [US1] Bindings: `src/python/prman.py` `Pattern(self, name, handle, parameterlist=None)` and `src/lua/prman.lua` `Ri:Pattern(name_str, handle_str, parameterlist)`; a missing or empty handle raises at
  the call (the helper never writes a statement the parser rejects).
- [X] T035 Move the T020, T023, T024 and T025 tests out of the red block, build, run `-L networks` (`~/.claude/bin/cpujob s034-p2-t ctest --test-dir build -L networks -j4 --output-on-failure`): all green,
  including `Network_Refusal_Primitive`.
- [X] T036 Everyday regression of the Infra change: **(LONG)** `~/.claude/bin/cpujob s034-p2-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/p2-everyday.log 2>&1`;
  the failing set equals T005's (a new failure is a regression of this phase, a vanished one is recorded).
- [X] T037 Linux early compile of the Infra change (recommended: GCC 13 `-Wswitch` and `-Werror` on the new enumerator): run `specs/034-pattern-bxdf-networks/tools/sync_linux.sh`, then the remote
  `~/.claude/bin/cpujob s034-lx-b2 cmake --build build -j2` (LONG) and `-L 'networks|common|architecture'` at `-j2`. Any new warning is fixed in the source. (The Linux baseline tree of T009 to T011 is the same
  directory: the baseline results were recorded before this edit.)
- [X] T038 Architecture: `~/.claude/bin/cpujob s034-arch2 ctest --test-dir build -L architecture -j4 --output-on-failure` (no allowlist line added or removed; the `metrics-baseline.txt` result is reported, not edited).
- [X] T039 Stage the phase's files with `git add`, record the red and green evidence in `validation.md`, report, and stop. Remind the maintainer to commit.

**Checkpoint**: `reference` parses only through `parseReference()`; `Pattern` is carried by RIB, the C API, ribOut and the bindings and ignored by the core; everyday set unchanged.

---

## Phase 3: US1 and US4, scope, the split and the refusals (renderer core, builder checks; FR-003, FR-004, FR-006, FR-008, FR-009)

**Purpose**: `Pattern` defines a node in the current scope; `reference` parameters are split from literals and checked against the pattern table before any key is taken; every refusal is clear and
leaves nothing behind. A node with no reference works end to end; a statement whose references all check out is refused with an interim `CODE_INCAPABLE` ("assembly lands with Phase 4"): the group
exists only from Phase 4, and a valid connection must never be silently dropped.

**Independent test**: `Pattern_Scope_*`, `Network_Refusal_*`, `Network_Keys_*` at the Scene Interface and Graphics State level; no shading.

### Tests first

- [X] T040 [P] [US1] `tests/networks/test_pattern_scope.cpp`: `Pattern_Scope_Exit` (US1.1: a node defined in `AttributeBegin` is not found after `AttributeEnd`, and an outer node of the same handle is again the one found),
  `Pattern_Scope_RedefineReplaces` (a same-scope redefinition replaces the entry in place), `Pattern_Scope_NestedShadows` (spec 025's rules kept), `Pattern_Scope_BeforeWorldBegin` (a pre-world `Pattern` is kept
  through `WorldBegin`, as a `Bxdf` is, FR-003), `Pattern_NetClient` (a `-P:N` client returns without effect, FR-004, modelled on `tests/arealight/test_binding_noframe.cpp`), and the two cases of FR-003's last
  sentence that need no group: `Pattern_Scope_PreWorldBxdfAndDisplacementKept` (a pre-world `Bxdf` and a pre-world `Displacement` without references are still bound after `WorldBegin`: characterisation, green on
  arrival) and `Pattern_Scope_PreWorldSurfaceKept` (a pre-world `Surface` is kept through `WorldBegin`, as today: characterisation, green on arrival; its variant with references is T057's) (corrected 2026-12-05 at implement: measured, a pre-world Surface is kept).
  Nodes without references only; the consumer-side cases of US1.2 and US1.3 need a group and are in Phase 4 (T057).
- [X] T041 [P] [US4] `tests/networks/test_refusal_split.cpp`: `Network_Refusal_Split_*`, one test per row 1 to 5 of contracts/reference-parameters.md "Split" (type outside the six, array, not exactly one string, no
  colon or empty handle or empty output with the split at the last colon, the same parameter twice as two references or as a reference and a literal: O-5) on all four statements, plus `Network_Refusal_EmptyHandle` and
  `Network_Refusal_MissingName`. Each asserts the diagnostic fragment, that the previous binding is unchanged, and that the instance-key sequence of the following statements is unchanged.
- [X] T042 [P] [US4] `tests/networks/test_refusal_resolve.cpp`: `Network_Refusal_Resolve_*`, rows 6 to 13 of contracts/reference-parameters.md and US1.4, US1.5, US4.1, US4.2: a handle never defined, defined in a closed scope,
  defined later, and US4.7's cycle cases (`Pattern "a" "a" "reference float x" ["a:f"]` with no earlier `a`: unresolved, never a separate error; with an earlier `a` the reference resolves to that earlier node,
  not to itself); an unknown output (the diagnostic lists the node's real outputs, or says it has none); a consumer parameter that does not exist, is an `output`, an array or `STORAGE_GLOBAL`; a declared type that
  differs from the parameter's; `float` into `color` and `point`, `point` into `vector`, `matrix` into `color` refused naming both types; a `varying` output into `nw_surface_uniform`'s `uniform` parameter refused saying it
  must be declared `varying`. Same three assertions per case (diagnostic, binding unchanged, keys unchanged). The accepted `color`/point-like pair needs a group and is in T057.
- [X] T043 [P] [US4] `tests/networks/test_refusal_types.cpp`: `Network_Refusal_ShaderType_*`: a `reference` given to `LightSource`, `AreaLightSource`, `Atmosphere`, `Interior`, `Exterior` and `Imager` is refused with
  `CODE_INCAPABLE` naming the shader type (six tests), the lights' failure exit clears `pendingInstanceKey`; a `Pattern` naming a light, displacement, atmosphere or imager shader is refused naming the type;
  `nw_aov` is refused (R4) naming the parameter (each of the node-type and `nw_aov` refusals asserts the key sequence unchanged: the node rules run on the `find()` description before `bind()`, M1, T048);
  `Pattern` inside `ObjectBegin` is refused; a consumer or node shader that is not found behaves as today (the shading system's diagnostic; `Pattern` defines nothing).
- [X] T044 [P] [US4] `tests/networks/test_keys.cpp`: `Network_Keys_FailedPatternThenLight` (US4.6, the `LightKey_NoLeakAcrossFailedLight` rule extended: a failed `Pattern` then a good `LightSource` with a handle takes its own
  key), `Network_Keys_OnePerNode` (a good `Pattern` takes exactly one key at its statement, FR-008; two nodes take two, in statement order), `Network_Keys_RefusedTakesNone` (every refusal class, the node-rule refusals included: a `Pattern` naming a light, displacement, atmosphere or imager
  shader and `nw_aov` take no key and leave the sequence of the following statements as it was: `node()` checks its rules before `bind()`), and `Network_Keys_PreWorldSharesOrdinal` (inherited behaviour,
  pinned, not a requirement: with no `FrameBegin`, `RiWorldBegin` resets `shaderOrdinal` to 0 (`rendererContext.cpp`), so a pre-world `Pattern` node takes ordinal 0 and the world's default surface (bound by `RiWorldBegin` next) takes ordinal 0
  again: the two instances carry the same key, as a pre-world `Displacement` and the default surface do today; the default light takes 1 and the first user shader 2; with a `FrameBegin` the ordinals continue and the keys differ. (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader) Red on the starting code (no `Pattern` defines a node yet) and green with T049: a
  characterisation of what the code does, shown red by that, not by a scratch flip. Changing it would move every scene's keys, which FR-021 forbids; T113 drafts the issue). The existing `LightKey_*`, `Bxdf_NoKey` and
  spec 039's key tests are run unchanged in T051.
- [X] T045 [US4] Change the expectation of `tests/shading_system/test_group_one_layer.cpp` (`ShadingSystem_GroupOneLayer`) to the new builder contract: `connect()` now has the five-argument form (`declaredType`) and stages
  a connection, `connect()` with a `toLayer` other than null or `""` is `CODE_BUG`, a second `shader()` in one `begin()`/`end()` is `CODE_BUG` (contracts/shader-group.md), and the "not supported before spec 034"
  text is gone. **Rests on spec.md FR-010 and maintainer decision O-6 (2026-12-03).** The test is not disabled and no threshold moves; show the diff in the checkpoint report. The positive multi-layer cases are T057's.
- [X] T046 Red evidence (configure with the red option ON and, afterwards, OFF as T026 does, each through `cpujob`): build the red executables, run `-R 'Pattern_Scope_|Pattern_NetClient|Network_Refusal_|Network_Keys_|ShadingSystem_GroupOneLayer'`. Expected red: everything that needs `RiPatternV` in the core, the split,
  the builder checks and the new `connect()`; expected green: `Network_Refusal_ShaderType` rows for lights where today's code already ignores an unknown declaration (record which). Record each failure.

### Implementation

- [X] T047 [US1] `src/libshader/shading/shaderRefs.h`: `patternNodeOf(const ShaderGroupRef &)`, a checked cast answering `nullptr` for anything that is not a `CShaderInstance` (a `CBxdfInstance` included); `src/ri/state/patternTable.h`
  gets comments only (034 consumes the table; redefinition and shadowing rules confirmed, spec 025's "Spec 034 must revisit" note closed in the header).
- [X] T048 [US4] `src/libshader/shading/shaderGroup.{h,cpp}`: `SStagedReference`, the new `connect(fromLayer, fromParameter, toLayer, toParameter, declaredType)` (stages; `false` and `CODE_BUG` only for a `toLayer` that names
  something else), the second `shader()`/`node()` as `CODE_BUG` (O-6), `shader()` finding the description through `ShadingSystem::find()` (no instance, no key) and checking every staged reference in the order
  of rows 6 to 13 (R5, R9; one diagnostic naming the statement, the consumer, the parameter, the handle and the reason; the colour/point-like pair is accepted with its one `CODE_CONSISTENCY` warning:
  data-model.md `SEdge.pair`), `node()` adding the node rules (type `SL_SURFACE`, no `STORAGE_GLOBAL` parameter: R4), **checked on the same `find()` description, before `bind()`, in the same pass as the reference checks** (the
  node rules come first, then rows 6 to 13; `bind()` is never called for a statement a node rule refuses, so no key is taken: FR-008, M1). A refusal returns before `bind()`: the previous binding, `pendingInstanceKey` and the key sequence
  are untouched. When every check passes the builder refuses with the interim `CODE_INCAPABLE` text (assembly lands in Phase 4; nothing is loaded, bound or keyed), never dropping a connection.
- [X] T049 [US4] `src/ri/render/rendererContext.{h,cpp}`: the one split helper (`parseReference()` first, then literals in order; rows 1 to 5 of "Split"), `RiPatternV` (steps 1 to 8 of contracts/pattern-statement.md: net
  client, empty name, empty handle, split, builder, `node()`, `end()`, `getAttributes(TRUE)->patterns.define(handle, ShaderGroupRef::adopt(node))`), `RiSurfaceV` and `RiDisplacementV` (no reference: today's `getShader()` path
  exactly, byte for byte; with references: the builder), `RiBxdfV` (split and its refusals now; every Bxdf with a reference is refused with the interim `CODE_INCAPABLE` until Phase 5) and the six refusing statements
  (`RiLightSourceV`, `RiAreaLightSourceV`, `RiAtmosphereV`, `RiInteriorV`, `RiExteriorV`, `RiImagerV`: contracts/reference-parameters.md "Who accepts it"; the lights' failure exits clear `pendingInstanceKey`).
- [X] T050 Add the new sources to `src/libshader/shading/CMakeLists.txt` only where a file was added (none yet), move the Phase 3 tests out of the red block, build and run `-R 'Pattern_|Network_Refusal_|Network_Keys_|ShadingSystem_'`
  (`~/.claude/bin/cpujob s034-p3-t ...`): green.
- [X] T051 Regression of the statements: `~/.claude/bin/cpujob s034-p3-reg ctest --test-dir build -L 'bxdf|closures|state|shading_system|shading_parity|common|smallscale' -j4 --output-on-failure` and the key tests by name
  (`-R 'LightKey_|Bxdf_NoKey|Bxdf_Refusals|SamplingKey'`): green and equal to T005's set.
- [X] T052 Architecture: `~/.claude/bin/cpujob s034-arch3 ctest --test-dir build -L architecture -j4 --output-on-failure`: no allowlist line added or removed, the Principle VIII table unchanged (Shading reads Graphics State's
  `CAttributes::patterns`: allowed, `attributes.h` is already included by `shaderParameters.cpp`).
- [X] T053 Stage, record evidence (including the `ShadingSystem_GroupOneLayer` diff and its approval) in `validation.md`, report, stop.

**Checkpoint**: `Pattern` nodes (without references) live in the scope table; every refusal of US4 is tested; a valid reference is refused as an interim, never dropped; no scene without `Pattern` or `reference` changed.

---

## Phase 4: US2, US6 and the hooks, shader groups and their execution (Shading; FR-007, FR-010 to FR-013, FR-016 to FR-019, FR-022)

**Purpose**: `CShaderNetwork`, `CShaderGroup`, group assembly, `runShaderNetwork` with its private copy of the globals and the nesting-safe lighting gate, `Surface`/`Displacement` with references, the parameter
hooks (union of `usedParameters`, terminal-only primitive variables), and lazy layers. A binding with no reference stays the plain instance.

**Independent test**: `NetworkProbe_*` against hand-computed pixels, `Network_Formats_*`, `Network_Lazy_*`, `Network_Isolation_*`, and the hook tests.

### Tests first

- [X] T054 [US2] Generate the scenes after the oracle records exist (T007, T011): run `python3 -I specs/034-pattern-bxdf-networks/tools/gen_scenes.py` (the scene list only grows `examples/rib/tests`; `gen_scenes.py --check` is
  clean). Also (amended 2026-12-05 at implement, F7: #285 moving defaults) the 28 scenes of `NetworkShutterSpace_*` (`space-default` frames of `tests/cellshading/scenes`, the `Pattern` where the `Surface` was) into `tests/networks/scenes/`, and the node shaders `nw_space_default.sl` (a node with three named-space defaults and a colour output) and `nw_space_default_surface.sl` (the same defaults on a consumer, for the terminal tests). Add `tests/networks/probe_check.cpp` (modelled on the area-light and closure probe checkers: find them with `grep -rn "AreaLightProbe_\|ClosureProbe" tests`, reuse their tolerance rule and write down which;
  none widened): it renders through `$<TARGET_FILE:orender>` with the shader path of Conventions, reads the written image and compares each pixel centre with the closed form of contracts/checks-and-tests.md.
- [X] T055 [P] [US2] Also (amended 2026-12-05 at implement, F7: #285 moving defaults) register the 28 `NetworkShutterSpace_{node,terminal,mixed}_*` tests (`test_pixel_probe`, tolerance 0.2, expected pixels those of `ShutterSpaceDefault_*`: object (10, 11, 10), camera (10, 9, 9); an R channel that differs from a plain Surface's is a stop-and-report). Register `NetworkProbe_<probe>_<hider>` for chain2 (`s`), chain3 (`2s`), fanout (`s` in both objects and one node instance key), twooutput (each output to its own object, float and colour) and broadcast
  (`nw_uniform(f=0.25)` into a varying `Kd`) on reyes, zbuffer and raytrace (15 tests), in the red block. Register `Network_Formats_<probe>` (5 tests: the `.rslo`, the `.slo` images identical on each hider, SC-002)
  and `Network_Formats_chain3_mixed` (the three-hider mix with distinct node names: GitHub #167) with `render_pair.cmake` `EXPECT_EQUAL`.
- [X] T056 [P] [US2] `NetworkProbe_deriv_<variant>` (reyes, zbuffer, raytrace cells, raytrace per-hit `camerahits "hits"`, the derivative vertices of a ray hit): the image of `nw_square` into `nw_surface_deriv`
  equals bit for bit the image of `nw_surface_local` (US2.5); `NetworkProbe_isolation_<hider>` (3): `nw_globals` into `Kd` equals chain2's image bit for bit (no global write and no light escapes the node, US2.8, A10);
  `NetworkProbe_displace_<hider>` (3): a displacement network `nw_s` -> `nw_displace` equals the image of `nw_displace_local` (FR-013's displacement entry point).
- [X] T057 [P] [US2] `tests/networks/test_assembly.cpp` (in-process): `Network_Assembly_Diamond` (one node read by two parameters is one layer, once: data-model.md `CShaderNetwork.layers`), `Network_Assembly_Order` (nodes in
  dependency order, depth first in statement order, deterministic), `Network_Assembly_NodeWithReferences` (a node that is itself a `CShaderGroup` joins a consumer's group with its edges copied: data-model.md
  `SEdge.source`, `SEdge.output`, `SEdge.dest`, `SEdge.parameter`, deduplicated; the run indices of `SConnection.sourceLayer`, `SConnection.destLayer` recomputed for the new network), `Network_NoReferenceIsPlainInstance`
  (a binding with no reference is not a `CShaderGroup` and takes the old path: FR-010, R16 item 3; green on arrival), `Network_Identity_OneKeyPerNode` and `Network_Identity_SharedNode` (a node read by two consumers in
  two blocks has one identity and one key: US2.2, FR-012), `Network_Conversion_ColorPointLike` (both directions accepted, the three floats copied as they are, exactly one `CODE_CONSISTENCY` warning per connection,
  US4.1a), `Network_Container_Rule` (data-model.md `SConnection.sourceUniform` and `SConnection.destUniform`: varying to varying, uniform to varying broadcast, uniform to uniform; `numFloats` 1, 3 and 16 for
  float, colour and matrix: `nw_matrix` into `nw_surface_m`), `Network_Scope_ConsumerKeepsNode` (US1.2: the surface keeps working after the node's scope ends) and `Network_Scope_RedefineAfterBind` (US1.3), plus the four cases of M6:
  `Network_Scope_PreWorldSurfaceWithReferencesKept` (FR-003: a pre-world `Surface` with references is accepted and its group is kept through `WorldBegin` and renders, as a pre-world
  `Surface` without them is kept) (corrected 2026-12-05 at implement: measured, a pre-world Surface is kept), `Network_Scope_PreWorldDisplacementAndBxdfWithReferencesKept` (a pre-world `Displacement` with references keeps its group through `WorldBegin`; the `Bxdf` half waits for Phase 5 and is
  registered in T075), `Network_Scope_SurfaceInObjectBlock` (a `Surface` inside `ObjectBegin` resolves its references against the scope at its own statement: a node defined before `ObjectBegin` is reachable, a
  `Pattern` inside it is refused) (corrected 2026-12-05 at implement: measured, the parser refuses every `Surface`, with or without references, inside an object definition, "Bad scope for RiSurface" (`checkAttribute`, RISpec 3.2 section 5.10); the test pins that refusal for a Surface with references and for a Pattern, and `Network_Scope_InstanceAndArchiveKeepGroup` covers a group bound before `ObjectBegin`) and `Network_Scope_InstanceAndArchiveKeepGroup` (a group bound inside an object definition and inside a read archive stays alive, with its nodes, until the last
  `ObjectInstance` or holder lets go, after the scope that defined the nodes has ended).
- [X] T058 [P] [US6] `tests/networks/test_lazy.cpp` with the observer seam `setNetworkRunObserver` (data-model.md helpers): `Network_Lazy_UnreadNodeNeverRuns` (US6.1), `Network_Lazy_ReadOnlyByUnreadNever` (US6.2),
  `Network_Lazy_ReadNodeRunsOncePerBatch` (US6.3, and its outputs equal an eager run's), asserting execution counts per batch and the real vertex count `numVertices` of a ray hit's tripled batch.
- [X] T059 [P] [US2] `tests/networks/test_isolation.cpp`: `Network_Isolation_EveryGlobal` (`nw_globals` writes every global of the fixed list: the terminal sees the batch as without the node, node B does not see node A's
  writes: R3; the list is read from the compiler's global list so a new global fails the test), `Network_Isolation_LightsAndGI` (the lights, `illuminance`, `ambient`, `diffuse`, `gather`, `occlusion` of a node see no light
  and touch neither `lightsExecuted` nor the light cache) and `Network_Gate_Nesting` (K-3: a node run inside a `closures` surface step does not reopen the gate; `LightingGate` saves and restores).
- [X] T060 [P] [US5] `tests/networks/test_hooks.cpp`: `Network_UsedParameters_Union` (FR-016: the union over every layer; a node reading `P`, `s` or `dPdu` makes the batch compute it, US2.7),
  `Network_StaticForShading_Time` (FR-017: a node reading `time` makes the frame non-static and is shaded at the strata like its consumer; the same scene without it is static),
  `Network_PrimvarsBindTerminal` (O-1: a primitive variable named like a node parameter and like a terminal parameter: the terminal's takes it, the node keeps its value; and a primitive variable named like a **connected** terminal parameter: the connection wins, because the connection copy runs after the primitive-variable
  dispatch, and the primitive variable is not an error), `Network_MessagesReadTerminal`
  (`surface()`, `displacement()`, `incident()`/`opposite()`, `shadername("surface")` from a displacement and an atmosphere read the terminal, `.rslo` and `.slo`: US5.4, FR-018) and `Network_SitesTakeGroup` (K-1: every
  site that reads a slot, with a group in it: `shade()` surface and displacement, `displaceOnly` with message passing, the two closure sites, the volume step and the imager, which never hold a group).
- [X] T061 [P] [US5] `Network_Random_Identity` (US5.3, FR-022): two objects sharing a node with `random()` see the same values, and an unrelated shader added **after the node** (later in the statement order) does not change them. The node's key is its statement ordinal
  (`takeInstanceKey()`, `shaderOrdinal`), so a shader added *before* the node moves its ordinal and its stream by design: the test asserts independence of the other shaders' draws, not of their number
  ahead of it (US5.3); the
  thread-count identity at 1, 2 and 4 is the sweep's (Phase 6) and `Network_ThreadIdentity_<hider>` (3) renders the chain3 probe at `-t:1` and `-t:4` byte-identical with `render_pair.cmake`.
- [X] T062 Red evidence for the phase (the red-option configure and reconfigure as in T026, through `cpujob`): build the red executables and run `-R 'NetworkProbe_|Network_Formats_|Network_Assembly_|Network_Identity_|Network_Conversion_|Network_Container_|Network_Scope_|Network_Lazy_|Network_Isolation_|Network_Gate_|Network_UsedParameters_|Network_StaticForShading_|Network_PrimvarsBindTerminal|Network_MessagesReadTerminal|Network_SitesTakeGroup|Network_Random_|Network_ThreadIdentity_'`.
  Expected red: all of them except `Network_NoReferenceIsPlainInstance` and the characterisation halves; record each. Also (amended 2026-12-05 at implement, F7: #285 moving defaults): the `NetworkShutterSpace_` prefix joins the `-R` list, red in two steps: all 28 on the starting code (the interim refusal), then after T063 to T066 and before T065's refresh loop the 16 `node` and 4 `mixed` tests fail by value (G and B at the shutter-open default) and the 8 `terminal` tests pass. (The scene-based tests are red because the interim refusal binds nothing.)

### Implementation

- [X] T063 [US2] New `src/libshader/shading/shaderNetwork.{h,cpp}` (added to `src/libshader/shading/CMakeLists.txt`): `CShaderNetwork` (data-model.md `CShaderNetwork.terminal`, `.layers`, `.edges`, `.connections`,
  `.usedParameters`: immutable after construction, shared across threads, one reference held per layer), `SEdge` and `SConnection` (`kTerminal` = -1; `SConnection.numFloats` 1, 3 or 16) and the fixed standard-global
  copy table of R3 (the globals `VARIABLE_P` to `VARIABLE_ALPHA` of `rslo.cpp`'s list with each container and float count, computed once per process; the list does not depend on `usedParameters`).
- [X] T064 [US2] `src/libshader/shading/shaderGroup.{h,cpp}`: `CShaderGroup final : public CShaderInstance` (the facade of R1: every virtual delegates to the terminal except `execute()` and `requiredParameters()`;
  `prepare()` returns the terminal's own locals; `refreshMovingDefaults()` forwards to the terminal (amended 2026-12-05 at implement, F7: #285 moving defaults); it copies `flags`, `data`, `instanceKey`, aliases `parameters`, takes no key of its own; `illuminate()` unreachable), `terminalOf()`, the assembly of `end()`
  (contracts/shader-group.md "Assembly": the transitive closure, each instance once, edges deduplicated, `connections` computed once per network), the removal of the interim refusal and of the
  "not supported before spec 034" text, and `setNetworkRunObserver` (null in production).
- [X] T065 [US2] `src/libshader/shading/shading.{h,cpp}`: `CShadingContext::runShaderNetwork(const CShaderNetwork &, float **terminalLocals)` (R2, R3: node locals from `shaderStateMemory` with `numRealVertices`, a composite
  `ss->varying` swapped around each node's `execute()`, the gate closed, the connection copies after each layer by the container rule, the observer once per layer; a node's draws keyed by its own instance:
  `ss->currentShaderInstance` is the layer while it runs; the backends set it and `currentLocals` and do not restore them, so `runShaderNetwork` saves both on entry and restores them on every exit, which
  matters on the Bxdf path where no terminal runs after the nodes: L7), and `LightingGate` moved from `closureStep.cpp`'s anonymous namespace into `shading.h`, saving and restoring the previous `lightingSuppressed`
  (nesting-safe, K-3). Also (amended 2026-12-05 at implement, F7: #285 moving defaults): right after the node locals are prepared and before the first layer runs, every layer gets `layer->refreshMovingDefaults(nodeLocals[i], numVertices, ss->shutterFraction)` (the state's own fraction, not the composite's). `src/libshader/closures/closureStep.cpp` uses that class and takes `terminalOf(surface)` at its two backend-reaching calls (`emitsClosures`, `executeClosures`), running the network into the
  terminal's locals before `executeClosures`. `shade()`'s call sites are not edited (K-7); `runShaderNetwork` is its own member.
- [X] T066 [US2] Renderer core: `RiSurfaceV`/`RiDisplacementV` bind the group `end()` returns (`bindSurface`/`bindDisplacement` through `ShaderGroupRef`), and a `Pattern` node with references is stored as a
  `CShaderGroup` in the table (R10); `libshader::groupPrepare`/`groupExecute` are unchanged (they forward to the instance); `displaceOnly` with message passing prepares the surface's group without executing it
  (contracts/shader-group.md "Sites"). Volume step, imager and lights take no group (FR-013).
- [X] T067 [US5] Hooks: `src/libshader/shading/shaderParameters.cpp` keeps `usedShaderParameters` on `requiredParameters()` (the union, FR-016) and `findShaderParameter` on the terminal only (O-1), with the comments replaced
  (spec 025's single-instance precondition is closed); `rendererShadingServices.cpp`'s `selectMessageInstance` is read for any `static_cast` on a group and changed only if one exists. `kRendererServicesVersion`
  stays 2.8.0 (R19); the `shadername()` and message-passing reads see the terminal. Also (amended 2026-12-05 at implement, F7: #285 moving defaults): read the other virtuals added to `CShaderInstance` since spec 033 for the same omission as `refreshMovingDefaults` (a no-op base body that a facade must forward).
- [X] T068 Move the Phase 4 tests out of the red block, build (`~/.claude/bin/cpujob s034-p4-b cmake --build build --config Release -j4`) and run `-L networks` (`s034-p4-t`, `-j4`): green. A format-mix or
  `.slo` probe that fails on a JIT defect (GitHub #8 and kin, K-5) is reported against the existing issue after `gh issue list --search`; the probe is not bent around it and no tolerance is added.
- [X] T069 Regression of the shading core: `~/.claude/bin/cpujob s034-p4-reg ctest --test-dir build -L 'shading_system|shading_parity|shading_contract|closures|bxdf|closuremode|link|cellshading|volume|arealight|light_globals|texture_only|state|smallscale' -j4 --output-on-failure`
  (LONG if it exceeds 10 minutes): equal to T005's set.
- [X] T070 Early byte-identity signal: **(LONG)** after the swap check, `~/.claude/bin/cpujob s034-p4-oracle python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --check start-034 --case A --scenes
  specs/034-pattern-bxdf-networks/oracle/start-scenes.txt --sample 120 --jobs 2`: zero differences (the scene list is the record's, not the directory's, so the new `network-*` scenes are not part of the claim;
  fail if the sample is empty).
- [X] T071 Linux early check (recommended): sync, remote build `-j2` (LONG), `-L 'networks|architecture'` at `-j2`; GCC 13 findings are fixed in the source (gotcha 4a).
- [X] T072 Architecture: `~/.claude/bin/cpujob s034-arch4 ctest --test-dir build -L architecture -j4 --output-on-failure`: no allowlist line added or removed; new files `shaderNetwork.{h,cpp}` classified by their directory
  (if `archcheck` wants a `domain-map.txt` line add it as a classification and say so); the `metrics-baseline.txt` result is reported and not edited (SC-008).
- [X] T073 Stage, record evidence in `validation.md` (red list, green list, the JIT findings if any), report, stop.

**Checkpoint**: a network of RSL shaders renders the hand-computed image on `.rslo`, `.slo` and mixed formats under every camera hider; unread nodes never run; scenes without references unchanged on the sampled oracle.

---

## Phase 5: US3, the Bxdf takes per-point values (closure library; FR-014, FR-015; Bxdf interface 1.1.0)

**Purpose**: the Bxdf interface steps to 1.1.0 (two `structSize`-guarded trailing members), the four built-ins provide them, `RiBxdfV` builds the network, `runBxdfStep` builds each point's tree from that point's
values, clamps per point and warns once per (Bxdf, parameter) per frame; with no consumer the nodes do not run and IR-026 renders as today.

**Independent test**: the test consumer of spec 035 reads the trees of probe objects whose parameters are closed forms, on `.rslo` and `.slo` nodes.

### Tests first

- [X] T074 [US3] Change the expectations of `tests/closures/bxdf_layout_c17.c` and `tests/closures/test_bxdf_layout.cpp` (`Bxdf_Layout_C17`, `Bxdf_Layout_*`) to the 1.1.0 layout: the offsets of `connectable` and `buildPoint`
  after `build`, the table size, `OR_BXDF_ABI_VERSION` 1.1.0 and the guard `structSize >= offsetof(OrBxdfTable, buildPoint) + sizeof(buildPoint)`. **Rests on spec.md FR-014 and contracts/bxdf-1.1.md (plan
  decision R11, with O-2 for the exclusive minimum, approved 2026-12-03).** `OrBxdfParam` and `OrBxdfPoint` offsets must be unchanged (an assertion). Not disabled, no threshold; the diff goes to the checkpoint report. **Third expectation change, same approval basis (the version step
  of FR-014):** the newer-minor case of `tests/closures/test_bxdf_registry.cpp` (`p4_newer_minor`, `OR_ABI_VERSION(1, 1, 0)`, "a newer MINOR of the supported MAJOR loads with a warning") uses
  `OR_ABI_VERSION(1, 2, 0)`, because the host is 1.1.0 from T080 and a 1.1.0 table is no longer newer; the case's assertions are otherwise unchanged and it is not disabled. Its diff goes to the report
  with the other two, and `validation.md` records all three.
- [X] T075 [P] [US3] `tests/networks/test_bxdf_trees.cpp` with the test consumer (`tests/closures/bxdf_support.h`, `bxdf_tree_support.h`): `NetworkBxdf_PerPointTrees_rslo` and `_slo` (a connected float and a connected colour
  of each built-in: the tree's weight or parameter block holds the node's closed-form value at each point, US3.1), `NetworkBxdf_FormatsHashEqual` (the trees hash-identical across `.rslo`, `.slo` and mixed, and across
  1, 2 and 4 threads: SC-006), `NetworkBxdf_NoReferenceTreesUnchanged` (US3.2: byte for byte the starting trees; green on arrival), `NetworkBxdf_ColorSamplesLiteralOnly` (O-3: a literal colour is converted by
  `ColorSamples`, a connected colour is used exactly as computed), `Network_Scope_PreWorldBxdfWithReferencesKept` (M6: a pre-world `Bxdf` with references is kept through `WorldBegin` with its network) and
  `NetworkBxdf_NodesRunOncePerBatch` (FR-015: with a consumer installed the observer counts each node once per batch, before the trees are built).
- [X] T076 [P] [US3] `tests/networks/test_bxdf_clamp.cpp`: `NetworkBxdf_ClampOncePerFrame` (a connected value outside `[minValue, maxValue]` at several points is clamped as a literal is and one `CODE_RANGE`
  warning is given per (Bxdf, parameter) per frame, key `SBxdfConnection.warnKey`), `NetworkBxdf_ClampOncePerFrame_Ior` (`ior` is `OR_BXDF_REFUSE` for a literal and clamps per point when connected: the frame is
  never refused, Q5), `NetworkBxdf_IorExclusiveMin` (O-2: data-model.md `SBxdfConnection.exclusiveMin` and `OrBxdfTable.connectable`: a value at or below 0 becomes `nextafterf(0, 1)`; `create` still refuses a literal 0).
- [X] T077 [P] [US3] `tests/networks/test_bxdf_refusals.cpp`: `NetworkBxdf_Refusals` (a 1.0.0 table with a smaller `structSize`, a table with a NULL `buildPoint`, `connectable[p] == 0`, an `OR_BXDF_INT` and an
  `OR_BXDF_STRING` parameter, the type pairs of R9: each `CODE_INCAPABLE` or `CODE_BADTOKEN` per contracts/reference-parameters.md rows 10 to 13, the statement refused, nothing bound, no key), and
  `NetworkBxdf_StatementOwnsItsValues` (the strings and numbers `RiBxdfV` keeps are copies: a later statement rewinds the RIB parser's arena, gotcha 40; data-model.md `CBxdfInstance.numbers`,
  `CBxdfInstance.strings`, `CBxdfInstance.stringPointers`, `CBxdfInstance.values`).
- [X] T078 [P] [US3] `tests/networks/test_bxdf_ir026.cpp`: `NetworkBxdf_NoConsumerIR026Identity` (US3.4, FR-015, K-4: with no consumer the scene with `reference` parameters renders the same image as without them, on reyes,
  zbuffer and raytrace and both formats, and no node runs: the observer count is 0), `NetworkBxdf_ModesNotGated` (US3.5: under `closuremode` `both` and `closures` with a consumer the nodes run and are not suppressed by the
  surface step's gate while their own light loops see no light), `Network_UsedParameters_BxdfConsumerOnly` (the network's bits are in `usedShaderParameters` only when `defaultClosureConsumer() != nullptr`: R12; with none
  the answer equals the same Bxdf without references, so the frame's static-for-shading decision is unchanged).
- [X] T079 Red evidence (the red-option configure and reconfigure as in T026, through `cpujob`): build the red executables, run `-R 'NetworkBxdf_|Network_UsedParameters_BxdfConsumerOnly|Network_Scope_PreWorldBxdf|Bxdf_Layout|Bxdf_Registry'`. Expected red: all but the characterisation halves; record each.

### Implementation

- [X] T080 [US3] `src/libshader/closures/bxdfAbi.h` (strict C17): `OR_BXDF_ABI_VERSION` 1.1.0, the trailing members `connectable` (0, 1, 2) and `buildPoint` as in contracts/bxdf-1.1.md, and the history row `| 1.1.0 | Spec 034. ... |`
  (the header's table is the single source of the numbers). `Bxdf_Layout_C17` compiles it as C.
- [X] T081 [US3] `src/libshader/closures/builtinBxdfs.cpp`: the four built-ins set `structSize = sizeof(OrBxdfTable)`, `connectable` 1 for every float and colour parameter and 2 for `dielectric`'s `ior`
  (`OrBxdfTable.connectable`), and a `buildPoint` that assembles the same private data from `values` and calls the same lobe functions as `build`, so equal values give bit-identical trees.
- [X] T082 [US3] `src/libshader/closures/bxdfInstance.h`: `CBxdfInstance` gains `network` (null without references), `connections` (data-model.md `SBxdfConnection.param`, `.sourceLayer`, `.sourceEntry`,
  `.sourceUniform`, `.numFloats`, `.exclusiveMin`, `.warnKey`) and the owned value copies (`numbers`, `strings`, `stringPointers`, `values`), filled only when the statement has references.
- [X] T083 [US3] `buildBxdfNetwork(table, attributes, refs, connections)` (in `shaderGroup.{h,cpp}` or `shaderNetwork.cpp`): checks rows 6 to 13 against the table (a `OR_BXDF_COLOR` parameter counts as `color`, `OR_BXDF_FLOAT` as
  `float`; `connectable == 0` refuses), assembles the network with `T = nullptr` as in contracts/shader-group.md, and returns `nullptr` with the diagnostic on refusal. `CRendererContext::RiBxdfV` (steps 2a, 3a, 5 of
  contracts/bxdf-1.1.md) calls it, copies the statement's typed values out of the arena, and the interim refusal of T049 is deleted; the statement still never calls `takeInstanceKey()`.
- [X] T084 [US3] `src/libshader/closures/closureStep.cpp` `runBxdfStep`: `runShaderNetwork(*network, nullptr)` before the build loop, per real point the merged value list, the clamp per channel to `[minValue, maxValue]` for
  `CLAMP` and `REFUSE` parameters alike, `exclusiveMin` to `nextafterf(minValue, +inf)`, the `CODE_RANGE` warning through `ClosureFrame::firstInFrame(warnKey)`, `table->buildPoint`; a Bxdf with no connection
  calls `build` exactly as today. `planSurfaceStep` is unchanged (no consumer: IR-026's plan, the network never runs). `src/libshader/shading/shaderParameters.cpp`: the Bxdf network's `usedParameters` are ORed in only
  when `CShadingContext::defaultClosureConsumer() != nullptr`, next to the existing `PARAMETER_CS | PARAMETER_OS` term.
- [X] T085 The two documents `Closure_DocPaths` reads change with the header, in this phase and not in Phase 7, or the check is red at this checkpoint: `DEVNOTES_DETAILS/CLOSURES.md` states "Bxdf interface version 1.1.0"
  (one line; its other prose waits for Phase 7) and `docs/site/content/manual/reference/closures.md` (the version row), so that `Closure_DocPaths` compares equal with `OR_BXDF_ABI_VERSION`.
- [X] T086 Move the Phase 5 tests out of the red block, build, run `-L 'networks|bxdf|closures|closuremode'` at `-j4`: green, `Closure_DocPaths` and `Bxdf_Layout_*` included.
- [X] T087 Regression and early identity: `-L 'shading_system|shading_parity|state|link|architecture|smallscale'`, the key tests by name, and **(LONG)** the sampled oracle again (T070's command, `--sample 120`).
- [X] T088 Architecture: `~/.claude/bin/cpujob s034-arch5 ctest --test-dir build -L architecture -j4 --output-on-failure` (closures stay inside Shading; nothing new).
- [X] T089 Stage, record evidence (including the `Bxdf_Layout_*` diff and its approval), report, stop.

**Checkpoint**: a Bxdf's parameters come from patterns; per-point trees match the closed forms on both formats; no consumer means IR-026 exactly as before; Bxdf interface 1.1.0.

---

## Phase 6: US5, parity, determinism sweep, byte identity and Linux (FR-021 to FR-023; SC-001, SC-003, SC-007)

**Purpose**: network scenes join the parity set and the determinism sweep; the byte-identity proof of SC-001 on macOS and Linux; the timing note of SC-007.

**Independent test**: the oracle reports zero differences against the starting tree; the everyday set and the 948-entry sweep equal the baselines with 33 new green entries.

- [X] T090 [US5] `tests/visual/network-scenes.cmake` (amended 2026-12-05 at implement: the six parity tests read the 8-bit `network-parity-*` scenes written by `gen_scenes.py`; the float probe scenes cannot be read by `test_hider_parity`, validation.md section 16), included from `tests/visual/CMakeLists.txt` after the last existing `include(...)` (the layout of `light-globals-scenes.cmake`): `add_parity_test` for
  `network-chain3`, `network-twooutput` and `network-deriv`, each as reyes against raytrace and zbuffer against raytrace (six tests, `Parity_network-<scene>` and `Parity_network-<scene>-zbuffer`; the macro
  compares two scenes), at the default `VISUAL_THRESHOLD` and `VISUAL_ENV` with `tests/networks/shaders` in front of the shader path; `ShadingRate` finer than the pattern (spec 054). No threshold is passed.
- [X] T091 [US5] The 33 sweep entries in `tests/visual/determinism-scenes.cmake` between `# BEGIN spec 034` and `# END spec 034` after spec 059's block: 30 `add_determinism_sweep(network-{chain2,chain3,fanout,twooutput,displace}-
  {reyes,zbuffer,raytrace}{,-slo} ...)` and 3 `network-mixed-{reyes,zbuffer,raytrace}`, each `FLOAT`, and an environment block that puts `tests/networks/shaders`'s build directory in front of
  `OPENRENDER_TEST_SHADERPATH` for those tests only (as the area-light and light-globals blocks do at their filter lines); no other entry is touched. The count is not the number of `add_determinism_sweep(` lines of the file (855 on the starting tree: foreach loops expand the rest, so the file does not show 915); it is
  the number of `DeterminismSweep_*` tests `ctest -N` lists, 915 + 33 = 948 (T006 records the 915, T092 the 948).
- [X] T092 Build and register-check: `~/.claude/bin/cpujob s034-p6-b cmake --build build --config Release -j4`, then `ctest --test-dir build -N -R 'Parity_network-|DeterminismSweep_network-'` (through `cpujob`): 6 parity tests
  and 33 sweep tests (the default `determinism` label carries none of the 33 unless the file says so: record which).
- [X] T093 **(LONG)** New entries first, after the swap check: `~/.claude/bin/cpujob s034-p6-par ctest --test-dir build -R 'Parity_network-' -j4 --output-on-failure`, then `~/.claude/bin/cpujob s034-p6-sweepnew ctest
  --test-dir build -R 'DeterminismSweep_network-' -j2 --output-on-failure`: all green at the existing thresholds. A parity failure is a finding for the maintainer; no threshold is widened.
- [X] T094 **(LONG)** Byte oracle on the finished tree: `~/.claude/bin/cpujob s034-oracle-chk python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --check start-034 --case A --scenes
  specs/034-pattern-bxdf-networks/oracle/start-scenes.txt --jobs 2 --resume build/oracle-chk.ckpt > build/oracle-chk.log 2>&1`: zero differences over every file of every scene of the record (SC-001, FR-021);
  the number of scenes checked equals the record's (an empty check fails). Mutation check recorded once in `validation.md`: flip one byte of a copy of one rendered file and confirm the tool reports it.
- [X] T095 **(LONG)** Shader and key identity plus the everyday set: `~/.claude/bin/cpujob s034-p6-137 ctest --test-dir build -R 'ShaderCompilerImmutability|Shaders_BytesUnchanged|Compiler_Bytes137|Compiler_Detection|
  Compiler_MetadataEqualsReader|ShaderMetadata_Shipped|Sloinfo_Output137|LightKey_|Bxdf_NoKey|Network_NoReferenceIsPlainInstance' -j4 --output-on-failure`, then `~/.claude/bin/cpujob s034-p6-full ctest --test-dir
  build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/p6-everyday.log 2>&1`: the failing set equals T005's, nothing re-captured.
- [X] T096 **(LONG)** The full sweep: `~/.claude/bin/cpujob s034-p6-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure > build/p6-sweep.log 2>&1` (split by name slices if exit 124): 948
  entries, the failing set equals T006's, the 33 new green. Record the count.
- [X] T097 Timing (SC-007): write `specs/034-pattern-bxdf-networks/perf.md` comparing the `Visual_*` wall times of `build/p6-everyday.log` with `build/start-tree/visual-times.txt` (one run each, through `cpujob`), the
  `Network_Lazy_*` observer counts (zero runs for an unread node) and the sweep's added time for the 33 entries (measured, not estimated: K-8). A test more than 10 percent slower than its baseline is re-run alone before
  it is called a regression; a real one is a finding.
- [X] T098 Audit (SC-008, FR-021): `git diff 13f58c75 -- tests src/libshader/tests` and `git status --short` read for a widened threshold, a `DISABLED` property, a removed or relabelled test, an edited reference or an edited
  `tests/architecture/{allowlist,metrics-baseline}.txt`; the only changed expectations are `ShadingSystem_GroupOneLayer` (FR-010, O-6), `Bxdf_Layout_*` (FR-014) and the newer-minor case of `Bxdf_Registry_*` (1.1.0 becomes 1.2.0, T074). Record the result.
- [X] T099 [US5] Linux validation (GCC 13 `-Werror`, remote `cpujob -j2`, one chain at a time): sync with `tools/sync_linux.sh`, build (`s034-lx-build`, LONG, any new GCC warning fixed in the source and never
  suppressed: array-bounds, sign-compare, `-Wnull-dereference` near `llvmEmitter.cpp` are the known kinds), `-L networks`, `-L 'bxdf|closures'`, `-L architecture`, the 33 new sweep entries and `Parity_network-`.
- [X] T100 **(LONG)** Linux everyday run and sweep, remote, `-j2`: `-LE 'determinism-sweep|gi_determinism_long'` then `-L '^determinism-sweep$'`; the failing sets equal T010's (GitHub #45 `TextureTile_RenderByteIdentical` known),
  948 entries.
- [X] T101 **(LONG)** Linux byte oracle: `oracle.py --check start-034 ...` as T094 with the Linux record of T011 (`--scenes` the Linux scene list), `--jobs 2`, resumable; zero differences. On Linux `Shaders_BytesUnchanged` and
  `ShaderCompilerImmutability` stay green with no `shaders.sha256` line moved (no shipped shader and no compiler byte changed).
- [X] T102 `~/.claude/bin/cpujob s034-arch6 ctest --test-dir build -L architecture -j4 --output-on-failure` on macOS (and Linux in T099): passes with no allowlist line added or removed. Stage, record every result
  in `validation.md` (macOS and Linux, failing sets, counts), report, stop.

**Checkpoint**: parity and determinism hold for network scenes; every image, file, key and shader byte of the starting tree's corpus is identical on macOS and Linux; no reference re-captured.

---

## Phase 7: Documentation and registry (FR-005 in part, FR-025; SC-005, SC-008)

**Purpose**: the documents, the registry move, and the closing validation. Documentation is written after the code so that every statement in it is checked.

- [X] T103 `tests/networks/check_doc_paths.cmake` and `Network_DocPaths` (a `cmake -P` script over the maintained pages, no git, no build tree; the kind of `Closure_DocPaths` and `AreaLight_DocPaths`): it fails unless
  `DEVNOTES_DETAILS/RIB_GUIDE.md` names `Pattern` and the connection string, `DEVNOTES_DETAILS/BINDINGS_GUIDE.md` names `Pattern`, `docs/site/content/manual/reference/patterns.md` exists and names `Pattern` and `reference`,
  `docs/site/content/manual/_index.md` links `reference/patterns`, and every backticked repository path in the new documentation exists. Red first.
- [X] T104 [P] `DEVNOTES_DETAILS/RIB_GUIDE.md`: the `Pattern` statement, the mandatory handle, the `"reference <type> <name>" ["handle:output"]` connection string, the scope rule (a reference resolves at its own statement),
  the accepted types and the `color`/point-like conversion, the refusals; and `DEVNOTES_DETAILS/BINDINGS_GUIDE.md`: the Python and Lua helpers. Rewrite from the spec; no Pixar text is copied.
- [X] T105 [P] `docs/site/content/manual/reference/patterns.md` (new) and its link in `docs/site/content/manual/_index.md`; the 1.1.0 section of `docs/site/content/manual/reference/closures.md` beyond T085's row.
  Pixar is not named on the site except as the source of the RIS spellings the spec already cites.
- [X] T106 [P] `DEVNOTES_DETAILS/CLOSURES.md`: connected Bxdf parameters, the 1.1.0 table members, the clamp and the per-frame warning, `ColorSamples` for literals only, the IR-026 no-consumer rule; `DEVNOTES.md`: the status
  table row for spec 034 and the open items (cross-layer `getmessage`/`setmessage`, split by Clarifications Q3, which needs a later spec of its own: the row says so and names no spec number; the RSL 2.0 pattern type;
  `reference bxdf` and struct connections).
- [X] T107 Registry and old notes: `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` DB-018 is **narrowed**, with "spec 034" and the date of the task (the shader-group part done; `getmessage`/`setmessage` across layers stays open and keeps
  its remaining text, with "(spec 034)" in that text (`DOMAIN_BOUNDARIES.md` DB-018, "Still open: group-layer messages and `setmessage` (spec 034)" and the line below it) reworded to "a later spec": the
  messages are no longer 034's); DB-018 has no allowlist line, so none is deleted. No entry becomes Resolved in this spec. Close the "Spec 034 must revisit" notes with a one-line "closed by spec 034" in
  `specs/025-graphics-state-handles/contracts/shader-parameter-hooks.md`, `specs/025-graphics-state-handles/contracts/attribute-scope.md` and `specs/033-shading-system-backends/contracts/shader-group.md`, and in the
  comments of `src/libshader/shading/shaderGroup.h` and `src/ri/state/patternTable.h` if T047 and T064 left any.
- [X] T108 **PAUSE (needs the maintainer's authorization at implement time): CLAUDE.md edits.** (authorized by the maintainer for round-4 implement, relayed by the coordinator at the start of Phase 7; applied 2026-12-05 to this worktree's CLAUDE.md only) The agent writes the proposed text as a diff of `CLAUDE.md` of this worktree into
  `specs/034-pattern-bxdf-networks/tools/proposed/CLAUDE.md.diff` and asks; it does not apply it until the maintainer says so in this session, and it never edits the main checkout's copy. One task, all in
  this worktree's `CLAUDE.md`: **gotcha 24** (the pattern table note: Graphics State holds nodes as `ShaderGroupRef`, `patternNodeOf()` is the checked cast; spec 025's `forEach`-contract notes closed);
  **gotcha 40** (the builder has bodies: `connect()` stages, a second `shader()`/`node()` is `CODE_BUG`, `node()` for `Pattern`, checks before any key, `terminalOf()`); **gotcha 41** (a group of one layer is its
  instance still true with no reference; with references it is a `CShaderGroup` facade over the terminal, `connect()` and a second layer accepted through `connect()` only); **a new gotcha 52** (networks:
  `CONTAINER_REFERENCE` reached only through `parseReference()`; the reference resolves at its own statement; the checks and the colour/point-like pair; a node's private copy of the globals and the closed,
  nesting-safe `LightingGate`; `runShaderNetwork` per batch; primitive variables bind to the terminal only (O-1); the Bxdf 1.1.0 members, the per-point clamp, `nextafterf(0, 1)` (O-2), `ColorSamples` for literals
  only (O-3), `connectable`; no consumer means no node runs; the test shaders' directory (O-4); a parameter given twice refused (O-5); GitHub #167 for mixed-format scenes; a connection beats a primitive
  variable of the same name; `runShaderNetwork` restores `currentShaderInstance` and `currentLocals`; `reference` is a keyword only in `parseReference()` mode; and the inherited key sharing of a pre-world node with
  the world's default surface when there is no `FrameBegin`, with a pointer to the issue T113 drafts). Also in that diff: the Testing block gains
  `ctest --test-dir build -L networks` and the `-L '^determinism-sweep$'` entry count moves 915 to 948; the Closure model section and gotcha 49 name Bxdf interface 1.1.0; the Active Technologies and Recent Changes entries
  for 034; and the `Repository layout` line for `src/libshader/shading/` names `shaderNetwork.{h,cpp}`. **Once authorized:** apply the diff to this worktree's `CLAUDE.md` only, and write the 3 to 5 line announcement of the edit in `validation.md` (gotchas 24, 40, 41 edited, gotcha 52 added, the sweep count and Testing line, the 034 entries) for the coordinator to relay to the other sessions (specs 058 and 060 rebase their `CLAUDE.md` text over it).
- [X] T109 [P] `NEWS.md` "Unreleased": one entry for spec 034 (the `Pattern` statement and `reference` parameters; the Bxdf interface 1.1.0; nothing changes for scenes without them). Not in the plan's file list; earlier specs
  (043, 059) kept it, so it is included: drop it if the maintainer does not want it. No closing keyword next to an issue number.
- [X] T110 `~/.claude/bin/cpujob s034-doc ctest --test-dir build -R 'Network_DocPaths|Closure_DocPaths|PluginAbi_DocPaths|AreaLight_DocPaths|Compiler_DocPaths|Cell_DocPaths' -j4 --output-on-failure`: green.
- [X] T111 Quickstart validation: follow `quickstart.md` sections 1 to 5 once (the build, the `networks`, `bxdf|closures` and `architecture` labels, the chain3 render by hand through `~/.claude/bin/cpujob s034-render build/src/orender/orender
  examples/rib/tests/network-chain3-raytrace.rib` with the render environment of Conventions: red channel `2s`, the `-slo` and `mixed` images identical, then the six refusals one by one each printing one diagnostic, the
  ribOut round trip and the sweep and parity commands). Record in `validation.md` any line of the quickstart that needed correcting and correct the file.
- [X] T112 Closing audit: grep every file this spec touched (`git diff --name-only 13f58c75`, plus untracked) for a closing keyword next to an issue number (`fix|fixes|close|closes|resolve|resolves ... #NN`, any case)
  and for a merge hash or a post-merge step; none may remain. Confirm `kRendererServicesVersion` 2.8.0, the closure ABI 1.0.0, `.rslo` 2.0, `.slo` 2.1 and the 137 shaders' bytes unchanged, Bxdf interface 1.1.0, and write the SC-001 to
  SC-008 table in `validation.md` with the task or result that closes each, and the findings list (JIT defects found, issues to file after `gh issue list --search`: the maintainer files them). The list also says that issue #40 asks for `getmessage`/`setmessage` across layers
  ("may trail") and for DB-018 to be resolved, and that this spec only narrows DB-018 (Clarifications Q3): whether #40 closes at the merge, or stays open for the later messages spec, is the maintainer's
  call when the merge message is written; no task closes it or files a replacement.
- [X] T113 Draft the issue for the inherited key sharing of T044 (`Network_Keys_PreWorldSharesOrdinal`), in `specs/034-pattern-bxdf-networks/tools/proposed/issue-preworld-instance-key.md` (a draft for the
  maintainer to file: an agent never files it). First `gh issue list --search "shaderOrdinal"` and `--search "instance key"` and name any existing issue it duplicates or relates to (the rule: search before
  filing). Content: the symptom (with no `FrameBegin`, `RiWorldBegin` resets `shaderOrdinal` to 0, so a pre-world shader instance (a `Pattern` node, a `Displacement`) and the world's default surface (the first user shader's key is ordinal 2), the two take the same
  instance key and therefore correlated `random()` and noise streams), the measured evidence from T044's test (the two keys), why 034 does not change it (FR-021: every key of every scene would move), and the
  options (number pre-world instances in a separate ordinal range, or stop resetting at `WorldBegin`, each with its byte-identity cost and a re-capture of the references that would move). No closing keyword
  and no merge hash in the draft. Report its path in the final report.
- [X] T114 Final `~/.claude/bin/cpujob s034-arch7 ctest --test-dir build -L architecture -j4 --output-on-failure`; stage everything of the spec with `git add` (never commit); report with the numbers of
  `validation.md`, and stop. Remind the maintainer to commit and to write the merge message (the line that closes this spec's own issue is the maintainer's; the file edits carry none).

**Checkpoint**: documented, registry narrowed, validated on macOS and Linux; waiting for the maintainer.

---

## Dependencies and execution order

- **Phase 1** before everything: T003 to T007 (macOS baseline) and T008 to T011 (Linux baseline) precede the first source edit of Phase 2 (T028). T017 writes the generator but runs nothing; the scenes are generated in T054, after both oracle records.
- **Phase 2** (Infra and Scene Interface) blocks Phases 3 to 7: `Pattern` and `reference` must parse before any scope, split or group work.
- **Phase 3** (scope, split, refusals) before Phase 4: the group assembly replaces T048's interim refusal.
- **Phase 4** (groups, hooks, lazy) before Phase 5: the Bxdf network runs through `runShaderNetwork`.
- **Phase 5** (Bxdf) before Phase 6; Phase 6 (identity, parity, sweep, Linux) before Phase 7; T108 (CLAUDE.md) waits for the maintainer's authorization and nothing else in Phase 7 depends on it.
- Story order for review: US1 (Phases 2, 3), US4 (Phase 3), US2 and US6 (Phase 4), US3 (Phase 5), US5 (Phases 4 and 6). US2 is the MVP that changes an image: a `Surface` network.
- Inside a phase: tests first and red evidence, then implementation, then the build, the phase's labels, the regression set, `-L architecture`, staging and the checkpoint stop.

### Parallel opportunities (one `cpujob` at a time machine-wide; [P] is about files, not CPU)

- Phase 1: T013, T014, T015 (shader files), T002.
- Phase 2: T020 to T025 (six test files), T034 beside T031 to T033.
- Phase 3: T040 to T044 (five test files).
- Phase 4: T055 to T061 (test files); T063 before T064 to T066.
- Phase 5: T075 to T078 (four test files).
- Phase 7: T104 to T107, T109.

## Implementation strategy

1. Phase 1 to 2: baselines on both platforms, then the grammar; the tree is byte-identical for every scene without `Pattern` or `reference`.
2. Phase 3: scope and refusals (no shading yet); a valid reference is refused, never dropped.
3. Phase 4: the MVP, a `Surface` or `Displacement` network that renders the hand-computed image on both formats and every camera hider; review it before the Bxdf work.
4. Phase 5: the Bxdf; Phase 6: identity and Linux; Phase 7: documents and the authorized CLAUDE.md edit.
5. Every phase stops at its checkpoint; the maintainer commits before the next starts.

---

## Phase 8: Convergence

**Purpose**: the two gaps the converge stage found after Phase 7 (2026-12-06). Everything else in spec.md, plan.md and this file was checked against the code and is built. The maintainer's known items (the issue draft T113 and whether #40 closes at the merge) are not tasks. No task here depends on the merge. Both tasks ask the coordinator before the first build or test job, run through `~/.claude/bin/cpujob`, and stop at the end for the maintainer to commit.

- [X] T115 [US1] Add the render half of SC-005 ("a RIB with `Pattern`, `Bxdf` and `reference` parameters written by ribOut and read again yields the same statements and **the same render**"), which `Pattern_RibOutRoundTrip` does not check (it compares statements only; `tests/networks/test_pattern_ribout.cpp` renders nothing) per SC-005, US1/AC7 (partial). In `tests/networks/`: a `Pattern_RibOutRender` test in which the in-process program reads `examples/rib/tests/network-chain3-reyes.rib` (a `Pattern` chain into a `Surface` with a `reference` parameter), writes it back through `CRibOut` into the test's own working directory (a `Display` name that cannot collide with the original's image, and the same shader path), and a `render_pair.cmake` `EXPECT_EQUAL` over the original scene and the written one (both through `$<TARGET_FILE:orender>`, one hider is enough, and its `-slo` twin if the written scene can name it with no new generator). Characterisation: green on arrival; show it red once by a scratch flip inside the test (for example, drop the `reference` declaration from the written text) and record the failing assertion in `validation.md`; no production file changes, no threshold, no reference. Register it with the label `networks` (and `scene_interface` as its neighbours carry). Record the macOS result; a Linux `-L networks` run is wanted once more after it (remote `cpujob -j2`, as T099), because the earlier 340 does not contain it. *(Done 2026-12-06: the test is `Pattern_RibOutRender`, one scene (`network-chain3-reyes`); no `-slo` twin at first, because `CRibOut` did not write `Option "shaderformat"` (a written `-slo` scene would render as `.rslo`); `validation.md` section 18. Amended at the master sync of `94ef20f9` (GitHub #298 fixed on master and merged in): `Pattern_RibOutRender-slo` added, the same scene with `Option "shaderformat" "default" ["slo"]`, which asserts the written text keeps that line and that its render equals the original's; `validation.md` section 20.)*
- [X] T116 Remove the comments that still describe a phase of this spec's own implementation, as they are false on the finished tree, per Constitution I (clean code) and plan: Project Structure (unrequested; comment-only, no behaviour change): `src/libshader/shading/shaderGroup.h` (the `shader()` comment, "then the interim refusal": the refusal was deleted at T064 and T083), `src/libshader/shading/shaderRefs.h` (`patternNodeOf()` comment, "with them (Phase 4) it is a group"), `src/ri/parse/riInterface.cpp` (the `RiPatternV` comment, "The renderer core ignores it too until Phase 3 gives it a scope": the core overrides it) and the header comment of `tests/networks/CMakeLists.txt` (lines 4 to 8, "Nothing is registered yet: Phase 1 is the skeleton and the test shaders only", and the empty `if(OPENRENDER_034_RED_TESTS)` block with its comment, which stay as the option's anchor and say so). One rebuild through `cpujob` (`-j4`), then `-L 'networks|architecture'`: green, equal to Phase 7's result; no file other than those four changes; format only a file T002 recorded clean. Stage, report, stop.

**Checkpoint**: SC-005 has a render check; no source comment names an implementation phase.
