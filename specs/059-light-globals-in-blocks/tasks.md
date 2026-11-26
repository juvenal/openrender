---

description: "Task list for spec 059, L, Cl and Ol in light blocks"
---

# Tasks: L, Cl and Ol in Light Blocks

**Input**: Design documents from `specs/059-light-globals-in-blocks/` (spec.md, plan.md, research.md, data-model.md, quickstart.md,
contracts/compiler-light-constructs.md, contracts/runtime-light-globals.md, contracts/ir-pass-light-constructs.md)

**Prerequisites**: plan.md and spec.md (done); the Clarifications Q1 to Q5 and the plan-stage rulings are settled and are not reopened here.

**Tests**: requested by the spec (SC-001 to SC-013) and by constitution Principle III. Every behaviour change has its test written first and seen
red on the starting code (the two exceptions the plan states: the UniformLifting refactor, guarded by unchanged bytes, and the FR-006 inventory,
which is a run and not a test).

**Organization**: the six phases of plan.md are kept as the phase boundaries, because the maintainer pauses at every phase. Inside a phase tasks
carry the user story they serve: US1 per-light `Ol`; US2 construct and scope checks; US3 volume `illuminance`; US4 clean atmosphere; US5 category
with cone; US6 emitter and IR passes. Phase 1 and Phase 6 have no story label.

**Anchors**: the files and lines below were grep-checked on 2026-11-26 in the worktree at HEAD `248e2932` (spec and plan committed on master `36988670`);
the oshader path (`build/src/oshader/oshader`), the shading-contract target (`test_shading_contract_area_light`) and the way `test_oshader_cli_args.cpp` shells out to
`oshader` were checked as well. Text taken from research.md without a fresh look: the "~" line numbers inside `jitIlluminateEnd`, `jitSolarEnd` and `enterLight`, and the
`runAmbientLights` range. Line numbers are master's; they shift as the phase's own edits land, so find an anchor by its text and name, not by number, after the first edit
in a file. T001 and T087 re-check them if master has moved.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run in parallel with the other [P] tasks of the same group (different files, no dependency, no build between them).
- Build, test and render tasks name `~/.claude/bin/cpujob <label> <command>`; `-j4` at most, the determinism sweep and the Linux jobs `-j2`.
  A job expected to run longer than about 10 minutes is marked **(long)**: run it in the background with output redirected to the named log and
  wait for the completion notice. Never run a test binary directly; never `-j8` or a bare `-j`.
