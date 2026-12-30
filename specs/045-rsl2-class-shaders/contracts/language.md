# Contract: the language of layer 2

RSL 2.0 level only (`-std=auto` detects it, `-std=rsl2` forces it). At the RSL 1 level `class` is an identifier and none of this parses. `.` is always the dot product; `->` selects a member and
calls a member function (044).

## Grammar (informal; the real rules are in `rslo.y`)

```text
shader            : shader-type IDENT ( parameters ) block           // classic, unchanged
                  | class IDENT ( parameters ) { class-body }
class-body        : { member-decl | function-def | method-def | struct-def | ; }
member-decl       : [ public | private ] [ constant | uniform | varying ] type declarators ;
method-def        : public return-type IDENT ( formals ) block       // pipeline methods and user methods
function-def      : [ private ] return-type IDENT ( formals ) block
struct-def        : struct IDENT [ : base { , base } ] { data-members { [ private ] member-function } } [ ; ]
```

`public` before a member or a method; no keyword and `private` mean the same in a class. In a struct a member is public unless `private` stands before it (Q8). A parameter list has the
types and defaults of a classic shader's; a struct is not a parameter (044).

## Kinds and signatures (FR-002, FR-003)

| Method | Signature | Kind |
|---|---|---|
| `construct()` | no parameters, no value | any |
| `begin()` | no parameters, no value | any |
| `displacement` | `(output point P; output normal N)` and optionally `output vector dPdtime` | displacement; part of a surface when the class has surface methods |
| `opacity` | `(output color Oi)` | surface |
| `surface` | `(output color Ci, Oi)` | surface |
| `prelighting`, `lighting`, `postlighting` | `(output color Ci, Oi)` | surface |
| `light` | `(output vector L; output color Cl)` | light |
| `volume` | `(output color Ci, Oi)` | volume |
| `imager` | `(output varying color Ci; output varying color Oi)` | imager |

A pipeline method is `public`, appears once, and `surface` excludes `prelighting`, `lighting` and `postlighting`. `diffuselighting` and `specularlighting`: refused (047). A class with no pipeline
method: refused (046). A class that mixes kinds: one error naming both methods.

## Scope and names

- Members, parameters, functions and methods of the class are in scope by their bare names in every method and function of the class, with no `extern`. `this->m` and `this->f(...)` mean `m` and `f(...)`.
- Inside a class `Ci` and `Oi` (and `L` and `Cl` in a light method) are not globals: naming one outside the output parameters of the method that declares it is an error. Every other global of the
  kind reads as in a classic shader. `L`, `Cl` and `Ol` inside an `illuminance`, `illuminate` or `solar` block are the block's (spec 059).
- A struct definition in a class body is visible to the class and not outside it. Its name may shadow a global struct name for the class only.
- A member named like a parameter, a global or another member in the same scope is an error naming both.

## Members (FR-008 to FR-010)

Basic types, fixed arrays, structs, arrays of structs, resizable arrays and resizable arrays of structs (044's limits: a resizable length is uniform, at most 4,096). A storage word `constant`,
`uniform` or `varying`; unqualified members follow the local default of the type. An initialiser is a constant expression; a struct member takes its struct's defaults and may not be given an
initialiser at the declaration. A `constant` member is written by its initialiser and `construct()` only; a later write is a compile error. `constant` is a keyword only inside a class body
(`shaders/constant.sl` declares `constant` as an identifier elsewhere and must still compile unchanged).

`public` is allowed on a basic type or a fixed array of one only (FR-014); a `public` struct, resizable or array-of-struct member is an error.

## State of a member (FR-009)

Each shading call starts from the snapshot after `construct()`, except that every non-`constant` `uniform` and `varying` member that has an initialiser starts at that initialiser (Q23: `uniform float k = 1;`
assigned 5 by `construct()` reads 1 in every call). That reset is the prologue of the call's first entry, the head of `begin()`; the compiler synthesises a `begin` entry that holds only the prologue when a class has
initialised members and defines no `begin()`. The call then runs the stages and discards what it wrote. `construct()` therefore matters for `constant` members and for members that have no initialiser. A
`varying` member with no initialiser is 0, a string `""`, a struct its defaults, a resizable array empty (a resizable array keeps no data from `construct()`, Q24, D33; one with an initialiser starts as its items).
A member's initialiser is a constant (D36).

## Struct member functions, `this`, `private` (FR-018 to FR-021, tier P2)

```text
struct S { float a; private float b; float get() { return a + b; }  void set(float x) { this->a = x; }  private float helper() { ... } };
S s; s->set(2); float g = s->get();
```

- A member function follows the data members. Inside it, members are bare names and `this` is the struct as an `output` value (a function can change the struct it is called on, and may pass, return,
  assign or compare `this`).
- The call target is a variable, a variable's member or an element; a function result or constructor value is an error. A member function may take or return structs and arrays; it may not call
  itself, directly or through another.
- `private` hides a member or function from every function that is not a member function of the declaring struct (a derived struct, the containing class and free functions included). A private and a
  public function may share a name with different parameter lists; the error arises only when the call resolves to the private one.

## Inheritance and `::` (FR-022 to FR-024, tier P3)

```text
struct D : B1, B2 { float own; };
```

Members of the bases come first in the order listed, then `D`'s; a derived member hides a base member; an unqualified name that two bases define and `D` does not is an error naming both; a base is
defined before use and appears once in the whole ancestry (no diamonds). `B::m`, `v->B::m`, `v->B::f(args)`, `v->B` (the base part as a value of type `B`), `::f(args)` (the global function, not a
member function of the same name). There is no implicit conversion from a derived value to a base type in an assignment, argument or return. `D("m", v, "B::n", w, "B", B(...))`: a constructor takes bare
names, qualified names and a whole base. Assignment, `==` and `!=` act on every member of every base.

## Refused by name (later specs)

A class with only user methods, optional (defaulted) method parameters, `this` as a value in a class, `caller`, `shader` values and `->` on them, `getshader` and the other co-shader builtins
(046); `diffuselighting`, `specularlighting` (047); a struct as a parameter (#415); `reference` parameters and `Pattern` for a class (046 or later).

## Whole arrays (GitHub #499, merged on master after the plan)

Spec 044's contract (section 6) and `DEVNOTES_DETAILS/RSL2_LAYER1.md` say, since #499, that a whole array is never a single value at either level: allowed are `b = a`, `float b[2] = a;`, `a == b`,
`a != b`, an array given to an array formal and a uniform array given to a varying array formal, and the builtins that take arrays; every other use is a compile error (`a whole array cannot be used with "<what>"`).
This layer follows it unchanged: a class member array and a member array of a struct are arrays like any other; a struct member function takes and returns arrays only through array formals (a function
that returns a value cannot `return a` for an array `a`); `this->arr` is the array; a message-passing builtin reads a `public` fixed-array member as it reads an array parameter. The probes and
twins of this spec are written to those rules, and a probe that needs a refused form is a malformed-corpus entry, not a runtime probe.
