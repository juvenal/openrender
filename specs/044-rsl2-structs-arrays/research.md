# Research: RSL 2.0 Layer 1, Structs and Resizable Arrays

**Date**: 2026-12-20, struct decisions updated 2026-12-21 | **Plan**: [plan.md](plan.md) | **Spec**: [spec.md](spec.md)

Method: static reading of the worktree (branch head `238b8b16`, merge base `f35d5193`). No build, test or render was run. A fact that only a
build or a run can settle is marked **[run]** and is a task of phase 1 (listed in R16). Paths are relative to the repository root; `compiler/`,
`shading/` and `runtime/` are below `src/libshader/`. Line numbers are those of `238b8b16`.

## Findings

### F1. What the source says against the spec

The spec's text is left as it is; these points are for the maintainer. (The row labels S1 to S4 of this table are not the maintainer's
struct decisions S1 to S13 of 2026-12-21, which this document calls "decision S1" and so on.)

| # | The spec says | The source says |
|---|---|---|
| S1 | Arrays are known as "`name[]` only for shader parameters and function formals" (Measured starting point); "shader parameters of unspecified length keep their RSL 1 behaviour" (FR-011); an edge case asks for `arraylength` of such a parameter | A shader parameter accepts `name[constant]` only (`rslo.y:765-790`); `name[]` is a syntax error there. Only a function formal accepts `name[]` (`rslo.y:551-564`, `:587-597`). There is no unspecified-length shader parameter to keep |
| S2 | Whole-array assignment has no path in the grammar, and RSL 1's prohibition (RISpec 3.2 section 11.6) stays | `b = a;` on two arrays **compiles today, silently, and copies element 0**: the assignment rule takes any identifier (`rslo.y:1353-1373`) and `CTerminalExpression` drops `SLC_ARRAY` from its type (`expression.cpp:760`). `a == b` and `a + b` also use element 0. Only the declaration form `float b[3] = a;` is refused (`expression.cpp:3107`) |
| S3 | FR-012, SC-003, Story 2 scenario 4: "the run-time error RSL arrays already give for an out-of-range index" | **There is no such error.** The interpreter indexes directly (`shading/scriptOpcodes.h:743-806`), the JIT calls `op_ffroma` and siblings which have no length argument (`shading/rslOps.cpp:2661-2740`). An index out of range reads or writes other memory. RISpec 3.2 section 11.6 requires the check ("perform over/underrun checking at run-time") |
| S4 | FR-009: `resize` on a fixed-length array is an error "at run time where it arrives through a formal" | Functions are always inlined, and a formal is mapped to its actual at code generation (`CFuncallExpression::getCode`, `expression.cpp:1116-1235`), so the kind of array is always known at compile time. The run-time case cannot happen |

### F2. Defects in existing code that layer 1 meets