- Paths are relative to the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/059-light-globals-in-blocks`.
- Agents never commit, merge or push: a phase ends with `git add` of its files and a stop. The maintainer commits.
- Clang-format: only on a file recorded as clang-format clean in T004, with the repo's `.clang-format`.
- No closing keyword is written next to an issue number in any file this spec touches. The issues this spec leaves alone are named only:
  GitHub #237, #271, #273, #274, #275.

## Overlap notes (research, "Overlap with the specs in flight")

- **Spec 043** (compiler library rename), worktree `openrender-worktrees/043-compiler-library`: splits `CScriptContext::generateCode()` into
  `prepareCode()`/`writeCode()` (the dead check is the first statement of `prepareCode()`), turns every emitter `fprintf(stderr, ...)` into
  `emitterMessage(...)`, and renames the compiler library target (`libshader_compiler` to `libRSLCompile`). If 043 has reached master when T002 or T087
  looks: delete the check in `prepareCode()`, use `emitterMessage()` for the new `illuminance` message, and name the new test targets with the current
  library name. If not, use master's shapes (the old names resolve as aliases for one release).
- **Spec 035** (closure tree), worktree `openrender-worktrees/035-closure-tree-bsdf`, in the middle of a merge of master when measured: adds a gate at the
  top of `iterateLights` and edits the `inShadow` line of `runAmbientLights` (`execute.cpp:~423`), the line next to which T062 puts its
  `clearLightGlobals()` call. Resolution: keep 035's gate and add the call inside the per-light loop. Whoever merges second rebases the documents'
  prose; gotcha 48's extension is 059's alone.
- Nothing is edited in another worktree.

---

## Phase 1: Baseline and inventory (setup, no story)

**Purpose**: keep the starting tree's outputs before the first rebuild, record its failing sets, and write the three scripts every later phase uses.

**Pause**: the maintainer reviews the baseline; no production file has changed.

- [ ] T001 Confirm the base. `git merge-base --is-ancestor 36988670 HEAD` and `git rev-parse master`: if master has moved past `36988670`, stop and report
  (the anchors of this file, the baseline and FR-018's comparison base all move; ask the coordinator how to proceed). Record the result in
  `specs/059-light-globals-in-blocks/validation.md` (T003).
- [ ] T002 Re-check the overlap table with `git log --oneline master..043-compiler-library` and `master..035-closure-tree-bsdf`, and by looking for
  `emitterMessage` in `src/libshader/compiler/llvmEmitter.cpp`, `prepareCode` in `src/libshader/compiler/rslo.cpp` and a new gate near
  `inShadow` in `src/libshader/shading/execute.cpp`. Record which of 043 and 035 have landed; the state-dependent choices in T022, T039 and T062 follow
  it. Edit nothing in the other worktrees.
- [ ] T003 Create `specs/059-light-globals-in-blocks/validation.md` with empty sections: base and overlap state; clang-format table; starting failing
  sets (macOS everyday run, sweep, Linux); red evidence per phase; inventory numbers; moved-shader justifications (one subsection per shader); sweep
  entry counts; FR-021 and SC-009 evidence; macOS and Linux results; findings reported to the maintainer.
- [ ] T004 [P] Record in validation.md the clang-format status of every file on the edit list, by running `clang-format --dry-run -Werror` on the
  HEAD version of each: `src/libshader/compiler/{rslo.y (not formatted by clang-format; note only), rslo.h, rslo.cpp, expression.h, expression.cpp,
  llvmEmitter.cpp, CMakeLists.txt (n/a), passes/passConstFold.cpp, passes/passCSE.cpp, passes/passUniformLifting.cpp, passes/passUniformLifting.h}`,
  `src/libshader/shading/{shading.h, shading.cpp, execute.cpp, shaderOpcodes.h, rslOps.h}`, `src/ri/hiders/photon.cpp`,
  `src/libshader/tests/{test_illumination_emitter.cpp}`, `tests/shading_contract/case_area_light.cpp`, `tests/shading_parity/test_ol_wiring.cpp`.
  A file listed as not clean is edited by hand in its own style and never reformatted.
- [ ] T005 Check that `build/` is the Release tree the plan stage left (configured from this worktree with the shared vcpkg environment of CLAUDE.md):
  `~/.claude/bin/cpujob s059-build0 cmake --build build --config Release -j4` must finish with nothing to rebuild or only the spec files. If `build/` is
  missing, configure per CLAUDE.md and report before going on.
- [ ] T006 Keep the starting tree's artifacts (quickstart step 0), before any source file is edited, with plain `cp` and `nm` (light commands):
  `mkdir -p build/start-tree && cp build/shaders/*.slo build/shaders/*.rslo build/start-tree/`; copy the starting `oshader` to
  `build/start-tree/oshader` (it is the red-first compiler of T019 and T075 and the old-`.slo` compiler of T080); write the sorted list of exported
  `op_*` and `rsl_*` symbols of `libRSLRuntime` to `build/start-tree/op_symbols.txt`; write the values of `kRendererServicesVersion` (grep
  `src/libshader/include` and `src/libshader/shading`), `RSLO_FORMAT_*` (`src/common/rsloFormat.h`) and `SLO_FORMAT_MINOR*` (`src/common/sloFormat.h`) into
  validation.md. `build/start-tree/` is gitignored with `build/`.
- [ ] T007 [P] Write `specs/059-light-globals-in-blocks/tools/inventory.sh` (the FR-006 and FR-023 inventory). `inventory.sh [--oshader <path>] --out <dir>`
  compiles every `.sl` under `shaders/`, `tests/`, `src/` and `examples/` (324 files on master) to `.rslo` and (JIT build) with `--jit` to `.slo`, with
  `-I shaders/includes` and, for `tests/plugins/shadeop/probe*.sl`, their DSO path as `tests/plugins/shadeop/CMakeLists.txt` gives it; it writes
  `<dir>/<relpath>/<name>.{rslo,slo}` and `<dir>/index.tsv` (path, exit status per format, first stderr line, sha256 per output).
  `inventory.sh --compare <dirA> <dirB>` prints every shader whose sha256 differs, every shader that compiled in A and does not in B, and exits non-zero
  on any of them. Per gotcha 43 an unreadable input must fail: exit non-zero if fewer than 300 shaders compiled or either index is empty. Light
  edits (this script only): no cpujob for the script's own creation, but every run of it goes through cpujob (about 650 compiles).
- [ ] T008 [P] Write `specs/059-light-globals-in-blocks/tools/compare_outputs.sh`: `compare_outputs.sh --make <manifest> <dir>...` writes a sha256
  manifest of every image and data file under the given directories (`.tif`, `.exr`, `.png`, `.rgbe`, `.hdr`, `.pm`, `.gpm`, cache and bake files, and
  whatever else the everyday run writes: take the extension list from the baseline run's directory listing in T011), and `compare_outputs.sh <manifest>
  <dir>...` prints files added, missing and different and exits non-zero on any. Fails on an empty manifest. Mutation check (recorded in validation.md):
  copy one file, flip one byte, confirm it is reported; delete one, confirm it is reported.
- [ ] T009 Run the starting-tree inventory: `~/.claude/bin/cpujob s059-inv0 specs/059-light-globals-in-blocks/tools/inventory.sh --oshader build/start-tree/oshader
  --out build/start-tree/inventory`. Expected (research R13): 319 compile, the five `tests/plugins/shadeop/probe*.sl` do not without their DSO path (or do
  with it). Record the numbers; a different count is reported before going on.
- [ ] T010 **(long)** Everyday-run baseline on the starting tree, in the background:
  `~/.claude/bin/cpujob s059-baseline ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/start-tree/baseline-everyday.log 2>&1`.
  Record the failing set (not "all green") in validation.md; the spec's runs are compared with it. This run includes `-L architecture`: record its result
  too.
- [ ] T011 After T010, copy the images and data files the run wrote (the output directories under `build/tests/`) to `build/start-tree/outputs/` and write
  their manifest with T008: `compare_outputs.sh --make build/start-tree/outputs.sha256 build/start-tree/outputs`. Record the directory list and the
  extension list in validation.md.
- [ ] T012 **(long)** Determinism-sweep baseline on the starting tree (added to quickstart step 0 because SC-005 compares the sweep "entry by entry"
  against the starting tree and the quickstart records no sweep baseline): `~/.claude/bin/cpujob s059-sweep0 ctest --test-dir build -L '^determinism-sweep$' -j2
  --output-on-failure > build/start-tree/baseline-sweep.log 2>&1` in the background. Record the entry count (761 expected) and the failing set.
- [ ] T013 Stage `specs/059-light-globals-in-blocks/validation.md` and `specs/059-light-globals-in-blocks/tools/` with `git add` (never commit), report the
  baseline and the three numbers (inventory, everyday failing set, sweep failing set), and stop. Remind the maintainer to commit.

**Checkpoint**: baseline recorded; `build/start-tree/` holds the starting compiler, shaders, outputs and symbol list.

---

## Phase 2: Compiler checks (US2, the compile half of US3; FR-001 to FR-006, FR-023; SC-002, SC-006, SC-012)

**Purpose**: replace the dead construct check with a check on the AST node at code generation, make `L`, `Cl`, `Ol` visible in volume shaders and checked
inside inlined functions, and turn the builtins' dead shader-type masks into a real check. Front end only: no compiled byte may change.

**Independent test**: `LibShader_LightGlobalsScope` (five refusals with one error each, the uncalled header function with equal bytes, the volume
`illuminance` compiling to `.rslo` and `.slo`, the builtin-mask fixtures) and the inventory with zero refusals and zero changed bytes.

### Tests first (red on the starting code)

- [ ] T014 [P] [US2] Fixtures for the construct check in `src/libshader/tests/fixtures/light_globals/` (new directory): refusals
  `refuse_surface_illuminate.sl`, `refuse_surface_solar.sl`, `refuse_displacement_illuminance.sl`, `refuse_light_illuminance.sl`,
  `refuse_volume_illuminate.sl` (SC-002's five), `refuse_imager_illuminance.sl` (US2.2 names imager); accepted controls `surface_illuminance.sl`,
  `light_illuminate.sl`, `light_solar.sl`, and the volume `illuminance(P) { Ci += Cl * length(L); }` as `volume_illuminance_{interior,exterior,atmosphere}.sl`
  (US3.1). Each refusal carries its keyword on a known line, listed in the driver's table (T018).
- [ ] T015 [P] [US2] Fixtures for the code-generation timing (FR-003, US2.4): `unused_illuminate.slh` (a function containing `illuminate`, never called),
  `surface_with_unused_header.sl` (includes it) and `surface_control.sl` (the same body without the include): compiled `.rslo` bytes equal; and
  `displacement_calls_illuminance_twice.sl` (a function containing `illuminance` called twice from a displacement): exactly one error (R1's
  `contextReported`).
- [ ] T016 [P] [US2] Fixtures for global scope (FR-004, FR-005; US2.5 to 2.7): a header function reading `L` directly and one reading it through
  `extern`, each called from a displacement (refused, `Variable "L" is not valid in this shader type`, at the read's own file and line) and from a surface
  (compiles); the same functions never called from a displacement (compiles); a surface reading `L`, `Cl` and `Ol` outside any block (compiles, stderr
  empty); one surface per shipped header that uses the globals: `shaders/includes/loc_illum_cel_diffuse.slh`, `loc_illum_glossy.slh`,
  `loc_illum_oren_nayar.slh`, `loc_illum_ward_anisotropic.slh` and `standard.slh` (compile).
- [ ] T017 [P] [US2] Fixtures for the builtin masks (FR-023; US2.8 to 2.10; research R13's list): `displacement_calls_diffuse.sl` (one error at the call's
  line, `Function "diffuse" is valid only in surface and volume shaders, not in a displacement shader`); `unused_diffuse.slh` + a displacement including
  it and a control (compiles, bytes equal); `bake3d`, `texture3d` and one message builtin (`attribute`) called from a displacement (compile: mask 0);
  one fixture per corrected mask: `Du` in a light compiles, `specularbrdf` in a light compiles, `diffuse` in a volume compiles, `lightsource` in a
  displacement is refused, `ambient()` in a light is refused; and `Du` in a displacement compiles (unchanged mask, a positive control).
- [ ] T018 [US2] Write `src/libshader/tests/test_light_globals_scope.cpp` and register `LibShader_LightGlobalsScope` in `src/libshader/tests/CMakeLists.txt`
  (after the `LibShader_IlluminationOperands` block, line ~274; labels `libshader;compiler;unit`, TIMEOUT 120). Follow `test_oshader_cli_args.cpp`'s way of
  running `oshader` (the executable path comes from `$<TARGET_FILE:oshader>`), so the test sees the text and the exit status a user sees, for `.rslo` and,
  under `OPENRENDER_HAVE_LLVM`, `--jit`. The table lists fixture, expected status, expected number of `Error` lines and text, expected `file(line)`. Order:
  the accepted fixtures first (a driver that refuses everything fails them), then the refusals, then the byte-equality pairs. The two header-with-`extern`
  fixtures need `-I` for `src/libshader/tests/fixtures/light_globals`.
- [ ] T019 [US2] Red first. `~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t2-red ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure`. Expected red on the starting compiler: the five
  construct refusals (they compile today), the displacement reading `L` through a function (never checked), the three volume fixtures (`Cl` is refused in a
  volume today, which the starting `build/start-tree/oshader` also shows), the builtin-mask refusals; expected green: every positive control, the uncalled
  functions, the outside-block reads, the `loc_illum_*.slh` users. Record each failing assertion in validation.md as the red evidence.
- [ ] T020 [US2] Runtime check for the deferred part of Q5: do `Du`, `Dv` and `Deriv` have a defined value in an imager, a transformation and a generic
  shader? Write one probe shader per type under `specs/059-light-globals-in-blocks/tools/probes/` that returns `Du(x)` of a varying value in its output
  colour, compile it with the starting `oshader` (the mask is not enforced yet) and, where `src/ri` can execute that shader type at all (grep
  `SLC_TRANSFORMATION`, `SLC_GENERIC` and the imager call in `src/ri` and `src/libshader/shading` for a caller), render it through
  `~/.claude/bin/cpujob s059-du-probe ...`. A type that cannot be executed, or whose derivative reads 0 for a varying input, stays excluded (the
  default). Record the decision per type in validation.md before T026 sets the masks.

### Implementation

- [ ] T021 [US2] Grammar (`src/libshader/compiler/rslo.y`): add start rules for `illuminate` and `solar` in the style of `rsloIlluminanceStartStatement`
  (`rslo.y:1880`, used at `1889` and `1903`) that record the keyword's file and line on the construct; delete the nine
  `rslo->requiredShaderContext |= ...` lines (`rslo.y:1885, 1925, 1940, 1953, 1968, 1982, 1995, 2007, 2020`: delete them first, line numbers shift after
  the new rules). `%expect 1` at `rslo.y:62` makes the build fail on a new conflict: that is the conflict check.
- [ ] T022 [US2] Remove the dead check: `CScriptContext::requiredShaderContext` (member and comment at `rslo.h:403-406`, seed at `rslo.cpp:796`, the test at
  `rslo.cpp:1512-1514`; under 043 it is the first statement of `prepareCode()`); keep `if (compileError != 0) return;` right after. Add
  `CScriptContext::errorAt(file, line, fmt, ...)` (set the location, call `error()`, restore it: it works with master's `error()` and with 043's diagnostic
  records alike); declaration in `rslo.h`, definition in `rslo.cpp` beside `error()`. Nothing else may read `requiredShaderContext`: grep before building.
- [ ] T023 [US2] Construct nodes (`src/libshader/compiler/expression.h:406,421`, `expression.cpp:2384,2448,2507,2539`): `CIlluminationLoop` carries the mask
  `SLC_SURFACE | SLC_VOLUME`, `CIlluminateSolar` carries `SLC_LIGHT` and the construct name from its begin opcode (`illuminate` or `solar`); both carry the
  keyword's file and line (T021) and a `contextReported` flag. In `getCode()`, only while `rslo->collectingVariables` (`rslo.h:376-379`), a node whose
  mask excludes `rslo->shaderType` reports once through `errorAt` with the messages of data-model section 3. Comment, once, that `illuminance` in a volume
  shader is an extension beyond RISpec 3.2 section 12.3 (FR-001).
- [ ] T024 [US2] Globals (FR-004, research R2): `rslo.cpp:1150, 1158, 1159` add `SLC_VOLUME` to `L`, `Cl`, `Ol`; in `CScriptContext::getVariable()`
  (`rslo.cpp:1262-1294`), when a scope-restricted global resolves while `shaderType == 0`, record (global name, file, line) on the nearest named function,
  walking `parent` past the `constantBlockName` and `constantLoopName` pseudo-functions; `class CFunction` (`rslo.h:231`) gets the record list and a
  `checked` flag. Reads in the shader body are still checked at parse time, unchanged.
- [ ] T025 [US2] Inlining checks (`expression.cpp`, `CFuncallExpression::getCode`, `1071-1130`): in the collection traversal, once per function, report each
  recorded read whose mask excludes `shaderType` with the read's own location, and each `extern` mapping that resolves to a global (`SLC_GLOBAL`) whose mask
  excludes it; the message is the existing `Variable "<name>" is not valid in this shader type`. A function never inlined is never checked; nested calls are
  covered by the recursion.
- [ ] T026 [US2] Masks (FR-023, research R13, ruling Q5): `rslo.cpp:842-856` `Du`, `Dv`, `Deriv` (all 15 overloads) add `SLC_LIGHT` (and imager,
  transformation or generic only if T020 said a derivative is defined there); `992-998` `ambient`, `clearlighting`, `diffuse` (two overloads), `specular`,
  `phong` become `SLC_SURFACE | SLC_VOLUME`, `specularbrdf` becomes 0 (it is registered with the three-argument form today: pass the mask explicitly and read the
  default of that overload in `addBuiltInFunction`, `rslo.cpp:~460`); `1032-1038` the seven `lightsource` overloads become `SLC_SURFACE | SLC_VOLUME`.
  Nothing else is touched. Do not regenerate `builtinTables.cpp`: it holds no masks (confirm with `LibShader_CompilerTableDrift` in T028).
- [ ] T027 [US2] Builtin check (`expression.cpp`, `CBuiltinExpression` constructor `1188` and `getCode` `1330`): record the call's file and line at construction
  (the location of the call while it is parsed); in `getCode()`, collection traversal only, when `prototype->compatibleShaders != 0` and the mask excludes
  `rslo->shaderType`, report once per node through `errorAt`: `Function "<name>" is valid only in <types> shaders, not in a <type> shader`. 0 means no
  restriction (`bake3d`, `texture3d`, DSO operands, the message-passing builtins). Share one helper that renders a mask as "surface and volume" with T023.
- [ ] T028 [US2] Build and go green: `~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t2-green ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure` and
  `~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure` (this includes `LibShader_CompilerTableDrift`,
  `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`, which must be green with no reference touched: this phase is front end only).
- [ ] T029 [US2] Mutation runs of the new test (each reverted after it, recorded in validation.md): (a) give `CIlluminationLoop` the all-types mask again: the
  construct refusals go red; (b) run the `CBuiltinExpression` check at parse time instead of in `getCode()`: the uncalled-header fixture goes red; (c) skip the
  `extern` mapping check: the `extern` fixture goes red. A mutation that stays green means the test cannot fail: fix the test.
- [ ] T030 [US2] FR-006 and FR-023 inventory with the new checks: `~/.claude/bin/cpujob s059-inv1 specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-phase2`,
  then `inventory.sh --compare build/start-tree/inventory build/inv-phase2`. Expected (SC-006, SC-012): 319 compiled, zero new refusals, zero changed bytes.
  Any refusal or any changed byte stops the work and is reported to the maintainer with the shader, the message and the line; nothing is relaxed to get
  green. Mutation run of the script itself: add the `refuse_surface_illuminate.sl` fixture to a scratch input list and see `--compare` report the new refusal.
- [ ] T031 [US2] Phase 2 architecture check: `~/.claude/bin/cpujob s059-arch2 ctest --test-dir build -L architecture --output-on-failure` (the compiler gains no
  include: `Compiler_IncludeBoundary`).
- [ ] T032 [US2] Stage this phase's files with `git add`, report (red evidence, mutation results, inventory numbers, the T020 decision) and stop. Remind the
  maintainer to commit.

**Checkpoint**: US2 and the compile half of US3 work; bytes unchanged.

---

## Phase 3: Emitter and IR passes (US6; FR-014 to FR-016, FR-020, FR-022, FR-024; SC-007, SC-011, SC-013)

**Purpose**: the JIT emitter stops skipping an `illuminance` it cannot resolve; ConstFold, LICM and CSE respect light loops, `gather` and the values a builtin
writes through an operand, through one shared list; ConstFold's `else` stops adding to the nesting depth (FR-025, ruling Q6). `brushedmetal` and `cel` move, and so may further shipped
shaders (the byte bound is measured, not assumed); each moved shader is justified one by one and its image stays byte-identical.

**Independent test**: `LibShader_LightLoopPasses` and `LibShader_IlluminationOperands` on hand-built modules; the inventory comparison attributes every moved
shader to a rule.

### Tests first (red on the starting code)

- [ ] T033 [US6] Create `src/libshader/tests/test_light_loop_passes.cpp` and register `LibShader_LightLoopPasses` (labels `libshader;compiler;unit`, TIMEOUT 60)
  in `src/libshader/tests/CMakeLists.txt`; it builds `IRModule`s by hand the way `test_gate_hardening.cpp` and `test_illumination_emitter.cpp` do and runs the
  public entry of each pass (`passes/passConstFold.h`, `passes/passCSE.h`, LICM being part of `CCSEPass`, `passCSE.cpp:283-295`). Scaffold and positive
  controls first, so the test cannot pass by disabling the passes: a constant outside any construct still folds, a pure expression repeated in one block is
  still merged, a loop-invariant pure expression with no operand writer in the loop is still hoisted.
- [ ] T034 [US6] ConstFold cases in the same file (FR-015, FR-022, FR-024; US6.1, 6.5, 6.6): (a) `x = 1; illuminance(P) { y = x * 2; x = 5; } z = x + 1;` keeps `y = x * 2`
  and `z = x + 1` as run-time operations, and the same with `illuminate` and with `solar` blocks; (b) a variable the construct does not assign still folds inside
  it; (c) `float d = 0; lightsource("x", d); if (d < 1)` keeps the comparison and `1 - d` keeps its subtraction, repeated for one more message builtin
  (`attribute`), for a `gatherHeader` value operand and for an `occlusion` value operand; (d) a value known before `gather` and reassigned in its body is not folded
  inside; a value assigned in the body or in the `gatherElse` part is not folded after `gatherEnd`; (e) a write through an operand inside a construct counts as assigned
  inside it.
- [ ] T035 [US6] LICM and CSE cases in the same file (FR-016; US6.2): a pure reader of a `lightsource()` destination declared outside the loop stays in the loop; CSE
  does not reuse an expression of that destination across the call; the same for a `gatherHeader` value operand.
- [ ] T036 [US6] ConstFold `else` cases in the same file (FR-025, SC-014, ruling Q6; the `else` is a boundary inside the same nesting level, it does not add to the depth): (f) `x = 1; if (c) { y = 2; } else { z = 3; } w = x + 1;`
  folds `w` after the `endif` (nothing inside writes `x`): **red on the starting code**, because the old rule leaves the depth one too high and treats `x` as control-flow assigned; the same with a nested
  `if`/`else`/`endif` inside the `if` branch (the depth is balanced after it), with `gather`/`gatherElse`/`gatherEnd` (`x` known before, written nowhere inside: folds after `gatherEnd`) and with a light construct
  followed by an `if`/`else`; (g) the "still never folds" half: `x = 1; if (c) { x = 2; } else { z = 3; } w = x + 1;` and the same with the write in the `else` branch (`if (c) { z = 3; } else { x = 2; }`) keep `w = x + 1`;
  `x = 1; if (c) { x = 5; } else { y = x + 1; }` does not fold `y` with either value of `x` (the flush at `else`). The (g) cases are **green on the starting code** (the old rule is strictly more conservative), so
  they cannot be red first: their red evidence is the mutation run of T050 (the fix applied with the flush at `else` or the `else`-assigned set dropped). Say so in validation.md; do not invent a red.
- [ ] T037 [P] [US6] Extend `src/libshader/tests/test_illumination_emitter.cpp` (existing `LibShader_IlluminationOperands`, no new registration): positive controls
  for the 3-, 4-, 5- and 6-operand `illuminance` forms (the four forms of `CIlluminationLoop::getCode`, `expression.cpp:2448-2500`); then an `illuminance` whose `P` operand
  does not resolve, one with 2 operands and one with 7: `emitLLVMBitcode()` returns false, writes no `.slo`, and the message names `illuminance` (US6.3, SC-007).
- [ ] T038 [US6] Red first: `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R 'LibShader_LightLoopPasses|LibShader_IlluminationOperands' --output-on-failure`. Expected red: T034 (a), (c), (d), (e),
  T035, the (f) cases of T036 (the starting `else` rule does not fold after the `endif`), and the three malformed-`illuminance` cases of T037 (the emitter skips them today); expected green: every positive control, T034 (b)
  and the (g) cases of T036 (a guard, not a red). Record in validation.md.

### Implementation, each step measured against the starting tree

- [ ] T039 [US6] Emitter (research R8, `src/libshader/compiler/llvmEmitter.cpp:1519-1522`): replace the `continue` of the malformed `illuminance` with the hard error
  `illuminate` and `solar` use (`return false`, a message naming `illuminance` and the operand that did not resolve, in the form of the category message at
  `1494-1499`: through `emitterMessage()` if T002 found 043 landed, else `fprintf(stderr, ...)`); accept only operand counts 3 to 6 and fail any other count before
  an operand is read. Only `illuminance`: the general silent skip of other builtins is GitHub #237 and stays as it is.
- [ ] T040 [US6] New `src/libshader/compiler/passes/irOutputs.h` and `irOutputs.cpp` (add to `src/libshader/compiler/CMakeLists.txt` next to `passes/passUniformLifting.cpp`,
  line ~43): `irOperandOutputs(const IRInstr &)` returns the tokens an instruction writes through an operand, by exactly the rule of
  `CUniformLiftingPass::collectGatherOutputs` (`passUniformLifting.cpp:66-113`): the message builtins (`surface`, `displacement`, `atmosphere`, `incident`, `opposite`,
  `attribute`, `option`, `rendererinfo`, `textureinfo`, `lightsource`) write their last operand when they have more than one; `gatherHeader` writes operands 6, 8, ...;
  `occlusion` and `indirectdiffuse` write operands 4, 6, .... Keep the comment's reasons (GitHub #55, #115, #209) next to the list.
- [ ] T041 [US6] Move `CUniformLiftingPass::collectGatherOutputs` (`passUniformLifting.cpp:66-113`, declaration `passUniformLifting.h:66`) onto `irOperandOutputs()`. The only
  task without a failing test first (guarded by unchanged bytes). `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, then
  `~/.claude/bin/cpujob s059-inv2 specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-t040` and `--compare build/start-tree/inventory build/inv-t040`: zero changed bytes.
- [ ] T042 [US6] LICM and CSE (research R10): `passCSE.cpp:283-295` `loopDefs` also takes `irOperandOutputs(instr)` of every instruction of the loop body (check the later
  `loopDefs.erase(copy.result)` near `passCSE.cpp:367` stays consistent); `passCSE.cpp:185-195` call `invalidateVar` for each operand-written output as well as for
  `instr.result`.
- [ ] T043 [US6] Build, then `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure` (T035 green, T034 still red), then the inventory
  as in T041 into `build/inv-t041`: expected zero changed bytes (research M5: no mis-hoisted reader in the 301 compiled `.rslo`; CSE: only a repeated pure expression of an
  operand-written destination can move). Any moved shader is listed with its cause before T051.
- [ ] T044 [US6] ConstFold `else` depth (FR-025, ruling Q6; `src/libshader/compiler/passes/passConstFold.cpp`): in the pre-scan (`303-309`) `if` and `forbegin` add 1 to the depth, `endif` and `forend` subtract 1, and `else` no
  longer adds anything (it is a boundary inside the same nesting level); in the sweep (`323-327`) `else` still flushes `cfAssignedVars` and still `continue`s. The pre-scan's set of variables assigned at depth > 0 then
  covers the `if` branch and the `else` branch alike (both sit at depth >= 1), and a variable written in neither is no longer treated as control-flow assigned after the `endif`. Keep `forbegin`/`forend`
  untouched.
- [ ] T045 [US6] Build, run `LibShader_LightLoopPasses` (T036 (f) and (g) green), then the inventory into `build/inv-t044` against `build/start-tree/inventory`. Shipped and test bytes can move further here: any shader whose code
  holds an `else` (research M5 gives no bound for this rule; it is **measured here and by `Shaders_BytesUnchanged`**, not assumed). List every moved shader with its `.rslo` text diff for T051; the moved shaders
  keep their images byte-identical (T052), because only constant folding changed.
- [ ] T046 [US6] ConstFold boundaries (research R9, `passes/passConstFold.cpp:283-326`), under the corrected rule of T044: in the pre-scan (`303-309`) and in the sweep's flush (`323-327`) add
  `illuminance`, `illuminate`, `solar` and `gather` to the depth-increasing set and `endilluminance`, `endilluminate`, `endsolar` and `gatherEnd` to the
  depth-decreasing set and the flush list; `gatherElse` follows the corrected `else` rule: it flushes and does not change the depth (it closes the hit branch and opens the miss branch inside the same
  nesting level); `gatherHeader` is not a boundary. `gather` and `gatherEnd` must stay balanced. Record the final rule in validation.md.
- [ ] T047 [US6] Build and run `LibShader_LightLoopPasses` (T034 (a), (b), (d) green), then the inventory into `build/inv-t046` and compare it with `build/inv-t044`: the shaders that move because of the light
  constructs and `gather` should lie inside research M5's bounds (the 27 shipped shaders whose code holds a light construct, the nine shaders that hold `gather`: five shipped, four test); anything outside
  stops the work and is reported. List each with its `.rslo` text diff against `build/start-tree/inventory` for T051.
- [ ] T048 [US6] ConstFold operand outputs (FR-022): in the pre-scan count each `irOperandOutputs(instr)` as assigned when the instruction is at depth > 0; in the sweep erase each
  of them from `constMap` at the writing instruction. The erase must come before the `if (!instr.hasResult()) continue;` at `passConstFold.cpp:327-328`, or an instruction without a result
  leaves its outputs known. `irOperandOutputs()` also lists values that are only read (`"maxdist"`-style operands, which `UniformLifting` includes on purpose): erasing them is
  conservative; measure that no shader other than the two of research M4 moves because of it, and report if one does.
- [ ] T049 [US6] Build and run the whole `LibShader_LightLoopPasses` and `LibShader_IlluminationOperands` green (every case, including T034 (c) and (e)), then the inventory into
  `build/inv-t045`. Expected moved set: `brushedmetal` and `cel` (`.rslo` and `.slo`) plus the sets of T045 and T047, nothing else for this rule (research M4: of 36 constant-initialized destinations in 319
  compiled shaders only theirs lost a read).
- [ ] T050 [US6] Mutation runs (each reverted, recorded): (a) remove the light constructs from the ConstFold boundary set: T034 (a) red; (b) remove the operand erase: T034 (c) red;
  (c) remove `gather` from the boundary set: T034 (d) red; (f) put the old `else` +1 back: the T036 (f) cases go red again; (g) make `else` not flush `cfAssignedVars`, or drop the `else`-branch
  assignments from the pre-scan set: the T036 (g) cases go red (this is the red evidence of the "still never folds" half); (d) restore the old `loopDefs`: T035 LICM case red; (e) remove the CSE invalidation of operand outputs: T035 CSE case red.
- [ ] T051 [US6] Before any reference is touched (FR-020): write in validation.md, for every shader that moved in T045, T047 and T049, one subsection with the `.rslo` text diff old to new,
  the pass rule that caused it (the `else` depth of T044, the light constructs and `gather` of T046, or the operand outputs of T048), and for `brushedmetal` and `cel` the folds that are no longer made (`nonspec < 1`, `nondiff < 1`, `1 - nonspec`, research M4) and the proof that
  the images do not change (the four `teapot-brushedmetal-*` scenes light it with lights that declare no `__nonspecular`, no scene uses `cel`). Every moved shader needs its justification and its identical image (T052). A moved shader outside the bounds
  of research M4 and M5 for the rules that have a bound (not the `else` rule, which is measured) stops the work: report, do not re-capture. Also check what else reads the compiled shaders of `build/shaders`: `Sloinfo_Output137`
  (`tests/shaders/test_sloinfo_output137.sh`, which never replaces a reference), `SloinfoGoldenOutput`, `ShaderMetadata_Shipped` (`tests/shading_system/CMakeLists.txt:112`, against
  `tests/shaders/references/sloinfo137`) and the used-parameters tables: if sloinfo's output for `brushedmetal` or `cel` moves (it lists parameters and metadata, so none is expected),
  it is a finding outside SC-011's re-capture list: report it to the maintainer and re-capture nothing.
- [ ] T052 [US6] Runtime guards: `~/.claude/bin/cpujob s059-sc ctest --test-dir build -L shading_contract -j4 --output-on-failure` and `-L shading_parity` and `-R brushedmetal`. A
  contract check that reads a refused destination (`cm_mm_real_msg_*`, `cm_nullobject*`, `cv_incident_probe`) and fails is a runtime finding to report to the maintainer, never a
  reason to re-capture (research M4 measured their reads as not folded today, so none is expected). Compare the four `teapot-brushedmetal-*` output images, and the output of every scene or test that names a shader that moved in T045, T047 or T049 (find them with `grep -rl <shader>` over `examples/`
  and `tests/` and the scene text of the `.cmake` files, then run those tests), byte for byte with `build/start-tree/outputs` (`compare_outputs.sh`): identical. A moved shader whose image differs is a finding: report it.
- [ ] T053 [US6] Re-capture the macOS references of every moved shader justified in T051 (at least `brushedmetal` and `cel`), with that reason, and nothing else: copy each freshly compiled `build/shaders/<name>.rslo`
  over `tests/shaders/references/<name>.rslo` (only where that file exists); update the lines of `src/libshader/tests/reference/macos/shaders.sha256` for the moved shaders' `.rslo` and `.slo` with
  `~/.claude/bin/cpujob s059-recapture cmake -DMODE=capture -DRECAPTURE=ON -DSHADER_DIR=build/shaders -DPROBE_DIR=build/tests/plugins/shadeop/shaders
  -DOSHADER=build/src/oshader/oshader -DWITH_SLO=ON -DREFERENCE_ROOT=src/libshader/tests/reference -DPLATFORM=macos -DWORK=build/shaders_bytes_recapture -P src/libshader/tests/check_shaders_bytes.cmake`
  (the option set of `Shaders_BytesUnchanged` in `src/libshader/tests/CMakeLists.txt:488-496`). `git diff --stat` must show exactly the moved shaders' reference files and lines, and no other.
  The Linux references are Phase 6 (T099).
- [ ] T054 [US6] `~/.claude/bin/cpujob s059-bytes ctest --test-dir build -R 'Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|SloinfoGoldenOutput|ShaderMetadata_Shipped' --output-on-failure` and
  `~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure`: green on macOS.
- [ ] T055 [US6] Phase 3 architecture check: `~/.claude/bin/cpujob s059-arch3 ctest --test-dir build -L architecture --output-on-failure`.
- [ ] T056 [US6] Stage this phase's files with `git add`, report (red evidence, the moved-shader list with its causes, the mutation results, the final `else` and `gatherElse` rule of T044 and T046) and stop. Remind the
  maintainer to commit.

**Checkpoint**: US6 done; every moved shader (`brushedmetal`, `cel` and whatever the `else` rule moved) justified, re-captured on macOS with its reason and its image byte-identical; nothing else moved.

---

## Phase 4: Runtime (US1, US4, US5; FR-007 to FR-010, FR-012, FR-013; SC-001, SC-003)

**Purpose**: a light starts with `Ol = 1`, each light's `Ol` is kept in a new `CShadedLight` field and seen by its `illuminance` pass, the atmosphere starts with the three globals at 0, and
the interpreter's category-with-cone `illuminance` honours its category. Phase 2 must be in: the probes read `L`, `Cl`, `Ol` in volume shaders.

**Independent test**: `ctest -L light_globals`: hand-computed pixels, three hiders, both formats and the mixed-format pair.

### Tests first (red on the starting code)

- [ ] T057 [P] [US1] Probe shaders in `tests/visual/shaders/lg_*.sl` (test-only; never under `shaders/`, so `Shaders_BytesUnchanged` gains no line), each with its closed-form expectation in its
  header comment: lights `lg_light_ol_a` (`Cl = (1,1,1)` scaled per instance, `Ol = (0.25, 0.5, 0.75)`), `lg_light_ol_unset` (sets no `Ol`), `lg_light_ol_b` (`Ol = (0.5, 0.25, 0.125)`),
  `lg_light_start` (folds its own start-of-run values into its output: `Cl = Cl + color(L) + Ol * 0.5`, so a stale `L` or `Cl` or an `Ol` of 0 shows; runs as a classic light, as an ambient
  light, and under `AreaLightSource`), the category lights in the pattern of `tests/visual/lightcategory-scenes.cmake` (`lightcategory_light.sl`, `lightcategory_light_a.sl`);
  surfaces `lg_surface_ol_sum` (`illuminance(P) { Ci += Cl * Ol; }`, each light weighted by a different power of two so a leak between lights changes the pixel), `lg_surface_start_probe`
  (`ambient()` after a classic light, and the illuminance sum), `lg_surface_cat_cone` (`illuminance("a", P, N, PI/2)`, `"-a"`, and the three unchanged forms); `lg_atmosphere_reads`
  (`Ci = color(0.5, 0.25, 0.125) + color(length(L), length(Cl), length(Ol))` read outside any block: the constant proves the atmosphere ran, so a skipped atmosphere is red too).
- [ ] T058 [P] [US1] Write `specs/059-light-globals-in-blocks/tools/gen_scenes.py` (the spec 056/057 generator pattern: `specs/056-volume-shader-segments/tools/gen_scenes.py`,
  `specs/057-area-light-geometry/tools/gen_scenes.py`): it writes `examples/rib/tests/lightglobals-*.rib` and a GENERATED `tests/visual/light-globals-probes.cmake`
  (`add_light_globals_probe(<scene> <x> <y> <tolerance> <value>...>`, tolerance 1e-6, an 8 x 8 float display, pixel 4,4, one thread). Every expected value is computed in the generator from the
  closed form, never captured from a render: for the three lights with `Cl` weights 1, 2, 4 the sum is (4.25, 3.5, 3.25) and a leaked `Ol` changes it; the unset light shows 1; `lg_light_start`
  gives 0.5; the category scenes give the one-light values. Scenes: per-light `Ol` on raytrace, reyes and zbuffer, each in `.rslo` and `.slo`; the mixed pairs (`.slo` light with `.rslo` surface and the
  reverse, selected with `Option`/`Attribute "shade" "shaderformat"`: gotcha 40 and GitHub #167 make the first format loaded for a shader name serve every later request in the process, so each
  scene uses a shader name in one format only; check first how an existing mixed-format scene selects the format of a `LightSource`, because `Attribute "shade" "shaderformat"` is a
  per-primitive attribute: if it does not reach lights, give that scene a `SHADERS` directory holding only the wanted format, which is also the more robust choice against #167); the ambient and area-bound `Ol`-start scenes; the atmosphere with and without the surface's lights; the category scenes.
- [ ] T059 [US1] New `tests/visual/light-globals-scenes.cmake`, included from `tests/visual/CMakeLists.txt` after `callsite-last-scenes.cmake` (line ~4490): compile each `lg_*.sl` to `.rslo` and (JIT)
  `.slo` into `${CMAKE_BINARY_DIR}/tests/visual/lightglobals/` with `CMake/CompileShader.cmake` (the `shadow-nolight-scenes.cmake` pattern), put that directory first on `SHADERS` for these tests only,
  include the generated probes and register `LightGlobals_*` tests with labels `visual;regression;shading_parity;light_globals` (plus `volume` and `arealight` where the scene belongs to them) and
  TIMEOUT 120, run through `test_pixel_probe` (`tests/visual/test_pixel_probe.cpp`).
- [ ] T060 [P] [US1] Extend `tests/shading_contract/case_area_light.cpp` (pushed `CShadedLight` entries are inspected at lines ~219, ~282 and ~439): for n in {1, 3, 16} every pushed entry's `savedOl` is 1 in
  every vertex and component and is not scaled by `V / (n p_A)` (FR-013); for a light that sets `Ol` the saved value is the one it set. Red by compile error (`CShadedLight` has no `savedOl`): record
  it with `~/.claude/bin/cpujob s059-t4-red-contract cmake --build build --target <the shading contract target of this case> -j4` (`test_shading_contract_area_light`, `tests/shading_contract/CMakeLists.txt:418`).
- [ ] T061 [US1] Red first for the probes: `~/.claude/bin/cpujob s059-t4-build cmake --build build --config Release -j4 -k` and `~/.claude/bin/cpujob s059-t4-red ctest --test-dir build -L light_globals --output-on-failure`.
  Expected red on the starting runtime: the per-light `Ol` sums (the surface reads 0), the `Ol`-start scenes (a light starts with `Ol` 0, and the interpreter's ambient light starts with the previous
  light's `L` and `Cl`), the atmosphere scenes (it reads the last light's values), the interpreter's category-with-cone scenes (every light contributes); expected green: the `.slo` category-with-cone
  scenes, the three unchanged category forms. Record each result in validation.md.

### Implementation

- [ ] T062 [US1] `Ol` = 1 before every light (research R4): `clearLightGlobals()` (`src/libshader/shading/shading.cpp:2058-2061`, a file-local inline) becomes a private static member of
  `CShadingContext` declared in `shading.h` (beside the other private statics, away from spec 035's blocks) and sets `Ol` to 1 after zeroing `L` and `Cl`; its calls at `iterateLights` (`2135`),
  `iterateBoundAreaLight` (`2217`, on the composite table, whose `Ol` entry is the receiver's buffer), `callAmbient` (`2316`) and `prepareAmbient` (`2533`) stay; add the missing fifth call in the
  interpreter's `runAmbientLights` macro (`src/libshader/shading/execute.cpp:~423-433`) inside its per-light loop before `light->illuminate(...)` (spec 035 overlap: keep its `inShadow` gate).
  The photon hider's own light runs stay as they are (gotcha 48).
- [ ] T063 [US1] The per-light field (research R3, FR-009): `CShadedLight` (`shading.h:106-114`) gains `float *savedOl` (3 floats per vertex; `NULL` for an ambient entry), documented in its comment;
  `savedState[2 + i]` does not move. Allocate it next to `savedState[0]` and `[1]` at the three save sites: `execute.cpp:71-77` (the `saveLighting` macro), `shading.cpp:2741`
  (`jitIlluminateEnd`) and `shading.cpp:2893` (`jitSolarEnd`); a recycled entry keeps its buffer (the recycled branch at `execute.cpp:65-68` copies only the `savedState` pointers: confirm the
  field survives). Set `savedOl = NULL` at the four ambient allocations, because `ralloc` does not zero: `execute.cpp:409-415`, `shading.cpp:2296-2299`, `shading.cpp:2516-2519`,
  `src/ri/hiders/photon.cpp:186-192`.
- [ ] T064 [US1] Save sites (FR-008): copy `varying[VARIABLE_OL]` (3 * numVertices floats) into `savedOl` next to the `Cl` save at `execute.cpp:81` (`saveLighting`, used by the `ILLUMINATEEND` and
  `SOLAREND` expressions at `shaderOpcodes.h:335, 485`), in `jitIlluminateEnd` (`shading.cpp:2710-~2780`) and in `jitSolarEnd` (`2864-~2945`). The area-light scaling at `shading.cpp:~2231`
  scales `savedState[1]` only and stays so (FR-013).
- [ ] T065 [US1] Copy-in sites (FR-008): the three identical `L`/`Cl` copy loops of `ILLUMINATION1EXPR_PRE` (`shaderOpcodes.h:46-85`), `ILLUMINATION2EXPR_PRE` (`100-141`) and `ENDILLUMINATIONEXPR_PRE`
  (`153-180`) become one macro that also copies `savedOl` into `varying[VARIABLE_OL]` for the points whose tag is 0, so the three cannot drift; the JIT side is `enterLight`
  (`shading.cpp:2945-~2975`). Not touched: `rsl_illuminance_setup`/`rsl_illuminance_next` (no caller: GitHub #275) and the `DIFFUSE`/`SPECULAR` macros.
- [ ] T066 [US4] The atmosphere (research R5, FR-010): factor the three `memset`s of `shade()` (`shading.cpp:1521-1525`) into `zeroLightGlobals()` and call it immediately before
  `libshader::groupExecute(*this, atmosphere, ...)` (`shading.cpp:~1600-1606`, inside `g.pathDepth == 0`). `lightsExecuted` is not reset (a cache hit restores each light's saved values on copy-in).
- [ ] T067 [US5] The interpreter's category with cone (FR-012, research R7): `DEFOPCODE(IlluminationCat2, ...)` at `shaderOpcodes.h:148` passes `ILLUMINATION_RUNLIGHTS`; make it
  `ILLUMINATION_RUNCATLIGHTS` as `IlluminationCat1` does (`shaderOpcodes.h:93`). Read `ILLUMINATION2EXPR_PRE` and `runCategoryLights(P, N, costheta, lightCat)` first to confirm the macro takes
  the cone variables the 6-operand form sets up.
- [ ] T068 [US1] Build and go green: `~/.claude/bin/cpujob s059-t4-build cmake --build build --config Release -j4`, `~/.claude/bin/cpujob s059-t4-green ctest --test-dir build -L light_globals -j4
  --output-on-failure` (SC-001, SC-003: each probe pixel equals its hand-computed value, identical from `.rslo` and `.slo`, on raytrace, reyes and zbuffer, and in both mixed pairs) and the contract
  case of T060 green.
- [ ] T069 [US1] Neighbouring behaviour unchanged: `~/.claude/bin/cpujob s059-t4-nb ctest --test-dir build -L 'shadow236|shading_parity|shading_contract|arealight|volume|shading_system' -j4 --output-on-failure`,
  plus the `lightcategory-*` and `lightsource-*` scenes (select by their test-name prefixes from `tests/visual/lightcategory-scenes.cmake` and `lightsource-scenes.cmake`) and `-R 'Photon|photon'`
  (one line of `photon.cpp` changed). The failing set is the starting tree's.
- [ ] T070 [P] [US1] Stale comments the change makes false: `tests/shading_parity/test_ol_wiring.cpp` (its header says `Ol` has no runtime consumer in either backend: rewrite it for the per-light `Ol`,
  keep its assertion, the `usedParameters` `PARAMETER_OL` bit, unchanged) and `src/libshader/shading/rslOps.h:281` ("Saves (L,Cl)": add `Ol`).
- [ ] T071 [US1] Phase 4 architecture check: `~/.claude/bin/cpujob s059-arch4 ctest --test-dir build -L architecture --output-on-failure` (the photon hider's use of `CShadedLight` is an existing Hiders to
  Shading edge).
- [ ] T072 [US1] Stage this phase's files with `git add`, report (red evidence, probe values, the neighbour runs) and stop. Remind the maintainer to commit.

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
  A probe that does not match its closed form is a finding about FR-011's assumption (research M2): stop and report it to the maintainer; do not change the runtime to fit it silently.

### Thread identity, interfaces, old `.slo`

- [ ] T077 [US3] Determinism sweep entries (SC-004): `gen_scenes.py` writes a `# BEGIN spec 059` ... `# END spec 059` block into `tests/visual/determinism-scenes.cmake`
  (`add_determinism_sweep(<name> examples/rib/tests/<name>.rib <name>.tif FLOAT)` per scene, after the spec 057 block that ends at `# END spec 057`), and the environment override of spec 057's block
  (`list(TRANSFORM ... REPLACE "^SHADERS=..." ...)` over the tests that match `^DeterminismSweep_lightglobals-`, with `${CMAKE_BINARY_DIR}/tests/visual/lightglobals` in front of `SHADERS`; the other 761
  entries are untouched). Count the new entries (N) and record 761 + N in validation.md.
- [ ] T078 [US3] **(long)** `~/.claude/bin/cpujob s059-sweep-new ctest --test-dir build -R 'DeterminismSweep_lightglobals-' -j2 --output-on-failure`: every new scene identical at one and four threads
  (SC-004); then `~/.claude/bin/cpujob s059-det ctest --test-dir build -L '^determinism$' -j2 --output-on-failure` (the default set of 169 is unchanged). A thread-count difference in a new
  scene is a runtime finding: report it.
- [ ] T079 [US3] FR-021 and SC-009 evidence: (a) `kRendererServicesVersion` and the `RSLO_FORMAT_*` and `SLO_FORMAT_MINOR*` values equal the ones recorded in T006 (`git diff 36988670 --stat` shows none of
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

- [ ] T084 **Pause for the maintainer's merge.** The maintainer runs the merge of master into the branch (agents never merge); this is the first step of the phase, because the CLAUDE.md edit of T100 must
  land on the current CLAUDE.md. Do nothing until the merge has been run, then record `git log --oneline -1 master`, the merge-base and whether the merge left conflicts (`git status`, `git diff --name-only --diff-filter=U`).
- [ ] T085 Resolve any merge conflicts, in this worktree only, and report each resolution to the coordinator (file, hunk, which side was kept or how the two were combined, and why); stage the resolved files with `git add` and
  commit nothing (the maintainer commits the merge). The expected spots are in the overlap table of research.md: `rslo.cpp` (the dead check, or 043's `prepareCode()`), `llvmEmitter.cpp` (043's `emitterMessage()`:
  the `illuminance` message must use it), `execute.cpp` `runAmbientLights` (035's gate: keep it and keep T061's `clearLightGlobals()` call inside the per-light loop), `shading.cpp`/`shading.h` near `clearLightGlobals`
  and the ambient entries, `src/libshader/tests/CMakeLists.txt` (target renames), the documents. After a conflict-free or resolved merge, re-run T002's look (has 043 or 035 landed?) and adapt the choices
  it governs. A resolution that changes behaviour, or a conflict you cannot resolve without a decision, is reported and waits for the maintainer.
- [ ] T086 Re-base the comparison on the merged tree. If master moved past `36988670` (T001): list what changed under `src/libshader`, `src/ri/hiders`, `tests/visual`, `tests/shading_contract`; the baseline of T010 to T012 predates
  the merge, so master's own changes would otherwise be mistaken for this spec's. Build the master side of the merge (the first parent: `git rev-parse HEAD^1` if the merge is committed, else master's tip) into a scratch tree
  under `build/base-merged/` (`git archive <rev>` exported into `build/base-merged-src/`, configured with the same vcpkg environment, `~/.claude/bin/cpujob s059-base-build cmake --build build/base-merged -j4`, **long**,
  background) and repeat T006 (starting compiler, shaders, `op_*` list), T009 (inventory), T010 and T011 (everyday run and its output manifest) and T012 (sweep) against it, into `build/base-merged-results/`. Every
  later comparison of this phase (T088 to T091, T093) uses these results instead of `build/start-tree/`. If master has not moved, say so and keep the baseline of Phase 1.
- [ ] T087 Rebuild and run the compiler and runtime unit tests: `~/.claude/bin/cpujob s059-final-build cmake --build build --config Release -j4`, `~/.claude/bin/cpujob s059-final-lib ctest --test-dir build -L libshader -j4
  --output-on-failure`, `~/.claude/bin/cpujob s059-final-lg ctest --test-dir build -L light_globals -j4 --output-on-failure`.
- [ ] T088 FR-006 and FR-023 inventory on the final tree, before the checks are called final: `~/.claude/bin/cpujob s059-inv-final specs/059-light-globals-in-blocks/tools/inventory.sh --out build/inv-final`, `--compare
  build/start-tree/inventory build/inv-final`: 319 compile, zero new refusals, the only moved shaders `brushedmetal` and `cel` plus the T047 set already justified in T051.
- [ ] T089 **(long)** The everyday run: `~/.claude/bin/cpujob s059-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure > build/final-everyday.log 2>&1` in the background.
  The failing set equals T010's, with the spec's new tests passing.
- [ ] T090 FR-018 and SC-005 byte comparison: `compare_outputs.sh build/start-tree/outputs.sha256 <the output directories of T011>`: every image and data file of the everyday run is byte-identical to the
  starting tree's, apart from the files only spec 059's new scenes write. List every difference with its cause; none is accepted without the maintainer's approval.
- [ ] T091 **(long)** The sweep: `~/.claude/bin/cpujob s059-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure > build/final-sweep.log 2>&1` in the background; compare with
  `build/start-tree/baseline-sweep.log` entry by entry (the 761 entries equal, plus the N new ones passing).
- [ ] T092 `~/.claude/bin/cpujob s059-arch6 ctest --test-dir build -L architecture --output-on-failure`, and `git diff --stat 36988670 -- tests/architecture` is empty (allowlist and metrics unchanged, SC-008).
- [ ] T093 Audit for SC-008 and FR-020: `git diff 36988670 -- tests src/libshader/tests` read for a widened threshold, a `DISABLED` property, a removed or relabelled test, or a reference other than those of the moved shaders justified in T051 (and their Linux lines of T099). Record the result in validation.md.
- [ ] T094 Linux sync (SC-010): copy `specs/057-area-light-geometry/tools/sync_linux.sh` to `specs/059-light-globals-in-blocks/tools/sync_linux.sh` with `R=/home/juvenal/Projects/Development/CLI/openrender-059` (and
  its `case` guards pointing at the 059 tree), keep its refusal of every other tree, and in zsh write host-path pairs as `${H}:path`. The coordinator confirms the host and the tree; Maestri is the fallback.
  Run it and check its `sha256sum -c`.
- [ ] T095 **(long)** Linux build on Ubuntu 24.04, GCC 13, `-Werror`, through a remote `~/.claude/bin/cpujob s059-linux-build cmake --build build -j2` (one chain at a time on the host; a timeout is re-run
  alone). Any new GCC 13 warning (array-bounds, sign-compare, `-Wnull-dereference` near `llvmEmitter.cpp`: see gotcha 4a and the LLVM header notes) is fixed in the source, never suppressed.
- [ ] T096 **(long)** Linux baseline failing set of the starting tree, built here and not asked for: the plan and quickstart give no source for it. On the Linux host, in a tree of its own for this purpose
  (`R=/home/juvenal/Projects/Development/CLI/openrender-059-base`, never one of `openrender`, `cellar`, `shrimp`, `openrender-029`, `openrender-038` or another spec's tree; refuse to run against anything else),
  put a clean export of master `36988670` (`git archive 36988670` piped over ssh into `R`; not the working tree, so no spec 059 file is in it), following the GCC 13 `-Werror` validation pattern: in zsh write every
  host-path pair as `"${H}:path"` (`$H:path` applies the `:P` modifier, copies locally and exits 0), and verify the copy on the remote side (a sha256 manifest of the export made here, copied over and checked with
  `sha256sum -c` on the host; a copy that reports success is not evidence). Configure and build with the host's environment as the last Linux validation did, then
  `ssh ... '~/.claude/bin/cpujob s059-base-build cmake --build build -j2'` and `... 'cpujob s059-base-full ctest --test-dir build -LE "determinism-sweep|gi_determinism_long" -j2 --output-on-failure'`, then the sweep
  (`-L '^determinism-sweep$' -j2`, about 26 minutes), one chain at a time on the host, a timeout re-run alone. Record the failing sets in validation.md (known: GitHub #45 `TextureTile_RenderByteIdentical`). If
  master moved (T086) the base is the master side of the merge instead of `36988670`: state which.
- [ ] T097 **(long)** Linux everyday run and sweep, remote, `-j2`, one after the other: `~/.claude/bin/cpujob s059-linux-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j2 --output-on-failure`, then
  `~/.claude/bin/cpujob s059-linux-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure` (about 26 minutes). The failing set equals T096's (the Linux baseline just recorded).
- [ ] T098 Linux light-globals and architecture: `-L light_globals`, `-L volume`, `-L arealight` and `-L architecture` on the Linux tree: green.
- [ ] T099 Linux references (SC-011): on the Linux tree, `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` for `brushedmetal`, `cel` and every other shader justified in T051: the `.rslo` text is the same as macOS's new reference (the
  references are the same files); the `.slo` bitcode follows the LLVM version, so write `src/libshader/tests/reference/linux/shaders.sha256` lines only where the Linux result differs from macOS's
  new line, with  new line, with `check_shaders_bytes.cmake -DMODE=capture-differences -DPLATFORM=linux` through the remote cpujob, with the reason of T051 recorded in validation.md. Bring the file back by `scp`/`rsync`; no
  other Linux line moves.
- [ ] T100 CLAUDE.md edit (only after T084's merge, and only in this worktree): extend **gotcha 48** (do not add a gotcha) with: `Ol` = 1 before each light at the five run sites; `Ol` kept per light
  (`CShadedLight::savedOl`, parameter layout untouched) and copied in on that light's `illuminance` pass; the atmosphere zeroing; volume `illuminance` as an extension beyond RISpec 3.2 section 12.3, with the
  measured cone-form behaviour of FR-011 (an Interior or Exterior step has `N` = 0: a cone below pi/2 selects no light, `PI/2` in single precision selects every light; an Atmosphere has the surface's `N`;
  `illuminance(P)` is the recommended form); the state after a light loop as it is (ruling Q3); the construct check and the builtin-mask check at code generation (and what they do not check: nesting,
  use outside a block, GitHub #271); ConstFold's operand-output and `gather` rules and `irOperandOutputs()`. Correct **gotcha 46** (the sentence at `CLAUDE.md:~1097` about the `al_surface_*` receivers and
  GitHub #126) and the `Recent Changes` 057 bullet (`CLAUDE.md:~1228`, "Open and untouched: GitHub #126") so that neither describes #126 as open (state: closed on GitHub; does not reproduce, research M1).
  Check gotchas 12, 23, 28 and 36 for any sentence the change makes false (candidates: gotcha 12's paragraph on the `.slo` category honoured since GitHub #200, which the interpreter now matches; gotcha 36's
  list of what a volume step zeroes, now that it may contain an `illuminance`) and correct only those. Add a spec 059 entry to `Recent Changes` and `Active Technologies` in the style of the 057 ones (a
  convention, not an FR-017 line). Never edit CLAUDE.md in the main checkout.
- [ ] T101 Announce the CLAUDE.md edit: write a 3 to 5 line announcement in validation.md (gotcha 48 extended, gotcha 46 and the 057 Recent Changes line corrected, a 059 entry added; whoever of 035 and 043
  merges second rebases the prose) and hand it to the coordinator to send to the other sessions; the agent cannot message them.
- [ ] T102 [P] `DEVNOTES.md`: add the spec 059 row (what changed, the two moved references, no interface step); correct the spec 057 row (`DEVNOTES.md:37`, "Open and untouched: GitHub #126"); mark the open
  item "`illuminance("category", P, axis, angle)` silently ignores its category in the interpreter" (`DEVNOTES.md:~154`) as done by 059; correct the open item "The JIT emitter never lowers the 3- and 4-operand
  `illuminance` forms" (`DEVNOTES.md:~173`) as research M1 measured (GitHub #126 no longer reproduces; the emitter lowers every form and fails loudly for a malformed one since 059); update the determinism sweep
  entry count to 761 + N.
- [ ] T103 [P] `DEVNOTES_DETAILS/OSHADER_UPDATES.md`: the construct check at code generation, the volume extension, global scope checked at inlining, the builtin shader-type masks (the table of research R13 as
  accepted), ConstFold's light-loop, `gather` and operand-output rules, `irOperandOutputs()`, the emitter's error for a malformed `illuminance`, and the shaders whose bytes moved with the reason.
- [ ] T104 [P] `NEWS.md` (`## Unreleased`): new compile errors for a misplaced `illuminance`, `illuminate`, `solar` or builtin and for a function reading a global its shader type does not have; `Ol` opaque by
  default and per light; the atmosphere starts with `L`, `Cl`, `Ol` at 0; `illuminance` in volume shaders as an extension; the interpreter's `illuminance(category, P, axis, angle)` honours its category;
  `brushedmetal` and `cel` now honour a light's `__nonspecular` and `__nondiffuse` (visible only with lights that declare them).
- [ ] T105 [P] `DEVNOTES_DETAILS/RISPEC_GAPS.md`: an entry for volume `illuminance` as an extension beyond RISpec 3.2 section 12.3, and any existing entry on `illuminance`, `Ol` or the category rule that the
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
  (`irOutputs`) precedes T041, T042, T048. T048 comes after T046 so each inventory attributes its moved shaders to one rule. T036 (the `else` cases) precedes T044 (the `else` depth), which precedes T046 (the boundaries) so each inventory attributes its moved shaders to one rule; T051 (justifications) precedes T053 (re-capture). T062 to T067 precede T068.
  T074 extends T058's generator; T077 needs T074.
- **Phase 6**: T084 first (the merge, by the maintainer), then T085 (conflicts), T086 (the re-based comparison) and T087; T100 only after T084; T099 after T095.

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
| FR-016 (CSE and LICM count operand outputs) | T035, T040, T042, T043, T050 |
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

No FR and no SC is left without a task.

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
