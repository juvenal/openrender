---
title: "PRMan 15.0 Release Notes"
draft: true
sidebar: references
weight: 10
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “PRMan 15.0 Release Notes”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/rnotes-15.0.html>, retrieved 20 December 2026.*

*Only the items about the shading language itself are transcribed here: structs, classes, shader objects and co-shaders, methods, types and variables, arrays, RSL plugins and the shader compiler's language rules. Changes to individual built-in functions and to the rest of the renderer are left out; *[…]* marks each place where items were left out, and the table of contents is omitted.*

---

*[…]*

Welcome to version 15 of Pixar's RenderMan. Highlights of this release include the introduction of true volume rendering, member functions and inheritance for RSL structs, support for imager shaders, a new shading pipeline stage - *refinement* - for guiding the renderer's tessellator, as well as support for Disney's new Ptex texture format, which eliminates the need for user-provided parameterization for subdiv and polygon meshes.

*[…]*

### New Features {#new-features}

- **Filter Regions -** The shading language supports a new type - [filterregion](/references/pixars-renderman/rsl-2-pixar/rsl-update-guide/#filter-regions) - for accessing the texture system. A `filterregion` can be created from texture coordinates in a couple different ways, scaled, queried to determine size, and passed to the texture, shadow, environment, ptexture, and gather calls. A `filterregion` acts much like a struct.

*[…]*

- **Struct Inheritance and Member Functions -** RPS 15 introduces [struct member functions and inheritance](/references/pixars-renderman/rsl-2-pixar/rsl-update-guide/#struct-inheritance-and-member-functions) for structs. These two features provide useful mechanisms to aid code factoring and code maintainance.  They also provide a namespace encapsulation for functions that are relevant to a struct.

- **Struct Methods -** Support has been added for struct methods. Structs may also have private data and private functions, specified by the *private* keyword, e.g.::

  ```
  Struct Foo{
    private varying float privateFloat = 0;
    //...
  ```

*[…]*

### Miscellaneous Changes and Bug Fixes {#miscellaneous-changes-and-bug-fixes}

#### RSL 2.0 {#rsl-2-0}

- There have been improvements in grid combining for shader objects.

- Using `getvar` in the construct from a variable that is constant string type to another of identical type now behaves as expected.

- The "`surface`" variable was ill-defined in `construct()` and is now correctly "`null`". This bug could lead to sporadic crashes.

*[…]*

### Changes in 15.1 {#changes-in-15-1}

#### New Features {#id1}

- There is a new variable, of type *shader*, available to the user: `displacement`. Analogous to `surface`, `displacement` refers to whatever is bound to the displacement slot via `RiDisplacement`.

*[…]*

#### Miscellaneous Changes and Bug Fixes {#id3}

- Fixed a bug that prevented `construct` from running on all but the first frame during multi-frame renders.

*[…]*

- Improved struct member function typechecking such that a private member function can be defined with the same name as a public one. Errors are reported only if the type-matching function is private.

*[…]*

- Fixed a bug in grid combining of shaders that have shader-typed member variables.

*[…]*

- Co-shaders can now emit array AOVs.

*[…]*

### Changes in 15.2 {#changes-in-15-2}

#### New Features {#id4}

- "`w`" is now an allowed variable in the shading language. Existing shaders that declare a local variable `w` continue to work.

*[…]*

#### Bug Fixes {#bug-fixes}

- Fixed a bug that could cause compiler errors for types with underbars (`_`) in the type name (e.g. `_struct`).

- Co-shader handle overrides now behave as expected.

- A bug that caused derived referenced shaders that were not in the direct co-shader list to overwrite the list of co-shaders has been fixed.

*[…]*

- Fixed a bug in which local varying length arrays of structs that did not have a default initializer were being constructed with a default length of 1, rather than 0.

*[…]*

### Changes in 15.3 {#changes-in-15-3}

#### Bug Fixes {#id6}

- Copying a resizable array to another with a different capacity now behaves as expected.

*[…]*

### Known Issues {#known-issues}

- Filterregions do not support the Lagrangian filter.

*[…]*
