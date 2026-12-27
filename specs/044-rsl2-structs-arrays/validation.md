# Validation record: spec 044, RSL 2.0 layer 1 (structs and resizable arrays)

The branch's history was rewritten on 2026-12-22 to remove the Linux validation host's name, address and home path (the maintainer's decision). The commit hashes below are the rewritten ones; the CI runs named here ran on the earlier commits, whose source trees are the same.

Written during implement, Phase 1 onward. Every command is run through `~/.claude/bin/cpujob`. "Starting tree" means the master commit below.

## Starting tree (T001)

- Starting master commit: `ad02c752c5409cb82da63f2492dab599798dd889` (`Merge pull request #424 from juvenal/fix/403-pass-void-builtin-args`), merged into the branch as `42f575d7`.
- Date: 2026-12-21.
- `gh issue view 403`: state CLOSED. `git merge-base --is-ancestor origin/master HEAD`: succeeds (origin/master fetched on 2026-12-21, still `ad02c752`).
- #403's change (`e1d7975a`) is on the branch: `irResultIsRead()` and the "o=" branch of `irOperandOutputs()` in `src/libshader/compiler/passes/irOutputs.cpp`, its use in `collectLive` (`passDCE.cpp:41`). #404 (#157) is in the tree: the `fresnel` branch of `emitFunction()` (`llvmEmitter.cpp:2658`) reads its first argument from the result slot (`auto *I = dst`) and the other operands from index 0.

## Pass statements (T002)

| # | Statement of the plan | State | Where |
|---|---|---|---|
| 1 | `irBuilder.cpp` gives every opcode except a short control-flow list a `result` slot, the first token after the prototype | CONFIRMED | `irBuilder.cpp:295-317` (the list: return, for, forbegin, forend, if, else, endif, illuminance/end, illuminate/end, solar/end, gatherHeader, gather, gatherElse, gatherEnd, break, continue) |
| 2 | A void builtin ("o=" prototype: fresnel, debug, printf, setcomp, setxcomp, setycomp, setzcomp) keeps its first argument in `IRInstr::result`, not in `operands` | CONFIRMED | consequence of 1; `llvmEmitter.cpp:2654-2658` comment and code (`I = dst`, other arguments from operand 0) |
| 3 | `collectLive` special-cased `printf` only | CHANGED by #403 (as the plan expects) | `passDCE.cpp:41`: `if (irResultIsRead(instr)) live.insert(instr.result);` the printf test is gone |
| 4 | `irOperandOutputs()` did not list the `fresnel` outputs | CHANGED by #403 | `irOutputs.cpp:46-55`: for an "o=" prototype the operands whose prototype character is upper case (Kr, Kt, R, T) are returned; `texture3d` channel values from operand 4 (`irOutputs.cpp:80`) |
| 5 | The emitter read operands from index 0 as if the first argument were among them | CHANGED by #404 | `llvmEmitter.cpp:2654-2680`: `I` from `dst` (the result), `N` at operand 0, `eta` 1, `Kr` 2, `Kt` 3, `R`/`T` 4/5 |
| 6 | The mechanism #403's fix added for "the result slot is read" | `irResultIsRead(instr)` (`irOutputs.cpp:30`): true when the prototype starts "o=" and the first argument's character is lower case; false for an upper-case first argument (`setcomp`'s vector, a definition) and for every instruction with a real result | `irOutputs.h` |

No CHANGED statement makes a later task wrong. Observations for later phases (not a STOP): (a) `irResultIsRead` is driven by the prototype, so a new array opcode that keeps its array in the result slot is read by DCE only if its prototype is "o=" with a lower-case first character (T130 must either give `push`, `resize`, `reserve`, `rastore` and `chkstore` such prototypes or extend `irResultIsRead`); (b) the "o=" branch of `irOperandOutputs()` returns before the opcode-specific lists, so a void opcode lists its outputs by upper-case prototype characters only (`pop` has a value result and is listed by T130 in the later branches).


## Build trees (T004)

`build-base` is configured and built once from the starting tree and is never rebuilt, reconfigured or touched again. `build` is the working tree.

## Phase 1: baselines (macOS)

### T004, T005: the frozen base tree and the byte baseline

- `build-base`: `cpujob 044-base-configure cmake -S . -B build-base`, then `cpujob 044-base-build cmake --build build-base --config Release -j4` (exit 0; log `build-base/044-base-build.log`). Built from the starting tree; never rebuilt, reconfigured or touched again. VCPKG_ROOT is `~/.vcpkg` and the install directory the shared one, as the root CMakeLists detects.
- Byte tests on `build-base` (`cpujob 044-base-bytes ctest --test-dir build-base -j4 -R '^(Compiler_Bytes137|Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|ShaderMetadata_Shipped)$'`): 5 of 5 passed (log `build-base/044-base-bytes.log`).
- `ctest -N` on `build-base`: `-L '^determinism-sweep$'` 1067 tests, `-L '^determinism$'` 179 tests (the bases for Phase 12).
- `oracle/bytes-base-macos.sha256`: `shasum -a 256` of every `.rslo` and `.slo` of `build-base/shaders` (59 + 59) and `build-base/tests/shaders/probes` (79 + 79): 276 files, 138 shaders in both formats.

### T006: the `.sl2` rule

`build-base/src/oshader/oshader -o x.rslo probe.sl2` and `--jit -o x.slo probe.sl2` compile an RSL 1 source with that extension (exit 0, both objects written). Walkers of the tree: only `Compiler_NoNewShadowWarnings` (`src/libshader/tests/test_no_new_shadow_warnings.cpp:75-86`) walks `shaders/` and `tests/` for `*.sl` (`extension() == ".sl"`); the other `GLOB_RECURSE` and `recursive_directory_iterator` users read named trees (`src/`, `tests/rslcompile`, `tests/rslshade`, `tests/link`, `tests/architecture`, `tests/plugins`, `tests/unit/imageio`) for other extensions, and none lists `*.sl2`. The rule holds; the skip list is not edited.

### T007 and T008 so far (macOS, `build-base` unless stated)

- Bison: `bison -v` on `rslo.y` (prefix `rslc`, the Homebrew bison the build uses) reports `State 106 conflicts: 1 shift/reduce`, the one `%expect 1` declares (line 62).
- D-a on the starting tree: `oshader -o da.rslo` of `void f(float a[], b)` fails with `Array size for "a" is invalid (-1)` at each of its two uses (exit 3).
- D-b on the starting tree, under lldb: `Process stopped, EXC_BAD_ACCESS (code=1, address=0x0)` in `CArrayMove::getCode(__sFILE*, CVariable*) + 596` (`libRSLCompile.1.dylib`), after the warning `Useless binary expression`: a null pointer virtual call, `ldr x8, [x23]` with x23 null. The line of the null operand is task T022's to read.
- D-c on the starting tree (probe `surface dc(float mode)`: `float w[300]` and `float c[200]` filled with `i / 512`; mode 0 outputs `color(w[0], w[256], w[299])`, mode 1 `color(c[0], c[100], c[199])`; a 16 x 16 reyes image, `-t:1`): `.slo` mode 0 gives (0, 0.5, 0.583984) in every pixel, correct. `.rslo` mode 0 gives red = w[0] varying across the image (7 distinct values, 0.279 to 0.494, expected 0) while green and blue are right: the defect shows at element 0 and not at the last elements, so a probe that reads only the last element would pass with it. Mode 1 (the 200-float control) is correct in both formats (0, 0.195312, 0.388672).
- T007 token scan: see the earlier table; the two hits for `->`, `struct` and `resize` are the C++ headers `src/libshader/tests/loader_harness.h` and `loader_support.h`, not shader sources. A second scan of the shader text embedded in test C++ sources (raw strings and adjacent literals, 1259 files, 38 files with shader text) found no `struct`, `arraylength`, `resize`, `push`, `pop`, `reserve` or `capacity` call; its 8 `->` hits are comment arrows (`-> PARAMETER_...`, `-> %d random`), not field access.

### T012: the oracle self-test (build-base, macOS)

`oracle.py --build build-base --record selftest --sample 12 --jobs 2` recorded 12 scenes (24 renders, 0 unstable); `--check selftest --sample 12` rendered them again: 0 differing, exit 0. With `--override examples/rib/tests/arealight-controls-precedence-light-slo.rib=<a copy with its Format width raised by one>` the check printed `DIFF  examples/rib/tests/arealight-controls-precedence-light-slo.rib [case A]` and `arealight-controls-precedence-light-slo.tif: differs`, exit 1. The transcript is `oracle/selftest-evidence/t12-selftest.txt`; `oracle/selftest-*.json` and the unstable list were deleted. (Note: the one non-zero scene of the sample, `tests/direct/scenes/dr-vh-edf-os.rib` exit 255, is in the base's 37; see T013.)

### T013, T018: the oracle bases

| | macOS | Linux validation host |
|---|---|---|
| scenes | 1336 | 1336 |
| exit 0 / exit 255 | 1299 / 37 | 1299 / 37 (the same 37) |
| unstable (two renders differ) | 0 | 0 |
| record | `oracle/base-macos.json` | `oracle/base-linux.json` |

- The scene set is 042's plus `tests/shading_contract/scenes/*/*.rib`, `tests/direct`, `tests/arealight`, `tests/networks` (the 042 and 052 bases hold 1144). 042's tool took its shader search path from nine fixed directories; this one adds every `build/tests/**/shaders` directory (to depth 3) after them and before `build/shaders`, so the suites above find their shaders. Rule: a name that two of these directories share would be served by the first; the shaders of `tests/rsl2/` end in `.sl2` and are named `repair_*`, `rsl2_*`, so they collide with nothing.
- The 37 exit-255 scenes: the 14 of the 042 and 052 bases (`examples/rib/bowl.rib`, `examples/rib/bunny.rib`, `examples/rib/gumbo.rib`, `examples/rib/killeroo.rib`, `examples/rib/teapot.rib`, `examples/rib/tests/csg-malformed-bogus-operation.rib`, `examples/rib/tests/csg-malformed-nested-in-primitive.rib`, `examples/rib/tests/csg-malformed-unmatched-solidend.rib`, `examples/rib/tests/csg-procedural-missing-archive.rib`, `examples/rib/vasegallery.rib`, `examples/rib/woodpot.rib`, `tests/gi_determinism/scenes/miss-probe-slo.rib`, `tests/gi_determinism/scenes/miss-probe.rib`, `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib`) and the 23 this scene set adds (`tests/arealight/scenes/archives/leaf-quad.rib`, `tests/arealight/scenes/archives/leaf-two-quads.rib`, `tests/arealight/scenes/delayed/arealight-delayed-emitter.rib`, `tests/arealight/scenes/leak/leak-missing-arealight.rib`, `tests/arealight/scenes/leak/leak-missing-light.rib`, `tests/arealight/scenes/leak/leak-wrongtype-arealight.rib`, `tests/arealight/scenes/leak/leak-wrongtype-light.rib`, `tests/direct/scenes/dr-fb-error-orender.rib`, `tests/direct/scenes/dr-vh-diffuse-edf.rib`, `tests/direct/scenes/dr-vh-edf-bright.rib`, `tests/direct/scenes/dr-vh-edf-os.rib`, `tests/direct/scenes/dr-vh-edf.rib`, `tests/direct/scenes/dr-vh-holdout-full.rib`, `tests/direct/scenes/dr-vh-holdout-half.rib`, `tests/direct/scenes/dr-vh-holdout-implicit-matte.rib`, `tests/direct/scenes/dr-vh-holdout-implicit.rib`, `tests/direct/scenes/dr-vh-presence-alone.rib`, `tests/direct/scenes/dr-vh-presence-os.rib`, `tests/direct/scenes/dr-vh-presence.rib`, `tests/direct/scenes/dr-wo-lens.rib`, `tests/direct/scenes/dr-wo-pinhole.rib`, `tests/shading_contract/scenes/camera_ray_type/dso.rib`, `tests/shading_contract/scenes/camera_ray_type/implicit.rib`). They fail the same way on both platforms and twice in a row, so they are a stable base (the oracle compares status and files). They are listed in `oracle/base-<platform>.txt`. Their reason was not investigated and nothing was filed.
- Compared with spec 052's macOS base on the 1144 shared scenes: 708 are identical in status and file hashes and 436 differ. 433 of the 436 have no `PixelFilter` statement (690 of the 708 identical ones have one): the cause is the default pixel filter becoming `gaussian 2 2` (commit `7372accb`, GitHub #166, merged after 052's base). The other 3 are `examples/rib/tests/volume-interior-fog-glass-sphere-{raytrace,reyes,zbuffer}-slo.rib`, which the JIT `fresnel()` argument fix `55c8ee4f` explains by its subject (not rendered separately to confirm). The starting tree of this spec is master `ad02c752`, so these are master's changes; they were not isolated by a render with 042's search path.
- `excluded-scenes.txt` lists no scene (every scene was stable on both platforms).
- The slowest scene is `tests/direct/scenes/dr-secondary-environment.rib` (919 s per render on macOS, 446 s on Linux; the two renders of it run at once under `--jobs 2`). Both records finished inside one cpujob run (no exit 124).

### T008 item 5: the lane count (a temporary print at the end of `CShadingContext::interpret`, removed; `build`, `-t:1`, `.rslo`)

A surface that calls `calculatenormal(P)`, `Du(u)` and `Dv(v)`, on a patch that covers a 16 x 16 pixel image (`ShadingRate` 1, `Option "limits" "gridsize" [1024]` so the grid is not split), printed `numVertices` and the shading state's `numRealVertices`:

| case | numVertices | numRealVertices |
|---|---|---|
| reyes, one 17 x 17 grid | 289 | 289 |
| zbuffer, one 17 x 17 grid | 289 | 289 |
| raytrace, `camerahits` `hits` (a derivative shade: 256 hits, three vertices each) | 768 | 256 |
| raytrace, `camerahits` `cells` (the default; a 9 x 9 cell grid) | 81 | 81 |

So the lane count of a grid is its vertex count, and a per-hit raytrace shade runs three times as many lanes as it has real points (R16 item 5; T133 re-measures the memory with real arrays).

### T007 whole-array counter (a throwaway `fprintf` in `rslo.y`, built in `build`, reverted)

The two parser sites (`rsloAssignmentStatement`'s first rule, for an array target and for a bare array identifier on the right; and the `==` and `!=` rules, for a bare array identifier on either side) printed a `044-COUNT` line. A control shader (`float a[2], b[2]; a = b; if (a == b)`) printed all three lines, so the counter works (RSL 1 accepts both forms). Run over the 138 shaders of `shaders/` and `tests/shaders/probes/` (`.rslo`, `oshader -I shaders/includes`): 0 whole-array assignments and 0 whole-array comparisons, 0 compile errors. Run over the other 596 `.sl` files of `tests/`, `examples/` and `src/libshader/tests/` (58 of them do not compile on their own: negative fixtures or sources that need their directory's headers): 0 hits. `git diff` of `rslo.y` is empty again. This feeds Phase 4's `Rsl2_Rsl1Compare` and the R20 decision (no RSL 1 object changes through whole-array assignment).

### T009: `threadMemory` inside one interpreter execution (`build`, macOS)

- Instrumentation (temporary; in `src/libshader/shading/execute.cpp`, in `CShadingContext::interpret`, the function that runs the `.rslo` bytecode, and not in `shading.cpp` as the task names it, because the per-instruction loop is there): at every `execStart` it computed the page depth of `threadMemory` (the number of `prev` links) and compared (depth, `memory` pointer) with the values at the previous instruction of the same call; it aborted with `044-FIRING` if the depth was lower, or the same page's `memory` was lower. Removed; `git diff -- src` is empty.
- Results (`cpujob 044-t9-<label> ctest --test-dir build -j4 -L '^<label>$'`; logs `build/044-t9-<label>.log`, ignored by git): `networks` 171 of 171 passed, `light_service` 201 of 201, `volume` 234 of 234, `arealight` 275 of 275, `shading_parity` 1623 of 1623; zero `044-FIRING` lines in any log. No edit of `src/ri/hiders/photon.cpp` or `src/ri/render/imager.cpp` is needed. R7 stands for the interpreter.
- Positive control: with the comparison reversed (`memory >` in place of `memory <`) one render of `examples/rib/tests/arealight-controls-fast-16.rib` aborted at once with `044-FIRING ... of arealight: depth 0 -> 0, memory ...8168 -> ...8e60` (exit 134), so the check is live and the light runs do allocate from `threadMemory` inside an execution (forward only, which the check allows).
- Limit: only the interpreter loop is checked. A `.slo` execution does not pass through `interpret()`; its allocations are the `op_*` runtime functions', which the same `ralloc` calls serve. The five groups run the interpreter and the JIT, so the JIT legs exercise those functions, but the check does not see inside them.

### T010, T011, T014: the benchmark and the "before" record (macOS)

- `tools/bench.py` with `tools/bench/array_loop.sl2` (plain RSL 1, `uniform float ua[16]` and `float va[16]`, `rounds` 800) and `array_loop.rib` (192 x 192, reyes, `-t:1`) compiles with each build's own `oshader` and renders A B A B ...; `--compile-time` times `oshader` over the 138 shaders.
- "Before" record `oracle/bench-base-macos.json` (`cpujob 044-bench-base ... --a build-base --b build-base --repeat 5`), seconds per render, five runs each:

| format | A median | A spread | B median | B spread |
|---|---|---|---|---|
| `.rslo` | 2.124 | 2.5 % | 2.117 | 1.5 % |
| `.slo` | 3.577 | 2.7 % | 3.576 | 1.0 % |

  The spread is (max - min) / median. **The machine was not idle**: other sessions' jobs were running (the load average read 4.0 / 5.2 / 8.9 at the start, recorded in the JSON, and the cpujob lock was held only by this job). T170's gate must compare an "after" run taken under the same conditions against these spreads; a slowdown above them is a defect. If the maintainer wants the "before" taken on an idle machine, it is one command and about two minutes.
- Compile time, `oracle/compile-time-base-macos.json` (five runs): `.rslo` 138 shaders median 0.689 s (spread 5.3 %), `.slo` median 0.756 s (spread 4.6 %).

### T015: the Linux validation host

`ssh -o BatchMode ... true` answered. 4 CPUs, 6.3 GB RAM, `/home` had 9.0 GB free before the tree and 8.1 GB after the tree and the build (`df -k`; the 2 GB floor holds), GCC 13.3.0, cmake 3.28.3, flex, bison, ninja, LLVM 18, Python 3.12.3, its own `cpujob`; no `VCPKG_ROOT` (distro libraries). Other `openrender*` trees exist there and were not touched.

### T016, T017, T018: the Linux base

- `tools/sync_linux.sh` (address, alias, user and path come from the environment only; refuses a path that does not end in `/openrender-044`; 2 GB free guard; `git ls-files` plus staged spec files, `rsync` by checksum, a `shasum`/`sha256sum` manifest checked on the host): 9538 files synced and verified.
- `cpujob 044-linux-configure cmake -S . -B build` (configure 43.5 s, exit 0) and `cpujob 044-linux-base-build cmake --build build --config Release -j2` (exit 0, one pass, no exit 124).
- Byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`): 5 of 5 passed. `ctest -N`: determinism sweep 1067, determinism 179 (equal to macOS).
- `oracle.py --record base --jobs 2` on the host: see T013 (1336 scenes, 0 unstable, 37 exit 255, the same set as macOS). `oracle/base-linux.json` and `.txt` are copied back and staged.

### T019 inputs measured on the starting tree (design probes, not tests)

A `surface uvp() { Ci = color(u, u + v, v); }` on a bilinear patch that fills a 16 x 16 image (orthographic, `Hider` set, `jitter` 0, `PixelSamples 1 1`, box filter 1 1, `Quantize "rgba" 0 0 0 0`, float TIFF): on reyes, zbuffer and raytrace the pixel (x, y) holds u = (x + 0.5) / 16 and v = 1 - (y + 0.5) / 16 (row 0 is the top), worst absolute error over all pixels and the three channels 6.3e-6 on each hider. A probe tolerance of 1e-4 therefore holds on all three.

### Coordinator's answers to the T019 report (2026-12-21)

- D-a form: `void f(float a[], b)`. In RSL a comma continues the declarators of the same type and `;` separates formals, so `void f(float a[], float b)` (the earlier text of T019) is a parse error, not D-a; T019 and T020 now say so.
- T009's probe is in `src/libshader/shading/execute.cpp` (`CShadingContext::interpret`), not `shading.cpp`, because the per-instruction loop is there (accepted). Interpreter only: a `.slo` execution does not pass through `interpret()`.
- T014's base is **recorded under load (load average about 4 to 5)**. The comparison at T170 must re-run the base and the new build together in the same session on an idle machine; the numbers above are not changed.
- Red-state mechanics (accepted): the D-a and D-b shaders compile in a non-ALL custom target under `OPENRENDER_044_RED_TESTS` (default OFF), kept out of the tests' dependencies by a `RED` flag that T023 and T024 remove; the default build stays green at every step.
- T130 carries the note on `irResultIsRead()` and the early return of the `"o="` branch of `irOperandOutputs()`.

## Phase 1 repairs (T020 to T027), macOS

### T020, T021: the tests

- Shaders `tests/rsl2/shaders/repair_formal_comma.sl2`, `repair_varying_init.sl2`, `repair_wide_array.sl2` (one shader with a `mode` parameter: 0 the 300-float array, 1 the 200-float control); scenes generated by `tools/gen_scenes.py` (24: 4 probes x reyes, zbuffer, raytrace x rslo, slo; 16 x 16, float TIFF, `jitter` 0, box 1 1); the checker `tests/rsl2/rsl2_probe_check.cpp` compares EVERY pixel (256) with the hand-computed value (tolerance 1e-4; the measured worst error of u, v and u + v on the three hiders is 6.3e-6). Expected values: D-a (0.5, 0.375, 0.09375); D-b (u, u + v, v); D-c (0, 0.5, 0.583984375), control (0, 0.1953125, 0.388671875). The wide-array shader fills all 300 elements and then reads element 0, 256 and 299 (a probe of the last element alone passes with the defect).
- 24 tests, label `rsl2` (and `rsl2_repair`): `Rsl2_Repair_FormalArrayComma-<hider>-<format>`, `Rsl2_Repair_VaryingArrayInit-...`, `Rsl2_Repair_WideArray-...`, `Rsl2_Repair_WideArray_Control-...` (hider reyes, zbuffer, raytrace; format rslo, slo). Each runs in 0.02 to 1.1 s. `tests/CMakeLists.txt`: 6 added lines (the option `OPENRENDER_044_RED_TESTS`, default OFF, and `add_subdirectory(rsl2)`).
- Red-state mechanics as approved: `rsl2_shader(<name> RED)` puts the outputs in the non-ALL target `rsl2_red_shaders` and registers the tests only with `-DOPENRENDER_044_RED_TESTS=ON`. T023 and T024 removed the two flags (`RSL2_RED_D_A`, `RSL2_RED_D_B`); the option now changes nothing, and stays as the anchor for the later phases.

### T022: red evidence on the starting source (`cpujob 044-p1-red-*`, configure with `OPENRENDER_044_RED_TESTS=ON`)

- Build of the default targets: exit 0 (the red shaders are not in ALL). `cmake --build build --target rsl2_red_shaders`: exit 2, `repair_formal_comma.sl2(19) Error: Array size for "a" is invalid (-1)`, `oshader failed (3)`.
- `oshader` on each red shader (build `build`, starting source): `repair_formal_comma.sl2`: `(14) Error: Array size for "a" is invalid (-1)` and the same at `(19)`, exit 3 (`rslo.y` the formal-list rule with `-1`; `rslo.cpp:81-95`, `CVariable::CVariable`). `repair_varying_init.sl2`: `(12) Warning: Useless binary expression`, then exit 139 (segmentation fault).
- `ctest -L '^rsl2$'`: 15 of 24 failed, 9 passed. The 12 D-a and D-b tests fail with `Failed to find shader "repair_formal_comma"` / `"repair_varying_init"` (no object, the compile failed); the 3 `.rslo` `Rsl2_Repair_WideArray-*` fail with 256 of 256 pixels wrong: `got (0.515625, 0.500000, 0.583984), want (0.000000, 0.500000, 0.583984)`, worst error 0.515625; the 3 `.slo` `Rsl2_Repair_WideArray-*` and all 6 `_Control` tests pass (the `.slo` format and the 200-float array were right on the starting tree: the wrong leg is the `.rslo` interpreter at 256 floats or more).

### T023, T024, T025: the repairs

- D-a (GitHub #421), `src/libshader/compiler/rslo.y`: the formal `name[]` followed by a comma passed multiplicity -1 to `newParameter`; it passes 1, as the last formal of a list already did (the one-line change; `rslo.cpp` needs no change, the constructor's check of a multiplicity of 0 or less is kept for every other caller). Result: the six `Rsl2_Repair_FormalArrayComma-*` pass.
- D-b (GitHub #422), `src/libshader/compiler/expression.cpp`, the overload `getContainer(FILE *, int, CExpression *)`: in the branch of a varying destination and a varying source the register was locked and the result thrown away (`(void)rslo->lockRegister(src->type);`), so `dest` stayed null: the following `src->getCode(out, dest)` of a binary expression warned "Useless binary expression" and returned, and `CArrayMove::getCode` called `codeName()` on the null result (the address-0 fault of the debugger). The line is `dest = rslo->lockRegister(src->type);`, as the uniform branch and the other overloads have it. The file is not in the "allowed files" list that T027 names (`rslo.y`, `rslo.cpp`, `shader.h`, `shading/rslo.y`): the cause the debugger names is here, so the list needs this file (reported as a question).
- D-c (GitHub #423): `src/libshader/shading/shader.h` `TArgument.numItems` and `TArgument.varyingStep` are `int` (the struct grows from 8 to 16 bytes in memory; it is not read from a file); `src/libshader/shading/rslo.y` lost the two `< 256` asserts (`cVariable->multiplicity * numComponents` and `var->numFloats`) and the two `(char)` truncations. Every reader (`operandSize`, `operandNumItems`, `operandVaryingStep`) already stores in `int` locals; no other file changed. Result: the six `.rslo` `Rsl2_Repair_WideArray-*` pass, the `.slo` and control legs stay green.
- After T023: `ctest -L '^rsl2$'` 9 failed (D-b 6, D-c 3), byte tests 5 of 5. After T024: 3 failed (D-c). After T025: 24 of 24.

### Area byte checks (`ctest -R '^(Compiler_Bytes137|Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|ShaderMetadata_Shipped)$'`, zero differences)

| area | after | result |
|---|---|---|
| declarations, formals (compiler grammar of formal parameters) | T023 | 5 of 5 passed |
| declarations, locals (expression code generation of array initialisers) | T024 | 5 of 5 passed |
| engine only (`TArgument`, the `.rslo` loader; no compiler file) | T025 | 5 of 5 passed |
| the whole phase | G2 | 5 of 5 passed |

### T025: the oracle against the base (`oracle.py --build build --check base --case A --jobs 2`)

- The subset (53 scenes: `tests/shading_contract/scenes/**`, `examples/rib/tests/network-parity-*`, `photon-parity*`): 53 renders, 0 differing, exit 0 (8 s).
- The whole scene set, run as well because it took 1017 s at `--jobs 2`: 1336 renders (1336 scenes), **0 differing**, 24 new scenes (the `tests/rsl2/scenes`, never compared), 0 unstable skipped, exit 0. The output is `oracle/p1-full-check-macos.txt`. (The task asked for the subset only; with a `.rslo` argument layout that changed, the whole set is the better evidence and cost 17 minutes.)

### T026: mutation evidence (each repair reverted in turn, built, the matching test run, restored; nothing committed)

| mutation | build | tests | the named cause |
|---|---|---|---|
| D-a: `rslo.y` formal rule back to `-1` | the four shader compiles of `repair_formal_comma` fail (`-k`) | `Rsl2_Repair_FormalArrayComma-*`: 6 of 6 fail | `Error: Array size for "a" is invalid (-1)` (shader objects deleted first, so no stale object passes) |
| D-b: `(void)rslo->lockRegister(...)` back | `oshader failed (Segmentation fault) compiling repair_varying_init.sl2` after `Warning: Useless binary expression` | `Rsl2_Repair_VaryingArrayInit-*`: 6 of 6 fail | the null result of `getContainer` |
| D-c: `TArgument.numItems` and `varyingStep` back to `unsigned char` | exit 0 | `Rsl2_Repair_WideArray-*`: the 3 `.rslo` fail (256 of 256 pixels, `got (0.515625, 0.5, 0.583984), want (0, 0.5, 0.583984)`), the 3 `.slo` pass | the 8-bit step |

Restored with the saved copies (`cmp` identical to the repaired files), rebuilt: `ctest -L '^rsl2$'` 24 of 24. Logs: `build/044-p1-t26-*` (not tracked).

### T027: the Phase 1 gate

- G1: `cpujob 044-p1-build cmake --build build --config Release -j4` (configured with `OPENRENDER_044_RED_TESTS=OFF`): exit 0; the only warnings are the linker's "ignoring duplicate libraries" (not first-party).
- G2: `ctest -L '^rsl2$'`: 24 of 24; byte tests 5 of 5. Red/green: 15 red on the starting source (T022), 0 red after T025; mutation T026.
- G3: `ctest -L architecture -j4`: 51 of 51; no allowlist, `domain-map.txt` or `metrics-baseline.txt` line.
- G4: `git diff --cached --name-only` lists `specs/044-rsl2-structs-arrays/**` (tools, oracle, validation.md, tasks.md), `tests/rsl2/**`, `tests/CMakeLists.txt` (6 added lines) and the four source files (`src/libshader/compiler/rslo.y`, `src/libshader/compiler/expression.cpp`, `src/libshader/shading/rslo.y`, `src/libshader/shading/shader.h`); nothing under `src/ri/hiders/`. `rslo.cpp` needed no change.
- Not done in this phase, by design: the Linux run of the repairs (the Linux host holds the base; the CI gate runs the new tests on Linux).

## Phase 2: front-end foundations (T028 to T038), macOS

### T028 to T030: the design, the tests and the red state

- T028: the design was approved by the coordinator with eight answers (recorded in the report of the phase); the corrections that reached the tests afterwards: a struct member of a basic type with no default is an error (spec.md edge cases, diagnostics.md "Member with no default": `struct member "<m>" needs a default value`), it does not start at zero; and how many items a resizable aggregate's leaf declares is not stated by data-model.md or research R4, so no test pins it (the provisional rule in `declareStructVariable`: the member path's own count; an open question to the maintainer).
- T030 (red): configured with `-DOPENRENDER_044_RED_TESTS=ON`, `cpujob 044-p2-red cmake --build build --target test_rsl2_front_end -j4` stops at the first error: `tests/rsl2/test_front_end.cpp:28:10: fatal error: 'api/frontObserver.h' file not found` (exit 2; one error, because the preprocessor stops there; every other header, type and function the tests name is missing as well: `structs.h`, `CStructRegistry`, `selectLevel`, `applyLevel`, `reportInterimRefusal`, the new `CScriptContext` fields). Log: `build/044-p2-red.txt` (not tracked).
- Accepted by the coordinator: the declaration marker (`CDeclarationMarker`, the empty node that emits nothing, wrapped around an uninitialized array declaration) as long as the area byte check stays green; it did.

### T031 to T035: what was built

- Types: `SLC_STRUCT`, `CStructType`/`SMemberDecl`/`SLeaf` in `rslo.h`; `CVariable::structType` and `codeBase`, `CExpression::structType`; `structs.{h,cpp}` (registry, identity, recursion, leaves, the no-default error, `CStructVariable`, `declareStructVariable`, `leafCodeBase`); `CScriptContext::addVariable(cVariable, base)` with the unique-name loop unchanged for RSL 1.
- `CScriptContext::languageLevel`, `layer1Used`, `structTypes` (made in `construct()`, reset in `destroyMembers()`), `varyingDepth`; `selectLevel` and `applyLevel` (`api/detect.*`), `reportInterimRefusal` (`api/diagnostics.*`), the observer seam `api/frontObserver.h` (the slot is defined once, in `api/compile.cpp`, because a header-inline thread-local made `Link_CompilerStaticCoLink` count the symbol twice: `defined more than once: __ZZN7rslcapi17frontObserverSlotEvE4slot$tlv$init`; found by the first gate run, fixed, rerun green).
- Regions: `CVaryingRegion` and `leavesLoopUnderVarying` in `expression.cpp`; `CLoopExitExpression` (the four break/continue actions of `rslo.y`), `CDeclarationMarker` (the uninitialized-array alternative of `rsloVariableIdentifierList`).
- Not changed: the lexer, the grammar of any RSL 1 construct, the `.rslo`/`.slo` format versions (no format version moved in this phase), `src/ri/hiders/`.
- A defect of RSL 1 found on the way and NOT touched: `break N` and `continue N` with N greater than 1 always report `Break target not found` / `Continue target not found` (`rslo.y`: the loop over `functionStack` has `if (bc == 0) break; rslo->error(...); break;`, so the first function that is not a loop with the count used up is an error). The counter's `count > loops` rule for such a statement is written and cannot be tested until it is repaired; the regions test uses `break 1` for the numbered form. No existing GitHub issue found by search ("break count").

### T036, T037: green and mutations (`cpujob 044-p2-*`; configure with `OPENRENDER_044_RED_TESTS=OFF`; the block is now registered unconditionally)

`ctest -R '^Rsl2_Front_'`: 6 of 6 passed (0.3 to 0.5 s each). Each mutation: a temporary edit (never committed), `cmake --build build --target test_rsl2_front_end`, `ctest -R '^Rsl2_Front_'`, the edit restored from a saved copy (`cmp` identical), and the whole tree rebuilt afterwards.

| mutation | red test | the failing lines (first ones) |
|---|---|---|
| 1. the registry accepts a different repeat (`if (false && !identical(...))`) | `Rsl2_Front_StructRegistry` | `test_front_end.cpp:434: f.sink.stored().size() == 1: member added: 0 records` (and member removed, name changed, order swapped, type, subtype, storage changed) |
| 2. the depth counter forgets the `while` condition | `Rsl2_Front_Regions` | `depths of m8: got [ 0 ], expected [ 1 ]` (only m8) |
| 3. `selectLevel` takes RSL 2.0 for `auto` | `Rsl2_Front_Level`, and `Regions` and `NoSharedState` (the pipeline refuses RSL 2.0: status 2) | `Level` and the compiles of the other two fail |
| 4. identity ignores the storage | `Rsl2_Front_StructRegistry` | `:434 ... storage changed: 0 records` and `subtype changed (color to point): 0 records` |
| 5. identity ignores the default | `Rsl2_Front_StructRegistry` | `:434 ... float default changed (0.5 to 0.25): 0 records`, vector component, string default |
| 6. no 40-character cut of a leaf name | `Rsl2_Front_Leaves` | `:658: std::regex_match(leaf->cName, form): name "qqq..." has the wrong form` |
| 7. `?:` not counted | `Rsl2_Front_Regions` | the depths of m3 and m4 (`got [ 0 ], expected [ 1 ]`) |
| 8. the refusal text says spec 045 | `Rsl2_Front_InterimRefusal` | `:842: r.message == message: message "not supported by this library version yet: a struct definition (planned for spec 045)"` and the `text` line |
| 9. `structTypes` is one registry shared by every compile | `Rsl2_Front_NoSharedState` (and `StructRegistry`) | `:931: c.fresh: the compile after the aborted one did not get a fresh context` (and the `StructRegistry` rows that start from an empty registry) |
| 14. a member with no default is not an error | `Rsl2_Front_Leaves` | `:565: z != nullptr && z->broken && z->leaves.empty()` and `:566: h.sink.stored().size() == 2: 0 records` |

Notes: a first run of mutation 2 left the closing decrement in place (depth went negative) and mutation 3 first failed to compile (`unused parameter 'detected'`, so the test ran the previous binary); both were redone as 12 and 13 (the proper forms, the results above). Mutation 9: `Rsl2_Front_NoSharedState` is red because the state the aborting observer leaves in the registry (two scopes, a half-built and a broken struct) is still there for the next compile.

### Area byte checks (`ctest -R '^(Compiler_Bytes137|Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|ShaderMetadata_Shipped)$'`, zero differences)

Both areas were rebuilt before the one run (the whole tree: the compiler changed, so every shader was recompiled by the new `oshader`: the green is genuine), so the two areas share one row.

| area | after | result |
|---|---|---|
| types and the `SLC_*` mask (T031 to T033) | the full build `044-p2-build` | 5 of 5 passed |
| statements and control flow, the region counter and the declaration marker (T034) | the same build | 5 of 5 passed |
| the whole phase | G2 | 5 of 5 passed |

### T038: the Phase 2 gate

- G1: `cpujob 044-p2-build3 cmake --build build --config Release -j4` (`OPENRENDER_044_RED_TESTS=OFF`): exit 0; the only warning is the linker's "ignoring duplicate libraries".
- G2: `ctest -L '^rsl2$'` 30 of 30 (24 of Phase 1, 6 of Phase 2); `-L '^rslcompile$'` 38 of 38; `-L '^libshader$'` 47 of 47; byte tests 5 of 5. Red/green: 6 Phase 2 tests red by compile failure (T030), green after T035, mutations above.
- G3: `ctest -L architecture -j4`: 51 of 51; no allowlist, `domain-map.txt` or `metrics-baseline.txt` line.
- G4: `git diff --cached --name-only` (below): only allowed files; nothing under `src/ri/hiders/`.
- G4 file list: `specs/044-rsl2-structs-arrays/{tasks.md, validation.md, contracts/language.md}`, `tests/rsl2/{CMakeLists.txt, test_front_end.cpp}`, and under `src/libshader/compiler/`: `CMakeLists.txt`, `rslo.h`, `rslo.cpp`, `rslo.y`, `expression.h`, `expression.cpp`, `structs.h`, `structs.cpp`, `api/compile.cpp`, `api/detect.h`, `api/detect.cpp`, `api/diagnostics.h`, `api/diagnostics.cpp`, `api/frontObserver.h`. Nothing under `src/ri/hiders/`, no allowlist, `domain-map.txt` or `metrics-baseline.txt` line. The new files were formatted with the repo's `.clang-format`; the edited existing files were not (not checked to have been clean before).
- After formatting, the final tree: full build exit 0; `ctest -L '^(rsl2|rslcompile|libshader|architecture)$'` 164 of 164 (the labels overlap); byte tests 5 of 5.

## Phase 3: formats, stamp, detection, refusal text, capabilities (T039 to T051), macOS

### T039, T040: the tests (approved by the coordinator as designed)

Twelve tests, label `rsl2;rsl2_phase3`, registered in the red block of `tests/rsl2/CMakeLists.txt` until T049:
`Rsl2_FormatVersions_{Constants,Rslo,Slo}` (`libRSLRuntime` loaders), `Rsl2_FormatVersions_Shade_{Rslo,Slo}` (`libRSLShade`),
`Rsl2_FormatVersions_Info` (`libRSLInfo`'s `rsloGet`), `Rsl2_MetadataLanguage` and `Rsl2_MetadataLanguage_CompileTime`, `Rsl2_Stamp`, `Rsl2_Detect`,
`Rsl2_Refusal_Text`, `Rsl2_Capabilities`. The pinned refusal texts are in `contracts/diagnostics.md` section 5 (maintainer's decision: a message that names the
construct and the format that introduced it, one text per case, the same in every loader). Controls (an RSL 1 `.rslo` of 2.0.0, a plain `.slo`) are in the same
programs and are green on the unmodified tree.

### T041: the existing `LibShader_Format_*` cases on the unmodified tree (`cpujob 044-p3-t041`, `-R '^LibShader_Format_'`): 9 passed, 1 skipped (`rslo_lower_minor`: no lower minor exists)

- `.rslo` 1.x refused: `Version mismatch: this file is .rslo format 1.0.7, this renderer reads format 2.0.0 (same major, minor up to 0); recompile the shader with oshader`
- `.rslo` 3.0.7 and 2.1.7 refused with the same form (`this file is .rslo format 3.0.7` / `2.1.7`).
- `.slo` 1.0.7, 3.0.7 and 2.3.7 refused: `Cannot load JIT shader "<name>" (<path>): its .slo format is 2.3.7, this renderer reads 2.2.0 (same major, minor up to 2). Recompile it with `oshader --jit`.`
- `.slo` with no readable format record: `its .slo format is 1.0.0 (it has no readable format record, which counts as 1.0.0), this renderer reads 2.2.0 ...`
- `slo_emitted`, `slo_dso_emitted`, `slo_current_loads`, `rslo_current_loads` pass.

### T042: red state (configure `-DOPENRENDER_044_RED_TESTS=ON`; `cpujob 044-p3-red`, `ctest -L '^rsl2_phase3$'`): 0 of 12 pass

- `Rsl2_FormatVersions_Constants`: `RSLO_FORMAT_MINOR_LAYER1` and `SLO_FORMAT_MINOR_LAYER1` are not defined; `CShader::languageVersion` does not exist.
- `Rsl2_FormatVersions_Rslo`: the 2.1.0 object with `#!language 2.0` and resizable variables is refused ("Version mismatch ... reads format 2.0.0"); `l1_nolang`, `v20_lang` and `v20_resizable` are refused with the wrong text (a version mismatch, a bare "syntax error"). The 2.0.0 control loads.
- `Rsl2_FormatVersions_Slo`: the 2.3.0 modules are refused ("this library reads 2.2.0"); the 2.2.0 module with the language node is accepted (no refusal), so the pinned text never appears.
- `Rsl2_FormatVersions_Shade_Rslo/_Slo`: the same through `libRSLShade` (the records carry the engine's old text; `v22_lang` evaluates).
- `Rsl2_FormatVersions_Info`: `rsloGet` prints a bare "syntax error" for `l1_nolang`, `v20_lang`, `v20_resizable` and does not refuse them with the pinned text.
- `Rsl2_MetadataLanguage`, `_CompileTime`: `languageVersion` reads "" for the 2.1.0 object, the 2.3.0 module and both stamped compiles; `sloinfo` prints no `language` line.
- `Rsl2_Stamp`: the forced-layer-1 compile writes `#!version 2.0.0` (no language line) and `.slo` 2.2.0 or 2.0.0 (no node); `-std=rsl2` on an RSL 1 source is refused ("the language level was forced to RSL 2.0").
- `Rsl2_Detect`: compile failure (`rslcapi::SRsl2Detection` and the `layer`/`spec` members do not exist).
- `Rsl2_Refusal_Text`: every refusal says "RSL 2.0 not supported by this library version: <phrase>" (and "the language level was forced ..." at `-std=rsl2`, with line 1 and the file `main.sl2`) instead of the pinned text; a struct with a private member reports "a struct definition".
- `Rsl2_Capabilities`: `orRslcApiVersion()` is 0x10000 (1.0.0); `OrRslcCapabilities` has no `rsl2Layers`.

### T045 and the format-free part of T046 (built while the format step is on hold; `cpujob 044-p3-t045-*`)

Built: `api/detect.{h,cpp}` (every construct with its layer and spec, `SRsl2Detection::firstLayer1/firstUnsupported`, the compiled-construct table, empty), the refusal in `api/compile.cpp`
(the new text of diagnostics.md section 1; a forced `-std=rsl2` over a source with no unsupported construct now compiles, to the object `auto` gives), `sloinfo`'s `language` line.
No format, API or loader version was touched (`RSLO_FORMAT_MINOR`, `SLO_FORMAT_MINOR`, the compiler API version are as at the start of Phase 3).

- `-L '^rsl2_phase3$'`: `Rsl2_Detect` and `Rsl2_Refusal_Text` are now green (they were red by compile failure and by text); 10 of 12 remain red, all of them for a format, stamp, loader or API-version reason (T043, T044, T047).
- `ctest -R '^(Compiler_Bytes137|Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|ShaderMetadata_Shipped)$'`: 5 of 5, zero differences (area: detection).
- `ctest -L architecture`: 51 of 51.
- Existing tests that this change turns red, by design (the T048 STOP; none edited): `Compiler_Detection` (phrase `a public/private shader method` now `a shader method`, test_language.cpp:205), `Compiler_Rsl2Refused`
  (the shared tail `RSL 2.0 not supported by this library version: <phrase>` and the O-23 forced-level text, test_language.cpp:234, 239, 248, 253), `Oshader_StdOptionRsl2`
  (check_oshader_std_rsl2.cmake:54: the class text, and `-std=rsl2` on an RSL 1 source now exits 0), and three that T048 does not list: `Oshader_StdOption`
  (check_oshader_std_option.cmake:68: `-std=rsl2` on a clean source expected exit 3), `Compiler_Capabilities` and `Compiler_CapabilitiesStatic` (test_api.cpp:360: a forced RSL 2.0 compile of a clean source
  expected `OR_STATUS_UNSUPPORTED`). Everything else in `-L '^(rsl2|rslcompile|libshader)$'` passes (109 of 115, `rslo_lower_minor` skipped as before).
- Interim mismatch (coordinator, 2026-12-22, spec.md FR-020): a forced `-std=rsl2` compiles an RSL 1 source as RSL 2.0 and stamps nothing, while `compilableLanguages` has no RSL 2 bit until Phase 11 (T151), when layer 1 compiles.
  `Compiler_Capabilities` keeps expecting the clear bit; the proposed edit (T048 patches) changes only its forced-compile expectation and says so in a comment.

### T048: approval and the edits (2026-12-22)

The maintainer approved applying the five patches of the T048 proposal on 2026-12-22 (relayed by the coordinator): `Compiler_Detection` and `Compiler_Rsl2Refused` (`test_language.cpp`), `Oshader_StdOptionRsl2`,
`Oshader_StdOption` (not named in T048), `Compiler_Capabilities` and `Compiler_CapabilitiesStatic` (`test_api.cpp`, not named in T048) and `Rsl2_Front_Level` (`test_front_end.cpp`). They expect the new refusal texts of FR-021 and that a forced
`-std=rsl2` compiles an RSL 1 source and stamps nothing (FR-020). The status line of `Oshader_StdOption` was reworded to one sentence. `LibShader_Format_rslo_current_loads` is not edited: it waits for the format step.
- After the edits (`cpujob 044-t048-*`, `OPENRENDER_044_RED_TESTS=OFF`, full build exit 0): the seven tests `Compiler_Detection`, `Compiler_Rsl2Refused`, `Oshader_StdOptionRsl2`, `Oshader_StdOption`, `Compiler_Capabilities`, `Compiler_CapabilitiesStatic`, `Rsl2_Front_Level` 7 of 7;
  `-L '^(rsl2|rslcompile|libshader)$'` 115 of 115 passed (`LibShader_Format_rslo_lower_minor` skipped, as before); `-L architecture` 51 of 51. The Phase 3 tests of the red block are not registered in this configuration.


### The format decision of 2026-12-23: the marker `format 2.0` (rework of the staged Phase 3 tests and contracts)

The maintainer's decision, relayed by the coordinator on 2026-12-23: `.rslo` 2.0.0 to 2.1.0 and `.slo` 2.2.0 to 2.3.0 are ordinary SemVer minor steps, and the language level is a separate marker written only
into an object that uses a feature exclusive to RSL 2.0: `#!format 2.0` right after `#!version` in a `.rslo`, the named metadata `openrender.shader.format` = "2.0" in a `.slo`. It replaces `#!language 2.0`
and `openrender.shader.language`. A plain RSL object carries no marker (its bytes do not change; `format 1.0` is never written). Only the marker refuses.

Reworked first, before any code: `contracts/formats-and-api.md` (sections 1 to 4), `contracts/diagnostics.md` section 5 (the three pinned `#!language` and node texts move to `#!format` and `openrender.shader.format`; the
refusal "2.1.0 or newer with no marker" is deleted because the minor is ordinary; two texts are added for a marker value other than 2.0), `research.md` R14, `plan.md`, `quickstart.md`, `tasks.md`, the checklist
note. The staged Phase 3 tests and objects: `l1_nolang.rslo` is now `l1_nomarker.rslo` and LOADS (2.1.0 without the marker, `languageVersion` ""), `v20_lang.rslo` is `v20_format.rslo` (2.0.0 with `#!format`: refused),
new `l1_format3.rslo` (`#!format 3.0`: refused with "this renderer runs RSL format 2.0 and the object says format 3.0"), and the same cases for the `.slo` modules (`slo_builder.h` takes the marker value; `slo_make.cpp`
builds `l1_nomarker` and `l1_format3`).

Open point found while doing this (not built, asked in the Phase 3 report): `formatVersionReadable` (`src/common/formatVersion.h`, spec 038) refuses a file whose minor is above the reader's, for the `.rslo`
parsers, the `.slo` loader and `libRSLShade`, and the existing `LibShader_Format_rslo_newer_refused` and `LibShader_Format_slo_newer_refused` pin it (a MINOR + 1 file is refused). The maintainer's wording
("an older renderer reads a newer-minor object with one warning, the existing newer-minor path") describes a path that does not exist for the shader formats. 044 leaves that rule and those tests untouched.

Master was NOT merged: the index holds the staged, uncommitted Phase 3 work, and a merge would commit it (the agent rules forbid committing and merging). `git merge-tree` of the branch tip with `origin/master`
(37 commits ahead, local ref) reports no conflict, and no file master changed is also staged here; master touches `src/libshader/compiler/llvmEmitter.cpp`, `shading/{execute,rslOps,scriptOpcodes,shading,shadingSystem}.*`,
`tests/rslshade/*`, which the loader work and `LibShader_CompilerTableDrift` will meet.

Red evidence after the rework (`-DOPENRENDER_044_RED_TESTS=ON`, all eight Phase 3 targets built, exit 0; `cpujob 044-t3r-*`, `ctest -L '^rsl2_phase3$'`): 2 of 12 pass (`Rsl2_Detect`, `Rsl2_Refusal_Text`), 10 fail, each for a
format, marker, loader or API-version reason and none by accident:
- `Rsl2_FormatVersions_Constants`: `RSLO_FORMAT_MINOR_LAYER1`, `SLO_FORMAT_MINOR_LAYER1` and `CShader::languageVersion` are not defined.
- `_Rslo`, `_Shade_Rslo`, `_Info`: `l1_ok` and `l1_nomarker` (2.1.0) are refused with "Version mismatch ... reads format 2.0.0 (same major, minor up to 0)"; `l1_format3`, `v20_format` and `v20_resizable` give the
  version mismatch or a bare "syntax error" instead of the pinned texts.
- `_Slo`, `_Shade_Slo`: every 2.3.0 module (`l1_ok`, `l1_time`, `l1_nomarker`, `l1_format3`) is refused with "its .slo format is 2.3.0, this library reads 2.2.0"; the 2.2.0 module with the marker node loads.
- `Rsl2_MetadataLanguage`, `_CompileTime`: `languageVersion` is "" for the marked object, the marked module and both compiles that use a layer-1 construct; `sloinfo` prints no `language` line.
- `Rsl2_Stamp`: a forced layer-1 compile writes `#!version 2.0.0` with no `#!format` line and a `.slo` 2.0.0 with no marker node.
- `Rsl2_Capabilities`: `orRslcApiVersion()` is 1.0.0 and `OrRslcCapabilities` has no `rsl2Layers`.

### Phase 3 implementation (T043 to T047, T049 to T051), macOS, 2026-12-23

The maintainer's decision relayed on 2026-12-23: a newer MINOR of the same MAJOR loads with ONE warning (the rule of `checkPluginVersion`); a newer MAJOR is refused; only the `#!format` line and the `openrender.shader.format` node refuse (marker text "this renderer runs RSL format 2.0 and the object says format <f>", ".slo": "... the module says format <f>").

What was built: `formatVersionReadable` is "same major"; `formatVersionNewerMinor` is new (`common/formatVersion.h`); `RSLO_FORMAT_MINOR` 1 (`_MINOR_BASE` 0, `_MINOR_LAYER1` 1), `SLO_FORMAT_MINOR` 3 (`_MINOR_LAYER1` 3), `SLO_FORMAT_MARKER_KEY`; both `.rslo` parsers (`shading/rslo.{l,y}`, `runtime/rslo.{l,y}`) read `#!format` and the `resizable` storage word (both refused below 2.1.0; a second `#!format` and a value other than 2.0 refused); the `.slo` loader (`llvmJit.cpp`) warns for a newer minor and refuses a marker other than "2.0"; `CShader::languageVersion`, `SLOShaderInfo::languageVersion`, both metadata readers; the `.rslo` emitter writes `#!version 2.1.0` and `#!format 2.0` and the JIT emitter 2.3.0 and the node only when `layer1Used`; `openrender.shader.version` is unchanged by a stamp; compile-time metadata `languageVersion` is "2.0" for a stamped object; compiler API 1.1.0 (`rsl2Layers`, reads 0; `compilableLanguages` unchanged).

Merged-tree baseline (after the coordinator merged origin/master, before any Phase 3 source change): configure 0, full build 0; `ctest -L '^(rsl2|rslcompile|libshader)$' -j2` 115 of 115 (one Skipped: `LibShader_Format_rslo_lower_minor`); `-L architecture` 51 of 51.

After the source edits (`cpujob 044-t3b-*`, `-L '^(rsl2|rslcompile|libshader|rslshade|shaderformat)$' -j2`): every `Rsl2_*` test passes after the stamp fix (the stamp had leaked into the `openrender.shader.version` string: `mod->version` is always the base minor now). Existing tests that this rule moves, each shown to the coordinator with the exact diff and NOT edited without approval: `LibShader_Format_rslo_newer_refused`, `LibShader_Format_slo_newer_refused`, `Compiler_ApiVersion`, `Shade_BadInputs` (case "an .rslo of a future MINOR"), `ShaderFormat_Precedence` (macOS and Linux references: the reader's own format shows as 2.1.0 and 2.3.0). `Shade_PackageConsumer` and its two mutations fail on this machine only because the disk gate wants 4 GB free (environmental).

### T050: mutation evidence (temporary edit, build, named test red, exact restore checked with `cmp`, rebuild, green; `cpujob 044-t3mut*`)

| # | Mutation | Test | Red | After restore |
|---|---|---|---|---|
| 1 | `layer1Used` starts true (every object stamped) in `compiler/rslo.h` | `Rsl2_Stamp` | failed | passed |
| 2 | the `libRSLInfo` parser's `#!format` too-old check turned off (`fileMinor < 0`), `runtime/rslo.y` | `Rsl2_FormatVersions_Info` | failed | passed |
| 3 | detection keeps only the first construct, `compiler/api/detect.cpp` | `Rsl2_Detect` | failed | passed |

### T049, T051: final run on the restored tree (`cpujob 044-t3g-*`)

- `ctest -L '^(rsl2|rslcompile|libshader|rslshade|shaderformat|link|shading_system)$' -j2`: 251 of 259 pass. The eight failures are all named above: five existing tests that the newer-minor rule and the version steps move (`Compiler_ApiVersion`, `LibShader_Format_rslo_newer_refused`, `LibShader_Format_slo_newer_refused`, `Shade_BadInputs`, `ShaderFormat_Precedence`; waiting for approval of the diffs) and three that fail only for the disk gate (`Shade_PackageConsumer` and its two mutations: 2 GB free, 4 GB required).
- Every `Rsl2_*` test passes; `-L architecture` 51 of 51; the area byte check, `LibShader_OpcodeCoverage`, `LibShader_CompilerTableDrift` and `Compiler_DocPaths` pass (8 of 8).
- `OPENRENDER_044_RED_TESTS` is OFF in the cache; the Phase 3 block of `tests/rsl2/CMakeLists.txt` is registered unconditionally.

### Approved edits of existing tests and references (maintainer, 2026-12-23; applied exactly as proposed, source only until the disk allows a build)

`LibShader_Format_rslo_newer_refused` and `LibShader_Format_slo_newer_refused` (a newer minor loads with one "newer than" warning naming both versions; a newer major still refuses), `Compiler_ApiVersion` (API 1.1.0; the "newer MINOR accepted" case moves to 1.2.0), `Shade_BadInputs` ("an .rslo of a future MINOR": `{UNS}` to `{ERR}`), and the `ShaderFormat_Precedence` references for macOS and Linux (five lines each: ".rslo format 2.0.0" to "2.1.0", ".slo format 2.2.0" to "2.3.0"). The macOS file equals the fresh record of the run before the edit byte for byte; the Linux file has the same five-line edit by hand (CI checks it).

### T049, T051: final run after the approved edits (`cpujob 044-t3i-*`, disk 6 GB free)

A first run after the edits (`044-t3h-*`) found one defect of mine: the shading `.rslo` parser reads a file in two passes, so the newer-minor warning was printed twice. The warning is now issued in pass 1 only (`shading/rslo.l`). The same run showed `Link_InfoRuntimeNotCoLinked` and `Link_ShadeInfoMutation` failing on a missing `link.txt` under `Compiler_PackageConsumer`'s work directory (a concurrent run of that test at `-j2` recreates it); both passed on the rerun without any change.

Rerun: `ctest -L '^(rsl2|rslcompile|libshader|rslshade|shaderformat|link|shading_system)$' -j2` 259 of 259 (the three package-consumer tests included: the disk now allows them); `-L architecture` 51 of 51; the area byte check, `LibShader_OpcodeCoverage`, `LibShader_CompilerTableDrift` and `Compiler_DocPaths` 8 of 8.

### One shared verdict (maintainer, 2026-12-23, after the merge of master #445 and #446)

Master's `formatVersionVerdict()` (`Readable`, `NewerMinor`, `Unreadable`; GitHub #427) is the single rule. Every shader-format caller now asks it (`shading/rslo.l`, `runtime/rslo.l`, `llvmJit.cpp` at both sites, `shade/api/load.cpp`); `formatVersionReadable` and `formatVersionNewerMinor` are removed and the header comment covers the shader formats. `tests/unit/common/test_saved_file_version.cpp` line 73 asserted that the shader formats still refuse a newer minor; its replacement is shown to the coordinator before it is applied.

Results of the shared-verdict change on the merged tree (`cpujob 044-t3j-*`; the build used `make -k`, because `test_saved_file_version.cpp` line 73 no longer compiles until its edit is approved): every other target built. `-L` of the Phase 3 labels plus `link` and `shading_system`: 259 of 260 before a serial rerun (`Link_ShadeInfoMutation` failed on the same `CMakeScratch` race with `Compiler_PackageConsumer` at `-j2` as before; `-R '^Link_' -j1` 12 of 12); `-R 'RibParse_|BreakLevels|Shade_'` 127 of 127 (`Shade_BreakSemantics` and `Shade_BreakContinueLevels` included); `-L architecture` 51 of 51; the area byte check, opcode coverage, table drift and doc paths 8 of 8; `-L '^common$'` 32 of 33 (`Common_SavedFileVersion` not built, waiting for its approved edit). The `writtenCount` merge in `compiler/rslo.y` is right: it is read before master's walk decrements `bc`, so `CLoopExitExpression` gets the written level (1 for the forms with no count). `libRSLInfo` with a newer-minor `.rslo` (hand-made 2.9.0 copy of a shipped shader, `sloinfo`): loads, prints the one "newer than" line on stdout, then the normal output; no test covers that case.

### The newer-minor case of `Rsl2_FormatVersions_Info` and the shared-verdict test edit (approved 2026-12-23)

`tests/unit/common/test_saved_file_version.cpp` lines 72 and 73 now say the shader formats ask the same verdict and check `formatVersionVerdict(2, 1, 2, 0) == NewerMinor` and `(3, 0, 2, 0) == Unreadable`. `Rsl2_FormatVersions_Info` gained a case: the `l0_ok.rslo` body with `#!version 2.9.0` loads in `rsloGet` and prints exactly one "newer than" line. Mutation (`cpujob 044-t3k-*`): in `runtime/rslo.l` the newer-minor branch also sets `formatRefused`, so the parser refuses a newer minor: `Rsl2_FormatVersions_Info` red; restored byte for byte (`cmp` 0), rebuilt, green. Then `-L '^common$'` 33 of 33, `-R '^Link_' -j1` all pass, `-L architecture` 51 of 51.

### After master's #454 (the `libRSLInfo` reader fails through `rsloFailed`; merged as 8d646942)

`rsloerror()` now writes to stderr and sets `rsloFailed`, and `rsloGet()` returns NULL when it is set. 044's refusals (a `#!format` line below 2.1.0, a second one, an unknown marker value, a `resizable` word below 2.1.0) go through `rsloerror()`, so they are the NULL of `rsloGet()` with no flag of their own: `formatRefused` is removed. A newer minor must still load, so it uses `rsloWarning()` (stderr only, `rsloFailed` untouched). `Rsl2_FormatVersions_Info` now reads the two streams apart and asserts the one "newer than" line is on stderr and stdout is empty. Mutation (`cpujob 044-t3m-*`): the newer-minor path calls `rsloerror()` again: `Rsl2_FormatVersions_Info` red ("a 2.9.0 .rslo must load"); restored byte for byte (`cmp` 0), rebuilt, green. Checks: #454's `Sloinfo_RsloRejectsNonRslo` and `Rslo_RereadAfterFailure` pass unchanged (green with the new tests, no edit to any existing test); the phase labels plus `common` pass; `-R 'Sloinfo_|ShaderMetadata_|RibParse_|Rslo_'`, `-R '^Link_' -j1`, `-L architecture` and the area byte check pass.

## Phase 4: fixed arrays at the RSL 2.0 level, `.rslo` (T052 to T066), macOS, 2026-12-24

### T052 to T054: the tests and the red state

The test plan was approved by the coordinator as written. 99 tests, label `rsl2_arrays` (and `rsl2`): the probe renders `Rsl2_array_copy_<0..5>`, `Rsl2_array_compare_<0..2>`, `Rsl2_RuntimeErrors_<0..8>` (three hiders, plus `-t4-reyes`),
`Rsl2_array_length_fixed`, `Rsl2_array_default_ok`, `Rsl2_rsl1_compare_{auto,rsl2}`, `Rsl2_names_{function,variable}`, each `-<hider>-rslo`, and the API tests `Rsl2_array_copy_Compile`, `Rsl2_array_compare_Opcodes`,
`Rsl2_CheckedOpcodes`, `Rsl2_arraylength_fixed`, `Rsl2_Malformed_*` (ten sources), `Rsl2_Malformed_default_fixed`, `Rsl2_Rsl1Compare`, `Rsl2_Rsl1Warnings`, `Rsl2_StdRsl2Same138_{rslo,slo}`, `Rsl2_Names`.
Red state (`cpujob 044-p4-red`, `-DOPENRENDER_044_RED_TESTS=ON`, `ctest -L '^rsl2_arrays$'`): 99 registered, 28 pass (the RSL 1 controls and the sources that compile today), 71 fail, each because the
construct does not compile, is not checked, or is not warned about on the starting code.

Hand-computed values are in the header of each probe shader and in `tests/rsl2/rsl2_probe_check.cpp`. Two of them needed a correction once measured, neither a threshold:
- `array_compare_0` and `array_check_6`: a `varying` array compared (or an index read) under `u > 0.5` changes between two shading vertices, and the pixel that lies between the vertices at u = 0.5 and u = 0.5625 (x = 8) is
  the interpolation of the two shaded values. The checker now takes "anything between the two values" for that one pixel column (`other` in `expectation()`); the tolerance of 1e-4 is unchanged.
- `array_length_fixed`: a formal `float v[]` of a function is a varying array in RSL 1 and the sum of two uniform lengths is uniform only if `v` is; the probe's function takes `uniform float v[]`.

### Measurements on the starting tree (`build-base`, read only)

- RSL 1, whole-array `==` and `=` of **varying** arrays are lane dependent (5 different results over 25 lanes). With **uniform** arrays they are consistent: `a == b` of `{1,2}` and `{1,3}` is 1 (element 0 only) and `c = b` copies element 0.
  The two RSL 1 probes therefore use uniform arrays: `rsl1_compare_auto` gives (1, 0, 0) and `rsl1_compare_rsl2` gives (0, 1, 0). This differs from the table of the plan, which assumed varying arrays.
- A NaN source: `sqrt(-1)`, `acos(2)` and `log(-1)` are NOT NaN in the interpreter; `zero / zero` (a shader parameter) is. An unchecked `a[NaN]` in RSL 1 read `a[0]`. `array_check.sl2` uses `zero / zero`.

### T055 to T061: what was built

- `src/libshader/shading/arrayOps.{h,cpp}`: `libshader::arrayCheckedLoad/Store/Copy/Compare`, `arrayCheckedIndex` (one batched call per instruction over the operands' strides, `tags` may be null), `reportArrayIndexError` (a
  `warning(CODE_RANGE)` "array index %g is outside [0, %d)", once per shader and kind through `CShader::arrayErrors`, an atomic bit set; the render goes on and the exit status is unchanged).
- 17 opcodes in `scriptOpcodes.h` (`chkload{f,v,m,s}`, `chkstore{f,v,m,s}`, `chkindex`, `acopy{f,v,m,s}`, `acmp{f,v,m,s}`), the compiler's `opcodes.{h,cpp}`, `kAllOpcodeMnemonics`, `builtinTables.cpp` regenerated with
  `test_libshader_compiler_table_drift --emit` (gotcha 32; the diff is 17 added rows, nothing else), `llvmEmitter.cpp`'s `kHandledOpcodes[]` and one dispatch branch that fails with "not supported by this library version yet:
  whole arrays in .slo (planned for spec 044)" until Phase 5.
- `src/libshader/compiler/arrays.{h,cpp}` (new): whole-array assignment (`makeArrayAssignment`), `==` and `!=` (`makeArrayComparison`, different constant lengths fold to 0 or 1), the refusal of a whole array in every other
  operator and in `?:` and as an argument of a builtin whose prototype letter is not an output, the six builtins (`makeArrayBuiltinCall`, resolved in `rsloFunCall` after user functions and only at the RSL 2.0 level), the RSL 1 hint, the two RSL 1
  warnings, the R19 check (`generatingInit`: no layer-1 opcode in the init code of a parameter default; reported once, at the construct). Every layer-1 construct sets `layer1Used`, which selects the format stamp and the checked accesses.
- `expression.cpp`: `CArrayExpression`, `CArrayAssignmentExpression` and `CArrayMove` (an array initialiser's stores) emit `chkload`/`chkstore` with the array length when `layer1Used && !generatingInit`; an RSL 1 object keeps `ffroma` and `ftoa`.
  Lengths are taken from `resolvedArray(v)->numItems` at code generation: a formal `float v[]` has the placeholder length 1 (GitHub #421) and is mapped to the actual argument when its function is inlined.
- T061: the help line is `-std=<level>        Language level: auto (detect, the default), rsl1, or rsl2 (compile as RSL 2.0: structs and resizable arrays)` in `src/oshader/oshader.cpp`, and the same line in
  `src/libshader/tests/reference/macos/oshader_help.txt` (approved by the maintainer, relayed 2026-12-24). The reference holds the help text twice (lines 21 and 54): both occurrences carry the line. No Linux help reference exists and nothing else
  reads `--help`.

Decisions taken inside the phase (each is on the reviewer's list in the report): `not` is a bitwise complement in this engine, so `!=` of arrays is `acmp tmp ...` then `feql dest tmp 0`; array element types are equal when their
`SLC_TYPE_MASK` is (color, point, vector, normal and matrix are the four array kinds of the opcodes); the RSL 1 warnings quote the source array for an assignment and either array for a comparison. Two rows were added to
`contracts/diagnostics.md` (section 2, "added in Phase 4"): `cannot compare array "<a>" of type <T1> with "<b>" of type <T2>` and `"<f>" needs an array`.

### T062: the STOP, existing tests

`-L '^rslcompile$'` 38 of 38 and `-L '^libshader$'` 48 of 48 pass. The only reference that moved is `src/libshader/tests/reference/macos/oshader_help.txt` (both occurrences of the one help line, as approved);
the test that reads it (`Shaders_BytesUnchanged` / the `Oshader_*` help check) is green after the edit. Nothing else needed editing, with one exception that the Phase 3 test `Rsl2_Stamp` forces (below).

### T063, T064: green

`-DOPENRENDER_044_RED_TESTS=OFF`, `RSL2_RED_P4` deleted from `tests/rsl2/CMakeLists.txt`; full build exit 0 (`cpujob 044-p4-g1-build`). Evidence: `-L '^rsl2_arrays$'` 99 of 99 (`044-p4-r5-ctest`).
`Rsl2_StdRsl2Same138_rslo` and `_slo`: the 138 compile at `-std=rsl2` to the bytes of `auto`, no stamp; `Rsl2_Rsl1Warnings`: none of the 138 raises the new warnings.

### T065: mutations (each: edit, rebuild, the named test red, exact restore checked with `cmp`, rebuild, green)

| # | Mutation | Red | Green after restore |
|---|---|---|---|
| 1 | `arrayCompare` (float) compares only the first element (`items = comps`) | `Rsl2_array_compare_0-{reyes,zbuffer,raytrace}-rslo` (the G channel, `{1,2,3}` against `{1,2,4}`, reads 0 where 1 is wanted); 3 of 10 | 10 of 10 |
| 2 | `selectElement` answers element 0 instead of -1 outside the range (no zero, no record) | `Rsl2_RuntimeErrors_*` (24 of 36 red: the record count and the values read) | 36 of 36 |
| 3 | the RSL 1 comparison warning is not raised | `Rsl2_Rsl1Compare`: "RSL 1: 1 warnings, want exactly 2" and "no comparison warning at line 6" | 2 of 2 |
| 4 | the checked access is taken by every object (`layer1Used || true`) | `Compiler_Bytes137`: `array_ops_probe.rslo` 3692 bytes, expected 3655, and `scene_state_probe.rslo` 1039, expected 1035 | 1 of 1 |

The first run of mutation 1 did not compile (`-Werror=unused-parameter` on `length`); its "green" was the unmutated binary and was discarded. It was run again with `comps + 0 * length`.
With mutation 4 the shipped `.slo` objects also fail to build (an RSL 1 `.slo` would need the checked opcodes), which is the second way the mutation is caught.

### T066: the gate (`cpujob 044-p4-g1-*`, macOS, `OPENRENDER_044_RED_TESTS=OFF`)

- Build exit 0.
- `-L '^rsl2$'` 140 of 141: the one failure is `Rsl2_Stamp`, see "Needs approval" below. `-L '^rslcompile$'` 38 of 38; `-L '^libshader$'` 48 of 48 (this includes `LibShader_OpcodeCoverage`, `LibShader_CompilerTableDrift`,
  `Compiler_DocPaths`, `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`: every byte of the 138 shaders unchanged).
- `-L '^shading_parity$'` 1623 of 1623. `-L '^architecture$'` 51 of 51 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line). `-R '^Link_' -j1` 12 of 12.
- `git merge --no-commit origin/master` (two commits, `.github/workflows/publish-release.yml` and `scripts/ci/release.sh`): clean, staged.

### `Rsl2_Stamp` (a Phase 3 test) and the checked accesses: approved, edited

`Rsl2_Stamp` forces the stamp (the observer sets `layer1Used`) on four RSL 1 sources and expects the stamped `.rslo` to equal the unstamped one with the first lines replaced, and the `.slo` the same with two nodes removed.
R9 says every array access of an object that uses a layer-1 construct is checked, so the forced-stamp object of the `array` source has `chkstoref`/`chkloadf` where the unstamped one has `ftoa`/`ffroma`, and its `.slo` is refused until Phase 5.
The coordinator approved the patch on the maintainer's behalf (2026-12-24): `SSource::checkedWhenStamped` is true for the `array` row; its stamped `.rslo` must begin with the stamp header, hold `chkstoref` and no `ftoa`; its stamped `.slo` block
is skipped until Phase 5 re-enables it against the `.slo` emitter. The alternative, keying the checked accesses on a flag the observer does not set, would make the checked rule differ from R9 and was not taken.
Also approved: the stale comment of `src/libshader/tests/test_compiler_table_drift.cpp` (the compiler lists 112 mnemonics since the 17 array opcodes; it said 95), and the two new diagnostics rows.

### RSL 1 varying whole arrays (to be filed, the repro is kept by the coordinator)

On the starting tree, `b = a` and `a == b` on varying arrays give results that depend on the shading point (the same source with uniform arrays is consistent: element 0 only). 044 keeps today's bytes under `auto` and warns.

## Phase 5: the same, `.slo` (T067 to T074), macOS, 2026-12-24

### T067 to T069: the tests and the red state (approved by the coordinator as written, 2026-12-24)

What was added (tests only, nothing of the implementation; the coordinator was given the list for approval):

- The nine Phase 4 probe shaders lose `RSLO_ONLY` and are built in both formats; the `.slo` goes to its own directory (`build/tests/rsl2/shaders-slo`) and a `.slo` test's search path holds that directory
  in place of the one with the `.rslo`s, so a scene that asks for `slo` cannot be answered by the `.rslo` of the same name (a missing or unloadable `.slo` falls back silently, which would make a green run mean nothing).
  New probe `array_types` (an element write, read, copy and comparison of float, color, matrix and string arrays, `Ci = (u, 0.75, 0.5)`).
- `Rsl2_array_copy_<0..5>`, `Rsl2_array_compare_<0..2>`, `Rsl2_RuntimeErrors_<0..8>` (and the `-t4-reyes` runs), `Rsl2_array_length_fixed`, `Rsl2_array_default_ok`, `Rsl2_rsl1_compare_{auto,rsl2}`, `Rsl2_names_{function,variable}` and
  `Rsl2_array_types` under `-slo`, on reyes, zbuffer and raytrace: the same names as the `.rslo` tests with the suffix `-slo`.
- `Rsl2_RuntimeErrorsText_<0,1,2,4,6>-reyes-{rslo,slo}`: the record's text names the index (`array index -1 is outside`, `array index 3 is outside`), one record, at `-t:1`, in both formats (FR-016). The bracketed
  length is not in the match (a CMake list takes `[` for a group). Mode 3 (an index of NaN) is not text-checked: printf spells NaN by platform. The text carries the index, not the point: the point is checked by the
  image (mode 6 reads 0 for `u > 0.5` only).
- `Rsl2_JitSymbols` (`tests/rsl2/test_jit_symbols.cpp`): the 17 `op_*` functions are named as extern "C" functions (a link error if `libRSLRuntime` does not export one) and `dlsym(RTLD_DEFAULT, name)` finds the same address.
  The one name no Phase 4 source reaches, `chkindex`, is covered only here.
- `Parity_rsl2-<probe>-<hider>` (15 tests: `array_copy_1`, `array_copy_2`, `array_compare_0`, `array_check_6`, `array_types` on three hiders), `.rslo` against `.slo`, tests/visual's `add_parity_test` with its threshold read by name (20,
  none widened), on 8-bit scenes (`<probe>-parity-<hider>-<format>.rib`, generated). **They are green in the red state**: the `.slo` is missing and the shader falls back to the `.rslo`, so they cannot show red; the exact `Rsl2_*-slo`
  tests above carry the proof that the `.slo` ran (the parity pairs can only fail if a `.slo` loads and differs; they are a second check, never the evidence that the `.slo` is used).
- `Rsl2_Stamp`: the array row's `.slo` no longer returns early; its stamped module must be OK, format 2.3.0, carry the marker node, call `op_chkstoref` and not `op_ftoa`, and the unstamped module must not call `op_chkstoref`
  (an edit of a Phase 3 test, below).
- `specs/044-rsl2-structs-arrays/tools/gen_scenes.py`: the `-slo` scenes of the Phase 4 probes (84), `array_types` in `.rslo` (3) and the parity scenes (30). No existing scene file changed.
- `tests/rsl2/CMakeLists.txt`: `rsl2_shader` takes `SLO_DIR` and `RED_SLO`, `rsl2_probe` takes `SLO_DIR`, the Phase 4 loop runs over both formats, the parity block, `Rsl2_JitSymbols`. `RSL2_RED_P5` (configure with `-DRSL2_RED_P5=ON`)
  routes the Phase 4 probes' `.slo` outputs to `rsl2_red_shaders`, which is not part of ALL; it is deleted when T072 passes, as `RSL2_RED_P4` was.

Red state (`build/t5red.sh`, `cpujob 044-p5-red-*`, `-DRSL2_RED_P5=ON`, the tree of `4bf069b5` plus the test files):

- `cmake --build build` (keep going): exit 2, only `test_rsl2_jit_symbols` fails: `Undefined symbols for architecture arm64` (the 17 `_op_acmp*`, `_op_acopy*`, `_op_chk*`).
- `cmake --build build --target rsl2_red_shaders -- -k`: exit 2, seven `.slo` refused with `llvmEmitter: not supported by this library version yet: whole arrays in .slo (planned for spec 044)`:
  `array_check`, `array_compare`, `array_copy`, `array_default_ok`, `array_length_fixed`, `array_types`, `rsl1_compare_rsl2`. `names_function`, `names_variable` and `rsl1_compare_auto` have no layer-1 construct and compile.
- `ctest -L '^rsl2$'`: 254 tests, 172 passed, 82 failed: 27 `Rsl2_RuntimeErrors_*-slo` + 9 `-t4-reyes-slo`, 18 `Rsl2_array_copy_*-slo`, 9 `Rsl2_array_compare_*-slo`, 5 `Rsl2_RuntimeErrorsText_*-reyes-slo`, 3 each of `array_types`,
  `array_length_fixed`, `array_default_ok`, `rsl1_compare_rsl2` under `-slo` (every one `Failed to find shader "<name>"`: no `.slo`, and no `.rslo` on the path), `Rsl2_Stamp` (`array .slo stamped: status 1; llvmEmitter: not supported
  by this library version yet: whole arrays in .slo`), and `Rsl2_JitSymbols` (Not Run: not built). Every `-rslo` test passes, including the five new `Rsl2_RuntimeErrorsText_*-rslo`; `Rsl2_names_*-slo` and
  `Rsl2_rsl1_compare_auto-*-slo` pass (RSL 1 objects, `.slo` already works); the 15 parity tests pass for the reason above.

### T070 to T072: the JIT dispatch, green

- `src/libshader/shading/arrayOps.{h,cpp}`: the 17 extern "C" entries `op_chkload{f,v,m,s}`, `op_chkstore{f,v,m,s}`, `op_chkindex`, `op_acopy{f,v,m,s}`, `op_acmp{f,v,m,s}`, each one call of the function the interpreter's opcode calls
  (so the two backends have one body each, FR-016); the state for the error report is the thread's active context's (`libshader::activeContext()->currentShadingState`). No hook and no list: the names are found at bind time
  like every `op_*` (gotcha 3), `llvmJit.cpp` and `llvmJitMetadata.cpp` are unchanged.
- `src/libshader/compiler/llvmEmitter.cpp`: the refusing branch is one dispatch branch for the 17 opcodes. The operands are `getVar` (a variable, or a literal: `allocLiteral` makes the pointer cell of a string literal too), the
  strides are the operands' (0 for a uniform one), the length is the constant last operand (`fptosi`), and `collapseArgs` gives the count and the tags (an instruction with every operand uniform runs once, as the interpreter's
  `code->uniform`). `collapseArgs` takes a `std::vector<int>` instead of an `initializer_list` (every existing caller still compiles unchanged). The comment of the `shadername` branch, which an earlier edit of this spec had
  separated from it, is back above it.
- **A defect found by the first green run and its scope.** `array_copy_0-slo` was red on both platforms (pixel 0.75 for 0.25) while the same source passed once the `else if` branch was removed. The cause is in
  `buildVarTable`: it enters every variable under its code name (`a`, `a_1`) and then under its source name (`a`), so the second of two same-named locals in different scopes replaced the first one's entry: the
  first array was read with the second's slot and stride (3 elements at the stride of 2). It was not reachable before, because only a layer-1 object has checked accesses that read a stride of an array. Changing the rule for every
  object moves the bytes of shipped `.slo` files (`Compiler_Bytes137` and `Shaders_BytesUnchanged` red on both platforms, measured once): shipped RSL 1 shaders with two same-named locals address the slot of the later one. The fix
  is therefore limited to an object that uses a layer-1 construct (`IRModule::layer1Used`): in it a code name is never replaced by a source name. **For RSL 1 the old rule stays**; the latent defect is GitHub #461 (the bug-fix session fixes it generally before spec 045; repro on the frozen base tree: a `float x` in an outer scope and another in a block, the outer one read after the block: `.rslo` gives the outer value, `.slo` the inner one).
- Build: `cpujob 044-p5-d-build` exit 0 (the build directory has `RSL2_RED_P5` unset: T072 deleted the variable and its use in `tests/rsl2/CMakeLists.txt`, as `RSL2_RED_P4` was).
- macOS, `cpujob 044-p5-d-*`: `-L '^rsl2$'` 254 of 254 (the 82 red tests of the red state are green, with the 15 parity pairs on reyes, zbuffer and raytrace and `-t:1`, `-t:4`), `-L '^rslcompile$'` 38 of 38,
  `-L '^libshader$'` 48 of 48 (`LibShader_OpcodeCoverage`, `Shaders_BytesUnchanged`), `-L '^shading_parity$'` 1623 of 1623, `-L '^architecture$'` 51 of 51, `-R '^Link_'` 12 of 12.
  One earlier run of `-L '^shading_parity$'` ended with `ShadingParity_JitPL_trace_samples_cone` at its 120 s timeout with the machine loaded by other sessions; alone it passes in 54 s, and it passed in the later runs.
- The Linux validation host (Ubuntu 24.04, GCC 13 `-Werror`, `cpujob -j2`): build exit 0, `-L '^(rsl2|libshader|rslcompile)$'` 340 of 340, and `Rsl2_JitSymbols` alone 1 of 1: ELF exports the 17 names from `libRSLRuntime`.
  An intermediate run (before the scoping of the table fix above) failed only `Compiler_Bytes137` and `Shaders_BytesUnchanged`.

### T073: mutations (the JIT emitter; edit, rebuild through `cpujob`, the exact `-slo` tests, restore, `cmp`, rebuild, green; harness `build/mut5.sh`)

| # | Mutation | Tests run | Result |
| 1 | `acmp`: the pointers of the two arrays swapped, the strides kept | the 15 `Rsl2_(array_compare|array_types|rsl1_compare_rsl2)*-slo` | **survives (15 of 15 pass)** |
| 2 | `chkstore`: the length given to the JIT's call is `INT_MAX` (the upper bound unchecked) | the 14 `Rsl2_RuntimeErrors*-reyes-slo` | **survives (14 of 14 pass)** |
| 3 | `acmpf` dispatched to `op_acmpv` (the vector function: 3 components of a float array) | the same 15 | red: `Rsl2_array_compare_0` and `Rsl2_array_types` on reyes, zbuffer and raytrace (6 of 15) |
| 4 | `chkstore`: the call is made for no point (n = 0) | the 14 `Rsl2_RuntimeErrors*-reyes-slo` | red: 14 of 14 (every probe's array initialiser is a `chkstore`) |

Each restored byte for byte (`cmp` against the saved copy), rebuilt, and the same tests green (`build/044-p5-mut{1,2,3,4}-i.txt`).

**Mutations 1 and 2 survived the tests as first approved, and the reason was in the tests, not in the JIT.** `==` is symmetric, so swapping the two arrays can show only through their strides, and no probe compared a uniform array
with a varying one; `array_check` stored at the index -1 only, and the lower bound is checked by `idx >= 0` whatever the length (the interpreter has the same gap). The coordinator approved two more probes, in both formats and on
the three hiders: `array_compare` mode 3 (a uniform array against a varying one whose elements depend on `u`: `ua == va`, `va == ua`, `va != ua`; expected (1, 1, 0) for x < 8 and (0, 0, 1) from x = 9) and `array_check` mode 9 (a store
of `a[3]` in a 3-element array: one record, `array index 3 is outside`, nothing written, `Ci` unchanged; also `Rsl2_RuntimeErrors_9-t4-reyes-*` and `Rsl2_RuntimeErrorsText_9-reyes-*`). 14 scenes added to `tests/rsl2/scenes`
(`gen_scenes.py`; the existing scenes are byte for byte unchanged); `rsl2_probe_check.cpp` has the two expectations.

Re-run with the new tests (`build/mut5.sh 1` and `2` with `REO` set to the new tests' names; restored byte for byte with `cmp`, rebuilt, green; `build/044-p5-mut{1,2}-i.txt`):

| # | Mutation | Tests run | Mutated | Restored |
| 1 | `acmp`: the pointers of the two arrays swapped, the strides kept | `Rsl2_array_compare_3-{reyes,zbuffer,raytrace}-slo` | **red, 3 of 3** | green, 3 of 3 |
| 2 | `chkstore`: the length given to the JIT's call is `INT_MAX` | `Rsl2_RuntimeErrors_9-{reyes,zbuffer,raytrace,t4-reyes}-slo`, `Rsl2_RuntimeErrorsText_9-reyes-slo` | **red, 5 of 5** | green, 5 of 5 |

**What mode 3 found.** `Rsl2_array_compare_3-*-rslo` was red on the first run (blue 0 where 1 is expected from x = 9) while `-slo` passed. The cause was in the compiler, in the code of Phase 4: `a != b` with a varying result was
emitted as `acmp tmp a b n` and `feql dest tmp 0` with a literal 0. The interpreter steps every operand of a varying `feql`, so the literal was read past its one cell and the result depended on the memory after it (by chance right at
the top level of a shader, wrong under three nested `if`s; mode 0 compares uniform arrays with `!=` only, where the literal is right). Shown by editing the `.rslo` by hand: `feql bl t 0` and `feql bl t 1` gave 0 everywhere,
`vufloat z 0` and `feql bl t z` gave the expected row. Fixed in `CArrayCompareExpression::getCode` (`arrays.cpp`): a varying destination takes its 0 from a varying register (`vufloat`); a uniform destination keeps the literal. Only an object that
compares arrays changes (a layer-1 object), so no shipped shader's bytes move. `Rsl2_array_compare_Opcodes` (`test_arrays_fixed.cpp`, 044's own test) counts 8 `acmpf` instead of 5 (mode 3 adds three); approved by the coordinator.

### T074: the gate

- Area byte check (the JIT emitter): `Compiler_Bytes137` (the bytes of the 138 shaders' `.rslo` and `.slo`), `Shaders_BytesUnchanged` (both formats, the build's own shaders against the recorded hashes), `ShaderCompilerImmutability`,
  `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_rslo` and `Rsl2_StdRsl2Same138_slo`: 7 of 7 on macOS (`cpujob 044-p5-d-bytes`); the `Compiler_Bytes137` and `Shaders_BytesUnchanged` runs of the Linux validation
  host (inside its 340) pass. These are the evidence that the 138 `.rslo` and `.slo` are byte for byte unchanged.
- G1 (build): macOS and Linux exit 0, no warning (`-Werror`). G2 (the phase labels), G3 (`-L '^architecture$'` 51 of 51, no allowlist, `domain-map.txt` or `metrics-baseline.txt` line added), G4 (no test widened or disabled: the parity
  thresholds are `tests/visual`'s 20, read by name; the only edits of existing tests are the `Rsl2_Stamp` array row, approved) as above. G5: the files changed are `llvmEmitter.cpp`, `arrayOps.{h,cpp}`, `tests/rsl2/**` and the records.

### T073 follow-up: the run after the two gap tests and the `!=` fix (macOS `cpujob 044-p5-q-*`, Linux validation host `-j2`)

- macOS: build exit 0; the new tests and `Rsl2_array_compare_Opcodes` 17 of 17; `-L '^rsl2$'` 270 of 270 (254 + the 16 new tests: `Rsl2_array_compare_3` x 3 hiders x 2 formats, `Rsl2_RuntimeErrors_9` x 3 hiders and `-t4-reyes` x 2 formats, `Rsl2_RuntimeErrorsText_9-reyes` x 2 formats);
  the 7 byte tests (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_rslo`, `Rsl2_StdRsl2Same138_slo`) 7 of 7.
- Linux: build exit 0, `-L '^rsl2$'` 270 of 270.

## Phase 6: structs, both formats (T075 to T096), macOS, 2026-12-24

### T075 to T080: the tests and the red state (stage 1: written, red, waiting for the coordinator's approval)

New files (all under `tests/rsl2` except the generator): the probes `shaders/{struct_members,struct_defaults,struct_constructor,struct_assign,struct_nested,arrow,struct_compare,struct_scope,struct_extern}.sl2`,
`shaders/include_struct.sl2` with `shaders/include/struct_header.h`, `api_compile.h` (the C-API compile helper and the `.rslo` reader of `test_arrays_fixed.cpp`, copied so that the existing test is not edited), `test_structs.cpp`,
`test_malformed.cpp`, 40 sources `malformed/struct_*.sl2`, and 234 scenes (`gen_scenes.py`: `PROBES_P6` and `PARITY_P6`; the 236 existing scenes are byte for byte unchanged, `git status` shows no modified scene). Edited, 044's own
files: `tests/rsl2/CMakeLists.txt` (the red switch `RSL2_RED_P6` and the Phase 6 block), `rsl2_probe_check.cpp` (the expectations of the new probes; the existing ones untouched), `gen_scenes.py`.

Hand-computed values (pixel centre u = (x + 0.5) / 16; a step at `u > 0.5` is x < 8 against x >= 8, and pixel 8 is a blend of the vertices at u = 0.5 and 0.5625). Each shader carries the derivation in its header comment.

| Probe (modes) | Ci | Probe (modes) | Ci |
|---|---|---|---|
| `struct_members` 0 | (0.5, 0.75, 0.625) | `struct_nested` 0 | (0.125, 0.25, 0.5) |
| `struct_members` 1 | (0.5, 0.25, 0.75) x < 8, (0.75, 0.25, 1) beyond | `struct_nested` 1 | (0.75, u, 0.25) |
| `struct_defaults` 0 | (0.25, 0.5, 0.5) | `struct_nested` 2 | (0.625, 0.25, 0.5) |
| `struct_defaults` 1 | (0.25, 0.375, 0.125) | `struct_nested` 3 | (u, 0.25, 0.5) |
| `struct_defaults` 2 | (0.125, 0.25, 0.375) | `arrow` 0 | (0.5, 0.5, 0.5): `a . b`, `s->n . s->v`, `s->n . b` all 32 / 64 |
| `struct_defaults` 3, 4 | (0.75, 0.375, 0.5): a struct in a loop body is reset each iteration; (0.375, 0.5, 0.25): colour, vector, point and matrix defaults written `color(...)`, `vector(...)`, `point(...)`, `matrix(2)` | `arrow` 1 | (0.25, 0.375, 0.25): `-s->x`, `s->x * 2 + 1`, `-s->x * 2` |
| `struct_constructor` 0 | (0.75, 0.5, 0.3125): pairs in two orders | `arrow` 2 | (0.125, 0.875, 0.5): a variable named like a member |
| `struct_constructor` 1 | (0.125, 0.25, 0.5): no pair | `struct_compare` 0 | (1, 0, 0.5): equal |
| `struct_constructor` 2 | (0.125, 0.75, 0.5): a nested value | `struct_compare` 1, 2 | (0, 1, 0.5): a float member, a member-array element different |
| `struct_constructor` 3 | (u, 0.25, 0.5): a varying value | `struct_compare` 3 | (1, 0, 0.5) x < 8, (0, 1, 0.5) beyond: a varying member different at u > 0.5 |
| `struct_constructor` 4 | (0.375, 0.25, 0.5): `Pair("x", 0.375)->x`, `Pair()->y` | `struct_compare` 4 | (1, 0, 0.5): all-uniform members, uniform destinations |
| `struct_assign` 0 | (0.25, 0.75, 0.25): the copy keeps 0.25 | `struct_compare` 5 | (0.5, 0.5, 0.5): `==` plus `!=` is 1 in four states |
| `struct_assign` 1 | (u, 0, 0.5) | `struct_compare` 6 | (0, 0, 0): a colour, a matrix, a string member different |
| `struct_assign` 2 | (0.25, 0.25, 0.5) x < 8, (0.75, 0.25, 0.5) beyond: `a = VPair("v", 0.75)` under `if (u > 0.5)` | `struct_scope` 0 | (0.75, 0.125, 0.375): inner hides outer, a struct in a function body |
| `struct_assign` 3 | (0.75, 0.5, 0): `Pair t = s` | `struct_scope` 1 | (0.625, 0.75, 0.3125): a variable named like the struct, identical repeats |
| `struct_extern` | (0.75, 0.5, 0.625): the caller sees 0.75 | | |

Tests (label `rsl2;rsl2_structs`, 261 in all): `Rsl2_struct_members_<0..1>`, `Rsl2_struct_defaults_<0..4>`, `Rsl2_struct_constructor_<0..4>`, `Rsl2_struct_assign_<0..3>`, `Rsl2_struct_nested_<0..3>`, `Rsl2_Arrow_<0..2>`,
`Rsl2_struct_compare_<0..6>`, `Rsl2_struct_scope_<0..1>`, `Rsl2_struct_extern`, each `-<hider>-<format>` (198); `Parity_rsl2-<probe>-<hider>` for `struct_members_1`, `struct_assign_2`, `struct_compare_3`, `struct_nested_1`,
`struct_constructor_3`, `struct_extern` (18, `add_parity_test`, the existing threshold 20); `Rsl2_IncludeStruct`, `Rsl2_struct_scope_Compile`, `Rsl2_struct_levels`, `Rsl2_Rsl1TokensUnchanged`, `Rsl2_struct_compare_Opcodes` (5, `test_structs.cpp`);
`Rsl2_Malformed_struct_*` (40, `test_malformed.cpp`, one source each, the text, file and line in its table). Two details of the contract that the tests took as written: the member-function, `struct B : A`, `this` and `::` rows are
status ERROR with category `language` (diagnostics.md section 2, first rows; not UNSUPPORTED), `private` in a struct is UNSUPPORTED (section 1); a varying value into a uniform member is the existing "Can not assign to uniform variable s->a".
Member defaults: language.md section 2 defines a constant as a literal, literals joined by operators and parentheses, and type casts with no space name, which admits `color(0.25, 0.375, 0.75)` and `matrix(2)`; `struct_defaults` mode 4 has such defaults (expected (0.375, 0.5, 0.25)), the other probes use scalars (`color c = 0.25`, `matrix m = 1`).

Red state (`-DOPENRENDER_044_RED_TESTS=ON`, `cpujob 044-p6-red-*`; logs `build/044-p6-red-*.txt`, not tracked): the nine probe shaders are RED outputs (`rsl2_red_shaders`, built with `-- -k`): all 18 outputs fail with
`not supported by this library version yet: a struct definition (planned for spec 044)`. `ctest -L '^rsl2_structs$'`: 261 registered, **2 pass, 259 fail**. The 198 probe tests and the 18 parity tests fail with
`Failed to find shader "<probe>"`; the compile-time tests fail on the interim refusal (status 2 where the test wants OK or ERROR); the malformed ones fail on the status or on the text. The two that pass today: `Rsl2_Rsl1TokensUnchanged`
(a guard of what must not change at the RSL 1 level: a variable named `struct` compiles, `a->b` is a syntax error; its mutation comes with the implementation) and `Rsl2_Malformed_struct_refusal_private` (`private` in a struct is already refused by
Phase 3's detection). With the option OFF nothing of Phase 6 is registered (the `rsl2` label is unchanged).

Checks made before the tests were reported, on RSL 1 text with the tree's own `oshader` and `orender` (no lock; the files are scratch): a variable declared in a bare `{ }` block goes out of scope at the brace (`float k` in a block, `float k` again after it: 0.125 + 0.5 + 0.25 = 0.875 in `.rslo` and `.slo`), so `struct_scope`'s `var_inner()` can be produced; the array half of `struct_extern` written
without structs (`extern float a[3]` through two calls, a read before the write) renders (0.75, 0.5, 0.625) in both formats, the value the probe expects, so a later red there is the struct work's. The struct rows of the diagnostics contract with no source in Phase 6 belong to Phase 7 (T097: the struct formal and return types, `Rsl2_Malformed_dso_struct`, `Rsl2_Malformed_struct_builtin_arg`).
`struct_no_member` (`struct E { };`) and `struct_extern_type` (`extern T s;` where the caller's `s` is an `S`) cover the two rows added after the first draft.

Mutations of the plan that this phase's tests are to catch (run at T092 to T095, after the implementation): 9 (skip the default fill of a struct local) `Rsl2_struct_defaults_{0,1,2,3,4}`; 10 (struct `==` compares the first leaf only) `Rsl2_struct_compare_{2,3,6}` (the difference sits in a later leaf: member `a` is the first leaf of `Cmp`, so mode 1 passes under that mutation by design; 2, 3 and 6 do not); 12 (struct `==` uniform when a member is varying) `Rsl2_struct_compare_3` and the `-slo` twin; 13 (a constructor ignores its second pair) `Rsl2_struct_constructor_0`;
14 (accept a different repeated definition in one scope) `Rsl2_Malformed_struct_scope_different` (and not `Rsl2_struct_scope_*`: that probe only repeats identically, a different repeat being an error by design).

Linux validation host (GCC 13, `-Werror`, `-DOPENRENDER_044_RED_TESTS=ON`, `-j2`): the three new programs (`test_rsl2_structs`, `test_rsl2_malformed`, `rsl2_probe_check`, with `api_compile.h`) build with exit 0 and no warning; the six tests tried there give the macOS result (the two that pass at red pass, the four others fail: `Rsl2_IncludeStruct`, `Rsl2_struct_levels`, `Rsl2_Malformed_struct_ctor_odd`, `Rsl2_Malformed_struct_scope_different`).
The 40 rows of the malformed table now each name `nullptr` or the second substring (no defaulted member left out). With the option OFF the `rsl2` label is 270 tests, as before the phase, and `rsl2_structs` is empty.

### The maintainer's ruling on the five spec 045 constructs (2026-12-24), and what moved

A member function in a struct, `struct B : A`, `this`, `::` and `private` in a struct are all refused the same way: status `OR_STATUS_UNSUPPORTED`, category `language`, one record, no object, the text
`not supported by this library version yet: <construct> (planned for spec 045)`. The first sentence of the paragraph above ("status ERROR with category `language`") is superseded. What changed: `contracts/diagnostics.md` (the four rows
of section 2 moved to section 1, the `private` row removed from section 2, the two new texts "struct defined twice, differently" and "varying into a uniform member" marked "added in Phase 6"); `tests/rsl2/test_malformed.cpp`
(`kLanguageError` is gone, the four rows `struct_refusal_{method,inherit,this,scope}` are `kRefusal`, as `struct_refusal_private` was); `tasks.md` (T075 names, T078 wording, T095 names `Rsl2_Malformed_struct_scope_different`).
Red re-shown after the change (`-DOPENRENDER_044_RED_TESTS=ON`): `Rsl2_Malformed_struct_refusal_{method,inherit,this,scope}` fail (the interim refusal names `a struct definition`, not the construct), `Rsl2_Malformed_struct_refusal_private` passes.

### T081 to T089: the implementation, green (macOS, `cpujob 044-p6-*`, `OPENRENDER_044_RED_TESTS=ON`)

- `-L '^rsl2_structs$'` 261 of 261 (249 of 261 before the two fixes below; the 12 reds were `struct_compare` modes 0, 3 and 5 and their parity rows), `-L '^rsl2$'` 531 of 531, `-L '^libshader$'` 48 of 48, `-L '^rslcompile$'` 37 of 38: only `Compiler_Rsl2Refused` is red, the T090 stop. The grammar still reports exactly one conflict (`%expect 1`).
- The 40 `Rsl2_Malformed_struct_*` tests each give exactly one record with the contract's text and line (the five spec 045 constructs are UNSUPPORTED, category `language`).
- **T088, detection.** `api/detect.cpp`: `struct NAME {` is "a struct definition" layer 1 and now compiles (`layer1Compiled`); `struct NAME :` is "struct inheritance", `NAME::`/`::` is "scope resolution", `this->` is "\"this\"", a method inside a struct body is "a struct member function" (all spec 045, UNSUPPORTED); a struct formal, a struct return type and an array of structs stay layer-1 interim refusals (T097).
- **The two 044-owned Phase 3 tests that flip because a struct source compiles** (own new files in `tests/rsl2`, listed here, not an existing test of the tree): `tests/rsl2/test_refusal.cpp` loses the row `struct` ("a struct definition (planned for spec 044)") and gains a check that a struct-only source compiles (status OK, an object, no `language` record) under `auto` and `-std=rsl2`; `tests/rsl2/test_detect.cpp` rows "struct then resizable" and "array of structs" move their `firstUnsupported` index from 0 (the struct) to 1 (the resizable array): the struct definition is no longer the construct the compile is refused for.
- **T089, the two approved fixture rewrites** (no stop): `tests/rslcompile/fixtures/rsl2/struct.sl` line 4 `struct pair { float a; float b; };` is now `struct pair { float a = 0; float b = 0; };` and `tests/rslcompile/fixtures/rsl2/rsl2_header.h` line 2 `struct included_pair { float a; float b; };` is now `struct included_pair { float a = 0; float b = 0; };`; both keep their line numbers (`Compiler_Detection` is green).
- **Probe shader edit** (044's own file): `tests/rsl2/shaders/arrow.sl2` declares `n` and `v` of `struct Arr` as `varying vector`: a local vector is varying, and `s->n = a` into a uniform member is the error the language gives (language.md 4).
- **The matrix compare in the `.slo`.** `struct_compare.sl2` needs `meql` (a matrix member compared with `==`), which was a dead opcode: the interpreter has it, the JIT had no case. Added `op_meql` (`shading/rslOps.{h,cpp}`) and its case in `llvmEmitter.cpp`; `meql` leaves `kDeadOpcodes` (`compiler/opcodes.cpp`), so `LibShader_OpcodeCoverage` now covers it. `mneql` stays dead and is not used: the interpreter's `MNCMPEXPR` is wrong (`!(a != b)` sets 1 when the elements are equal); `!=` of a struct is lowered as the negation of the joined `==` (tasks T086 says so). No image, no other opcode and no shader byte moved.
- **Name resolution fix found on the way:** the `extern S s;` lookup skips the RSL globals (`s`, `t`, ...) when it looks for the caller's variable, because a struct variable named `s` met the global `s` first.

### T091: the red switch removed (macOS, `OPENRENDER_044_RED_TESTS=OFF`)

`set(RSL2_RED_P6 ON)` is deleted from `tests/rsl2/CMakeLists.txt` (the variable is never set now, as RSL2_RED_P4 after T063). Reconfigured with `-DOPENRENDER_044_RED_TESTS=OFF`, built: `-L '^rsl2_structs$'` 261 of 261, `-L '^rslcompile$'` 38 of 38 (`Compiler_Rsl2Refused` is green with the approved `test_language.cpp` edit: `struct.sl` and `include-struct.sl` now have `nullptr` for the refusal and are checked as compiling). Every probe is identical in `.rslo` and `.slo` on the three hiders (the 36 `Parity_rsl2-<probe>-<hider>` rows and the 108 render rows of the struct probes).

### T092 to T095: the mutations (`build/mut6.sh <n>`: apply, build, run the exact tests under `cpujob`, restore, `cmp` byte-exact, rebuild, run green)

| # | Mutation (structs.cpp unless noted) | Tests run | Red | Restored |
|---|---|---|---|---|
| 9 | `structDefaultsOfDeclared` returns nothing: a struct local is not initialised to its defaults | `Rsl2_struct_defaults_*` (30) | 30 of 30 | 30 of 30 green |
| 10 | `==` compares only the first leaf | `Rsl2_struct_compare_*` (42) | 24 of 42 | 42 of 42 green |
| 12 | `==` leaves the varying members out of the comparison (the result is uniform when a member is varying) | `Rsl2_struct_compare_*` (42) | 6 of 42: the varying case, mode 3, in every hider and format | 42 of 42 green |
| 13 | a constructor ignores its second pair | `Rsl2_struct_constructor_*` (30) | 12 of 30 | 30 of 30 green |
| 14 | a different repeated definition is accepted | `Rsl2_Malformed_struct_scope_different` | red | green; `Rsl2_struct_scope_*` repeat identically and stay green by design |
| 15 | `rslo.h`: `hiddenCounter` is `static inline` (state shared between compiles) | `Rsl2_Front_NoSharedState` | red: the fresh-context check and the byte identity of two compiles of the struct source | green |

Mutation 15 first used `lastToken`: it was NOT caught (the last token of any finished compile is the end of file, 0), so the test did not look at it. The test now checks `hiddenCounter` (a state a struct compile leaves behind) and the mutation on it is red.

**`Rsl2_Front_NoSharedState` with the abort in the middle of a real member access (T095, coordinator 2026-12-22).** `tests/rsl2/test_front_end.cpp` (a Phase 2 file of 044's own) gains a struct source (`Acc s; s->a = Kd; s = Acc("a", Kd); float r = helper(s->arr[1] + s->a);`) and an observer that throws `CCompileAbort` from `onCall` when the code of the call after the member access is generated. The test asserts that the aborted compile still held the type `Acc` and had made a hidden variable when it ended, that the compile after it gets a fresh context (no `Acc`, `hiddenCounter` 0), and that the bytes of the struct source (`.rslo` and `.slo`) and of the source X are identical before and after one and two aborts.

### T090: the `test_language.cpp` edit (approved by the maintainer, 2026-12-25)

Applied exactly as proposed (`SFixture::refusal` is `nullptr` for `struct.sl` and `include-struct.sl`; `modeRefused()` checks they compile at RSL 2.0 with status OK, an object and no language record). `Compiler_Rsl2Refused` was the only red test of `-L '^rslcompile$'` (37 of 38) and is green with it (38 of 38). New diagnostics text, accepted by the maintainer and added to `contracts/diagnostics.md` section 2 as "added in Phase 6": `the default of struct member "<m>" is not of the type of the member`.

### T096: the Phase 6 gate (macOS, final tree, `OPENRENDER_044_RED_TESTS=OFF`)

| Gate | Result |
|---|---|
| `-L '^rsl2_structs$'` | 261 of 261 |
| `-L '^rsl2$'` | 531 of 531 |
| `-L '^rslcompile$'` | 38 of 38 |
| `-L '^libshader$'` | 48 of 48 |
| `-L '^architecture$'` | 51 of 51 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line added) |
| `-L '^shading_parity$'` | 1622 of 1623 on the first run; the one miss was `ShadingParity_JitPL_trace_samples_cone`, a 120 s timeout under `-j4` load (it passes alone in 112 s: a slow test that predates 044); the rerun on the final tree with `--timeout 300` is 1623 of 1623 |
| The 7 byte tests (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_rslo`, `Rsl2_StdRsl2Same138_slo`) and `Oshader_Transcript` | all pass |
| Bison | still one conflict (`%expect 1`) |

The `mneql` defect in the interpreter (`MNCMPEXPR` computes `!(a != b)`) was left untouched and `mneql` stays in `kDeadOpcodes`; a struct `!=` is the negation of the joined `==`. The maintainer is being asked about it.

The GCC 13 build on the Linux validation host failed once, on `-Werror=missing-declarations` for the new scanner function `rslclex_scan` (a flex `YY_DECL` function with no previous declaration; Clang does not report it). `rslo.l` now declares it first; macOS rebuilt and rerun green after the change (the declaration changes no byte).

**The Linux validation host (GCC 13.3, `-Werror`, `-j2`, per-spec tree, final tree synced and verified by `sha256sum -c`):** build exit 0 after the `rslclex_scan` declaration; `-L '^rsl2_structs$'` 261 of 261, `-L '^rsl2$'` 531 of 531, `-L '^rslcompile$'` 38 of 38, `-L '^libshader$'` 48 of 48, `-L '^architecture$'` 51 of 51, and the 7 byte tests 7 of 7.

## Phase 7: struct formals and returns, `output` elements, array formals, builtins, DSO rows (T097 to T109), macOS, 2026-12-25

### T097 to T100: the tests and the red state (stage 1: written, red, waiting for the coordinator's approval)

Red evidence on the Phase 6 tree (`build`, `-DOPENRENDER_044_RED_TESTS=ON`, `cpujob 044-p7-*`; the regex is in `build/044-p7-regex.txt`; 235 tests, 181 failed, 54 passed):

| Group | Tests | Red | Why it is red on the Phase 6 tree |
|---|---|---|---|
| `Rsl2_struct_formal_<0..6>` (3 hiders, 2 formats) | 42 | 42 | the shader does not compile: `not supported by this library version yet: a struct formal parameter` (the interim row of `detect.cpp`) |
| `Rsl2_struct_return_<0..4>` | 30 | 30 | same, `a struct return type` |
| `Rsl2_passes_element_<0..5>` | 36 | 36 | the shader does not compile: `Identifier expected as return value` then `Varying to uniform assignment` (an array element is not a valid operand of `fresnel`, `setcomp`, `displacement`, `lightsource`) |
| `Rsl2_struct_output_element_<0..5>` | 36 | 36 | compiles; the pixels are wrong: the write through `output float x` is lost (D-d) and a uniform array reaches a varying formal as element 0 (D-e), e.g. mode 0 green is 0.25, want 0.75 |
| `Rsl2_array_formal_fixed_<0..2>` | 18 | 12 | modes 0 and 2 fail on the pixels (element 0 read three times: 0.375, want 0.875); mode 1 (a varying array to a varying formal) passes: it pins what already works |
| `Rsl2_rsl1_formals_rsl2` | 6 | 6 | `-std=rsl2` pixel (0.25, 0.125, 0.375), want (0.75, 0.125, 0.875) |
| `Rsl2_rsl1_formals_auto` | 6 | 0 | green by design: RSL 1 under `auto` keeps its values (0.25, 0.125, 0) |
| `Rsl2_passes_member_<0..5>` | 36 | 0 | green by design: a member is a variable, so a member as the first or output operand of a builtin already works; it is the regression pin of FR-018's member half |
| `Parity_rsl2-<probe>-<hider>` | 18 | 12 | `struct_formal_1`, `struct_formal_5`, `struct_return_4`, `passes_element_0`: the shader does not compile; `struct_output_element_5` and `array_formal_fixed_1` pass (their rslo and slo agree on the wrong or right value alike: parity is not a value check) |
| `LibShader_Rsl2Passes` | 1 | 1 | 11 builtin calls with element operands do not compile (the same two diagnostics); the member half and the store counts are written but not reached |
| `Rsl2_Malformed_dso_struct` | 1 | 1 | `dso_struct_arg`: `Function "struct_op" is not found` (want `the shadeop "struct_op" cannot take or return a struct: "S"` at line 8). `dso_struct_member` (compiles, one `DSO` instruction) and `dso_struct_proto` pass |
| `Rsl2_Malformed_struct_storage_return`, `_storage_formal`, `_formal_write` | 3 | 3 | status 2 (UNSUPPORTED, the interim refusal) where an ERROR with the text is wanted |
| `Rsl2_Malformed_struct_builtin_arg`, `_builtin_message` | 2 | 2 | `Function "sin" is not found` and a different text for `displacement("d", s)` |

Expected values (one table per probe, `tests/rsl2/rsl2_probe_check.cpp`), all in exact binary fractions, at 8 x 8 and 1 sample, tolerance 0.0001 (u is the pixel's x / 16 where the probe says so):

* `struct_formal` modes 0 to 6: (0.125 + u, 0.125, u), (0.75, u, 0.75 + u), (0.75 + u, 0.25, 0.125), (0.5, 0.875, 1.125), (0.5 + u, 0.25, 0.5), a varying-condition split at x < 8 (0, 0.125, 0.125) / (1, 0.125, 1.125), (0.25 + 2u, 0.125, u).
* `struct_return` modes 0 to 4: (0.375, 0.0625, 0.125), (0.375, u, 0.375 + u), (0.5, u, 0.25), (0.875, 0.125, 0.0625), a split at x < 8 (0.0625, 0.125, 0.5) / (1, 0.125, 0.5).
* `struct_output_element` modes 0 to 5: (0.125, 0.75, 0.5), (0.75, 1, 0.25), (0.125, 0.75, 0.5), (0, u, 0.125), (0.125, 0.5, 0.5), a split at x < 8 (0.125, 0.25, 0.5) / (0.125, 0.75, 0.5): the element index is evaluated ONCE (`a[next(c)]`), the copy-back writes the element the call read (D-d); a uniform array reaches a varying formal element by element (D-e).
* `array_formal_fixed`: (0.875, 0.5, 0.25), (u + 0.75, u, 0), (0, 1, 0).
* `passes_member` and `passes_element`, one table: `fresnel` (0.04, 0.96, 1) (normal incidence, eta 1 / 1.5), `setcomp` (0.125, 0.75, 0.5), `setx/y/zcomp` (0.25, 0.5, 0.875), `displacement("d", x)` (1, 0.375, 0.5), `lightsource("k", x)` inside `illuminance(P)` (1, 0.625, 0.5), and mode 5 prints `P7MEMBER 0.437500 0.187500` / `P7ELEMENT 0.437500 0.187500` to the log (`rsl2_probe_check --contains`) and Ci (0.4375, 0.1875, 0.5).
* `rsl1_formals_auto` (an RSL 1 source compiled with no `-std`: its bytes and image do not move): (0.25, 0.125, 0); `rsl1_formals_rsl2` (the same body under `-std=rsl2`): (0.75, 0.125, 0.875).

`LibShader_Rsl2Passes` (`tests/rsl2/test_passes.cpp`, mode `passes`): each of fresnel, setcomp, setxcomp, setycomp, setzcomp, surface, displacement, lightsource, textureinfo, debug and printf with array elements and with struct members compiles at RSL 2.0 with zero records, and the number of element stores (`chkstore*`, `ftoa`, `vtoa`, `mtoa`, `stoa`) exceeds a control by the expected delta (fresnel 2, setcomp and the three setXcomp 1 each, surface 1, displacement 1, lightsource 1, textureinfo 1, debug and printf 0; members add 0). `surface()` and `textureinfo()` are covered at compile level only: no texture file, and `surface()` needs a bound surface reader.

**Findings for the coordinator.**

1. *The "prototype names a struct" half of T099/T103 has no record of its own with `src/shadeop` untouched.* The declaration parser knows the eight basic type words only, so `float struct_vec(Vec)` is rejected and the operand never registered; the shader then says `Function "struct_vec" is not found` (the text of any unknown function). `dso_struct_proto` pins that existing text (green today, and after T103 unless the maintainer wants the shadeop parser changed, which is not 044). The record T103 adds is for the call of a registered operand with a whole struct as an argument (`dso_struct_arg`, red).
2. *New texts that need the maintainer's approval (diagnostics contract additions):* `Can not assign to rdonly p->a` (a write to a member of a non-`output` struct formal; the existing float text with the member spelling), `a struct variable has no storage of its own: "<name>" (declare the members "varying")` reused for a return and for a formal, `struct "<S>" cannot be used with "<op>"` for a builtin and a message builtin, and the contract's DSO text.
3. *Phase 6 behaviour the tests pin and T101 must keep:* RSL 1 under `auto` is untouched (`Rsl2_rsl1_formals_auto`, D-d and D-e). A uniform array of three given to a varying array formal under RSL 1 reads element 0 and then garbage that depends on the pixel (measured at the first attempt of the probe: 0.375, 0.34375, 0.28126 at different pixels): not pinned, and found, not fixed (same class as the `b = a` finding of Phase 4).

Edits to files of 044's own that existed before this phase (all additive): `tests/rsl2/CMakeLists.txt` (the Phase 7 block and `CONTAINS`), `tests/rsl2/rsl2_probe_check.cpp` (the expectations above and `--contains`), `tests/rsl2/test_malformed.cpp` (five rows), `tests/rsl2/api_compile.h` (a trailing `shadeops` parameter with a default), `specs/044-rsl2-structs-arrays/tools/gen_scenes.py` (the Phase 7 scenes; 246 new scenes, none changed). No existing test, reference, fixture or count changed. With `OPENRENDER_044_RED_TESTS=OFF` the new tests are not registered and `-L '^rsl2$'` is 531 of 531 as at the Phase 6 gate.

### Maintainer rulings of 2026-12-25 (Phase 7)

- The four new diagnostics are accepted as given and are in `contracts/diagnostics.md` section 2, marked added in Phase 7: `Can not assign to rdonly p->a`, the storage-word text for a struct return or formal, `struct "<S>" cannot be used with "<op>"` for a builtin or message builtin, and the DSO text for a whole struct passed to a registered operand.
- A DSO prototype that names a struct (`float struct_vec(Vec)`) is rejected by the shadeop declaration parser, which 044 does not touch (`src/shadeop` has no edit), so the operand never registers and a call of it is the ordinary `Function "struct_vec" is not found`; `Rsl2_Malformed_dso_struct` (row `dso_struct_proto`) pins that text, and the new DSO text is given only for a whole struct passed to a registered operand.
- The coverage limits for `surface()` and `textureinfo()` (no scene reads them back in this tree) are accepted as compile-level store counts: `LibShader_Rsl2Passes` counts the stores the compiler emits for an element used as their operand (one each) and the scene tests cover `fresnel`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`, `displacement` and `lightsource` by value.
- The RSL 1 behaviour of a uniform array given to a varying array formal (elements 1 and later are read as garbage that depends on the pixel) is added to GitHub #405 as a comment; the minimal repro (the `.sl`, the RIB, the command and the measured pixels) is in `/private/tmp/claude-501/s/430344846712/scratchpad/rsl1-array-formal-bug/`. 044 changes no RSL 1 byte: the fix applies to an RSL 2.0 source only (D-e).

### T101 to T108: implementation and results on the Linux validation host (GCC 13 `-Werror`), 2026-12-25

The macOS jobs of this phase wait for the maintainer's "timing done" (spec 063's timing run owns the Mac); the build, the Phase 7 labels and mutation 7 ran on the Linux validation host first.

* Build: bison reports no new conflict (`%expect 1` holds), no warning. Two compile errors found and fixed on the way (an unused variable in `detect.cpp` after T104 removed its use; the copy-back register of an element operand was re-locked by the builtin's own release loop, which toggles a lock: `CElementActual::giveBack()` releases what is still locked after that loop).
* `-L '^rsl2$'`: 758 of 766 pass. The 8 failures are two decisions the maintainer has to take (see the report): `Rsl2_StdRsl2Same138_{rslo,slo}` (supertexmap.sl passes a uniform shader-parameter array to a varying array formal, which D-e now copies element by element at the RSL 2.0 level) and `Rsl2_struct_output_element_2` (a uniform member array element given to a varying `output` formal: a varying write cannot go back into uniform storage).
* The other byte tests pass: `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Oshader_Transcript`, `ShaderFormat_Precedence`.
* Mutation 7 (Linux): (a) `CElementActual::end` made a no-op (copy-back left out): 67 of 73 tests of `Rsl2_struct_output_element`, `Rsl2_passes_element` and `LibShader_Rsl2Passes` red, `LibShader_Rsl2Passes` included; (b) a struct formal's leaves given the variable's varying storage instead of the member's: 18 of 42 `Rsl2_struct_formal` red. Both restored byte for byte (`cmp` against the saved copies) and the tree rebuilt: the same 8 tests as above, nothing else.
* Probe fixes in 044's own new files: `struct_formal.sl2` calls `raise(...)` (`bump` is an RSL keyword), `struct_return.sl2` has `uniform float` formals for `ctor` and `pick`.

### Maintainer decisions of 2026-12-25 on the two conflicts, applied and run on the Linux validation host

* `Rsl2_StdRsl2Same138_{rslo,slo}` exempt `shaders/supertexmap.sl` from the byte comparison, by name (`isSupertexmap()` in `tests/rsl2/test_arrays_fixed.cpp`, with a comment citing #405). It passes its uniform shader-parameter arrays `Csmx`, `Osmx`, `Ksmx` and `dispmx` to `array_to_mx(float m[16])`, a varying array formal, and at the RSL 2.0 level D-e copies a uniform array given to a varying array formal element by element (under RSL 1 the call reads element 0 and then garbage). The shader must still compile at `-std=rsl2` and, in `.rslo`, carry no stamp; the other 137 keep the byte check. Nothing under `auto` moves (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped` pass).
* `struct_output_element.sl2`: `struct Hold` declares `varying float arr[3]`; the expected pixels are unchanged. A UNIFORM actual (an element or a member) given to a varying `output` formal keeps the RSL 1 behaviour: the write is lost silently (a varying result cannot go back into uniform storage; no varying-to-uniform opcode exists), and 044 adds no error text for it.
* The renames in `struct_formal.sl2` (`bump` to `raise`, a keyword) and `struct_return.sl2` (`uniform float` formals) are accepted.
* Linux result after the edits: `-L '^rsl2$'` 766 of 766; `-L '^(rslcompile|libshader|shading_parity|architecture)$'` 1767 of 1767 (architecture included); the byte tests, `Oshader_Transcript` and `ShaderFormat_Precedence` pass.

### T105: the inlining cost record (macOS, 2026-12-25; no threshold, the maintainer decides whether a warning is wanted)

Probes (scratch, not in the tree): `struct Big` of N varying float leaves; `float take(Big b)` and `Big make(float v)`; a shader that calls `t += take(a); a = make(t);` K times, so a struct formal and a struct return are inlined K times each. `oshader -std=rsl2`, five runs per row on the build tree under `cpujob` (`cpujob --status` was `free`; the load average at the start was 5.0, falling from the previous jobs' tail, so the machine was quiet but not at rest: the first run of the second block took 0.638 s after the relink, the rest stay within 8 %).

| Case | Pass | Run times (s) | Median | `.rslo` bytes | lines | `#!Code:` lines |
|---|---|---|---|---|---|---|
| 100 leaves, 50 inlines | with DCE | 0.266 0.246 0.243 0.244 0.244 | 0.244 | 669,963 | 25,467 | 20,255 |
| 100 leaves, 50 inlines | without DCE | 0.638 0.238 0.242 0.244 0.238 | 0.242 | 669,963 | 25,467 | 20,255 |
| 8 leaves, 5 inlines | with DCE | 0.006 0.005 0.005 0.006 0.005 | 0.005 | 5,864 | 256 | 188 |
| 8 leaves, 5 inlines | without DCE | 0.006 0.005 0.005 0.005 0.005 | 0.005 | 5,864 | 256 | 188 |

"Without DCE" is the same compiler with the one `pm.addPass(CDCEPass)` line commented out in a scratch edit (restored byte for byte, `cmp`, and the tree rebuilt). DCE removes nothing here: it works on whole variables that are never read, and in this chain every leaf is read by the next copy, so each of the 100 x 50 moves stays. A leaf that is written and never read anywhere is removed (a 3-leaf probe that writes `b` and reads `a` leaves one variable and no write of `b`). So the cost of a struct of K leaves inlined N times is about K x N moves plus the defaults, 20,255 lines for 5,000 leaf copies, 0.24 s of compile time, and nothing is saved by DCE when the copies feed each other.

### macOS gate (T106, T108 and T109), 2026-12-25

* Build: `cmake --build build --config Release -j4` green (cpujob label `044-p7-m1`).
* `-L '^(rsl2|rslcompile|libshader|shading_parity|architecture)$'`: 2532 of 2532 pass (`rsl2` 766, `rslcompile` 38, `libshader` 49, `shading_parity` 1631, `architecture` 51 of 51). T106: no existing `rslcompile` test changed.
* The 7 byte tests (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_rslo`, `Rsl2_StdRsl2Same138_slo`) plus `Oshader_Transcript` and `ShaderFormat_Precedence`: 9 of 9.
* Mutation 7 on macOS: (a) copy-back of an element actual left out (`CElementActual::end` a no-op): 67 of 73 of `Rsl2_struct_output_element`, `Rsl2_passes_element` and `LibShader_Rsl2Passes` red, `LibShader_Rsl2Passes` among them; (b) a struct formal's leaves given the variable's varying storage instead of the member's: 18 of 42 `Rsl2_struct_formal` red. Both restored byte for byte (`cmp`), no `MUTATION` text left, rebuilt; the four affected groups 115 of 115 green.
* The Linux validation host (GCC 13 `-Werror`) ran the same labels before the macOS gate: `-L '^rsl2$'` 766 of 766 and the four other labels 1767 of 1767.


## Phase 8: arrays of structs, both formats (T110 to T118), macOS, 2026-12-26

Followed the `## Spec-kit agent rules` of the worktree's `CLAUDE.md` (identical to the main checkout's). Every build and test ran through `cpujob` (labels `p8-*`, `-j4`).

### T111 and T112: the tests and their red evidence

* New: six probes (`struct_arrays` 5 modes, `wide_leaf` 2, `struct_array_init` 4, `struct_array_compare` 6, `struct_array_copy` 6, `struct_array_actual` 7), three malformed sources (`struct_array_list2`, `struct_array_notctor`, `struct_array_uniform_write`), the opcode test `Rsl2_struct_array_compare_Opcodes`, and 6 parity pairs. 202 registered tests: 180 probe (30 modes x 3 hiders x 2 formats), 18 parity, 1 opcode, 3 malformed. Scenes come from `tools/gen_scenes.py` (`--check` returns 0).
* Red on the Phase 7 tree (`-DOPENRENDER_044_RED_TESTS=ON`): the six shaders do not compile in either format (`not supported by this library version yet: an array of structs`), and `0% tests passed, 202 tests failed out of 202` (the malformed rows give status 2 UNSUPPORTED where an ERROR text is expected).

### T113 and T114: implementation

* `api/detect.cpp`: the layer-1 compiler accepts `an array of structs`; a resizable array of structs and a computed length stay refused (Phases 9 and 11).
* Declaration: `S a[N]` is one aggregate whose leaves are arrays (leaf of a member of `count` items: item `i * count + m` of element `i`); each leaf's `symbolName` is `a[]->path`, so `a->x` finds no variable and reports `"->" needs a struct: "a" is an array of structs`. Defaults repeat the member default for every element. `= { S(...) }` fills all elements, `= { N calls }` fills element by element; any other count, or an item that is not a call of the array's own type, is `the initialiser of "b" needs 1 or 3 calls of "S(...)"` (an error that was already reported inside a call stays alone).
* Element access (`rsloElementTail`, `rsloElementSteps` in `rslo.y`; `elementRead`, `elementAssign`, `elementUpdate` in `structs.cpp`): `a[i]->x`, `a[i]->m[j]`, `a[i]->t->x`, `s->inner[k]->m` read, write, update (`+=`, `-=`, `*=`, `/=`, `++`, `--`); the combined index of nested arrays is `chkindex(outer, inner, n)` (new `CChkIndexExpression`, the first time the compiler emits that opcode), every access is a `chkload`/`chkstore`, so an index outside its array is a read of 0 or a dropped write plus one `array index N is outside` record. A struct element (`a[i]`, `a[i]->t`) as a value is loaded into hidden leaves by `pre`; `a[i] = s` evaluates `s` once and stores the leaves at one hidden index.
* `f(a[i])` and `f(a[i]->t)` as an `output` struct formal: the element is loaded, the formal works on the copy, `argumentPost` stores it back after the body (new `CStructValue::makePost`, `CFuncallExpression::argumentPost`); `f(a[i]->x)` as an `output float` goes through the existing `CElementActual` (index evaluated once). A whole array of structs as an argument: `a whole array cannot be used with "f": "a"`.
* Whole arrays: `==` and `!=` are one `acmp` per leaf joined by `and` (`Rsl2_struct_array_compare_Opcodes`: 3 `acmpf`, 2 `and`, no struct opcode), `b = a` copies leaf by leaf; arrays of different length are not equal (constant 0) and cannot be assigned.
* Bison: no new conflict (`%expect 1` holds), no warning.
* Not new text from the contract (instances of existing rows, reported to the maintainer): `"->" needs a struct: "a" is an array of structs`, `a whole array cannot be used with "->": "a[0]->b"`, `a whole array cannot be used with "f": "a"`, `cannot compare an array of struct "S" with struct "S"`, `cannot assign struct "S" to "a" of type array of struct "S"`, `cannot assign an array of struct "S" to "c" of type struct "S"`, the `a[i]->k` spelling rule below.
* Spelling rule of the element in a message: the root name, `[`, the index text, `]`, then `->path`; the index text is the constant as written, or the plain variable's name, else `...` (`Can not assign to uniform variable a[i]->k`).
* A fractional element index is rounded down like every array index (maintainer, 2026-12-26): `op_chkindex`'s caller `libshader::arrayCheckedIndex` (`arrayOps.cpp`, the one implementation both formats call) floors the outer index as `selectElement` floors the inner one, so `a[1.5]->x` and `a[1.5]->b[j]` read element 1 (a negative or not-a-number outer index still gives no element). Probe `struct_arrays` mode 5 (a uniform `f = 1.5` and a varying `g = 1.5 + 0 * u`, a read of `a[f]->b[2]`, `a[g]->b[3]` and a write `a[f]->b[0] = 50` read back through `a[1]`) in both formats on the three hiders: red before the fix (6 of 6: got (0.078125, 0.039062, 0.082031), want (0.046875, 0.195312, 0.050781)), green after (6 of 6). `contracts/runtime-ops.md` states the rule.
* Fixes in 044's own new test files: `struct_array_actual.sl2` renamed `bump` (an RSL keyword) to `lift`; `wide_leaf.sl2` read `comp(m, 3, 3)`, which is 1 for every element (the `matrix(s)` constructor leaves [3][3] at 1), so its third component uses `comp(m30, 0, 0)` (value unchanged, 30/64).

### T115 and T116: results

* T115: `-L '^rslcompile$'` 38 of 38 pass; no existing test, reference or count changed.
* T116: the switch `RSL2_RED_P8` is deleted (`if(TRUE) # was ...`), `OPENRENDER_044_RED_TESTS` is reconfigured OFF. The 202 Phase 8 tests all pass (first run: 190 of 202, the 12 failures were the `comp(m, 3, 3)` expectation above); the slowest takes 0.76 s.

### T117: mutations (macOS)

* Mutation 4, the index itself in place of `chkindex` (`structs.cpp`, the step into a member array): 72 of 144 of the Phase 8 probe tests (`Rsl2_struct_arrays` 30 of 30, `Rsl2_struct_array_copy` modes 0, 1, 4: 18, `Rsl2_struct_array_actual` modes 1, 4, 5, 6: 24, both formats, three hiders), `Rsl2_struct_arrays_1` naming `records containing "array index": 0, want 1` and the wrong pixel of `a[0]->b[5]`.
* Mutation 8, the leaf read of element `i + 1` (`elementRead`): 132 of 144 red, `Rsl2_struct_arrays` 30 of 30 included.
* Restored with `cmp` against the saved copy, rebuilt, green again; `grep MUTATION` finds nothing.

### T118: macOS gate G1 to G5

* G1: `cmake --build build --config Release -j4` green.
* G2: `-L '^rsl2$'` 968 of 968 (766 before Phase 8 plus the 202), `-L '^libshader$'` 49 of 49, `-L '^shading_parity$'` 1631 of 1631, the 9 byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_{rslo,slo}`, `Oshader_Transcript`, `ShaderFormat_Precedence`) 9 of 9, `-L '^rslcompile$'` 38 of 38.
* G3: `-L architecture` 51 of 51; no allowlist, `domain-map.txt` or `metrics-baseline.txt` line.
* G4: `git diff --name-only HEAD` lists only the compiler files named (`api/detect.cpp`, `expression.{cpp,h}`, `rslo.y`, `structs.{cpp,h}`), `tests/rsl2/**`, `tools/gen_scenes.py`, `tasks.md` and this file; nothing under `src/ri/hiders/` or `src/shadeop/`.
* No Linux run in this phase (the rules validate Linux at the end of converge).

### Phase 8 follow-up: the maintainer's decisions of 2026-12-26 (macOS)

* Seven texts added to `contracts/diagnostics.md` (marked "added in Phase 8") and the element spelling rule, each pinned by a new malformed test (`Rsl2_Malformed_struct_array_{member_arrow,whole_member,whole_arg,compare_struct,assign_to_array,assign_to_struct,zero_length}`, sources in `tests/rsl2/malformed/`, rows in `test_malformed.cpp`): `"->" needs a struct: "a" is an array of structs`; `a whole array cannot be used with "->": "a[0]->b"`; `a whole array cannot be used with "f": "a"`; `cannot compare an array of struct "S" with struct "S"`; `cannot assign struct "S" to "a" of type array of struct "S"`; `cannot assign an array of struct "S" to "c" of type struct "S"`; `Array size for "d" is invalid (0)`. The two initialiser texts and the uniform-write text keep the Phase 8 rows (`struct_array_list2`, `struct_array_notctor`, `struct_array_uniform_write`).
* Red evidence, the Phase 7 refusal put back (`api/detect.cpp` returning only "a struct definition" for `layer1Compiled`, so an array of structs is refused as UNSUPPORTED again): 10 of 10 `Rsl2_Malformed_struct_array_*` red (status 2 where 1 is wanted). One build with six checks in `structs.cpp` switched off (`false &&` in front of each: the shape test of `assignStruct` for `assign_to_array` and `assign_to_struct`, the `is an array of structs` test in `walkElement` for `member_arrow`, the whole-array test at the end of `walkElement` for `whole_member`, `prepareStructArgument` for `whole_arg`, `makeStructComparison` for `compare_struct`): exactly those six tests red (6 of 10), the other four green; weakening `structDeclareArray`'s `length < 1` test leaves `zero_length` green because `rslo.cpp:91` raises the same text for the declaration, so that row is pinned by the Phase 7 run only (red 1 of 1 there). All restored by `cmp`, no `MUTATION` text left.
* Floor fix: see the bullet in the Phase 8 section. `Rsl2_struct_arrays_5-*` 6 of 6 red before, green after; `-L '^rsl2$'` is 981 of 981 (968 plus 6 probe tests plus 7 malformed tests).
* Mutations 4 and 8 re-run on the tree with the floor: mutation 4 (the index itself in place of `chkindex`) 78 of 981 red: `Rsl2_struct_arrays` 36 of 36, `Rsl2_struct_array_copy` modes 0, 1, 4 (18), `Rsl2_struct_array_actual` modes 1, 4, 5, 6 (24); mutation 8 (the read of the next item after the one asked for) 144 of 981 red. Both restored by `cmp`, rebuilt, green.
* Gate on the final tree: build green; `-L '^rsl2$'` 981 of 981; the 9 byte tests 9 of 9; `-L '^rslcompile$'` 38 of 38; `-L architecture` 51 of 51 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line). `arrayOps.cpp` is the one file outside the Phase 8 list that changed (one `floorf`, approved by the maintainer's decision 2); it is clang-format clean.


## Phase 9: resizable arrays, `.rslo` (T119 to T137), macOS, 2026-12-26

### T119 to T123: tests and red evidence (on the Phase 8 tree, c559e51c)

* Approval (coordinator, 2026-12-26): the list of the 11 probe shaders (A1 to A11) and the malformed rows (B1 to B8), with four answers: (1) the stale-lane case of probe 1 does not compile as T119 wrote it (a push under a varying `if` is the FR-013 error), so modes 1 and 2 of `array_declare` replace it (tasks.md T119 carries the change); (2) the leaf rule is pinned now (`Rsl2_array_leaf_rule`, and the refusal of a resizable array of structs) and its language-level test is added to Phase 11 (T146); (3) the first growth is capacity 8; (4) a case with no row in diagnostics.md stops and comes back to the coordinator. The 4096 row of probe 5 is dropped (`Rsl2_Limit` covers 4096 and 4097).
* Probes (`tests/rsl2/shaders/array_*.sl2`, 11 shaders, `.rslo` only, hand-derived values in their headers and in `rsl2_probe_check.cpp`'s `resizableExpectation`): `array_declare` (0 to 2), `array_push_pop` (0 to 2), `array_resize` (0 to 2), `array_reserve` (0 to 2), `array_declare_computed` (n = 0.5, -1, 4097, 3), `array_formal` (0 to 2), `array_alias`, `array_copy_resizable` (0 to 3), `array_compare_resizable`, `array_check_resizable` (0 to 4, also at -t:4), `array_gather` (0 and 1). Scenes by `tools/gen_scenes.py` (`PROBES_P9`, `PROBES_P9_THREADS`; `--check` 0).
* Engine tests (`tests/rsl2/test_limit.cpp`, its own executable): `Rsl2_Limit` (capacities 8, 16, ... 4096; 4097 by push, resize and reserve leaves the header unchanged with 3 reports; a bad length -1 and NaN; `resize(a, 0)` capacity 0 with the block kept; zeroing after a reset; `lanes` at the first growth; a call with no active point changes nothing), `Rsl2_Memory` (10,000 batches of push 100, resize 0, refill: the page chain and the arena position equal the first batch's), `Rsl2_array_leaf_rule` (leaf headers of 3 and 1 items per element resize together, start at 0, new elements read 0).
* Compile-level tests: 27 new rows in `test_malformed.cpp` (`Rsl2_Malformed_*`: the varying-region rows for `if`, `for`, `while`, `break`, `illuminance`, `gather` and its `else`, a whole-array assignment, a function, a formal, an `extern` and a local function; `computed_varying`, `length_constant{,_negative}`, `resize_constant_negative`, `resize_fixed{,_push}`, `fixed_formal_resizable`, `spline_resizable`, `message_resizable` and six twins that must compile, kind `kCompiles`), `test_resizable.cpp` (`Rsl2_ResizableRefusals`: a resizable array of structs and of computed length are refused by name, a resizable array in `.slo` is refused with its text and compiles to `.rslo`; `Rsl2_Names_Resizable`: `arraylength`, `capacity`, `resize`, `push`, `pop` and `reserve` stay usable as names; `Rsl2_Malformed_dso_resizable`), `LibShader_Rsl2Passes` gains 15 resizable cases (DCE, CSE, folding and LICM of each builtin), `Rsl2_Refusal_Text`'s `resizable array` row becomes `resizable array of structs` and a `float a[];` compiles under auto and rsl2.
* Red run: the Phase 9 switch `RSL2_RED_P9` is ON (the 11 shaders are built by `rsl2_red_shaders`, the tests are registered only with `-DOPENRENDER_044_RED_TESTS=ON`). Build (`cpujob 044-p9-redbuild`, `-k`): everything builds except `test_rsl2_limit` (`rslArrayLimits.h` not found, the engine API of T124 and T125 does not exist yet). `oshader -std=rsl2` on each of the 11 shaders gives `not supported by this library version yet: a resizable array (planned for spec 044)` (`array_declare_computed`: `an array with a computed length`). Run (`cpujob 044-p9-redrun`, 136 tests): 135 fail and 1 passes. The 3 engine tests are Not Run (no executable), the 101 probe tests fail (the `.rslo` does not exist), the 12 `Rsl2_Malformed_varying_*`, 6 twins, 9 length and form rows, `Rsl2_ResizableRefusals`, `Rsl2_Names_Resizable`, `Rsl2_Malformed_dso_resizable`, `LibShader_Rsl2Passes` and `Rsl2_Refusal_Text` fail on the refusal text above. The one that passes is `Rsl2_Malformed_length_constant` (`float a[0]` already gives `Array size for "a" is invalid (0)`, the same text `zero_length` pins since Phase 4).

### T124 to T132: implementation (macOS)

* Constants and engine: `src/common/rslArrayLimits.h` (`kMaxResizableLength` 4,096, `kMinResizableCapacity` 8). `src/libshader/shading/arrayOps.{h,cpp}`: the header (`SArrayHeader`: data, length, capacity, allocated, items, lanes), growth to `min(4096, max(needed, 2 * capacity, 8))` from `threadMemory` with the unused part zeroed, one report per shader and kind (`CShader::arrayErrors`), and the `op_ra_*` bodies. Engine API as designed (plan.md leaves it to the implementer): the entry points of runtime-ops section 1 plus the helpers `arrayQuery`, `arrayLoad`, `arrayStore`, `arrayAssign`, `arrayFill`, `arrayDrain`, `arrayRCompare` and `SArrayEnv::strings`; all take the tag array (tag 0 is the active point, nonzero passive, as everywhere in the interpreter).
* Interpreter and loader: `scriptOpcodes.h` (`rareset`, `raresize`, `rareserve`, `ralength`, `racapacity`, `rapush{f,v,m,s}`, `rapop{..}`, `raload{..}`, `rastore{..}`, `racopy{..}`, `rafill{..}`, `radrain{..}`, `racmp{..}`), `shading/rslo.y` (a `resizable` variable line gives a header slot of 8 uniform floats and the element shape to the operand), `compiler/rslo.cpp`/`ir.h`/`irBuilder.cpp`/`rsloEmitter.cpp` (the writer prints `resizable uniform|varying <type> name`, no `[n]`).
* Compiler: `rslo.y` (`T a[]`, `T a[n]` with a uniform non-constant `n`, `T v[]` formals; bison conflicts still 1, `%expect 1`), `arrays.{h,cpp}` (`declareLocalArray`, `arrayRoot`, the six builtins, whole-array `=` and `==`/`!=` as `racopy`/`rafill`/`radrain`/`racmp`, `refuseResizableArguments`), `expression.{h,cpp}` (call binding through aliasing formals, `extern`, element read and write, array lists), `CVariable` fields `resizable`, `unsized`, `declDepth`, `externTarget`, `boundAt`. The varying-region check compares `varyingDepth` at the call with the declaration depth of the array's root (a formal takes the depth of the array passed, an `extern` that of the variable it names). `passes/irOutputs.cpp`: `irOperandOutputs()` lists the array operand of `rapop`, and `irResultIsRead()` is true for the push, resize, reserve, store and `chkstore` family. `api/detect.cpp`: a resizable array of a basic type and a computed length of a basic type no longer count as unsupported; `a resizable array of structs` and the new phrase `an array of structs with a computed length` stay refused (interim, until Phase 11). `llvmEmitter.cpp`: every `ra*` opcode is in `kHandledOpcodes[]` with the refusing branch `resizable arrays in .slo (planned for spec 044)`. `builtinTables.cpp` regenerated by `test_libshader_compiler_table_drift --emit` (the diff is the 37 new `ra*` rows only); `LibShader_CompilerTableDrift` and `LibShader_OpcodeCoverage` green.
* `float a[-1]` gives the existing text `Array size for "a" is invalid (-1)` (a negated literal is folded as a constant length); `resize(a, -1)` gives `the length -1 given to "resize" is below 0`. No text outside diagnostics.md was needed (the three phase-9 texts the maintainer accepted are in diagnostics.md section 4, marked phase 9).
* Three probe sources written in Part 1 used `float f(float x, float y)` (a comma in a formal list); RSL separates formals of different declarations with `;`, so `names_resizable_function.sl2` and `names_resizable_formal.sl2` were corrected to `float x; float y` and `float push, pop; float resize` (the construct under test is unchanged; both compile under `-std=rsl2`).
* No 044 test or tool reads a release file (`ChangeLog.md`, `NEWS.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md`, `LICENSE.md`, `DEVNOTES.md`): grep over `tests/rsl2` and `specs/044-rsl2-structs-arrays/tools` found none.

### T133: lanes and peak memory (macOS, `build`, `.rslo`, `cpujob 044-p9-mem`, `044-p9-mem2`)

One resizable array resized to n elements by a surface on a 16 x 16 pixel patch (`ShadingRate` 1, `gridsize` 1024, one 17 x 17 reyes grid: 289 lanes; raytrace `camerahits` `hits`: 256 hits). Peak resident size in MB (`/usr/bin/time -l`, the figure includes the renderer's own 13 to 19 MB); `-t:1` | `-t:8`.

| hider | element | n = 1 | n = 64 | n = 512 | n = 2048 | n = 4096 |
|---|---|---|---|---|---|---|
| reyes | float | 13.7 \| 18.2 | 13.8 \| 18.3 | 14.3 \| 18.7 | 16.1 \| 20.6 | 18.5 \| 23.0 |
| reyes | color | 13.7 \| 18.2 | 13.8 \| 18.4 | 15.5 \| 20.0 | 20.9 \| 25.3 | 27.9 \| 32.5 |
| reyes | matrix | 13.8 \| 18.3 | 14.9 \| 19.4 | 23.2 \| 27.7 | 51.6 \| 56.1 | 89.5 \| 94.0 |
| raytrace (hits) | float | 13.6 \| 18.3 | 13.7 \| 18.4 | 14.2 \| 18.9 | 15.8 \| 20.5 | 17.9 \| 22.5 |
| raytrace (hits) | color | 13.6 \| 18.4 | 13.8 \| 18.5 | 15.2 \| 19.9 | 19.9 \| 24.6 | 26.2 \| 30.9 |
| raytrace (hits) | matrix | 13.8 \| 18.5 | 14.7 \| 19.4 | 22.0 \| 26.8 | 47.2 \| 51.9 | 80.8 \| 85.4 |

A derivative shade (a surface that also calls `Du`, `Dv` and `calculatenormal`, raytrace `hits`: three lanes per real point) at n = 4096, `-t:1` | `-t:8`: float 26.3 \| 30.8, color 51.5 \| 56.0, matrix 215.0 \| 219.6 MB (n = 1: 13.7 to 14.0 \| 18.3 to 18.6). Conclusion: the worst case measured at the limit (matrix, a derivative shade) is 215 MB over the baseline of 14 MB, about 200 MB for one array, which is below the 227 MB that research R11 predicted from 867 lanes and does not contradict 4,096; the cost grows with threads only by the per-thread baseline (-t:8 adds about 4.5 MB to every row, not a multiple of the array). The limit stays 4,096 (T133 does not stop).

### T134: the existing test edited because `resizable.sl` compiles

`tests/rslcompile/test_language.cpp`, `Compiler_Rsl2Refused`: the fixture `resizable.sl` has its refusal text replaced by `nullptr` (it now compiles, `.rslo`), and the comment line says so. Approved by the maintainer (coordinator relay, 2026-12-26), applied with the implementation. `Compiler_Rsl2Refused` green.

### T135: ASAN run (the one address-sanitizer run of the spec), macOS

* `build-asan` configured with `-DOPENRENDER_ENABLE_JIT=OFF -DCMAKE_CXX_FLAGS='-fsanitize=address -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address -DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address`, built through `cpujob 044-p9-asan-build` and `044-p9-asan-build2` (free space on `/Volumes/Projects`: 5.5 GiB before the configure, 3.6 GiB at the lowest, never below the 2.5 GB floor). Two environment facts, no source or CMake change: (1) the build step that compiles the shadeop probe shader loads two copies of a test fixture through `dlopen` and ASAN reports an odr-violation in the fixture, so the build and the run use `ASAN_OPTIONS=detect_odr_violation=0`; (2) `orender-wire-macos` (the Swift viewer, unrelated to this spec) does not link with ASAN, so the second build used `-- -k`; every target the run needs was built.
* Run (`cpujob 044-p9-asan`): `ctest --test-dir build-asan -R 'Rsl2_RuntimeErrors|Rsl2_array_|Rsl2_Limit|Rsl2_Memory' -j2`: 200 tests, **0 AddressSanitizer reports**; 199 pass, `Rsl2_Limit` fails with the same 10 assertion failures as without ASAN (the tag-convention fault of the test itself, below), none of them a memory report. `build-asan` removed after the run.

### T136: mutations (macOS; each made, rebuilt, run, restored byte for byte, rebuilt; no `MUTATION` text left)

1. The varying-region check never fires (`arrays.cpp`: `if (false && rslo->varyingDepth > root->declDepth)`): `Rsl2_Malformed_varying_*` 12 of 12 red (`varying_assign: status 0 (want 1), object 1`).
2. The bounds check of `raload` dropped (an out-of-range index reads element 0 and reports nothing): `Rsl2_RuntimeErrors_resizable_0` red in four runs (reyes, zbuffer, raytrace and `-t:4`: `records containing "array index": 0, want 1`).
3. New elements not zeroed (`clearElements` returns at once): `Rsl2_array_resize_1` red on reyes, zbuffer and raytrace (`pixel (0, 0): got (5, 0.5, 0.75), want (0, 0.5, 0.75)`).
5. `rapop` removed from `irOperandOutputs()`: **`LibShader_Rsl2Passes` stays green**. Reason, found by reading the passes: DCE, CSE, LICM and uniform lifting decide by whitelists of pure opcodes, and no `ra*` opcode is in any of them and none has a CSE key; the only readers of an array name are `ra*` instructions, so no pass ever holds a fact about an array variable that `rapop`'s output entry would invalidate. A second attempt (5b), adding `rapopf` to DCE's pure list, also stays green (the call's result is read through `IRInstr::result` and DCE keeps it): neither pass-level guard is observable through the compile API. The coordinator approved a white-box check (2026-12-26): new test `Rsl2_IrOutputs` (`tests/rsl2/test_ir_outputs.cpp`, label `rsl2;rsl2_phase3`, links `libRSLCompile_internal`) builds 20 instructions by hand (`rapop{f,v,m,s}`, `rapush{f,v,m,s}`, `raresize`, `rareserve`, `rastore{f,v,m,s}`, `chkstore`, `rareset`, `ralength`, `racapacity`, `raloadf`, `racmp`) and asserts what `irOperandOutputs()` and `irResultIsRead()` return: a pop lists its array operand and does not read its result; push, resize, reserve, store and `chkstore` list nothing and read their result slot (the array); the declaration and the readers do neither. Green on the tree; with mutation 5 applied (`cpujob 044-p9-m5c`) it is red on the four pop rows (`rapopf: irOperandOutputs is [], want [a]`, and the same for `rapopv`, `rapopm`, `rapops`); restored byte for byte (`cmp`), rebuilt, green. `LibShader_Rsl2Passes` is kept.

### Existing tests of 044 that changed because the code landed (approved by the coordinator, 2026-12-26; applied)

* `tests/rsl2/test_limit.cpp` (new in Part 1): the tag convention. The engine and the interpreter treat tag 0 as the active point; the test's `active` array used 1 (`{1,0,1,1,0,1}` becomes `{0,1,0,0,1,0}`, `none` all 1, and `active[p] ? v[p] : 0.0f` becomes `active[p] == 0 ? v[p] : 0.0f`). `Rsl2_Limit`, `Rsl2_Memory` and `Rsl2_array_leaf_rule` green.
* `tests/rsl2/test_detect.cpp` (`Rsl2_Detect`, a Phase 1 test): the `firstUnsupported` index of the rows "struct then resizable" (1 to -1) and "computed length" (0 to -1), because a resizable array of a basic type compiles from T132 on; two comment lines. The rows "array of structs" (index 1) and the class rows are unchanged. No threshold widened, no test disabled.

### T137: macOS gate G1 to G5 (after the two approved test edits and `Rsl2_IrOutputs`)

* G1: `cmake --build build -j4` green (`OPENRENDER_044_RED_TESTS` OFF; the switch `RSL2_RED_P9` is deleted, as `RSL2_RED_P8` was).
* G2: `-L '^rsl2$'` 1116 of 1116 (1115 before `Rsl2_IrOutputs`), `-L '^libshader$'` 49 of 49, `-L '^rslcompile$'` 38 of 38, `-L '^rslshade$'` 112 of 112, `-L '^shading_parity$'` 1631 of 1631 (one run of these five labels and `architecture`: 2992 of 2992); the 9 byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_{rslo,slo}`, `Oshader_Transcript`, `ShaderFormat_Precedence`) 9 of 9, unchanged.
* G3: `-L architecture` 51 of 51; no allowlist, `domain-map.txt` or `metrics-baseline.txt` line.
* G4: the files changed are those of T124 to T132 (`rslArrayLimits.h`, `arrayOps.{h,cpp}`, `scriptOpcodes.h`, `shading/rslo.y`, `compiler/{rslo.y,rslo.h,rslo.cpp,arrays.{h,cpp},expression.{h,cpp},opcodes.{h,cpp},ir.h,irBuilder.cpp,rsloEmitter.cpp,llvmEmitter.cpp,builtinTables.cpp}`, `passes/irOutputs.cpp`, `api/detect.cpp`), `tests/rsl2/**` (including the new `test_ir_outputs.cpp`), `tests/rslcompile/test_language.cpp` (approved), `contracts/diagnostics.md`, `tasks.md` and this file; nothing under `src/ri/hiders/` or `src/shadeop/`.
* No Linux run in this phase (the rules validate Linux at the end of converge).

## Phase 10: resizable arrays, `.slo` (T138 to T145), macOS, 2026-12-26

### T138 to T140: tests and red evidence (on the Phase 9 tree, 0c8e1026)

* Approval (coordinator, 2026-12-26): the six test groups and the four mutations, with three answers: add the render-level probe `array_memory` beside the white-box `memory-jit` mode; all 13 rows in the `.slo` malformed twin table; parity for all 32 scenes.
* Scenes and probes (`gen_scenes.py --check` clean, 1338 scenes): the 11 probe shaders of Phase 9 lose `RSLO_ONLY` (`SLO_DIR STD rsl2`, as the Phase 8 struct probes); `PROBES_P9` and the new `PROBES_P10` (`array_memory`: four rounds of 1000 pushes, `resize(a, 0)`, then 10 pushes; `Ci = (0.625, 0.5625, 0.488525390625)`, no record; `rsl2_probe_check.cpp` probe `resizable_memory`) now also write the `-slo` scenes, `-t4-reyes-slo` for the five `Rsl2_RuntimeErrors_resizable_<m>` modes, and the 8-bit `-parity-<hider>-<fmt>` copies of the 32 Phase 9 scenes.
* New tests (217 registered with `-DOPENRENDER_044_RED_TESTS=ON`; `-L '^rsl2$'` is 1333 there, 1119 in the default configuration, where the 3 `.rslo` legs of `array_memory` are the only new tests): `Rsl2_array_<probe>_<m>-<hider>-slo`, `Rsl2_array_declare_computed_<k>`, `Rsl2_array_formal_<m>`, `Rsl2_array_alias`, `Rsl2_array_copy_resizable_<m>`, `Rsl2_array_compare_resizable`, `Rsl2_array_gather_<m>` and `Rsl2_RuntimeErrors_resizable_<m>-<hider>-slo` (96 `.slo` legs, with the records of the `.rslo` legs), `Rsl2_RuntimeErrors_resizable_<m>-t4-reyes-slo` (5), `Rsl2_array_memory-<hider>-<fmt>` (6), `Parity_rsl2-<probe>-<hider>` (96), `Rsl2_Memory_slo` (1, `test_rsl2_limit_jit`: `test_limit.cpp` built a second time with `RSL2_LIMIT_JIT`, mode `memory-jit`, the 10,000-batch scenario through `op_rareset`, `op_rapushf`, `op_raresize`, `op_ralength`, `op_racapacity` with a `CShadingContext` made active), `Rsl2_Malformed_<row>_slo` (13: the 12 `varying_*` rows and `length_constant`, records equal in severity, category, file, line and text to the `.rslo` run). Extended: `Rsl2_JitSymbols` (the 37 `op_ra*` names, `RSL2_RA_SYMBOLS`), `LibShader_Rsl2Passes` (the 15 resizable cases also compile to `.slo`, the calls of `op_<opcode>*` in the module equal the `.rslo` instruction count; `RSL2_P10_SLO`), `Rsl2_FormatVersions_Slo` (a resizable local compiled by `oshader --jit`: format 2.3.0, the vars entry with the storage word `resizable` and slot size `32`, loads with `languageVersion` "2.0"; `RSL2_P10_SLO`).
* Red switch: `RSL2_RED_P10` (ON until T143, which deletes it): the `.slo` of the 12 shaders are red outputs (`rsl2_red_shaders`), and everything above that needs the JIT's `op_ra*` or the `.slo` of a resizable array is registered, or compiled in, only with `-DOPENRENDER_044_RED_TESTS=ON` (`_p10_on` in `tests/rsl2/CMakeLists.txt`). The default configuration builds and runs as before: `-L '^rsl2$'` 1119 of 1119 (1116 and the 3 `.rslo` legs of `array_memory`).
* Red run (`cpujob 044-p10red*`, `-DOPENRENDER_044_RED_TESTS=ON`, `cmake --build -- -k`, then `ctest -L '^rsl2$'`): 1333 tests, 108 failed, 1225 passed. Builds that fail, for the expected reason: `test_rsl2_jit_symbols` and `test_rsl2_limit_jit` do not link (undefined `op_ra*` symbols: all 37 names, and `op_rareset`, `op_raresize`, `op_ralength`, `op_racapacity`, `op_rapushf`); `rsl2_red_shaders` fails for the `.slo` of `array_check_resizable`, `array_compare_resizable`, `array_gather` and the others with `llvmEmitter: in '<shader>': resizable arrays in .slo (planned for spec 044) (instruction: rareset)`. Failing tests: 101 `.slo` probe legs and 3 `Rsl2_array_memory-*-slo` (`Failed to find shader`: no `.slo` was made), `Rsl2_JitSymbols` and `Rsl2_Memory_slo` (Not Run: no executable), `LibShader_Rsl2Passes` (15 `.slo` compiles refused with the Phase 9 record), `Rsl2_FormatVersions_Slo` (`oshader --jit could not build the resizable module`). Passing on the Phase 9 tree, and why:
  * the 13 `.slo` malformed twins: the front end reports each error before the JIT runs, so the records are equal in both formats already; they are regression guards for T141 (R10: a lifted loop counter must not change a diagnostic), not red tests;
  * the 96 `Parity_rsl2-*` pairs: with no `.slo` made the scene falls back to the `.rslo` of the same name on the search path (as the Phase 8 pairs would); a pair says something only together with the `.slo` legs, which are red;
  * the 3 `.rslo` legs of `array_memory`, `Rsl2_Memory` and the 1116 tests of before.


### T141 to T145: the JIT, the loader and the gate (macOS, 2026-12-26)

* Code: `src/libshader/shading/arrayOps.{h,cpp}` define the 37 `op_ra*` entries (`op_rareset`, `op_raresize`, `op_rareserve`, `op_ralength`, `op_racapacity` and the `f`, `v`, `m`, `s` families of push, pop, load, store, copy, fill, drain and cmp) as wrappers of the functions the interpreter's opcodes call (`arrayPush`, `arrayPop`, `arrayLoad`, `arrayStore`, `arrayAssign`, `arrayFill`, `arrayDrain`, `arrayRCompare`); the thread memory is the active context's `threadMemory`, the lanes of a header are `n` when the array operand's step is not 0, else 1 (the convention approved before T141); a `static_assert` pins `sizeof(SArrayHeader) == 32`. `llvmEmitter.cpp`: the refusal (`resizable arrays in .slo (planned for spec 044)`) is replaced by a dispatch for every `ra*` opcode (operand layout per opcode, `collapseArgs` for the point count and the tags, the lengths of `rafill`, `radrain` and `racmp` read as constants); `embedVars` writes the storage word `"resizable"` and the 32-byte header size for a resizable variable (`sloMetadata.h` documents it; the loader already read such a slot as a uniform one); a resizable source compiles to both formats (`Rsl2_ResizableRefusals`: the `.slo` row now expects status OK, the approved edit of `test_resizable.cpp` and of the comment of `malformed/slo_resizable.sl2`).
* Parity guard (approved): every `Parity_rsl2-*` test carries `REQUIRED_FILES` of its scene's `.slo` and `.rslo` (`rsl2_parity_requires_slo` in `tests/rsl2/CMakeLists.txt`, 165 pairs of Phases 5 to 10), so a pair whose `.slo` was not the one that ran is "Not Run", a failure. On the Phase 9 tree (`-DOPENRENDER_044_RED_TESTS=ON`): `-R '^Parity_rsl2-'` 165 tests, 96 Not Run (the Phase 10 pairs, no `.slo`), 69 passed; with the Phase 8 `.slo` of `struct_arrays` moved aside the Phase 8 pair `Parity_rsl2-struct_arrays_4-reyes` was Not Run, and passed again with the file back. After T141 all 165 passed.
* Probe added in T144 (approved): `array_store_masked` (6 tests `Rsl2_array_store_masked-<hider>-<fmt>`, `tests/rsl2/shaders/array_store_masked.sl2`, probe `resizable_store_masked`). Why the first run of mutation (b) caught nothing, in three layers, each found by a run: (1) no existing probe stored to an element (`a[i] = x`) under a varying `if` (`resizable_0` pushes and loads), so no test of the 1333 reached `op_rastore` with a mask; (2) the first version of the new probe stored in both branches of an `if`/`else`: the masked moves of the literals leave the temporaries of a passive point stale and the two branches share the same temporaries, so an unmasked store repeated the other branch's own store and the image was the same; (3) with the index and the value computed before the `if` (`float i = 1 + 0 * s; float v = 5 + 0 * s;`, not folded: the `.rslo` text keeps the `vufloat`, `mulff` and `addff`) it was still green, because the condition `s > 0.5` fell exactly between the two 9 x 9 grids of the plane (u 0 to 0.5 and 0.5 to 1): a grid whose points are all passive takes `if.skip` (`numActive == 0`) and never calls the store, so the mask was not exercised. **A varying condition that splits no grid exercises no mask: a probe for a mask places its condition inside a grid.** The final probe is `if (s > 0.25) a[i] = v;` (the left grid's vertex columns are 0.0625 apart, the threshold is the fifth); expected `(0.25, 0.5, 0.25)` for x < 4, either side at x = 4 (the blend pixel) and `(0.75, 0.5, 0.25)` right of it. Test of the test: with an expected Ci changed to a wrong value (0.70) on the earlier version all 6 legs failed, so the checker reads this probe's image. A debug print under the mutation (`tags=0x0`, `idx=1`, `src=5` at every point, `lanes=81`) and the emitted IR (`call void @op_rastoref(..., i32 %0, ptr null)`) showed the mutation was real at runtime.
* Stale `.slo` question: `oshader` relinks when `libRSLCompile` is rebuilt and the shaders depend on `oshader`, so a mutation of the emitter regenerates the `.slo` (mutation (b): `oshader` relinked at 21:50:42, the probe's `.slo`, which was also deleted by hand before the build, regenerated at 21:50:50); the build logs of (a), (c) and (d) show `Linking CXX executable oshader` after the library as well ((c) changes the runtime library, which needs no regeneration).
* Mutations (T144; each a temporary `// MUTATION` edit, rebuild, `ctest -L '^rsl2$'`, exact restore checked with `cmp`, rebuild, green, `grep MUTATION src tests/rsl2` empty):
  * (a) the emitter passes `rapush`'s array and value swapped: 145 failed of 1333 (89% passed): `Rsl2_RuntimeErrors_resizable_{0,2,3,4}-slo`, `Rsl2_array_{resize,reserve,push_pop,memory,gather}_*-slo`, the push and pop parity pairs;
  * (b) the emitter passes no tags to `op_rastore` (`ptr null`): with the final probe `Rsl2_array_store_masked-{reyes,zbuffer,raytrace}-slo` failed, 64 of 256 pixels, `got (0.75, 0.5, 0.25) want (0.25, 0.5, 0.25)`; 3 failed of 1339, the 3 `.rslo` legs passed; restored: 6 of 6 and 1339 of 1339;
  * (c) `op_rapop*` destination and array swapped: 25 failed: `Rsl2_array_push_pop_{0,1,2}-slo` (three hiders), `Rsl2_RuntimeErrors_resizable_1-slo` and `-t4-slo`, `Parity_rsl2-array_push_pop_{0,1,2}`, `Parity_rsl2-array_check_resizable_1`;
  * (d) the `vars` node without the `resizable` storage word: 1 failed: `Rsl2_FormatVersions_Slo`.
* Phase 10 tests, final tree: `Rsl2_Memory_slo` passes (the memory of 4000 pushes stays flat after the first batch, T143); `RSL2_RED_P10` and its red outputs are deleted (`tests/rsl2/CMakeLists.txt`: the Phase 9 and 10 shaders compile unconditionally with `SLO_DIR STD rsl2`).
* Gate (T145), build `cmake --build build -j4` rc 0 (only `ld: warning: ignoring duplicate libraries`, as before): G1 `-L '^rsl2$'` 1339 of 1339 (1333 of Phase 10's own and the earlier ones, plus the 6 of `array_store_masked`); G2 `-L '^libshader$'` 49 of 49, `-L '^rslcompile$'` 38 of 38, `-L '^rslshade$'` **109 of 112**, `-L '^shading_parity$'` 1631 of 1631; G3 `-L '^architecture$'` 51 of 51 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line); G4 the 9 byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_{rslo,slo}`, `Oshader_Transcript`, `ShaderFormat_Precedence`) 9 of 9; G5 `grep -rn MUTATION src tests/rsl2` empty. The 3 failures of `rslshade` are `Shade_PackageConsumer`, `Shade_PackageConsumer_Mutation_wrongheader` and `Shade_PackageConsumer_Mutation_emptylibdir`, and each stops at the test's own guard before it installs anything: "run_package_consumer: 3 GB free under .../build/tests/rslshade/work/Shade_PackageConsumer/run, 4 GB are required before the install and the consumer build: nothing was removed or installed". `/Volumes/Projects` had 3.3 GiB free at the run (92% used; 3.7 GiB afterwards) and the test needs 4 GB; they passed (112 of 112) at the Phase 9 gate when the volume had room. It is not a code result; `master-gate` runs these three on macOS and Linux for the phase commit. Not re-run here.
* Formatting: `arrayOps.{h,cpp}` were clang-format clean at `0c8e1026` and are now (the macro backslash columns were the only change); `rsl2_probe_check.cpp`, `test_resizable.cpp`, `test_formats.cpp`, `test_jit_symbols.cpp`, `test_limit.cpp` and `test_passes.cpp` are clean; `llvmEmitter.cpp`, `sloMetadata.h`, `slo_builder.h` and `test_malformed.cpp` were not clean at the start and are not reformatted.

### Merge of master into the branch (e2a814da, GitHub #461 and the other master changes), macOS, 2026-12-26

* Two conflicts, resolved in the merge: `.specify/feature.json` keeps 044's value; in `src/libshader/compiler/llvmEmitter.cpp` all three hunks were in `buildVarTable` and master's side was taken: the code name enters first and the source name is an alias that fills a gap only (`aliases`, `enter(v)`, `tbl.emplace` after every code name, never over an RSL global), which replaces 044's `byCodeName` set and its `if (!mod.layer1Used)` branch for RSL 1 objects. `git diff origin/master` of the file has no hunk in `buildVarTable`; the two `layer1Used` that remain gate the `.slo` 2.3.0 minor (`SLO_FORMAT_MINOR_LAYER1` and the `openrender.shader.layer1` node).
* Gate on the merged tree (cpujob, build rc 0): `-L '^rsl2$'` 1339 of 1339; `-L '^libshader$'` 49 of 49; `-L '^rslcompile$'` 38 of 38; `-L '^shading_parity$'` 1631 of 1631; `-L '^architecture$'` 53 of 53; the 9 byte tests 9 of 9, `Rsl2_StdRsl2Same138_rslo` and `_slo` included (no shader's bytes under `-std=rsl2` differ from `auto` after master's fix, which moved `cel`, `supertexmap`, `uberlight` and `sampling_independence_probe`); `-L '^rslshade$'` 110 of 113: `Shade_PackageConsumer` and its two mutations stop at the test's own guard (3 GB free, 4 GB required; `/Volumes/Projects` had 3.97 GiB free at the re-run), as in Phase 10.

### Merge of master with spec 067 into the branch (9d34ebee: `sloinfo --json`, marker `1.4.0-dev.2.0`), macOS, 2026-12-27

* One conflict, resolved in the merge: `.specify/feature.json` keeps 044's value. `src/sloinfo/sloinfo.cpp` and `tests/CMakeLists.txt` merged without a conflict: the text printer keeps 044's `language "<v>"` line (printed only when `languageVersion` is set) beside 067's `--json` option handling, and `add_subdirectory(rsl2)` sits beside 067's additions.
* Gate on the merged tree (cpujob, build rc 0; the 37 matching lines of the build log are `ld: warning: ignoring duplicate libraries`, the `orender-wire-macos` Swift package's linker warning and the two expected `shadow_nolight_surface.sl` warnings): 067's `-L '^machine_interface$'` 66 of 66; `-L '^version$'` 1 of 1; `-R '^Sloinfo_'` 6 of 6 (`Sloinfo_JsonEqualsApi`, `Sloinfo_JsonFailures`, `Sloinfo_Output137`, `Sloinfo_RsloRejectsNonRslo`, `Sloinfo_MetadataApiOnly` and its `_Fixture`); `-L '^rsl2$'` 1339 of 1339; `-L '^libshader$'` 49 of 49; `-L '^rslcompile$'` 38 of 38; `-L '^rslshade$'` **113 of 113** (the three `Shade_PackageConsumer*` tests ran: the volume has 24 GB free); `-L '^shading_parity$'` 1631 of 1631; `-L '^architecture$'` 53 of 53 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line); the 9 byte tests 9 of 9 (`Rsl2_StdRsl2Same138_{rslo,slo}` included); `grep -rn MUTATION src tests/rsl2` empty.
* `sloinfo --json` on RSL 2.0 objects, checked against `DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json` with 067's checker (`build/tests/machine_interface/mi_schema`, which rejects a bad instance: exit 1 with the missing members named): `array_push_pop.rslo`, `struct_arrays.rslo`, `array_push_pop.slo`, `struct_arrays.slo` and `array_resize.slo` all validate (exit 0). The output carries `"languageVersion":"2.0"` (a string the schema already has) and, for the `.slo`, `"formatVersion":"2"`. The schema needs no place for a struct member or the `resizable` storage: `parameters` lists shader parameters only, and a struct is never a shader parameter or output (contracts/language.md rule 14, spec Q5) and a resizable array is a local only (language.md section on resizable arrays), so neither reaches `ShaderMetadata`. `storage` is a free string in the schema in any case. No schema, `sloinfoJson.cpp` or test change was needed.
* Marker: master is `1.4.0-dev.2.0`; 044's completion PR raises `S` and sets `F` to 0, giving `1.4.0-dev.3.0` (`DEVELOPMENT_PROCESS.md`). `tasks.md` has no marker task and this merge leaves `CMakeLists.txt` at master's value.

## Phase 11: arrays of structs with a computed length and resizable arrays of structs

### T146 to T148: the tests and their red evidence (macOS, 2026-12-27; implementation not started, tests awaiting approval)

* Written: 7 probe shaders (`struct_resize_defaults`, `struct_resizable_{init,compare,alias,copy,loop}`, `struct_leaf_rule`; 28 probes x 3 hiders x 2 formats and 15 parity pairs), `structResizableExpectation` in `rsl2_probe_check.cpp`, 17 malformed sources and rows, `test_structs.cpp` mode `resizable_ops`, `test_passes.cpp` mode `passes_structs`, `test_resizedef.cpp`, the `RSL2_RADEF_*` rows of `test_jit_symbols.cpp` and `test_ir_outputs.cpp`, `test_no_interim.cmake` and its fixture. Registered behind `RSL2_RED_P11` (set in `tests/rsl2/CMakeLists.txt`, deleted by T153); the build tree was configured with `-DOPENRENDER_044_RED_TESTS=ON`.
* Red evidence (cpujob `p11-green`, `p11-red`, `p11-ct`): `rsl2_red_shaders` fails for all seven shaders in both formats with `not supported by this library version yet: a resizable array of structs (planned for spec 044)`; `test_rsl2_resizedef` does not compile (`no member named 'arrayResizeDefault' in namespace 'libshader'`); `test_rsl2_jit_symbols_resizedef` does not link (`_op_raresizedeff|m|s|v` undefined); `ctest -R` of the new compile-level tests: 22 of 27 selected fail (the 5 that pass are the three guard rows `struct_default_type`, `array_needs_array`, `default_resizable` and the fixture `Rsl2_NoInterimRefusals_Fixture`, which must fail the scan and is registered WILL_FAIL). Reasons seen: `Rsl2_IrOutputs_ResizeDef` irResultIsRead is 0 for raresizedef* (want 1); `Rsl2_struct_resizable_Opcodes` and `Rsl2_Passes_StructResize` the interim refusal; `Rsl2_Malformed_array_compare_type` 2 error records (a follow-on `Unable to cast none to float`); `Rsl2_Malformed_default_struct` compiles (status 0); `Rsl2_Malformed_struct_resizable_resize_fixed` gives `"resize" needs an array`; probes fail with `Failed to find shader` (the shaders cannot be built).
* Existing tests that pin the interim refusals and the capability bits: not edited; the proposed diff is held for approval (Rsl2_ResizableRefusals, Rsl2_Refusal_Text, Rsl2_Capabilities, Rsl2_Detect, Rsl2_Front_InterimRefusal, and `Compiler_Capabilities` in tests/rslcompile/test_api.cpp).

### T149 to T155: the code, the existing-test edits, mutations and the gate (macOS, 2026-12-27)

* Approval (coordinator, 2026-12-27): sections A to D of the test list with mutations (c) and (d); edits 1 to 4 of section E and, from the maintainer, edit 5 (`Compiler_Capabilities`); findings 1 to 4 as code changes toward the contract; (i) from the maintainer: `S a[] = {S(..), S(..)}` starts at the list's count; (ii) from the maintainer: `S a[] = {1}` gives `the initialiser of "a" needs calls of "S(...)"` (added to `contracts/diagnostics.md` section 2, marked Phase 11, and pinned by `Rsl2_Malformed_struct_resizable_list_notctor`).
* Engine and opcodes: `raresizedef{f,v,m,s}` (`scriptOpcodes.h`, `opcodes.{h,cpp}`, `llvmEmitter.cpp`, `op_raresizedef*` in `arrayOps.{h,cpp}`, `builtinTables.cpp` regenerated: the diff is the four rows), `libshader::arrayResizeDefault` (one body with `arrayResize`: the new elements take `items` items of the uniform default at every lane). A leaf of a resizable array of structs has `items` = the member's own count, so `arrayPop`, `arrayLoad`, `arrayStore`, `arrayFill`, `arrayDrain` and `arrayRCompare` now treat an element as `items` items (for `items == 1` every line is as it was; a flat item index is `i * items + j`, as in a fixed array of structs). `irOutputs.cpp`: `raresizedef` writes its array operand (`changesArrayInPlace`; finding 4).
* Compiler: `S a[]` and `S a[n]` (`rslo.y` `rsloStructIdentifierList`: `structDeclareArray(name, length)`: a constant length is the fixed aggregate, `[]` or a uniform computed length a resizable one, every leaf a resizable array, `rareset` per leaf; `S b[n]` evaluates `n` once and calls `raresizedef` per leaf with a hidden uniform default per leaf); the six builtins on a whole array of structs (`makeStructArrayBuiltin`, one op per leaf, the varying-region check on the aggregate; a fixed aggregate gets `"resize" needs a resizable array; "a" has the fixed length 3`: finding 3); `push(a, v)`, `pop(a)`, `S a[] = {S(...), ...}` (one `rapush` per call), whole-array `=` and `==`/`!=` through the per-leaf copy and compare (`CArrayCopyExpression`/`CArrayCompareExpression` take their fixed side's length in elements; `quiet` leaves report nothing, so one error per statement); finding 1 (the comparison of arrays of different element types gives the constant 0 after its error: one error); finding 2 (`guardDeclaration`: a struct declaration in the computation of a parameter's default gives `a struct cannot be used while the default of a shader parameter is computed`, once).
* One pre-existing defect found and fixed because a Phase 11 probe hit it: a variable made while an unbraced `for`, `while` or `illuminance` body was parsed lived in the loop's own function, which nobody named, so its operand printed `(null)` in the `.rslo` and the `.slo` emitter failed (`moveff: operand 'dst', 'a' does not resolve`). Reproduced before Phase 11's code with `S b[3]; for (k = 0; k < 3; k += 1) b[k] = a[0];` (Phase 8 code). `CForLoop` and `CIlluminationLoop` carry the loop's function (`scope`) and name its variables (`nameLoopVariables`) when the loop is generated; an RSL 1 loop has none (`Compiler_Bytes137`, `Shaders_BytesUnchanged` unchanged).
* Interim refusals removed: `detect.cpp` (`layer1Compiled` and the two phrases), `diagnostics.{h,cpp}` (`reportInterimRefusal`), `contracts/diagnostics.md` section 4 (now says the final tree has none); `Rsl2_NoInterimRefusals` passes and its fixture fails the same scan. Spec 045's refusals stay. Capability bits (`api/session.cpp`): the RSL2 bit of `compilableLanguages` and `rsl2Layers` = 1; `RSLCompile.h` comments final (the 1.1.0 history row is unchanged).
* Existing tests edited (all approved): `Rsl2_ResizableRefusals` becomes `Rsl2_ResizableCompiles` (`test_resizable.cpp`, mode `compiles`; `malformed/refuse_struct_resizable.sl2` and `refuse_struct_computed.sl2` deleted), `test_refusal.cpp` (the "resizable array of structs" refusal row removed; the capabilities row expects the RSL2 bit and `rsl2Layers == 1`), `test_detect.cpp` (the "array of structs" row's first unsupported 1 to -1), `test_front_end.cpp` (`Rsl2_Front_InterimRefusal` deleted with its helper), `tests/rslcompile/test_api.cpp` (`Compiler_Capabilities`: the RSL2 bit is set and `rsl2Layers == 1`). Red switch `RSL2_RED_P11` deleted (the block is `if(TRUE)`, with the former condition in a comment, as the earlier phases).
* Green run after T149 (`-DOPENRENDER_044_RED_TESTS=ON` still configured, `-L '^rsl2$'`, 1546 tests): 1 failed, `Rsl2_Malformed_array_compare_type` (a second error `Unable to cast none to float`: finding 1, fixed); then 1546 of 1546. Red for the right reason: no refusal text appears in any run any more; the 169 new probe tests render the pixels of `rsl2_probe_check.cpp`, and each mutation below fails the probe it is meant for.
* Mutations (T154; each a temporary edit, rebuild with `cmake --build -- -k`, targeted `ctest -R`, exact restore checked with `cmp`; the `-slo` tests failing show `oshader` relinked and the `.slo` regenerated for (d)):
  * (a) skip the default fill of `raresizedef` (`resizeBody` returns before the fill): 37 of 67 selected tests fail: `Rsl2_array_resize_default`, `Rsl2_struct_resize_defaults_{0..4}` in both formats and three hiders, `Rsl2_struct_leaf_rule_0` in both formats.
  * (b) a constructor list of 2 elements accepted for a 3-element array (the length test and the source index of `structListInitializer`): `Rsl2_Malformed_struct_array_list2` fails, 1 of 299.
  * (c) `racmp` compares different lengths element by element (the length test of `arrayRCompare` removed): 18 of 73 fail: `Rsl2_struct_resizable_compare_3` and `_4` (both formats, three hiders) and `Rsl2_array_compare_resizable` (both formats, three hiders).
  * (d) the compiler resizes only the first leaf (`raresizedef` for `resize` and `S b[n]`): 42 of 169 fail, among them `Rsl2_struct_leaf_rule_0` and `_1`, `Rsl2_struct_resize_defaults_*` and `Rsl2_struct_resizable_copy_2`.
  * After each restore the tree was rebuilt; `grep MUTATION src tests/rsl2` is empty.
* Gate (cpujob; build rc 0 with `-DOPENRENDER_044_RED_TESTS=OFF`, the default configuration; the same 1546 tests are registered as with it ON): `044-p11-compile138` (`Rsl2_StdRsl2Same138_rslo` and `_slo`: all 138 shaders with `-std=rsl2` equal the `auto` bytes) 2 of 2; `-L '^rsl2$'` 1546 of 1546; `-L '^rslcompile$'` 38 of 38; `-L '^libshader$'` 49 of 49; `-L '^rslshade$'` 113 of 113; `-L '^shading_parity$'` 1631 of 1631; `-L '^architecture$'` 55 of 55 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line).
* Found by reading, then reproduced and fixed in the follow-up below: the JIT emitted `raresize` and `rareserve` as `op_raresize(arr, step, len, n, tags)` and `op_rareserve(...)`, which called the engine with `comps` 1 whatever the element type.
* Not offered: an `extern S a[]` (an extern resizable array of structs) is refused with `Expecting a simple float argument`, as an extern array with a computed length is.

### Phase 11 follow-up: `op_raresize` and `op_rareserve` took no element size (macOS, 2026-12-27)

* Assignment (coordinator): the defect is 044's own Phase 10 code, so it is fixed before Phase 12, test first, with a probe, a red run under `.slo`, the fix, a mutation that brings it back and the gate labels. The change is an internal JIT ABI change: no `.rslo` or `.slo` format step, no version step.
* The defect: the interpreter's `RARESIZE` and `RARESERVE` pass the operand's real component count (`RA_SHAPE`), the JIT entries passed 1. `ensureCapacity` sizes the block as `capacity * items * lanes * comps` floats and clears the new elements with the same `comps`, so under `.slo` `resize` and `reserve` of a `color`, `point`, `vector` or `matrix` array (and `reserve` of an array of structs with such a member, which emits one plain `rareserve` per leaf) allocated a third (a sixteenth) of what the later `rapush` and `rastore` write, and cleared one float per element. A string array was the same: one float of the two a pointer takes (`kStringComps`).
* The probe: `tests/rsl2/shaders/array_comps.sl2` (`-std=rsl2`), five modes, the expected pixels derived by hand in its header and written in `rsl2_probe_check.cpp`: 0 `resize` of a `color`, a `point` and a `matrix` array (5, 5, 3 elements) then a store to every element; 1 `reserve` of the three, then a push of every element; 2 `resize` to a shorter length, then pushes up to the full length and stores; 3 `reserve` of two arrays of a struct with a `color` and a `float` member, four pushes each; 4 `string` arrays (`resize`, a store, a push, `reserve` and four pushes of strings of different lengths). Every sum weights an element by its own number and several arrays are alive at once, so an overlap or a misplaced element changes it. Scenes `array_comps_<0..4>-<hider>-<format>.rib` (`gen_scenes.py`, `PROBES_P11F`, 30 probe tests) and the parity pair of modes 1, 3 and 4 (`PARITY_P11F`, 8-bit; 9 more): 39 tests registered (the `rsl2` label: 1546 to 1585).
* Red with the current code (no ASAN needed, the failure is visible in the pixels): 24 of the 39 fail, every one of them `.slo` or a parity pair, and the 15 `.rslo` probes pass. The `.slo` pixels were wrong in the point sum (mode 0: got (0.878906, 0.734364, 0.639160), want (0.878906, 0.751953, 0.639160), varying from pixel to pixel as the heap contents did), in the struct mode (got (1.541016, 0.574219, 1.710938), want (0.820312, 0.585938, 0.878906)) and in the string mode (got (0.5, 0, 0.5), want (0.5, 0.25, 0.5): the new strings were not cleared to `""`).
* The fix: `op_raresize` and `op_rareserve` take `elem` after the length (`arrayOps.h`: the floats of one item of the element type, 1, 3 or 16, and -1 for a string array; `arrayOps.cpp`: `kStringComps` and a string `RaEnv` for -1). The emitter (`llvmEmitter.cpp`) passes it from the array variable of the instruction (`dstDesc.itemBytes / 4`, or -1 for a string): a resizable array's variable has one item, and each leaf of a struct array is its own variable, so each leaf passes its own member's size. The only other caller, `Rsl2_Limit`'s JIT-entry test (`test_limit.cpp`), passes 1 for a float array. `Rsl2_JitSymbols` needed no change (it checks names, and no name moved); no generated table moved (`builtinTables.cpp` unchanged); no shader byte moved.
* Green after the fix: the 39 pass, with `Rsl2_Limit`, `Rsl2_JitSymbols` and the other `Rsl2_array_*` tests (316 selected, 316 passed).
* Mutation (`.slo` regenerated by the rebuild: `oshader` relinked): the emitter passes the constant 1 again (`addInt(B.getInt32(1))` in place of the element size): 24 of the 39 fail (the same 24: every `.slo` probe and parity pair, no `.rslo` one); restored with `cmp`, rebuilt, `grep MUTATION src tests/rsl2` empty.
* Gate (cpujob, build rc 0, `-DOPENRENDER_044_RED_TESTS=OFF`): `-L '^rsl2$'` 1585 of 1585, `-L '^libshader$'` 49 of 49, `-L '^rslcompile$'` 38 of 38, `-L '^rslshade$'` 113 of 113, `-L '^shading_parity$'` 1631 of 1631, `-L architecture` 55 of 55 (no allowlist, `domain-map.txt` or `metrics-baseline.txt` line), the 9 byte tests 9 of 9. `arrayOps.{h,cpp}`, `test_limit.cpp` and `rsl2_probe_check.cpp` are clang-format clean; `llvmEmitter.cpp` was not clean before and was not formatted.

### Phase 11 follow-up: the GCC 13 `-Werror=shadow` failure (2026-12-27)

* CI on the Phase 11 commit failed the Linux build: `structs.cpp:1400`, a local `const CStructType &type` in `CStructArrayLength::getCode` shadowed a member of the class (`-Werror=shadow`, which `libRSLCompile`'s compile options enable; Clang does not report a local that shadows a member in a method). The local is now `aggType`. My first rename, to `structType`, failed on the Linux host with the same error: the class also has a member `structType`. The lesson is recorded here, not in a rule: rename to a name the class does not hold, then build on GCC.
* The Linux validation host (GCC 13, `-Werror`, per-spec tree, remote `cpujob` at `-j4`): the first build (`-k`) printed that one error and no other in the whole tree; the second build after the rename: exit 0, 0 warnings or errors in the log; `-L '^rsl2$'` 1585 of 1585 at `-j4`. No other class added in Phases 9 to 11 produced a shadow error: the build compiles every one of them with `-Wshadow`.
* macOS (`cpujob`): build exit 0, `-L '^rsl2$'` 1585 of 1585, `-L architecture` 55 of 55.

## Phase 12: consumers (T156 to T162), macOS and the Linux validation host, 2026-12-27

### T156 to T158: the tests and their red evidence (approved by the coordinator with four answers: an Exterior probe is added, `nw_surface_f` is the terminal, `peakZoneMemory` measures the memory, `-t:1` against `-t:4`)

* New tests (`tests/rsl2/`, label `rsl2`; the consumer ones also `rsl2_consumers`): `Rsl2_consumer_<kind>-<hider>-<format>` for six kinds (light, volume = an Atmosphere, exterior = the Exterior of a mirror, imager, pattern, mixed) x 3 hiders x 2 formats = 36, the hand-computed pixels in `rsl2_probe_check.cpp`; `Parity_rsl2-consumer_<kind>-<hider>` 18 (`.rslo` against `.slo`, the existing threshold); `Shade_Rsl2` (`test_shade.cpp`, also label `rslshade`); `Rsl2_MetadataEqualsReader` (`test_metadata.cpp`); `Rsl2_Sloinfo` (`check_sloinfo.cmake`); `Rsl2_ThreadIdentity-<hider>-<format>` 6 (`check_thread_identity.cmake`); `Rsl2_Memory_Render-<format>` 2 (`check_memory.cmake`); and 24 `DeterminismSweep_rsl2-<scene>-<hider>-<format>` (`determinism-scenes.cmake`, label `determinism-sweep` only). 89 tests in all that were selected by the red and green runs below.
* Shaders: `consumer_{sum,sum_err,light,volume,exterior,imager,pattern,mixed,memory}.sl2` (compiled with `-std=rsl2`, both formats) and `consumer_control.sl2` (an RSL 1 control for the three tests that need one; not a build product). Scenes (generated by `gen_scenes.py`, `--check` passes, no existing scene changed): 36 probes, 36 parity copies (18 `-parity-` pairs, `.rslo` and `.slo`), 24 sweep scenes in `tests/rsl2/sweep/`, 4 in `tests/rsl2/memory/`. `gen_scenes.py` gained a `{pre}` slot before `WorldBegin` (an Imager statement); the text of every earlier scene is unchanged.
* The pattern scenes put `${CMAKE_BINARY_DIR}/tests/networks/shaders` (`nw_surface_f`, spec 034) on the search path of their tests; nothing under `tests/networks` is edited.
* Red evidence (the nine shaders not yet registered, `ctest -R` of the 89 on the tree before T159): 71 failed and 18 passed. Failing: the 36 probes and 18 parity pairs (`Failed to find shader "consumer_..."`), `Shade_Rsl2` (`Failed to open input file ... consumer_sum.sl2`), `Rsl2_MetadataEqualsReader`, `Rsl2_Sloinfo`, the 6 `Rsl2_ThreadIdentity` and 2 `Rsl2_Memory_Render` tests and the 6 `DeterminismSweep_rsl2-mixed-*` entries. The 18 passing are the sweep entries of the three scenes whose shaders existed already (`struct`, `structarray`, `push`: Phases 6 to 10); they are new tests that pass on arrival and are covered by the mutations below.

### T159 to T162: the shaders, the green run, mutations and the gate

* All six hand-computed probe values held on every hider and both formats on the first run (no discrepancy to report), the Exterior probe included (pixels `x >= 6` read `(0.15, 0.575, 0.55)`, `x <= 5` read `(0, 0.125, 0.25)`; the two pixels at the edge are blends and are checked against both values). The parity pairs agree.
* `Shade_Rsl2` needed four fixes of the test itself, none of the product: the format number of an object is not `ShaderMetadata::formatVersion` (that is `""` for `.rslo` and `"2"` for `.slo`), so the test reads the `.rslo` header (`#!version 2.1.0`, `#!format 2.0`; the RSL 1 control `#!version 2.0.0` with no `#!format`) and leaves the `.slo`'s 2.3.0 to `Rsl2_Stamp` (this program links no LLVM); `struct_resize_defaults` writes `Oi = 1`, not `Os`; the engine oracle reads the `.rslo` and the `.slo` of a shader from one directory, so the test copies the pair into a directory of its own; a header length in a `compare`. It then passes: the library's Ci equals the hand value and the engine oracle's, bit for bit, for `consumer_sum` (n = 4 and n = 2, grid and point set), `consumer_sum_err` and `struct_resize_defaults` mode 2, in both formats; the two run-time errors of `consumer_sum_err` arrive as exactly two records (once each) and a second evaluation reports nothing more.
* `Rsl2_Memory_Render` first compared the images of six frames and found them different on the Linux host: the scene used the default jittered sampler, whose sample positions depend on the frame number, and the interpolation of a constant colour is exact on arm64 and one ulp off on x86. The scene now uses `Hider "reyes" "jitter" [0]` and the shader's values are exact binary fractions (`i / 128`, `Ci = 5050 / 16384`); a test-design fix, no product change.
* `peakZoneMemory` (decision Q3) does count the thread memory of an array: the memory test sees one frame at 7000000 and six frames at 7000000 each, and the mutation below, which keeps the block, moves it by 2 MB a frame (9 to 19 MB); no switch to RSS was needed.
* Mutations (each a temporary edit, `cmake --build -- -k`, targeted `ctest -R`, exact restore checked with `cmp`; the tree was rebuilt after the last one and `grep MUTATION src tests/rsl2` is empty):
  * M1 `arrayPush` skips the element write: 13 of 13 selected fail (`Shade_Rsl2`, the 6 mixed and 6 pattern probes, both formats).
  * M2 the `.rslo` loader refuses the `#!format` line (`formatSeen++ == 0`): 4 of 4 selected fail (`Shade_Rsl2` and the 3 `.rslo` light probes: `Failed to find shader`); the `.slo` ones pass, as they should.
  * M3 the atmosphere is not read in `shade()` and `shadeVolumeSegments` returns at once: 12 of 12 fail, the 6 volume and 6 exterior probes (3 hiders x 2 formats), the Exterior probe included.
  * M4 the copy of a varying connection of a node writes zeros: 6 of 6 pattern probes fail.
  * M5 `ensureCapacity` takes one static block shared by every thread: the 6 `Rsl2_ThreadIdentity` tests fail (`-t:1` and `-t:4` differ).
  * M6 `ensureCapacity` takes its block from a thread stack that is never rewound: both `Rsl2_Memory_Render` tests fail (`peak zone memory grew from 9000000 after the first frame to 19000000 after the sixth`). A first attempt at M6 used a null stack and the render crashed; it was replaced, not counted.
  * M7 `sloinfo` prints no language line: `Rsl2_Sloinfo` fails (line 2 is the first parameter).
  * M8 the compile-time metadata publishes one local: `Rsl2_MetadataEqualsReader` fails (`1 locals against 0`, FR-022).
* Gate on macOS (cpujob, build rc 0, `OPENRENDER_044_RED_TESTS=OFF`): `-L '^rsl2$'` 1650 of 1650 (1585 plus the 65 new), `-L '^rslshade$'` 114 of 114 (`Shade_Rsl2` carries the label), `-L '^rslcompile$'` 38 of 38, `-L '^libshader$'` 49 of 49, `-L architecture` 55 of 55, `Link_*` and `Common_StateOwnership` 13 of 13, the nine byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_{rslo,slo}`, `Oshader_Transcript`, `ShaderFormat_Precedence`) 9 of 9, and the 24 sweep entries (`-L '^determinism-sweep$' -R 'DeterminismSweep_rsl2-' -j2`) 24 of 24.
* Counts for the CLAUDE.md draft (T169): `ctest -N -L '^determinism-sweep$'` is **1091** (the base recorded in T005 is 1067, plus 24); `ctest -N -L '^determinism$'` is **179**, unchanged; `-L '^rsl2$'` is 1650.
* The Linux validation host (GCC 13, `-Werror`, per-spec tree, remote `cpujob` at `-j4`): the first build printed no error. `-L '^rslshade$'` 113 of 113, `-L '^rslcompile$'` 38 of 38 and the 24 sweep entries 24 of 24 passed; `-L '^rsl2$'` 1648 of 1650 on that first run, the two failures being the memory test above, after which the scene and the shader were changed and the tree synced again (see the next line).
* Linux, second run after the memory-scene change (build rc 0): `-L '^rsl2$'` 1650 of 1650 and the 24 sweep entries 24 of 24.

## Phase 13: documents, the document check, the validation record (T163 to T174), macOS and the Linux validation host, 2026-12-27

Project rules followed: the `## Spec-kit agent rules` section of the worktree's `CLAUDE.md` (identical to the main checkout's copy).

### Starting point: the tree with master merged in (T163, decision A of the coordinator)

The branch holds `c3dc9640` (master `03ea4e20`, spec 067 and the changelog line, merged by the coordinator, no conflicts). The tree was rebuilt (`cpujob p13b`, build rc 0) and `Shade_DocPaths` (and its `_Mutation`), `AreaLight_DocPaths`, `PluginAbi_RegistryConsistency`, `PluginAbi_DocPaths` and `Compiler_DocPaths` ran green before any Phase 13 file existed. `CLAUDE.md` is not edited.

### T163 to T165: `Rsl2_DocPaths` and `Rsl2_DocPaths_Mutation` (approved by the coordinator 2026-12-27)

`tests/rsl2/check_doc_paths.cmake` (`cmake -DSOURCE_DIR=<repo> -P`, the style of `Compiler_DocPaths`; a missing, unreadable or empty input is `FATAL_ERROR`, never a skip). It reads `DEVNOTES_DETAILS/RSL2_LAYER1.md`, `COMPILER_LIBRARY.md`, `RSL2_STRUCTS.md`, the headers, the diagnostics contract, `docs/constraints/044-rsl2-structs-arrays.txt` and its README row, and the sweep directory; it reads none of the release files (`ChangeLog.md`, `NEWS.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md`, `LICENSE.md`, `DEVNOTES.md`) and not the documentation site. Items, each failure line naming its item: `limit` (every "limit of N" equals `kMaxResizableLength` of `src/common/rslArrayLimits.h`, and one is stated), `formats` (every ".rslo format X.Y.Z" and ".slo format X.Y.Z" is a version the format headers define and the current one is stated), `api` (guide and `COMPILER_LIBRARY.md` state the compiler API of `RSLCompile.h`), `texts` (the guide quotes verbatim every refusal of section 1 of `contracts/diagnostics.md`, the `"this"` and scope-resolution row as its two texts, and the five run-time records of section 3; every "not supported by this library version yet" text it quotes is in the contract), `paths` (every path reference of the guide and `RSL2_STRUCTS.md` exists; no link to the documentation site), `pointers` (`RSL2_STRUCTS.md` and `COMPILER_LIBRARY.md` name the guide; `COMPILER_LIBRARY.md` no longer says the parser is rewritten and the lock goes, and says the compile lock stays), `headings` (the 11 sections of T166), `facts` (the constraints file carries issue, closes, max-resizable-length, rslo-format, slo-format, compiler-api, sweep-entries (= the 24 `tests/rsl2/sweep/rsl2-*.rib`) and guide, names `Rsl2_DocPaths` in its first comment, and the README lists it).

**Deviation from T164 (approved by the coordinator, decision C).** T164 says "mutant runs as `WILL_FAIL` tests over broken copies of the guide". A `WILL_FAIL` test passes on any failure, including a failure for the wrong reason (a typo in the mutation, a missing file). It is one test, `Rsl2_DocPaths_Mutation` (`tests/rsl2/check_doc_paths_mutation.cmake`): it runs the check on the unmodified inputs (must pass), then on 19 broken copies built in the build directory, and each must fail **with its own expected fragment** (whitespace collapsed, because CMake wraps long messages by terminal width); a mutant whose text to replace is not in the input fails the test (no no-op mutant). The 19 mutants: the guide's limit 4,096 to 4,097; `.rslo format` 2.1.1; `.slo format` 2.3.1; compiler API 1.0.0; a refusal text removed; an invented refusal text; a run-time record removed; a path that does not exist; a link to the documentation site; a heading removed; the constraints file's limit 4095; its `closes` line shortened; the `RSL2_STRUCTS.md` pointer removed; the `COMPILER_LIBRARY.md` pointer removed; the compile-lock sentence replaced by the old one; the README row removed; the header copy's limit 4097 (the guide against a different header); an empty guide; a sweep directory with one scene missing. Both tests carry the labels `rsl2;docs` (timeouts 120 and 600).

Red (`cpujob p13red`, `-R '^Rsl2_DocPaths'`, before the guide existed): both tests failed (`Rsl2_DocPaths`: the guide `DEVNOTES_DETAILS/RSL2_LAYER1.md` is missing; `Rsl2_DocPaths_Mutation`: its unmodified-input run fails for the same reason). The first red run also showed a bug of the check itself (the section-3 run-time texts were found 1 not 5: list elements with an unbalanced bracket merge their neighbours in a CMake list), fixed by encoding the brackets while the texts are collected.
Green (`cpujob p13g`, 8 tests: `Rsl2_DocPaths`, `Rsl2_DocPaths_Mutation`, `Compiler_DocPaths`, `Shade_DocPaths`, `Shade_DocPaths_Mutation`, `AreaLight_DocPaths`, `PluginAbi_RegistryConsistency`, `PluginAbi_DocPaths`): 8 of 8. The script run directly: `Rsl2_DocPaths: limit 4096, .rslo 2.1.0, .slo 2.3.0, compiler API 1.1.0; 7 refusals and 5 run-time texts quoted; 16 path references exist; 24 sweep entries`.

**One finding of the gate, fixed:** `Docs_NoSiteDependency` (`-L architecture`, 54 of 55 in the first gate run) scans test files for the literal of the documentation site's folder, even in a test that checks a guide does not link it. The two scripts now build the string in pieces (`string(CONCAT _site "do" "cs/si" "te")`) and no allowlist line is added; `Rsl2_DocPaths_Mutation` still catches its `site_link` mutant.

### T166 to T168: the documents

* `DEVNOTES_DETAILS/RSL2_LAYER1.md` (new, in the project's own words; Pixar's texts are cited by title and section only): the language as accepted and refused, structs by decisions S1 to S13, resizable arrays and the six builtins, the limit 4,096 and the memory figures of T133 (215 MB worst case, `Rsl2_Memory_Render`), the checks and their five run-time records, RISpec 3.2 section 11.6 and the unchecked RSL 1 arrays (#405 to #409), the formats 2.1.0 and 2.3.0 and the stamp, compiler API 1.1.0, the bounds guard with a nested `if`, the tests, the follow-ups, and the hand-offs to specs 045 and 046.
* `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`: the sentence "Spec 044 rewrites the parser, and the lock goes with it" is now "the front end was reworked area by area; the compile lock stays, and removing it is a spec of its own"; the "Language level and RSL 2.0" section says layer 1 compiles, a class shader and a method are refused, names the formats and the marker, and points to the guide; the capabilities row mentions `rsl2Layers`. `DEVNOTES_DETAILS/RSL2_STRUCTS.md`: a pointer to the guide, and "decisions S1 to S13" in place of "has to decide these itself".
* `docs/constraints/044-rsl2-structs-arrays.txt` (new) and its row in `docs/constraints/README.md`: the facts `Rsl2_DocPaths` compares with the code (no test reads a release file).
* `NEWS.md`: a new entry of 2026-12-27 under Unreleased (the format of master's entries: one bullet, date, text, spec and issue numbers). The spec 043 entry's sentence "RSL 2.0 ... not supported" is reworded to say it was refused and that spec 044 now compiles structs and resizable arrays while a class shader or a method is still refused. `DEVNOTES.md`: the status row of spec 044. `DEVNOTES_DETAILS/BUG_QUEUE.md` and `ChangeLog.md` are not edited. Neither file is read by any test.

### T169: the CLAUDE.md draft

`specs/044-rsl2-structs-arrays/claude-md-draft.md` (not an edit of `CLAUDE.md`): seven places: gotcha 51's two sentences (the parser rewrite and the lock become the Q1 outcome), a new gotcha 60 (master's last is 59) for structs and resizable arrays, the library-names and format sentence (`.rslo` 2.1.0, `.slo` 2.3.0, compiler API 1.1.0), the testing lines and counts (below), Active Technologies, Recent Changes, and the statement that no `src/ri/hiders` file changed. Counts on this tree (`ctest -N`): `-L '^rsl2$'` 1652, `-L '^determinism-sweep$'` 1091 (1067 plus the 24 of spec 044), `-L '^determinism$'` 179 (unchanged), the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) 5847 (5840 plus the 7 of Phase 14), all tests 6941. No sentence names a merge commit, a version marker or a post-merge step.

### T170: the "after" benchmark: not run by the agent

By the coordinator's decision E the benchmark runs last, on an idle machine, started by the coordinator after the maintainer confirms. Readiness: `build-base` still exists (configured and built on 2026-12-21, never touched since); its `oshader` compiled `tools/bench/array_loop.sl2` to `.rslo` and (`--jit`) to `.slo`, and `build`'s `oshader` compiled it too (checked here only to see the inputs work; no time was taken). Command: `~/.claude/bin/cpujob 044-bench-final python3 -I specs/044-rsl2-structs-arrays/tools/bench.py --a build-base --b build --repeat 5 --out specs/044-rsl2-structs-arrays/oracle/bench-final-macos.json` (the base against the base in the same session for the spread: `--a build-base --b build-base`; then `--compile-time` of T014 on `build`). A slowdown above the spread of the base-against-base run is a defect to find, not a number to explain. **T170 was run afterwards: see "T170: the \"after\" benchmark" at the end of this file.**

### T171: SC-009's table (every reworked area and the 138 shaders' bytes after it)

After every area the byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, and from Phase 11 `Rsl2_StdRsl2Same138_{rslo,slo}`) were run on a build that had recompiled every shader with the new `oshader`; the record of each is in the phase named. The plan's review (plan.md "Front-end Review": 20 areas, 7 reworked, 2 small reworks, 11 left or added to):

| Area | Layer-1 need | Decision | Phase and where recorded | Bytes of the 138 shaders |
|---|---|---|---|---|
| Types and the `SLC_*` mask | a type object beside the mask | rework | Phase 2 (T031 to T033), "Area byte checks" | equal (5 of 5) |
| Declarations: locals | struct types, definitions in a function body, defaults, `T a[]`, `T a[n]`, lists | rework | Phase 1 (T024), Phases 6 and 9 | equal (5 of 5, then 7 of 7 and 9 of 9) |
| Declarations: formals | struct formals, `name[]` before a comma (D-a, #421) | rework | Phase 1 (T023), Phase 7 | equal |
| Declarations: shader parameters | none; a struct is refused | one refusal added | Phase 3 | equal |
| Member access and the lexer | `->`, struct names as type names | rework | Phase 6 (T081 to T089) | equal (7 of 7) |
| Assignment targets | members, elements, whole structs and arrays | rework | Phases 4 and 6 | equal |
| Expression typing | struct in `=`, `==`, `!=`, constructors, whole arrays | small rework | Phases 4 and 6 | equal |
| Functions and inlining | per-leaf binding, copy-back, struct returns, array kind through a formal | rework | Phase 7 | equal (9 of 9) |
| Statements and control flow | the varying-region counter | small rework | Phase 2 (T034) | equal (5 of 5) |
| Light constructs, `gather` | the same counter | counter only | Phase 2 | equal |
| Arithmetic | none | left | | equal |
| Texture calls and other builtins | whole arrays and structs checked, a struct in a DSO prototype refused | one check at the call | Phase 7 | equal |
| Preprocessor | none | left | | equal |
| IR and its builder | array operands, new opcodes | additions only | Phases 4, 9 | equal |
| Passes | operands written in place (FR-018) | additions to the shared list and DCE's reads | Phases 4, 9 (`Rsl2_IrOutputs`) | equal |
| `.rslo` emitter | stamp, minor version, header variables | additions | Phases 3, 4 | equal |
| JIT emitter | new opcodes, header slots, stamp | additions | Phases 5, 10 | equal (7 of 7, `cpujob 044-p5-d-bytes`) |
| Builtin tables | the new opcodes | regenerated (`builtinTables.cpp`, the diff is the new rows) | Phases 4, 9, 11 | equal |
| Detection | continue past layer 1 | rework | Phase 3 (T043 to T047) | equal (5 of 5, "area: detection") |
| Compile lock | none | left (Q1) | | equal |

Final tree (this phase): the byte tests and `Oshader_Transcript` and `ShaderFormat_Precedence` 9 of 9 on macOS and on the Linux validation host.

### T171: FR-025's list (every flipped expectation, one by one)

An existing test or reference changed only where the code landed and made its old expectation false; each edit was shown first and applied as approved (the answers are in the phases named). No threshold was widened and no test disabled.

1. `src/libshader/tests/reference/macos/oshader_help.txt`: the `-std=` help line (both occurrences); maintainer, 2026-12-24 (Phase 4, T062). No Linux help reference exists.
2. Phase 3, maintainer 2026-12-22 and 2026-12-23: `Compiler_Detection` and `Compiler_Rsl2Refused` (`tests/rslcompile/test_language.cpp`: the refusal texts of FR-021 and the forced-level text O-23), `Oshader_StdOptionRsl2` (`check_oshader_std_rsl2.cmake`), `Oshader_StdOption` (`check_oshader_std_option.cmake`: `-std=rsl2` on an RSL 1 source is the run without `-std`), `Compiler_Capabilities` and `Compiler_CapabilitiesStatic` (`tests/rslcompile/test_api.cpp`: the forced-compile expectation), `Rsl2_Front_Level`; `LibShader_Format_rslo_newer_refused` and `LibShader_Format_slo_newer_refused` (`src/libshader/tests/test_format_versions.cpp`: a newer minor loads with one warning), `Compiler_ApiVersion` (API 1.1.0), `Shade_BadInputs` (`tests/rslshade/test_bad_inputs.cpp`: a future-minor `.rslo` is no longer refused), the `ShaderFormat_Precedence` references for macOS and Linux (`tests/shaderformat/reference/{macos,linux}/precedence.txt`: ".rslo format 2.1.0", ".slo format 2.3.0", five lines each).
3. Phase 3, after master's single shared verdict (maintainer, 2026-12-23): `tests/unit/common/test_saved_file_version.cpp` lines 72 and 73 (the shader formats ask `formatVersionVerdict`).
4. Phase 4, coordinator on the maintainer's behalf, 2026-12-24: `Rsl2_Stamp` (`checkedWhenStamped` for the `array` row), the comment of `src/libshader/tests/test_compiler_table_drift.cpp` (112 mnemonics), two diagnostics rows.
5. Phase 6, the two fixture rewrites (T089): `tests/rslcompile/fixtures/rsl2/struct.sl` and `rsl2_header.h` give each member a default (`float a = 0;`), since S5 requires one; and `Compiler_Rsl2Refused` for `struct.sl` and `include-struct.sl` (T090, maintainer 2026-12-25): they compile at RSL 2.0 with status OK, an object and no language record.
6. Phase 9 (T134, maintainer by coordinator relay 2026-12-26): `Compiler_Rsl2Refused` for `resizable.sl` (it compiles).
7. Phase 11 (coordinator 2026-12-27; edit 5 from the maintainer): `Compiler_Capabilities` (`tests/rslcompile/test_api.cpp`: the RSL2 bit is set and `rsl2Layers == 1`); and 044's own tests that pinned interim refusals (`Rsl2_ResizableRefusals` became `Rsl2_ResizableCompiles`, a row of `test_refusal.cpp`, `test_detect.cpp`, `test_front_end.cpp`'s interim test deleted).
8. Phase 6 and Phase 10, 044's own earlier tests: the tag convention of `tests/rsl2/test_limit.cpp` and two rows of `Rsl2_Detect` (coordinator, 2026-12-26).

### T171: the measurements of Phase 1, the R6 outcome and the findings

* Phase 1 measurements (starting tree, `build-base`): see "T010, T011, T014" above (the "before" benchmark: `.rslo` 2.124 s with spread 2.5 % and 2.117 s with 1.5 %, `.slo` 3.577 s with 2.7 % and 3.576 s with 1.0 %, taken with the machine not idle; compile time of the 138 shaders `.rslo` 0.689 s with spread 5.3 %, `.slo` 0.756 s with 4.6 %), and "T019 inputs" (the three defects D-a, D-b and D-c on the starting tree).
* R6 outcome: `TArgument.numItems` and `varyingStep` widened to `int` (`shading/shader.h`); the loader's asserts and `(char)` truncations removed (`shading/rslo.y`): D-c, #423. D-a (`name[]` before a comma: the multiplicity -1 in `shading/rslo.y`) is #421, D-b (a varying array initialiser with a binary expression: `expression.cpp`, `getContainer` writes `dest = rslo->lockRegister(src->type)`) is #422.
* Found, not fixed (RSL 1 behaviour left as it was, each recorded on its issue or in the guide): RSL 1 whole-array `b = a` and `a == b` of varying arrays depend on the shading point (#405); a uniform array passed to a varying formal reads garbage at RSL 1 (#405 comment, #408); #406 (RSL 1 index checks), #407 (output through an array element), #409 (a shader parameter of unspecified length), #410 (resizable arrays in `spline`, message passing, DSO and `getlights`), #411 (`{v}` and `{a, b, ...}` initialisers), #415 (structs in shadeop plug-ins); the `mneql` interpreter defect (`MNCMPEXPR` computes `!(a != b)`) with `mneql` kept in `kDeadOpcodes`.

### T172: the PR's `Closes` list

Looked up read-only on 2026-12-27 (`gh issue view <n> --json number,state,title`): #83 OPEN "Spec 044: RSL 2.0 layer 1 — structs and resizable arrays" (the spec's own issue, fully covered); #421 OPEN "oshader: a function parameter "name[]" followed by a comma does not compile" (D-a); #422 OPEN "oshader crashes on a varying array initialiser with a binary expression" (D-b); #423 OPEN "Interpreter: a varying array of more than 255 floats per point gives wrong values" (D-c). Each names the defect the repair of Phase 1 fixes (`Rsl2_Repair_*`, 24 of 24 at the end of Phase 1).

**`Closes #83, #421, #422, #423`** and nothing else.

Left open and named without a closing keyword: #403 (CLOSED already; pull request #424 of the pass change is the precondition), #405 and #406 (RSL 1 whole-array assignment and index checks), #407 and #408 (output through an array element and uniform array to a varying formal in RSL 1), #409, #410, #411, #415, #84 to #86 (specs 045 to 047's scope), #242, #121, #74.

### T173: the consistency pass

* `grep -rn 'planned for spec 044' src tests`: the only hits are comments in `tests/rsl2/test_refusal.cpp` and `test_resizable.cpp` (history of the refused wording), the scan script `tests/rsl2/test_no_interim.cmake` with its fixture, `check_doc_paths_mutation.cmake` (the invented-refusal mutant) and one comment in `tests/rslcompile/test_language.cpp`; `src/` has none. `Rsl2_NoInterimRefusals` (which scans `src/libshader`, comments included) passes.
* The guide, `COMPILER_LIBRARY.md`, the draft and the headers state the same limit, versions and messages: `Rsl2_DocPaths` green on macOS and on the Linux validation host.
* No document names a merge commit, the number of this spec's pull request or a post-merge step (checked by grep over the guide, the draft, the constraints file, the NEWS entry and the `DEVNOTES.md` row; #424 is named as the precondition only).
* `git diff --stat` against the starting tree (`03ea4e20`): no file under `src/ri/hiders/`; `tests/architecture/allowlist.txt`, `domain-map.txt` and `metrics-baseline.txt` unchanged; `kRendererServicesVersion` unchanged (`rendererServices.h` not touched). Files outside `src/libshader/{compiler,shading,runtime,metadata,shade,tests}` and `tests/rsl2` and the spec: the six documents above, `docs/constraints/` (two), `src/common/{formatVersion.h,rslArrayLimits.h,rsloFormat.h,sloFormat.h}`, `src/oshader/oshader.cpp`, `src/sloinfo/sloinfo.cpp`, `tests/CMakeLists.txt`, the `tests/rslcompile`, `tests/rslshade`, `tests/shaderformat` and `tests/unit/common` files of FR-025's list, `.specify/feature.json`, and one table of the documentation site's version page (`docs/site/content/manual/reference/version-management.md`, edited in Phase 3 to state the formats and the marker; nothing in the tree reads it).
* `quickstart.md` sections 1 to 4 (this tree, macOS):
  * Section 1: the five byte tests pass (inside the 9 of the gate below).
  * Section 2: the shader `quick.sl` of the quickstart needs a `;` after the closing brace of the struct to compile here (`struct lamp { ... };`: without it `oshader` reports `Parse error before 'surface'`, the same as for every struct definition in `tests/rsl2`; FR-001 and Pixar's note say the closing semicolon is optional, but the grammar rule `rsloStructDefinition` of `rslo.y` ends in `SL_SEMI_COLON` and `struct t { float a = 1; }` followed by a function or a statement is `Parse error before 'float'`/`'surface'`; no test of 044 omits it. **A gap in FR-001, found by the quickstart run; fixed in Phase 14 below, where the same example compiles as written.**). With it: `oshader quick.sl` and `oshader --jit quick.sl` give `quick.rslo` and `quick.slo`; the `.rslo` begins `#!version 2.1.0`, `#!format 2.0`; `sloinfo` prints `language "2.0"` for both; a render of a bilinear patch (4 x 4, orthographic, one sample, 8-bit rgba, `Hider` reyes, zbuffer and raytrace, `.rslo` and `.slo`: six renders) gives the same pixels in every one, (63 or 64, 127, 127, 254 or 255)/255, that is `Ci` = (0.25, 0.5, 0.5) as hand-computed. `varying lamp a[2];`: `a struct variable has no storage of its own: "a" (declare the members "varying")`, exit 3. `float i;` for the loop counter: `"push" on "w" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition "uniform")`, exit 3 (at the `push` line, as the quickstart says). Reading `w[5]`: the render completes (exit 0) and prints `quick: array index 5 is outside [0, 2)`.
  * Section 3: below.
  * Section 4: `oshader tests/rslcompile/fixtures/rsl2/class.sl`: exit 3, no object, `...class.sl(3) Error: not supported by this library version yet: a class shader (planned for spec 045)`.

### T174: the gate (macOS: `cpujob p13gate-*`, build rc 0; the Linux validation host: GCC 13, `-Werror`, remote `cpujob` at `-j4`)

| Gate | macOS | Linux validation host |
|---|---|---|
| `-L '^rsl2$'` | 1652 of 1652 (1650 plus the two DocPaths tests) | 1652 of 1652 |
| `-L '^rslcompile$'` | 38 of 38 | 38 of 38 |
| `-L '^rslshade$'` | 114 of 114 | 113 of 113 |
| `-L '^libshader$'` | 49 of 49 | not run |
| `-L architecture` | 55 of 55 after the fix of `Docs_NoSiteDependency` above (54 of 55 before it: the same one test on both platforms) | 55 of 55 after the fix |
| the 9 byte tests (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_rslo`, `Rsl2_StdRsl2Same138_slo`, `Oshader_Transcript`, `ShaderFormat_Precedence`) | 9 of 9 | 9 of 9 |
| the DocPaths set (`Rsl2_DocPaths{,_Mutation}`, `Compiler_DocPaths`, `Shade_DocPaths{,_Mutation}`, `AreaLight_DocPaths`, `PluginAbi_DocPaths`, `PluginAbi_RegistryConsistency`, `Docs_NoSiteDependency{,_Fixture}`) | 10 of 10 on the final tree | 19 of 19 (`-R 'DocPaths|PluginAbi_RegistryConsistency|Docs_NoSite'`, the Linux-only and per-platform variants included) |

The Linux validation host: the final tree synced and verified (`sync_linux.sh`, 11,844 files), build rc 0 with GCC 13 `-Werror` (remote `cpujob`, `-j4`), twice (before and after the `Docs_NoSiteDependency` fix; the second run built only what changed). The guide's S7 row was edited again in Phase 14 (the semicolon is optional); `Rsl2_DocPaths` reads no part of that row.

No allowlist, `domain-map.txt` or `metrics-baseline.txt` line was added. The agent stops here; Phase 14 (converge) was not started.

## Phase 14 additions: the optional semicolon after a struct definition (T180 to T184), macOS and the Linux validation host, 2026-12-27

Project rules followed: the `## Spec-kit agent rules` section of the worktree's `CLAUDE.md`. These are the converge additions placed ahead of T175 (the sweep, oracle and nightly runs of T175 to T179 and the benchmark T170 are not run here).

**The gap.** FR-001, research.md and Pixar's note say the `;` after a struct definition's closing brace is optional. `rsloStructDefinition` ended in `SL_SEMI_COLON`, so `struct t { float a = 1; }` followed by a function, a shader or a declaration was `Parse error before ...` (found by the quickstart run of T173). The maintainer's decision (2026-12-27): fix it in 044.

**T180: the tests (approved by the coordinator 2026-12-27, no `;;` row).** `Rsl2_StructSemicolon_<row>` (`tests/rsl2/test_struct_semicolon.cpp`, labels `rsl2;rsl2_structs`): `before_function`, `before_shader`, `before_struct`, `body_before_decl`, `body_before_statement`, `body_before_struct`, `body_then_empty`. Each compiles its source with and without the `;` in `.rslo` and `.slo`: status OK, an object, no record, and the two objects byte for byte equal. Red on the grammar of Phase 13 (`cpujob p14red`): 6 of 7 failed, each only in the without-`;` compile (`Parse error`, no object, `0 bytes`); the with-`;` compile and `body_then_empty` passed.

**T181: the grammar.** `rslo.y`: `rsloStructDefinition` ends in `rsloStructSemicolon`, which is empty or `SL_SEMI_COLON`; `%precedence SL_STRUCT_NO_SEMICOLON` (the empty alternative's `%prec`) and `%precedence SL_SEMI_COLON` are declared before the `%left` lines. A `;` after the closing brace is shifted into the definition, so the file-scope double semicolon is as it was (an error) and a `;` in a body after a definition is part of it (the same program as an empty statement).
* Without the precedence the change adds one conflict (`shift/reduce conflicts: 2 found, 1 expected`, on `SL_SEMI_COLON` in a body: `struct t {...} ;` as the definition's own `;` or as an empty statement). With it, the real build's bison reports no conflict beyond the expected one: `%expect 1` is unchanged, and bison would have failed the build otherwise.
* `bison -Wcounterexamples` on the grammar of Phase 13 (`git show HEAD:src/libshader/compiler/rslo.y`) and on the new one: the same single conflict, state 135 (`SL_CLOSE_PARANTHESIS`: `( rsloAritmeticExpression • )` between `rsloAritmeticTerminalValue` and `rsloVectorMatrixExpression`), the same counterexample text apart from the rule numbers (the two new rules shift them by 2: 276 to 278, 264 to 266, 283 to 285, 284 to 286, 285 to 287). `-v` reports one conflict in both `.output` files. A rule whose resolution the new precedences had moved would have appeared as a conflict in the run without them (2 found, one of them the old one): none did, so no other rule's resolution moved.

**T182: mutation.** In `rslo.y` the empty alternative of `rsloStructSemicolon` (and its `%prec`) removed, so the `;` is required again (`cpujob p14m1`, built with `-k`, `-R Rsl2_StructSemicolon`): 6 of 7 fail (`body_then_empty` still passes, it has the `;`); restored, `cmp` identical, and rebuilt: 7 of 7.

**T183: documents.** The guide's S7 row says the semicolon is optional (`struct t { ... }` and `struct t { ... };` give the same object); it does not say more than one is allowed. The quickstart has a line pointing to the tests; its `quick.sl` (no `;`) compiles as written. `Rsl2_DocPaths` and its mutation green.

**T184: the gate.** macOS (`cpujob p14gate-*`, build rc 0): `-L '^rsl2$'` 1659 of 1659 (1652 plus the 7), `-L '^rslcompile$'` 38 of 38, `-L '^rslshade$'` 114 of 114, `-L '^libshader$'` 49 of 49, `-L architecture` 55 of 55, the 9 byte tests 9 of 9 (the `.rslo` and `.slo` of the 138 shaders unchanged, built with the new `oshader`), the DocPaths set 10 of 10. The Linux validation host (synced, GCC 13 `-Werror`, remote `cpujob` at `-j4`, build rc 0): `Rsl2_StructSemicolon` 7 of 7, `-L '^rsl2$'` 1659 of 1659, `^(rslcompile|libshader|rslshade)$` 200 of 200 (38 + 49 + 113), the DocPaths set 19 of 19, `-L architecture` 55 of 55, the 9 byte tests 9 of 9. Counts for the CLAUDE.md draft: `-L '^rsl2$'` is now 1659 (the draft says 1652; updated below); the sweep is unchanged (no scene added).

## T170: the "after" benchmark (macOS, 2026-12-27, run by the agent after the maintainer freed the machine)

**T170 is open again (maintainer's decision, 2026-12-27): "find the cause first" of the 2.4 % `.rslo` shift below.** Follow-up in the section after this one.

Conditions: the Mac was free of every other session's jobs (the `cpujob` lock free; the bug-fix session was holding its Mac jobs), the 1-minute load average about 3 to 3.7 (the desktop alone; the 5 and 15 minute averages, 5.1 to 5.8 and 6.2 to 6.6, still carried the earlier builds). Each run is its own foreground `cpujob` job with the default timeout. `build` is the merged tree (the branch with master `fa3f64ac` merged in, `31f806c9`), so the comparison with `build-base` (the starting tree of 2026-12-21) includes master's own changes of that period (specs 063 and 067 and the fixes) as well as 044's. The benchmark shader `array_loop.sl2` is plain RSL 1 (`float` arrays, `uniform` and `varying`, 800 rounds), so it contains no layer-1 construct and no checked access; `orender -t:1`, 192 x 192, reyes, five runs of each build per format, alternating A B A B.

| run (`cpujob`) | format | A median (spread) | B median (spread) |
|---|---|---|---|
| `044-bench-base2`: base against base (`oracle/bench-base-base-final-macos.json`) | `.rslo` | 2.112 s (6.7 %) | 2.109 s (0.7 %) |
| | `.slo` | 3.571 s (2.7 %) | 3.565 s (0.5 %) |
| `044-bench-final`: base (A) against `build` (B) (`oracle/bench-final-macos.json`) | `.rslo` | 2.098 s (0.8 %) | 2.153 s (6.6 %) |
| | `.slo` | 3.581 s (2.9 %) | 3.615 s (2.8 %) |

* Median change, `build` against `build-base`: `.rslo` +2.6 % (2.098 to 2.153 s), `.slo` +0.9 % (3.581 to 3.615 s). The spread of the base against itself in the same session is 6.7 % (`.rslo`) and 2.7 % (`.slo`); the change is below it in both formats. The earlier "before" record of T014 (taken under load: `.rslo` 2.124 s, `.slo` 3.577 s, spreads 1.0 to 2.7 %) agrees with the base's medians here (2.098 to 2.112 s and 3.571 to 3.581 s).
* **Reported for the coordinator's reading, not explained away:** the `.rslo` spread of 6.6 % in `build`'s five runs and 6.7 % in one base run each come from a single slow first run (2.290 s and 2.242 s); the other four runs of `build` are 2.148 to 2.156 s (median 2.154 s) and the other four of the base 2.090 to 2.107 s. Without the outlier the `.rslo` runs of `build` are about 2.4 % slower and tightly grouped (spread 0.4 %). So the 2.6 % is within the spread by the recorded measure but is a consistent shift in the five-run set, not noise. The shader reads the same fixed arrays as before; no 044 change is on its path except `TArgument.numItems` and `varyingStep` widened from `unsigned char` to `int` (D-c, `shader.h`: the struct is 16 bytes in memory instead of 8, read per argument by the interpreter) and the merged master changes. Which of those it is has not been measured.
* The cost of the index check in a layer-1 object is not measured by this benchmark (its shader has none) and no threshold is set for it.

Compile time, `cpujob 044-bench-compile` on `build` (`oracle/compile-time-final-macos.json`, five runs over the 138 shaders): `.rslo` median 0.670 s (spread 6.1 %), `.slo` 0.721 s (1.8 %); the "before" record of T014 on `build-base` was 0.689 s (5.3 %) and 0.756 s (4.6 %): no slowdown.

## T170 follow-up: finding the cause of the ~2.4 % `.rslo` shift (2026-12-27)

* Step 1 done: a Release tree of master `fa3f64ac` (the detached worktree `044-base-master-fa3f64ac`, no 044) is configured with the same options as `build` (`cmake -B build -S .`, vcpkg from the environment, the default Release type, Unix Makefiles) and built with `cpujob 044-m-build` for the targets the benchmark needs (`orender`, `oshader`, `sloinfo`, the four display drivers, `openrender_shaders`), rc 0. Nothing in that tree is edited.
* A smoke run (`--repeat 1`, not a measurement, the machine not idle): the first `.rslo` render of the master tree took 3.492 s and the second 2.148 s; the `.slo` pair 3.568 and 3.565 s. **The first render after a build or a pause is slow** (a cold file cache), which is the likely origin of the single slow first runs of the T170 table (2.290 s and 2.242 s). `tools/bench.py` has a new option `--warmup N` (untimed runs of each build before the timed ones, default 0, so the earlier records are reproducible); the timing runs below use it and report the first timed run explicitly.
* Step 4's scratch copy, built ahead of the idle window: a copy of `build`'s source tree (the branch at `31f806c9` with the staged document edits) under the agent's scratchpad, outside the repository's worktrees directory, with **only** `TArgument.numItems` and `TArgument.varyingStep` of `src/libshader/shading/shader.h` back at `unsigned char` (the diff is those two lines; nothing else of the tree differs, so the asserts and truncation casts that #423's fix removed stay removed). Configured and built with `cpujob` at `-j4` for the same targets as the master tree, rc 0, no warning other than the linker's duplicate-libraries note. The fields go back without breaking the build. The compiler is not affected (`oshader` writes `array_loop.rslo` and `.slo` byte for byte as `build`'s does, `cmp` equal). A smoke render (`--repeat 1 --warmup 1`, not a measurement, the machine not idle) runs in both formats. The 300-float array of D-c (#423) would of course fail again in that copy; it is not run, because the copy exists only to time the benchmark shader's path (`float[16]`).

### T170 follow-up: the three timings (macOS, idle machine, load 2.5 to 4, 2026-12-27)

Each is its own foreground `cpujob` job, `--repeat 7 --warmup 1` (one untimed run of each build per format before the timed ones, so the cold-cache first run of the earlier records does not occur). Records are in `oracle/`. Median, with the spread (max - min over median) in brackets.

| Run (A against B) | Format | A | B | Record |
| --- | --- | --- | --- | --- |
| master against master | `.rslo` | 2.152 s (3.7 %) | 2.152 s (1.5 %) | `bench-master-master-macos.json` |
| | `.slo` | 3.554 s (0.9 %) | 3.561 s (0.9 %) | |
| master (A) against `build` (B) | `.rslo` | 2.152 s (1.8 %) | 2.151 s (1.0 %) | `bench-master-vs-044-macos.json` |
| | `.slo` | 3.573 s (7.0 %) | 3.564 s (6.5 %) | |
| `build` (A) against the scratch copy with `unsigned char` fields (B) | `.rslo` | 2.149 s (1.3 %) | 2.163 s (2.2 %) | `bench-044-vs-uchar-macos.json` |
| | `.slo` | 3.553 s (0.8 %) | 3.554 s (1.3 %) | |

Outliers: master against master `.rslo` has one 2.216 s run in A and one 2.173 s run in B; master against 044 `.slo` has one 3.805 s run in A and one 3.785 s run in B (the same position, the third timed run: a pause of the machine, not a build); 044 against the scratch copy `.rslo` has one 2.199 s run in B. No run is dropped from any median.

Reading:
* **master against 044: no shift.** `.rslo` 2.152 s against 2.151 s, `.slo` 3.573 s against 3.564 s. The about 2.4 % `.rslo` shift of the T170 table (2.098 s against 2.153 s) does not reproduce with the base tree rebuilt from master `fa3f64ac` and a warm-up; the cause of the earlier difference is therefore not established (candidates: the `build-base` tree itself, which is not the tree measured here, or the state of the machine in that session); it is not in 044's code, because two builds of 044 and of master agree to 0.1 % here.
* **The #423 widening is not measurable.** `build` against the scratch copy with the two fields back at `unsigned char`: `.rslo` 2.149 s against 2.163 s (the scratch copy is 0.7 % slower, inside the spread of both sides, 1.3 % and 2.2 %), `.slo` 3.553 s against 3.554 s. The widening is not the cause of any shift, and no change of it is proposed.

## Converge (T175 to T179), 2026-12-27, on `79d23a81` (CI green on that commit: master-gate run 52140639974)

Followed the `## Spec-kit agent rules` of the worktree's `CLAUDE.md` (identical to the main checkout's). Every job ran through `cpujob`; the Linux validation host ran its chain at the same time as macOS, `-j4`, only in `openrender-044` (/home free: 6.7 GB at the lowest). The tree on the host was synced to `79d23a81` (11860 files, manifest verified). The task text's `oracle.py --check final` has no `final` record to compare with: the check is `--check base --case A` (as T025 ran it), with the spec-local `tools/oracle.py` (a spec that carries a copy keeps it).

| Run | macOS | Linux validation host | Records |
|---|---|---|---|
| T175 nightly-only tests (18) | 18 of 18 pass | 17 of 18: `SloGates_JitlessDisabled` timeout at 300 s (see below) | `oracle/nightly-final-macos.txt`, `nightly-final-linux.txt` |
| T176 determinism sweep | 1091 of 1091 (1067 + 24), 1132 s at `-j2` | 1091 of 1091, 946 s at `-j4` | `oracle/sweep-final-macos.txt`, `sweep-final-linux.txt` |
| Five byte tests + `Oshader_Transcript`, `ShaderFormat_Precedence` (and the two `Rsl2_StdRsl2Same138_*`) | pass (merge check, gate) | 9 of 9 | |
| T177 byte oracle against the starting tree's records | 1336 scenes compared, **5 differ**, 1662 new (044's own scenes, never compared), 0 unstable | the same 5, 1662 new | `oracle/final-macos.txt`, `final-linux.txt` |

**The five oracle differences are master's, not 044's.** The base record is the starting tree of 2026-12-21; master has moved since. A Release tree of master `7f181fe9` (detached worktree `044-base-master-7f181fe9`, configured as `build`, built with `cpujob 044-m2-build` for `orender`, `oshader`, `sloinfo`, the four displays, the shaders) rendered the five scenes with the oracle's own procedure (`--record`, every scene twice, stable) and so did `build`; `oracle.py --diff five-master five-044` reports `0 scenes moved` (status and every file hash equal; the script check of every scene's status and files is True). In both, `examples/rib/nurbs-trim-sample.rib` exits 255 with no file, and the four zbuffer matte probes (`matte-points-zbuffer`, `zbuffer-matte-points-blue`, `zbuffer-matte-quad-blue`, `zbuffer-matte-quad-depth`, `.tif`) have the same hashes. Causes, from master's own records: spec 067's fifth named exception (a frame whose displays all fail exits 255; `specs/067-machine-interface/validation.md`) and GitHub #367 (`b2dd1e70`: the zbuffer hider writes alpha 0 for a matte pixel; its message says the oracle moves four zbuffer matte probe images). Records: `oracle/five-master-macos.json`, `five-044-macos.json`, `five-scenes.txt`. Linux shows the same five; master was not rebuilt there.

**`SloGates_JitlessDisabled` (T175, Linux): a timeout that 044 owns, measured, not fixed.** It failed in the nightly chain (load 7.7 on the host) and again alone with the host idle (load 0.2 to 1.0): `Timeout 300.11 sec`, rc 8 (`oracle/slogates-alone-linux.txt`). It runs `ctest --show-only=json-v1` in the build tree and walks the JSON with `string(JSON ...)` per test, so its time grows faster than the number of `-slo` tests. On macOS alone: master `7f181fe9` (5280 tests, 1092 `-slo`) 95.0 s; `build-base`, the starting tree (5163, 1078) 120.7 s; `build` (6963 tests, 1753 `-slo`, 044 adds 1683 tests and 661 `-slo` ones) timeout at 300.03 s alone, and 284.3 s in the nightly run (the same test passed there by 16 s). No threshold was widened and nothing changed; the options are the maintainer's: a faster `check_slo_gates.cmake`, or a larger `TIMEOUT` in `tests/visual/slo-gate-scenes.cmake`, or a change of the test list.

### Decisions of the maintainer (2026-12-27, relayed by the coordinator) and what followed

1. **`SloGates_JitlessDisabled`: the check is made faster, the 300 s timeout stays.** `tests/visual/check_slo_gates.cmake` (an existing test outside 044, edit approved) fetches each test's entry from the JSON list once (`string(JSON _entry GET "${_json}" tests ${_i})`) and reads the name and the properties from that entry; every check, message, family and the `ALLOWED` rule are as they were. Evidence (`oracle/slogates-script-compare.txt`): the old and the new script, run by `cmake -P` with one added line that writes the names they collect, give the same names (`cmp`) and the same printed lines on 044's list (1753 `-slo` tests, `0 wrong`) on macOS and on the Linux validation host, and on the starting tree's list (`build-base`, 1078; master's worktree had been removed by then). Times alone: macOS 044 old 260 s, new 41 s; starting tree old 116 s, new 17 s; Linux 044 old 533 s, new 81 s. The test itself, alone: macOS 38.76 s, Linux 81 s, both Passed (300 s unchanged). Failure modes of the new script on 044's list: `-DHAVE_LLVM=OFF` gives 1633 "enabled in a build without the JIT" errors and `SloGates: failed` (exit 1); a family that matches nothing (`-DFAMILIES=NoSuch=^NoSuchTest_$`) fails (exit 1). `bash scripts/ci/check-format.sh HEAD`: every changed file that was formatted before still is.
2. **T177 accepted.** The five differences are master's: spec 067's exit 255 (`nurbs-trim-sample.rib`, a frame whose displays all fail) and #367's zbuffer matte alpha (four `.tif`), and the master tree `7f181fe9` and 044 agree on all five (`oracle.py --diff five-master five-044`: 0 scenes moved; records `oracle/five-*`). 044 itself changes no byte of any existing scene (1331 of 1336 equal to the starting tree on macOS and on the Linux validation host).
3. **The Linux nightly-only tests re-run** with the new script: 18 of 18 pass (`oracle/nightly-final-linux.txt`; `SloGates_JitlessDisabled` 84.2 s; the first run with the timeout is kept as `oracle/nightly-linux-run1.txt`). macOS: 18 of 18 (`SloGates_JitlessDisabled` 284 s with the old script, 38.8 s with the new one alone).

### T179: the converge report

**The six runs.** (1) macOS nightly-only 18 of 18; (2) Linux nightly-only 18 of 18 (after the script fix; 17 of 18 before it); (3) macOS determinism sweep 1091 of 1091; (4) Linux sweep 1091 of 1091; (5) macOS byte oracle 1336 compared, 5 differ (master's, 0 against master); (6) Linux byte oracle the same 5. Every failing set against the starting tree's: none besides the SloGates timeout (fixed in the script, which the starting tree never reached). The Linux `TextureTile_RenderByteIdentical` (#45) and the macOS skips are the `tests/ci/skips.txt` ones and did not occur in these runs.

**Oracle counts.** 1336 scenes compared on each platform (1299 exit 0, 37 exit 255 on the base; with the five master differences 1331 equal, 4 differing images and 1 status), 1662 new scenes (044's own `tests/rsl2/scenes`, never compared; 24 of them are in the base), 0 unstable, 0 excluded scenes (`oracle/excluded-scenes.txt` lists none).

**The benchmark.** SC-008, see "T170": the median change against master is `.rslo` +0.0 % (2.152 and 2.151 s) and `.slo` -0.3 % (3.573 and 3.564 s) on the idle machine with a warm-up; the earlier 2.6 % `.rslo` shift did not reproduce; the #423 widening costs nothing measurable (`.rslo` 2.149 s against 2.163 s with the two fields back at `unsigned char`, inside the spread).

| SC | Evidence | Where |
|---|---|---|
| SC-001 (the 138 shaders' bytes) | `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Rsl2_StdRsl2Same138_{rslo,slo}` pass on macOS and Linux at every phase gate and in the last gate on `79d23a81` (CI); no RSL 1 shader raises the new warning (`Compiler_NoNewShadowWarnings`) | "Area byte checks", "T171: SC-009's table", Phase gates, T174, this section |
| SC-002 (every construct has a hand-computed probe in both formats, parity on three hiders) | `Rsl2_struct_*`, `Rsl2_array_*`, `Rsl2_resizable_*` probes and the `Parity_rsl2-*` pairs, 1659 `^rsl2$` tests | Phases 4 to 10, T096, T109 and the later gates |
| SC-003 (every error case one record, no crash, no read outside an array) | `Rsl2_Malformed_*` (124 tests over `tests/rsl2/malformed`, 120 sources, `test_malformed.cpp`), `Rsl2_Limit`, the check accesses (`Rsl2_Stamp`) | Phases 6 to 11 |
| SC-004 (thread identity, sweep, oracle, nightly-only) | the 24 `DeterminismSweep_rsl2-*` entries identical at `-t:1`, `-t:2`, `-t:4` (`Rsl2_ThreadIdentity-*`, 6 tests), the sweep 1091 of 1091 and the nightly-only tests 18 of 18 on macOS and Linux | this section, `oracle/sweep-final-*`, `oracle/nightly-final-*` |
| SC-005 (language fixtures) | `Compiler_Rsl2Refused` (`struct.sl`, `resizable.sl`, `include-struct.sl` compile; `class.sl`, `method.sl` stay refused; `nm-*` unchanged) | "T171: FR-025's list", items 5 to 7 |
| SC-006 (`libRSLShade`, `orender`, `sloinfo`) | `Rsl2_FormatVersions_Shade_{Rslo,Slo}` (`test_formats_shade.cpp`), the probe renders through `orender` (`Rsl2_struct_*`, `Rsl2_array_*`), `Rsl2_Sloinfo` (`check_sloinfo.cmake`), `-L rslshade` 114 of 114 | Phases 3, 10, 11, 13, 14 |
| SC-007 (architecture) | `-L architecture` 55 of 55 on both platforms, no allowlist, `domain-map.txt` or `metrics-baseline.txt` line | each gate; the merge check of this branch |
| SC-008 (the benchmark) | above | "T170" |
| SC-009 (the review table) | the table of 20 areas with the bytes after each | "T171: SC-009's table" |

**Found, not fixed** (open, named without a closing keyword): #405 (RSL 1 whole-array `b = a` and `a == b` of varying arrays depend on the shading point; 044 keeps the bytes under `auto` and warns), #406 (RSL 1 index checks), #407 (output through an array element), #408 (a uniform array passed to a varying formal reads garbage at RSL 1), #409 (a shader parameter of unspecified length), #410 (resizable arrays in `spline`, message passing, DSO and `getlights`), #411 (`{v}` and `{a, b, ...}` initialisers), #415 (structs in shadeop plug-ins); the `mneql` interpreter defect (`MNCMPEXPR` computes `!(a != b)`, `mneql` kept in `kDeadOpcodes`); a UNIFORM actual (an element or a member) given to a varying `output` formal loses the write silently at RSL 1 as before (no varying-to-uniform opcode; no error text added, maintainer 2026-12-25); `shaders/supertexmap.sl` passes uniform arrays to a varying array formal and is exempt from `Rsl2_StdRsl2Same138` by name (#405). Found and fixed here: the `SloGates_JitlessDisabled` timeout (a slow check, not a threshold change).
