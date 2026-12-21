# Contract: the Layer-1 Language

What `oshader` and `libRSLCompile` accept at the RSL 2.0 level after spec 044. At the RSL 1 level nothing here applies and every source
compiles to the bytes it gives today. Run-time behaviour is in [runtime-ops.md](runtime-ops.md), messages in [diagnostics.md](diagnostics.md).

Every struct rule here (the struct grammar of section 2, section 3, and the member access of section 4) could not be checked against Pixar's
"Structs in RSL": the RISpec 3.3 draft pages define no RSL struct. The rules marked (U) are the ones most likely to differ.

## 1. Level

| Invocation | Source | Level | Stamp |
|---|---|---|---|
| `auto` (default) | no RSL 2.0 construct | RSL 1 | none |
| `auto` | a struct definition or a resizable local | RSL 2.0 | 2.0 |
| `-std=rsl2` | RSL 1 only, no whole-array assignment or comparison | RSL 2.0 | none: the object equals the `auto` object |
| `-std=rsl2` | RSL 1 with `b = a`, `a == b` or `a != b` on arrays, or a call of a layer-1 builtin | RSL 2.0 | 2.0: that statement is a layer-1 use |
| `-std=rsl2` | uses a layer-1 construct | RSL 2.0 | 2.0 |
| `-std=rsl1` | any | RSL 1 | none; a layer-1 construct is an ordinary parse error |
| `auto`, `-std=rsl2` | a class shader or a method | refused | no object |

`struct` is a keyword at the RSL 2.0 level only.

## 2. Grammar

```text
struct-definition : 'struct' NAME '{' member-decl+ '}' ';'?          file scope only
member-decl       : storage? member-type member (',' member)* ';'
member-type       : 'float' | 'string' | 'color' | 'point' | 'vector' | 'normal' | 'matrix' | STRUCT-NAME
member            : NAME | NAME '[' constant ']'
storage           : 'uniform' | 'varying'

struct-variable   : 'extern'? storage? STRUCT-NAME declarator (',' declarator)* ';'      local
struct-formal     : 'output'? storage? STRUCT-NAME formal (',' formal)*        function parameter
declarator        : NAME | NAME '=' struct-value | NAME '[' length? ']'
struct-function   : STRUCT-NAME NAME '(' formals? ')' block

resizable-local   : storage? type NAME '[' ']' ( '=' '{' expr (',' expr)* '}' )? ';'
                  | storage? type NAME '[' expr ']' ';'                        expr uniform, not a constant
                  | 'extern' storage? type NAME '[' ']' ';'                    an enclosing function's array

struct-value      : STRUCT-VAR | STRUCT-ARRAY '[' expr ']' | struct-value '.' MEMBER | STRUCT-FUNCTION '(' actuals? ')'
member-access     : struct-value '.' MEMBER ( '[' expr ']' )?
```

`type` in a resizable local is a basic type or a struct name. A list of declarators may mix fixed and resizable arrays.

## 3. Structs

1. A struct is defined once, before its first use, at file scope; an included file counts as the file scope. It has at least one member. Member
   names are distinct and are not type keywords. A struct name differs from every other struct, variable and function name.
2. Members are basic types, fixed-length arrays of them, earlier structs, and fixed-length arrays of earlier structs.
3. Storage (U): a member with its own `uniform` or `varying` keeps it. A member with none takes the variable's qualifier; with no qualifier
   anywhere it is varying, as any RSL local. A `string` is always uniform, as today.
4. `s.m` is a value and an assignment target, with the member's type and storage, at any depth. `a[i].m`, `a[i].m[j]` and `f().m` are values;
   the first two are targets.
5. `s = t` copies every member (U). The types must be the same struct. Each member follows the ordinary rule: a varying member cannot be
   assigned to a uniform one.
6. A struct formal takes a struct of the same type. Without `output` the function may not write it. An `output` formal writes the caller's
   variable, also when the actual is an array element or a member; the index is evaluated once, before the call.
7. A function may return a struct (U). The rule of one terminal `return` applies as for any type.
8. Under a varying condition an assignment to a member changes the active points only; an assignment to a uniform member happens when at least
   one point is active, as for any uniform variable.

9. `extern S s;` names, for reading and writing, the variable `s` that `extern` finds for the other types today: the nearest one along the chain
   of inlined calls, ending at the shader body. The struct type must be the same.

## 4. `.`: member or dot product

After a struct value (a struct variable, an element of an array of structs, a member that is a struct, a call that returns a struct) `.` and a
name are a member access. Everywhere else `.` is the dot product.

| Text | Meaning |
|---|---|
| `a . b`, `a` and `b` vectors | dot product, as in RSL 1 |
| `s.x` | member `x`, even if a variable `x` exists |
| `s.n . s.v`, `s.n . b` | dot product of a member and a vector |
| `a[i].b[j]` | element `j` of member `b` of element `i` |
| `f(p).x` | member of the returned struct |
| `(a) . b`, `g(p) . b` with vectors | dot product |