| # | Defect | Reach in layer 1 |
|---|---|---|
| D-a (#421) | `void f(float a[], b)`: a formal `name[]` followed by a comma gets multiplicity -1 and the compile fails with "Array size ... is invalid" (`rslo.y:564`, `rslo.cpp:81-95`) | `void f(float a[], b)` is the ordinary form of FR-011. Fixed here |
| D-b (#422) | A varying array initialiser with a binary expression among varying items, `varying float f[2] = {u, u + v};`, crashes `oshader` (recorded in the header of `tests/shaders/probes/array_ops_probe.sl:49`) **[run]** | `T a[] = {...}` and FR-023, SC-003. Reproduced first and fixed here |
| D-c (#423) | An array of more than 255 floats per point is broken in the interpreter: `TArgument.numItems` is an `unsigned char` (`shading/shader.h:66`), the loader asserts `< 256` (`shading/rslo.y:540`, `:563`) and then truncates (`:543`) in a Release build | Flattened arrays of structs pass 255 easily (`matrix` member, 16 elements). See R6 |
| D-d | An `output` formal bound to `a[i]` loses the write: the actual is copied to a temporary and never copied back (`expression.cpp:1194-1203`) | Struct members and elements as `output` actuals (FR-002, FR-004, FR-018). Fixed for RSL 2.0 sources only, so RSL 1 bytes do not move |
| D-e | A uniform array passed to a varying array formal goes through a scalar temporary: element 0 only (same lines) | FR-011. Fixed for RSL 2.0 sources only |
| D-f | Local names over 63 characters overflow `char name[64]` in the `.rslo` loader (`strcpy`; `common/variable.h:34`) | Generated names of split members. Avoided by short generated names (R4) |

None of the 59 shipped and 79 probe shaders assigns a whole array, and none uses `struct` or a name of the six builtins as a word outside a
comment (text scan of the sources, this stage; confirmed by the compiler in phase 1 **[run]**).

### F3. How an array access works now

- A local is one slot: `locals[i]`, sized by `varyingSizes[i]` (negative for uniform) at load time and allocated and **zeroed** in one block by
  `CProgrammableShaderInstance::prepare()` (`shading/shader.cpp:650`), 8-byte aligned per slot. The per-point stride of an array is its length
  times its components: known at load (`TArgument.numItems`) and at emit (`VarDesc.stride`).
- So neither backend has a place for a run-time length. A resizable array cannot reuse `ffroma`/`ftoa`: it needs a header, data of its own and
  opcodes that read the header.
- Interpreter and JIT both skip a block when no point is active (`IF2EXPR_POST` jump; `branchOverIfNoneActive`, GitHub #71), and a uniform
  instruction runs once when at least one point is active (`collapseArgs`, GitHub #8).

### F4. Memory that lives for one shader execution

`threadMemory` is the per-context arena the opcodes already allocate from. Every entry that runs a shader brackets it: `shade()`
(`shading.cpp:1666-1788`), the volume step (`:787`), the bound light (`:2498`), the emission runs (`:2860`), the light service's classic run
(`memSave` at `:2441`, restored by `ClassicLightRun::release()` at `:2421`), `SamplePointScope` (`:2714`, `:2720`), the deferred atmosphere
(`:2754`), the imager (`src/ri/render/imager.cpp:93`) and the photon pass (`photon.cpp:186`). The bundles bracket it inside one opcode
(`bundles.cpp`) and a nested `shade()` gives back what it took. No entry restores it between two instructions of the same execution **[run:
asserted in a debug build]**.

Two facts decide against the other arena, `shaderStateMemory`: the imager does not bracket it, and the shading library reads outputs out of it
after `shade()` on the condition that nothing allocates there (`shade/api/evaluate.cpp:149`).

`ralloc` takes an `int` size (`common/memory.h:58`): one block is at most 2 GB.

### F5. Pixar's text

- **Structs.** Pixar's application note "Structs in RSL" (June 2009, RenderMan 20 revision) was read in full on 2026-12-21, from a copy of
  the RenderMan 20 documentation set; openRender's summary of it and the related notes is `DEVNOTES_DETAILS/RSL2_STRUCTS.md`. (An earlier
  attempt on Pixar's own site got HTTP 403, which is why the 2026-12-20 struct rules were marked unverified; that caveat is closed.) In
  summary, the note says:
  - a definition lists members with a constant default each (a constant expression may be used); a nested struct member takes its own
    definition's default and cannot be given another where it is declared; the closing semicolon is optional; a definition may appear wherever a
    function may, a class or function body included, with the usual scoping; an identical repeat is ignored;
  - members are uniform by default; a struct has no detail, so a varying or uniform struct variable is illegal;
  - every struct variable is initialised; a constructor call takes name and value pairs in any order, with names as string constants checked
    at compile time; a struct array starts at the defaults or from a list of constructor calls, one element filling the array; the type name
    cannot name a function but can name a variable;
  - members are selected with `->`, which binds tighter than any infix operator, because `.` is the dot product; a member can be assigned and
    passed as an output argument;
  - structs are passed by reference; assignment copies; `==` compares;
  - struct values shared between shaders are checked by layout at run time; plug-ins see structs through `RslStruct`;
  - limitations: no struct shader parameter, no override of a nested struct's default, no struct as an optional method output;
  - PRMan 15 adds member functions, `this`, inheritance and `::`.
  It has no grammar and does not say: whether a struct may contain itself, what `==` gives for varying members, or rules for resizable struct
  arrays. The maintainer's decisions S1 to S13 (spec, session 2026-12-21) follow the note and settle these.
- **Arrays.** The RISpec 3.3 draft (section 11, Arrays, and section 15) and the note "What's New in RSL" were read in full. They settle: the
  three declaration forms; `resize`, `reserve`, `push`, `pop`, `arraylength`, `capacity` and their signatures; new elements uninitialised; the
  capacity reclaimed only at length 0; a formal of unspecified length takes either kind of array; a fixed-length actual is an error for a
  function that resizes; an index is rounded **down** and checked at run time. They allow whole-array comparison, which the maintainer
  first refused for layer 1 (Q4) and then allowed in RSL 2.0 code (2026-12-20).
- **Still unverified against Pixar**: what Pixar does with `push` under varying control flow.

## Decisions

### R1. Language level and the RSL 1 guarantee

**Decision.** Two facts, set before and during the parse and used everywhere:

- *level*: RSL 1 or RSL 2.0, from detection (`auto`) or from `-std`. It selects the tokens and the rules that only RSL 2.0 has. At the RSL 1
  level the lexer returns exactly today's tokens and no new action runs.
- *layer-1 use*: set when the parser accepts a layer-1 construct (a struct definition, a resizable declaration, a whole-array assignment, one
  of the six builtins). It selects the stamp, the format minor step and the checked array accesses. `-std=rsl2` on an RSL 1 source leaves it
  clear, so that object equals the `-std=auto` object byte for byte. (A source with a whole-array assignment is the exception: at the RSL 2.0
level that statement is a layer-1 use.)

The level, the flag and the struct scopes of R5 and R22 are fields of `CScriptContext`, which is made anew for each compile, so a compile that fails in
the middle of a member access leaves nothing for the next one (FR-027).

Code is generated after the parse, so the flag is complete when the first instruction is written.

**Alternatives.** One flag: `-std=rsl2` would then change RSL 1 objects, which Q6 rules out. Two parsers: a rewrite the maintainer declined.

### R2. Types: a struct type beside the mask

**Decision.** Keep the `SLC_*` mask for every basic type. Add `CStructType` (name, ordered members, source position) in a registry of
`CScriptContext`, one marker bit `SLC_STRUCT` (bit 5, free today), and a `const CStructType *structType` on `CVariable` and `CExpression`,
null for every basic type.

**Rationale.** 337 lines of `expression.cpp` and 100 of `rslo.y` test the mask; none of them needs to change, because after R4 no struct
reaches an operator. A struct type is a name with members and cannot be a bit.

**Alternatives.** A type class replacing the mask: touches every typing rule with no layer-1 need (FR-030 forbids it). Encoding a struct index
in the high bits of the mask: limited, and every `type == ...` comparison becomes a trap.

### R3. Definition and declaration grammar

**Decision.** `struct name { member declarations with defaults }` wherever a function definition may stand, at file scope or in a function
body (decision S7); the closing `;` is optional, as Pixar's note says. A struct name is then a type name, and a constructor, for locals,
formals, return types and members of later structs, in its scope (R22). Grammar in [contracts/language.md](contracts/language.md). The lexer
returns `SL_STRUCT`, `SL_STRUCT_TYPE` and `SL_ARROW` at the RSL 2.0 level only.

### R4. Struct lowering: one variable per leaf member

**Decision.** The front end splits a struct variable into one `CVariable` per leaf member. Nothing after the front end knows that structs
exist: no struct opcode, no struct in the IR, in the objects, in the loaders or in the engine.

| Case | Lowering |
|---|---|
| `s->a`, `s->t->a` | The leaf's variable, as any local |
| `S s;` | One move of each leaf's default into the leaf, at the declaration, each time it is executed (R21) |
| `S("a", x, ...)` | A temporary of type `S`: the defaults, then one move per named member (R21) |
| `s == t`, `s != t` | One existing comparison per leaf, joined with `and`; `not` for `!=` (R20) |
| `s = t` | One move per leaf; a leaf that is an array copies whole |
| Array of structs `S a[N]`, member `a[i]->x` | One array of N per leaf; `a[i]->x` is an element of the leaf |
| Member array `x[M]` in `S a[N]` | One array of N*M; the combined index `i*M + j` from one opcode that gives -1 when `j` is out of `[0, M)`, so that a wrong `j` cannot reach a neighbour |
| `a[i] = s`, `s = a[i]` | One store or load per leaf; `i` is evaluated once into a temporary |
| Struct formal (input, `output`) | One formal per leaf, bound by reference as today. Storage is the member's, never the variable's (decision S2), so the leaves of actual and formal always agree |
| `output` actual that is an element, `f(a[i])`, `f(a[i]->x)` | Copy in, call, copy back, index evaluated once |
| `return s` | One return variable per leaf |
| `extern S s;` in a nested function | One `extern` per leaf, found by the leaf's source spelling (`s->a`) in the enclosing functions as today (`expression.cpp:1160-1180`); the struct types must match |
| `c ? s : t` | Refused in layer 1, like every operator on a struct but `=`, `==` and `!=` |
| Resizable `S a[]` | One resizable array per leaf; each length operation runs on all leaves, so they stay in step |

**Cost.** A struct of K leaves costs K variables and K moves per copy. Nothing is paid for an unused member: DCE works per leaf, which a block
layout would prevent. Compile time grows with the leaf count; a struct of 100 leaves in a function inlined 50 times is the case to time **[run]**.
Uniform lifting, ConstFold and the JIT's per-variable strides work unchanged, per member, and uniform and varying members mix freely: a block
layout would need a layout rule for that.

**What it blocks.** Spec 045's `this` is a struct passed by reference, which is the struct-formal row, so methods are not blocked. Two things
later need a struct as one object in memory: a plug-in ABI that passes structs (`RslStruct`) and struct shader parameters; both need a
descriptor that lists the leaf slots, which can be added without changing the lowering. A pointer to a struct chosen at run time (co-shaders,
046) is a shader reference, not a struct.

**Names.** A leaf is declared in the object under a short generated name (the variable's name cut to 40 characters, then `_` and a number),
made unique by the loop that exists (`rslo.cpp:1483-1504`). Diagnostics use the source spelling, `lights[2]->colour`.

**Alternatives.** A struct as one block with offsets: new opcodes and a mixed uniform/varying layout in both backends, no gain in layer 1.
Splitting in the IR: the IR is text with typed opcodes; the split would have to undo typing already done.

### R5. Member access with `->`

**Decision** (decision S1, after Pixar's note). A member is selected with `->`. `.` stays `SL_DOT`, the dot product, in its one rule
(`rslo.y:2092-2104`); no lexer state and no disambiguation is needed, and the RSL 1 grammar is untouched.

1. At the RSL 2.0 level the lexer returns `SL_ARROW` for `->`. No valid RSL 1 source contains `->` (`-` followed by `>` is a syntax error),
   and the 138 shaders contain none outside comments **[run: a scan in phase 1]**, so the token changes no RSL 1 parse.
2. The grammar gains a postfix rule beside indexing: `postfix '->' NAME`. It binds tighter than every infix operator and than unary minus,
   as indexing does. The action checks that the left side is a struct value and looks the member up in its type; an unknown member or a
   non-struct is an error there (the types are known when the action runs).
3. A member access is an expression kind that is also an assignment target and an `output` actual (FR-002): the "assignment targets" rework
   takes it in place of the two fixed forms.
4. The forms `a->b->c`, `a[i]->m`, `a[i]->m[j]` and `f()->m` are the rule applied again.

**Names (decision S8).** A struct name is returned as `SL_STRUCT_TYPE` only while no variable of the same name is in scope: a variable
declared with the name hides the type, and its constructor, until the variable's scope ends, as a variable hides an outer name today. A
function of the name is refused in either order (decision S4), so a name is never both a type and a function.

The new productions start with tokens of their own, so they add no conflict with the expression rules **[run: bison's conflict count stays
1]**.

**Alternatives.** `.` for members with a lexer that tells a member from a dot product by what stands before it (the 2026-12-20 design):
replaced by decision S1, which follows Pixar and needs no lexer state. A GLR parser or a hand-written one: not needed (Q1).

### R6. Widening `TArgument`

**Decision.** `numItems` and `varyingStep` become `int` in `TArgument` and the loader's asserts go. The structure is private to the engine:
no object format, no compiled byte and no public header changes. It repairs D-c for RSL 1 arrays as well.

**Alternative.** Refuse a leaf of more than 255 floats at compile time: a limit that no author could guess (16 structs with a matrix), and
RSL 1 arrays stay silently wrong.

**Effect on RSL 1.** No compiled byte moves, but a shader with such an array renders differently (correctly). Phase 1 scans the 138 shaders and
the test scenes' shaders for one, so that the byte oracle's result is known beforehand.

### R7. Resizable array storage

**Decision.** The variable's slot is a fixed-size **header** (data pointer, length, capacity, items per element), a uniform slot for both
storage classes of elements. `prepare()` zeroes it, so every execution starts with an empty array. The data is a block from `threadMemory`
(F4), so it is gone when the shader execution's bracket closes.

- *Layout.* Element first, then point: element `i` is a run of `lanes * components` values, with `lanes` the state's `numVertices` for varying
  elements and 1 for uniform ones. Growing is one `memcpy` of the used part; the address of an element does not depend on the length.
- *Growth.* New capacity = the larger of the length asked and twice the old capacity, at least 8, never above the limit. The blocks of one
  array add up to less than twice the last one plus the first. `reserve` allocates exactly what is asked. The number of allocations is the
  number of growths per batch, never per point.
- *Reclaiming.* `resize(a, 0)` sets length and capacity to 0 as Pixar's text says; the block stays with the header and serves the next growth,
  so a loop that empties and refills an array does not consume the arena.
- *Declaration point.* A function's local is one variable for all inlinings, and a declaration inside a loop runs more than once, so the
  declaration emits a reset (length 0, block kept).
- *New elements are zero* (strings are ""). Pixar calls them uninitialised; a fixed value keeps a wrong shader identical at every thread count
  (the lesson of GitHub #191). The guide says "unspecified; do not rely on it".
- *Threads.* Header and data belong to one shading context, one thread. No lock, no shared counter, nothing from `globalArena`, so the lock
  rule of gotcha 55 does not apply. A 2-vCPU host and an 8-thread host run the same code per thread.

**Alternatives.** The maximum length reserved in the slot: 4,096 elements for every array of every shader. The heap: needs a destructor on
every exit path. `shaderStateMemory`: F4. Point first, then element (the layout of fixed arrays): every growth would re-space every point.

### R8. Opcodes

**Decision.** New opcodes for resizable arrays, whole-array copies and checked accesses, listed in
[contracts/runtime-ops.md](contracts/runtime-ops.md). Each is a whole-batch instruction whose body is one C++ function (`op_ra_*`,
`op_chk_*`) called by the interpreter's case and by JIT code alike: the two backends agree because they run the same code. Fixed-length
arrays of objects without a layer-1 construct keep `ffroma`, `ftoa` and the rest, so SC-001 and SC-008 hold by construction.

**Alternative.** A length operand on the existing opcodes: changes the bytes of every shader that indexes an array.

### R9. Out-of-range access

**Decision** (M2, accepted). In an object that uses a layer-1 construct every array access is checked, fixed arrays included. The
rules are the same in both backends:

| Event | Result | Record |
|---|---|---|
| Read, index below 0 or at or past the length (NaN included) | 0, or "" | one per shader |
| Write, same | nothing is written for that point | one per shader |
| `pop` of an empty array | 0, or "", length stays 0 | one per shader |
| Length negative or NaN | array unchanged | one per shader |
| Length over the limit | array unchanged | one per shader |
| Whole-array copy into a fixed array of another length (source resizable) | destination unchanged | one per shader |

An index is rounded down (`floor`), as RISpec 3.2 section 11.6 says; the existing opcodes truncate toward zero, so -0.5 gives element 0 in an
RSL 1 object and an error here. A fractional length is rounded down too. Points that are not active are neither checked nor written.

"One per shader" uses an atomic bit per kind on the shader description, the form `CShader::deprecationWarned` has (`shading/shader.h:162-169`).
`scripterror` is not used: it disables the shader, and rendering must continue (FR-012).

**Alternatives.** Checks only in the resizable opcodes: a struct shader with a fixed array of structs would read outside it, against SC-003.
Checks in RSL 1 objects too: changes the bytes and the speed of every array shader (SC-001, SC-008); RSL 1's missing check is a defect to file.

### R10. When is a condition uniform

**Decision.** Decided by the front end from **declared** storage, during code generation in the pass that collects variables, following
inlined calls (the precedent is `illuminanceDepth`). Varying regions are: the branches of an `if` or `?:`, and the body, condition and
increment of a `for` or `while`, whose condition is not of `uniform` type; the body of a loop that contains a `break` or `continue` inside a
varying region; the bodies of `illuminance`, `illuminate`, `solar` and `gather`. `push`, `pop`, `resize`, `reserve`, and an assignment that
changes the length of a resizable array, are refused there.

It agrees with uniform lifting in the safe direction: lifting turns only varying variables into uniform ones, so a condition declared uniform
is uniform in both backends, and one that only lifting finds uniform is refused in both. Uniform lifting runs in the shared pass pipeline for both formats and only the `.slo` emitter reads the lifted types, so the front end's
check must not read its result and must not decide a diagnostic from it. The consequence an author sees: a loop counter must be declared `uniform`, because an unqualified local is varying
(RISpec 3.2 section 11.7). The message says so.

**M3 (accepted)**: an array *declared inside* the varying region may be resized there. It is safe (only the active points can see it)
and it lets a function that uses a resizable array be called from an `illuminance` loop. The maintainer accepted
it on 2026-12-20, and FR-013 says so; the cost is one comparison (the depth at the declaration against the depth at the call).

**Declaration depth of a function's local array (maintainer, 2026-12-21).** An array declared inside a called function counts as declared at the place of the call (maintainer, 2026-12-21): its declaration depth is the depth of varying regions at the call, plus the regions inside the function body that enclose the declaration; the regions the function body enters after the declaration count as usual. This is what inlining does anyway (the body is placed at the call), so the one counter `varyingDepth` serves: the depth is read when the array's declaration is generated.

### R11. Maximum length

**Decision** (M4, accepted). **4,096 elements**. No measurement was possible at this stage; the figure comes from the memory of one
array with 867 lanes (a 17 x 17 grid with its derivative points; **[run]** gives the real count):

| Limit | float | color | matrix |
|---|---|---|---|
| 1,024 | 3.6 MB | 10.7 MB | 57 MB |
| **4,096** | **14 MB** | **43 MB** | **227 MB** |
| 16,384 | 57 MB | 170 MB | 909 MB |
| 65,536 | 227 MB | 682 MB | 3.6 GB, past `ralloc`'s `int` |

Per thread and per array, and up to twice that after growth by doubling. Phase 1 measures lanes and peak memory on the probe scene at `-t:1` and
`-t:8`; the constant is in one header and the guide quotes it.

### R12. Whole-array assignment

**Decision.**

- RSL 2.0 level: `b = a` copies every element. Both fixed: the lengths are compared at compile time. Destination resizable: it takes the
  source's length. Destination fixed, source resizable: checked at run time (R9). Element types must be equal; a uniform source may go to a
  varying destination, not the reverse. The statement counts as a layer-1 use and stamps the object. `a == b` and `a != b` compare whole arrays
  (maintainer, 2026-12-20): arrays of different lengths compare not equal, equal lengths compare element by element. `a + b` and every
  other operator on a whole array are refused, naming the construct.
- RSL 1 level (`auto` with no RSL 2.0 construct in the source): today's code, byte for byte, copying element 0. M1 (accepted) adds
  a warning, "whole-array assignment copies only the first element in RSL 1; use -std=rsl2 or copy each element". `a == b` and `a != b` on
  whole arrays are treated the same way (maintainer, 2026-12-20): today's bytes, a warning, the fix in #405; under `-std=rsl2` they are a
  layer-1 use and stamp the object.

The decision is made from the level at the places that use a whole variable (assignment, operators, call arguments), by asking the expression
for its variable. The type that `CTerminalExpression` reports stays without `SLC_ARRAY` at both levels: adding it would change how calls such as
`spline(t, knots)` are matched and so the bytes of an RSL 1 source compiled with `-std=rsl2`.

### R13. The six builtins

**Decision.** They are names resolved in `getFunction` after the user's functions and only at the RSL 2.0 level, so FR-014 holds: in RSL 1
source they are ordinary names and nothing changes. They are front-end constructs, not rows of `builtinTables.cpp`, because their argument is
a whole array of any type, which the prototype language cannot say; their *opcodes* are in the tables. `arraylength` and `capacity` of a fixed
array fold to a constant. An RSL 1 source that calls `arraylength` and has no function of that name gets today's "not found" error with the
hint "an RSL 2.0 builtin: compile with -std=rsl2".

Other builtins that take an array (`spline`) accept a fixed array as today and refuse a resizable one with a record (M5, accepted).

### R14. Formats, stamp, API

**Decision.** `.rslo` 2.1.0 and `.slo` 2.3.0, recorded only by an object with a layer-1 use; every other object records what it records today.

- `.rslo`: the line `#!format 2.0` (the language marker; decided 2026-12-23) after `#!version`, and a `resizable` storage form in the variables section. The loader's parser
  (`shading/rslo.{l,y}`) and the inspection parser (`runtime/rslo.{l,y}`) change in one commit.
- `.slo`: the named metadata `openrender.shader.format` (the language marker) with "2.0", and a storage kind for a header slot in the variables node.
- Both fill `ShaderMetadata::languageVersion` with "2.0", a field that exists and is empty today (`ShaderMetadata.h:57`); `sloinfo` prints it
  only when it is set, so its 138 records do not change.
- `libRSLShade` checks the version in its own call (`shade/api/load.cpp:122`) and takes the new constants.
- Compiler API 1.1.0: `OrRslcCapabilities` grows `uint32_t rsl2Layers` at its end (bit 0: layer 1) and `compilableLanguages` gains the RSL2
  bit; both are set only in the phase where every layer-1 construct runs in both formats (phase 11: arrays of structs need `raresizedef`). `structSize` already lets an older caller pass the old size.

**Order.** An older renderer must refuse an object it cannot read, so the minor steps are in place before the first struct is accepted.

### R15. Detection

**Decision.** `detectRsl2` (`compiler/api/detect.cpp`) keeps its token scan and changes in three ways: it goes on after a layer-1 construct
and reports the first **unsupported** one if there is one (a struct and a class in one source is refused for the class); it adds the two
layer-1 forms it misses, `S a[]` for a struct name seen before, and a local length that is not one numeric literal (`T a[n]`, a hard error in
RSL 1 today, so no valid RSL 1 source changes level); each construct carries its layer and the spec that adds it, from which the refusal text
of FR-021 is made. A length that folds to a constant (`float a[2*3]`) is a fixed array at the RSL 2.0 level. The pattern `struct` IDENT `{`
already matches a definition in a function body (decision S7). `::`, `this` and `private` inside a struct are refusals of spec 045 (decision
S9) and carry its number. Today's pattern `public`/`private` followed by a type keyword (`detect.cpp:192`) also matches a member such as
`private float m = 0;` inside a struct and would report "a public/private shader method"; the rework reports it as "a private struct
member" when the word stands inside a struct body.

### R16. Measurements that open phase 1

| # | Question | How |
|---|---|---|
| 1 | Bytes of the 138 shaders in both formats on the merge base | record, both platforms |
| 2 | Does the initialiser crash (D-b) reproduce, and where | the one-line shader, under a debugger |
| 3 | Whole-array statements in every `.sl` of the tree | a counter in the assignment rule, not committed |
| 4 | The 255-float truncation (D-c, #423) | a probe with `float a[300]` that fills every element and then reads element 0 (a probe that reads the last element passes with the defect: the last write survives the overlap), red before R6: on the starting tree `.rslo` gives 159 to 224 (8 bits) at all 256 pixels where 0 is right, while `.slo` and a 200-float control give 0; a scan of every test shader for an array of 256 floats or more per point |
| 5 | Lanes per batch and peak memory for R11 | probe at four lengths, `-t:1` and `-t:8` |
| 6 | Is `threadMemory` ever restored between two instructions of one execution (F4) | debug assertion on the header's block, whole `shading_parity`, `arealight`, `volume`, `light_service` and `networks` labels |
| 7 | Time of a fixed-length array loop, both formats, before any change (SC-008) | benchmark shader, five runs, machine idle |
| 8 | Does bison report one conflict after the new rules | build log |

### R17. "Interpreter before JIT" and green phases

`LibShader_OpcodeCoverage` fails when an opcode of the engine has no name in `kHandledOpcodes`, and `LibShader_CompilerTableDrift` when the
generated table is not regenerated. So a phase that adds opcodes for `.rslo` also registers them in the JIT emitter with one branch that
**fails the compile** with "resizable arrays are not available in .slo yet"; the next phase replaces the branch. No silent gap exists at any
commit, and `.slo` of a layer-1 source is an ordinary compile error in between. Structs alone need no new opcode, so both formats work at
once and the parity test runs in the same phase.

### R18. The passes

- `irOperandOutputs()` lists the array operand of every opcode that changes it without having it as the result (`pop`), and the `output`
  operands of the message builtins as it does now. Opcodes whose first operand is the array carry it in `IRInstr::result`.
- DCE keeps every opcode that is not in its pure list; the new opcodes stay out of that list, and out of CSE's, LICM's and uniform lifting's.
  Nothing is merged, hoisted or lifted, which is the safe answer; a faster one is not needed in layer 1.
- `collectLive` must count as read the array operand of `push`, `resize` and `reserve`, which is the result slot: the mistake of GitHub #403.
  044's implement stage starts after the branch has merged the master that holds #403's change (pull request #424, merged 2026-12-21) and uses its mechanism.

### R19. Shader parameter defaults

A default that is an expression runs at bind time, in the `#!Init` interpreter (`shading/rsloInit.cpp`) or the `.slo` init entry, with no
shading context, no scratch arena and no path for a run-time record.

**Decision.** A function reached from a parameter's default may not use a struct, a resizable array, a whole-array assignment or one of the
six builtins: a compile error. An ordinary fixed-array access in such a function keeps today's unchecked opcode, in a layer-1 object too, so
no new opcode ever appears in the init code. This is a gap in R9's check and is stated in the guide.

**Alternative.** Make the new functions work without a context: a second way to report and to allocate, for a use nobody asked for.

### R20. Struct `==` and `!=`

**Decision** (decision S6). Lowered per leaf with the opcodes that exist: `feql`, `veql`, `meql`, `seql` for a leaf of a basic type, `acmp`
for a fixed-length array member, joined with `and`; `!=` is the `not` of the result. No new opcode, so both formats get it in the struct
phase and agree by construction.

**Uniform or varying.** Each comparison is uniform when both its operands are, so the joined result is uniform exactly when every member is.
Pixar's note says only that `==` compares structs; per point for varying members is openRender's choice, the same as the whole-array
comparison.

**Alternative.** One struct comparison opcode over a list of leaves: an opcode whose operand count depends on the struct, for no gain.

### R21. Defaults and constructors

**Decision** (decisions S3, S4, S5). Defaults are constants, checked at the definition. A struct local emits one move of each leaf's default
into the leaf at its declaration, each time the declaration runs; an array of structs emits one move per element and leaf, or a fill from
one constructor value. A constructor call is a temporary of the struct's type, filled from the defaults and then from its pairs; the name of
each pair is a string constant resolved to its leaf at compile time, so nothing about names reaches the object. The moves are ordinary
instructions: DCE removes a default that is overwritten before it is read, and ConstFold folds a constant member as it folds a constant
variable.

**What it costs.** One move per leaf at each declaration. A struct of K leaves in a function inlined N times adds K x N moves before DCE;
timed with the inlining case of R4 **[run]**.

**Resizable arrays of structs** (maintainer, 2026-12-21). The elements `resize` adds, and those of `S a[n]` with a computed `n`, start at the
defaults. Each leaf's length change is written as `raresizedef` with the leaf's default as a uniform operand, in place of `raresize`
(runtime-ops); the fill runs inside the same function, so the backends agree and no loop is emitted. `push` appends the value it is given.
Elements of basic types stay at zero.

**Not done.** A struct constant in the object (Pixar's reason for its nested-default limitation): 044 has no struct in the object at all.

### R22. Scope, repeats and recursion

**Decision** (decisions S7, S8, S12). The struct registry of `CScriptContext` is a stack of scopes that follows the scopes of variables. A
definition is entered in the current scope; a repeat in the same scope is compared member by member (names, order, types, storage, lengths,
default values) and ignored when equal, an error naming both places otherwise. A struct name is checked against the functions defined so
far, and a function name against the visible structs.

A struct must be defined before it is used (kept by the maintainer, 2026-12-21), and its own name is visible inside its body from the
opening brace, so the only cycle that can be written is a struct that names itself (`struct A { A a; }`, or `A a[n]`), which is all decision
S12 covers. That case gets the record naming the chain, not "not a type". A struct name is checked against builtins as well as user
functions, the six array builtins included.

## Overlap with other work

- PR #404 (GitHub #157) changes `glass.slo` and `shinyplastic.slo`; the branch merges master before phase 1 records its byte baseline.
- #403 (pull request #424, merged) edited `passDCE.cpp` and `irOutputs.cpp`; the branch merges that master before implement starts.
- Spec 067 reads `OrRslcCapabilities` and `languageVersion`; both changes are additions it already allows.
- Spec 063 shares only documents and test lists.
