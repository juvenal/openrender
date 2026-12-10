---
title: "Application Note #17 — Converting Shaders to use new Shading Language Features"
weight: 17
sidebar: references
---

Shading Language grew between RISpec 3.1 and 3.2: `vector`, `normal` and `matrix` joined `point` as types, and
`vtransform()`, `ntransform()`, `filterstep()` and many other functions were added. Shaders written before those changes
often still compile, but some compile to something different from what their author meant, and some rely on a compiler
that was less strict about functions and `uniform` values than `oshader` is. This page lists what to check when you bring an older shader, or one
written for another renderer, to openRender's compiler, `oshader`.

## What is standard

Everything on this page is RISpec 3.2 Shading Language, which `oshader` implements. What differs between renderers is how
strict the compiler is and which extra functions it offers. PhotoRealistic RenderMan's compiler had a lint mode that warned
about suspicious uses of the point types; `oshader` has no such mode (`oshader -h` lists its options), so the checks below
are yours to make.

## Start from the source

Compiled shaders do not move between renderers, and `oshader` reads only Shading Language source. Compile each `.sl` file:

```
oshader -I includes myshader.sl
```

The output is named after the shader the file declares (`myshader.rslo`). See
[Compiling shaders](/manual/reference/installing-and-running#compiling-shaders) for the JIT format and the old `.sdr`
extension, which the renderer no longer loads.

## Functions

A function is compiled with the shader that calls it: define it in the same file or bring it in with `#include`. There
is no separate compilation and no linking of function libraries. An include file that is not found is reported
(`Failed to open include file`) and the functions it would have defined then show up as not found; give its directory with
`-I`, or list it in the `SHADERS_INCLUDE` environment variable.

A function that changes one of its parameters must declare that parameter `output`. Without it, `oshader` stops with
`Can not assign to rdonly x`:

```
void scaleit(output float x; float k)
{
    x *= k;
}
```

Older code that modified a parameter as scratch space needs either `output` (when the caller should see the change) or a
local copy.

A function's return type is taken from its first `return` statement. A function that returns a uniform constant early and
a varying value later fails with `Can not assign varying to uniform`; return once, at the end, from a local variable:

```
float pick(float x)
{
    float r = x * s;
    if (x < 0)
        r = 0;
    return r;
}
```

Functions declared inside a shader body can read the shader's variables by declaring them `extern`.

## Points, vectors and normals

`point`, `vector` and `normal` are three types with the same three floats. `oshader` converts freely between them and
does not warn: a direction stored in a `point`, a normal assigned to a `vector` and the reverse all compile. The type still
matters, because it decides how a value is transformed:

| Value | Correct transform | What goes wrong otherwise |
|---|---|---|
| a position | `transform(space, p)` | |
| a direction (`I`, `L`, a reflection) | `vtransform(space, v)` | `transform()` also applies the translation, so a direction moves |
| a surface normal (`N`, `Ng`) | `ntransform(space, n)` | `vtransform()` tilts normals under a non-uniform scale |

`transform()` exists only for points in openRender. Passed a vector or a normal, it treats it as a point and adds the
translation, without any message. This is the most common silent change when porting: search the shader for `transform(`
and check each argument's meaning.
{.warn}

When converting, declare directions as `vector` and normals as `normal`, and the transform you need follows from the type:

```
vector V = normalize(-I);
normal Nf = faceforward(normalize(N), I);
vector R = reflect(-V, Nf);
vector Rw = vtransform("world", R);
normal Nw = ntransform("world", Nf);
```

## Coordinate systems

Global variables arrive in the current space, which is camera space in openRender. A pattern computed from `P` directly
moves when the camera moves. Compute patterns in `"shader"` or `"object"` space instead, with `transform("shader", P)`.

Constants and parameter defaults can name their own space, which the renderer applies when the shader is bound:

```
surface spot(point center = point "shader" (0, 0, 0);
             color tint = color "hsv" (0.6, 0.5, 1))
```

## What each shader type may use

`oshader` checks the light constructs and the built-in functions against the type of the shader they end up in, after the
functions the shader calls have been brought in. A shader that a less strict compiler accepted may stop here:

- `illuminance` belongs in surface and volume shaders, `illuminate` and `solar` in light shaders. Elsewhere the compile
  stops, for instance with `"illuminate" is valid only in light shaders, not in a surface shader`.
- A built-in function that RISpec ties to some shader types is refused in the others:
  `Function "diffuse" is valid only in surface and volume shaders, not in a light shader`.
- A global a shader type does not have is refused where it is read, also inside a function from an `#include` file:
  a displacement shader that calls a helper reading `L` stops with `Variable "L" is not valid in this shader type`. A
  function that the shader never calls is not checked.

Volume shaders may run `illuminance` and the lighting functions, which RISpec 3.2 does not list for them (see
[Application Note #20](/references/pixars-renderman/application-notes/an-20/)). A traced `shadow("raytrace", ...)` in a
surface shader belongs inside `illuminance`: outside it the call has no light to aim at, and `oshader` warns where it can
see such a call (see [Application Note #15](/references/pixars-renderman/application-notes/an-15/#ray-traced-shadows)).

## Uniform and varying

A variable declared `uniform` holds one value for the whole grid. Assigning it anything that varies over the surface (`s`,
`P`, a texture lookup) stops the compile with `Can not assign varying to uniform`. Older shaders that relied on a compiler
quietly promoting such variables need the `uniform` removed.

Keep values that really are constant uniform: loop counters, parameters that never vary, results of `option()` and
`attribute()` queries. A uniform computation runs once per grid instead of once per point.

## Checking the result

- Compile with warnings on (the default) and read them; `-nw` hides them.
- `sloinfo` shows the compiled parameters with their types, storage classes and defaults, so you can compare them with
  what the RIB passes (see [Application Note #14](/references/pixars-renderman/application-notes/an-14/)).
- Render a simple scene with the old and the new shader side by side before you replace one with the other.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-17" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-17" "RISpec 3.3 draft" >}}
