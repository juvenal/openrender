---

description: "Task list for spec 059, L, Cl and Ol in light blocks"
---

# Tasks: L, Cl and Ol in Light Blocks

**Input**: Design documents from `specs/059-light-globals-in-blocks/` (spec.md, plan.md, research.md, data-model.md, quickstart.md,
contracts/compiler-light-constructs.md, contracts/runtime-light-globals.md, contracts/ir-pass-light-constructs.md)

**Prerequisites**: plan.md and spec.md (done); the Clarifications Q1 to Q7 and the plan-stage rulings are settled and are not reopened here.
**Base** (revised after the analyze stage, 2026-11-26): the branch tip is the merge `eab9a00b` of master `1e4c5b47` (first parent `3aa27a0d`), which holds spec 035 (`4cf35960`) and the #234 fix
(`febea94a`); the branch is master plus the spec 059 artifacts. That tree is "the starting tree" of every comparison below. No task of this file merges anything.

**Tests**: requested by the spec (SC-001 to SC-014) and by constitution Principle III. Every behaviour change has its test written first and seen
red on the starting code (the two exceptions the plan states: the UniformLifting refactor, guarded by unchanged bytes, and the FR-006 inventory,
which is a run and not a test).

**Organization**: the six phases of plan.md are kept as the phase boundaries, because the maintainer pauses at every phase. Inside a phase tasks
carry the user story they serve: US1 per-light `Ol`; US2 construct and scope checks; US3 volume `illuminance`; US4 clean atmosphere; US5 category
with cone; US6 emitter and IR passes. Phase 1 and Phase 6 have no story label.

**Anchors**: the files and lines below were grep-checked on 2026-11-26 in the worktree at HEAD `eab9a00b` (the merged tree); the compiler, the IR passes, `shaderOpcodes.h` and
`photon.cpp` are byte-identical to the plan stage's tree (`git diff 3aa27a0d eab9a00b` is empty for them), so only `shading.cpp` (about +35 lines between `iterateLights` and
`enterLight`), `shading.h` (about +4 at `CShadedLight`) and the one in-place edit at `execute.cpp:423` moved. The oshader path (`build/src/oshader/oshader`), the shading-contract target
(`test_shading_contract_area_light`) and the way `test_oshader_cli_args.cpp` shells out to `oshader` were checked as well. Text taken from research.md without a fresh look: the "~" line numbers
inside `jitIlluminateEnd`, `jitSolarEnd` and `enterLight`. Line numbers shift as the phase's own edits land, so find an anchor by its text and name, not by number, after the first edit in a file.
T001 re-checks the base and T087 re-checks the anchors.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run in parallel with the other [P] tasks of the same group (different files, no dependency, no build between them).
- Build, test and render tasks name `~/.claude/bin/cpujob <label> <command>`; `-j4` at most, the determinism sweep and the Linux jobs `-j2`.
  A job expected to run longer than about 10 minutes is marked **(long)**: run it in the background with output redirected to the named log and
  wait for the completion notice. Never run a test binary directly; never `-j8` or a bare `-j`.
