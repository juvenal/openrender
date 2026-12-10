---
title: "Application Note #25 — Basic Shader Antialiasing"
weight: 25
sidebar: references
---

A shader that draws a sharp pattern, such as stripes made with `step()`, computes it only at the points where it runs. When the pattern changes faster than those points are spaced, the result jumps from one point to the next: jagged edges close up, and moiré or flicker where the stripes get finer than a pixel. Raising `PixelSamples` does not help, because every hider shades what the camera sees once per micropolygon, whatever the pixel sampling. The shader has to filter its own pattern: replace each sharp transition by its average over the area the point stands for.

openRender gives a shader two tools for this: the built-in `filterstep()`, and the derivative functions `Du()`, `Dv()` and `area()` with the macros of `filterwidth.slh`.

## filterstep

```
float filterstep(float edge, s; ...)
float filterstep(float edge, s1, s2; ...)
```

`filterstep(edge, s)` is `step(edge, s)` averaged over the area of the shading point: 0 well below `edge`, 1 well above, a smooth ramp in between. Its width is how much `s` changes across the point, `abs(Du(s)*du) + abs(Dv(s)*dv)`, with a floor of 1e-6. `filterstep(edge, s1, s2)` filters the step over the range from `s1` to `s2` instead: the centre is their midpoint and the width `s2 - s1`.

Optional parameters:

| Parameter | Default | Meaning |
|---|---|---|
| `"filter"` | `"catmull-rom"` | The filter shape: `"box"`, `"triangle"`, `"gaussian"`, `"catmull-rom"` or `"mitchell"`. Any other name gives `"gaussian"`, without a warning. |
| `"width"` | 1 | Multiplies the width of the two-argument form, to filter more or less. |

`"width"` changes only the two-argument form; the three-argument form takes its width from `s1` and `s2`. RISpec also names `"swidth"` as another spelling of `"width"`; openRender rejects it as an unknown parameter.

Under the JIT, `filterstep()` is a plain `step()`: a `.slo` shader gets no antialiasing from it, and its optional parameters are ignored (GitHub #262; #97 covers the parameters). Run shaders that rely on `filterstep()` as `.rslo`, or filter by hand as below.
{.warn}

## filterwidth.slh

openRender ships a header with two macros, in `shaders/includes/filterwidth.slh` of the source tree and in the `includes` folder of the installed shader directory:

```
#define MINFILTWIDTH 1.0e-6

#define filterwidth(x) max(abs(Du(x)*du)+abs(Dv(x)*dv), MINFILTWIDTH)
#define filterwidthp(p) max(sqrt(area(p)), MINFILTWIDTH)
```

`filterwidth(x)` is how much a float changes across the shading point, the same width `filterstep()` uses. `filterwidthp(p)` is the size of the point's footprint for a point value, the square root of its area. With them a shader can filter any pattern it can integrate, without relying on `filterstep()`. Tell `oshader` where the header is, with `-I` or the `SHADERS_INCLUDE` environment variable:

```
oshader -I /path/to/shaders/includes stripes.sl
```

Take the width from the smoothest quantity you have. Stripes made from `sin(2*PI*f*t)` alias as soon as the stripes are finer than the shading points, and so do the differences of the sine between neighbouring points. The differences of `t` stay correct, so the width of the sine is better estimated as its steepest slope times `filterwidth(t)`.

## Where the derivatives come from

On every hider, what the camera sees is shaded on grids, and `Du()` and `Dv()` are differences between neighbouring points of the grid being shaded. Where a ray hits a surface off any grid (a reflection, say, on the raytrace hider), the point is shaded twice more, a small step away in u and in v, and the derivatives are differences with those points; they cost that extra shading only when the shader uses derivatives. Points have no neighbours, so their derivatives are 0 and nothing is filtered. [Application Note #27](/references/pixars-renderman/application-notes/an-27) describes the differences in detail.

## Example

The scene shows a floor striped by one shader in three ways. The strip on the left uses `step()`, the one in the middle `filterstep()`, the one on the right a box filter built from `filterwidth(t)`. The floor runs away from the camera, so its stripes get finer than a pixel in the distance. The file, `stripes.sl`:

```
#include "filterwidth.slh"

surface
stripes (float frequency = 1; float mode = 0;
         color dark = color(0.1, 0.1, 0.1); color bright = color(0.9, 0.9, 0.9)) {

    float x = sin(2 * PI * frequency * t);
    float f = 0;

    if (mode == 0) {
        f = step(0, x);
    } else if (mode == 1) {
        f = filterstep(0, x);
    } else {
        float w = 2 * PI * frequency * filterwidth(t);
        f = clamp(x / w + 0.5, 0, 1);
    }

    Oi = Os;
    Ci = Os * mix(dark, bright, f);
}
```

The scene, `stripes.rib`:

```
Option "shaderformat" "default" ["rslo"]
Hider "reyes"
Format 320 240 1
PixelSamples 1 1
ShadingRate 4
Display "stripes.png" "file" "rgb"
Projection "perspective" "fov" 45
ScreenWindow -1.333 1.333 -1.6 0.4
WorldBegin
  AttributeBegin
    Surface "stripes" "float frequency" [60] "float mode" [0]
    Patch "bilinear" "P" [-6.4 -1 1  -2.4 -1 1  -6.4 -1 61  -2.4 -1 61]
  AttributeEnd
  AttributeBegin
    Surface "stripes" "float frequency" [60] "float mode" [1]
    Patch "bilinear" "P" [-1.8 -1 1  1.8 -1 1  -1.8 -1 61  1.8 -1 61]
  AttributeEnd
  AttributeBegin
    Surface "stripes" "float frequency" [60] "float mode" [2]
    Patch "bilinear" "P" [2.4 -1 1  6.4 -1 1  2.4 -1 61  6.4 -1 61]
  AttributeEnd
WorldEnd
```

![The striped floor: step() on the left, filterstep() in the middle, a filterwidth() box filter on the right](stripes.png)

In the distance the `step()` strip breaks into black and white speckle, the box-filtered strip fades to an even grey, and the `filterstep()` strip lies in between: its filter width comes from the change of the sine across the point, which is itself aliased where the stripes are finer than a pixel.

## Compatibility

`filterstep()` with its `"width"` and `"filter"` parameters, `Du()`, `Dv()`, `du`, `dv` and `area()` are part of RISpec 3.2. openRender adds `"mitchell"` to the filter shapes and does not accept `"swidth"`. `filterwidth.slh` is openRender's own header.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-25" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-25" "RISpec 3.3 draft" >}}
