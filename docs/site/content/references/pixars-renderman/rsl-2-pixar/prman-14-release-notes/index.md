---
title: "PRMan 14 Release Notes"
draft: true
sidebar: references
weight: 9
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “PRMan 14 Release Notes”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/rnotes-14.0.html>, retrieved 20 December 2026.*

*Only the items about the shading language itself are transcribed here: structs, classes, shader objects and co-shaders, methods, types and variables, arrays, RSL plugins and the shader compiler's language rules. Changes to individual built-in functions and to the rest of the renderer are left out; *[…]* marks each place where items were left out, and the table of contents is omitted.*

---

*[…]*

### New Features {#new-features}

- **Structs in RSL** — The RenderMan Shading Language now supports user-defined structures: [structs](/references/pixars-renderman/rsl-2-pixar/structs-in-rsl/). Structs can contain uniform and varying data of any type, including arrays, nested structs, etc. Struct members are operated upon by reference, so introducing structs into existing code has minimal impact on performance.

*[…]*

### Miscellaneous Changes and Bug Fixes {#miscellaneous-changes-and-bug-fixes}

- **RenderMan Shading Language 2.0**

> - Shaders can now be passed as shader parameters. That is, we now allow a string (i.e. a shader handle) to be provided as a value for a parameter of type `"shader"`, enabling layer shaders, light shaders, et al., to access co-shaders as parameters, rather than parsing a co-shader list.
> - There is a new [pre-defined shader object](/references/pixars-renderman/rsl-2-pixar/shader-objects-and-co-shaders/#predefined-shader-objects), *caller*, which provides the shader pointer of the calling shader class. *caller* can be used to inspect the calling coshader or similar.
> - Support for resizable arrays in RSL plugins has been improved, via a new `RslResizer` class. See [What's New in RSL](/references/pixars-renderman/rsl-2-pixar/rsl-update-guide/) for more information.
> - The shading system includes several new diagnostics, which are enabled by a shading debug level option. When enabled, a complete call stack is reported whenever a shading error is encountered. The shading system also detects the use of unitialized shader variables when debugging is enabled. See [What's New in RSL](/references/pixars-renderman/rsl-2-pixar/rsl-update-guide/) f or more information.
> - Uniform values are re-initialized to the default, if one is given prior to `begin()` running (i.e. once per grid). Previously strings could not persist between grids. Provided the shader is recompiled, this means:
>
> > - `constant string foo = "";` will be initialized to the default value once prior to construct.
> > - `constant string foo;` will be initialized to `""` prior to construct. User construct is assumed to set the value to something useful.
> > - `uniform string foo = "";` will be reinitialized to `""` prior to `begin()` running, i.e. at the start of shading on each grid.
> > - `uniform string foo;` retains the previous value. The default is `""`.
>
> - Member variables of type `shader` may be computed in `construct()` and stored for the lifetime of the shader.
> - Varying access in construct is now not legal. Any varying member cannot be accessed during `construct()`.
> - The renderer now provides better guarantees about construct frequency. Note that construct is called on shaders accessed during another shader's construct. See the [User construct() method](/references/pixars-renderman/rsl-2-pixar/shader-objects-and-co-shaders/#user-construct-method) section of the *Shader Objects and Co-Shaders* application note for more information.
> - Ordering for begin() has been improved. As with construct(), begin is called on shaders accessed during another shader's begin. See the [User begin() method](/references/pixars-renderman/rsl-2-pixar/shader-objects-and-co-shaders/#user-begin-method) section of the *Shader Objects and Co-Shaders* application note for more information.
> - Shaders passed via the parameter list do not need to be in scope when the shader binds to a gprim. Please see the [Shaders as parameters](/references/pixars-renderman/rsl-2-pixar/shader-objects-and-co-shaders/#shaders-as-parameters) section of the *Shader Objects and Co-Shaders* application note for more information on what is now supported.
> - The caching of shader definitions has been improved, reducing the renderer's memory footprint. The size of the shader definition cache can be controlled using the `defcache` [shading Option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#shading).
> - String class members are now initialized to the empty string if they're not explicitly initialized, since uninitialized strings can crash the shading system.
> - Multi-level break/continue statements now work even when the loop condition is uniform.
> - An issue that prevented return statements inside uniform loops from operating correctly has been fixed.
> - The RSL `printf` function now produces uniform output if the inputs are all uniform.
> - The compiler now ensures that an array can no longer be assigned to a non-array variable.
> - The predefined shaders `"this"`, `"surface"`, and `"light"` were inadvertently varying, which prevented them from being passed as parameters or copied.
> - Fixed a multithreading bug in the built-in RSL `getshader()` and `getlight()` functions that could arise when looking up undefined shader handles.
> - Fixed a bug that could cause a crash when calling a shader method with the wrong number of arguments.
> - Fixed an array iterator bug involving varying resizable arrays.
> - Fixed a spurious array length warning for long array parameter values in RIB.
> - Fixed a bug involving grid combining and shader definition caching that could potentially cause an inconveniently abrupt cessation of functionality (i.e. a "crash").
> - Fixed a bug involving combined shading for shaders with resizable array member variables.
> - Fixed the RSL `attribute()` and `option()` functions to properly handle arrays of length one and resizable arrays.
> - Several issues related to the allocation of space for method parameter defaults have been resolved.
> - Output parameters are now initialized properly for optional method call outputs.
> - Shaders in shader members now behave as expected.
> - Fixed a bug that could cause shading local memory to grow larger than needed in certain cases where the shaders themselves are larger than the shader defcache allows.
> - Several bugs relating to access of various types of variable sized arrays during construct have been resolved.
> - A bug that prevented uniform integer primitive variables from being bound to equivalent shader float parameters has been fixed.
> - Shaders passed via the parameter list can now have primitive variables bound to their parameters, e.g.:
>
> ```
> Shader "first" "firstHandle" "varying float firstValuesHere" 0
> Shader "second" "secondHandle" "uniform string otherShaderReference" "firstHandle"
>
> Polygon "P" [...] "varying float firstValuesHere" [....]
> ```
>
> - Resizing an array now initializes the new elements with the default values.
> - The renderer's use of an opacity method (if provided) has been optimized, and will no longer be run unnecessarily early in cases without displacement.
> - `construct()` is now fully lazy. That is to say: no coshader will be constructed until either a) such time as `getshader()`, `getshaders()`, `getlight()`, or `getlights()` is about to return it, or b) we require the construction of a shader, and another is referenced by that shader's parameter list. This should greatly reduce memory consumption in cases where there are many many coshaders available at any given time.
> - `arraylength()` on a variable length array shader parameter now correctly returns `0`, rather than `-1`, when it is not bound in RIB.
> - The `sloinfo` and `slo` library support shaders with parameters of type `shader`.
> - Method calls in `construct()` with no return value are no longer considered to be in violation of the *no varying access in construct* rule.
> - Varying arrays may be resized in construct, but the elements of the array are not accessible.
> - The `surface` variable is available and valid during the displacement portion of the shading pipeline.

*[…]*

### Deprecated {#deprecated}

- Shader plugins should not retain pointers to string arguments. Doing so has always been risky, but in the past it has worked when the strings involved are constants. That is no longer true, because pointers to string constants in shaders might now become dangling when the shader is unloaded from the shader definition cache. Such problems can be diagnosed by setting the `defcache` [shading Option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#shading) to a large value to prevent shaders from being unloaded.

- Calling lights from a displacement shader (or from a displacement or opacity method) is now deprecated. Doing so is risky because the state of lights (i.e. their output parameters and member variables) is not preserved when lights are called prior to surface shading.

*[…]*

### Changes in 14.1 {#changes-in-14-1}

#### Enhancements {#enhancements}

- RslPlugins can now have uniform return detail with varying function arguments.

- The lazy begin/construct mechanism has been improved.

*[…]*

#### Bug Fixes {#bug-fixes}

- A bug where calling a light method (or other method) via standard, non-method call machinery (e.g. an illuminance loop) would produce incorrect shading results in the calling shader if the method had optional outputs has been fixed.

- A bug in which opacity would (incorrrectly) be called before a surface shader's `begin()` method when the surface shader and displacement shader were separate objects has been fixed.

*[…]*

- Fixed instance-reuse where a shader with directly-referred-to shader instances would be reused due to identical parameters, even though the referred-to shaders could be wrong.

*[…]*

### Changes in 14.2 {#changes-in-14-2}

#### Bug Fixes {#id5}

- A bug with arrays of unspecified length in shader args has been fixed.

- A bug with accessing elements of struct arrays has been fixed.

*[…]*

- A bug related to variable length arrays in shader members that could result in grids being combined erroneously has been fixed.

*[…]*

### Changes in 14.4 {#changes-in-14-4}

#### Enhancements {#id8}

- RSL 2.0 now allows empty class member statements.

*[…]*

#### Bug Fixes {#id9}

- Issues with undefined types in structs have been resolved.

- A bug that could cause empty structs to crash has been fixed.

- A bug related to structs and user defined functions and structs that could lead to a crash has been fixed.

- `ambient()`, `diffuse()`, and `specular()` no longer attempt to call lights with nonstandard method signatures or signatures that include more than `L` and `Cl` as required arguments.

*[…]*

- Shade object constructors are now run once per frame.  Previously a constructor would be run once per render invocation, which would lead to member variables set in the constructor persisting across frames.

*[…]*