- Paths are relative to the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/059-light-globals-in-blocks`.
- Constitution III's "tests written, approved, then seen to fail" is read as the project's phase-pause convention: each phase records its red evidence at its red-first task and the maintainer reviews it at the phase-end pause; no task pauses for approval between the red evidence and the implementation (accepted at the analyze stage).
- Agents never commit, merge or push: a phase ends with `git add` of its files and a stop. The maintainer commits.
- Clang-format: only on a file recorded as clang-format clean in T004, with the repo's `.clang-format`.
- No closing keyword is written next to an issue number in any file this spec touches. The issues this spec leaves alone are named only:
  GitHub #237, #271, #273, #274, #275.

## Overlap notes (research, "Overlap with the specs in flight", revised)

- **Spec 043** (compiler library rename), worktree `openrender-worktrees/043-compiler-library`, **not in the base**: splits `CScriptContext::generateCode()` into
  `prepareCode()`/`writeCode()` (the dead check is the first statement of `prepareCode()`), turns every emitter `fprintf(stderr, ...)` into
  `emitterMessage(...)`, and renames the compiler library target (`libshader_compiler` to `libRSLCompile`). T002 looks in this tree: if those shapes are present, delete the check in
  `prepareCode()`, use `emitterMessage()` for the new `illuminance` message and name the new test targets with the current library name; if not (the expected case), use this tree's shapes
  (the old names resolve as aliases for one release). The documents' prose is the second merger's to rebase (gotcha 48's extension is 059's alone).
- **Spec 035** (closure tree) **has landed in the base**. Its gate is in the code T062 edits: `iterateLights` opens with `if (lightingGateClosed()) return;`, `callAmbient` and
  `prepareAmbient` test `!inShadow && !lightingGateClosed()`, and `runAmbientLights` (`execute.cpp:423`) tests `inShadow == FALSE && !lightingGateClosed()`. T062 puts its call inside the existing per-light
  loops and leaves 035's gates as they are; `shading.h` carries 035's blocks (`lightingSuppressed` at `:225`, `lightingGateClosed()` at `:494`), and the private static `clearLightGlobals` goes beside the other private statics, not
  inside them. Under `closuremode` `closures` the gate closes the light loops of the surface step: what a volume `illuminance` does there is not specified by this spec and is measured and reported at T076 (F13).
- **Insertion points other specs also edit** (each insertion is a separate block or line and touches no other line, so a later merge of any of them sees an adjacent hunk, not a conflicting one):
  `tests/visual/determinism-scenes.cmake` (the blocks of specs 056, 040, 057 and 035 each sit between BEGIN/END markers; T077 adds 059's after `# END spec 035`, line 981);
  `tests/visual/CMakeLists.txt` (the `include(...)` list ends with `dlo-uv-scenes.cmake` at line 4491; T059's include goes after it);
  `src/libshader/tests/CMakeLists.txt` (T018 and T033 append after the `LibShader_IlluminationOperands` block); `CLAUDE.md` (T100: the sweep count at line 403, gotchas 46 and 48 and the 057 bullet), `DEVNOTES.md` (T102) and `NEWS.md` (T104).
- Nothing is edited in another worktree.

---

## Phase 1: Baseline and inventory (setup, no story)

**Purpose**: keep the starting tree's outputs before the first rebuild, record its failing sets, and write the three scripts every later phase uses.

**Pause**: the maintainer reviews the baseline; no production file has changed.

- [X] T001 Confirm the base. HEAD descends from the merge `eab9a00b` (`git merge-base --is-ancestor eab9a00b HEAD`; the merge's first parent `3aa27a0d`, second parent master's tip `1e4c5b47`, which holds spec 035 and the #234 fix), and
  `git diff --stat 1e4c5b47 HEAD -- . ':(exclude)specs/059-light-globals-in-blocks' ':(exclude).specify/feature.json'` is empty (the branch is master plus the 059 artifacts): a non-empty diff is reported
  before going on. Record `git rev-parse master`: if master has moved past `1e4c5b47`, say so in validation.md and carry on (this branch's tree, base `eab9a00b`, is the starting tree of every comparison;
  master's later commits are not this spec's concern and no task merges them). Record the result in `specs/059-light-globals-in-blocks/validation.md` (T003).
- [X] T002 Re-check the overlap notes in this tree (not in another worktree): that 035's gate is present (`lightingGateClosed` in `src/libshader/shading/execute.cpp` and `shading.cpp`), and whether 043 is
  (`emitterMessage` in `src/libshader/compiler/llvmEmitter.cpp`, `prepareCode` in `src/libshader/compiler/rslo.cpp`; `git log --oneline master..043-compiler-library` for the state of its branch). Record what is
  there; the state-dependent choices in T022, T039 and T062 follow it. Edit nothing in the other worktrees.
- [X] T003 Create `specs/059-light-globals-in-blocks/validation.md` with empty sections: base and overlap state; clang-format table; starting failing
  sets (macOS everyday run, sweep, Linux); red evidence per phase; inventory numbers; moved-shader justifications (one subsection per shader); sweep
  entry counts; FR-021 and SC-009 evidence; macOS and Linux results; findings reported to the maintainer.
- [X] T004 [P] Record in validation.md the clang-format status of every file on the edit list, by running `clang-format --dry-run -Werror` on the
  HEAD version of each: `src/libshader/compiler/{rslo.y (not formatted by clang-format; note only), rslo.h, rslo.cpp, expression.h, expression.cpp,
  llvmEmitter.cpp, CMakeLists.txt (n/a), passes/passConstFold.cpp, passes/passCSE.cpp, passes/passUniformLifting.cpp, passes/passUniformLifting.h}`,
  `src/libshader/shading/{shading.h, shading.cpp, execute.cpp, shaderOpcodes.h, rslOps.h}`, `src/ri/hiders/photon.cpp`,
  `src/libshader/tests/{test_illumination_emitter.cpp}`, `tests/shading_contract/case_area_light.cpp`, `tests/shading_parity/test_ol_wiring.cpp`.
  A file listed as not clean is edited by hand in its own style and never reformatted.
- [X] T005 Build the merged tree: `build/` may predate the merge (spec 035's closure library, the #234 fix's objects and changed CMake files are new to it) and may be absent. **(long)** In the background with the output
  in `build/start-tree-build.log`: `~/.claude/bin/cpujob s059-build0 cmake --build build --config Release -j4`. This first rebuild of the merged tree is the starting tree's build (no spec 059 production file has changed
  yet) and the artifacts of T006 to T012 are taken from it; it must finish with no error, and a failure is reported before going on. If `build/` is missing, configure per CLAUDE.md (the shared vcpkg environment) and report before building.
- [X] T006 Keep the starting tree's artifacts (quickstart step 0), before any source file is edited, with plain `cp` and `nm` (light commands):
  `mkdir -p build/start-tree && cp build/shaders/*.slo build/shaders/*.rslo build/start-tree/`; copy the starting `oshader` to
  `build/start-tree/oshader` (it is the red-first compiler of T019 and T075 and the old-`.slo` compiler of T080); write the sorted list of exported
  `op_*` and `rsl_*` symbols of `libRSLRuntime` to `build/start-tree/op_symbols.txt`; write the values of `kRendererServicesVersion` (grep
  `src/libshader/include` and `src/libshader/shading`), `RSLO_FORMAT_*` (`src/common/rsloFormat.h`) and `SLO_FORMAT_MINOR*` (`src/common/sloFormat.h`) into
  validation.md. `build/start-tree/` is gitignored with `build/`.
- [X] T007 [P] Write `specs/059-light-globals-in-blocks/tools/inventory.sh` (the FR-006 and FR-023 inventory). `inventory.sh [--oshader <path>] --out <dir>`
  compiles every `.sl` under `shaders/`, `tests/`, `src/` and `examples/` (337 files on the merged tree: 137 under `shaders/`, 200 under `tests/`, none under `src/` or `examples/` today; 324 at the plan stage) to `.rslo` and (JIT build) with `--jit` to `.slo`, with
  `-I shaders/includes` and, for `tests/plugins/shadeop/probe*.sl`, their DSO path as `tests/plugins/shadeop/CMakeLists.txt` gives it; it writes
  `<dir>/<relpath>/<name>.{rslo,slo}` and `<dir>/index.tsv` (path, exit status per format, first stderr line, sha256 per output). It skips `src/libshader/tests/fixtures/light_globals/` (the T014 to T017 fixtures: several are refused on purpose and
  `LibShader_LightGlobalsScope` owns their expectations); record the exclusion in validation.md.
  `inventory.sh --compare <dirA> <dirB>` compares by name: it prints every name of A whose sha256 differs in B and every name that compiled in A and does not in B, and exits non-zero
  on any of them; a name only in B (the `tests/visual/shaders/lg_*.sl` probes of Phase 4) is listed as `new`, must compile, and is not a difference. Per gotcha 43 an unreadable input must fail: exit non-zero if fewer than 300 shaders compiled or either index is empty. Light
  edits (this script only): no cpujob for the script's own creation, but every run of it goes through cpujob (about 650 compiles).
- [X] T008 [P] Write `specs/059-light-globals-in-blocks/tools/compare_outputs.sh`: `compare_outputs.sh --make <manifest> <dir>...` writes a sha256
  manifest of every image and data file under the given directories (`.tif`, `.exr`, `.png`, `.rgbe`, `.hdr`, `.pm`, `.gpm`, cache and bake files, and
  whatever else the everyday run writes: take the extension list from the baseline run's directory listing in T011), and `compare_outputs.sh <manifest>
  <dir>...` prints files added, missing and different and exits non-zero on any. Fails on an empty manifest. Mutation check (recorded in validation.md):
  copy one file, flip one byte, confirm it is reported; delete one, confirm it is reported.
- [X] T009 Run the starting-tree inventory: `~/.claude/bin/cpujob s059-inv0 specs/059-light-globals-in-blocks/tools/inventory.sh --oshader build/start-tree/oshader
  --out build/start-tree/inventory`. Expected, measured on the merged tree with the starting `oshader` at task revision: 332 of 337 compile; the five `tests/plugins/shadeop/probe*.sl` do not without their DSO path (or do
  with it). (Research R13's 319 of 324 is the plan-stage count; the nine `tests/closures/shaders/cl_*.sl` of spec 035 and the four `tests/visual/shaders/dlo_uv_*.sl` of the #234 fix are the 13 more.) Record the numbers; a different count is reported before going on.
- [X] T010 **(long)** Everyday-run baseline on the starting tree, in the background:
  `~/.claude/bin/cpujob s059-baseline ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/start-tree/baseline-everyday.log 2>&1`.
  Record the failing set (not "all green") in validation.md; the spec's runs are compared with it. This run includes `-L architecture`: record its result
  too.
- [X] T011 After T010, copy the images and data files the run wrote (the output directories under `build/tests/`) to `build/start-tree/outputs/` and write
  their manifest with T008: `compare_outputs.sh --make build/start-tree/outputs.sha256 build/start-tree/outputs`. Record the directory list and the
  extension list in validation.md.
- [X] T012 **(long)** Determinism-sweep baseline on the starting tree (added to quickstart step 0 because SC-005 compares the sweep "entry by entry"
  against the starting tree and the quickstart records no sweep baseline): `~/.claude/bin/cpujob s059-sweep0 ctest --test-dir build -L '^determinism-sweep$' -j2
  --output-on-failure > build/start-tree/baseline-sweep.log 2>&1` in the background. Record the entry count (785 expected: the `add_determinism_sweep(` calls of `tests/visual/determinism-scenes.cmake`, the figure CLAUDE.md states) and the failing set.
- [X] T013 Stage `specs/059-light-globals-in-blocks/validation.md` and `specs/059-light-globals-in-blocks/tools/` with `git add` (never commit), report the
  baseline and the three numbers (inventory, everyday failing set, sweep failing set), and stop. Remind the maintainer to commit.

**Checkpoint**: baseline recorded; `build/start-tree/` holds the starting compiler, shaders, outputs and symbol list.

---

## Phase 2: Compiler checks (US2, the compile half of US3; FR-001 to FR-006, FR-023; SC-002, SC-006, SC-012)

**Purpose**: replace the dead construct check with a check on the AST node at code generation, make `L`, `Cl`, `Ol` visible in volume shaders and checked
inside inlined functions, and turn the builtins' dead shader-type masks into a real check. Front end only: no compiled byte may change.

**Independent test**: `LibShader_LightGlobalsScope` (five refusals with one error each, the uncalled header function with equal bytes, the volume
`illuminance` compiling to `.rslo` and `.slo`, the builtin-mask fixtures) and the inventory with zero refusals and zero changed bytes.

### Tests first (red on the starting code)

- [X] T014 [P] [US2] Fixtures for the construct check in `src/libshader/tests/fixtures/light_globals/` (new directory): refusals
  `refuse_surface_illuminate.sl`, `refuse_surface_solar.sl`, `refuse_displacement_illuminance.sl`, `refuse_light_illuminance.sl`,
  `refuse_volume_illuminate.sl` (SC-002's five), `refuse_imager_illuminance.sl` (US2.2 names imager); accepted controls `surface_illuminance.sl`,
  `light_illuminate.sl`, `light_solar.sl`, and the volume `illuminance(P) { Ci += Cl * length(L); }` as `volume_illuminance_{interior,exterior,atmosphere}.sl`
  (US3.1). Each refusal carries its keyword on a known line, listed in the driver's table (T018). The directory is skipped by the inventory (T007).
- [X] T015 [P] [US2] Fixtures for the code-generation timing (FR-003, US2.4): `unused_illuminate.slh` (a function containing `illuminate`, never called),
  `surface_with_unused_header.sl` (includes it) and `surface_control.sl` (the same body without the include): compiled `.rslo` bytes equal; and
  `displacement_calls_illuminance_twice.sl` (a function containing `illuminance` called twice from a displacement): exactly one error (R1's
  `contextReported`).
- [X] T016 [P] [US2] Fixtures for global scope (FR-004, FR-005; US2.5 to 2.7): a header function reading `L` directly and one reading it through
  `extern`, each called from a displacement (refused, `Variable "L" is not valid in this shader type`, at the read's own file and line) and from a surface
  (compiles); the same functions never called from a displacement (compiles); a surface reading `L`, `Cl` and `Ol` outside any block (compiles, stderr
  empty); one surface per shipped header that uses the globals: `shaders/includes/loc_illum_cel_diffuse.slh`, `loc_illum_glossy.slh`,
  `loc_illum_oren_nayar.slh`, `loc_illum_ward_anisotropic.slh` and `standard.slh` (compile).
- [X] T017 [P] [US2] Fixtures for the builtin masks (FR-023; US2.8 to 2.10; research R13's list): `displacement_calls_diffuse.sl` (one error at the call's
  line, `Function "diffuse" is valid only in surface and volume shaders, not in a displacement shader`); `unused_diffuse.slh` + a displacement including
  it and a control (compiles, bytes equal); `bake3d`, `texture3d` and one message builtin (`attribute`) called from a displacement (compile: mask 0);
  one fixture per corrected mask: `Du` in a light compiles, `specularbrdf` in a light compiles, `diffuse` in a volume compiles, `lightsource` in a
  displacement is refused, `ambient()` in a light is refused; and `Du` in a displacement compiles (unchanged mask, a positive control).
- [X] T018 [US2] Write `src/libshader/tests/test_light_globals_scope.cpp` and register `LibShader_LightGlobalsScope` in `src/libshader/tests/CMakeLists.txt`
  (after the `LibShader_IlluminationOperands` block, line ~274; labels `libshader;compiler;unit`, TIMEOUT 120). Follow `test_oshader_cli_args.cpp`'s way of
  running `oshader` (the executable path comes from `$<TARGET_FILE:oshader>`), so the test sees the text and the exit status a user sees, for `.rslo` and,
  under `OPENRENDER_HAVE_LLVM`, `--jit`. The table lists fixture, expected status, expected number of `Error` lines and text, expected `file(line)`. Order:
  the accepted fixtures first (a driver that refuses everything fails them), then the refusals, then the byte-equality pairs. The two header-with-`extern`
  fixtures need `-I` for `src/libshader/tests/fixtures/light_globals`.
- [X] T019 [US2] Red first. `~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t2-red ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure`. Expected red on the starting compiler: the five
  construct refusals (they compile today), the displacement reading `L` through a function (never checked), the three volume fixtures (`Cl` is refused in a
  volume today, which the starting `build/start-tree/oshader` also shows), the builtin-mask refusals; expected green: every positive control, the uncalled
  functions, the outside-block reads, the `loc_illum_*.slh` users. Record each failing assertion in validation.md as the red evidence.
- [X] T020 [US2] Runtime check for the deferred part of Q5: do `Du`, `Dv` and `Deriv` have a defined value in an imager, a transformation and a generic
  shader? Write one probe shader per type under `specs/059-light-globals-in-blocks/tools/probes/` that returns `Du(x)` of a varying value in its output
  colour, compile it with the starting `oshader` (the mask is not enforced yet) and, where `src/ri` can execute that shader type at all (grep
  `SLC_TRANSFORMATION`, `SLC_GENERIC` and the imager call in `src/ri` and `src/libshader/shading` for a caller), render it through
  `~/.claude/bin/cpujob s059-du-probe ...`. A type that cannot be executed, or whose derivative reads 0 for a varying input, stays excluded (the
  default). Record the decision per type in validation.md before T026 sets the masks.

### Implementation

- [X] T021 [US2] Grammar (`src/libshader/compiler/rslo.y`): add start rules for `illuminate` and `solar` in the style of `rsloIlluminanceStartStatement`
  (`rslo.y:1880`, used at `1889` and `1903`) that record the keyword's file and line on the construct; delete the nine
  `rslo->requiredShaderContext |= ...` lines (`rslo.y:1885, 1925, 1940, 1953, 1968, 1982, 1995, 2007, 2020`: delete them first, line numbers shift after
  the new rules). `%expect 1` at `rslo.y:62` makes the build fail on a new conflict: that is the conflict check.
- [X] T022 [US2] Remove the dead check: `CScriptContext::requiredShaderContext` (member and comment at `rslo.h:403-406`, seed at `rslo.cpp:796`, the test at
  `rslo.cpp:1512-1514`; under 043 it is the first statement of `prepareCode()`); keep `if (compileError != 0) return;` right after. Add
  `CScriptContext::errorAt(file, line, fmt, ...)` (set the location, call `error()`, restore it: it works with master's `error()` and with 043's diagnostic
  records alike); declaration in `rslo.h`, definition in `rslo.cpp` beside `error()`. Nothing else may read `requiredShaderContext`: grep before building.
- [X] T023 [US2] Construct nodes (`src/libshader/compiler/expression.h:406,421`, `expression.cpp:2384,2448,2507,2539`): `CIlluminationLoop` carries the mask
  `SLC_SURFACE | SLC_VOLUME`, `CIlluminateSolar` carries `SLC_LIGHT` and the construct name from its begin opcode (`illuminate` or `solar`); both carry the
  keyword's file and line (T021) and a `contextReported` flag. In `getCode()`, only while `rslo->collectingVariables` (`rslo.h:376-379`), a node whose
  mask excludes `rslo->shaderType` reports once through `errorAt` with the messages of data-model section 3. Comment, once, that `illuminance` in a volume
  shader is an extension beyond RISpec 3.2 section 12.3 (FR-001).
- [X] T024 [US2] Globals (FR-004, research R2): `rslo.cpp:1150, 1158, 1159` add `SLC_VOLUME` to `L`, `Cl`, `Ol`; in `CScriptContext::getVariable()`
  (`rslo.cpp:1262-1294`), when a scope-restricted global resolves while `shaderType == 0`, record (global name, file, line) on the nearest named function,
  walking `parent` past the `constantBlockName` and `constantLoopName` pseudo-functions; `class CFunction` (`rslo.h:231`) gets the record list and a
  `checked` flag. Reads in the shader body are still checked at parse time, unchanged.
- [X] T025 [US2] Inlining checks (`expression.cpp`, `CFuncallExpression::getCode`, `1071-1130`): in the collection traversal, once per function, report each
  recorded read whose mask excludes `shaderType` with the read's own location, and each `extern` mapping that resolves to a global (`SLC_GLOBAL`) whose mask
  excludes it; the message is the existing `Variable "<name>" is not valid in this shader type`. A function never inlined is never checked; nested calls are
  covered by the recursion.
- [X] T026 [US2] Masks (FR-023, research R13, ruling Q5): `rslo.cpp:842-856` `Du`, `Dv`, `Deriv` (all 15 overloads) add `SLC_LIGHT` (and imager,
  transformation or generic only if T020 said a derivative is defined there); `992-998` `ambient`, `clearlighting`, `diffuse` (two overloads), `specular`,
  `phong` become `SLC_SURFACE | SLC_VOLUME`, `specularbrdf` becomes 0 (it is registered with the three-argument form today: pass the mask explicitly and read the
  default of that overload in `addBuiltInFunction`, `rslo.cpp:~460`); `1032-1038` the seven `lightsource` overloads become `SLC_SURFACE | SLC_VOLUME`.
  Nothing else is touched. Do not regenerate `builtinTables.cpp`: it holds no masks (confirm with `LibShader_CompilerTableDrift` in T028).
- [X] T027 [US2] Builtin check (`expression.cpp`, `CBuiltinExpression` constructor `1188` and `getCode` `1330`): record the call's file and line at construction
  (the location of the call while it is parsed); in `getCode()`, collection traversal only, when `prototype->compatibleShaders != 0` and the mask excludes
  `rslo->shaderType`, report once per node through `errorAt`: `Function "<name>" is valid only in <types> shaders, not in a <type> shader`. 0 means no
  restriction (`bake3d`, `texture3d`, DSO operands, the message-passing builtins). Share one helper that renders a mask as "surface and volume" with T023.
- [X] T028 [US2] Build and go green: `~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t2-green ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure` and
  `~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure` (this includes `LibShader_CompilerTableDrift`,
  `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`, which must be green with no reference touched: this phase is front end only).
- [X] T029 [US2] Mutation runs of the new test (each reverted after it, recorded in validation.md): (a) give `CIlluminationLoop` the all-types mask again: the
  construct refusals go red; (b) run the `CBuiltinExpression` check at parse time instead of in `getCode()`: the uncalled-header fixture goes red; (c) skip the
  `extern` mapping check: the `extern` fixture goes red. A mutation that stays green means the test cannot fail: fix the test. Each run: `~/.claude/bin/cpujob s059-t2-mut-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t2-mut ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure`; revert and rebuild before the next.
- [X] T030 [US2] FR-006 and FR-023 inventory with the new checks: `~/.claude/bin/cpujob s059-inv1 specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-phase2`,
  then `inventory.sh --compare build/start-tree/inventory build/inv-phase2`. Expected (SC-006, SC-012): the 332 shaders of T009 compile, zero new refusals, zero changed bytes (the fixtures directory is skipped).
  Any refusal or any changed byte stops the work and is reported to the maintainer with the shader, the message and the line; nothing is relaxed to get
  green. Mutation run of the script itself: add the `refuse_surface_illuminate.sl` fixture to a scratch input list and see `--compare` report the new refusal.
- [X] T031 [US2] Phase 2 architecture check: `~/.claude/bin/cpujob s059-arch2 ctest --test-dir build -L architecture --output-on-failure` (the compiler gains no
  include: `Compiler_IncludeBoundary`).
- [X] T032 [US2] Stage this phase's files with `git add`, report (red evidence, mutation results, inventory numbers, the T020 decision) and stop. Remind the
  maintainer to commit.

**Checkpoint**: US2 and the compile half of US3 work; bytes unchanged.

---

## Phase 3: Emitter and IR passes (US6; FR-014 to FR-016, FR-020, FR-022, FR-024, FR-025, FR-026; SC-007, SC-011, SC-013, SC-014, SC-015)

**Purpose**: the JIT emitter stops skipping an `illuminance` it cannot resolve; ConstFold, LICM and CSE respect light loops, `gather` and the values a builtin
writes through an operand, through one shared list; ConstFold's `else` stops adding to the nesting depth (FR-025, ruling Q6). `brushedmetal` and `cel` move, and so may further shipped
shaders (the byte bound is measured, not assumed); each moved shader is justified one by one and its image stays byte-identical.

**Independent test**: `LibShader_LightLoopPasses` and `LibShader_IlluminationOperands` on hand-built modules; the inventory comparison attributes every moved
shader to a rule.

### Tests first (red on the starting code)

- [X] T033 [US6] Create `src/libshader/tests/test_light_loop_passes.cpp` and register `LibShader_LightLoopPasses` (labels `libshader;compiler;unit`, TIMEOUT 60)
  in `src/libshader/tests/CMakeLists.txt`; it builds `IRModule`s by hand the way `test_gate_hardening.cpp` and `test_illumination_emitter.cpp` do and runs the
  public entry of each pass (`passes/passConstFold.h`, `passes/passCSE.h`, LICM being part of `CCSEPass`, `passCSE.cpp:283-295`). ConstFold seeds its table only from `vufloat result <literal>` (measured at task revision: `moveff x 1` is never a known value), so every known value in these modules is written
  `vufloat x 1`. Scaffold and positive
  controls first, so the test cannot pass by disabling the passes: a constant outside any construct still folds, a pure expression repeated in one block is
  still merged, a loop-invariant pure expression with no operand writer in the loop is still hoisted.
- [X] T034 [US6] ConstFold cases in the same file (FR-015, FR-022, FR-024; US6.1, 6.5, 6.6): (a) `x = 1; illuminance(P) { y = x * 2; x = 5; } z = x + 1;` keeps `y = x * 2`
  and `z = x + 1` as run-time operations, and the same with `illuminate` and with `solar` blocks; (b) a variable the construct does not assign still folds inside
  it; (c) `float d = 0; lightsource("x", d); if (d < 1)` keeps the comparison and `1 - d` keeps its subtraction, repeated for one more message builtin
  (`attribute`), for a `gatherHeader` value operand and for an `occlusion` value operand; (d) a value known before `gather` and reassigned in its body is not folded
  inside; a value assigned in the body or in the `gatherElse` part is not folded after `gatherEnd`; (e) a write through an operand inside a construct counts as assigned
  inside it.
- [X] T035 [US6] LICM and CSE cases in the same file (FR-016; US6.2): a pure reader of a `lightsource()` destination declared outside the loop stays in the loop; CSE
  does not reuse an expression of that destination across the call; the same for a `gatherHeader` value operand.
- [X] T036 [US6] ConstFold `else` cases in the same file (FR-025, SC-014, ruling Q6; the `else` is a boundary inside the same nesting level, it does not add to the depth). The template is the compiled `#!Code` of the measured
  probes (research R9, "Measured at task revision"), with `vufloat x 1` as the known value and `addff w x <literal>` as the use. (f) **the case that is red on the starting code**: `if (c) { y = 2; } else { z = 3; }`, then `vufloat x 1`,
  then `if (d) { v = 4; }`, then `w = x + 1`: `w` folds (nothing inside either construct writes `x`). The old rule leaves the depth at 1 after the first `endif`, so `x`, assigned after it, is control-flow assigned and is
  flushed at the later `if`: measured, `addff w x temporary_0` stays; the same with a nested `if`/`else`/`endif` inside the first `if` branch (measured red as well). **Green controls, never to be presented as red**: the same
  sequence with no `else` (the depth is balanced; measured folded); `x` assigned *before* the first construct and read after it (measured folded: this was T036 (f)'s shape before the revision, and it is the acceptance case of
  FR-025's "assigned before" half); `x` assigned after the construct with no later boundary (measured folded); and the `gather`/`gatherElse`/`gatherEnd` variant (`x` known before, written nowhere inside: folds after
  `gatherEnd`) and the light-construct variant (a light construct followed by an `if`/`else`) of (f), which cannot be red because neither construct is a boundary on the starting code, so `x` folds there already; they guard the
  corrected rule and are shown by the mutation runs of T050 (h). (g) the "still never folds" half: `x = 1; if (c) { x = 2; } else { z = 3; } w = x + 1;` and the same with the write in the `else` branch
  (`if (c) { z = 3; } else { x = 2; }`) keep `w = x + 1`; `x = 1; if (c) { x = 5; } else { y = x + 1; }` does not fold `y` with either value of `x` (the flush at `else`). The (g) cases are **green on the starting code**
  (the old rule is strictly more conservative), so they cannot be red first: their red evidence is the mutation run of T050 (g). Say so in validation.md; do not invent a red.
- [X] T037 [P] [US6] Extend `src/libshader/tests/test_illumination_emitter.cpp` (existing `LibShader_IlluminationOperands`, no new registration): positive controls
  for the 3-, 4-, 5- and 6-operand `illuminance` forms (the four forms of `CIlluminationLoop::getCode`, `expression.cpp:2448-2500`); then an `illuminance` whose `P` operand
  does not resolve, one with 2 operands and one with 7: `emitLLVMBitcode()` returns false, writes no `.slo`, and the message names `illuminance` (US6.3, SC-007).
- [X] T038 [US6] Red first: `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R 'LibShader_LightLoopPasses|LibShader_IlluminationOperands' --output-on-failure`. Expected red: T034 (a), (c), (d), (e),
  T035, the red (f) cases of T036 (the plain one and the nested one: the starting `else` rule does not fold `w` after the later boundary), and the three malformed-`illuminance` cases of T037 (the emitter skips them today); expected green: every positive control, T034 (b),
  the green controls of T036 (f) (no `else`, assigned before, no later boundary, the `gather` and light-construct variants) and the (g) cases (guards, not reds). Record in validation.md.

- [X] T038a [US6] (ruling Q7, FR-026, SC-015; added after the T038 red run found that `licmFn` hoists nothing: research R14) Restore the removed scaffold control of T033 as a red case, "a loop-invariant pure instruction is hoisted out of an `illuminance`", and add to
  `test_light_loop_passes.cpp` one positive and one negative case per soundness condition of R14, on hand-built modules whose locals are declared in the module's variable table (a result unknown to the table is never hoisted):
  (i) a reader of `Cl`, of `L`, of `Ol`, of a `lightsource()` destination, of a `gatherHeader` value operand inside the loop, and `diffuse(N)` with its dependent `Cl * x`, all stay; an invariant chain (`a = p * q; b = a * r`) hoists whole; `Cl` read inside a `for` that contains an `illuminance` stays;
  (ii) a result defined twice, read before its definition, read by itself (`acc = acc + p`), referenced after the loop or before it, and a global (`Oi`) stay;
  (iii) a texture call, a message builtin, `random` and `setxcomp`, and a pure opcode with a call-site ordinal stay;
  (iv) hoisting out of `illuminate`, `solar`, `for`/`while` (`forbegin`), nested loops (invariant for both leaves both, invariant for the inner only leaves the inner), a candidate in a `gather` body stays (not a hoist-from kind) and a candidate nested in an `if` of the body stays;
  (v) the nested-`if` case above is the mask case (R14 point v). Red first: `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`; the positives are red (LICM hoists nothing), the negatives are green by construction on the starting pass and are shown able to fail by T042c. Record in validation.md.

### Implementation, each step measured against the starting tree

- [X] T039 [US6] Emitter (research R8, `src/libshader/compiler/llvmEmitter.cpp:1519-1522`): replace the `continue` of the malformed `illuminance` with the hard error
  `illuminate` and `solar` use (`return false`, a message naming `illuminance` and the operand that did not resolve, in the form of the category message at
  `1494-1499`: through `emitterMessage()` if T002 found 043 landed, else `fprintf(stderr, ...)`); accept only operand counts 3 to 6 and fail any other count before
  an operand is read. Only `illuminance`: the general silent skip of other builtins is GitHub #237 and stays as it is.
- [X] T040 [US6] New `src/libshader/compiler/passes/irOutputs.h` and `irOutputs.cpp` (add to `src/libshader/compiler/CMakeLists.txt` next to `passes/passUniformLifting.cpp`,
  line ~43): `irOperandOutputs(const IRInstr &)` returns the tokens an instruction writes through an operand, by exactly the rule of
  `CUniformLiftingPass::collectGatherOutputs` (`passUniformLifting.cpp:66-113`): the message builtins (`surface`, `displacement`, `atmosphere`, `incident`, `opposite`,
  `attribute`, `option`, `rendererinfo`, `textureinfo`, `lightsource`) write their last operand when they have more than one; `gatherHeader` writes operands 6, 8, ...;
  `occlusion` and `indirectdiffuse` write operands 4, 6, .... Keep the comment's reasons (GitHub #55, #115, #209) next to the list.
- [X] T041 [US6] Move `CUniformLiftingPass::collectGatherOutputs` (`passUniformLifting.cpp:66-113`, declaration `passUniformLifting.h:66`) onto `irOperandOutputs()`. The only
  task without a failing test first (guarded by unchanged bytes). `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-inv2 specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-t041` and `--compare build/start-tree/inventory build/inv-t041`: zero changed bytes.
- [X] T042 [US6] LICM and CSE (research R10): `passCSE.cpp:283-295` `loopDefs` also takes `irOperandOutputs(instr)` of every instruction of the loop body (check the later
  `loopDefs.erase(copy.result)` near `passCSE.cpp:367` stays consistent); `passCSE.cpp:185-195` call `invalidateVar` for each operand-written output as well as for
  `instr.result`. (The LICM half is superseded by T042a, which rewrites `licmFn` under ruling Q7; keep the CSE half here.)
- [X] T042a [US6] (ruling Q7, FR-026, research R14; the maintainer's scope decision of 2026-11-27: light constructs and `for`/`while`, 44 shaders expected to move, 24 of them shipped) Fix `licmFn` (`passCSE.cpp`, `passCSE.h`), after T040 and T041 (it uses `irOperandOutputs()`): the loops are `illuminance`, `illuminate`, `solar` and `forbegin` (`isLoopBegin`, `loopEndOpcode`); for the loop at flat range (f, g) compute once the set `loopDefs` of every `result` in the range, every `irOperandOutputs(instr)`, `L`/`Cl`/`Ol`
  (by `isLoopBoundVar`) when the loop or an instruction inside it is a light construct, and the outputs of every `gatherHeader` inside; then a candidate at nesting depth 0 of the range (track `if`/`else`/`endif`, `forbegin`, the light constructs and `gather`..`gatherEnd`) is hoisted only if: its opcode is in `isPure` minus
  `setxcomp`/`setycomp`/`setzcomp` and its `callSite` is -1; no operand token (not a literal, quoted string or label) is in `loopDefs` (its own result included, which also bars `acc = acc + p`); its result is in the module's variable table and is not a global, parameter, output or array; it is the only instruction of the range whose `result` equals it; no earlier instruction of the range
  reads it and none writes it through an operand; and no instruction outside the range (begin and end included) nor the Init function mentions it. Insert before the loop-begin instruction as today, keep the restart after each hoist (inner loops are reached when the outer yields nothing), and drop the `loopDefs.erase(copy.result)` of the old code (the set is recomputed after the restart). `gather` is never
  a hoist-from kind (R14). Add the conditions to the pass's header comment with the mask argument of R14 point (v).
- [X] T042b [US6] Build and go green for LICM: `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then `~/.claude/bin/cpujob s059-t3-green ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`: the cases of T038a are green (the positives were red); T034 stays red until T044 to T048. Then the inventory (`~/.claude/bin/cpujob s059-inv-licm specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-t042`)
  compared with `build/start-tree/inventory`: list every shader that moves (the byte bound of R14 is measured here) with its `.rslo` text diff; `Shaders_BytesUnchanged` names the same set. Nothing is re-captured here (T051, T053); a moved shader whose diff is anything but a pure instruction moved out of a loop stops the work.
- [X] T042c [US6] Mutation runs of the LICM cases (each reverted and recorded, each run `~/.claude/bin/cpujob s059-t3-mut-build cmake --build build --config Release -j4` then `~/.claude/bin/cpujob s059-t3-mut ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`): (i) drop `L`/`Cl`/`Ol` from the defs: the `Cl` and `L` readers go red; drop `irOperandOutputs` from the defs: the `lightsource`, `gatherHeader` and `occlusion` readers go red;
  (ii) allow a result defined twice, then a read before the definition, then the self-read, then a result referenced outside, then a global: each matching negative goes red; (iii) hoist any opcode: the texture, message, `random`, `setxcomp` and call-site cases go red; (iv) drop the depth rule: the nested-`if` and the inner-loop-body cases go red; hoist out of `gather`: the `gather` case goes red.
  A mutation that stays green means the negative cannot fail: fix the test.
- [X] T042d [US6] Add the LICM hoist to the list of causes of T051 and to the moved-shader justification: every shader T042b lists gets a subsection (`.rslo` diff, the instruction that left the loop, why its result is loop-private) and an identical image check in T052; references in T053.
- [X] T043 Build (`~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`), then `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure` (T035 green, T034 still red), then the inventory
  as in T041 into `build/inv-t043` (`~/.claude/bin/cpujob s059-inv3 ...`): expected zero changed bytes **beyond the set T042b listed for the LICM hoist (ruling Q7)** (research M5: no mis-hoisted reader in the plan-stage scan of 301 compiled `.rslo`, the inventory here re-scans all 332; CSE: only a repeated pure expression of an
  operand-written destination can move). Any moved shader is listed with its cause before T051.
- [X] T044 [US6] ConstFold `else` depth (FR-025, ruling Q6; `src/libshader/compiler/passes/passConstFold.cpp`): in the pre-scan (`303-309`) `if` and `forbegin` add 1 to the depth, `endif` and `forend` subtract 1, and `else` no
  longer adds anything (it is a boundary inside the same nesting level); in the sweep (`323-327`) `else` still flushes `cfAssignedVars` and still `continue`s. The pre-scan's set of variables assigned at depth > 0 then
  covers the `if` branch and the `else` branch alike (both sit at depth >= 1), and a variable written in neither is no longer treated as control-flow assigned after the `endif`. Keep `forbegin`/`forend`
  untouched.
- [X] T045 Build (`~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`) and run `~/.claude/bin/cpujob s059-t3-green ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure` (T036 (f) and (g) green), then the inventory
  (`~/.claude/bin/cpujob s059-inv4 ...`) into `build/inv-t045` against `build/start-tree/inventory`. Shipped and test bytes can move further here: any shader whose code
  holds an `else` (research M5 gives no bound for this rule; it is **measured here and by `Shaders_BytesUnchanged`**, not assumed). List every moved shader with its `.rslo` text diff for T051; the moved shaders
  keep their images byte-identical (T052), because only constant folding changed.
- [X] T046 [US6] ConstFold boundaries (research R9, `passes/passConstFold.cpp:283-326`), under the corrected rule of T044: in the pre-scan (`303-309`) and in the sweep's flush (`323-327`) add
  `illuminance`, `illuminate`, `solar` and `gather` to the depth-increasing set and `endilluminance`, `endilluminate`, `endsolar` and `gatherEnd` to the
  depth-decreasing set and the flush list; `gatherElse` follows the corrected `else` rule: it flushes and does not change the depth (it closes the hit branch and opens the miss branch inside the same
  nesting level); `gatherHeader` is not a boundary. `gather` and `gatherEnd` must stay balanced. Record the final rule in validation.md.
- [X] T047 Build and run (`~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, `~/.claude/bin/cpujob s059-t3-green ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`: T034 (a), (b), (d) green), then the inventory
  (`~/.claude/bin/cpujob s059-inv5 ...`) into `build/inv-t047` and compare it with `build/inv-t045`: the shaders that move because of the light constructs and `gather` should lie inside research M5's bounds (the 27 shipped shaders whose
  code holds a light construct, and the test shaders that do; the ten shaders that hold `gather`: five shipped, five test, the fifth test one being spec 035's `tests/closures/shaders/cl_gate_probe.sl`); anything outside
  stops the work and is reported. List each with its `.rslo` text diff against `build/start-tree/inventory` for T051.
- [X] T048 [US6] ConstFold operand outputs (FR-022): in the pre-scan count each `irOperandOutputs(instr)` as assigned when the instruction is at depth > 0; in the sweep erase each
  of them from `constMap` at the writing instruction. The erase must come before the `if (!instr.hasResult()) continue;` at `passConstFold.cpp:327-328`, or an instruction without a result
  leaves its outputs known. `irOperandOutputs()` also lists values that are only read (`"maxdist"`-style operands, which `UniformLifting` includes on purpose): erasing them is
  conservative; measure that no shader other than the two of research M4 moves because of it, and report if one does.
- [X] T049 Build and run the whole `LibShader_LightLoopPasses` and `LibShader_IlluminationOperands` green (every case, including T034 (c) and (e); `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t3-green ctest --test-dir build -R 'LibShader_LightLoopPasses|LibShader_IlluminationOperands' --output-on-failure`), then the inventory (`~/.claude/bin/cpujob s059-inv6 ...`) into
  `build/inv-t049`. Expected moved set: `brushedmetal` and `cel` (`.rslo` and `.slo`) plus the sets of T045 and T047, nothing else for this rule (research M4: of 36 constant-initialized destinations in the plan-stage inventory only theirs lost a read;
  the 13 shaders the merge added hold two operand-written destinations, `intensity` in `cl_gate_probe.sl` (filled by `moveff`, never read after the call) and `v` in `cl_msg_disp.sl` (read only by `moveff`, which ConstFold does not fold),
  so no third moved shader is expected for this rule; verified here).
- [X] T050 Mutation runs (each reverted, recorded; each run is `~/.claude/bin/cpujob s059-t3-mut-build cmake --build build --config Release -j4` then `~/.claude/bin/cpujob s059-t3-mut ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`, and a rebuild after the revert):
  (a) remove the light constructs from the ConstFold boundary set: T034 (a) red; (b) remove the operand erase: T034 (c) red;
  (c) remove `gather` from the boundary set: T034 (d) red; (f) put the old `else` +1 back: the red T036 (f) cases go red again; (g) make `else` not flush `cfAssignedVars`, or drop the `else`-branch
  assignments from the pre-scan set: the T036 (g) cases go red (this is the red evidence of the "still never folds" half); (h) make `gatherElse` add 1 to the depth (the old `else` bug applied to `gather`): the T036 `gather` variant goes red; make
  `endilluminance` not subtract: the T036 light-construct variant goes red (the guards of T036 shown able to fail); (d) the LICM mutations are T042c; (e) remove the CSE invalidation of operand outputs: T035 CSE case red.
- [X] T051 [US6] Before any reference is touched (FR-020): write in validation.md, for every shader that moved in T045, T047 and T049, one subsection with the `.rslo` text diff old to new,
  the pass rule that caused it (the `else` depth of T044, the light constructs and `gather` of T046, the operand outputs of T048, or the LICM hoist of T042a), and for `brushedmetal` and `cel` the folds that are no longer made (`nonspec < 1`, `nondiff < 1`, `1 - nonspec`, research M4) and the proof that
  the images do not change (the four `teapot-brushedmetal-*` scenes light it with lights that declare no `__nonspecular`, no scene uses `cel`). Every moved shader needs its justification and its identical image (T052). A moved shader outside the bounds
  of research M4 and M5 for the rules that have a bound (not the `else` rule or the LICM hoist, which are measured) stops the work: report, do not re-capture. Also check what else reads the compiled shaders of `build/shaders`: `Sloinfo_Output137`
  (`tests/shaders/test_sloinfo_output137.sh`, which never replaces a reference), `SloinfoGoldenOutput`, `ShaderMetadata_Shipped` (`tests/shading_system/CMakeLists.txt:112`, against
  `tests/shaders/references/sloinfo137`) and the used-parameters tables: if sloinfo's output for `brushedmetal` or `cel` moves (it lists parameters and metadata, so none is expected),
  it is a finding outside SC-011's re-capture list: report it to the maintainer and re-capture nothing.
- [X] T052 [US6] Runtime guards: `~/.claude/bin/cpujob s059-sc ctest --test-dir build -L shading_contract -j4 --output-on-failure`, then `-L shading_parity` and `-R brushedmetal`, each in its own `~/.claude/bin/cpujob` run with `-j4`. A
  contract check that reads a refused destination (`cm_mm_real_msg_*`, `cm_nullobject*`, `cv_incident_probe`) and fails is a runtime finding to report to the maintainer, never a
  reason to re-capture (research M4 measured their reads as not folded today, so none is expected). Compare the four `teapot-brushedmetal-*` output images, and the output of every scene or test that names a shader that moved in T045, T047 or T049 (find them with `grep -rl <shader>` over `examples/`
  and `tests/` and the scene text of the `.cmake` files, then run those tests), byte for byte with `build/start-tree/outputs` (`compare_outputs.sh`): identical. A moved shader whose image differs is a finding: report it.
- [X] T053 [US6] Re-capture the macOS references of every moved shader justified in T051 (at least `brushedmetal` and `cel`), with that reason, and nothing else: copy each freshly compiled `build/shaders/<name>.rslo`
  over `tests/shaders/references/<name>.rslo` (only where that file exists); update the lines of `src/libshader/tests/reference/macos/shaders.sha256` for the moved shaders' `.rslo` and `.slo` with
  `~/.claude/bin/cpujob s059-recapture cmake -DMODE=capture -DRECAPTURE=ON -DSHADER_DIR=build/shaders -DPROBE_DIR=build/tests/plugins/shadeop/shaders
  -DOSHADER=build/src/oshader/oshader -DWITH_SLO=ON -DREFERENCE_ROOT=src/libshader/tests/reference -DPLATFORM=macos -DWORK=build/shaders_bytes_recapture -P src/libshader/tests/check_shaders_bytes.cmake`
  (the option set of `Shaders_BytesUnchanged` in `src/libshader/tests/CMakeLists.txt:488-497`). `git diff --stat` must show exactly the moved shaders' reference files and lines, and no other.
  The Linux references are Phase 6 (T099).
- [X] T054 [US6] `~/.claude/bin/cpujob s059-bytes ctest --test-dir build -R 'Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|SloinfoGoldenOutput|ShaderMetadata_Shipped' --output-on-failure` and
  `~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure`: green on macOS.
- [X] T055 [US6] Phase 3 architecture check: `~/.claude/bin/cpujob s059-arch3 ctest --test-dir build -L architecture --output-on-failure`.
- [X] T056 [US6] Stage this phase's files with `git add`, report (red evidence, the moved-shader list with its causes, the mutation results, the final `else` and `gatherElse` rule of T044 and T046) and stop. Remind the
  maintainer to commit.

**Checkpoint**: US6 done; every moved shader (`brushedmetal`, `cel` and whatever the `else` rule moved) justified, re-captured on macOS with its reason and its image byte-identical; nothing else moved.

---

## Phase 4: Runtime (US1, US4, US5; FR-007 to FR-010, FR-012, FR-013; SC-001, SC-003)

**Purpose**: a light starts with `Ol = 1`, each light's `Ol` is kept in a new `CShadedLight` field and seen by its `illuminance` pass, the atmosphere starts with the three globals at 0, and
the interpreter's category-with-cone `illuminance` honours its category. Phase 2 must be in: the probes read `L`, `Cl`, `Ol` in volume shaders.

**Independent test**: `ctest -L light_globals`: hand-computed pixels, three hiders, both formats and the mixed-format pair.

### Tests first (red on the starting code)

- [X] T057 [P] [US1] Probe shaders in `tests/visual/shaders/lg_*.sl` (test-only; never under `shaders/`, so `Shaders_BytesUnchanged` gains no line), each with its closed-form expectation in its
  header comment: lights `lg_light_ol_a` (`Cl = (1,1,1)` scaled per instance, `Ol = (0.25, 0.5, 0.75)`), `lg_light_ol_unset` (sets no `Ol`), `lg_light_ol_b` (`Ol = (0.5, 0.25, 0.125)`),
  `lg_light_start` (folds its own start-of-run values into its output: `Cl = Cl + color(L) + Ol * 0.5`, so a stale `L` or `Cl` or an `Ol` of 0 shows; runs as a classic light, as an ambient
  light, and under `AreaLightSource`), the category lights in the pattern of `tests/visual/lightcategory-scenes.cmake` (`lightcategory_light.sl`, `lightcategory_light_a.sl`);
  surfaces `lg_surface_ol_sum` (`illuminance(P) { Ci += Cl * Ol; }`, each light weighted by a different power of two so a leak between lights changes the pixel), `lg_surface_start_probe`
  (`ambient()` after a classic light, and the illuminance sum), `lg_surface_cat_cone` (`illuminance("a", P, N, PI/2)`, `"-a"`, and the three unchanged forms); `lg_atmosphere_reads`
  (`Ci = color(0.5, 0.25, 0.125) + color(length(L), length(Cl), length(Ol))` read outside any block: the constant proves the atmosphere ran, so a skipped atmosphere is red too).
- [X] T058 [P] [US1] Write `specs/059-light-globals-in-blocks/tools/gen_scenes.py` (the spec 056/057 generator pattern: `specs/056-volume-shader-segments/tools/gen_scenes.py`,
  `specs/057-area-light-geometry/tools/gen_scenes.py`): it writes `examples/rib/tests/lightglobals-*.rib` and a GENERATED `tests/visual/light-globals-probes.cmake`
  (`add_light_globals_probe(<scene> <x> <y> <tolerance> <value>...>`, tolerance 1e-6, an 8 x 8 float display, pixel 4,4, one thread). Every expected value is computed in the generator from the
  closed form, never captured from a render: for the three lights with `Cl` weights 1, 2, 4 the sum is (4.25, 3.5, 3.25) and a leaked `Ol` changes it; the unset light shows 1; `lg_light_start`
  gives 0.5; the category scenes give the one-light values. Scenes: per-light `Ol` on raytrace, reyes and zbuffer, each in `.rslo` and `.slo`; the mixed pairs (`.slo` light with `.rslo` surface and the
  reverse, selected with `Option`/`Attribute "shade" "shaderformat"`: gotcha 40 and GitHub #167 make the first format loaded for a shader name serve every later request in the process, so each
  scene uses a shader name in one format only; check first how an existing mixed-format scene selects the format of a `LightSource`, because `Attribute "shade" "shaderformat"` is a
  per-primitive attribute: if it does not reach lights, give that scene a `SHADERS` directory holding only the wanted format, which is also the more robust choice against #167); the ambient and area-bound `Ol`-start scenes; the atmosphere with and without the surface's lights; the category scenes.
- [X] T059 [US1] New `tests/visual/light-globals-scenes.cmake`, included from `tests/visual/CMakeLists.txt` as one new `include(...)` line after `dlo-uv-scenes.cmake` (line 4491, the last of the list; spec 035 adds no include there): compile each `lg_*.sl` to `.rslo` and (JIT)
  `.slo` into `${CMAKE_BINARY_DIR}/tests/visual/lightglobals/` with `CMake/CompileShader.cmake` (the `shadow-nolight-scenes.cmake` pattern), put that directory first on `SHADERS` for these tests only,
  include the generated probes and register `LightGlobals_*` tests with labels `visual;regression;shading_parity;light_globals` (plus `volume` and `arealight` where the scene belongs to them) and
  TIMEOUT 120, run through `test_pixel_probe` (`tests/visual/test_pixel_probe.cpp`).
- [X] T060 [P] [US1] Extend `tests/shading_contract/case_area_light.cpp` (pushed `CShadedLight` entries are inspected at lines ~219, ~282 and ~439): for n in {1, 3, 16} every pushed entry's `savedOl` is 1 in
  every vertex and component and is not scaled by `V / (n p_A)` (FR-013); for a light that sets `Ol` the saved value is the one it set. Red by compile error (`CShadedLight` has no `savedOl`): record
  it with `~/.claude/bin/cpujob s059-t4-red-contract cmake --build build --target <the shading contract target of this case> -j4` (`test_shading_contract_area_light`, `tests/shading_contract/CMakeLists.txt:418`).
- [X] T061 [US1] Red first for the probes: `~/.claude/bin/cpujob s059-t4-build cmake --build build --config Release -j4 -k` and `~/.claude/bin/cpujob s059-t4-red ctest --test-dir build -L light_globals --output-on-failure`.
  Expected red on the starting runtime: the per-light `Ol` sums (the surface reads 0), the `Ol`-start scenes (a light starts with `Ol` 0, and the interpreter's ambient light starts with the previous
  light's `L` and `Cl`), the atmosphere scenes (it reads the last light's values), the interpreter's category-with-cone scenes (every light contributes); expected green: the `.slo` category-with-cone
  scenes, the three unchanged category forms. Record each result in validation.md.

### Implementation

- [X] T062 [US1] `Ol` = 1 before every light (research R4): `clearLightGlobals()` (`src/libshader/shading/shading.cpp:2088-2091`, a file-local inline in an anonymous namespace) becomes a private static member of
  `CShadingContext` declared in `shading.h` (beside the other private statics, away from spec 035's blocks) and sets `Ol` to 1 after zeroing `L` and `Cl`; its calls at `iterateLights` (`2170`),
  `iterateBoundAreaLight` (`2252`, on the composite table, whose `Ol` entry is the receiver's buffer), `callAmbient` (`2351`) and `prepareAmbient` (`2568`) stay; add the missing fifth call in the
  interpreter's `runAmbientLights` macro (`src/libshader/shading/execute.cpp:423-431`) inside its per-light loop, between the `prepare()` and the `illuminate()` of each light, inside spec 035's existing `!lightingGateClosed()` gate (which stays as it is).
  The photon hider's own light runs stay as they are (gotcha 48).
- [X] T063 [US1] The per-light field (research R3, FR-009): `CShadedLight` (`shading.h:111-119`) gains `float *savedOl` (3 floats per vertex; `NULL` for an ambient entry), documented in its comment;
  `savedState[2 + i]` does not move. Allocate it next to `savedState[0]` and `[1]` at the three save sites: `execute.cpp:71-77` (the `saveLighting` macro), `shading.cpp:2776-2780`
  (`jitIlluminateEnd`) and `shading.cpp:2928-2932` (`jitSolarEnd`); a recycled entry keeps its buffer (the recycled branch at `execute.cpp:65-68` copies only the `savedState` pointers: confirm the
  field survives). Set `savedOl = NULL` at the four ambient allocations, because `ralloc` does not zero: `execute.cpp:409-415`, `shading.cpp:2331-2334`, `shading.cpp:2551-2554`,
  `src/ri/hiders/photon.cpp:186-192`.
- [X] T064 [US1] Save sites (FR-008): copy `varying[VARIABLE_OL]` (3 * numVertices floats) into `savedOl` next to the `Cl` save at `execute.cpp:81` (`saveLighting`, used by the `ILLUMINATEEND` and
  `SOLAREND` expressions at `shaderOpcodes.h:335, 485`), in `jitIlluminateEnd` (`shading.cpp:2745-~2815`, the `Cl` copy at `2786`) and in `jitSolarEnd` (`2899-~2980`, the `Cl` copy at `2938`). The area-light scaling at `shading.cpp:~2262-2270`
  scales `savedState[1]` only and stays so (FR-013).
- [X] T065 [US1] Copy-in sites (FR-008): the three identical `L`/`Cl` copy loops of `ILLUMINATION1EXPR_PRE` (`shaderOpcodes.h:46-85`), `ILLUMINATION2EXPR_PRE` (`100-141`) and `ENDILLUMINATIONEXPR_PRE`
  (`153-180`) become one macro that also copies `savedOl` into `varying[VARIABLE_OL]` for the points whose tag is 0, so the three cannot drift; the JIT side is `enterLight`
  (`shading.cpp:2980-~3010`). Not touched: `rsl_illuminance_setup`/`rsl_illuminance_next` (no caller: GitHub #275) and the `DIFFUSE`/`SPECULAR` macros.
- [X] T066 [US4] The atmosphere (research R5, FR-010): factor the three `memset`s of `shade()` (`shading.cpp:1541-1545`) into `zeroLightGlobals()` and call it immediately before
  `libshader::groupExecute(*this, atmosphere, ...)` (`shading.cpp:~1626-1632`, inside `g.pathDepth == 0`). `lightsExecuted` is not reset (a cache hit restores each light's saved values on copy-in).
- [X] T067 [US5] The interpreter's category with cone (FR-012, research R7): `DEFOPCODE(IlluminationCat2, ...)` at `shaderOpcodes.h:148` passes `ILLUMINATION_RUNLIGHTS`; make it
  `ILLUMINATION_RUNCATLIGHTS` as `IlluminationCat1` does (`shaderOpcodes.h:93`). Read `ILLUMINATION2EXPR_PRE` and `runCategoryLights(P, N, costheta, lightCat)` first to confirm the macro takes
  the cone variables the 6-operand form sets up.
- [X] T068 [US1] Build and go green: `~/.claude/bin/cpujob s059-t4-build cmake --build build --config Release -j4`, `~/.claude/bin/cpujob s059-t4-green ctest --test-dir build -L light_globals -j4
  --output-on-failure` (SC-001, SC-003: each probe pixel equals its hand-computed value, identical from `.rslo` and `.slo`, on raytrace, reyes and zbuffer, and in both mixed pairs) and the contract
  case of T060 green.
- [X] T069 [US1] Neighbouring behaviour unchanged: `~/.claude/bin/cpujob s059-t4-nb ctest --test-dir build -L 'shadow236|shading_parity|shading_contract|arealight|volume|shading_system' -j4 --output-on-failure`,
  plus the `lightcategory-*` and `lightsource-*` scenes (select by their test-name prefixes from `tests/visual/lightcategory-scenes.cmake` and `lightsource-scenes.cmake`) and `-R 'Photon|photon'`
  (one line of `photon.cpp` changed). The failing set is the starting tree's.
- [X] T070 [P] [US1] Stale comments the change makes false: `tests/shading_parity/test_ol_wiring.cpp` (its header says `Ol` has no runtime consumer in either backend: rewrite it for the per-light `Ol`,
  keep its assertion, the `usedParameters` `PARAMETER_OL` bit, unchanged) and `src/libshader/shading/rslOps.h:281` ("Saves (L,Cl)": add `Ol`).
- [X] T071 [US1] Phase 4 architecture check: `~/.claude/bin/cpujob s059-arch4 ctest --test-dir build -L architecture --output-on-failure` (the photon hider's use of `CShadedLight` is an existing Hiders to
  Shading edge).
- [X] T072 [US1] Stage this phase's files with `git add`, report (red evidence, probe values, the neighbour runs) and stop. Remind the maintainer to commit.

**Checkpoint**: US1, US4, US5 work in both formats; no services, format or `op_*` step so far (verified in T079).

---

## Phase 5: Volume illuminance and thread identity (US3; FR-011, FR-019, FR-021; SC-003, SC-004, SC-009)

**Purpose**: pin that a volume `illuminance(P)` runs the spawning surface's lights, from a traced Interior or Exterior step and from the Atmosphere, with closed-form pixels in both formats and on
three hiders; put every new scene in the determinism sweep; verify that no interface moved and that a `.slo` compiled before this spec still runs.

**Independent test**: `LightGlobals_volume-*` probes with `-L volume`; the new sweep entries at one and four threads.

### Tests first

- [ ] T073 [P] [US3] Volume probe shaders in `tests/visual/shaders/`: `lg_volume_illum.sl` (`illuminance(P) { Ci += Cl * length(L); }`, compiled once and bound as `Interior`, `Exterior` and
  `Atmosphere`), `lg_volume_illum_cat.sl` (the full-sphere form with a category), `lg_volume_cone.sl` (the cone forms at `PI/4` and at `PI/2`), `lg_light_solar_cl.sl` (a `solar` light with constant `Cl`, so
  `length(L)` is 1 and the sum is the sum of the `Cl` of the lights that ran). Lights are bound at three levels with `Cl` 1 (world), 2 (the spawning surface's attribute block) and 4 (the hit
  object's block): the closed form is 3 and the hit object's light never runs (research M2).
- [ ] T074 [US3] Extend `gen_scenes.py` (T058) with the volume scenes, designed after `volume-exterior-fog-reflection` and the Atmosphere scenes of spec 056
  (`specs/056-volume-shader-segments/tools/gen_scenes.py`): `Interior` and `Exterior` reached by a traced ray (a mirror), and `Atmosphere`, each on raytrace, reyes and zbuffer in `.rslo` and `.slo`; the
  category form; the cone forms, one scene each for `PI/4` and `PI/2` (an Interior or Exterior step has `N` = 0: `PI/4` selects no light, closed form 0, and `PI/2` selects every light, closed form 3, because the single-precision `PI/2` is
  slightly above pi/2: that is a rounding artefact the probe pins as measured, research M3 and FR-011; an Atmosphere has the surface's `N`: put the lights on the normal axis so both angles select them, closed form as in the surface); a scene
  with no light on the surface (the body does not run, the colour passes through). Regenerate `tests/visual/light-globals-probes.cmake` and diff it.
- [ ] T075 [US3] Red evidence: compile `tests/visual/shaders/lg_volume_illum.sl` with `build/start-tree/oshader` and record the refusal (`Variable "Cl" is not valid in this shader type`). The probes cannot be red at run
  time any more because Phase 2 and Phase 4 are in; say so in validation.md.
- [ ] T076 [US3] Build and run: `~/.claude/bin/cpujob s059-t5-build cmake --build build --config Release -j4` and `~/.claude/bin/cpujob s059-t5-run ctest --test-dir build -L 'light_globals|volume' -j4 --output-on-failure`.
  A probe that does not match its closed form is a finding about FR-011's assumption (research M2): stop and report it to the maintainer; do not change the runtime to fit it silently. Measure and report (specify nothing) what a volume `illuminance` does
  under spec 035's `closuremode` `closures`: the gate is per shading state (`lightingSuppressed`, set by the surface step's guard; the volume step runs in a state of its own and the atmosphere runs after the guarded surface step), so lights may run there;
  put the observation in validation.md for the maintainer. **Mutation runs (the probes are green by construction, so show they can fail; each reverted, recorded; each is a rebuild
  and a run as above with the labels `s059-t5-mut-build` and `s059-t5-mut`)**: (a) add `if (volumeSegment) return;` after the gate at the top of `CShadingContext::iterateLights`: the Interior and Exterior probes go red (the sum is 0); (b) drop the `L` copy of the
  light's pass in `enterLight` and in the interpreter's copy-in macro: every probe that reads `length(L)` goes red, the volume ones included. A mutation that stays green means the probe cannot fail: fix the probe.

### Thread identity, interfaces, old `.slo`

- [ ] T077 [US3] Determinism sweep entries (SC-004): `gen_scenes.py` writes a `# BEGIN spec 059` ... `# END spec 059` block into `tests/visual/determinism-scenes.cmake`
  (`add_determinism_sweep(<name> examples/rib/tests/<name>.rib <name>.tif FLOAT)` per scene), **after spec 035's block that ends at `# END spec 035` (line 981; the blocks run 056, 040, 057, 035)** and touching no other line of the file, and the environment override of spec 057's block
  (`list(TRANSFORM ... REPLACE "^SHADERS=..." ...)` over the tests that match `^DeterminismSweep_lightglobals-`, with `${CMAKE_BINARY_DIR}/tests/visual/lightglobals` in front of `SHADERS`; the other 785
  entries are untouched). Count the new entries (N) and record 785 + N in validation.md.
- [ ] T078 [US3] **(long)** `~/.claude/bin/cpujob s059-sweep-new ctest --test-dir build -R 'DeterminismSweep_lightglobals-' -j2 --output-on-failure`: every new scene identical at one and four threads
  (SC-004); then `~/.claude/bin/cpujob s059-det ctest --test-dir build -L '^determinism$' -j2 --output-on-failure` (the default set of 169 is unchanged). A thread-count difference in a new
  scene is a runtime finding: report it.
- [ ] T079 [US3] FR-021 and SC-009 evidence: (a) `kRendererServicesVersion` and the `RSLO_FORMAT_*` and `SLO_FORMAT_MINOR*` values equal the ones recorded in T006 (`git diff --stat 1e4c5b47` shows none of
  `src/common/rsloFormat.h`, `src/common/sloFormat.h` and the services headers changed); (b) the sorted `op_*`/`rsl_*` symbol list of the rebuilt `libRSLRuntime` equals
  `build/start-tree/op_symbols.txt` (no new entry, none removed); record both in validation.md. A difference is a plan-stage finding for the maintainer, not a silent change.
- [ ] T080 [P] [US3] Write `specs/059-light-globals-in-blocks/tools/old_slo_check.sh` (SC-009; a committed fixture is not possible because bitcode is tied to the LLVM that wrote it): for each of the
  `lightsource-*` parity scenes of `tests/visual/lightsource-scenes.cmake` and the `Shadow236_*` scenes, render the scene twice with `orender`, once with the rebuilt shaders and once with a flat directory
  `build/start-tree/slo-flat/` (the starting `oshader`'s `.slo` of the shaders those scenes name, copied by basename out of `build/start-tree/inventory`; refuse a basename collision) first on `SHADERS`, and
  compare the float TIFFs byte for byte. Mutation check: point it at a deliberately different `.slo` and see the mismatch reported.
- [ ] T081 [US3] Run it: `~/.claude/bin/cpujob s059-oldslo specs/059-light-globals-in-blocks/tools/old_slo_check.sh`. Expected: every pair identical (an old `.slo` calls the same `op_*` entries, so it runs
  without recompiling, FR-009). Record in validation.md.
- [ ] T082 [US3] Phase 5 architecture check: `~/.claude/bin/cpujob s059-arch5 ctest --test-dir build -L architecture --output-on-failure`.
- [ ] T083 [US3] Stage this phase's files with `git add`, report (the volume results, the new sweep entry count N, the FR-021 evidence, the old-`.slo` result) and stop. Remind the maintainer to commit.

**Checkpoint**: US3 pinned; no interface moved; thread identity shown.

---

## Phase 6: Validation and documentation (FR-017, FR-018; SC-005, SC-008, SC-010, SC-011 on Linux)

**Purpose**: the full macOS run against the starting tree's outputs, the Linux GCC 13 `-Werror` run, the architecture check, and the documents.

- T084 to T086: removed. The maintainer merged master into the branch before implement (`eab9a00b`), so the sync merge, its conflict resolution and the second baseline are not tasks of this spec; the IDs stay unused so no cross-reference moves.
- [ ] T087 Re-check the anchors this file cites against the tree as edited (by text, with `grep -n`; record any that moved in validation.md), then rebuild and run the compiler and runtime unit tests: `~/.claude/bin/cpujob s059-final-build cmake --build build --config Release -j4`, `~/.claude/bin/cpujob s059-final-lib ctest --test-dir build -L libshader -j4
  --output-on-failure`, `~/.claude/bin/cpujob s059-final-lg ctest --test-dir build -L light_globals -j4 --output-on-failure`.
- [ ] T088 FR-006 and FR-023 inventory on the final tree, before the checks are called final: `~/.claude/bin/cpujob s059-inv-final specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-final`, `--compare
  build/start-tree/inventory build/inv-final`: the 332 shaders of T009 compile, zero new refusals, the only moved shaders `brushedmetal` and `cel` plus the T045, T047 and T049 sets already justified in T051; the new `lg_*.sl` probes are listed as `new` and compile.
- [ ] T089 **(long)** The everyday run: `~/.claude/bin/cpujob s059-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/final-everyday.log 2>&1` in the background.
  The failing set equals T010's, with the spec's new tests passing.
- [ ] T090 FR-018 and SC-005 byte comparison: `compare_outputs.sh build/start-tree/outputs.sha256 <the output directories of T011>`: every image and data file of the everyday run is byte-identical to the
  starting tree's, apart from the files only spec 059's new scenes write. List every difference with its cause; none is accepted without the maintainer's approval.
- [ ] T091 **(long)** The sweep: `~/.claude/bin/cpujob s059-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure > build/final-sweep.log 2>&1` in the background; compare with
  `build/start-tree/baseline-sweep.log` entry by entry (the 785 entries equal, plus the N new ones passing).
- [ ] T092 `~/.claude/bin/cpujob s059-arch6 ctest --test-dir build -L architecture --output-on-failure`, and `git diff --stat 1e4c5b47 -- tests/architecture` is empty (allowlist and metrics unchanged, SC-008).
- [ ] T093 Audit for SC-008 and FR-020: `git diff 1e4c5b47 -- tests src/libshader/tests` (and the untracked files of `git status --short`) read for a widened threshold, a `DISABLED` property, a removed or relabelled test, or a reference other than those of the moved shaders justified in T051 (and their Linux lines of T099). Record the result in validation.md.
- [ ] T094 Linux sync (SC-010): copy `specs/057-area-light-geometry/tools/sync_linux.sh` to `specs/059-light-globals-in-blocks/tools/sync_linux.sh` with `R=/home/juvenal/Projects/Development/CLI/openrender-059` (and
  its `case` guards pointing at the 059 tree), keep its refusal of every other tree, and in zsh write host-path pairs as `${H}:path`. The coordinator confirms the host and the tree; Maestri is the fallback.
  Run it and check its `sha256sum -c`.
- [ ] T095 **(long)** Linux build on Ubuntu 24.04, GCC 13, `-Werror`, through a remote `~/.claude/bin/cpujob s059-linux-build cmake --build build -j2` (one chain at a time on the host; a timeout is re-run
  alone). Any new GCC 13 warning (array-bounds, sign-compare, `-Wnull-dereference` near `llvmEmitter.cpp`: see gotcha 4a and the LLVM header notes) is fixed in the source, never suppressed.
- [ ] T096 **(long)** Linux baseline failing set of the starting tree, built here and not asked for: the plan and quickstart give no source for it. On the Linux host, in a tree of its own for this purpose
  (`R=/home/juvenal/Projects/Development/CLI/openrender-059-base`, never one of `openrender`, `cellar`, `shrimp`, `openrender-029`, `openrender-038` or another spec's tree; refuse to run against anything else),
  put a clean export of master `1e4c5b47` (`git archive 1e4c5b47` piped over ssh into `R`; not the working tree, so no spec 059 file is in it; it is the branch's base apart from the 059 artifacts), following the GCC 13 `-Werror` validation pattern: in zsh write every
  host-path pair as `"${H}:path"` (`$H:path` applies the `:P` modifier, copies locally and exits 0), and verify the copy on the remote side (a sha256 manifest of the export made here, copied over and checked with
  `sha256sum -c` on the host; a copy that reports success is not evidence). Configure with the host's environment as the last Linux validation did, also through the remote cpujob (`'~/.claude/bin/cpujob s059-base-config cmake -B build ...'`), then
  `ssh ... '~/.claude/bin/cpujob s059-base-build cmake --build build -j2'` and `... 'cpujob s059-base-full ctest --test-dir build -LE "determinism-sweep|gi_determinism_long" -j2 --output-on-failure'`, then the sweep
  (`-L '^determinism-sweep$' -j2`, about 26 minutes), one chain at a time on the host, a timeout re-run alone. Record the failing sets in validation.md (known: GitHub #45 `TextureTile_RenderByteIdentical`).
- [ ] T097 **(long)** Linux everyday run and sweep, remote, `-j2`, one after the other: `~/.claude/bin/cpujob s059-linux-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j2 --output-on-failure`, then
  `~/.claude/bin/cpujob s059-linux-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure` (about 26 minutes). The failing set equals T096's (the Linux baseline just recorded).
- [ ] T098 Linux light-globals and architecture, remote, `-j2`: `~/.claude/bin/cpujob s059-linux-lg ctest --test-dir build -L light_globals -j2 --output-on-failure`, then `-L volume` (`s059-linux-vol`), `-L arealight` (`s059-linux-al`) and `-L architecture`
  (`s059-linux-arch`) the same way, one chain at a time: green.
- [ ] T099 Linux references (SC-011): on the Linux tree, `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` for `brushedmetal`, `cel` and every other shader justified in T051: the `.rslo` text is the same as macOS's new reference (the
  references are the same files); the `.slo` bitcode follows the LLVM version, so write `src/libshader/tests/reference/linux/shaders.sha256` lines only where the Linux result differs from macOS's
  new line, with `check_shaders_bytes.cmake -DMODE=capture-differences -DPLATFORM=linux` through the remote cpujob, with the reason of T051 recorded in validation.md. Bring the file back by `scp`/`rsync`; no
  other Linux line moves.
- [ ] T100 CLAUDE.md edit (only in this worktree, on the merged tree's CLAUDE.md; anchors measured at task revision): extend **gotcha 48** (line 1136; do not add a gotcha) with: `Ol` = 1 before each light at the five run sites; `Ol` kept per light
  (`CShadedLight::savedOl`, parameter layout untouched) and copied in on that light's `illuminance` pass; the atmosphere zeroing; volume `illuminance` as an extension beyond RISpec 3.2 section 12.3 (and the lighting builtins `ambient`, `diffuse`,
  `specular`, `phong`, `clearlighting`, `lightsource` becoming valid in volume shaders as the same extension beyond section 15.6; `Du`, `Dv`, `Deriv` valid in lights), with the
  measured cone-form behaviour of FR-011 (an Interior or Exterior step has `N` = 0: a cone below pi/2 selects no light, `PI/2` in single precision selects every light; an Atmosphere has the surface's `N`;
  `illuminance(P)` is the recommended form) and what T076 measured under spec 035's `closuremode` `closures` gate; the state after a light loop as it is (ruling Q3); the construct check and the builtin-mask check at code generation (and what they do not check: nesting,
  use outside a block, GitHub #271); ConstFold's operand-output, `gather` and balanced-`else` rules and `irOperandOutputs()`. Correct **gotcha 46** (the sentence at `CLAUDE.md:1123` about the `al_surface_*` receivers and
  GitHub #126) and the `Recent Changes` 057 bullet (`CLAUDE.md:1283`, "Open and untouched: GitHub #126") so that neither describes #126 as open (state: closed on GitHub; does not reproduce, research M1).
  **Update the determinism sweep entry count at `CLAUDE.md:403` (the `-L '^determinism-sweep$'` line in the Testing block) from 785 to 785 + N** (N from T077); leave spec 035's own bullet (line 1273, "785 entries (24 new...)") as written, it states 035's count.
  Check gotchas 12, 23, 28, 36 and 49 for any sentence the change makes false (candidates: gotcha 12's paragraph on the `.slo` category honoured since GitHub #200, which the interpreter now matches; gotcha 36's
  list of what a volume step zeroes, now that it may contain an `illuminance`; gotcha 49's lighting gate) and correct only those. Add a spec 059 entry to `Recent Changes` and `Active Technologies` in the style of the 057 ones (a
  convention, not an FR-017 line). Never edit CLAUDE.md in the main checkout.
- [ ] T101 Announce the CLAUDE.md edit: write a 3 to 5 line announcement in validation.md (gotcha 48 extended, gotcha 46 and the 057 Recent Changes line corrected, the sweep count at line 403 updated, a 059 entry added; spec 043, the one still in flight, rebases its documents'
  prose if it lands second) and hand it to the coordinator to send to the other sessions; the agent cannot message them.
- [ ] T102 [P] `DEVNOTES.md`: add the spec 059 row (what changed, the moved references, no interface step, and the determinism sweep count 785 + N: DEVNOTES.md carries no running sweep total, so no other line of it changes); correct the spec 057 row (`DEVNOTES.md:37`, "Open and untouched by this spec: GitHub #126"); mark the open
  item "`illuminance("category", P, axis, angle)` silently ignores its category in the interpreter" (`DEVNOTES.md:155`) as done by 059; correct the open item "The JIT emitter never lowers the 3- and 4-operand
  `illuminance` forms" (`DEVNOTES.md:174`) as research M1 measured (GitHub #126 no longer reproduces; the emitter lowers every form and fails loudly for a malformed one since 059).
- [ ] T103 [P] `DEVNOTES_DETAILS/OSHADER_UPDATES.md`: the construct check at code generation, the volume extension, global scope checked at inlining, the builtin shader-type masks (the table of research R13 as
  accepted), ConstFold's light-loop, `gather` and operand-output rules, `irOperandOutputs()`, the emitter's error for a malformed `illuminance`, and the shaders whose bytes moved with the reason.
- [ ] T104 [P] `NEWS.md` (`## Unreleased`): new compile errors for a misplaced `illuminance`, `illuminate`, `solar` or builtin and for a function reading a global its shader type does not have; `Ol` opaque by
  default and per light; the atmosphere starts with `L`, `Cl`, `Ol` at 0; `illuminance` in volume shaders as an extension, and with it `ambient`, `diffuse`, `specular`, `phong`, `clearlighting` and `lightsource` valid in volume shaders (an extension beyond RISpec 3.2 section 15.6), `Du`, `Dv` and `Deriv` valid in light shaders; the interpreter's `illuminance(category, P, axis, angle)` honours its category;
  `brushedmetal` and `cel` now honour a light's `__nonspecular` and `__nondiffuse` (visible only with lights that declare them).
- [ ] T105 [P] `DEVNOTES_DETAILS/RISPEC_GAPS.md`: an entry for volume `illuminance` as an extension beyond RISpec 3.2 section 12.3, with the volume masks of `ambient`, `diffuse`, `specular`, `phong`, `clearlighting` and `lightsource` (beyond section 15.6, which ties them to surface `illuminance`) and the light mask of `Du`, `Dv`, `Deriv` (section 15.1 states no restriction), and any existing entry on `illuminance`, `Ol` or the category rule that the
  change affects (grep the file for them first; none is expected beyond that).
- [ ] T106 Grep audit of every file this spec touched or added (`git diff --cached --name-only` and the untracked ones): no closing keyword next to an issue number (`grep -nEi '(fix|fixes|fixed|clos|resolv)[a-z]*[ :]+#[0-9]+'`
  over them and over the drafted maintainer summary), the issues #237, #271, #273, #274 and #275 appear by name only, and #126 is described as closed on GitHub and not reproducing.
- [ ] T107 Complete `specs/059-light-globals-in-blocks/validation.md`: the baseline sets, each phase's red evidence, the inventory numbers, one justified subsection per moved shader, the sweep counts, FR-021
  and SC-009 evidence, the macOS and Linux results with the failing sets, the architecture results, the list of findings reported, and an SC-001 to SC-014 table with the task or result that closes each.
- [ ] T108 `git status`; stage everything this spec added or changed with `git add` (nothing is committed or merged), report to the coordinator and stop. Remind the maintainer to commit.

**Checkpoint**: validated on macOS and Linux; documents written; waiting for the maintainer.

---

## Dependencies and execution order

- **Phase order**: 1 → 2 → 3 → 4 → 5 → 6, with a pause and a `git add` at each end. Phases 2 and 3 touch only the compiler and Phase 4 only Shading, so 2-3 and 4 could run in either order; Phase 3 stays first
  because the passes must not corrupt the per-light values Phases 4 and 5 read, and Phase 4's probes need Phase 2's volume visibility of `L`, `Cl`, `Ol`.
- **Inside a phase**: tests (red) before the code they cover; builds and the inventory are sequential because cpujob runs one job at a time. T020 (the derivative runtime check) precedes T026 (the masks). T040
  (`irOutputs`) precedes T041, T042, T042a, T048; T038a (the LICM cases) precedes T042a. T048 comes after T046 so each inventory attributes its moved shaders to one rule. T036 (the `else` cases) precedes T044 (the `else` depth), which precedes T046 (the boundaries) so each inventory attributes its moved shaders to one rule; T051 (justifications) precedes T053 (re-capture). T062 to T067 precede T068.
  T074 extends T058's generator; T077 needs T074.
- **Phase 6**: T087 first (T084 to T086 are removed); T099 after T095.

### Parallel opportunities ([P])

- Phase 1: T004, T007, T008 (different files, no build).
- Phase 2: T014, T015, T016, T017 (four fixture groups, different files); T021 to T027 touch overlapping compiler files and share one build: sequential.
- Phase 3: T037 (emitter test file) with T033 to T036 (the passes test file).
- Phase 4: T057, T058, T060 (probe shaders, generator, contract case); T070 (comments) any time after T063.
- Phase 5: T073, T080.
- Phase 6: T102, T103, T104, T105 (four documents).
- No two CPU jobs ever run together: every build, test and render is a cpujob.

## Coverage of the spec

| Requirement or criterion | Tasks |
|--------------------------|-------|
| FR-001, FR-002, FR-003 (construct check at code generation, dead check replaced) | T014, T015, T018, T019, T021 to T023, T029 |
| FR-004 (global scope inside inlined functions; `L`, `Cl`, `Ol` in volume) | T016, T018, T024, T025, T029 |
| FR-005 (outside-block reads stay legal; `loc_illum_*.slh` compile) | T016, T018, T030 |
| FR-006 (inventory before the checks are final) | T007, T009, T030, T088 |
| FR-007 (`Ol` = 1 before each light, five sites) | T057, T058, T061, T062, T068 |
| FR-008 (`Ol` kept per light, seen in `illuminance`) | T057, T058, T061, T063 to T065, T068 |
| FR-009 (parameter layout unchanged; old `.slo` runs) | T063, T079, T080, T081 |
| FR-010 (atmosphere starts at 0) | T057, T061, T066, T068 |
| FR-011 (volume `illuminance`; cone behaviour documented and pinned at `PI/4` and `PI/2`) | T073, T074, T076, T100 |
| FR-012 (interpreter category with cone) | T057, T061, T067, T068 |
| FR-013 (area-light `Ol` starts at 1, not scaled) | T057, T060, T062, T064, T068 |
| FR-014 (emitter hard error) | T037, T038, T039 |
| FR-015 (ConstFold boundaries for light constructs) | T034, T046, T047, T050 |
| FR-025 (ConstFold `else` does not add to the depth; folds after `endif` when nothing inside writes it; never when a branch writes it) | T036, T038, T044, T045, T050, T051 |
| FR-016 (CSE and LICM count operand outputs) | T035, T038a, T040, T042, T042a, T042c, T043, T050 |
| FR-026 (LICM hoists a loop-invariant pure instruction, soundly; ruling Q7) | T038a, T042a to T042d, T051, T052, T053 |
| FR-017 (documents; gotcha 48 extended, gotcha 46 corrected, DEVNOTES, OSHADER_UPDATES, NEWS, RISPEC_GAPS) | T100, T102 to T106 |
| FR-018 (images byte-identical) | T008, T011, T052, T089, T090 |
| FR-019 (any thread count; `.rslo`/`.slo` agree) | T057 to T059, T068, T077, T078 |
| FR-020 (no threshold widened, no test disabled, references only with a reason) | T051, T053, T093, T099 |
| FR-021 (no services, format or `op_*` step) | T006, T079 |
| FR-022 (ConstFold operand writes) | T034, T040, T048, T049, T050 |
| FR-023 (builtin masks) | T017, T018, T020, T026, T027, T029, T030, T088 |
| FR-024 (ConstFold `gather`) | T034, T046, T047, T050 |
| SC-001 | T057, T058, T068 |
| SC-002 | T014, T015, T018, T019, T028 |
| SC-003 | T058, T068, T076 |
| SC-004 | T077, T078 |
| SC-005 | T010 to T012, T089 to T091 |
| SC-006 | T009, T030, T054, T088 |
| SC-007 | T033 to T038, T049 |
| SC-008 | T031, T055, T071, T082, T092, T093 |
| SC-009 | T006, T079 to T081 |
| SC-010 | T094 to T099 |
| SC-011 | T034, T048, T051, T053, T054, T099 |
| SC-012 | T017, T018, T030 |
| SC-013 | T034, T046, T047, T050 |
| SC-014 | T036, T038, T045, T050, T051, T052, T053 |
| SC-015 | T038a, T042a to T042d, T051, T052, T053 |

No FR and no SC is left without a task.

**Task count** (after the analyze-stage revision; T084 to T086 are removed and their IDs stay unused): 110 tasks. Phase 1: 13 (T001 to T013). Phase 2: 19 (T014 to T032). Phase 3: 29 (T033 to T056, and T038a, T042a to T042d added by ruling Q7).
Phase 4: 16 (T057 to T072). Phase 5: 11 (T073 to T083). Phase 6: 22 (T087 to T108).

## Implementation strategy

- Phase by phase, never ahead: finish the phase's last task (architecture check where it applies, `git add`, report) and stop for the maintainer.
- The first user-visible increment is Phase 2 (a misplaced construct is refused); the first runtime change is Phase 4; the MVP the spec calls its one observable wrong number is US1 in Phase 4.
- A finding that is not in the plan (a refusal in the inventory, a moved shader outside research M4 and M5, a failing contract check, a probe that disagrees with its closed form, a thread-count
  difference, a new `op_*` need) is reported to the maintainer and never "fixed" by widening a threshold, disabling a test or re-capturing a reference. File no issue without
  `gh issue list --search` first; issues are the maintainer's call.

## Notes

- [P] tasks touch different files. Commit nothing; stage with `git add`.
- Verify each new test fails for the stated reason before writing the code it covers (a compile error is acceptable red only where a task says so).
- Out of scope, named only: GitHub #237 (a builtin whose operand does not resolve is skipped silently, in general), #271 (a diagnostic for a use of the globals outside a block), #273 (the light
  cache's `costheta` pointer comparison), #274 (`solar(axis, angle)` ignores its angle), #275 (the dead `rsl_illuminance_*` functions).
