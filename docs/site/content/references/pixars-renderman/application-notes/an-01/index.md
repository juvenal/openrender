---
title: "Application Note #1 — A Brief Introduction to The RenderMan Interface"
weight: 1
sidebar: references
---

The RenderMan Interface is the set of calls a modeling program uses to describe a scene to a renderer: the camera, the
lights, the surfaces and what they are made of. openRender implements it as RenderMan Interface Specification 3.2
defines it (see [RISpec](/references/renderman-rispec) for what is and is not covered). This page is a short tour
of the interface as openRender presents it.

## Two bindings, one interface

Every request has two forms that do the same thing:

- **C.** A function in `ri.h`, for example `RiSphere()`. A program that links openRender's library calls it directly.
- **RIB.** A line of text in a RIB file, for example `Sphere`. `orender` reads RIB files.

```
RiTranslate(0, 0, 5);    /* C */
Translate 0 0 5          # RIB
```

A C program can also write RIB instead of rendering: `RiBegin()` with a file name sends every call to that file (see
[Application Note #4](/references/pixars-renderman/application-notes/an-04/)). The structure of the calls is the same in
both bindings, so this page shows whichever is shorter.

## Parameter lists

Many calls end in a parameter list: pairs of a name and a value. In C the list is a variable argument list that ends with
`RI_NULL`, and each value is passed by address, even a single number:

```
RtFloat intensity = 20;
RtPoint from = {-2, 2, -2};
RiLightSource("pointlight", "float intensity", &intensity, "point from", from, RI_NULL);
```

Every such call also has a `V` form (`RiLightSourceV`, `RiSurfaceV`, ...) that takes the count, an array of names and an
array of value pointers instead, for programs that build the list at run time.

A name tells the renderer how many values to read and of what type. It can be declared once with `RiDeclare`
(`Declare` in RIB), or carry its type in place, as `"float intensity"` above. openRender predeclares the standard
geometric variables (`P`, `N`, `Cs`, `Os`, `st`, `Pw`, `width`, ...) and the names of its own options and attributes.
The parameters of a `Surface`, `LightSource`, `Displacement` or other shader statement are matched against the shader's
own parameter list, so a RIB file can name them without declaring them. Writing the type in place is never wrong and
always portable. [Application Note #7](/references/pixars-renderman/application-notes/an-07/) lists the reserved names.

## Shaders

How a surface looks, how a light emits and what a displacement does are programs in the RenderMan Shading Language.
openRender compiles them with `oshader`: into `.rslo` files, which the renderer interprets, or, with `oshader --jit`, into
`.slo` files of LLVM bitcode that it compiles to native code when it loads them. A `Surface "plastic"` statement finds
`plastic.rslo` or `plastic.slo` on the shader search path. See
[Compiling shaders](/manual/reference/installing-and-running#compiling-shaders) and the
[shader library](/manual/reference/shader-library).

## The graphics state

The renderer keeps a current state that each call reads or changes:

- **Options** describe the whole image: resolution, camera projection, pixel samples, the hider, the output. They are
  set before `WorldBegin` and fixed for the frame from then on.
- **Attributes** describe the objects that follow: colour, shaders, shading rate, sides. `AttributeBegin` saves them and
  `AttributeEnd` brings them back, so a change made between the two affects only the objects declared there.
- **The current transformation** places the objects that follow. `TransformBegin`/`TransformEnd` save and restore it on
  its own; `AttributeBegin`/`AttributeEnd` save it together with the attributes.

`FrameBegin`/`FrameEnd` group the options of one image, and `WorldBegin`/`WorldEnd` hold the scene itself: the image is
rendered at `WorldEnd`.

## Coordinate systems and the camera

The transformation in force at `WorldBegin` is the camera's: it takes world coordinates to camera coordinates, and the
renderer records it as the `"world"` coordinate system. The camera looks down its positive z axis, with x to the right
and y up. Every transformation after `WorldBegin` places objects in the world. A light, a shader or `CoordinateSystem`
can name the systems `"camera"`, `"world"`, `"object"` and `"shader"`, and any system the scene names with
`CoordinateSystem`. [Application Note #10](/references/pixars-renderman/application-notes/an-10/) describes the camera
and the projection in detail.

## When the scene says nothing

openRender fills in what a scene leaves out, as the specification asks:

| Left out | What openRender uses |
|---|---|
| `Projection` | orthographic: a scene that expects perspective comes out flat, and the screen window (2 units high) decides how much of it is seen |
| `Format` | 640 by 480, square pixels |
| `Display` | the file `ri.tif`, RGBA, through the `file` driver |
| `Surface` | `defaultsurface`, which shades by the angle between the surface and the view and needs no light |
| `LightSource` | `defaultlight`, which emits nothing |
| `PixelSamples`, `PixelFilter` | 2 by 2 samples, a Catmull-Rom filter 2 pixels wide |

{.warn}
The orthographic default catches most hand-written scenes. Put `Projection "perspective" "fov" [...]` before the camera
transformation.

## A first program

This C program renders a lit sphere into `sphere.tif`:

```
#include <ri.h>

int main(void)
{
    RtFloat fov = 40;
    RtFloat intensity = 20;
    RtPoint from = {-2, 2, -2};

    RiBegin(RI_NULL);                          /* render, do not write RIB */
        RiFormat(320, 240, 1);
        RiDisplay("sphere.tif", RI_FILE, RI_RGBA, RI_NULL);
        RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
        RiTranslate(0, 0, 5);
        RiWorldBegin();
            RiLightSource("pointlight", "float intensity", &intensity, "point from", from, RI_NULL);
            RiSurface("plastic", RI_NULL);
            RiSphere(1, -1, 1, 360, RI_NULL);
        RiWorldEnd();
    RiEnd();
    return 0;
}
```

The same scene in RIB, which `orender sphere.rib` renders:

```
Format 320 240 1
Display "sphere.tif" "file" "rgba"
Projection "perspective" "fov" [40]
Translate 0 0 5
WorldBegin
    LightSource "pointlight" 1 "float intensity" [20] "point from" [-2 2 -2]
    Surface "plastic"
    Sphere 1 -1 1 360
WorldEnd
```

In RIB a light carries a number that later `Illuminate` statements refer to; in C, `RiLightSource()` returns a handle
instead. To build the program against an installed openRender, see
[Application Note #4](/references/pixars-renderman/application-notes/an-04/#linking-a-program).

## Where to go next

- [Application Note #8](/references/pixars-renderman/application-notes/an-08/): every call openRender implements, with
  its status.
- [Application Note #9](/references/pixars-renderman/application-notes/an-09/): the options and attributes.
- [Basics, running openRender](/manual/tutorials/basics-running-openrender) and the other tutorials.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-01" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-01" "RISpec 3.3 draft" >}}
