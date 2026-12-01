# Validation: spec 059, L, Cl and Ol in light blocks

Evidence file kept by the implement stage. Sections are filled by the task that produces the evidence; an empty section says which task fills it.

## 1. Base and overlap state

### Base (T001, 2026-11-26)

- `git merge-base --is-ancestor eab9a00b HEAD`: exit 0 (HEAD `2d8f9111` descends from the merge `eab9a00b`).
- `eab9a00b` first parent `3aa27a0d`, second parent `1e4c5b47` (master's tip, which holds spec 035 and the #234 fix).
- `git diff --stat 1e4c5b47 HEAD -- . ':(exclude)specs/059-light-globals-in-blocks' ':(exclude).specify/feature.json'`: empty (the branch is master plus the 059 artifacts).
- `git rev-parse master`: `1e4c5b47030b331c2cb8aa074ea298a66496a24c`, the same commit: master has not moved past the base.

The starting tree of every comparison is this branch's tree before the first spec 059 production edit.

### Overlap state (T002, 2026-11-26)

- Spec 035's gate is in the tree: `lightingGateClosed` appears in `src/libshader/shading/execute.cpp` (1: the ambient macro at `:423`), `shading.cpp` (5) and `shading.h` (2). T062 follows the overlap note as written.
- Spec 043 is **not in the tree**: `emitterMessage` has 0 hits in `src/libshader/compiler/llvmEmitter.cpp`, `prepareCode` has 0 hits in `src/libshader/compiler/rslo.cpp`, and `CScriptContext::generateCode(const char *)` is still the entry (`rslo.cpp:1507`). The compiler library target is still `libshader_compiler` (`src/libshader/compiler/CMakeLists.txt:3`).
- Spec 043's branch `043-compiler-library` exists (worktree `openrender-worktrees/043-compiler-library`, tip `0daa6596`) and is in flight, not merged: `git log --oneline master..043-compiler-library` lists 8 commits (the rename to `libRSLCompile`, the C API, `oshader` as a front end over `RSLCompile.h`, ...). Read-only look at that branch: `prepareCode` is in its `rslo.cpp`/`rslo.h` (3 and 1 hits) and `emitterMessage` has 16 hits in its `llvmEmitter.cpp`, so the shapes the overlap note describes exist there.
- Choice for T022, T039 and T062 (the expected case of the overlap note): use this tree's shapes (`generateCode()`, `fprintf(stderr, ...)` in the emitter, the library name `libshader_compiler`; the old names resolve as aliases once 043 lands). Nothing was edited in the other worktree.

### Starting-tree build (T005)

`~/.claude/bin/cpujob s059-build0 cmake --build build --config Release -j4`, log `build/start-tree-build.log`: exit 0, no compile error (only the linker's duplicate-library warning for the vcpkg LLVM archives); 137 `.rslo` and 137 `.slo` in `build/shaders/`. This build is the starting tree's (no spec 059 production file changed).

### Starting-tree artifacts (T006)

Kept in `build/start-tree/` (gitignored with `build/`): the 137 `.rslo` and 137 `.slo` of `build/shaders/`; `oshader` (copy of `build/src/oshader/oshader`, sha256 prefix `85b9c57e45d8b642`, the red-first compiler of T019 and T075 and the old-`.slo` compiler of T080); `op_symbols.txt`, the sorted exported `op_*` and `rsl_*` symbols of `build/src/libshader/shading/libRSLRuntime.1.0.0.dylib` (`nm -gU`, leading underscore stripped, 261 symbols).

**Correction to T006 (found at Phase 2, T030).** The first `build/start-tree/oshader` was only a copy of the executable: `oshader` links `libshader_compiler`, `libRIBShadeop` and `libRIBCommon` as shared libraries through `@rpath` entries that point into `build/src/...`, so after the first compiler edit it would have run the *new* compiler (and macOS killed it with signal 9 once those libraries were rebuilt). It is now hermetic: the three libraries were rebuilt once from the unmodified compiler sources (the five compiler files reverted for that build, then restored), copied to `build/start-tree/lib/` with their `@loader_path` rpaths, `build/start-tree/oshader` points at `@executable_path/lib` and everything is re-signed ad hoc. Checked: it still compiles `refuse_surface_illuminate.sl` (the starting compiler's silent acceptance), and its `matte.rslo` is byte-identical to `build/start-tree/matte.rslo`. T009's baseline inventory was taken before any edit, so it stands. Phase 2's red evidence (T019) ran the unmodified `build/src/oshader/oshader` and libraries, so it stands too. Later tasks that run the starting compiler (T019 of Phase 3, T075, T080) use this hermetic copy.

## 2. Clang-format status of the edit list (T004)

Run on the HEAD version of each file: `git show HEAD:<file> | clang-format --assume-filename=<file> --style=file:.clang-format --dry-run [-Werror]` (clang-format 23.1.6, the repo's `.clang-format`). "Warnings" is the count of `warning:` lines clang-format prints (one per replacement), a size indicator only.

| File | Status | Warnings | Rule for the edit |
|------|--------|---------:|-------------------|
| `src/libshader/compiler/rslo.y` | not formatted by clang-format | n/a | edit by hand in its own style |
| `src/libshader/compiler/rslo.h` | clean | 0 | may be formatted |
| `src/libshader/compiler/rslo.cpp` | clean | 0 | may be formatted |
| `src/libshader/compiler/expression.h` | clean | 0 | may be formatted |
| `src/libshader/compiler/expression.cpp` | clean | 0 | may be formatted |
| `src/libshader/compiler/llvmEmitter.cpp` | NOT clean | 5 | edit by hand, never reformat |
| `src/libshader/compiler/CMakeLists.txt` | n/a | n/a | |
| `src/libshader/compiler/passes/passConstFold.cpp` | clean | 0 | may be formatted |
| `src/libshader/compiler/passes/passCSE.cpp` | clean | 0 | may be formatted |
| `src/libshader/compiler/passes/passUniformLifting.cpp` | NOT clean | 11 | edit by hand, never reformat |
| `src/libshader/compiler/passes/passUniformLifting.h` | clean | 0 | may be formatted |
| `src/libshader/shading/shading.h` | NOT clean | 105 | edit by hand, never reformat |
| `src/libshader/shading/shading.cpp` | NOT clean | 116 | edit by hand, never reformat |
| `src/libshader/shading/execute.cpp` | NOT clean | 66 | edit by hand, never reformat |
| `src/libshader/shading/shaderOpcodes.h` | NOT clean | 113 | edit by hand, never reformat |
| `src/libshader/shading/rslOps.h` | NOT clean | 53 | edit by hand, never reformat |
| `src/ri/hiders/photon.cpp` | NOT clean | 2 | edit by hand, never reformat |
| `src/libshader/tests/test_illumination_emitter.cpp` | clean | 0 | may be formatted |
| `tests/shading_contract/case_area_light.cpp` | NOT clean | 28 | edit by hand, never reformat |
| `tests/shading_parity/test_ol_wiring.cpp` | clean | 0 | may be formatted |

New files of the spec (tests, fixtures, probes) are written clang-format clean when they are C++; this table covers only existing files.

## 3. Starting failing sets (T010, T012, Linux)

Starting tree (the merged tree at the base, built by T005), macOS:

- **Everyday run** (T010): `~/.claude/bin/cpujob s059-baseline ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure`, log `build/start-tree/baseline-everyday.log`: `100% tests passed, 0 tests failed out of 2106`, 301.96 s, exit 0. **The failing set is empty.** One test is reported as not run: `2885 - LibShader_Format_rslo_lower_minor (Skipped)` (the skip is the test's own, not a failure). The run includes `-L architecture`: `architecture = 42.73 sec*proc (45 tests)`, all 45 passed.
- **Determinism sweep** (T012): `~/.claude/bin/cpujob s059-sweep0 ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure`, log `build/start-tree/baseline-sweep.log`: `100% tests passed out of 785`, 610.76 s, exit 0. **The entry count is 785 (the figure CLAUDE.md states) and the failing set is empty.**
- Linux: section 15 (the baseline at master `f2239f76`: the failing set is `TextureTile_RenderByteIdentical`, GitHub #45, in the everyday run; the sweep 847 of 847).

## 4. Red evidence per phase

### Phase 2 (T019): `LibShader_LightGlobalsScope` on the starting compiler

Starting compiler: `src/libshader/compiler` unmodified (`build/src/oshader/oshader` is byte-identical to `build/start-tree/oshader`, checked with `cmp`). Build: `~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4` (exit 0, no warning); run: `~/.claude/bin/cpujob s059-t2-red ctest --test-dir build -R LibShader_LightGlobalsScope --output-on-failure`, output in `build/t2-red.log`: `0% tests passed, 1 tests failed out of 1`, test output `59 passed, 130 failed` (each fixture is compiled to `.rslo` and with `--jit`, and each refusal makes up to five assertions, so one red fixture counts several `FAIL` lines).

**Red: 15 fixtures, both formats.**

| Fixture | What the starting compiler does | Why |
|---------|---------------------------------|-----|
| `refuse_surface_illuminate.sl` (4), `refuse_surface_solar.sl` (4), `refuse_displacement_illuminance.sl` (5), `refuse_light_illuminance.sl` (4), `refuse_volume_illuminate.sl` (4), `refuse_imager_illuminance.sl` (4) | compiles, exit 0, output written, no message | the construct check (`requiredShaderContext`, `rslo.cpp:1512`) is dead code: the six constructs compile in the wrong shader type (SC-002's five and US2.2's imager) |
| `displacement_calls_illuminance_twice.sl` (6) | compiles, no message | same dead check; the one-error rule cannot hold either |
| `displacement_calls_read_L_direct.sl` and `displacement_calls_read_L_extern.sl` (`read_L_direct.slh(4)`, `read_L_extern.slh(4)`) | compile, no message | a global read inside a function is checked only while `shaderType != 0`, which is never the case while a function is parsed (FR-004, FR-005) |
| `displacement_calls_diffuse.sl` (4), `displacement_calls_lightsource.sl` (5), `light_calls_ambient.sl` (4) | compile, no message | `diffuse`, `lightsource` and `ambient` masks are stored in `compatibleShaders` and never read (FR-023); `lightsource` is registered with 0 and `ambient` with surface only, so the corrected masks do not exist yet either |
| `volume_illuminance_interior.sl`, `_exterior.sl`, `_atmosphere.sl` | refused, exit 255, 6 errors each: `Variable "Cl" is not valid in this shader type`, `Identifier "Cl" is not found`, the same for `L`, `Function "length" is not found`, `Confused by earlier errors` | `L`, `Cl`, `Ol` are not visible in a volume shader today (FR-004, US3.1); this is also what `build/start-tree/oshader` prints |

**Green on the starting compiler (positive controls and never-errors), 23 fixtures in both formats plus both byte pairs:** `surface_illuminance`, `light_illuminate`, `light_solar`; `surface_with_unused_header` and `surface_control` (and their bytes are equal in `.rslo` and `.slo`, as are `displacement_with_unused_diffuse` and `displacement_diffuse_control`: an uncalled function leaves no byte today and must keep leaving none); `surface_calls_read_L_direct` and `_extern`; `displacement_includes_unused_read_L_direct` and `_extern`; `surface_reads_globals_outside_block` (no diagnostic line at all); the four `surface_loc_illum_*` and `surface_standard`; `displacement_calls_bake3d`, `_texture3d`, `_attribute` (mask 0); `displacement_calls_Du` (unchanged mask). **`light_calls_Du`, `light_calls_specularbrdf` and `volume_calls_diffuse` are also green today, because the masks are not enforced at all: they are the controls that the corrected masks of T026 must keep accepting (a driver that enforces the old masks fails them), not red cases.**

The test checks, per refusal: a non-zero exit status, no output file, exactly one line with ` Error: `, the message text and the `file(line)` as a whole path component. (`refuse_imager_illuminance.sl` pins the message head `"illuminance" is valid only in surface and volume shaders, not in a` and the words `imager shader`, leaving the article to the implementation; the `extern` header keeps the declaration and the read on one line, `read_L_extern.slh(4)`, so either location the implementation reports passes.)

## 5. Inventory numbers (T009, T030, T054, T088)

Tool: `specs/059-light-globals-in-blocks/tools/inventory.sh` (T007; see section 12 for its usage and its small-input tests).

- Exclusion (recorded as T007 requires): the inventory skips `src/libshader/tests/fixtures/light_globals/` (the T014 to T017 fixtures: several are refused on purpose and `LibShader_LightGlobalsScope` owns their expectations).
- DSO paths: `tests/plugins/shadeop/probe.sl` (`missing_exec` and `has_exec`), `probe_two.sl` (`legacy`) and `probe_args.sl`, `probe_void.sl`, `probe_init.sl` (`jit`) get their `-I` directories from `<root>/build/tests/plugins/shadeop`, as `tests/plugins/shadeop/CMakeLists.txt` gives them. With those directories present all five compile (a 5-file scratch test confirmed it, `.rslo` and `.slo`), so the starting-tree count is 337 of 337 and not the 332 of 337 that T009 expects, when `build/tests/plugins/shadeop/{missing_exec,has_exec,legacy,jit}` hold their `.dsply` modules. With the directories absent the five do not compile and the count is 332 (pass `--dso-dir` at a missing path to reproduce that). The run prints which case applies.

T009 decision (coordinator, 2026-11-26): use the DSO directory, so the five probes compile and the expected count is 337 of 337 (both formats), not 332: the 332 of the task text counted the five `probe*.sl` that cannot compile without their `-I` DSO directories, and the task allows "(or do with it)". Command: `~/.claude/bin/cpujob s059-inv0 specs/059-light-globals-in-blocks/tools/inventory.sh --oshader build/start-tree/oshader --out build/start-tree/inventory --dso-dir build/tests/plugins/shadeop` (run from the worktree root; `--dso-dir` is also the default).

Numbers:

- T009 (starting tree, `build/start-tree/oshader`, with the shadeop DSO directories): `inventory: 337 sources, 337 compile to .rslo, 337 to .slo`, exit 0 (log `build/start-tree/inventory.log`, index `build/start-tree/inventory/index.tsv`). The 337 sources are the 137 under `shaders/` and the 200 under `tests/` (none under `src/` or `examples/`, the `light_globals` fixture directory being skipped and not yet existing). The task text expected 332 of 337; the difference is exactly the five `tests/plugins/shadeop/probe*.sl`, which compile here because their DSO directories (`build/tests/plugins/shadeop/{missing_exec,has_exec,legacy,jit}`) are on the `-I` path, as the shadeop CMakeLists gives them, and which do not compile without them. Research R13's 319 of 324 is the plan-stage count (nine `tests/closures/shaders/cl_*.sl` and four `tests/visual/shaders/dlo_uv_*.sl` are the 13 more).
- T030 (Phase 2, the new checks and the corrected masks; `~/.claude/bin/cpujob s059-inv1 inventory.sh --out build/inv-phase2 --dso-dir build/tests/plugins/shadeop`, log `build/inv-phase2.log`): `inventory: 337 sources, 337 compile to .rslo, 337 to .slo`, exit 0. `inventory.sh --compare build/start-tree/inventory build/inv-phase2`: `differences: 0`, exit 0: **no shader is newly refused and no `.rslo` or `.slo` byte changed** (the fixtures directory is skipped, so the volume fixtures are not in either index; they are covered by `LibShader_LightGlobalsScope`). The research R13 prediction (none of the shipped and test shaders refused with the corrected masks) holds on the merged tree.
- Mutation run of the script itself: a scratch root holding `refuse_surface_illuminate.sl` and `refuse_displacement_illuminance.sl` (plus two shipped shaders) was inventoried with the hermetic starting compiler (4 of 4 compile) and with the new one (2 of 4); `--compare` printed `REFUSED` for both fixtures in `.rslo` and `.slo`, `differences: 4`, exit 1. (This run also found that a relative `--oshader` was resolved after the script entered the root; it is now made absolute first.)
- T054 and T088: filled by those tasks.

## 6. Moved-shader justifications

Phase 3 (T051): the 47 shaders that move, each with its cause and the `.rslo` Code-section diff, starting tree to the tree after T048 (the `.slo` moves with it: same names, same cause). Causes: the 44 LICM shaders are, but five, pure reorders (the multiset of instructions is identical); the five with one or two swapped constant loads are LICM followed by CSE; `brushedmetal` and `cel` are the folds that are no longer made (research M4); `textureinfo_probe` is the CSE finding. The image of each is compared by T052, and no reference is re-captured before the maintainer has read this.

#### shaders/arealight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_4 intensity
 	mulvv  temporary_3 temporary_4 lightcolor
+	illuminate P N temporary_0 #!Label2
 	vuvector  temporary_2 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/brushedmetal.sl

- Cause: ConstFold: the light constructs and the operand-written destination (T046, T048). `nonspec` is the destination of `lightsource("__nonspecular", nonspec)` and was folded to its initial 0, so `nonspec < 1` was the constant 1 and `1 - nonspec` the constant 1: the shader ignored a light's `__nonspecular` in both formats (research M4). The comparison `flt temporary_11 nonspec temporary_12` and the subtraction `subff temporary_17 temporary_18 nonspec` are now computed at run time.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -38,3 +38,3 @@
 	vufloat  temporary_12 1
-	moveff  temporary_11 temporary_12
+	flt  temporary_11 nonspec temporary_12
 	if temporary_11 #!Label9
@@ -64,3 +64,3 @@
 	moveff  temporary_18 temporary_20
-	moveff  temporary_17 temporary_20
+	subff  temporary_17 temporary_18 nonspec
 	mulff  temporary_16 temporary_17 cos_theta_i
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/cel.sl

- Cause: ConstFold (T046, T048) and CSE (T042): `nonspec < 1`, `nondiff < 1` and `1 - nonspec`/`1 - nondiff` were folded to constants after `lightsource("__nonspecular", nonspec)` and `lightsource("__nondiffuse", nondiff)` (research M4) and are now computed at run time (`flt temporary_14 nondiff temporary_15`, `flt temporary_15 nonspec temporary_18`, `subff temporary_18 temporary_19 nondiff`, `subff temporary_19 temporary_20 nonspec`). CSE also stopped merging the literal `vufloat temporary_20 0` into `moveff temporary_20 nondiff` (and `temporary_26` into `nonspec`): the destination of the call is redefined by it, so a later load of the literal 0 is not a copy of it.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -23,7 +23,7 @@
 	vufloat  temporary_15 1
-	moveff  temporary_14 temporary_15
+	flt  temporary_14 nondiff temporary_15
 	if temporary_14 #!Label11
 	moveff  temporary_19 temporary_15
-	moveff  temporary_18 temporary_15
-	moveff  temporary_20 nondiff
+	subff  temporary_18 temporary_19 nondiff
+	vufloat  temporary_20 0
 	vufloat  temporary_21 0.1
@@ -59,3 +59,3 @@
 	vufloat  temporary_18 1
-	moveff  temporary_15 temporary_18
+	flt  temporary_15 nonspec temporary_18
 	if temporary_15 #!Label15
@@ -65,3 +65,3 @@
 	moveff  temporary_20 temporary_18
-	moveff  temporary_19 temporary_18
+	subff  temporary_19 temporary_20 nonspec
 	vufloat  temporary_22 0.72
@@ -70,3 +70,3 @@
 	vufloat  temporary_22 0.85499999999999998
-	moveff  temporary_26 nonspec
+	vufloat  temporary_26 0
 	dot  temporary_27 Nf H
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/clouds.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -4,2 +4,3 @@
 	moveff  i sum
+	vufloat  temporary_4 0.5
 	forbegin #!Label4 #!Label5 #!Label6
@@ -11,3 +12,2 @@
 	divff  temporary_1 temporary_2 freq
-	vufloat  temporary_4 0.5
 	vfromf  temporary_7 freq
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/convergence_arealight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,2 +1,3 @@
 #!Code:
+	vuvector  temporary_3 from
 	illuminate from #!Label2
@@ -4,3 +5,2 @@
 	vuvector  temporary_1 temporary_0
-	vuvector  temporary_3 from
 	transmission	("c=ppSfsfsf")  temporary_2 Ps temporary_3 "samples" samples "samplecone" samplecone "sampleBase" samplebase 0
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/dented.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -5,2 +5,3 @@
 	vufloat  i 0
+	vufloat  temporary_3 0.5
 	forbegin #!Label4 #!Label5 #!Label6
@@ -10,3 +11,2 @@
 	for temporary_0
-	vufloat  temporary_3 0.5
 	vfromf  temporary_6 size
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/distantlight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vfromf  temporary_1 0
-	solar temporary_0 temporary_1 #!Label2
 	vfromf  temporary_3 intensity
 	mulvv  temporary_2 temporary_3 lightcolor
+	solar temporary_0 temporary_1 #!Label2
 	vuvector  Cl temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/eroded.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -9,2 +9,3 @@
 	vufloat  i 0
+	vufloat  temporary_7 .5
 	forbegin #!Label4 #!Label5 #!Label6
@@ -15,3 +16,2 @@
 	vufloat  temporary_4 4.0
-	vufloat  temporary_7 .5
 	vfromf  temporary_9 size
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/finite.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_1 intensity
 	illuminate location #!Label2
-	vfromf  temporary_1 intensity
 	mulvv  temporary_0 temporary_1 lightcolor
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/granite.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -5,2 +5,4 @@
 	moveff  i sum
+	vufloat  temporary_3 .5
+	vufloat  temporary_8 4
 	forbegin #!Label4 #!Label5 #!Label6
@@ -10,4 +12,2 @@
 	for temporary_0
-	vufloat  temporary_3 .5
-	vufloat  temporary_8 4
 	mulff  temporary_7 temporary_8 freq
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/jit_nonspecular_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -4,4 +4,4 @@
 	vfromf  temporary_1 0
+	vfromf  temporary_2 intensity
 	solar temporary_0 temporary_1 #!Label2
-	vfromf  temporary_2 intensity
 	vuvector  Cl temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/jit_nonspecular_uniform_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,4 +3,4 @@
 	vfromf  temporary_1 0
+	vfromf  temporary_2 intensity
 	solar temporary_0 temporary_1 #!Label2
-	vfromf  temporary_2 intensity
 	vuvector  Cl temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/mtorDirectionalLight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -14,4 +14,4 @@
 	vfromf  temporary_2 0
+	vuvector  temporary_5 shadowcolor
 	solar direction temporary_2 #!Label8
-	vuvector  temporary_5 shadowcolor
 	vfromf  temporary_4 intensity
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/pointlight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_2 intensity
 	illuminate from #!Label2
-	vfromf  temporary_2 intensity
 	mulvv  temporary_0 temporary_2 lightcolor
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/rayarea.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
+	vufloat  temporary_6 intensity
 	illuminate P N temporary_0 #!Label2
 	visibility	("f=pp")  temporary_5 P Ps 0
-	vufloat  temporary_6 intensity
 	mulff  temporary_4 temporary_5 temporary_6
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/raydistant.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -4,2 +4,3 @@
 	vfromf  temporary_0 0
+	vfromf  temporary_4 intensity
 	solar dir temporary_0 #!Label2
@@ -7,3 +8,2 @@
 	transmission	("c=pp")  temporary_2 Ps temporary_3 0
-	vfromf  temporary_4 intensity
 	vuvector  temporary_3 temporary_4
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/raypoint.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,2 +1,3 @@
 #!Code:
+	vufloat  temporary_6 intensity
 	illuminate from #!Label2
@@ -4,3 +5,2 @@
 	visibility	("f=pp")  temporary_4 Ps temporary_5 0
-	vufloat  temporary_6 intensity
 	mulff  temporary_3 temporary_4 temporary_6
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/sampling_independence_probe.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -54,2 +54,3 @@
 	vufloat  temporary_2 3.141592654
+	vufloat  temporary_10 1
 	illuminance P Nf temporary_2 #!Label15 #!Label16 4
@@ -59,3 +60,2 @@
 	comp	("f=cf")  temporary_8 Cl temporary_9
-	vufloat  temporary_10 1
 	comp	("f=cf")  temporary_9 Cl temporary_10
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/sampling_instance_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,6 +3,6 @@
 	vfromf  temporary_0 0 0 temporary_1
+	vufloat  temporary_3 id
+	vufloat  temporary_4 0
 	illuminate temporary_0 #!Label2
 	random	("f=")  temporary_2 0
-	vufloat  temporary_3 id
-	vufloat  temporary_4 0
 	vfromf  Cl temporary_2 temporary_3 temporary_4
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/sampling_instance_probe.sl

- Cause: LICM (T042a, FR-026) with the CSE that follows it: the hoisted instruction is no longer in the block of an earlier identical constant load, so CSE no longer rewrites that load as a copy (`vufloat tN 1` and `moveff tM tN` swap places). The values are the same constants.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -5,2 +5,3 @@
 	vufloat  temporary_1 3.141592654
+	vufloat  temporary_9 1
 	illuminance P Nf temporary_1 #!Label3 #!Label4 0
@@ -16,3 +17,2 @@
 	vufloat  temporary_7 2.5
-	moveff  temporary_9 temporary_8
 	comp	("f=cf")  temporary_8 Cl temporary_9
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/shadowarea.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
+	vufloat  temporary_6 intensity
 	illuminate P N temporary_0 #!Label2
 	visibility	("f=pp")  temporary_5 Ps P 0
-	vufloat  temporary_6 intensity
 	mulff  temporary_4 temporary_5 temporary_6
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/shadowpoint.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -30,4 +30,4 @@
 	else #!Label17
+	vfromf  temporary_14 0 0 0
 	illuminate from #!Label20
-	vfromf  temporary_14 0 0 0
 	pfrom  temporary_0 "world" temporary_14
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/shadowspot.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -6,2 +6,3 @@
 	cos	("f=f")  cosinside temporary_1
+	vuvector  temporary_7 lightcolor
 	illuminate from axis coneangle #!Label4
@@ -31,3 +32,2 @@
 	vfromf  temporary_3 temporary_2
-	vuvector  temporary_7 lightcolor
 	mulvv  Cl temporary_3 temporary_7
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/solar0_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,5 +1,5 @@
 #!Code:
-	solar #!Label2
 	vfromf  temporary_1 intensity
 	mulvv  temporary_0 temporary_1 lightcolor
+	solar #!Label2
 	vuvector  Cl temporary_0
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/spherelight.sl

- Cause: LICM (T042a, FR-026) with the CSE that follows it: the hoisted instruction is no longer in the block of an earlier identical constant load, so CSE no longer rewrites that load as a copy (`vufloat tN 1` and `moveff tM tN` swap places). The values are the same constants.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -5,2 +5,4 @@
 	vufloat  worldRadius temporary_1
+	vufloat  temporary_6 1
+	vfromf  temporary_10 worldRadius
 	illuminate from #!Label5
@@ -23,3 +25,2 @@
 	vufloat  temporary_4 0
-	moveff  temporary_6 temporary_3
 	mulff  temporary_7 z z
@@ -34,3 +35,2 @@
 	vuvector  temporary_8 from
-	vfromf  temporary_10 worldRadius
 	mulvv  temporary_9 temporary_10 dir
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/spotlight.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -6,2 +6,4 @@
 	cos	("f=f")  cosinside temporary_1
+	vufloat  temporary_5 cosinside
+	vuvector  temporary_6 lightcolor
 	illuminate from axis coneangle #!Label2
@@ -16,3 +18,2 @@
 	vufloat  temporary_4 cosoutside
-	vufloat  temporary_5 cosinside
 	smoothstep	("f=fff")  temporary_2 temporary_4 temporary_5 cosangle
@@ -22,3 +23,2 @@
 	vfromf  temporary_3 temporary_2
-	vuvector  temporary_6 lightcolor
 	mulvv  Cl temporary_3 temporary_6
```
- Image: byte-identity checked by T052 (not yet run).

#### shaders/textureinfo_probe.sl

- Cause: CSE (T042, FR-016), **outside the causes the maintainer listed: reported as a finding**. `exists` is the destination of `textureinfo(missing, "exists", exists)`; CSE had merged the later literal load `vufloat resCorrect 0` into `moveff resCorrect exists` (and `temporary_2` into `exists`), reading the value the call wrote instead of the literal 0 the source says. The load of the literal is kept (`vufloat resCorrect 0`) and `temporary_2` copies `resCorrect`. This is the plan-stage bound of research M5 for the CSE rule ("a shader with an operand-writing builtin and a repeated pure expression of its destination in one block"); the shader has a regression test (GitHub #3, spec 017) whose image T052 compares.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -9,4 +9,4 @@
 	textureinfo	("f=SSF")  existsFound missing "exists" exists
-	moveff  resCorrect exists
-	moveff  temporary_2 exists
+	vufloat  resCorrect 0
+	moveff  temporary_2 resCorrect
 	feql  temporary_1 resFound temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_constant.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_2 intensity
 	mulvv  temporary_1 temporary_2 lightcolor
+	illuminate P N temporary_0 #!Label2
 	vuvector  Cl temporary_1
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_facing.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_4 intensity
 	mulvv  temporary_3 temporary_4 lightcolor
+	illuminate P N temporary_0 #!Label2
 	vuvector  temporary_2 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_n.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_2 intensity
 	vuvector  temporary_1 temporary_2
+	illuminate P N temporary_0 #!Label2
 	vufloat  temporary_7 0
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_p.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,6 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_2 intensity
 	vuvector  temporary_1 temporary_2
+	vufloat  temporary_7 2
+	illuminate P N temporary_0 #!Label2
 	vufloat  temporary_5 0
@@ -10,3 +11,2 @@
 	comp	("f=cf")  temporary_5 P temporary_6
-	vufloat  temporary_7 2
 	comp	("f=cf")  temporary_6 P temporary_7
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_st.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,3 +3,2 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_2 intensity
@@ -8,2 +7,3 @@
 	vfromf  temporary_3 s t temporary_4
+	illuminate P N temporary_0 #!Label2
 	mulvv  Cl temporary_1 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/arealight/shaders/al_light_uv.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,3 +3,2 @@
 	vufloat  temporary_0 1.570796327
-	illuminate P N temporary_0 #!Label2
 	vfromf  temporary_2 intensity
@@ -8,2 +7,3 @@
 	vfromf  temporary_3 u v temporary_4
+	illuminate P N temporary_0 #!Label2
 	mulvv  Cl temporary_1 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/closures/shaders/cl_count_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,5 +1,5 @@
 #!Code:
-	illuminate from #!Label2
 	vfromf  temporary_1 intensity
 	vfromf  temporary_2 1 1 1
+	illuminate from #!Label2
 	mulvv  temporary_0 temporary_1 temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/ca_light_encode.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_0 0
 	illuminate P #!Label16
-	vfromf  temporary_0 0
 	vuvector  c temporary_0
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_hook_illuminate1.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_0 1 1 1
 	illuminate from #!Label2
-	vfromf  temporary_0 1 1 1
 	vuvector  Cl temporary_0
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_hook_illuminate3.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_0 1 1 1
 	illuminate from axis angle #!Label2
-	vfromf  temporary_0 1 1 1
 	vuvector  Cl temporary_0
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_hook_solar0.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,4 +1,4 @@
 #!Code:
+	vfromf  temporary_0 1 1 1
 	solar #!Label2
-	vfromf  temporary_0 1 1 1
 	vuvector  Cl temporary_0
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_hook_solar2.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -2,4 +2,4 @@
 	vfromf  temporary_0 angle
+	vfromf  temporary_1 1 1 1
 	solar axis temporary_0 #!Label2
-	vfromf  temporary_1 1 1 1
 	vuvector  Cl temporary_1
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_lightsource.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -13,2 +13,3 @@
 	vufloat  temporary_4 temporary_1
+	vufloat  temporary_6 2
 	illuminance P N temporary_4 #!Label3 #!Label4 0
@@ -17,3 +18,2 @@
 	addff  found found temporary_5
-	vufloat  temporary_6 2
 	lightsource	("f=SV")  temporary_7 "cmvec" v_1
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_ls_light_out.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,5 +3,5 @@
 	pfrom  temporary_0 "shader" temporary_1
-	illuminate temporary_0 #!Label2
 	xcomp	("f=p")  temporary_2 P
 	vufloat  temporary_3 5
+	illuminate temporary_0 #!Label2
 	addff  vary temporary_2 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_ls_output.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -11,2 +11,3 @@
 	vufloat  temporary_1 temporary_0
+	xcomp	("f=p")  temporary_3 P
 	illuminance P N temporary_1 #!Label3 #!Label4 0
@@ -15,3 +16,2 @@
 	addff  fv fv temporary_2
-	xcomp	("f=p")  temporary_3 P
 	subff  temporary_2 v_1 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/shading_contract/shaders/cm_shadow.sl

- Cause: LICM (T042a, FR-026) with the CSE that follows it: the hoisted instruction is no longer in the block of an earlier identical constant load, so CSE no longer rewrites that load as a copy (`vufloat tN 1` and `moveff tM tN` swap places). The values are the same constants.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,9 +1,9 @@
 #!Code:
+	vufloat  temporary_4 1
 	illuminate from #!Label2
 	shadow	("f=SFp")  s_1 "raytrace" 0 Ps 0
-	vufloat  temporary_2 1
+	moveff  temporary_2 temporary_4
 	subff  temporary_1 temporary_2 s_1
-	moveff  temporary_3 temporary_2
+	moveff  temporary_3 temporary_4
 	subff  temporary_2 temporary_3 s_1
-	vufloat  temporary_4 1
 	subff  temporary_3 temporary_4 s_1
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/visual/shaders/lightsource_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -3,4 +3,4 @@
 	vfromf  temporary_1 0
+	vfromf  temporary_2 1 1 1
 	solar temporary_0 temporary_1 #!Label2
-	vfromf  temporary_2 1 1 1
 	vuvector  Cl temporary_2
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/visual/shaders/msgout_surf_light.sl

- Cause: LICM (T042a, FR-026): a pure reorder. The multiset of instructions of the Code section is identical to the starting tree's; instructions whose operands the loop does not define and whose results only the loop uses leave the `illuminate`/`solar`/`illuminance` block or the `for` body and run once before it. No instruction is added, removed or changed.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -6,4 +6,4 @@
 	vfromf  temporary_2 0
+	vufloat  temporary_3 0
 	solar temporary_1 temporary_2 #!Label2
-	vufloat  temporary_3 0
 	vfromf  Cl v_1 found temporary_3
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/visual/shaders/shadow_maxdist_light.sl

- Cause: LICM (T042a, FR-026) with the CSE that follows it: the hoisted instruction is no longer in the block of an earlier identical constant load, so CSE no longer rewrites that load as a copy (`vufloat tN 1` and `moveff tM tN` swap places). The values are the same constants.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -1,9 +1,9 @@
 #!Code:
+	vufloat  temporary_3 1
 	illuminate from #!Label2
 	shadow	("f=SFpSf")  s_1 "raytrace" 0 Ps "maxdist" maxdist 0
-	vufloat  temporary_1 1
+	moveff  temporary_1 temporary_3
 	subff  temporary_0 temporary_1 s_1
-	moveff  temporary_2 temporary_1
+	moveff  temporary_2 temporary_3
 	subff  temporary_1 temporary_2 s_1
-	vufloat  temporary_3 1
 	subff  temporary_2 temporary_3 s_1
```
- Image: byte-identity checked by T052 (not yet run).

#### tests/visual/shaders/shadow_prelight_light.sl

- Cause: LICM (T042a, FR-026) with the CSE that follows it: the hoisted instruction is no longer in the block of an earlier identical constant load, so CSE no longer rewrites that load as a copy (`vufloat tN 1` and `moveff tM tN` swap places). The values are the same constants.
- `.rslo` and `.slo` both move; the `.rslo` Code-section diff, starting tree to now:

```diff
@@ -2,2 +2,3 @@
 	shadow	("f=SFp")  s_1 "raytrace" 0 Ps 0
+	vufloat  temporary_3 0.5
 	illuminate from #!Label2
@@ -5,4 +6,3 @@
 	subff  temporary_1 temporary_2 s_1
-	vufloat  temporary_2 0.5
-	moveff  temporary_3 temporary_2
+	moveff  temporary_2 temporary_3
 	vfromf  Cl temporary_1 temporary_2 temporary_3
```
- Image: byte-identity checked by T052 (not yet run).


## 7. Sweep entry counts

Starting tree: 785 entries, 785 passed (T012, section 3). The closing runs add the new entries.

Phase 5 (T077): the `# BEGIN spec 059` block adds **N = 68** entries (every probe scene of `light-globals-probes.cmake`: 36 from Phase 4 and 32 from Phase 5), so the sweep is 785 + 68 = **853** (`ctest -N -L '^determinism-sweep$'`: 853). `git diff tests/visual/determinism-scenes.cmake` is pure additions (0 removed lines). The 68 new entries pass at `-t:1`, default, `-t:2`, `-t:4` and `-P:2`, bit-identical (`~/.claude/bin/cpujob s059-sweep-new ctest -R DeterminismSweep_lightglobals- -j2`: 68 of 68). `-L '^determinism$'` (169 tests, `-j2`): 169 of 169. The CLAUDE.md count (785 to 853) is updated at Phase 6.

## 7a. Starting outputs and their manifest (T011)

After the everyday run (T010) and the sweep (T012) the files they wrote under `build/tests/` were copied to `build/start-tree/outputs/` with `rsync` (kept the relative layout, skipped `CMakeFiles/`), and the manifest was written with `compare_outputs.sh --make build/start-tree/outputs.sha256 build/start-tree/outputs`: 2912 files, 126 MB, no file left out (a find of the same extensions over `build/tests` finds 2912 as well). The manifest checked against the live `build/tests/<dir>` directories right after the copy: `compared 2912 manifest entries, 0 differences`.

- **Directories** (all under `build/tests/`): `arealight` (139 files), `closures` (12), `convergence` (8), `gi_determinism` (24), `gi_split` (12), `imager` (2), `link` (5), `photon_refraction` (10), `plugins` (97), `preview` (2), `shaderformat` (62), `shading_contract` (45), `shading_parity` (11), `unit` (62), `visual` (2421, including `visual/determinism-sweep`). No output of the other directories (`framebuffer`, `geometry_contract`, `helpers_work`, `precomp`, `shading_system`, `test_*`, `shaders`) is an image or data file.
- **Extension list** (from the real listing; the default of `compare_outputs.sh` was changed to it): `tif` (2775 files), `gpm` (59), `icache` (24), `png` (10), `pix` (22), `ptc` (8), `cpm` (10), `ppm` (2), `hdr` (1), `exr` (1). Not taken: compiled shaders (`rslo`, `slo`, `cldbl`, which Shaders_BytesUnchanged and the inventory cover), text and logs (`out`, `log`, `diff`, `rib`), CMake files and the compiler-id `bin` files, `dsply` modules.
- **Check after a later run**: `compare_outputs.sh build/start-tree/outputs.sha256 build/tests/arealight build/tests/closures build/tests/convergence build/tests/gi_determinism build/tests/gi_split build/tests/imager build/tests/link build/tests/photon_refraction build/tests/plugins build/tests/preview build/tests/shaderformat build/tests/shading_contract build/tests/shading_parity build/tests/unit build/tests/visual` (keys are `<dir>/<relative path>`). A file added by the spec's new tests under those directories will be listed as `ADDED`, a difference the task expects to explain at T090.

## 8. FR-021 and SC-009 evidence

Starting values (T006, read from the merged tree at the base):

| Item | Value | Source |
|------|-------|--------|
| `kRendererServicesVersion` | 2.6.1 (`InterfaceVersion{2, 6, 1}`) | `src/libshader/shading/rendererServices.h:180` |
| `RSLO_FORMAT_MAJOR/MINOR/PATCH` | 2 / 0 / 0 | `src/common/rsloFormat.h:40-42` |
| `SLO_FORMAT_MAJOR/MINOR/PATCH` | 2 / 1 / 0 | `src/common/sloFormat.h:44-48` |
| `SLO_FORMAT_MINOR_BASE` | 0 | `src/common/sloFormat.h:47` |
| exported `op_*`/`rsl_*` symbols | 261, listed in `build/start-tree/op_symbols.txt` | T006 |

T079 compares against these. Result on the rebuilt tree (Phase 5, T079):

- `git diff --stat 1e4c5b47 HEAD` over `src/common/rsloFormat.h`, `src/common/sloFormat.h`, `rendererServices.h`, `serviceTypes.h`, `tracer.h`, `shaderGlobals.h`: empty (none changed).
- `kRendererServicesVersion` still `{2, 6, 1}`; `RSLO_FORMAT` 2.0.x, `SLO_FORMAT` 2.1.x, `SLO_FORMAT_MINOR_BASE` 0: unchanged.
- The sorted `op_*`/`rsl_*` symbols exported by the rebuilt `libRSLRuntime` (`nm -gU`, 261 of them, `build/t5-op-symbols.txt`) equal `build/start-tree/op_symbols.txt`: `diff` empty (no entry added, none removed).
- Old `.slo` (T080, T081): `tools/old_slo_check.sh` renders the 27 `.slo` scenes of the `lightsource-two-*` and `Shadow236_*` families twice, once with the rebuilt shaders and once with the starting tree's `.slo` of the 10 shaders those scenes name (`build/start-tree/slo-flat/`: `distantlight`, `matte`, `lightsource_light`, `lightsource_surface`, `shadow_{afterloop,nolight,readsL,sumcl}_surface`, `shadow_{prelight,maxdist}_light`) first on `SHADERS`, and compares the float TIFFs with `cmp`: **27 of 27 identical**, no basename collision. Mutation check (`--mutation-check`, the old `lightsource_surface.slo` replaced by one compiled from `sum += 2 * kk`): `DIFFERENT lightsource-two-slo-reyes`, "mutation detected", exit 0.

## 9. macOS and Linux results

macOS: section 14. Linux: section 15.

## 10. Findings reported to the maintainer

- **The `bake3d` point cloud is not byte-stable from run to run.** `visual/sphere-texture3d-bake3d-reyes{,-slo}/017_texture3d_bake3d_probe.ptc` (1,457,151 bytes) differs from the starting tree's in every run that was compared, and three consecutive runs of the same scene with the same build gave three different files (sha256 prefixes `61a1e7ee`, `c4618b1d`, `b7d2028c`); the scene's own image (`.tif`) is identical every time, and its surface (`texture3d_bake3d_probe`) is not a moved or changed shader. The point order of the baked file follows the render threads, so a byte comparison of that one file against a recorded manifest is not meaningful; `compare_outputs.sh` will list the two names on every run. The nearest known issue is GitHub #122 (the intermittent `bake3d`/texture3d behaviour); no issue is filed here.
- **`tests/visual/arealight-scenes.cmake` tests a bare `SCENE` in `if()` inside a macro** (`if(SCENE MATCHES "-slo$" AND NOT OPENRENDER_HAVE_LLVM)`): inside a macro `SCENE` is text substituted for `${SCENE}` and not a variable, so the test never matches and a JIT-less build would not disable those `-slo` scenes. Found while writing `light-globals-scenes.cmake`, which quotes `"${SCENE}"`; the area-light file is another spec's and is not changed here. The bugfix session filed it as GitHub #281, which covers the same bare-`SCENE` test in `arealight-scenes.cmake`, `lightcategory-scenes.cmake` and `lightsource-scenes.cmake`; spec 059 changes none of them (its own `light-globals-scenes.cmake` quotes `"${SCENE}"`).
- **Research R4's claim that the interpreter's ambient light starts with the previous light's `L` and `Cl`** was not observable with the probe of this phase: `lg_light_start_ambient` read `Cl + L` as 0 in the interpreter and the JIT alike, so the red `start-ambient` scenes show the `Ol` start (a stale `Ol`) only. The fifth `clearLightGlobals` call in `runAmbientLights` makes the interpreter's runner match the JIT's three and is harmless for that case.
- **Phase 6, two more moved shaders (section 14.3).** Against master `f2239f76` the inventory moves 49 shaders, not the 47 of T051: `tests/cellshading/shaders/cell_time_light.sl` (spec 054) and `tests/visual/shaders/visibility169_light.sl` (#169) are master's, written after the analysis, and move by the same LICM reorder (identical multisets of Code lines, no reference, no byte test, byte-identical images). Accepted by the maintainer on 2026-11-30, so the moved-shader count is 49.
- **Phase 6, a starved remote lock.** On the shared Linux host another session's chain held the `cpujob` lock for most of an hour and the queued capture of T099 never got it; the capture (a 0.5 s hashing script) and the re-check of five byte tests (0.2 s) were run directly and are recorded as such in section 15. Nothing was re-run for a timeout.
- **Phase 6, the volume `illuminance` under `closuremode` `closures`.** Not specified by the spec; measured with a `constant` surface and a governing `Bxdf`: the same pixels as under `color` (section 14.6). A closure-capable surface could not be measured (none is shipped), so whether a closed lighting gate on the surface step would reach a volume step of such a surface is not known; by reading `LightingGate` it brackets the surface step only.


### Phase 2 (T028): green

`~/.claude/bin/cpujob s059-t2-build cmake --build build --config Release -j4` (exit 0) then `ctest -R LibShader_LightGlobalsScope`: passed on the first run (`build/t2-green.log`); `~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure`: `100% tests passed out of 31` (one skipped by its own rule: `LibShader_Format_rslo_lower_minor`, as in the baseline), including `LibShader_CompilerTableDrift`, `Shaders_BytesUnchanged` and, run by name, `ShaderCompilerImmutability` (it does not carry the `libshader` label): `100% tests passed out of 3` with `LightGlobalsScope`. No reference was touched. `-L architecture` (T031): `100% tests passed out of 45`.

Messages printed (examples): `refuse_imager_illuminance.sl(4) Error: "illuminance" is valid only in surface and volume shaders, not in an imager shader`; `read_L_extern.slh(4) Error: Variable "L" is not valid in this shader type`; `light_calls_ambient.sl(4) Error: Function "ambient" is valid only in surface and volume shaders, not in a light shader`.

### Phase 2 (T029): mutation runs of `LibShader_LightGlobalsScope`

Each mutation was built through cpujob, the test run, and the file restored from a saved copy (`cmp` identical, no `MUTATION` text left) before the next one; the tree was rebuilt to green after the last.

| Mutation | Result |
|----------|--------|
| (a) `CIlluminationLoop` and `CIlluminateSolar` given the all-types mask again | red: 74 failures, in the seven construct refusals (`refuse_surface_illuminate`, `refuse_surface_solar`, `refuse_displacement_illuminance`, `refuse_light_illuminance`, `refuse_volume_illuminate`, `refuse_imager_illuminance`, `displacement_calls_illuminance_twice`), both formats |
| (b) the `CBuiltinExpression` mask check run in the constructor (parse time) instead of `getCode()` | red: `displacement_with_unused_diffuse.sl` (and its byte pair) refused, 16 failures; the shipped headers using `lightsource` and `diffuse` (`surface_loc_illum_*`, `surface_standard`) go red too, and the build of `brushedmetal.rslo` itself fails with `Function "lightsource" is valid only in surface and volume shaders` (shaderType is 0 while a header function is parsed) |
| (c) references that resolve through an `extern` not recorded (the ruling: no separate check of the `extern` declaration, only of the read) | red: `displacement_calls_read_L_extern.sl` accepted instead of refused, 10 failures; the direct-read fixture stays green |

### Phase 2 inventory (T030) and the starting compiler

See section 5.

### Phase 3 (T038): `LibShader_LightLoopPasses` and `LibShader_IlluminationOperands` on the starting passes and emitter

The compiler's passes and `llvmEmitter.cpp` are unchanged since the starting tree (Phase 2 touched the front end only). Build: `~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4` (exit 0, no warning); run: `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R 'LibShader_LightLoopPasses|LibShader_IlluminationOperands' --output-on-failure` (`build/t3-red.log`): both fail, `0% tests passed, 2 tests failed out of 2`.

**`LibShader_LightLoopPasses`: `15 passed, 27 failed` (42 assertions, hand-built modules, ConstFold seeded with `vufloat x 1`).**

| Group | Assertions | Result on the starting passes | Why |
|-------|-----------:|-------------------------------|-----|
| (a) value known before `illuminance`, `illuminate`, `solar`, reassigned in the body: the read inside and the read after keep their operation | 6 | **red** | none of the three constructs is a boundary: `x = 5` in the body seeds the table, `y = x * 2` folds to 2, `z = x + 1` folds to 6 |
| (c) `d = 0; lightsource("x", d); d < 1 / 1 - d`, and the same for `attribute`, for a `gatherHeader` value operand and for an `occlusion` value operand | 8 | **red** | the value written through an operand is never erased: `d` stays a known 0 and both operations fold |
| (d) `gather`: a value known before and reassigned in the body (inside and after `gatherEnd`), a value assigned in the body only, a value assigned in the `gatherElse` part only, none folded after `gatherEnd` | 4 | **red** | `gather`, `gatherElse`, `gatherEnd` are not boundaries |
| (e) a write through an operand inside an `illuminance`/`illuminate` body (`lightsource`, `occlusion`): a read before the call in the body, and the read after the block | 4 | **red** | the operand write is not counted as assigned inside the construct, and the construct is not a boundary |
| CSE: an expression of a `lightsource()` destination, of a `gatherHeader` value operand and of an `occlusion` value operand is not reused across the call | 3 | **red** | `invalidateVar` is called only for `instr.result`, so `b = d + 1` becomes `moveff b a` |
| (f) B and B nested: `x` assigned after an `if/else/endif`, a later `if`, then `w = x + 1` folds | 2 | **red** | the old rule leaves the depth at 1 after the first `endif`, so `x` is control-flow assigned and is flushed at the later `if` (research R9 probes B) |
| scaffold: a constant outside any construct folds; a repeated pure expression is merged; a reader of `Cl` stays in the loop | 3 | green | positive controls |
| (b) a value the `illuminance` or `illuminate` body does not assign still folds inside it | 2 | green | guard: only variables the construct assigns are flushed |
| LICM: a reader of a `lightsource()` destination, and of a `gatherHeader` value operand, stays in the loop | 2 | **green by construction, not a guard of the new rule** | see the finding below: LICM hoists nothing on the starting passes |
| (f) controls: A (`x` assigned before the `if/else/endif`), B without the `else`, C (no later boundary), the `gather` variant, the light-construct variant | 5 | green | the shapes the old rule already folds; the `gather` and light-construct variants cannot be red because neither is a boundary on the starting code: they guard the corrected rule and are shown by the mutation runs of T050 (h) |
| (g) `x = 1; if (c) { x = 2; } else { z = 3; }` and the write in the `else`, and `x = 1; if (c) { x = 5; } else { y = x + 1; }` keep their operation | 3 | green | guards, not reds: the old rule is strictly more conservative; their red evidence is the mutation run of T050 (g) |

Nothing expected red turned out green and nothing expected green turned out red, except the LICM scaffold control below.

**Finding, reported and not reshaped: `licmFn` hoists nothing.** The third scaffold control of T033, "a loop-invariant pure expression with no operand writer in the loop is still hoisted" (`illuminance P ...; mulff t p q; ...; endilluminance`), is red on the starting passes. `licmFn` (`passCSE.cpp`) builds `loopDefs` from the result of every instruction of the body, the candidate's own included, and then skips a candidate whose result is in `loopDefs` ("also defined elsewhere in the loop"): every candidate is skipped. Confirmed on a compiled shader: `illuminance(P, N, PI/2) { float k = Ka * Kb; ... }` keeps `mulff temporary_2 Ka Kb` inside the loop. So no `.rslo` or `.slo` of the starting tree has ever had an instruction hoisted by LICM; the LICM half of FR-016 and of T042 (adding `irOperandOutputs` to `loopDefs`) has no observable effect today, and the LICM assertions of T035 are green before and after (they guard the day `licmFn` is fixed). The control was removed from the test and replaced by a comment that says so; the maintainer ruled that `licmFn` is fixed in this spec (ruling Q7, FR-026, research R14; next section).

**`LibShader_IlluminationOperands`: `28 passed, 10 failed`.** Green: the existing `illuminate`/`solar` cases and the four positive controls of `illuminance` (3, 4, 5 and 6 operands: each compiles, writes a `.slo`, calls `op_illuminance_begin_v2` for the 3 and 5 forms and `_v3` for the 4 and 6 forms, and closes with `op_illuminance_next`). **Red: the three malformed forms** (`llvmEmitter.cpp`, the `continue` of the malformed `illuminance`: the emitter returns true and writes a `.slo`, printing nothing): an unresolvable `P` (4 assertions: returns true, writes a `.slo`, message does not name `illuminance` nor the operand), 2 operands (3 assertions) and 7 operands (3 assertions: the 7-operand form is read as the 5-operand one and the extra operand is ignored).

Registration: `LibShader_LightLoopPasses` is `test_libshader_light_loop_passes` (labels `libshader;compiler;unit`, TIMEOUT 60, links `libshader_compiler`, no LLVM needed); `LibShader_IlluminationOperands` is extended in place. Both new tests of this spec (`LibShader_LightGlobalsScope` too) sit outside the `if(OPENRENDER_HAVE_LLVM)` guard of `src/libshader/tests/CMakeLists.txt` (the Phase 2 registration had been placed inside it by mistake, so a JIT-less build would not have run it; the driver already handles `HAVE_JIT=0`).

### Phase 3, ruling Q7 (T038a): the LICM cases, red on the starting pass, and the cost of the fix

**Red run** (`~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, exit 0; `~/.claude/bin/cpujob s059-t3-red ctest --test-dir build -R LibShader_LightLoopPasses --output-on-failure`, `build/t3q7-red.log`): `LibShader_LightLoopPasses` is now 80 assertions, `44 passed, 36 failed` (the 27 failures of the previous section plus 9 new). The starting `licmFn` hoists nothing, so:

| Case | Result | Why |
|------|--------|-----|
| the restored scaffold control: `t = p * q` hoisted out of an `illuminance` | **red** | nothing is hoisted |
| positives per loop kind: `illuminate`, `solar`, `for`/`while` body, `for` condition block | **red** (4) | same |
| a chain `a = p * q; b = a * r` hoisted whole | **red** | same |
| nested loops: invariant for both leaves both; invariant for the inner only (`u = i * p`) leaves the inner | **red** (2) | same |
| the scaffold's `y = t + Cl` stays; (i) readers of `Cl`, `L`, `Ol`, of `lightsource()`, `attribute()`, `occlusion()` and `gatherHeader` destinations, `diffuse(N)` with `Cl * diffuse` and a pure reader of its result, `Cl` read after an `illuminance` inside a `for`; (ii) a result defined twice, read before its definition, its own operand, read after the loop, assigned before it, a global (`Oi`), a parameter, unknown to the variable table; (iii) a texture call, a message builtin, `random`, `setxcomp`, a call-site ordinal; (iv) an invariant in a `gather` body inside an `illuminance`; (v) an invariant in the `if` or the `else` of the body | **green by construction** (35 negatives) | the starting pass hoists nothing, so none of them can be red first; they are shown able to fail by the mutation runs of T042c |

**A read-only prototype of the fix** (the rules of research R14 and contract P5), written in a scratch copy of `passCSE.cpp` outside the worktree (saved as `tools/licm-prototype/passCSE-licm.diff`; the compiler sources in the worktree are untouched), compiled with the project's flags, linked into a scratch `libshader_compiler` and a scratch copy of `oshader` (`@executable_path/lib`), and run over the 337 inventoried sources against `build/start-tree/inventory` (`inventory.sh --compare`; nothing else in the compiler differs from the starting tree for these shaders, so every difference is the hoist):
- the test file, compiled and linked against the prototype library (a scratch binary, under `timeout 120`, through cpujob): with `for`/`while` in the loop set `53 passed, 27 failed`, and the 27 are the non-LICM cases of the previous section; **every LICM case is green, the 9 positives included**; with the light constructs only the three `for` and nested-`for` positives stay red, as they must;
- **moved shaders, light constructs only (`illuminance`, `illuminate`, `solar`): 39 shaders, 78 differences (`.rslo` and `.slo` each), no shader refused, none missing**: 19 shipped (`arealight`, `convergence_arealight`, `distantlight`, `finite`, `jit_nonspecular_light`, `jit_nonspecular_uniform_light`, `mtorDirectionalLight`, `pointlight`, `rayarea`, `raydistant`, `raypoint`, `sampling_independence_probe`, `sampling_instance_light`, `sampling_instance_probe`, `shadowarea`, `shadowpoint`, `shadowspot`, `solar0_light`, `spotlight`) and 20 test shaders (six `tests/arealight/shaders/al_light_*`, `cl_count_light`, nine `tests/shading_contract/shaders` lights, four `tests/visual/shaders` lights). All are light shaders: what moves is a pure computation of parameters (`vfromf temporary_4 intensity; mulvv temporary_3 temporary_4 lightcolor`, the `intensity * lightcolor` of `Cl = intensity * lightcolor`) from inside the `illuminate`/`solar` block to just before it;
- **with `for`/`while` as well: 44 shaders, 88 differences**: the same 39 plus five shipped (`clouds`, `dented`, `eroded`, `granite` and `spherelight`, whose `for` loops hold a constant load or a parameter arithmetic that leaves the loop);
- **the cost of the fix for the maintainer**: 19 (light constructs only) or 24 (with `for`/`while`) shipped shaders change, so 19 or 24 `tests/shaders/references/<name>.rslo` files and 38 or 48 lines of `src/libshader/tests/reference/macos/shaders.sha256` are re-captured (and the Linux lines in Phase 6), each with its justification (T051, T042d); the 20 test shaders have no reference. The images of every scene that uses a moved light (almost every scene: `distantlight`, `pointlight`, `spotlight`, `finite` and `arealight` among them) must stay byte-identical: the instruction moved is pure arithmetic, so none is expected to move, and T052's comparison against `build/start-tree/outputs` plus the everyday run decide it. A recommendation is in the Phase 3 report.

### Phase 3 implementation (T039 to T050): green runs, inventories and mutation runs

**Files changed**: `src/libshader/compiler/llvmEmitter.cpp` (by hand: the 3-to-6 operand count and the hard error for a malformed `illuminance`, T039), new `passes/irOutputs.{h,cpp}` and `CMakeLists.txt` (T040), `passes/passUniformLifting.cpp` (by hand, T041), `passes/passCSE.{h,cpp}` (operand-output invalidation, T042, and the LICM rewrite, T042a), `passes/passConstFold.cpp` (the `else` depth, the boundaries, the operand outputs, T044, T046, T048), and the tests `test_light_loop_passes.cpp` (84 assertions: three light-construct and `gather` shapes added that can fail under the T050 (h) mutations, and a read-between-two-definitions case that makes the "defined once" mutation red) and `test_illumination_emitter.cpp`.

**Green** (`~/.claude/bin/cpujob s059-t3-build cmake --build build --config Release -j4`, exit 0, no warning): `LibShader_LightLoopPasses` 84 of 84 (the LICM cases, all 80 of the starting list and the four added); `LibShader_IlluminationOperands` passes (the four `illuminance` forms compile with `op_illuminance_begin_v2`/`_v3`, the unresolvable `P`, 2 operands and 7 operands each fail the emit and name `illuminance`); `ctest -L libshader -j4`: 31 of 32 pass, 1 skipped by its own rule (`LibShader_Format_rslo_lower_minor`) and `Shaders_BytesUnchanged` fails (below); `LibShader_CompilerTableDrift`, `Sloinfo_Output137`, `SloinfoGoldenOutput`, `ShaderMetadata_Shipped` and `LibShader_UsedParameters*` pass.

**Inventories, one per step** (each compared with the previous step; every build and inventory through cpujob; 337 of 337 compile in both formats each time; the DSO directory is `build/tests/plugins/shadeop`):

| Step | Moved against the previous inventory | Cause |
|------|--------------------------------------|-------|
| T039 emitter, T040 `irOutputs`, T041 UniformLifting on `irOperandOutputs()`, T042 CSE invalidation of operand outputs (built and measured together: `inv-t041`) | `cel`, `textureinfo_probe` | CSE only: their diffs are the mis-merge of a literal load into a copy of an operand-written destination (T051). The UniformLifting move is a refactor with no byte change of its own: no other shader moved |
| T042a LICM (`inv-t042`) | 44 shaders more (46 against the starting tree) | LICM: **exactly the 44 of the read-only prototype** (`tools/licm-prototype/moved-shaders.txt`, the for/while list), none missing and none more |
| T044 ConstFold `else` depth (`inv-t045`) | **0** | the `else` rule moves no shipped or test shader (measured; the starting rule only hurt a shape no inventoried shader has) |
| T046 ConstFold light constructs and `gather` boundaries (`inv-t047`) | `brushedmetal`, `cel` | the light-construct boundaries: `nonspec` and `nondiff` are assigned inside the `illuminance` of the `loc_illum_*.slh` functions. **No shader moved for `gather`**: none of the ten shaders that hold `gather` changed |
| T048 ConstFold operand outputs (`inv-t049`) | `brushedmetal`, `cel` again (the comparisons `nonspec < 1`, `nondiff < 1`) | the operand-written destination of `lightsource()` (research M4) |
| Final, against the starting tree | **47 shaders** (94 differences, `.rslo` and `.slo`) | below |

**The moved set, per cause** (47 shaders, 27 shipped and 20 test): LICM 44 (24 shipped: `arealight`, `clouds`, `convergence_arealight`, `dented`, `distantlight`, `eroded`, `finite`, `granite`, `jit_nonspecular_light`, `jit_nonspecular_uniform_light`, `mtorDirectionalLight`, `pointlight`, `rayarea`, `raydistant`, `raypoint`, `sampling_independence_probe`, `sampling_instance_light`, `sampling_instance_probe`, `shadowarea`, `shadowpoint`, `shadowspot`, `solar0_light`, `spherelight`, `spotlight`; 20 test shaders); ConstFold operand outputs and boundaries (FR-015, FR-022) `brushedmetal` and `cel`; CSE (FR-016) `cel` and `textureinfo_probe`; `else` rule 0; `gather` rule 0. **One shader is outside the causes the maintainer listed: `textureinfo_probe` (CSE, a shipped shader), reported as a finding** with its diff in section 6; it is inside the plan-stage bound of research M5 for the CSE rule.

**Mutation runs** (T042c and T050; each run `~/.claude/bin/cpujob s059-t3-mut-build cmake --build build --config Release -j4`, then the test; the pass files were restored from saved copies after each and compared identical, no `MUTATION` left; the tree rebuilt green after the last): every mutation turns the cases that guard its rule red, and nothing else that should stay green:

| Mutation | Red |
|----------|-----|
| (a) light constructs out of the ConstFold boundary set (open and close) | the six (a) cases, and two (e) cases |
| (b) the operand erase removed from the ConstFold sweep | the eight (c) cases |
| pre-scan no longer counts operand outputs | two (e) cases |
| (c) `gather`, `gatherEnd`, `gatherElse` out of the boundary set | the four (d) cases |
| (f) the old `else` +1 put back | the two (f) B cases |
| (g) `else` no longer flushes | the (g) case `if (c) { x = 5; } else { y = x + 1; }` |
| (h) `gatherElse` adds 1 to the depth | the (f) `gather` variant B (the "x known before" shape cannot fail: B is the shape that can) |
| (h) `endilluminate` does not subtract | the (f) light-construct variant B and one (a) case |
| CSE invalidation of operand outputs removed | the three CSE cases |
| LICM (i) `L`, `Cl`, `Ol` not defined by the loop | the scaffold `y = t + Cl`, the three light-construct positives, the `Cl`, `L`, `Ol` readers, the `Cl` after an inner `illuminance` in a `for` |
| LICM (i) operand outputs not defined by the loop | the `lightsource`, `attribute`, `occlusion` and `gather` readers (6 cases) |
| LICM (ii) a result may be defined twice | the read-between-definitions case (the plain "defined twice" case stayed green: hoisting both is equivalent, so the test was strengthened) |
| LICM (ii) read before the definition allowed | the read-before-definition case |
| LICM (ii) self-read allowed | `acc = acc + p` and the `for` `s = s + t` |
| LICM (ii) references outside the loop ignored | the read-after-the-loop and the assigned-before-the-loop cases |
| LICM (ii) the variable-table check removed | the global (`Oi`), parameter and unknown-result cases |
| LICM (iii) purity not required | `diffuse(N)` and its reader, the texture call, `random()` (the message-builtin case is also barred by (i), its destination being an operand-written output: not isolated by this mutation) |
| LICM (iii) component writes and call-site ordinal ignored | the `setxcomp` and the call-site cases |
| LICM (iv) depth rule removed | the `gather`-body case, the `if` and the `else` cases |

(The T042c line "hoist out of `gather`" is covered by the depth mutation: the `gather` case is a `gather` inside an `illuminance`, depth 1 of it; `gather` is not a hoist-from kind, so there is no second switch to flip.)

**Byte checks with the references pending** (nothing touched: no `tests/shaders/references/*.rslo`, no `shaders.sha256`, no recapture): `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` fail, as expected. Both stop at the first difference, so the full failing set was computed by comparing every `build/shaders/*.rslo` with `tests/shaders/references/<name>.rslo` and every `.rslo`/`.slo` sha256 with `src/libshader/tests/reference/macos/shaders.sha256`: **27 shaders, 27 reference `.rslo` files and 54 sha256 lines, and the set is exactly the 27 moved shipped shaders** (the 24 LICM shaders, `brushedmetal`, `cel` and `textureinfo_probe`); the 20 moved test shaders have no reference. The architecture check is T055.

### Phase 3 runtime guards, re-capture and closing checks (T052 to T055)

**T052, images and runtime guards, with the starting tree's outputs as the oracle.**
- `~/.claude/bin/cpujob s059-sc ctest -L shading_contract -j4`: 94 of 94; `-L shading_parity -j4`: 566 of 566; `-R brushedmetal`: 8 of 8. No contract check that reads a refused destination (`cm_mm_real_msg_*`, `cm_nullobject*`, `cv_incident_probe`) failed.
- The everyday run (`ctest -LE 'determinism-sweep|gi_determinism_long' -j4`, 236.68 s): **2106 of the 2108 tests pass**; the two new tests of this spec are in the 2108, and the two that fail are `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`, red until T053 (references pending, nothing else). Then the full determinism sweep, in two cpujob runs because one would exceed ten minutes (`-I 1,400` and `-I 401,785` of the `^determinism-sweep$` list, `-j2`): 400 of 400 and 385 of 385, so 785 of 785.
- **Byte comparison** (`compare_outputs.sh build/start-tree/outputs.sha256` against the fifteen output directories of `build/tests` after both runs): 2912 manifest entries, **2910 identical, 2 different**. All images and data files are identical, among them the four `teapot-brushedmetal-*` images, every scene that names a moved light or shader (550 scene and `.cmake` files name one of the 47) and every sweep entry. **The two differences are not caused by a moved shader**: `visual/sphere-texture3d-bake3d-reyes{,-slo}/017_texture3d_bake3d_probe.ptc`, the point cloud that scene bakes. Its surface, `texture3d_bake3d_probe`, is not among the 47 and the scene has no light; its `.tif` is identical; and three consecutive runs of the same scene with the same build gave three different `.ptc` files (sha256 prefixes `61a1e7ee`, `c4618b1d`, `b7d2028c`, all different from the starting tree's and from each other, the same 1,457,151 bytes), so the file's byte order is not stable from run to run (the intermittent `bake3d` behaviour of GitHub #122 is the nearest known issue; its image is). No finding for this spec; the manifest check will list those two names every time and they are not a regression.

**T053, macOS references re-captured, and nothing else.** `check_shaders_bytes.cmake -DMODE=capture -DRECAPTURE=ON` (the option set of `Shaders_BytesUnchanged`) rewrote `src/libshader/tests/reference/macos/shaders.sha256`, and the 27 `tests/shaders/references/<name>.rslo` were copied from `build/shaders`. `git diff --stat` shows **28 files**: 27 reference `.rslo` (38 insertions, 38 deletions) and `shaders.sha256` (54 lines changed, 27 shaders times `.rslo` and `.slo`), the changed names being exactly the 27 moved shipped shaders. The capture also rewrote `macos/oshader_help.txt` (it prints the program name it was called with: a relative path in the capture command) and that file was restored from git: it is unchanged. The Linux references are untouched (Phase 6, T099). The reason for each re-capture (each shader's diff and image check are in section 6):

| Shader | Why its compiled bytes changed |
|--------|--------------------------------|
| `arealight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `brushedmetal` | ConstFold: the light constructs and the operand-written destination (`nonspec < 1` and `1 - nonspec` are computed at run time: the shader honours a light's `__nonspecular`; research M4, SC-011) |
| `cel` | ConstFold and CSE: `nondiff < 1`, `nonspec < 1` and the subtractions are computed at run time, and a literal 0 is no longer merged into a copy of the `lightsource()` destination (M4, SC-011) |
| `clouds` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `convergence_arealight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `dented` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `distantlight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `eroded` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `finite` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `granite` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `jit_nonspecular_light` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `jit_nonspecular_uniform_light` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `mtorDirectionalLight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `pointlight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `rayarea` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `raydistant` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `raypoint` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `sampling_independence_probe` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `sampling_instance_light` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `sampling_instance_probe` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder, with one or two constant loads swapped by CSE) |
| `shadowarea` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `shadowpoint` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `shadowspot` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `solar0_light` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `spherelight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder, with one or two constant loads swapped by CSE) |
| `spotlight` | LICM (FR-026): pure instructions of the light block or the loop leave it (a reorder) |
| `textureinfo_probe` | CSE (FR-016): a literal load is no longer merged into a copy of the `textureinfo()` destination (a mis-merge fix, approved by the maintainer at T051) |

**T054, T055.** `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `SloinfoGoldenOutput` and `ShaderMetadata_Shipped`: 5 of 5; `ctest -L libshader -j4`: 32 of 32 (one skipped by its own rule, `LibShader_Format_rslo_lower_minor`); `ctest -L architecture`: 45 of 45.

**The final rules** (T044, T046): ConstFold's `else` is a boundary inside the same nesting level: it flushes the variables assigned inside the construct and adds nothing to the depth (`if`, `forbegin`, `illuminance`, `illuminate`, `solar`, `gather` add 1; `endif`, `forend`, `endilluminance`, `endilluminate`, `endsolar`, `gatherEnd` subtract 1; `gatherElse` flushes and adds nothing, like `else`); `gatherHeader` is not a boundary, its value operands are erased where the header writes them (T048). LICM: contract P5.

### Phase 4 (T057 to T061): the probes and the contract case, red on the starting runtime

Every expected value is computed in `specs/059-light-globals-in-blocks/tools/gen_scenes.py` from the closed forms the probe shaders state in their header comments (`tests/visual/shaders/lg_*.sl`), never from a render: the three lights' `Ol` sum 1 * (0.25, 0.5, 0.75) + 2 * (1, 1, 1) + 4 * (0.5, 0.25, 0.125) = (4.25, 3.5, 3.25); a light's start values 0 + 0 + 1 * 0.5 = 0.5; the area-bound light (emitter area 4, 16 samples, Cl scaled by V / (n p_A) = 4 / 16, Ol unscaled) (sum of Cl 2, mean Ol 1, n 16); an atmosphere (0.5, 0.25, 0.125); the category lights (1, 0, 1) for `"a"` and (0, 1, 0) for `"-a"`. 36 scenes (`examples/rib/tests/lightglobals-*.rib`), registered as `LightGlobals_*` (`tests/visual/light-globals-scenes.cmake`, labels `visual;regression;shading_parity;light_globals`, plus `volume` for the atmosphere and `arealight` for the area-bound scenes), read back with `test_pixel_probe` at pixel (4, 4), tolerance 1e-6, one thread. Each probe shader is compiled into a per-format directory (`rslo`, `slo`, `mix-slolight`, `mix-rslolight`) under `build/tests/visual/lightglobals/` that holds each shader name in one format only and goes first on `SHADERS` for these tests: how a `LightSource` gets its format was not left to `Attribute "shade" "shaderformat"` (a per-primitive attribute) or to the first-format-wins cache (gotcha 40, GitHub #167).

**T060, the contract case, red by compile error** (`~/.claude/bin/cpujob s059-t4-red-contract cmake --build build --target test_shading_contract_area_light -j4`, `build/t4-red-contract.log`): `case_area_light.cpp:224: error: no member named 'savedOl' in 'CShadedLight'`, twice (the case reads every pushed entry's `savedOl`: 1 in every vertex and component for a light that sets no `Ol`, for n in {1, 3, 16}, and for the new contract light `ca_light_ol` (Ol = (0.25, 0.5, 0.75)) the value it set for every vertex that has an emitter point, never a scaled one).

**T061, the probes** (`~/.claude/bin/cpujob s059-t4-build cmake --build build --config Release -j4 -- -k`: the only target that fails is the contract case; `~/.claude/bin/cpujob s059-t4-red ctest --test-dir build -L light_globals -j1 --output-on-failure`, `build/t4-red.log`): `28% tests passed, 26 tests failed out of 36`.

| Scenes | Result | Pixel read (want) | Why |
|--------|--------|-------------------|-----|
| `ol-{raytrace,reyes,zbuffer}` and `-slo`, `ol-mix-slolight-reyes`, `ol-mix-rslolight-reyes` (8) | **red** | (3.5, 1.75, 0.875) for (4.25, 3.5, 3.25) | the surface reads the last light's `Ol` (b's) on every light's pass: 7 * (0.5, 0.25, 0.125), the leak the powers of two expose; nothing per light is saved |
| `start-classic-{reyes,raytrace}` and `-slo` (4) | **red** | (0, 0, 0) for 0.5 | a light starts with `Ol` 0 |
| `start-ambient-{reyes,raytrace}` and `-slo` (4) | **red** | (1.125, 1.25, 1.375) for 1.5 | the ambient light starts with the classic light's stale `Ol` (0.25, 0.5, 0.75) * 0.5. The interpreter's ambient light read `Cl` and `L` as 0 in this probe too (no stale `L` or `Cl` showed in either format), so the red here is the `Ol` start |
| `start-area-{raytrace,reyes}` and `-slo` (4) | **red** | (0, 0, 16) for (2, 1, 16) | the bound light starts with `Ol` 0, so its Cl and the surface's mean `Ol` are 0; the 16 passes are there |
| `atmosphere-lit-{reyes,raytrace}` and `-slo` (4) | **red** | (1.5, 1.98, 0.70) for (0.5, 0.25, 0.125) | the atmosphere reads the last light's values |
| `cat-cone-{a,minus-a}-reyes` (`.rslo`, 2) | **red** | (1, 1, 1) for (1, 0, 1) and (0, 1, 0) | the interpreter's six-operand `illuminance` ignores its category: every light contributes |
| `atmosphere-unlit-reyes` and `-slo` (2), `cat-form{1,2,3}-reyes` and `-slo` (6), `cat-cone-{a,minus-a}-reyes-slo` (2) | green | | controls: nothing to leave for the atmosphere; the three unchanged category forms; the JIT's cone form honours its category (GitHub #200) |

(The first run of the `.slo` scenes read as red in the cone form and agreed with the `.rslo` values everywhere: the macro of `light-globals-scenes.cmake` tested a bare `SCENE` in `if()`, which names no variable inside a macro, so every scene used the `rslo` directory. It now quotes `"${SCENE}"`; the table above is the run after that fix.)

### Phase 4 implementation and green (T062 to T071)

Files: `shading.h` (by hand: `CShadedLight::savedOl`, the private static `clearLightGlobals`), `shading.cpp` (by hand: `clearLightGlobals` as a member, `Ol` = 1; `savedOl` allocated and saved at `jitIlluminateEnd` and `jitSolarEnd`; copied in by `enterLight`; `savedOl = NULL` at the two ambient allocations; `zeroLightGlobals()` called before the atmosphere), `execute.cpp` (by hand: `saveLighting` allocates and saves `savedOl`; the ambient allocation sets it NULL; the fifth `clearLightGlobals` call in `runAmbientLights`, between `prepare()` and `illuminate()`), `shaderOpcodes.h` (by hand: one `ILLUMINATION_COPYIN` macro for the three copy loops, which also copies `Ol`; `IlluminationCat2` runs `ILLUMINATION_RUNCATLIGHTS`), `photon.cpp` (by hand: `savedOl = NULL` for its ambient entry), `rslOps.h` (comment), `test_ol_wiring.cpp` (header reworded, assertion unchanged), `tests/shading_contract/case_area_light.cpp` and its new `ca_light_ol.sl`, the probes, `gen_scenes.py`, `light-globals-scenes.cmake` and its generated probes. Before T067 the macro was read: `ILLUMINATION2EXPR_PRE(lightCatPreExpr, runlightsExpr)` declares `lightCat` through `ILLUMINATION2RUNLIGHT_PRE` (operand 5) before it evaluates `runlightsExpr`, and has `P`, `N` and `costheta` (cos of the angle) in scope, so `runCategoryLights(P, N, costheta, lightCat)` takes exactly the cone variables the six-operand form sets up; the change is the one macro name. The scene value `Ol` of the recycled `CShadedLight` entries survives because only the `savedState` array is rebuilt on recycling.

Green: `LightGlobals_*` 36 of 36 on the first build (`~/.claude/bin/cpujob s059-t4-green ctest --test-dir build -L light_globals -j4`), identical from `.rslo` and `.slo`, on raytrace, reyes and zbuffer and in both mixed pairs; the contract case (`ShadingContract_AreaLightInterp` and `_Jit`, `_Controls`) passes with `savedOl`. Neighbours (T069): `-L 'shadow236|shading_parity|shading_contract|arealight|volume|shading_system'` 950 of 950; `-R 'LightCategory|LightSource|Photon|photon'` 83 of 83; and the whole everyday run (`-LE 'determinism-sweep|gi_determinism_long' -j4`, 294 s): **2144 of 2144**, the starting tree's failing set (empty) plus the two byte tests green with their re-captured references. Image check against `build/start-tree/outputs.sha256`: 2912 entries, **no image or data file changed**; the differences are the 38 files this phase adds (the 36 probes' own outputs and three `.gpm` files of the `PhotonRepeat*` tests that the `Photon` name filter ran) and the two `bake3d` point clouds of section 10. `-L architecture`: 45 of 45.

## 4a. Du, Dv and Deriv outside surface, displacement and volume (T020, the deferred part of ruling Q5)

Question: do `Du`, `Dv` and `Deriv` have a defined value in an imager, a transformation or a generic shader? Probes in `specs/059-light-globals-in-blocks/tools/probes/`, compiled with the starting `oshader` (the mask is not enforced), the imager rendered with `build/src/orender/orender` through `~/.claude/bin/cpujob s059-du-probe` (SHADERS at a scratch copy of `build/shaders` plus the probes, `DISPLAYS=build/src/display/file`, a 8 x 4 frame with no geometry, `Quantize "rgba" 0 0 0 0` for float output).

- **Imager** (the only one of the three the renderer executes: `src/ri/render/imager.cpp`, the pixel tile as one batch with `P` stepping by 1 per pixel). `du_imager.sl` returns `Du(comp(P,0))`, `Dv(comp(P,1))` and `Deriv(px, px)` as red, green and blue: **all 32 pixels read (0, 0, 0)**. The control `du_imager_control.sl` (same RIB, the imager writes `P` itself) reads (0.5 + x, 0.5 + y, 1) per pixel, so the imager does run and its varying input does vary: the derivative of a varying value is 0, not defined. **Decision: the imager stays excluded.**
- **Transformation**: `du_transformation.sl` compiles with the starting `oshader` (only because the mask is unenforced), but no global variable is visible in a transformation shader (`rslo.cpp`'s global table has no `SLC_TRANSFORMATION` scope: `P` is refused there), so there is no varying input to differentiate, and `src/ri`, `src/libshader/shading` and the loaders have no caller that executes the type (`SLC_TRANSFORMATION` appears only in the compiler and as the `transformation` module name in `irBuilder.cpp`). **Decision: excluded (cannot be executed).**
- **Generic**: the grammar has no `generic` keyword (`du_generic.sl` fails with `Parse error before 'generic'`), so no shader of the type can be written, and nothing executes it. **Decision: excluded.**

Consequence for T026: `Du`, `Dv` and `Deriv` (all overloads) gain `SLC_LIGHT` only: mask surface, displacement, volume, light. No ruling from the maintainer is needed; the decision follows the default of ruling Q5 ("a type that cannot be executed, or whose derivative reads 0 for a varying input, stays excluded").

## 11. Byte-comparison tool (T008)

`specs/059-light-globals-in-blocks/tools/compare_outputs.sh`:

- `compare_outputs.sh --make <manifest> <dir>... [--ext "tif exr ..."] [--all]` writes a sha256 manifest (`<sha256>  <key>`, sorted) of every file under the directories whose extension is in the list (default `tif tiff exr png rgbe hdr pm gpm tex tx tdl bkm ptc zfile shadow irr irc cache`; **T011 takes the final list from the baseline run's directory listing and records it here**; `--all` takes every file).
- `compare_outputs.sh <manifest> <dir>...` prints `ADDED`, `MISSING` and `DIFFERENT` lines and exits 1 on any, 0 when all match, 2 on an unreadable input (missing or empty manifest, no file found at `--make`, a missing directory, two directories with the same basename).
- Keys: the path relative to the directory when one directory is given; `<basename of dir>/<relative path>` when several are. So `cp -R` of each output directory into one parent `P` and `--make m P` gives the keys the live directories give when checked as `m D1 D2 ...`, whatever the live directories' location.

Mutation check (scratch input under the session scratchpad: `d1/a.tif`, `d1/sub dir/b.exr`, `d1/c.gpm`, `d1/ignored.txt`, `d2/a.tif`; the manifest was made from a `cp -R` copy `outputs/`, then checked against the live directories):

| Mutation | Result |
|----------|--------|
| none | `compared 4 manifest entries, 0 differences`, exit 0 |
| flip one byte of `d1/sub dir/b.exr` | `DIFFERENT d1/sub dir/b.exr`, exit 1 |
| delete `d1/c.gpm` | `MISSING   d1/c.gpm`, exit 1 |
| add `d2/new.png` | `ADDED     d2/new.png`, exit 1 |
| `--make` on an empty directory | error, no manifest written, exit 2 |
| empty manifest | error, exit 2 |
| missing manifest | error, exit 2 |
| two directories with the same basename | error, exit 2 |

(`ignored.txt` is not in the manifest and a change to it is not seen: only the extension list is compared.)

## 12. Inventory tool (T007)

`specs/059-light-globals-in-blocks/tools/inventory.sh`:

- Run: `inventory.sh [--oshader <path>] --out <dir> [--root <repo>] [--dso-dir <dir>] [--no-jit] [--min N]`. Compiles every `.sl` under `shaders/`, `tests/`, `src/`, `examples/` of the root (default: the worktree) to `<dir>/<relpath>/<name>.rslo` and, unless `--no-jit`, `.slo` (`--jit`), with `-I <root>/shaders/includes`; writes `<dir>/index.tsv` (`path, rslo_exit, slo_exit, first_message, rslo_sha256, slo_sha256`, `-` for a missing output). Default oshader: `<root>/build/src/oshader/oshader`.
- Compare: `inventory.sh --compare <dirA> <dirB> [--min N]` prints `CHANGED`, `REFUSED`, `NEWFAIL` (all differences, exit 1), and `new`, `gone`, `fixed` (informational), then `differences: N` on stderr.
- Exit 2 on an unreadable input (empty or missing index, fewer than `--min`, default 300, shaders compiled to `.rslo` in the run or in either index of a compare, a bad command line). `--min` exists to exercise the minimum on tiny inputs.

Small-input tests (scratch root of five sources: `shaders/matte.sl`, `shaders/plastic.sl`, `tests/x/spotlight.sl`, `tests/x/bad.sl` with a deliberate error, `src/libshader/tests/fixtures/light_globals/skipme.sl`, plus the five shadeop probes in a second round; `build/src/oshader/oshader` of the merged-tree build, no cpujob for so few compiles):

| Test | Result |
|------|--------|
| run with default minimum on 3 compiling shaders | `only 3 shaders compiled (need 300)`, exit 2 |
| run with `--min 3` | 5 sources (the fixture directory skipped), 3 compile, `bad.sl` and `probe.sl` listed as not compiled with their first error line, exit 0 |
| run with the five probes and `--dso-dir build/tests/plugins/shadeop` | all five compile in both formats |
| `--compare A A` | `differences: 0`, exit 0 |
| `--compare` of a run against a variant tree (matte source changed, plastic made to fail, `bad.sl` fixed, `lg_ok.sl` added, `lg_bad.sl` added and failing, `probe_two.sl` removed) | `CHANGED shaders/matte.sl rslo` and `slo`; `REFUSED shaders/plastic.sl rslo` and `slo`; `REFUSED` and `gone` for the removed probe; `NEWFAIL tests/visual/shaders/lg_bad.sl`; `fixed tests/x/bad.sl`; `new tests/visual/shaders/lg_ok.sl`; exit 1 |
| `--compare` with the default minimum on the tiny runs | exit 2 |
| `--compare` with an empty or a missing index | exit 2 |
| unknown option | exit 2 |

The full run (about 650 compiles) is T009 and goes through cpujob.


## 13. Phase 5: volume `illuminance` (T073 to T083)

Shaders: `tests/visual/shaders/lg_light_solar_cl.sl` (a solar light of Cl `c`, optional `__category`), `lg_volume_illum.sl`, `lg_volume_illum_cat.sl` and `lg_volume_cone.sl` (each sums `Cl * length(L)`; `length(L)` is 1 on a pass because a solar light's saved `L` is `-normalize(L)`). `gen_scenes.py` writes 16 volume scenes in both formats (32 probes, `LightGlobals_volume-*`): Interior and Exterior steps of a traced ray on spec 056's tilted-mirror geometry (3 hiders each, lights Cl 1 at world level, 2 in the mirror's block and 4 in the hit object's block), an Atmosphere (3 hiders; lights 1 and 2), the category form `illuminance("a", P)` and `("-a", P)`, the cone forms `(P, N, PI/4)` and `(P, N, PI/2)` in an Exterior step and in an Atmosphere, and a no-light control.

Closed forms and measured values (all 32 volume probes exact to 1e-6, first run, `.rslo` and `.slo`, `-L 'light_globals|volume'`: 264 of 264 passed with the earlier phases' probes; no probe missed its closed form):

| Scene family | Closed form | Measured |
|---|---|---|
| Exterior, Interior (raytrace, reyes, zbuffer) | target colour + 3 (lights 1 + 2; the hit object's light 4 never runs) | (3.2, 3.6, 3.4) |
| Atmosphere (3 hiders) | surface colour + 3 (the surface's lights) | (3.2, 3.6, 3.4) |
| category `"a"` / `"-a"` (Exterior) | + 1 / + 2 | as stated |
| cone `PI/4`, Exterior | + 0 (N is 0 in the step: no light selected) | target colour |
| cone `PI/2`, Exterior | + 3 (single-precision `PI/2` is a hair above pi/2, so every light is selected: a rounding artefact pinned as measured) | + 3 |
| cone `PI/4` and `PI/2`, Atmosphere | + 3 (N is the surface's, lights on its normal axis) | + 3 |
| no light on the spawning surface | colour passes through (the body does not run) | target colour |

Red evidence (T075): `build/start-tree/oshader` refuses `lg_volume_illum.sl`: `Variable "Cl" is not valid in this shader type` (and `L`, `Function "length" is not found`, `Confused by earlier errors`); the rebuilt oshader compiles all four, both formats.

Mutations (T076), each reverted (`cmp` with the saved file identical, no `MUTATION` text left) and the tree rebuilt green (264 of 264):

| Mutation | Failing probes |
|---|---|
| (a) `if (currentShadingState->volumeSegment) return;` after the lighting gate in `iterateLights` | 18 (every Interior/Exterior probe in both formats, the two category and the PI/2 Exterior probes) |
| (b) the `L` copy dropped in `enterLight` and in `ILLUMINATION_COPYIN` (the first attempt did not compile under `-Werror`, fixed with `(void)` uses) | 28 (those 18 plus all the Atmosphere probes, both formats) |

`closuremode` `closures` observation (not specified by this spec): with `Option "shade" "closuremode" ["closures"]` (and `both`, and with a `Bxdf "diffuse"` governing) the volume `illuminance` still adds the lights: the Atmosphere and Exterior pixels stay (3.2, 3.6, 3.4). In these scenes the surface is `constant`, which does not emit closures, so IR-017 renders it as colour and the surface step (and its lighting gate) is not taken; whether a closure-capable surface's volume step would be gated was not measured, since no shipped shader is closure-capable (spec 035 FR-017). Reported as a finding, not changed.

Old-`.slo` and FR-021 evidence: section 8. Architecture check: `-L architecture` 45 of 45.

## 14. Phase 6: the merged tree, the new baseline and the closing runs on macOS (T087 to T093)

### 14.0 The merged tree (before any Phase 6 task)

The maintainer merged master `f2239f76` (spec 054, GitHub #169, #234 and others) into the branch (`40b717d5`). Rebuilt with `~/.claude/bin/cpujob s059-p6-build cmake --build build --config Release -j4` (exit 0), then
`-L 'libshader|light_globals|volume'` (296 of 296) and `-R 'Shaders_BytesUnchanged|ShaderCompilerImmutability'` (2 of 2): **green on the first run**. Master edited `quadlight.sl` and `spherelight.sl` (#169) without new references and `spherelight` is one of the 27 re-captures: both byte checks still pass (nothing to report). No `light_globals` or `volume` probe moved, the raytrace ones (cell-shaded by default on master now, gotcha 50) included, and no scene was given `camerahits "hits"`.

### 14.1 The new baseline: master `f2239f76` (replaces `1e4c5b47` for T088, T090 to T093 and T096)

Built in a scratch worktree, `/Volumes/Projects/Development/CLI/openrender-worktrees/059-base-f2239f76` (`git worktree add --detach ... f2239f76`; nothing edited in it, nothing in the main checkout), configured with a bare `cmake -B build -S .` (the same vcpkg environment as the 059 tree: `VCPKG_ROOT`, the shared `VCPKG_INSTALLED_DIR`; Release, JIT on, OIIO off), built with `~/.claude/bin/cpujob s059-base2-build ... -j4`.
Captured into `build/base-f2239f76/` in the 059 worktree (what `build/start-tree/` holds, which stays as it is):

| Artifact | Value |
|---|---|
| everyday run (`s059-base2-everyday`, `-LE 'determinism-sweep|gi_determinism_long' -j4`), `baseline-everyday.log` | **2246 of 2246 passed**, 313.64 s, one test skipped by its own rule (`LibShader_Format_rslo_lower_minor`); the failing set is empty |
| sweep, two halves at `-j2` (`-I 1,424`, `-I 425,847`), `baseline-sweep-{a,b}.log` | **847 of 847 passed** (424 in 623.47 s, 423 in 123.13 s); the sweep is 847 entries at master, not 785 |
| `outputs/` and `outputs.sha256` | 3054 image and data files of the same 15 output directories as section 7a (the same extension list, with `ptc`), manifest by `compare_outputs.sh --make` |
| hermetic `oshader` and `lib/` | copied with its three shared libraries (`libshader_compiler`, `libRIBShadeop`, `libRIBCommon`), rpaths rewritten to `@executable_path/lib` and `@loader_path`, ad-hoc signed; it compiles `.rslo` and `--jit` |
| `inventory/`, `inventory.log` | `inventory: 349 sources, 349 compile to .rslo, 349 to .slo` (the 337 of section 5 plus master's 12 new test shaders), exit 0 |
| `*.rslo`, `*.slo` | the 137 and 137 of `build/shaders/` |
| `op_symbols.txt` | 261 symbols, identical to `build/start-tree/op_symbols.txt` (spec 054, #169 and #234 added none) |
| `versions.txt` | `kRendererServicesVersion` 2.6.1, `RSLO_FORMAT` 2.0.0, `SLO_FORMAT` 2.1.0 with `SLO_FORMAT_MINOR_BASE` 0: unchanged from `1e4c5b47` |

Starting failing sets (section 3) at the new baseline: macOS empty; Linux in section 15.

### 14.2 T087: the anchors

By text, in the merged tree (line numbers of the task list are stale since master's merge): gotcha 48 is at `CLAUDE.md:1136` (unchanged number, its text edited), gotcha 46's #126 sentence at `:1121`, the 057 `Recent Changes` bullet is now at `:1317`, the Testing block's sweep line at `:403` (847 entries before, 915 now), spec 035's own bullet at `:1314` ("785 entries (24 new...)", left as written), gotcha 50 (spec 054) at `:1160`; `DEVNOTES.md`: the spec 057 row at `:37`, the two open items about `illuminance` at `:156` and `:175` (both now `[x]`), `NEWS.md` `## Unreleased` at `:3`.
Rebuilt and run: `-L libshader`, `-L light_globals` and `-L volume` green (14.0 and the everyday run of 14.4).

### 14.3 T088: the inventory on the final tree

`~/.claude/bin/cpujob s059-inv-final inventory.sh --out build/inv-final --dso-dir build/tests/plugins/shadeop`: `inventory: 365 sources, 365 compile to .rslo, 365 to .slo`, exit 0 (log `build/inv-final.log`). `--compare build/base-f2239f76/inventory build/inv-final` (`build/inv-final-compare.log`): **no `REFUSED`, no `NEWFAIL`**; 16 `new` (the `lg_*.sl` probes of Phases 4 and 5 and `ca_light_ol.sl`, all compile) and **98 `CHANGED` = 49 shaders in both formats**. 47 are the shaders of section 6 (T051), unchanged in cause. **Two more are moved and are not in T051**:

- `tests/cellshading/shaders/cell_time_light.sl` (master, spec 054) and `tests/visual/shaders/visibility169_light.sl` (master, #169): test shaders written after T051 that contain a light construct. Both are the same LICM reorder as the 44 of section 6: the `solar` (or `illuminate`) line moves down past pure instructions that now run before the block (`sort` of the two Code sections is identical, so no instruction is added, removed or changed): `cell_time_light` 4d3 / 10a10, `visibility169_light` 2d1 / 4a4. Neither has a reference (`tests/shaders/references` holds the shipped 137), no byte test names them, and the scenes that use them are byte-identical (14.4). **Accepted by the maintainer on 2026-11-30** (reported as a finding by this task; the moved-shader count is 49).

### 14.4 T089, T090, T091: the everyday run, the byte comparison and the sweep

- Everyday (`~/.claude/bin/cpujob s059-full ctest -LE 'determinism-sweep|gi_determinism_long' -j4`, `build/final-everyday.log`): **2316 of 2316 passed**, 284.89 s, the one skip as at the baseline. Against the baseline's 2246: 70 tests added (`LightGlobals_*` 68, which include the 32 volume probes, and `LibShader_LightGlobalsScope` and `LibShader_LightLoopPasses`), **none removed**, none renamed (`comm` of the two `ctest -N` name lists).
- Byte comparison (`compare_outputs.sh build/base-f2239f76/outputs.sha256 <the 15 directories>`): 3054 manifest entries, **147 differences, all explained**: 4 `DIFFERENT`, the `017_texture3d_bake3d_probe.ptc` of `visual/sphere-texture3d-bake3d-reyes{,-slo}` and of their two `determinism-sweep` copies, the known unstable point cloud (GitHub #102: it differs between two runs of one tree, section 10; the scene's `.tif` is identical); 143 `ADDED`: 136 are the outputs of the 68 new scenes (each written once by its `LightGlobals_` test and once by its sweep entry) and 7 are stale files left in the 059 build directory by runs of 2026-11-27 (four `arealight/work/AreaLight_EmitterMotion_GridTime/*.tif`, three `gi_determinism/work/PhotonRepeat*/...gpm` of the opt-in long forms), not written by these runs. **No image or data file of a baseline scene differs.** The 47 moved shaders, `cell_time_light` and `visibility169_light` included, change no pixel.
- Sweep (two halves at `-j2`, `build/final-sweep-{a,b}.log`): **915 of 915 passed** (458 in 514.38 s, 457 in 125.47 s). Entry by entry against `build/base-f2239f76/baseline-sweep-{a,b}.log`: the 847 baseline entries are all present and passed on both, and the 68 new ones (`DeterminismSweep_lightglobals-*`) passed.

### 14.5 T092 and T093: the architecture check and the audit

- `~/.claude/bin/cpujob s059-arch6 ctest -L architecture`: 45 of 45; `git diff --stat f2239f76 -- tests/architecture` is empty (the allowlist and the metrics baseline are unchanged, SC-008).
- Audit, `git diff f2239f76 -- tests src/libshader/tests` (98 files: 63 added, 35 modified) and the untracked files, read for a widened threshold, a `DISABLED` property, a removed or relabelled test or a reference outside T051's list: **no threshold changed** (every tolerance in a `+` line belongs to a new probe: 1e-6); **no test removed or relabelled** (the diff of the two lists of test names, 14.4); the 35 modified files are the 27 `tests/shaders/references/*.rslo` and `reference/macos/shaders.sha256` (the 27 shaders of section 6), `src/libshader/tests/CMakeLists.txt` (two tests added), `tests/visual/CMakeLists.txt` (an include added), `tests/visual/determinism-scenes.cmake` (pure additions, 0 removed lines), `tests/shading_contract/CMakeLists.txt` and `case_area_light.cpp` (one case added), `tests/shading_parity/test_ol_wiring.cpp` (its comment reworded, its assertion unchanged: "The assertion is unchanged") and `test_illumination_emitter.cpp` (cases added). **One `DISABLED` appears, in a new file**: `tests/visual/light-globals-scenes.cmake` disables a `.slo` probe only in a build with no LLVM, the pattern of `lightsource-scenes.cmake` and `arealight-scenes.cmake` (a `.slo` scene without the JIT would silently run the interpreter and pass): it disables nothing in this build. No reference other than those of section 6 changed.

### 14.6 T100 and T101: the CLAUDE.md edit and its announcement

Edited only in this worktree, on the merged tree's CLAUDE.md (by text, the line anchors being stale): gotcha 48 extended, no gotcha added; gotcha 46's #126 sentence and the 057 `Recent Changes` bullet corrected (#126 is closed on GitHub and does not reproduce, research M1); one sentence added to gotcha 12 (the interpreter's 6-operand form honours its category since 059) and to gotcha 36 (a volume step may run an `illuminance`); the sweep count of the Testing block 847 to 915 (847 on master + 68); a 059 entry in `Active Technologies` and `Recent Changes`. Gotchas 23, 28 and 49 were read and need no change: 23 and 28 describe the services boundary (no step: FR-021) and 49 describes the Bxdf slot and substitute, not the lighting gate (the gate is in the `closuremode` paragraph of the Architecture section, unchanged, and the new gotcha 48 paragraph says what it does to a volume step).
**Gotcha 50 against gotcha 48 (the check asked for):** 50 says `closuremode` and `Bxdf` shade a cell like any grid (the consumer receives the trees of the grid's vertices, ray type `None`). 48 now says the lighting gate brackets only the surface step's own execution and that a volume step starts with the gate open, measured with a `constant` surface and with a governing `Bxdf`. The two agree: a cell is shaded by `shadeGridStratum`, which calls the same `shade()`, so the same surface step, gate and volume steps run once per grid; 48 states that sentence ("a camera hit shaded as a cell runs the same steps, once per grid") and cites 50. Neither contradicts the other, and 50 is not edited.
**Measured, closuremode observation (T076, completed at Phase 6):** the volume probes under `Option "shade" "closuremode"` `closures` and `both`, with a governing `Bxdf "diffuse"` in the surface block (no consumer, IR-026: the substitute surface): Atmosphere (3.2, 3.6, 3.4) in every combination and Exterior equal between `color` and `closures`. A closure-capable surface is not measured: none is shipped.

**T101 announcement (for the coordinator to send to the other sessions):**

> Spec 059 edited CLAUDE.md in its worktree (nothing in the main checkout yet): gotcha 48 is extended (`Ol` per light and 1 before each light, the atmosphere zeroing, volume `illuminance` as an extension beyond RISpec 3.2 with its cone forms, the compile-time construct and builtin-mask checks, ConstFold/CSE/LICM and `irOperandOutputs()`); gotcha 46's sentence and the 057 Recent Changes line about GitHub #126 now say it is closed and does not reproduce; one sentence each was added to gotchas 12 and 36; the Testing block's determinism-sweep count is 915 (847 + 68); and a 059 entry is added to Active Technologies and Recent Changes. A session that edits gotchas 12, 36, 46 or 48, the Testing block's sweep line or the top of Recent Changes (spec 043, the one still in flight, among them) should rebase its text on the merged result; spec 054's gotcha 50 is untouched.

## 16. SC-001 to SC-015: what closes each

| SC | Closed by | Result |
|----|-----------|--------|
| SC-001 | T057, T058, T068: `LightGlobals_ol-*` and `ol-mix-*` | exact closed forms, a light that sets `Ol`, one that does not (1) and a mixed pair, no leak, `.rslo` and `.slo` |
| SC-002 | T014 to T019, T028: `LibShader_LightGlobalsScope` | each refusal fixture is one error naming the construct and the shader type; the unused-function and `loc_illum_*.slh` fixtures compile, the former's bytes equal the control's |
| SC-003 | T058, T068, T076: every probe in both formats | identical probe pixels from one closed form each (68 probes, 32 of them volume) |
| SC-004 | T077, T078, T091 | the 68 new scenes are identical at `-t:1`, default, `-t:2`, `-t:4` and `-P:2`; sweep 915 of 915 on macOS and on Linux |
| SC-005 | T089 to T091 (14.4) | 3054 baseline files compared: the only differences are the known `bake3d` `.ptc` pair (GitHub #102) and the new scenes' own outputs; the sweep equals the baseline entry by entry (847) plus 68 |
| SC-006 | T009, T030, T054, T088 (14.3, section 5) | 349 of 349 sources of the baseline and 365 of 365 on the final tree compile, no refusal; `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` pass on macOS after the 27 re-captures and on Linux after T099 (section 15); the moved shaders are justified one by one in section 6, plus the two of 14.3 reported for acceptance |
| SC-007 | T033 to T038, T049, T037: `LibShader_LightLoopPasses`, `LibShader_IlluminationOperands` | the folded loop and the hoisted `lightsource()` reader are pinned on emitted code; an unresolvable `illuminance` fails the JIT compile with a message naming it |
| SC-008 | T031, T055, T071, T082, T092, T093 (14.5) | no threshold widened, no test disabled or removed (2316 vs 2246 tests, 70 added, none removed), `-L architecture` 45 of 45 on both platforms, `tests/architecture` diff against master empty |
| SC-009 | T006, T079 to T081 (section 8) | versions and the 261 `op_*`/`rsl_*` symbols unchanged; 27 of 27 old-`.slo` renders byte-identical, mutation detected |
| SC-010 | T094 to T099 (section 15) | GCC 13.3, `-Werror`, Ubuntu 24.04: build exit 0 with the one warning the baseline has (`test_photon_smoke.cpp:124`); the failing set equals the Linux baseline's (`TextureTile_RenderByteIdentical`, GitHub #45) after T099 |
| SC-011 | T034, T048, T051, T053, T054, T099 | the IR test pins the `lightsource()` destination read; `brushedmetal` and `cel` move, each justified (section 6), references re-captured on macOS and on Linux |
| SC-012 | T017, T018, T030 | each mask fixture is refused with one error per call site at its location; none of the 349 baseline and 365 final sources is refused |
| SC-013 | T034, T046, T047, T050 | `gather`, `gatherElse` and `gatherEnd` are boundaries, pinned by IR tests; the shaders that moved for it are in section 6 |
| SC-014 | T036, T038, T045, T050 to T053 | both halves of the `else` rule pinned (red on the starting code, green controls, a mutation run for the branch-write case) |
| SC-015 | T038a, T042a to T042d, T051 to T053 | the hoisting rule pinned by a case per loop kind and a negative case per soundness condition, guarded by the mutation runs of the fix |

## 15. Linux (Ubuntu 24.04, GCC 13.3, LLVM 18.1.3, `-Werror`): T094 to T099

Host `juvenal@ubuntu-2404-desktop.v2-labs.io`, 2 cores, one chain of this spec at a time, every job through the remote `~/.claude/bin/cpujob` at `-j2` (the host is shared: other sessions' jobs held its lock for long stretches, so the 059 jobs queued behind them; no job timed out and none was re-run). Configure `cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF`.

- **T094, the trees.** `tools/sync_linux.sh` (copied from spec 057's with its refusals: it runs against exactly `/home/juvenal/Projects/Development/CLI/openrender-059` and refuses `openrender`, `cellar`, `shrimp`, `openrender-029`, `openrender-038`, `openrender-059-base` and any other) synced 5910 files, `sha256sum -c` on the host: all OK. `tools/export_linux_base.sh` (`git archive f2239f76` piped over ssh into an empty `openrender-059-base`, which it alone may touch) exported 5752 files, checked on the host against a manifest made here from a scratch extraction: all OK.
- **T096, the Linux baseline (master `f2239f76`, tree `openrender-059-base`).** Build exit 0 (one GCC warning, `tests/arealight/test_photon_smoke.cpp:124`, `ignoring return value of system()`, spec 057's file); everyday run (`-LE 'determinism-sweep|gi_determinism_long' -j2`, 912.65 s): **2246 of 2247 passed, the failing set is `TextureTile_RenderByteIdentical` (GitHub #45)**, one skip (`LibShader_Format_rslo_lower_minor`); sweep in two halves: **847 of 847** (423 in 1404.14 s, 424 in 229.13 s).
- **T095, T097, the 059 tree.** Build exit 0 with `-Werror`, the same one warning as the baseline and no new GCC 13 warning (array-bounds, sign-compare, `-Wnull-dereference`). Everyday run (914.56 s): **2315 of 2317 passed; the two failures are `TextureTile_RenderByteIdentical` (the baseline's set, #45) and `Shaders_BytesUnchanged`, red until T099**; 2317 = the baseline's 2247 + the 70 new tests. Sweep in two halves: **915 of 915** (457 in 1404.70 s, 458 in 233.18 s).
- **T098.** `-L light_globals` 68 of 68, `-L volume` 234 of 234, `-L arealight` 272 of 272, `-L architecture` 45 of 45, all green.
- **T099, the Linux references.** `ShaderCompilerImmutability` passes on Linux as it is (its `.rslo` references are the same files as macOS's: the `.rslo` text is the same on both). `Shaders_BytesUnchanged` failed only because `reference/linux/shaders.sha256` still held the 27 moved shaders' old lines. `check_shaders_bytes.cmake -DMODE=capture-differences -DRECAPTURE=ON -DPLATFORM=linux` on the Linux tree (the arguments of `si_capture_shaders`; run directly, a 0.5 s hashing script, because the remote lock stayed busy with another session's jobs; the queued `cpujob` copy of the same command is idempotent) rewrote `src/libshader/tests/reference/linux/shaders.sha256`, brought back with `rsync -c`: **54 lines changed (27 shaders times `.rslo` and `.slo`), exactly the 27 shaders of section 6; no other Linux line moved, and for each of the 27 the Linux `.rslo` hash equals macOS's new one** (the `.slo` bitcode differs by platform, as before). `oshader_help.txt` is the same as macOS's. Then on the Linux tree `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `SloinfoGoldenOutput` and `ShaderMetadata_Shipped`: 7 of 7 (with the two `Sloinfo_MetadataApiOnly` tests).

**The Linux failing set after T099 equals the Linux baseline's: `TextureTile_RenderByteIdentical` (#45) alone.**
