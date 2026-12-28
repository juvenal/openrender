# Implementation Plan: RSL 2.0 Layer 1, Structs and Resizable Arrays

**Branch**: `044-rsl2-structs-arrays` | **Date**: 2026-12-20 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/044-rsl2-structs-arrays/spec.md` (GitHub #83), with the maintainer's ten answers of 2026-12-20, the thirteen struct decisions S1 to S13 of 2026-12-21 (after reading Pixar's
"Structs in RSL"), and a
static reading of the source at `238b8b16` ([research.md](research.md)). No build, test or render was run at this stage.

## Summary

Compile and run `struct` and resizable arrays in both formats, and change no byte of an RSL 1 object.

- **Structs are resolved in the front end.** A struct variable becomes one ordinary variable per member; an array of structs becomes one array
  per member. The IR, the passes, the objects, the loaders and the engine never see a struct (research R4). Structs need no new opcode, so both
  formats get them at once.
- **A resizable array is a small header in the variable's slot and a data block in the shading context's scratch arena** (R7). It is empty at
  the start of every shader execution and its memory goes back at the end. Allocation is one per growth per batch, never per point; no lock.
- **New opcodes, one body.** Loads, stores, length changes and copies are whole-batch instructions; the interpreter and the JIT call the same
  C++ function (R8). Fixed-length arrays of RSL 1 objects keep their opcodes, bytes and speed.
- **The language level decides the tokens.** At the RSL 1 level the lexer and the parser do exactly what they do today. At the RSL 2.0 level
  `struct` is a keyword and `->` a token; a member is selected with `->` and `.` stays the dot product (decision S1, R5). The compile lock stays.
- **Struct values are built in the front end too.** Defaults, constructor calls and struct array lists become ordinary moves into the leaves;
  struct `==` and `!=` become one existing comparison per leaf, joined with `and` (R20, R21). No new opcode for fixed structs; a resizable
  array of structs takes one, `raresizedef`, so the elements `resize` adds start at the defaults (maintainer, 2026-12-21).
- **The front end is reworked in seven areas of twenty, not rewritten.** The review table below gives the need for each.
- **Formats** `.rslo` 2.1.0 and `.slo` 2.3.0, recorded only by an object with a layer-1 construct, with the language marker (`#!format 2.0`, the node `openrender.shader.format`; written only by such an object, only that marker refuses a renderer that cannot run RSL 2.0); compiler API 1.1.0.

The source contradicts the spec in four places (research F1). The most important: FR-012 relies on a run-time out-of-range error that RSL
arrays do not have in either backend today.

## Technical Context

**Language/Version**: C++20 (`-Werror`), C17 for `RSLCompile.h`, the flex and bison grammar of the RSL compiler, CMake 3.19 or newer.

**Primary Dependencies**: none new. LLVM as today; the `.slo` half is absent in a build without the JIT.

**Storage**: memory only; `.rslo` and `.slo` objects gain an optional stamp and minor version.

**Testing**: ctest. New label `rsl2` (suite `tests/rsl2/`, its shaders in `tests/rsl2/shaders/`, FR-026; their sources end in `.sl2`, not `.sl`, so that `Compiler_NoNewShadowWarnings` does not read them and `oshader_all_skip.txt` stays as it is: settled 2026-12-21), existing labels `rslcompile`,
`libshader`, `rslshade`, `shading_parity`, `determinism-sweep`, `architecture`.

**Target Platform**: macOS (Apple Silicon, vcpkg), Linux (Ubuntu 24.04, GCC 13). The Linux runs use the Linux validation host, in a tree of its own, `openrender-044`, keeping 2 GB free on `/home` (settled 2026-12-21).

**Project Type**: renderer with its shader compiler (libraries and CLIs).

**Performance Goals**: none lost on an RSL 1 object (SC-008, by identical bytes and by measurement). Growth of a resizable array is amortised by
doubling.

**Constraints**: 0 changed bytes in the 138 shaders in both formats; no service, plug-in or closure interface step; no allowlist line; no
process-wide parser state added (FR-027); no threshold widened, no test disabled.

