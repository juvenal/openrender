---
title: "Application Note #29 — Fractional Matte Objects"
weight: 29
sidebar: references
---

A matte object is a stand-in for something that will be composited in later, a live-action actor or a set piece: it hides what lies behind it, but it leaves a hole in the image instead of drawing itself. `Matte 1` makes the primitives that follow matte objects, and `Matte 0` makes them ordinary again; like every attribute, the setting ends with its `AttributeEnd`.

The RenderMan Interface Specification 3.2 says a matte object is not shaded and is fully opaque. openRender goes further on the reyes and raytrace hiders: it shades a matte object and uses its opacity, so a partly transparent matte hides only part of what is behind it. This page describes that behaviour.

## What a matte object does

The surface shader of a matte object runs, but only the opacity `Oi` it leaves counts; its colour is discarded. When the reyes or raytrace hider composites the surfaces seen through a pixel sample, from front to back, a matte surface:

- adds no colour and no alpha of its own;
- scales everything behind it, colour and alpha, by one minus its opacity, channel by channel.

So a matte with opacity 1 cuts a hole: the pixel has no colour and alpha 0 there. A matte with opacity 0.5 lets half of what is behind it through, so the background shows at half strength and the alpha drops by half. Anything in front of the matte is untouched.

A matte object written with `Opacity [0.5 0.5 0.5]` and a shader that copies `Os` to `Oi`, such as `constant` or `matte`, therefore makes a half-transparent hole. A shader that computes its own opacity, a texture's alpha for instance, gives a hole shaped by that opacity.

## Arbitrary output variables

By default a matte object also holds out every arbitrary output variable, as it does the colour. `DisplayChannel "..." "int matte" [0]` lets the matte object's own value show in that channel instead. See [Application Note #24](/references/pixars-renderman/application-notes/an-24#displaychannel).

## Hiders

| Hider | Matte objects |
|---|---|
| reyes | fractional, as above |
| raytrace | fractional, as above |
| zbuffer | a full hole, whatever the opacity |

The reyes and raytrace hiders share one compositor, so a matte object gives the same result on both. The zbuffer hider keeps only the nearest surface of each sample and ignores opacity, so it cannot express a fractional matte. Where a matte object is the nearest surface, the pixel is black with alpha 0, as RISpec 3.2 has it; a nearer ordinary surface hides the hole.

## Example

Three matte spheres, with opacity 1, 0.5 and 0.2 from left to right, stand in front of a lit wall. The image is written as RGB without alpha, so a hole shows as black. The file, `fractional-matte.rib`:

```
Hider "reyes"
Format 320 160 1
PixelSamples 4 4
Display "fractional-matte.png" "file" "rgb"
Projection "perspective" "fov" 30
Translate 0 0 9
WorldBegin
  LightSource "ambientlight" 1 "float intensity" [0.3]
  LightSource "distantlight" 2 "point from" [-1 1 -2] "point to" [0 0 0] "float intensity" [0.9]
  AttributeBegin
    Color [0.9 0.7 0.3]
    Surface "matte"
    Polygon "P" [-6 -3 3  6 -3 3  6 3 3  -6 3 3]
  AttributeEnd
  Matte 1
  Surface "constant"
  AttributeBegin
    Opacity [1 1 1]
    Translate -2.2 0 0
    Sphere 0.9 -0.9 0.9 360
  AttributeEnd
  AttributeBegin
    Opacity [0.5 0.5 0.5]
    Sphere 0.9 -0.9 0.9 360
  AttributeEnd
  AttributeBegin
    Opacity [0.2 0.2 0.2]
    Translate 2.2 0 0
    Sphere 0.9 -0.9 0.9 360
  AttributeEnd
WorldEnd
```

![Three matte spheres with opacity 1, 0.5 and 0.2 from left to right, in front of a lit wall](fractional-matte.png)

## Compatibility

`Matte` is part of RISpec 3.2, where a matte object is fully opaque whatever its shader says. On the reyes and raytrace hiders, openRender uses the matte object's opacity. The result is the one PhotoRealistic RenderMan's fractional mattes define: what lies behind is blended toward black and zero alpha by the matte's opacity, which is the same as scaling it by one minus that opacity. A matte object with opacity 1, the default, behaves as RISpec describes. The `"matte"` parameter of `DisplayChannel` is not part of RISpec 3.2.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-29" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-29" "RISpec 3.3 draft" >}}
