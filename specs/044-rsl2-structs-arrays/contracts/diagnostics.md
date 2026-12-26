# Contract: Diagnostics

Compile-time records go through the library's collector with the file and line of the construct, in an included header too (`#line`). No
malformed source ends the process. Quoted text is the message; `<...>` is filled in.

## 1. Refusals (status `UNSUPPORTED`, category `language`, one record, no object)

| Construct | Message |
|---|---|
| class shader | `not supported by this library version yet: a class shader (planned for spec 045)` |
| `public` / `private` method | `not supported by this library version yet: a shader method (planned for spec 045)` |
| `private` inside a struct body | `not supported by this library version yet: a private struct member (planned for spec 045)` |
| member function in a struct | `not supported by this library version yet: a struct member function (planned for spec 045)` |
| `struct B : A` | `not supported by this library version yet: struct inheritance (planned for spec 045)` |
| `this`, or `::` scope resolution (`B::m`, `::f()`) | `not supported by this library version yet: <"this", scope resolution> (planned for spec 045)` |

All five constructs that spec 045 implements are refusals of one kind: status `UNSUPPORTED`, category `language` (maintainer ruling, Phase 6, 2026-12-24; they were listed as compile errors in section 2 until then).

A source that also uses layer-1 constructs is refused for the construct above, not for the struct.

## 2. Compile errors (status `ERROR`, all reported, not only the first)

The rows have the category of the same error on a basic type, where there is one, and `language` otherwise.

