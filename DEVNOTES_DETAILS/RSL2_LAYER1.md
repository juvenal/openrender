# RSL 2.0 layer 1: structs and resizable arrays (spec 044)

The first layer of RSL 2.0 that openRender compiles and runs (GitHub #83): struct types with members, constructors, `->`
selection, assignment and comparison, and arrays whose length changes at run time, with six builtins for them. Layers 2 to 4
(class shaders and methods, co-shaders, the physically plausible model) are other specs. This page is the developer guide. The
rules it states come from `specs/044-rsl2-structs-arrays/contracts/language.md` (the language), `specs/044-rsl2-structs-arrays/contracts/runtime-ops.md` (the
instructions), `specs/044-rsl2-structs-arrays/contracts/diagnostics.md` (every message) and `specs/044-rsl2-structs-arrays/contracts/formats-and-api.md` (the versions); the facts a test needs
are in `docs/constraints/044-rsl2-structs-arrays.txt`, and `Rsl2_DocPaths` (`tests/rsl2/check_doc_paths.cmake`) compares this page
with the code, the contract and that file. What Pixar defined and left open is in `DEVNOTES_DETAILS/RSL2_STRUCTS.md`; the
compiler library is `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`.

Pixar's documents (the RenderMan 20 revisions of "Structs in RSL", the RSL Update Guide, the RSL 2.0 Shading Guidelines and the
RISpec 3.3 draft) are cited by title only. Everything here is openRender's own wording.

## The language: what is accepted and what is refused

A source is compiled at one of two levels. At the RSL 1 level nothing on this page applies, apart from what GitHub #405 changed: a whole-array
assignment or comparison and a whole array given to a varying array formal mean the same at both levels, and every object records the format and the
language marker below. The code of the 138 shaders is what it was before the spec; only their format lines moved (`Compiler_Bytes137`, `Shaders_BytesUnchanged`,
`ShaderCompilerImmutability`).
`oshader -std=auto` (the default) compiles at the RSL 2.0 level when the preprocessed source holds a struct definition or a resizable
local, and `-std=rsl2` forces the level; `-std=rsl1` forces the RSL 1 front end, where a layer-1 construct is an ordinary parse error.
`struct` is a keyword and `->` a token at the RSL 2.0 level only. `.` stays the dot product everywhere.

| Construct | Result |
|---|---|
| Struct definition, struct variable, formal, return value, `->`, constructor, `=`, `==`, `!=` | compiled (section Structs) |
| `T a[];`, `T a[n];`, `T a[] = {x, y};` for a basic type or a struct, `extern T a[];` | compiled (section Resizable arrays) |
| `arraylength`, `capacity`, `resize`, `reserve`, `push`, `pop` | compiled; a user function of the same name wins |
| `b = a`, `a == b`, `a != b` on whole arrays | compiled at the RSL 2.0 level (section on RISpec 3.2 section 11.6) |
| Fixed arrays of structs, arrays of structs with a computed length, resizable arrays of structs | compiled |
| A struct or resizable array in a light, volume, imager, displacement or pattern-node shader, and in `libRSLShade` | compiled, both formats |

The constructs below are refused by name, one record each, status `OR_STATUS_UNSUPPORTED`, category `language`, no object. Their
shape is the same for all of them, and spec 045 will turn them into features:

- `not supported by this library version yet: a class shader (planned for spec 045)`
- `not supported by this library version yet: a shader method (planned for spec 045)`
- `not supported by this library version yet: a private struct member (planned for spec 045)`
- `not supported by this library version yet: a struct member function (planned for spec 045)`
- `not supported by this library version yet: struct inheritance (planned for spec 045)`
- `not supported by this library version yet: "this" (planned for spec 045)`
- `not supported by this library version yet: scope resolution (planned for spec 045)`

A source that uses one of these and a layer-1 construct is refused for the first, not for the struct. The final tree has no refusal that
names spec 044: a scan of the sources proves it (`Rsl2_NoInterimRefusals`).

Compile errors (status `OR_STATUS_ERROR`, every one reported) cover the rest: a struct used before its definition, a struct that contains
itself, a member without a default, a storage word on a struct variable, a struct as a shader parameter or in a DSO prototype, a resizable
struct member, a whole array in an operator that does not take one, and so on. The full list with its texts is section 2 of
`specs/044-rsl2-structs-arrays/contracts/diagnostics.md`; `Rsl2_Malformed_*` runs a malformed source for the rows and requires the record and the
line. No malformed source ends the process (`Compiler_NoExitCorpus`).

