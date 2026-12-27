# RSL 2.0 structs: what Pixar defined

Reference for spec 044 (RSL 2.0 layer 1, structs and resizable arrays, GitHub #83). It records what Pixar's own
documents define about RSL structs, which release brought each part, and what they leave undefined. Everything here is
openRender's summary. Pixar's texts are not in this repository, apart from the documentation site's unpublished drafts.

What spec 044 decided and built from it, the rules of the language as openRender compiles it, the limits and the formats are in
`DEVNOTES_DETAILS/RSL2_LAYER1.md`; this page stays the record of Pixar's side.

## Sources

Pixar's documents on RSL 2.0 were taken from the RenderMan 20 documentation set (PRMan 20.12), on the Bournemouth
University mirror, on 20 December 2026. They are the RenderMan 20 revisions, not the 2009 originals: Pixar updated some
of them later, for example *Structs in RSL* gained its PRMan 15 section.

| Document | Dated | What it gives for structs |
|---|---|---|
| *Structs in RSL* (application note) | June 2009 | The definition: syntax, detail, construction, selection, passing, plugins, limitations, member functions, inheritance |
| *Containers, Types, and Variables* | none | A short struct section in the type reference; the resizable-array rules |
| *RSL 2.0 Shading Guidelines* | September 2009 | Usage: structs in variable-length arrays to control lifetime, struct versioning, struct member functions |
| *RSL Update Guide* | none | Which release brought each feature, PRMan 13 to 18 |
| *Shader Objects and Co-shaders* | January 2009 | Classes, member variables, methods, co-shaders: the context structs live in |
| *PRMan 14 Release Notes*, *PRMan 15.0 Release Notes* | none | The announcements, and struct fixes in 14.1 to 14.4 and 15.1 to 15.3 |
| *Appendix: RSL Syntax Summary* | none | The RSL grammar. It has no struct, class or method rules |
| *About Shaders and Functions*, *Writing RSL Plugins* | none | Background. Neither defines anything about structs |

The RenderMan Interface 3.3 draft has resizable arrays (PRMan 13.5), but no RSL structs.

## Chronology

- **PRMan 13.5.** Class shaders, member variables, methods, co-shaders and resizable local arrays. A shader parameter
  is in scope everywhere without `extern`.
- **PRMan 14.** Structs: user-defined aggregates with uniform and varying members, arrays and nested structs, passed by
  reference, and usable in plugins (`RslStruct`, `RslStructArray`). Plugins can resize resizable arrays.
- **PRMan 15.** Struct member functions, `this`, inheritance from one or more structs, scope resolution (`Base::name`,
  `::global`), and private data and functions. 15.1 lets a private member function share its name with a public one.
  The error is reported only when the matching overload is private.

## The rules, in brief

- **Definition.** Each member is declared with a constant default; a constant expression such as `N+1` is allowed.
  A nested struct member takes its default from its own definition. The closing semicolon is optional. A definition
  may appear wherever a function definition may, including inside a class or a function, with the usual scoping. An
  identical repeated definition is ignored.
- **Detail.** A member is uniform unless declared `varying`. A struct has no detail of its own, so `varying T x;` is
  an error.
- **Construction.** Every struct variable is initialised. `T("m", v, ...)` takes name and value pairs in any order.
  Names must be string constants, which are type-checked and compiled to offsets, and an unnamed member keeps its
  default. A struct array is initialised from the defaults or from an initialiser list. A single element in that list
  fills the whole array. The type name is taken by the constructor and cannot also name a function, but a variable
  may still use it.
- **Selection.** `a->m` binds tighter than any infix operator, because `.` is the dot product. A member can be the
  target of an assignment and can be passed as an output argument.
- **Passing and operators.** Structs are passed by reference, and an `output` struct parameter is changed in place.
  A returned struct is copied unless the `return` calls the constructor directly. Assignment copies the struct, and
  `==` compares two structs.
- **Separate compilation.** At run time, struct values exchanged between shaders are checked against their layout, not
  their name. PRMan refuses to load two shaders whose definitions of one struct name differ, even when neither shader
  exchanges it, hence the guidelines' advice to put a version number in the struct name.
- **Plugins.** A struct named in a plugin prototype must be defined before the `plugin` statement. `RslStruct` gives
  per-member `RslArg`s, and `GetName` and `GetNumMembers` let a plugin check the struct it receives.
- **Member functions (PRMan 15).** Members are in scope without a prefix. `this` has the type `output T`. Calls are
  type-checked statically, can be inlined, and are never virtual.
- **Inheritance (PRMan 15).** `struct D : B1, B2 { ... }`. A derived member hides a base member of the same name, and
  `B::m` or `d->B::f()` reaches the hidden one. `d->B` yields the base part, and `::f()` calls a global function. A
  constructor can take a base member by its bare name (`"m"`), by its qualified name (`"B::m"`), or the whole base as
  one value (`"B", B(...)`).

## Limitations Pixar states

These are still stated in the RenderMan 20 text:

- A struct cannot be a shader parameter. It can be a local variable, a class member, or a function or method parameter.
- A nested struct member's default cannot be overridden where the member is declared, inside a struct or a class.
  Pixar's workaround is to assign it in `construct()` or `begin()`.
- A struct cannot be an optional method output parameter.

Pixar gives the `.slo` format's lack of struct constants as the reason for the second and third.

## What Pixar leaves undefined

Spec 044 decided these itself (the answers are in `DEVNOTES_DETAILS/RSL2_LAYER1.md`, decisions S1 to S13):

- **Grammar.** The syntax summary has no struct grammar, so the struct rules exist only in prose and examples.
- **Recursion.** Whether a struct can contain itself, directly or through another struct.
- **Inheritance edge cases.** Whether `B` may be a base along two paths, what happens when two bases define the same
  name and the code doesn't qualify it, and whether a derived struct can see a base's private members.
- **Base and derived values.** Whether a derived value converts to its base type in an assignment or an argument.
  Pixar shows only `d->B`.
- **Equality.** What `==` means for varying members: whether it compares per point or gives one uniform answer.
- **Representation.** How structs are laid out in memory, in the `.slo` file and across the plugin boundary.
- **Resizable struct arrays.** These are shown only in examples. The guidelines use a private class member
  `T m[] = {}`, and 15.2 fixed local varying-length struct arrays that have no initialiser (their length is 0). No rule
  is stated.
- **Private members.** Whether `private` applies to data members as well as functions, and where each can be seen. The
  15.0 notes and the guidelines' examples use it on both, but no rule is written down.
