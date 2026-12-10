---
title: "Application Note #22 — Class Specifiers for Primitive Variables"
weight: 22
sidebar: references
---

A primitive variable is a value attached to a piece of geometry in its parameter list: a colour `Cs`, texture coordinates `st`, or any value a shader reads as a parameter. Its class says how many values the list must hold and how the renderer spreads them over the surface. openRender knows the five classes of the RenderMan Interface Specification 3.2: `constant`, `uniform`, `varying`, `vertex` and `facevarying`. This page says how openRender counts and interpolates each one, and where it departs from the specification.

## The five classes

| Class | Values in the list | Across the surface |
|---|---|---|
| `constant` | exactly 1 for the whole primitive | the same everywhere |
| `uniform` | 1 per face (per patch, per curve) | the same over each face |
| `varying` | 1 per corner of the parametric grid | interpolated linearly in u and v |
| `vertex` | 1 per control point, as many as `P` | interpolated like the position, with the primitive's own basis |
| `facevarying` | 1 per corner of each face | interpolated linearly, but a vertex shared by two faces can carry a different value in each |

The parser counts the values of each class in the list and rejects the primitive if a count is wrong, with an error that names the class ("Unexpected number of vertices", "of varyings", "of facevaryings", "of uniforms"). A `constant` variable must hold exactly one value.

The counts it expects per primitive:

| Primitive | `uniform` | `varying` | `vertex` | `facevarying` |
|---|---|---|---|---|
| `Polygon` | 1 | number of points | number of points | number of points |
| `PointsPolygons`, `SubdivisionMesh` | number of faces | number of points | number of points | sum of `nvertices` |
| `Patch` | 1 | 4 | 4 or 16 | 4 |
| `PatchMesh` | number of patches | grid corners (depends on wrap and step) | number of control points | 4 per patch |
| `NuPatch` | number of segments | (nu − uorder + 2) × (nv − vorder + 2) | nu × nv | 4 per segment |
| quadrics (`Sphere`, `Cylinder`, ...) | 1 | 4 | 4 | 4 |
| `Curves` | number of curves | depends on the basis and wrap | number of control points | as `vertex` |
| `Points` | 1 | number of points | number of points | number of points |
| `Blobby` | 1 | number of leaves | number of leaves | number of leaves |

Two classes collapse on some primitives. A polygon has no basis, so its `varying` data is handled as `vertex` data; a quadric has no control points, so its `vertex` data is handled as `varying` data, four values at the corners of its (u, v) range.

## Declaring the class

A variable gets its class from `Declare`, from an inline declaration in the parameter list, or from the renderer's own table of standard variables:

```
Declare "density" "varying float"
PointsPolygons [4 4] [0 1 4 3  1 2 5 4]
    "P" [0 0 0  1 0 0  2 0 0  0 1 0  1 1 0  2 1 0]
    "uniform color Cs" [1 0 0  0 0 1]
    "density" [0 0.5 1  0 0.5 1]
```

Here `Cs` gets one colour per face, so each face is flat, and `density` one value per point, blended across both faces.

The standard variables come predeclared: `P` is `vertex point`, `N` and `Cs` are `varying`, `s`, `t` and `st` are `varying float`. `"Pz"` and `"Pw"` are read as position data, `"Np"` as the geometric normal. An `st` pair is split into separate `s` and `t` values before the shaders see it.

Always write the class. RISpec 3.2 says that a declaration without a class is `uniform`, but openRender's declaration parser gives it the `vertex` class (GitHub #264).
{.warn}

## Reaching the shader

A primitive variable with the name of a shader parameter sets that parameter for the points of the primitive. In a RIB file the name must be a standard variable, declared with `Declare`, or written with an inline declaration; otherwise the parser rejects the primitive ("Parameter ... is not declared"). A program that calls the C interface may also pass the bare name of a parameter of a bound shader, and the renderer then takes the class the shader declares. A `vertex`, `varying` or `facevarying` value cannot go to a `uniform` shader parameter. The renderer warns ("container mismatches definition") and the parameter keeps its default. A value whose declared type or size differs from the shader parameter's is skipped without a warning.

## Facevarying data on subdivision surfaces

On a `SubdivisionMesh`, how facevarying data is smoothed along the seams between faces is set by tags of its own. See [Facevarying data](/manual/reference/subdivision-surfaces#facevarying-data) on the Subdivision surfaces page.

## Compatibility

All five classes, the predeclared standard variables and inline declarations are part of RISpec 3.2. openRender departs from it in one place: a declaration without a class is `vertex`, where RISpec says `uniform`.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-22" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-22" "RISpec 3.3 draft" >}}