**Scale/Scope**: about 25 production files: compiler 12, engine 10, formats and shade 3. About 45 probe and malformed shaders, 10 test programs.

**Must be on master first**: the fix of GitHub #403 (an argument in the result slot is not seen as read), which pull request #424 carried (merged on master, 2026-12-21; #403 is closed), is in the master the branch merges before implement starts. PR #404
(#157) is merged (#157 is closed; it changed two `.slo` hashes): the byte baseline is recorded after the branch merges the master it starts from.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

**Principle VII — Documentation and Site Management** (every plan):

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site. Pixar's
      texts are cited by title. The document check reads `DEVNOTES_DETAILS/`.

**Principle VIII — Domain Separation and Modular Boundaries** (every plan):

- [x] Domains touched: **Shading** only (`src/libshader/compiler`, `shading`, `runtime`, `metadata`, `shade`), and **Infra** (`src/common`:
      two format headers, one constant header). No renderer core, hider or Scene Interface file.
- [x] No new cross-domain dependency. The compiler includes the format headers from `common/` as today (`Compiler_IncludeBoundary`).
- [x] No cross-domain interface changes; `kRendererServicesVersion` stays 2.10.0. Messages use the context's existing path.
- [x] No hider-specific case: the storage lives in the shading context every hider owns.
- [x] No plug-in interface changes. The formats and the compiler API take MINOR steps with their history rows
      ([contracts/formats-and-api.md](contracts/formats-and-api.md)).
- [x] No registered violation is touched; the allowlist and the metrics baseline do not move.

**Principle III (TDD)**: every phase writes its tests first and shows them red. Exception: the rework phases that must change nothing observable
(phase 2) are guarded by the byte tests and by white-box tests of the new types, which are red because the code does not exist.

**Pixar's "Structs in RSL"** (June 2009, RenderMan 20 revision): followed for structs as decisions S1 to S13 settle it; the places where 044
differs or decides what the note leaves open are in the spec's 2026-12-21 session.

**RISpec 3.2**: unchanged at the RSL 1 level. At the RSL 2.0 level section 11.6's prohibition of whole-array assignment is lifted (Q4) and its
run-time bounds check is implemented for the first time. The extension is stated in the guide.

**Post-design re-check**: passes. The design adds no edge, no service member and no process-wide state.

## Front-end Review (FR-030, FR-031)

"Blocks 045" asks whether the choice stands in the way of methods and class shaders.

| Area | Layer-1 need | Decision | Why | Blocks 045 |
|---|---|---|---|---|
| Types and the `SLC_*` mask | A struct type has a name and members; a mask has neither | **Rework**: a type object beside the mask (R2) | No change to the 437 lines that test the mask | No: a class type is another such object |
| Declarations: locals | Struct types (no storage word: S2), struct definitions in a function body (S7), defaults, constructor lists for struct arrays (S5), `T a[]`, `T a[n]`, lists for resizable arrays | **Rework** the local rules (`rslo.y:874-955`) and the statement rules that may hold a definition | The length must be a literal today; the initialiser refuses arrays | No: member variables reuse them |
| Declarations: formals | Struct formals; `name[]` before a comma (D-a) | **Rework** (`:536-600`) | The existing form is broken (multiplicity -1) | No |
| Declarations: shader parameters | None; a struct must be refused | Leave; one refusal added | Q5 | No. Struct parameters later need a descriptor (R4) |
| Member access and the lexer | `s->x` (S1); struct names that are also variable names (S8) | **Rework**: an `->` token and a postfix rule, the `struct` keyword, and struct names returned as type names where no variable of that name hides them, RSL 2.0 level only (R5) | `.` keeps its one meaning; `->` is new | No: `s->f()` is `->` and a name followed by `(`, the form 045's member functions need |
| Assignment targets | Members, elements of members, whole structs and arrays | **Rework** (`:1353-1650`): targets become one expression kind at the RSL 2.0 level; the RSL 1 rules stay | Two fixed target forms are repeated for each update operator | No |
| Expression typing | A struct enters `=`, `==` and `!=` only (S6); constructor calls (S4); whole arrays must be seen as such | Small rework: checks at the places that use a whole variable (operators, assignment, call arguments), the per-leaf comparison (R20) and the constructor (R21); the type an array expression has today is not changed, so overloads such as `spline` resolve as before | Today an array silently reads as element 0 | No |
| Functions and inlining | Per-leaf binding, copy-back for element actuals, struct returns, array kind through a formal | **Rework** the binding in `CFuncallExpression::getCode` and `getFunction`'s matching for struct and array arguments | Existing losses D-d, D-e | No: a method is a function with a struct formal `this` |
| Statements and control flow | Know whether a region is varying | Small rework: a depth counter in the four statements | FR-013; precedent `illuminanceDepth` | No |
| Light constructs, `gather` | The same counter | Counter only | As above | No |
| Arithmetic | None | Leave | Members are basic values | No |
| Texture calls and other builtins | Members as arguments work as variables; whole arrays and whole structs must be checked; a struct in a DSO prototype is refused (S10) | Leave; one check at the call | | No |
| Preprocessor | None (`#line` mapping exists) | Leave | `include-struct.sl` is only a matter of acceptance | No |
| IR and its builder | Array operands and new opcodes | Leave the IR; additions only | The text IR carries any opcode | No |
| Passes | Operands written in place (FR-018) | Additions to the shared list and to DCE's reads (R18) | | No |
| `.rslo` emitter | Stamp, minor version, header variables | Additions | | No |
| JIT emitter | New opcodes, header slots, stamp | Additions | | No |
| Builtin tables | The new opcodes | Regenerate | The six builtins are front-end constructs (R13) | No |
| Detection | Continue past layer 1; two forms it misses; per-construct spec | **Rework** (R15) | It stops at the first construct | No: 045 moves two rows |
| Compile lock | None | Leave | Q1 | No |

**Outcome**: of 20 areas, 7 are reworked, 2 get a small rework and 11 are left or only added to. The grammar keeps its structure, its one
conflict and all of its RSL 1 rules. They are done one area at a time, with the bytes of the 138 shaders compared after each (SC-009): types in phase 2, detection in
phase 3, assignment targets and expression checks in phases 4 and 6, the lexer (`->`), struct definitions, defaults, constructors and struct
locals in phase 6, formals and inlining in phase 7,
resizable locals in phase 9.

**A cost for 045 to note**: a class shader keeps member variables between method calls. A resizable *member of a class* therefore outlives one
execution and cannot use the scratch arena; the array functions take the arena from one place so that 045 can give them another.

## Project Structure

### Documentation (this feature)

```text
specs/044-rsl2-structs-arrays/
├── spec.md
├── plan.md              # this file
├── research.md          # findings F1-F5, decisions R1-R22
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── language.md          # level, grammar, struct and array semantics, builtins
│   ├── runtime-ops.md       # opcodes, storage, limits
│   ├── diagnostics.md       # refusals, compile errors, run-time errors
│   └── formats-and-api.md   # .rslo, .slo, stamp, compiler API
├── tools/               # (implement) oracle.py copied from spec 042, gen_scenes.py
├── validation.md        # (implement)
└── tasks.md             # /speckit-tasks
```

### Source Code (repository root)

```text
src/common/
├── rsloFormat.h, sloFormat.h     # minor steps and history
└── rslArrayLimits.h              # new: the maximum length
src/libshader/compiler/
├── rslo.l, rslo.y                # level-dependent tokens; struct, formal, local, target rules
├── rslo.h, rslo.cpp              # CStructType, aggregates, level, layer-1 use, varying depth
├── structs.h, structs.cpp        # new: struct types, leaves, struct-valued expressions, copies
├── arrays.h, arrays.cpp          # new: resizable arrays, the six builtins, whole-array copies, checked accesses
├── expression.{h,cpp}            # entry checks, call binding, regions
├── passes/{irOutputs,passDCE}.cpp
├── rsloEmitter.cpp, llvmEmitter.cpp, builtinTables.cpp (generated)
├── api/{detect,compile,session,metadata}.cpp
└── public/{RSLCompile.h,RSLCompile.hpp,metadata-mirror.txt}
src/libshader/shading/
├── arrayOps.{h,cpp}              # new: op_ra_*, op_chk_*, the header
├── shader.{h,cpp}                # TArgument widened, error bits, language version
├── scriptOpcodes.h, rslo.{l,y}, sloLoader.cpp, llvmJitMetadata.cpp, sloMetadata.h
src/libshader/runtime/rslo.{l,y}  # the inspection parser
src/libshader/shade/api/load.cpp
tests/rsl2/                       # new suite: shaders, malformed corpus, programs, scenes, document check
```

**Structure Decision**: the new front-end code goes into two files of its own, so `expression.cpp` (3,240 lines) gains only calls. The engine's
array functions are one file that the interpreter and the JIT share.

## Phases

Each phase is one commit that builds, passes its own labels and the 138-byte tests, and is validated by CI on both platforms.

| # | Phase | Content | Compiles after it |
|---|---|---|---|
| 1 | Baseline and measurements | Merge master (#403, #404). Byte baseline, oracle copy, R16's eight measurements, D-a and D-b fixed with red tests, `TArgument` widened (R6) | as today |
| 2 | Front-end foundations | Level and layer-1 flag, struct types, aggregate symbols, region counter; white-box tests through `libRSLCompile_internal` | as today |
| 3 | Formats, stamp, detection, API 1.1.0 | Minor steps, `#!format`, the metadata node, both `.rslo` parsers, `libRSLShade`'s check, detection that continues, the new refusal texts; the new API field exists and reads 0. Loaders tested with hand-written 2.1 and 2.3 objects | as today; new wording |
| 4 | Fixed arrays at the RSL 2.0 level, `.rslo` | `arrayOps` with the stateless opcodes (`chk*`, `acopy`, the comparison `acmp`), run-time errors, whole-array assignment and comparison, `arraylength` and `capacity` of a fixed array; the JIT refuses these opcodes with a record | `-std=rsl2` on RSL 1 source |
| 5 | The same, `.slo` | JIT dispatch (`acmp` included), parity | the same, both formats |
| 6 | Structs, both formats | Definition anywhere a function may be, scoping, identical repeats and conflicts, the recursion check (S7, S12); members uniform unless `varying` and the storage-word error (S2); constant defaults and default initialisation (S3); the constructor call (S4); member access with `->` at any depth (S1); assignment; struct `==` and `!=` through the existing leaf comparisons and `and` (S6, R20); fixed-array members; `extern`; `struct.sl` and `rsl2_header.h` (of `include-struct.sl`) rewritten with member defaults, approved by the maintainer on 2026-12-21 (FR-025), and flipped | structs |
| 7 | Structs in functions, both formats | Formals, `output`, returns (starting at the defaults), constructor calls as arguments and returns, copy-back for members and elements, the void and message builtins of FR-018, the DSO-prototype refusal (S10) | and in functions |
| 8 | Arrays of structs, both formats | Element and member access at any depth (`a[i]->m[j]`), the combined index, defaults of every element, the constructor list with its one-element fill (S5), element copies and `==` on elements, as actuals | and arrays of structs |
| 9 | Resizable arrays, `.rslo` | Header, the `ra*` opcodes (the copies and the comparison `racmp` among them), the three declarations, six builtins, limit, formals, for basic element types: a resizable array of structs, and `S a[n]` with a computed `n`, are refused by name (interim wording of `contracts/diagnostics.md` section 4) until phase 11, which adds `raresizedef`; `resizable.sl` flips for `.rslo`; the JIT refuses with a record | and resizable, `.rslo` |
| 10 | Resizable arrays, `.slo` | JIT dispatch, parity, for basic element types; the capability bits stay unset | resizable arrays in both formats |
| 11 | Combinations | Resizable arrays of structs with member arrays, `raresizedef` in both formats (the elements `resize` adds and those of `S a[n]` start at the defaults), `==` and `!=` on two whole arrays of structs, aliasing, inlined functions in loops, the pass tests, the malformed corpus; the last interim refusal goes (a scan proves none is left, `Rsl2_NoInterimRefusals`); the capability bits (`rsl2Layers` bit 0 and RSL2 in `compilableLanguages`) are set, because every layer-1 construct now runs in both formats (settled 2026-12-21: they were set in phase 10 before) | all of layer 1 |
| 12 | Consumers | `libRSLShade`, `orender` scenes on three hiders, light, volume, imager and pattern-node shaders with arrays, `sloinfo`, sweep entries, network render | the same |
| 13 | Documents and validation | `COMPILER_LIBRARY.md` (with line 89), gotcha 51, a new gotcha, `NEWS.md`, the guide `DEVNOTES_DETAILS/RSL2_LAYER1.md` (with a pointer to it from `RSL2_STRUCTS.md`), the document check; the benchmark; then converge with the sweep, oracle and nightly tests on both platforms | the same |

The stateless opcodes come before structs so that an array access in a struct shader is checked from the first struct phase on, and no probe
changes its object later. Phases 4 and 9 keep the opcode coverage test green as R17 describes. Until the phase that builds it, a construct not yet built is
refused by name with the interim wording "not supported by this library version yet: <construct> (planned for spec 044)" (`contracts/diagnostics.md` section 4); phase 11 removes the last refusal and a test proves that none is left. A phase that reworks several areas runs the byte tests locally after each area and records each
result; CI runs them on the commit.

## Test Plan

Probes are constant shaders on a plane read by `probe_check` with hand-computed values; each runs as `.rslo` and `.slo` on reyes, zbuffer and
raytrace (`Rsl2_<probe>_<hider>_<format>`), and as a `Parity_rsl2-*` pair.

| Requirement | Test | Expected value or result |
|---|---|---|
| FR-001, FR-006 | `Rsl2_struct_members`: one member of each basic type, unqualified (uniform) and `varying` | 0.25 + 0.5 read back per channel; a varying `if` on `u` changes the varying member for `u > 0.5` only; the uniform members keep their values |
| FR-006 | `Rsl2_Malformed_struct_storage`: `uniform S s;`, `varying S s;`, a `varying S` formal, a `uniform S f()` return type; a varying value into an unqualified member | one record each |
| FR-032 | `Rsl2_struct_defaults`: read every member of an unwritten local, a nested member, a member array, a struct declared in a loop body after the previous iteration wrote it, a returned struct the function never wrote | each reads its default (0.25, 0.5, `{1, 2, 3}`, ...), in every iteration |
| FR-032 | `Rsl2_Malformed_default_*`: no default, a variable as default, a function call as default, a default on a nested struct member, an array default of the wrong length | one record each |
| FR-033 | `Rsl2_struct_constructor`: pairs in two orders, none, a nested struct value, a varying value into a varying member, as argument and as return | the named members take the values, the rest the defaults; both orders give the same value |
| FR-033 | `Rsl2_Malformed_ctor_*`: unknown name, a name twice, a name in a variable, an odd number of arguments, a varying value into a uniform member | one record each |
| FR-032 (S5) | `Rsl2_struct_array_init`: `S a[3]` from defaults, from three constructor calls, from one call; `S a[] = {S("x", 2)}` | every element as expected; one call fills all three; the last has length 1 and `a[0]->x` is 2 |
| FR-032 (resizable) | `Rsl2_struct_resize_defaults`: a resizable `S a[]` with a member array and a varying member, `resize(a, 3)` after one `push`, then `resize(a, 1)` and `resize(a, 4)`; `S b[n]` with a computed `n` of 2; a resizable `float f[]` grown by `resize` beside it | the pushed element keeps its values; every element `resize` adds, and every element of `b`, holds the defaults at every point, again after the shrink and regrowth; `f`'s new elements are 0; both formats agree |
| FR-034 (arrays) | `Rsl2_struct_array_compare`: two fixed `S a[3]`, a fixed and a resizable, equal, one member of one element different, a varying member different for `u > 0.5` only, different lengths | 1 and 0 per point as expected; different lengths are not equal; `==` and `!=` agree in both formats |
| FR-035 (builtins) | `Rsl2_Malformed_scope_builtin`: `struct noise {...}`, `struct push {...}` | one record each |
| FR-034 | `Rsl2_struct_compare`: equal, one member different, a member array different, a varying member different for `u > 0.5` only, all-uniform members | 1 and 0 per point; with uniform members the result is uniform (checked through a uniform destination); `!=` is the negation |
| FR-034 | `Rsl2_Malformed_compare_*`: two struct types, `s + t`, `c ? s : t` | one record each |
| FR-035 | `Rsl2_struct_scope`: a struct in a function body, an identical repeat, an inner definition that hides an outer one, a variable named like the struct | compiles; the inner one is used inside |
| FR-035 | `Rsl2_Malformed_scope_*`: a different repeat in one scope, a function named like a struct (both orders), the struct used outside its function | one record each, the first naming both places |
| FR-036 | `Rsl2_Malformed_recursive`: `struct A { A a; }` and `struct A { A a[2]; }` (the only forms S12 covers; define-before-use stays, maintainer 2026-12-21) | one record naming the chain, not the "not a type" record |
| FR-037 | `Rsl2_Malformed_dso_struct`: a fixture shadeop whose prototype names a struct type, and a whole struct passed to a DSO operand | one record each; a basic member passed to the same operand compiles |
| FR-001 (include) | `Compiler_Detection`, `Rsl2_IncludeStruct` | an error in the header is at the header's line |
| FR-002 | `Rsl2_struct_assign`, `Rsl2_struct_nested` (`a->b->c` read, written and passed as `output`) | copy keeps 0.25 after the source becomes 0.75 |
| FR-002, R5 | `Rsl2_Arrow` | with `n = (1,2,3)`, `v = (4,5,6)`: `a . b`, `s->n . s->v`, `s->n . b` all 32; `-s->x` is `-(s->x)`; `s->x * 2 + 1` binds `->` first; a variable named like a member does not change `s->x` |
| FR-003 | `Rsl2_struct_return`, `f()->x` | 0.375 |
| FR-004 | `Rsl2_struct_arrays`: `a[i]->b[j]` with `S a[3]`, `b[4]`, value `10i + j` | sum over all = 138; `a[0]->b[5]` reads 0 and reports, it does not read `a[1]->b[1]` |
| FR-004, R6 | `Rsl2_wide_leaf`: 32 structs with a matrix member | element 31 reads back |
| FR-005, FR-021, FR-023 | `Rsl2_Malformed_*` (one source per row of the diagnostics contract) | one record, text, file and line; no exit (`Compiler_NoExitCorpus`) |
| FR-007, FR-008 | `Rsl2_array_declare`, `_push_pop`, `_resize`, `_reserve` | lengths 0, 2, 3; `pop` gives the last pushed; `reserve(100)` and 100 pushes give length 100 and the sum 4950; `reserve(a, 0)` on a non-empty array leaves its length and capacity |
| FR-007, FR-015 | `Rsl2_array_declare_computed`: `T a[n]` with `n` computed as 0.5, -1 and 4,097; `Rsl2_Malformed_length_constant`: `T a[0]`, `T a[-1]` | empty array each time, one "Bad length" and one "Limit" record per shader, no record for 0.5; the constant forms are compile errors |
| FR-009, FR-011 | `Rsl2_array_formal`, `Rsl2_Malformed_resize_fixed` | the caller's length is 3 after `fill`; a fixed actual is an error naming the array and the call |
| FR-011 (aliasing) | `Rsl2_array_alias`: one array passed to two formals of one call, one of which pushes to it | the other formal reads the new length and the pushed value, both formats |
| FR-010 | `Rsl2_array_copy` (four fixed and resizable combinations) | every element equal; lengths follow; a run-time mismatch leaves the destination |
| FR-010 | `Rsl2_array_compare`: `==` and `!=` on fixed and resizable arrays, equal, one element different, different lengths, a varying element that differs at some points only | 1 and 0 as expected, per point; different lengths are not equal; `racmp` gives the same values in both formats |
| FR-010 (RSL 1) | `Rsl2_Rsl1Compare`: an RSL 1 source with `a == b` on arrays, compiled with `auto` and with `-std=rsl2` | `auto`: today's bytes and the warning, once per site; `-std=rsl2`: stamped, whole-array result |
| FR-012 | `Rsl2_RuntimeErrors`: index -1, -0.5, `length`, NaN, empty `pop`, under a false uniform `if` | reads 0, one record per kind at `-t:1` and `-t:4`, none under the false `if`; one run with the address sanitizer, in phase 9, on the interpreter only, in a separate build directory (maintainer, 2026-12-21) |
| FR-013 | `Rsl2_Malformed_varying_*` (if, for, while, break, illuminance, gather, through a function) and the uniform twins | error at the call; the twins compile |
| FR-014 | `nm-user-functions.sl`, `Compiler_Detection` | user function runs, RSL 1, unchanged bytes |
| FR-015 | `Rsl2_Limit` | length 4,096 works, 4,097 leaves it and reports once |
| FR-016 | the matrix above | parity within the existing thresholds |
| FR-017 | `LibShader_OpcodeCoverage`, `LibShader_CompilerTableDrift` | green in every phase |
| FR-018 | `LibShader_Rsl2Passes`: a member and an element as first argument of `fresnel`, `debug`, `printf`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`, and as output of `surface`, `displacement`, `lightsource`, `textureinfo` | the value written is the value read, both formats |
| FR-019, FR-020 | `Rsl2_FormatVersions` (apart from the existing `LibShader_Format_*`, which keep covering the older and newer minors; `LibShader_Format_rslo_current_loads` is edited for the new minor, maintainer STOP), `Rsl2_Stamp` | layer-1 object 2.1.0 and 2.3.0 with "2.0"; `-std=rsl2` on the 138 (no whole-array assignment or comparison in any) gives equal bytes; an RSL 1 source with `a == b` on arrays is stamped; a 2.0 reader refuses |
| FR-020 | `test_api` (capabilities with the old and the new size) | `rsl2Layers` is 1 |
| FR-022 | `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Compiler_MetadataEqualsReader` | unchanged; two new shaders equal |
| FR-024 | `-L architecture` | no new line |
| FR-025 | `Compiler_Rsl2Refused`, the `-std=rsl2` scripts, the transcript | flips listed one by one in `validation.md` |
| FR-026 | count of 138 | unchanged |
| FR-027 | `Compiler_Concurrency`, `Compiler_OrderIndependence` with the struct sources added, and with a source that fails in the middle of a member access before a clean one | equal objects |
| R4 (`extern`) | `Rsl2_struct_extern`: a nested function reads and writes the caller's struct and array through `extern` | the caller sees 0.75; another struct type is an error |
| R19 (defaults) | `Rsl2_Malformed_default_*` (a struct, a resizable array, a whole-array copy in a function that a default calls), and a layer-1 shader whose default calls a function with a fixed array | one record each; the last loads and gives 0.5 in both formats |
| FR-028, SC-004 | `DeterminismSweep_rsl2-*`: 4 scenes, 3 hiders, 2 formats | identical at `-t:1`, `-t:2`, `-t:4` |
| FR-029 | `Rsl2_DocPaths` with mutants | `DEVNOTES_DETAILS/RSL2_LAYER1.md` agrees with the limit, the versions and the messages |
| FR-030, SC-001, SC-009 | `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability` after each area | 0 differences |
| SC-006 | `Shade_Rsl2`, `Rsl2_Sloinfo` | the engine's value and the hand-computed one |
| SC-008 | benchmark, five runs before and after | no difference above the spread of the "before" runs |
| R7 | `Rsl2_Memory`: 10,000 batches of a pushing shader; a loop that empties and refills | the arena does not grow after the first batch |

**Mutation evidence** (each must turn a named test red): return true from the varying-region check; drop the bounds check from `raload`; skip the
zeroing of new elements; use the index itself in place of `chkindex`; remove `rapop` from `irOperandOutputs()`; stamp every object; leave the
copy-back out; read the leaf of element `i + 1`; skip the default initialisation of a struct local; compare only the first leaf in struct
`==`; skip the default fill of `raresizedef`; give struct `==` a uniform result when a member is varying; let a constructor ignore its second pair; accept a different repeated
definition.

## Risks

| Risk | Answer |
|---|---|
| A front-end change moves an RSL 1 byte | Level gate (R1), the byte tests after each area, the near-miss fixtures |
| A struct name that also names a variable (S8) confuses the lexer | The name is a type only where no variable of that name is in scope (R5); tests for a variable named like a struct, before and after its declaration, and in an inner scope |
| `threadMemory` restored inside an execution in a case not read | Debug assertion over five label groups in phase 1, before any code depends on it |
| Memory: many large arrays at many threads | The limit, the measurement, the figures in the guide |
| Struct syntax differs from Pixar's | Settled: Pixar's "Structs in RSL" was read and S1 to S13 follow it (F5); the note has no grammar, so section 2 of the language contract is openRender's |
| Default initialisation costs moves in every struct shader | One move per leaf at the declaration; DCE removes the moves of a member that is written before it is read. Timed with the inlining case in phase 7 |
| Code size of large structs in functions inlined often | Timed in phase 7; a warning above a leaf count if it shows |
| The branch has not merged the master that holds #403's change (pull request #424, merged) when implement starts | Phase 1 waits for it |
| `push` refused inside `illuminance` and `gather` makes sample-collecting shaders impossible | M3 eases one case; the general case belongs to 045 and 047, to be recorded there |

## Questions for the Maintainer

Answered 2026-12-20: every recommendation accepted.

| # | Question | Options | Recommendation |
|---|---|---|---|
| M1 | In RSL 1 source `b = a` on arrays compiles today and copies element 0. What should it do? | A: keep the bytes and add a warning. B: make it an error, as RISpec 3.2 says. C: leave it silent and file an issue | **A**. B can break a shader in the field; C hides a wrong picture |
| M2 | RSL arrays have no bounds check today, so FR-012 has nothing to copy. Where do we add one? | A: every array of an object that uses a layer-1 construct; file an issue for RSL 1. B: resizable arrays only. C: RSL 1 objects too | **A**. B lets a fixed array of structs be read outside; C breaks SC-001 and SC-008 |
| M3 | May an array declared inside a varying region change length there? | A: no, the words of FR-013. B: yes: a change is refused only when a varying condition lies between the declaration and the call | **B**. It is safe, and without it a function that uses a resizable array cannot be called from an `illuminance` loop. |
| M4 | The maximum length | 1,024; 4,096; 16,384 | **4,096** (14 MB for a float array per thread, 227 MB for a matrix array), confirmed or corrected by phase 1's measurement |
| M5 | `spline` with a resizable array of knots. Pixar says every builtin that takes a fixed array takes it; the spec lists neither yes nor no | A: refuse by name and file a follow-up with Q7's. B: support in 044 | **A** |
| M6 | Existing defects found (research F2). The `name[]` formal, the initialiser crash and the 255-float limit are fixed here because layer 1 needs them. The lost `output` write to an element, the uniform array given to a varying formal, and the missing bounds check remain in RSL 1 | A: file three issues for the bug queue. B: fix them in 044 for RSL 1 too | **A**. B changes RSL 1 results and possibly bytes |

M3 adds a twin to the tests of FR-013: the same call on an array declared inside the region compiles and both backends agree. A second twin (maintainer, 2026-12-21): a resizable array declared inside a called function counts as declared at the place of the call, so a function that declares and grows its own array compiles when called from an `illuminance` loop, and growing it inside a varying `if` of the same function is refused.

## Complexity Tracking

No constitution violation to justify.
