# Contract: the Layer-1 Language

What `oshader` and `libRSLCompile` accept at the RSL 2.0 level after spec 044. At the RSL 1 level nothing here applies and every source
compiles to the bytes it gives today. Run-time behaviour is in [runtime-ops.md](runtime-ops.md), messages in [diagnostics.md](diagnostics.md).

The struct rules follow Pixar's "Structs in RSL" (June 2009, RenderMan 20 revision) as the maintainer settled them on 2026-12-21
(decisions S1 to S13 in the spec). Pixar's note has no grammar: section 2 is openRender's. Where the note leaves a rule open, the rule here
says it is openRender's choice.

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

`struct` is a keyword, and `->` a token, at the RSL 2.0 level only. No valid RSL 1 source contains `->` (a `-` followed by `>` is a syntax
error there), so the token changes nothing at the RSL 1 level.

## 2. Grammar

```text
struct-definition : 'struct' NAME '{' member-decl+ '}' ';'?          wherever a function definition may stand: file scope, a function body
member-decl       : storage? member-type member (',' member)* ';'
member-type       : 'float' | 'string' | 'color' | 'point' | 'vector' | 'normal' | 'matrix' | STRUCT-NAME
member            : NAME '=' constant                                 a member of a basic type
                  | NAME '[' constant ']' '=' '{' constant (',' constant)* '}'   an array member: the full length
                  | NAME | NAME '[' constant ']'                      a member of a struct type: no default here
storage           : 'uniform' | 'varying'                              members only; uniform when absent

struct-variable   : 'extern'? STRUCT-NAME declarator (',' declarator)* ';'      local; no storage word
struct-formal     : 'output'? STRUCT-NAME formal (',' formal)*                  function parameter; no storage word
declarator        : NAME | NAME '=' struct-value
                  | NAME '[' length? ']' ( '=' '{' constructor (',' constructor)* '}' )?
struct-function   : STRUCT-NAME NAME '(' formals? ')' block                     no storage word before STRUCT-NAME

constructor       : STRUCT-NAME '(' ( STRING-CONSTANT ',' expr ( ',' STRING-CONSTANT ',' expr )* )? ')'

resizable-local   : storage? type NAME '[' ']' ( '=' '{' expr (',' expr)* '}' )? ';'
                  | storage? type NAME '[' expr ']' ';'                        expr uniform, not a constant
                  | 'extern' storage? type NAME '[' ']' ';'                    an enclosing function's array

struct-value      : STRUCT-VAR | struct-value '[' expr ']' | struct-value '->' MEMBER
                  | STRUCT-FUNCTION '(' actuals? ')' | constructor | '(' struct-value ')'
member-access     : struct-value '->' MEMBER ( '[' expr ']' )?
```

`type` in a resizable local is a basic type or a struct name; `storage` there applies to a basic element type only. A list of declarators
may mix fixed and resizable arrays. A storage word before a struct variable or formal is parsed so that it can be reported (section 3.3).
`constant` is a literal, or literals joined by the arithmetic operators, parentheses and type casts with no space name, after preprocessing.

## 3. Structs

1. A struct is defined before its first use, wherever a function may be defined: at file scope (an included file counts) or in a function
   body, with the scope of a variable declared there. Definitions inside a class wait for spec 045. It has at least one member. Member names
   are distinct and are not type keywords. An identical repeated definition in the same scope (the same members in the same order, with the
   same types, storage, lengths and defaults) is ignored; a different one is an error. An inner definition hides an outer one.
2. Members are basic types, fixed-length arrays of them, earlier structs, and fixed-length arrays of earlier structs. A struct that names
   itself as a member or a member array (`struct A { A a; }`, `A a[n]`) is an error naming the chain (S12), not "not a type". Since a struct
   is defined before it is used, no longer chain can be written.
3. Storage: a member is uniform unless declared `varying` (`uniform` may be written). A struct has no storage of its own: `uniform S s;`,
   `varying S s;` and the same words on a struct formal or a struct return type (`uniform S f()`) are errors (S2). A `string` member follows the rule of a `string` variable.
