---
title: "Application Note #12 — Using Displacement Shaders"
weight: 12
sidebar: references
---

A displacement shader changes the shape of a surface after it has been diced and before it is shaded: it moves the
position `P` and gives a new normal `N`. A shader that only changes `N` is a bump shader: the surface looks rough but its
outline stays smooth. This page shows how both work in openRender, what the renderer needs to know about a shader that
moves the surface, and where openRender differs from what the RenderMan Interface describes.

## What is standard

The `Displacement` request, the `displacement` shader type, the globals `P` and `N` it may change and the function
`calculatenormal()` are part of the RenderMan Interface Specification 3.2. The `displacementbound` attribute is listed by
RISpec 3.2 among the attributes it expects most implementations to offer, with the same names openRender uses. The
`"trace" "displacements"` attribute is openRender's own. See [RISpec 3.2 in openRender](/references/renderman-rispec) for
the rest of the specification.

## Writing one

The shader below adds a noise pattern to the surface along its normal. It works in one named coordinate system, so the
height of the pattern is measured in that system and not in camera space, where the numbers change with the camera and
with every scale above the object. The file, `lumpy.sl`:

```
displacement lumpy(float amplitude = 0.1;
                   float frequency = 4;
                   string space = "shader")
{
    point Pd = transform(space, P);
    normal Nd = normalize(ntransform(space, N));
    float h = amplitude * (2 * noise(Pd * frequency) - 1);

    Pd += h * vector Nd;
    P = transform(space, "current", Pd);
    N = calculatenormal(P);
}
```

- `P` and `N` arrive in the current (camera) space. `transform()` and `ntransform()` take them into the chosen space, and
  `transform(space, "current", ...)` brings the moved point back.
- `calculatenormal(P)` computes the normal of the moved surface from the neighbouring points of the grid. A shader that
  moves `P` and keeps the old `N` shades the new shape with the old shape's normals.
- The pattern lies between `-amplitude` and `+amplitude`, so `amplitude` is also the largest distance the surface moves.

The bump version computes the same moved point but assigns only the normal; `P` is never written. The file,
`lumpybump.sl`:

```
displacement lumpybump(float amplitude = 0.1;
                       float frequency = 4;
                       string space = "shader")
{
    point Pd = transform(space, P);
    normal Nd = normalize(ntransform(space, N));
    float h = amplitude * (2 * noise(Pd * frequency) - 1);

    Pd += h * vector Nd;
    N = calculatenormal(transform(space, "current", Pd));
}
```

The shipped `dented` shader is a bump shader of this kind: it computes a displaced point but only uses it to set `N`.

openRender runs the displacement shader on a grid's points before the surface shader runs on them. Displacement detail is
therefore limited by how finely the surface is diced: `ShadingRate` sets that, and a pattern finer than the micropolygons
is lost or aliased.

## Telling the renderer how far the surface moves

The reyes and zbuffer hiders sort every object into buckets by its bounding box before it is diced and displaced. If a
shader pushes part of the surface outside that box, the part can land in a bucket that has already been finished, and it
is not drawn. Declare how far the shader may move the surface:

```
Attribute "displacementbound" "float sphere" [0.15] "string coordinatesystem" ["shader"]
Displacement "lumpy" "float amplitude" [0.15] "float frequency" [3]
```

openRender grows the object's bound by that amount on every side. Both parameters are in
[Attributes, Dicing](/manual/reference/attributes#dicing).

- Give the bound in the same coordinate system the shader measures its height in, as above. The renderer then converts it
  to camera space for you.
- Without `"coordinatesystem"`, openRender uses the number as a distance in camera space. RISpec 3.2 gives `"object"` as
  the default space instead. The two agree only when the object is not scaled between its own space and the camera's.
- A bound larger than needed is safe but costs time: the object is handled in buckets it does not cover.
- openRender does not warn when a shader moves the surface farther than the bound. The symptom is a missing piece of the
  object along the edges of buckets.
- A bump shader needs no bound.

In the current code the conversion from `"coordinatesystem"` is not applied everywhere: the first object that computes its
bound converts the number, later objects that share the same attributes use it as a camera-space distance, and so does the
dicer's own test of the pieces it splits. When the object is scaled between that coordinate system and the camera, make the
number large enough in camera units as well. Use `"shader"` (the coordinate system in effect when the object is declared)
rather than `"object"`: for this attribute the renderer currently resolves `"object"` to camera space.
{.warn}

![Three spheres with the same noise pattern. Left: a bump; the outline stays round. Middle: real displacement with a bound; the outline is lumpy. Right: the same displacement with no bound, which renders the same in this scene; give a bound anyway, because without one nothing keeps a piece pushed outside the sphere's own box from being cut.](displacement.png)

The image comes from a scene with the two shaders above, `displacement.rib`:

```
Option "searchpath" "string shader" [".:&"]
Format 480 200 1
PixelSamples 4 4
Display "displacement.tif" "file" "rgb"
Projection "perspective" "fov" 30
Translate 0 0 9
WorldBegin
  LightSource "ambientlight" 1 "float intensity" [0.15]
  LightSource "distantlight" 2 "point from" [-2 3 -4] "point to" [0 0 0] "float intensity" [1]
  Surface "plastic"
  Color [0.85 0.8 0.7]
  AttributeBegin
    Translate -2.6 0 0
    Displacement "lumpybump" "float amplitude" [0.15] "float frequency" [3]
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    Attribute "displacementbound" "float sphere" [0.15] "string coordinatesystem" ["shader"]
    Displacement "lumpy" "float amplitude" [0.15] "float frequency" [3]
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    Translate 2.6 0 0
    Displacement "lumpy" "float amplitude" [0.15] "float frequency" [3]
    Sphere 1 -1 1 360
  AttributeEnd
WorldEnd
```

Compile the shaders first with `oshader lumpy.sl lumpybump.sl`, in the directory the scene is rendered from.

## Displacement and ray tracing

Rays see displaced surfaces too. Displacement is on for ray tracing by default (`"trace" "int displacements"`, see
[Attributes, Ray tracing](/manual/reference/attributes#ray-tracing)). With it on, the ray tracer dices a displaced object
finely enough to follow the displaced shape, which costs memory and time; with it off, reflections, refractions and
ray-traced shadows see the undisplaced surface. Turn it off for objects whose displacement is too small to matter in what
the rays show.

## Reading the bound from a shader

`attribute("displacementbound:sphere", value)` and `attribute("displacementbound:coordinatesystem", name)` return the two
values as they were given in the RIB. RISpec 3.2 describes the first as the bound converted to camera space and the second
as always `"camera"`; openRender does not convert them.

## Summary

| Task | In openRender |
|---|---|
| Move the surface | assign `P` in a `displacement` shader, then `N = calculatenormal(P)` |
| Bump only | assign `N` only; no bound needed |
| Keep displaced parts | `Attribute "displacementbound" "float sphere" [d] "string coordinatesystem" [space]` |
| Finer displacement detail | a smaller `ShadingRate` |
| Rays ignore the displacement | `Attribute "trace" "int displacements" [0]` |

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-12" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-12" "RISpec 3.3 draft" >}}
