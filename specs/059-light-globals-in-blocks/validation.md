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
- Linux: filled by the Linux baseline task.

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

One subsection per shader, filled when a shader moves (expected: `brushedmetal`, `cel`, the sets of T045, T047, T049).

## 7. Sweep entry counts

Starting tree: 785 entries, 785 passed (T012, section 3). The closing runs add the new entries.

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

T079 compares against these.

## 9. macOS and Linux results

Filled at the closing phases.

## 10. Findings reported to the maintainer

None yet.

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