4. Defaults (S3): every member of a basic type, or array of one, has a constant default. A member of a struct type takes the defaults of its
   own definition; giving it one is an error, as Pixar states. Every struct variable starts at its defaults each time its declaration is
   executed: in a loop body, every iteration. A function's struct return value starts at its defaults too.
5. Constructor (S4): `S("m", v, ...)` is a value of type `S`: the defaults, then each named member set from its value by the rule of an
   assignment to that member. The pairs come in any order; there may be none. A name is a string constant naming a member; an unknown name, a
   name given twice or a name that is not a constant is an error. A member of a struct type is given a struct value of its type, an array
   member an array of its length.
6. Arrays of structs (S5): `S a[N];` starts at the defaults. `S a[N] = { S(...), ... };` takes a list of constructor calls of the array's
   type: one element fills the whole array; otherwise there are exactly `N`. `S a[] = { S(...) };` has length 1. A struct variable that is not an array takes no list.
7. Names (S4, S8): a struct name may not also name a function, user or builtin (the six array builtins included), in either order. It may name a variable: in a scope where a
   variable of that name is declared, the name means the variable, and the type and its constructor are not usable there until the scope
   ends.
8. `s->m` is a value and an assignment target, with the member's type and storage, at any depth (section 4). `s = t` copies every member;
   the types must be the same struct, and each member follows the ordinary rule: a varying member cannot be assigned to a uniform one.
9. `s == t` and `s != t` (S6): the same struct type. Equal when every member is equal (an array member element by element). The result is
   varying, per point, when any member is varying, and uniform when every member is uniform. Pixar leaves the varying case undefined; this is
   openRender's choice. No other operator takes a struct.
10. A struct formal takes a struct of the same type, by reference. Without `output` the function may not write it. An `output` formal writes
   the caller's variable, also when the actual is an array element or a member; the index is evaluated once, before the call.
11. A function may return a struct. The rule of one terminal `return` applies as for any type.
12. Under a varying condition an assignment to a member changes the active points only; an assignment to a uniform member happens when at
   least one point is active, as for any uniform variable.
13. `extern S s;` names, for reading and writing, the variable `s` that `extern` finds for the other types today: the nearest one along the
   chain of inlined calls, ending at the shader body. The struct type must be the same.
14. A struct is not a shader parameter or output (Pixar states the same), not a DSO operand's argument or result (S10, #415), and not a
   message-passing value; a member of a basic type is all three where a variable is. Struct layouts are not checked between separately
   compiled shaders (S11, spec 046).

## 4. `->`: member selection

`.` is always the dot product, at both levels. A member is selected with `->` after a struct value: a struct variable or formal, an element
of an array of structs, a member that is a struct, a call that returns a struct, a constructor call. `->` is a postfix operator, like an
index: it binds tighter than every infix operator, and `-s->x` is `-(s->x)`.

| Text | Meaning |
|---|---|
| `a . b`, `a` and `b` vectors | dot product, as in RSL 1 |
| `s->x` | member `x`, even if a variable `x` exists |
| `s->n . s->v`, `s->n . b` | dot product of a member and a vector |
| `a->b->c` | member `c` of member `b` |
| `a[i]->m`, `a[i]->m[j]` | member `m` of element `i`; element `j` of that member |
| `f(p)->x`, `S("x", 1)->x` | member of the returned or constructed struct; a value, not a target |
| `s->m` as an `output` argument | the member is written, also for `a[i]->m` and `a[i]->m[j]` |
| `x->m` with `x` not a struct | an error |

## 5. Resizable arrays

