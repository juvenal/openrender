---
title: "RSL 2.0"
sidebar: references
---

After the RenderMan Interface 3.3 draft, Pixar kept extending the Shading Language in PhotoRealistic RenderMan
releases rather than in the specification. Pixar calls the result RSL 2.0. It is a superset of RSL: every RSL 1 shader
is still valid. This page says what RSL 2.0 adds, which of Pixar's documents define it, and where openRender stands.

## What came in which release

Pixar's *RSL Update Guide* lists the additions release by release:

- **PRMan 13.5.** A shader can be a class, with member variables, and methods that take their own parameters. A
  member keeps its value between method calls, so the displacement and surface stages can share state. Co-shaders
  are shader objects that the renderer never runs by itself; other shaders call them. Local arrays can be
  resizable, and a shader parameter is visible everywhere in the shader without an `extern` declaration.
- **PRMan 14.** Struct types. A plugin can also resize a resizable array it receives.
- **PRMan 15.** Structs gain member functions, inheritance (from one or more parent structs) and private members.
  The new `filterregion` type also arrived in this release.

The 3.3 draft predates PRMan 14. It describes resizable arrays but has nothing on RSL structs, so for structs
Pixar's application note *Structs in RSL* (June 2009, revised for PRMan 15) is the primary source.

## Structs in brief

These are the main rules in *Structs in RSL*:

- **Definition.** Every member of a struct is declared with a constant default value. The exception is a nested struct
  member, which takes its default from its own type's definition. A member is uniform unless it is declared
  `varying`. The struct itself has no detail, so a variable of a struct type is never declared `varying`.
- **Where it can be defined.** A definition may appear anywhere a function definition may, including inside a
  function or a class. An identical second definition is ignored.
- **Construction.** Defining a struct also defines a constructor with the same name. Its arguments are name and
  value pairs, in any order, and a member that isn't named keeps its default. The names must be string constants,
  which the compiler checks and turns into member offsets.
- **Member access.** Members are reached with `->`, because `.` is the dot product in RSL.
- **Assignment and calls.** Assignment copies the whole struct, and `==` compares two structs. Structs are passed to
  functions by reference, and an `output` struct parameter is changed in place.
- **Plugins.** A struct reaches a plugin as an `RslStruct`, and an array of structs as an `RslStructArray`. A
  struct named in a plugin prototype must be defined before the shader's `plugin` statement.
- **Member functions and inheritance (PRMan 15).** Member functions are type-checked statically and are not
  virtual. `this` names the current struct, and `Base::name` reaches a member of a parent struct.
- **Limitations.** A struct cannot be a shader parameter or an optional method output. A nested struct member's
  default cannot be overridden where the member is declared. Pixar traces both limits to the `.slo` format having
  no struct constants.
- **Matching definitions.** Shaders that exchange struct values are checked at run time against the struct's
  layout, not its name. Pixar's *RSL 2.0 Shading Guidelines* add that PRMan won't load two shaders with different
  definitions of the same struct, and suggest putting a version number in the struct's name.

## Pixar's documents

Pixar's texts are not reproduced on this site until Pixar grants permission. All the documents below come from the
RenderMan 20 documentation set (PRMan 20.12). They can be read on the
[Bournemouth University mirror](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/shadingLanguage.html):

- *Structs in RSL* (June 2009)
- *Containers, Types, and Variables*, the reference section on types, arrays and structs
- *RSL 2.0 Shading Guidelines* (September 2009)
- *RSL Update Guide*, the changes from PRMan 13 to PRMan 18
- *Shader Objects and Co-shaders* (January 2009)
- *About Shaders and Functions*
- *Appendix: RSL Syntax Summary*. This is the older grammar: it does not show structs or classes.
- *Writing RSL Plugins*
- *PRMan 14 Release Notes* and *PRMan 15.0 Release Notes*

## openRender and RSL 2.0

openRender compiles RSL 1 and the first layer of RSL 2.0, spec 044: structs and resizable arrays. A struct has
members, uniform unless declared varying, with constant defaults; it is built with the constructor `S("m", v)`, its
members are read and written with `->`, and structs can be assigned, compared, passed to functions and returned. An
array can be declared with no length or a starting length and grows and shrinks while the shader runs, through
`arraylength`, `capacity`, `resize`, `reserve`, `push` and `pop`; whole arrays can be assigned and compared. Both work
in every shader type, interpreted and compiled to native code. In a shader that uses them, every array access is
checked: an index out of range, `pop` of an empty array, a length that is invalid or over 4096, or a copy between
arrays of different lengths reports one message for each kind of problem, and the render goes on. Arrays in a plain
RSL 1 shader are not checked yet. Assigning or comparing whole arrays copies or compares every element in an RSL 1
shader too, and assigning a single value to a whole array is an error, as RISpec 3.2 says. How to write shaders with
them is in the manual: [Structs and resizable arrays](/manual/reference/rsl2-structs-and-arrays).

The compiler refuses the rest of RSL 2.0 by name and says which spec will add it (see
[the compiler library](/manual/reference/compiler-library)): class shaders, methods, struct member functions,
inheritance, `this`, `::` and private members are spec 045. Co-shaders and the rest follow in specs 046 and 047, as
the [Roadmap](/roadmap) describes.

RenderMan® is a registered trademark of Pixar.