## 5. Resizable arrays

1. `T a[];` is empty, each time the declaration is executed: in a loop body every iteration starts with an empty array. `T a[] = {x, y};` has the list's length. `T a[n];` has length `n` (rounded down), `n` uniform. An `n` that rounds down to 0 gives an empty array; a negative `n` or one over the maximum length is the run-time error "Bad length" or "Limit", once per shader, and gives an empty array. A constant `T a[0]` or `T a[-1]` stays a compile error. The initialisers `{0}` and `{a, b, ...}` that fill a whole declared array (3.3 draft, "What's New in RSL", 13.0) are not part of 044 (follow-up issue, to be filed).
2. Only locals are resizable. `T a[6]` and `T a[2*3]` are fixed. A shader parameter is never resizable, and `name[]` is not accepted for one (the 3.3 draft allows it; #409).
3. The length is uniform and the same for every point, whatever the storage of the elements.
4. The length changes only through `resize`, `push`, `pop` and whole-array assignment. Section 7 says where they are refused.
5. A function formal `T v[]` takes a fixed or a resizable array of element type `T`. An `output T v[]` that the function resizes needs a
   resizable actual, checked when the call is compiled. A formal `T v[3]` takes a fixed array. Arrays are passed by reference: when one
   array is the actual of two formals of one call and one of them resizes it, both formals see the change.
6. An array of one storage passed to a formal of the other is copied (input formals only, uniform to varying).
7. A resizable array of structs has one length for all members.
8. `extern T a[];` in a nested function names an enclosing function's array, fixed or resizable, as a formal `T v[]` does.

### Builtins

| Signature | Effect |
|---|---|
| `uniform float arraylength(T a[])` | The length; for a fixed array a constant |
| `uniform float capacity(T a[])` | The elements the storage holds without growing; the length for a fixed array |
| `void resize(output T a[]; uniform float n)` | Sets the length to `n` rounded down. A constant `n` that rounds below 0 is a compile error; a computed one is the run-time error "Bad length". New elements are unspecified. 0 reclaims the storage (capacity 0) |
| `void reserve(output T a[]; uniform float n)` | Grows the capacity to at least `n`; the length stays. Never shrinks; `reserve(a, 0)` on an empty array reclaims; on a non-empty array it does nothing |
| `void push(output T a[]; T v)` | Appends `v`. `v` is evaluated before the array changes, so `push(a, a[0])` is defined |
| `T pop(output T a[])` | Returns the last element and shortens by one; the capacity stays |

`T` may be a struct. A user function of one of these names wins over the builtin. The maximum length is **4,096** elements (M4), confirmed or corrected by phase 1.

## 6. Whole arrays

`b = a` copies every element. Element types are equal. A resizable `b` takes the length of `a`; a fixed `b` needs the same length, checked at
compile time when `a` is fixed and at run time when it is resizable. This is an extension of RISpec 3.2 section 11.6, which forbids it.

`a == b` and `a != b` compare whole arrays, as the 3.3 draft allows (section 11). Element types are equal. Arrays of different lengths compare
not equal; arrays of equal length are equal when every element is. At the RSL 1 level a whole-array comparison keeps today's bytes and the compiler warns, as for `b = a` (M1, #405). At the RSL 2.0 level every whole-array
comparison runs as one instruction: `acmp` for two fixed arrays, `racmp` when either is resizable, one body for both ([runtime-ops.md](runtime-ops.md)).

A whole array is not accepted by any other operator, by `?:`, or as an argument of a builtin other than the six above and, for fixed arrays,
the builtins that take arrays today.

## 7. Varying regions

A region is varying when some points may run it and others not: the branches of an `if` or `?:` and the body of a `for` or `while` whose
condition is not uniform by declaration; a loop with a uniform condition whose body holds a `break` or `continue` under a varying condition,
from its first statement to its end; the bodies of
`illuminance`, `illuminate`, `solar` and `gather`; and everything a function called from such a region does. The length of an array declared
outside a varying region may not change inside it. An array declared inside the region may: only the points that run the region can see it (M3).
The test compares the depth of varying regions at the declaration with the depth at the call. A formal array has the declaration depth of the
array passed to it, through any chain of calls, and an `extern` array that of the variable it names. A whole-array assignment to a resizable
array counts as a length change. A loop counter that guards a `push` is declared `uniform`.

## 8. Refused, by name

Class shaders, `public` and `private` members and methods, member functions and inheritance of structs (045); struct shader parameters and
outputs; resizable members; member initialisers; struct initialiser lists; comparing structs; message passing into a resizable
array; a resizable array given to a DSO operand or to `spline`; `c ? s : t` on structs or whole arrays; any layer-1 construct
in a function called from a shader parameter's default (an ordinary fixed-array access there stays unchecked).