1. `T a[];` is empty, each time the declaration is executed: in a loop body every iteration starts with an empty array. `T a[] = {x, y};` has the list's length. `T a[n];` has length `n` (rounded down), `n` uniform. An `n` that rounds down to 0 gives an empty array; a negative `n` or one over the maximum length is the run-time error "Bad length" or "Limit", once per shader, and gives an empty array. A constant `T a[0]` or `T a[-1]` stays a compile error. The initialisers `{0}` and `{a, b, ...}` that fill a whole declared array of a basic type (3.3 draft, "What's New in RSL", 13.0) are not part of 044 (#411). An array of structs takes a list of constructor calls (section 3.6).
2. Only locals are resizable. `T a[6]` and `T a[2*3]` are fixed. A shader parameter is never resizable, and `name[]` is not accepted for one (the 3.3 draft allows it; #409).
3. The length is uniform and the same for every point, whatever the storage of the elements.
4. The length changes only through `resize`, `push`, `pop` and whole-array assignment. Section 7 says where they are refused.
5. A function formal `T v[]` takes a fixed or a resizable array of element type `T`. An `output T v[]` that the function resizes needs a
   resizable actual, checked when the call is compiled. A formal `T v[3]` takes a fixed array. Arrays are passed by reference: when one
   array is the actual of two formals of one call and one of them resizes it, both formals see the change.
6. An array of one storage passed to a formal of the other is copied (input formals only, uniform to varying).
7. A resizable array of structs has one length for all members. Elements it gains by `resize`, and the elements of `S a[n]`, start at the
   struct's defaults; `push` appends the value it is given. Elements of a basic type start at zero, or "" (maintainer, 2026-12-21).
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
not equal; arrays of equal length are equal when every element is. Since GitHub #405 a whole-array comparison means the same at the RSL 1 level (no warning). Every whole-array
comparison runs as one instruction: `acmp` for two fixed arrays, `racmp` when either is resizable, one body for both ([runtime-ops.md](runtime-ops.md)).

`==` and `!=` also take two whole arrays of structs of one type (maintainer, 2026-12-21): different lengths compare not equal; equal
lengths compare element by element, each element member by member (section 3.9). The compiler emits one array comparison per leaf
([runtime-ops.md](runtime-ops.md)).

A whole array is not accepted by any other operator, by `?:`, or as an argument of a builtin other than the six above and, for fixed arrays,
the builtins that take arrays today. Since GitHub #499 this holds at the RSL 1 level too, and also covers compound assignment, `++` and `--`, `return`, user-function arguments
of the wrong shape, casts and constructors, conditions, an index, an initialiser item, `.` and `^` (`DEVNOTES_DETAILS/RSL2_LAYER1.md`).

## 7. Varying regions

A region is varying when some points may run it and others not: the branches of an `if` or `?:` and the body of a `for` or `while`, each
when its condition is not uniform by declaration (a uniform condition is the same for every point); a loop with a uniform condition whose body holds a `break` or `continue` under a varying condition,
from its first statement to its end; the bodies of
`illuminance`, `illuminate`, `solar` and `gather` and its `else` block (the `else` block runs only for the points whose samples missed, so some points run it and others not); and everything a function called from such a region does. The length of an array declared
outside a varying region may not change inside it. An array declared inside the region may: only the points that run the region can see it (M3).
The test compares the depth of varying regions at the declaration with the depth at the call. A formal array has the declaration depth of the
array passed to it, through any chain of calls, and an `extern` array that of the variable it names. An array declared inside a called function counts as declared at the place of the call (maintainer, 2026-12-21): its declaration depth is the depth of varying regions at the call, plus the regions inside the function body that enclose the declaration; the regions the function body enters after the declaration count as usual.  A whole-array assignment to a resizable
array counts as a length change. A loop counter that guards a `push` is declared `uniform`.

## 8. Refused, by name

Class shaders, `public` and `private` members and methods (045); member functions, `this`, inheritance, `::` scope resolution and `private`
in a struct (045, #84); a struct definition inside a class (045); `uniform` or `varying` on a struct variable or formal; struct shader
parameters and outputs; resizable members; a list for a struct variable that is not an array; a struct in a DSO prototype or a whole struct
passed to a DSO operand (#415); a whole struct as a message-passing value or as an argument of any other builtin; operators other than `=`,
`==` and `!=` on a struct; message passing into a resizable array; a resizable array given to a DSO operand or to `spline`; `c ? s : t` on
structs or whole arrays; any layer-1 construct in a function called from a shader parameter's default (an ordinary fixed-array access there
stays unchecked).