## Structs

The thirteen decisions S1 to S13 of the maintainer (2026-12-21) follow Pixar's "Structs in RSL" where it speaks and are openRender's own
choice where it does not.

| | Rule |
|---|---|
| S1 | A member is selected with `a->m`. `->` is a postfix operator that binds tighter than every infix operator, so `-s->x` is `-(s->x)`. A member is a value and an assignment target, and may be an `output` argument, at any depth: `a->b->c`, `a[i]->m`, `a[i]->m[j]`, `f(p)->x`. |
| S2 | A member is uniform unless it is declared `varying`. A struct has no storage of its own: `uniform S s;` and `varying S s;` are errors, on a variable, a formal and a return type. |
| S3 | Every member has a constant default (an expression of constants is accepted); a member of a struct type takes the defaults of that struct, and giving it another is an error. A struct variable starts at its defaults every time its declaration runs: in a loop body, at each iteration. |
| S4 | `S("m", v, ...)` is the constructor: the defaults, then each named member from its value, in any order. The names are string constants checked at compile time. A struct name may not also name a function, user or builtin, in either order; it may name a variable, which then hides the type in its scope. |
| S5 | `S a[N];` starts at the defaults; `S a[N] = { S(...), ... };` takes `N` constructor calls, or one, which fills the array; `S a[] = { S(...), S(...) };` is resizable and has the list's length. |
| S6 | `==` and `!=` on two structs of one type compare member by member. The result is varying when any member is varying and uniform when every member is. Pixar leaves the varying case open: this is openRender's choice. |
| S7 | A definition may stand wherever a function may be defined: at file scope (an included file too) or in a function body, with the scope of a variable declared there. An identical repeat is ignored; a different one in the same scope is an error. The semicolon after the closing brace is optional (`struct t { ... }` and `struct t { ... };` give the same object). |
| S8 | A struct name may also name a variable (see S4); the name means the variable in that scope. |
| S9 | Member functions, `this`, inheritance, `::` and `private` stay refused (spec 045, GitHub #84). |
| S10 | A struct is not a shadeop argument or result: a struct in a DSO prototype, or a whole struct passed to a DSO operand, is an error (GitHub #415). |
| S11 | The layouts of structs shared between separately compiled shaders are not checked (spec 046, GitHub #85). |
| S12 | A struct that names itself as a member or a member array (`struct A { A a; }`) is an error naming the chain. Since a struct must be defined before it is used, no longer cycle can be written. |
| S13 | Resizable arrays of structs follow the rules of the section below. |

A short struct shader, compiled by both back ends (the `.rslo` of it begins `#!version 2.1.0` and `#!format 2.0`):

```
struct Layer {
    uniform float weight = 1;
    uniform color tint = color(1, 1, 1);
    varying float mask = 0;
};

Layer blend(Layer a; Layer b)
{
    return Layer("weight", a->weight + b->weight, "tint", (a->tint + b->tint) / 2, "mask", max(a->mask, b->mask));
}

surface layers()
{
    Layer base = Layer("weight", 2, "mask", s);
    Layer top = Layer("tint", color(1, 0, 0), "mask", t);
    Layer both = blend(base, top);
    Ci = both->tint * both->mask;
    Oi = Os;
}
```

How it is built, for a reader of the compiler. A struct is a type object kept beside the type mask (`SLC_*`), and a struct value is
lowered to one variable per leaf member, so the interpreter, the IR passes and the JIT see only basic variables and arrays: struct `==`
needs no instruction of its own (one existing comparison per leaf, joined with `and`), and an array of structs is one array per leaf with
the element index combined into the leaf's index (`chkindex`). A struct formal is bound leaf by leaf; an `output` formal copies back, also
for an array element or a member. A function that returns a struct starts at the defaults. The front end changed in seven of twenty areas
(types, local and formal declarations, member access and the lexer, assignment targets, expression typing, functions and inlining, detection)
and added to the others; the review table with its reasons is in `specs/044-rsl2-structs-arrays/plan.md` and the bytes of the 138 shaders
were compared after each area (`specs/044-rsl2-structs-arrays/validation.md`).

## Resizable arrays

`T a[];` is empty each time the declaration runs; `T a[n];` has `n` elements (rounded down; `n` is uniform); `T a[] = {x, y};` has the
list's length. `T` is a basic type or a struct. Only locals are resizable: a shader parameter never is, and `T a[6]` and `T a[2*3]` stay fixed.
The length is **uniform** whatever the storage of the elements: every point sees the same length. A function formal `T v[]` takes a fixed or
a resizable array of element type `T`; arrays are passed by reference; `extern T a[];` names an enclosing function's array.

| Builtin | Effect |
|---|---|
| `uniform float arraylength(T a[])` | the length (a constant for a fixed array) |
| `uniform float capacity(T a[])` | the elements held without growing (the length for a fixed array) |
| `void resize(output T a[]; uniform float n)` | sets the length; new elements are zero, `""`, or the struct's defaults; 0 gives the storage back |
| `void reserve(output T a[]; uniform float n)` | grows the capacity; never shrinks; the length stays |
| `void push(output T a[]; T v)` | appends `v`, evaluated before the array changes: `push(a, a[0])` is defined |
| `T pop(output T a[])` | returns the last element and shortens by one |

A length may not change inside a varying region (the branches of a varying `if` or `?:`, a loop with a varying condition, the bodies of
`illuminance`, `illuminate`, `solar` and `gather` and its `else`, and everything a function called from there does) when the array was
declared outside it: that is a compile error whose text says so, and a loop counter that guards a `push` is declared `uniform`. An array declared
inside the region may change length: only the points that run the region can see it.

Whole-array `=` copies every element and, for a resizable destination, takes the source's length; a fixed destination needs the same
length. `==` and `!=` compare whole arrays (different lengths compare not equal), also for two arrays of structs.

A shader that pushes in a loop and sums, and compiles at the RSL 2.0 level:

```
surface stack(uniform float n = 5)
{
    uniform float samples[];
    uniform float i;
    for (i = 0; i < n; i += 1)
        push(samples, i * 0.25);
    uniform float sum = 0;
    for (i = 0; i < arraylength(samples); i += 1)
        sum += samples[i];
    Ci = sum;
    Oi = Os;
}
```

How it is built. The variable's slot is a header (data pointer, length, capacity, items per element) that `prepare()` zeroes, so every
execution starts empty; the data is a block from the thread's `threadMemory`, released when the shader execution ends. Growth takes the larger of
the length asked and twice the old capacity, never below 8 elements and never above the limit; the elements of one array are laid out element
first and point second. The instructions (`ra*`, `acopy`, `acmp`, `racmp`, `chk*`) are one function of `src/libshader/shading/arrayOps.cpp` each, called from
the interpreter and from `.slo` code alike, so the two formats cannot disagree about a result (`specs/044-rsl2-structs-arrays/contracts/runtime-ops.md` lists them). None draws a random number. A resizable
array of structs has one header per leaf and one length for all of them; `resize` and `S a[n]` fill the new elements with the leaf defaults
(`raresizedef`).

## Limit and memory

The longest a resizable array can be is **4,096** elements (`kMaxResizableLength` in `src/common/rslArrayLimits.h`; the guide and the test quote one number and
`Rsl2_DocPaths` compares them). A growth, a `resize` or a `reserve` above the limit of 4,096 leaves the array as it was and reports the record of the next
section. The figure comes from a measurement of peak resident memory for one array resized to `n` elements by a surface on a 16 by 16 pixel patch (one 17 by 17 reyes
grid: 289 lanes; raytrace with `camerahits` set to `hits`: 256 hits), in MB at `-t:1` and `-t:8`; the renderer's own 13 to 19 MB is in every figure:

| hider | element | n = 1 | n = 64 | n = 512 | n = 2048 | n = 4096 |
|---|---|---|---|---|---|---|
| reyes | float | 13.7, 18.2 | 13.8, 18.3 | 14.3, 18.7 | 16.1, 20.6 | 18.5, 23.0 |
| reyes | color | 13.7, 18.2 | 13.8, 18.4 | 15.5, 20.0 | 20.9, 25.3 | 27.9, 32.5 |
| reyes | matrix | 13.8, 18.3 | 14.9, 19.4 | 23.2, 27.7 | 51.6, 56.1 | 89.5, 94.0 |
| raytrace | float | 13.6, 18.3 | 13.7, 18.4 | 14.2, 18.9 | 15.8, 20.5 | 17.9, 22.5 |
| raytrace | color | 13.6, 18.4 | 13.8, 18.5 | 15.2, 19.9 | 19.9, 24.6 | 26.2, 30.9 |
| raytrace | matrix | 13.8, 18.5 | 14.7, 19.4 | 22.0, 26.8 | 47.2, 51.9 | 80.8, 85.4 |

The worst case measured is a matrix array of 4,096 elements in a shader that also takes derivatives (a ray hit shades three lanes per real point): 215 MB
over the 14 MB baseline, about 200 MB for the one array. The cost grows with the number of threads only by the per-thread baseline (about 4.5 MB at `-t:8`), because a
block belongs to one thread's execution. The array's lane count is the state's `numVertices`, derivative points included. `Rsl2_Memory_Render-rslo` and `-slo` pin, through the statistics event of `orender --events`, that the peak zone memory after six frames of a shader that pushes 100 elements per point equals the one after the first: a block that outlived its execution would raise it frame after frame.

## Checks and run-time records

Every access to an array in an object that uses a layer-1 construct is checked; an object without one uses the unchecked instructions of today and keeps its bytes. A run-time
error is reported **once per shader and kind**, through the context's message path (so a `libRSLShade` host receives it as a record), the shader and the render go on, and both
back ends report the first offending point of the batch. At several threads which index is printed may differ between runs; the number of records and the image do not.

| Kind | Message | Result |
|---|---|---|
| Index | `<shader>: array index <i> is outside [0, <n>)` | a read gives 0 or `""`; a write is dropped |
| Empty `pop` | `<shader>: pop of an empty array` | 0 or `""` |
| Bad length | `<shader>: array length <n> is not valid` | the array is unchanged; for `T a[n]` it is empty |
| Limit | `<shader>: array length <n> is over the limit of 4096` | the array is unchanged; for `T a[n]` it is empty |
| Copy | `<shader>: cannot copy an array of length <n> to one of length <m>` | the destination is unchanged |

The compile-time checks (a constant length below 0, a fixed array given where a resizable one is needed, whole arrays of different lengths or element types, and the rest)
are in the contract; the malformed sources are in `tests/rsl2/malformed/` and their rows in `tests/rsl2/test_malformed.cpp`.

## RISpec 3.2 section 11.6 and unchecked RSL 1 arrays

RISpec 3.2 section 11.6 forbids assigning one whole array to another, and allows no comparison of arrays. Spec 044 **extends** it: `b = a`,
`a == b` and `a != b` are accepted, as the RISpec 3.3 draft ("What's New in RSL") allows comparison, and so is the initialiser `float b[2] = a;`. Since GitHub #405
they mean the same at the RSL 1 level (they copy or compare every element, with no warning), and an object that uses one says language `2.0`, because RISpec 3.2 has
no such operation. A whole array against a non-array is an error at both levels, in `==` and `!=` (`a == 3`) and in assignment (`a = 2`, `x = a`, `float x = a;`, `float b[2] = 2;`): "a whole array cannot be assigned a non-array" and "a whole array cannot be assigned to the non-array". Spec 044 accepted `a = 2` at RSL 2.0 and stored it into element 0; GitHub #405 makes it an error there too, following RISpec 3.2 section 11.6 (no whole-array assignment at all), the RISpec 3.3 section 11 draft (arrays assign to arrays of the same type and length) and the PRMan 14 release notes ("an array can no longer be assigned to a non-array variable"). The other places where a whole array becomes a single value are errors too (GitHub #499, next paragraph). A fixed-array length mismatch is refused as at the RSL 2.0 level
(`cannot assign array "a" of length <n> to "b" of length <m>`, at compile time, for two fixed arrays).

**A whole array is never a single value (GitHub #499), at both levels.** RISpec 3.2 section 11.6 says arrays are not atomic and section 13.1 defines the operators on scalar types, so a whole array
used where one value is expected is a compile error (`a whole array cannot be used with "<what>": "<name>"`, one error per use, no object), not element 0 as RSL 1 did and as RSL 2.0 did for
most of them. The forms: a scalar argument of a builtin (`sin(a)`), arithmetic, comparison and logical operators, unary `-` and `!`, `?:`, `+=`, `-=`, `*=`, `/=`, `++` and `--` (the array on either
side), `return a` in a function that returns a value, an array given to a value formal of a user function (output formals included) and a value given to an array formal
(`a non-array cannot be used with "<function>"`), casts and constructors (`color(a)`, `point(a, 0, 0)`, `matrix(a)`), the condition of `if`, `while` and `for`, an array as an index (`b[a]`), an
array as an item of an initialiser (`{a, 1}`), and `.` and `^`. Still allowed: `b = a`, `float b[2] = a;`, `a == b`, `a != b` between arrays, an array (or an unsized formal) given to an array formal, a uniform
array given to a varying array formal (#408), and the builtins that take arrays (`spline` and the six array builtins). No shader of the tree uses any of the refused forms (every object is byte for byte what it was).
The checks live in `arrays.cpp` (`refuseWholeArrayOperand`, `refuseWholeArrayValue`, `refuseWholeArrayUpdate`, `refusedWholeArrayOperands`, `refuseArgumentShape`), one call at each site;
`tests/rsl2/malformed/value_*.sl2` and the `Rsl2_Mixed_*` tests run every form at both levels and in both formats.

RSL 1 arrays are still unchecked: an index outside the array reads or writes neighbouring memory without a message (GitHub #406). The checks of the section above exist only for an object that
uses a layer-1 construct, and `-std=rsl2` on an RSL 1 source that has none gives the object `auto` gives, with the marker `1.0`. A uniform array given to a varying array formal is copied into a
varying array first, at both levels (GitHub #408; it is within RISpec 3.2, so the object says `1.0`). The other RSL 1 defects found on the way are filed and
unchanged at the RSL 1 level: a shader parameter of unspecified array length does not parse (#409). An array element given to an `output` formal of a function of the shader is copied in and, after the call, back, at both levels (GitHub #407; RISpec 3.2 passes parameters by reference), with the index evaluated once and no layer-1 construct, so the object says `1.0`; a uniform element given to a varying `output` formal keeps the write lost (a varying result cannot go back into uniform storage), and an element as the output operand of a builtin (`fresnel()`, `setcomp()`, `setxcomp()`, `option()`, `attribute()`, `rendererinfo()`, `textureinfo()` and the message-passing group) is copied in and back the same way at both levels (GitHub #503), with no marker change. An array element as an output of `gather()` (`"surface:Ci", ca[0]`, `"ray:length", fa[1]`) is copied into a register at the top of each pass and stored back in the hit block and in the `else` block (GitHub #511), with its index evaluated once, when the gather begins, at both levels and in both formats and no marker change; the element's array is made varying, as a plain output variable is, with a compile warning (`gather() makes the uniform array "ca" varying: its elements are written for every shading point`; a plain uniform output variable gets `gather() makes the uniform variable "x" varying: it is written for every shading point`), and a whole array as an output is an error (`a whole array cannot be used with "gather": "ca"`). A uniform variable that is initialised before the gather keeps that value in its first lane only; the stores into an array that was compiled before it became varying (its initialiser, `ua[0] = 7`) follow the array's current uniformity (GitHub #512). An array element as a channel of `texture3d()`, `occlusion()` or `indirectdiffuse()` is an output and goes through a varying register that is stored back after the call, and as a channel value of `bake3d()` an input loaded into a varying register (GitHub #512), with the index evaluated once, at both levels and in both formats and no marker change; an element of a uniform array given as an output makes the array varying, with a compile warning (`texture3d() makes the uniform array "ua" varying: its elements are written for every shading point`, and the builtin's own name for the others). An element as the value of an option keeps its uniformity; the compiler keeps its own list of the option names, taken from the bind code of `CTexture3dLookup` and `COcclusionLookup` in `shaderPl.cpp`, which must follow that code. Not covered: a `.slo` shader ignores the parameter lists of `texture3d()` and `bake3d()` (GitHub #97), and a varying expression or element as the value of an option fails (see #543).

## Formats and the stamp

Every object records `.rslo format 2.1.0` or `.slo format 2.3.0` (`RSLO_FORMAT_MINOR_LAYER1` and `SLO_FORMAT_MINOR_LAYER1`; the history comments of
`src/common/rsloFormat.h` and `src/common/sloFormat.h` are the source of the numbers). Until GitHub #405 only an object that used a layer-1 construct did; every other
object kept the minor it had (`.rslo` 2.0.0, `.slo` 2.0.0, 2.1.0 or 2.2.0). The minor now says only that an oshader of that format or a later one compiled the object; the language level
is in the marker, and the DSO and time-globals features are read by their nodes. A newer minor of the same major loads with one warning, as the plug-in interfaces do
(`src/common/formatVersion.h`, `formatVersionVerdict`), and another major is refused. A pre-044 renderer cannot load these objects cleanly (it does not know the `#!format` line, and it
warns on the minor); a release line recompiles with its own oshader.

What refuses an object is the **language marker**, a separate mark with its own value, the language level, `1.0` or `2.0`: `#!format 1.0` or `#!format 2.0` after `#!version` in a `.rslo`, the named metadata
`openrender.shader.format` in a `.slo`. Every object carries one. It is `2.0` when the object uses anything beyond RISpec 3.2 (a layer-1 construct, `b = a`, `a == b` or `a != b`
on arrays, `float b[2] = a;`, a call of a layer-1 builtin) and `1.0` otherwise; it depends on what the source uses, never on `-std`. A loader treats `1.0` as an object with no marker (written before: RSL 1), with no
warning. A reader that runs a language level other than `1.0` and `2.0` refuses the object; the five
refusals of a format that does not fit its contents (a marker or a `resizable` variable in too old a minor, a different level) have one text each in `specs/044-rsl2-structs-arrays/contracts/diagnostics.md`
section 5, the same in the `.rslo` loader, the inspection parser, the `.slo` loader and `libRSLShade`. A resizable variable is a variable line with the storage word `resizable` (`.rslo`) or a storage
kind of its own (`.slo`); the loader gives it a header-sized slot. `ShaderMetadata::languageVersion` carries the marker's value (`"1.0"` when an object has no marker or says 1.0; `sloinfo` prints it in every record and `sloinfo --json` always has it, schema 1.1.0) and
locals are not published.

## Compiler API 1.2.0

This layer is compiler API 1.2.0 (the table is in `src/libshader/compiler/public/RSLCompile.h` and quoted by `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`): spec 044 took it to 1.1.0 and GitHub #405 to 1.2.0, which makes `languageVersion` of the compile-time metadata "1.0" or "2.0" and never "". `OrRslcCapabilities` gains the member `rsl2Layers`, appended
at the end so a caller built against the older header is unaffected: bit 0 says that layer 1 compiles, and it is set together with the RSL2 bit of `compilableLanguages`, because every layer-1 construct now runs in both
formats. The refusal text names the construct and the spec that adds it; the compile lock stays (the front end was reworked area by area and is still not re-entrant; removing the lock is a spec of its own).
`oshader --help` describes `-std=rsl2` as RSL 2.0 with structs and resizable arrays.

## Bounds guard: the nested `if`

The RISpec 3.3 draft writes a guard as `i < arraylength(a) && a[i] != 0`. Here the two sides of `&&` are both evaluated, so the index record reports the access the guard was meant to protect. Short-circuit
operators are not part of spec 044 (they were not assigned to a spec). The idiom is a nested `if`:

```
if (k < arraylength(a)) {
    if (a[k] != 0)
        v = a[k];
}
```

Nested returns and shader parameters used without `extern`, two more items of the same draft, are not part of the spec either.

## Tests

`ctest --test-dir build -L '^rsl2$' -j4` runs the spec's tests: the front end and the refusals, the fixed-array checks, the structs, the resizable arrays, the formats (hand-written 2.1 and 2.3 objects),
the probes by value on three hiders and both formats with a parity run each, the malformed corpus, the consumers (`libRSLShade`, `sloinfo`, light, volume, imager and pattern-node shaders), the thread
identity of a render, the memory check, `Rsl2_DocPaths` and its `Rsl2_DocPaths_Mutation`. The scenes of the determinism sweep are in `tests/rsl2/sweep/` (24 entries, `DeterminismSweep_rsl2-*`). The byte checks that prove
the RSL 1 level did not move are `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137` and `ShaderMetadata_Shipped`.

## Follow-ups

Filed and open, not part of spec 044:

| Issue | What |
|---|---|
| #406 | RSL 1 arrays: an index outside the array is not detected |
| #409 | a shader parameter of unspecified array length (`name[]`) does not parse; the 3.3 draft allows it |
| #410 | accept resizable arrays in `spline`, message passing, DSO operands and `getlights` |
| #411 | the whole-array initialisers `{v}` and `{a, b, ...}` for arrays of basic types |
| #415 | structs in shadeop plug-ins (Pixar's `RslStruct`) |

Short-circuit `&&` and `||`, nested returns and parameters without `extern` have no issue yet.

## Spec 045 and spec 046 hand-offs

Spec 045 (class shaders and methods, GitHub #84) finds the struct type object, the lowering and the call form it needs: a member function is a function with a struct formal `this`, and
`s->f()` is `->` followed by a name and a parenthesis. The six refusals above move to it. One cost is recorded for it: a class keeps its member variables between method calls, so a resizable *member* outlives one
execution and cannot take its storage from the scratch arena of the execution; the array instructions take their memory from one member of their environment (`env.memory`, `src/libshader/shading/arrayOps.h`) so that 045 can give them another.
Spec 046 (co-shaders, GitHub #85) owns the check of struct layouts between separately compiled shaders, which 044 does not make.