| Case | Message |
|---|---|
| Struct definition in a class | refused with the class shader (section 1) |
| Struct defined twice in one scope, differently | `struct "<S>" is already defined differently at <file>(<line>)` (an identical repeat is ignored, no record) (added in Phase 6, maintainer 2026-12-24) |
| A member default of another type than the member (`float a = "x";`) | `the default of struct member "<m>" is not of the type of the member` (added in Phase 6, maintainer 2026-12-25) |
| Use before definition | `"<S>" is not a type; a struct must be defined before it is used` |
| Struct naming itself as a member or member array | `struct "<S>" contains itself: <S>-><m> (<S>)` (the chain of members) |
| No member | `struct "<S>" has no member` |
| Repeated member | `struct "<S>" has two members named "<m>"` |
| Struct name taken by a function (a user function or a builtin), or a function name taken by a struct | `"<S>" is already the name of a <function, struct>` |
| `uniform` or `varying` on a struct variable, formal or return type | `a struct variable has no storage of its own: "<s>" (declare the members "varying")` |
| Member with no default | `struct member "<m>" needs a default value` |
| Default that is not constant | `the default of struct member "<m>" must be a constant` |
| Default given to a member of a struct type | `struct member "<m>" takes its default from struct "<T>"` |
| Array member default of another length | `the default of struct member "<m>" has <k> values; it needs <n>` |
| Resizable member | `a struct member cannot be a resizable array: "<m>"` |
| List for a struct variable that is not an array | `a struct variable cannot be initialised with a list: "<s>"` |
| Struct array list of the wrong length, or with an element that is not a constructor call of its type | `the initialiser of "<a>" needs 1 or <n> calls of "<S>(...)"` |
| Constructor: unknown name | `struct "<S>" has no member "<m>"` (at the constructor call) |
| Constructor: name given twice | `member "<m>" is given twice in "<S>(...)"` |
| Constructor: name not a string constant, or a missing value | `"<S>(...)" takes pairs of a member name in quotes and a value` |
| Struct shader parameter | `a shader parameter cannot be a struct: "<p>"` |
| Struct in a DSO prototype, or a whole struct passed to a DSO operand | `the shadeop "<f>" cannot take or return a struct: "<S>"` (#415) |
| Unknown member | `struct "<S>" has no member "<m>"` |
| `->` on a value that is not a struct | `"->" needs a struct: "<x>" is a <type>` |
| Assigning another type | `cannot assign <type> to "<s>" of type struct "<S>"` |
| `==` or `!=` between different struct types | `cannot compare struct "<S>" with <type>` |
| A struct in another operator, in `?:` or as a builtin argument | `struct "<S>" cannot be used with "<op>"` |
| Varying into a uniform member | the existing text, with the member's spelling: `Can not assign to uniform variable s->m` (added in Phase 6, maintainer 2026-12-24) |
| A write to a member of a struct formal that is not `output` | `Can not assign to rdonly p->a` (the existing text of a read-only formal, with the member's spelling; added in Phase 7, maintainer 2026-12-25) |
| A struct return type, or a struct formal, with a storage word (`uniform S f()`, `uniform S p`) | `a struct variable has no storage of its own: "<name>" (declare the members "varying")` (the row above, the name being the function's or the formal's; added in Phase 7, maintainer 2026-12-25) |
| A whole struct as the argument of a builtin or of a message builtin (`sin(s)`, `displacement("d", s)`) | `struct "<S>" cannot be used with "<op>"` (the row above, `<op>` being the builtin's name; added in Phase 7, maintainer 2026-12-25) |
| A whole struct as the argument of a registered DSO operand | `the shadeop "<f>" cannot take or return a struct: "<S>"` (the row above, at the call; a prototype that names a struct is not registered by the declaration parser, which 044 does not touch, so a call of it is the ordinary `Function "<f>" is not found`; added in Phase 7, maintainer 2026-12-25) |
| An element of an array of structs, spelled in a message | the root name, `[`, the index as written (a constant's text or a plain variable's name; `...` for any other expression), `]`, then `->` and the member path: `a[i]->k`, `a[1]->b` (added in Phase 8, maintainer 2026-12-26) |
| `->` on an array of structs (`a->x`; an element comes first: `a[i]->x`) | `"->" needs a struct: "<a>" is an array of structs` (the `->` row above; added in Phase 8, maintainer 2026-12-26) |
| A member array of an element used as a value (`a[0]->b` where `b` is an array) | `a whole array cannot be used with "->": "<a[i]->b>"` (added in Phase 8, maintainer 2026-12-26) |
| A whole array of structs as the argument of a function | `a whole array cannot be used with "<f>": "<a>"` (added in Phase 8, maintainer 2026-12-26) |
| `==` or `!=` between an array of structs and a struct | `cannot compare an array of struct "<S>" with struct "<S>"` (the `==` row above; added in Phase 8, maintainer 2026-12-26) |
| A struct assigned to an array of structs | `cannot assign struct "<S>" to "<a>" of type array of struct "<S>"` (the assignment row above; added in Phase 8, maintainer 2026-12-26) |
| An array of structs assigned to a struct | `cannot assign an array of struct "<S>" to "<s>" of type struct "<S>"` (the assignment row above; added in Phase 8, maintainer 2026-12-26) |
| An array of structs of length below 1 (`S d[0]`) | `Array size for "<d>" is invalid (0)` (the existing text of every array; added in Phase 8, maintainer 2026-12-26) |
| Length change in a varying region, on an array declared outside it | `"<push>" on "<a>" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition "uniform")` |
| A whole-array assignment to a resizable array in a varying region, on an array declared outside it | `"=" on "<a>" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition "uniform")` (the row above, `<push>` being `=`: a whole-array assignment changes the length; added in Phase 9, maintainer 2026-12-26) |
| Constant length that rounds below 0 in `resize` (`resize(a, -1)`) | `the length <n> given to "<resize>" is below 0` (a computed length is the run-time "Bad length", section 3) |
| Length change of a fixed array | `"<resize>" needs a resizable array; "<a>" has the fixed length <n>` (with the call's line when it comes through a formal) |
| Varying length | `the length of "<a>" must be uniform` |
| Fixed arrays of different lengths | `cannot assign array "<a>" of length <n> to "<b>" of length <m>` |
| Fixed arrays of different element types (`color b[2]; float a[2]; b = a;`) | `cannot assign array "<a>" of type <T1> to "<b>" of type <T2>` (added in Phase 4, maintainer 2026-12-24) |
| `==` or `!=` between fixed arrays of different element types (`float a[2]; color b[2]; a == b`) | `cannot compare array "<a>" of type <T1> with "<b>" of type <T2>` (added in Phase 4) |
| One of the six builtins called on something that is not an array (`arraylength(x)`) | `"<f>" needs an array` (added in Phase 4; Phase 6 refines it for resizable arrays and structs) |
| Whole array in an operator other than `=`, `==` and `!=`, in `?:`, or as the argument of a builtin that takes none (`sin(a)`; the name is then the builtin's) | `a whole array cannot be used with "<op>": "<a>"` |
| Resizable array to `spline`, a DSO operand or a message destination | `"<name>" does not take a resizable array: "<a>"` |
| Layer-1 construct in a parameter's default | `<a struct, a resizable array, a whole-array assignment, "<builtin>"> cannot be used while the default of a shader parameter is computed` |
| `extern` of another type | `extern "<s>" is not a struct "<S>" in the enclosing function` |
| A fixed formal given a resizable array | `"<f>" takes an array of fixed length; "<a>" is resizable` |
| RSL 1 source, call of one of the six names with no user function | the existing "not found" error, then `"arraylength" is an RSL 2.0 builtin: compile with -std=rsl2` |

Warning at the RSL 1 level (M1; no byte changes): `assigning the array "<a>" copies only its first element in RSL 1; compile with
-std=rsl2 or copy each element`.

Warning at the RSL 1 level for `a == b` and `a != b` on whole arrays (as M1; no byte changes; the fix is #405): `comparing the array "<a>"
compares only its first element in RSL 1; compile with -std=rsl2 or compare each element`.

## 3. Run-time errors (once per shader and kind; the shader and the render go on)

| Kind | Message | Result |
|---|---|---|
| Index | `<shader>: array index <i> is outside [0, <n>)` | read gives 0 or ""; write is dropped |
| Empty `pop` | `<shader>: pop of an empty array` | 0 or "" |
| Bad length | `<shader>: array length <n> is not valid` | array unchanged; a declaration `T a[n]`: empty array |
| Limit | `<shader>: array length <n> is over the limit of 4096` | array unchanged; a declaration `T a[n]`: empty array |
| Copy | `<shader>: cannot copy an array of length <n> to one of length <m>` | destination unchanged |

Both backends report the first offending point in the batch's order. At several threads *which* index is printed may differ between runs; the
number of records and the image do not. The records go through the context's message path, so a `libRSLShade` host receives them as records.

## 4. Interim refusals (while the spec is being implemented)

A construct that a phase of the plan has not built yet is refused with one record (status `UNSUPPORTED`, category `language`, no object), with
the file and line:

| Construct | Message |
|---|---|
| any unbuilt layer-1 construct | `not supported by this library version yet: <construct> (planned for spec 044)` |
| a resizable array of structs (`S a[];`) | `not supported by this library version yet: a resizable array of structs (planned for spec 044)` (added in Phase 9, maintainer 2026-12-26; goes away in Phase 11) |
| an array of structs with a computed length (`S a[n];`) | `not supported by this library version yet: an array of structs with a computed length (planned for spec 044)` (added in Phase 9, maintainer 2026-12-26; goes away in Phase 11) |

This wording is **interim**: it exists only between the phase that adds detection (3) and the phase that builds the construct (a resizable array
of structs and `S a[n]` with a computed `n` are the last, phase 11). The final tree has no such refusal, and a test (`Rsl2_NoInterimRefusals`,
phase 11) scans the sources and the tables and fails if one is left. Spec 045's refusals (sections 1 and 2) are a different, permanent kind.

## 5. Refusals of a format that does not fit its contents (added in Phase 3, T039; pinned by `Rsl2_FormatVersions_*`)

One text per case, the same in the `.rslo` loader of `libRSLRuntime`, the inspection parser of `libRSLInfo`, the `.slo` loader and `libRSLShade` (whose
records carry the engine's message). `<v>` is the format version the object or module declares, as `major.minor.patch`. Each text names the construct
and the format that introduced it; none of them says "version mismatch", which is reserved for a format whose MAJOR or MINOR the reader does not read.

| Case | Message |
|---|---|
| `.rslo` below 2.1.0 with a `#!format` line | `a #!format line needs .rslo format 2.1.0 or newer (the object says <v>)` |
| `.rslo` below 2.1.0 with a `resizable` variable line | `a resizable variable needs .rslo format 2.1.0 or newer (the object says <v>)` |
| `.slo` below 2.3.0 with the node `openrender.shader.format` | `a module with the node openrender.shader.format needs .slo format 2.3.0 or newer (the module says <v>)` |
| `.rslo` with a `#!format` value other than `2.0` | `this renderer runs RSL format 2.0 and the object says format <f>` |
| `.slo` with a node `openrender.shader.format` other than `"2.0"` | `this renderer runs RSL format 2.0 and the module says format <f>` |

There is no refusal for an object of minor 2.1.0 or newer that has no marker (the minor steps are ordinary, formats-and-api.md section 1; the
reader's rule on a minor above its own, one warning and a load, is in that section). An object of another MAJOR is refused with the existing "Version mismatch" text (only its parenthesis changes: `(same major; a newer minor loads with a warning)`). A `.slo` module's DSO node
(`openrender.shader.shadeops`) and time-globals node (`openrender.shader.timeglobals`) are read as before at 2.3.0.
