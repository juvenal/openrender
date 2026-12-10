---
title: "Application Note #24 — Using Arbitrary Output Variables in PhotoRealistic RenderMan, with Applications"
weight: 24
sidebar: references
---

An arbitrary output variable (AOV) is any value a shader computes, saved to an image of its own alongside the finished colour: the diffuse light alone, the highlights alone, a normal, a depth, an object identifier. A compositor can then rebalance them without rendering again. In openRender a frame can write any number of such images in one render.

## Several displays in one frame

A `Display` whose name begins with `+` is added to the displays already declared; one without `+` replaces them all. The third argument, the mode, says what the display receives:

```
Display "beauty.tif" "file" "rgba"
Display "+depth.tif" "file" "z"
Display "+st.tif" "file" "varying float s"
```

The mode can be:

- one of the built-in channels `rgb`, `rgba`, `a`, `z` or `rgbaz`;
- the name of a declared variable, a standard one such as `N` or `s`, or one declared with `Declare` or `DisplayChannel`;
- an inline declaration such as `"varying float s"`, which declares the variable if it is new;
- several of these separated by commas, which writes them all into the one image, in that order.

The mode `rgbz` and `rgbaz` alone are split into two displays: the colour goes to the name given and the depth to the same name with `_z` before the extension.

Each display is its own image, written by its own driver: see [Display drivers](/manual/reference/display-drivers). A display whose mode is not `z` gets the colour quantizer, `Quantize "rgba"`, unless a `Quantize "custom"` follows it; so to keep the true values of a normal or a position, ask for floating point.

## Which hiders can write them

The reyes and raytrace hiders write arbitrary outputs. The zbuffer hider does not: a display that asks it for anything other than colour, alpha and depth is disabled with an error saying that the hider cannot handle it, and the other displays of the frame are still written. The photon hider writes no image. See [Hiders](/manual/reference/hiders).

## Writing a value from a shader

A display can save a standard global, such as `N` or `s`, directly. To save a value of your own, give the shader an `output` parameter with the same name, type and class as the declared variable, and assign it. When the frame starts, every variable a display asks for becomes a global variable, and a shader loaded afterwards writes its matching output parameter straight into it.

The shader of the example below is plastic with its highlight also written into `specularpart`. The file, `aovsplit.sl`:

```
surface
aovsplit (float Ka = 1, Kd = 0.6, Ks = 0.6, roughness = 0.1;
          color specularcolor = 1;
          output varying color specularpart = 0) {

    normal Nf = faceforward(normalize(N), I);
    vector V = -normalize(I);

    specularpart = specularcolor * Ks * specular(Nf, V, roughness);

    Oi = Os;
    Ci = Os * (Cs * (Ka * ambient() + Kd * diffuse(Nf)) + specularpart);
}
```

Run such shaders as `.rslo`. The `.rslo` loader connects an output parameter to the global variable of the same name; the `.slo` loader has no such step, so a JIT-compiled shader's output parameter does not reach the display: its image stays black (GitHub #261). The scene below sets `Option "shaderformat" "default" ["rslo"]`.
{.warn}

Where no surface is seen, a channel holds 0, or the `fill` value `DisplayChannel` gives it.

## DisplayChannel

`DisplayChannel` declares a channel before a display uses it and sets how it is filled:

```
DisplayChannel "varying color specularpart" "color fill" [0 0 0]
```

| Parameter | Type | Meaning |
|---|---|---|
| `"fill"` | the channel's own type | The value where no surface is seen. The value count and type must match the channel. |
| `"matte"` | int | 1 (the default): a matte object holds out this channel too, as it does the colour. 0: the matte object's own value shows. |
| `"filter"` | string | `"min"`, `"max"`, `"zmin"`, `"zmax"`, `"average"`, or a pixel filter name: `"box"`, `"triangle"`, `"gaussian"`, `"sinc"`, `"catmull-rom"`, `"blackman-harris"`, `"mitchell"`. An unknown name is an error. See below for what it changes today. |
| `"quantize"`, `"dither"` | | Accepted with a warning and ignored. |

A colour channel with no filter given is composited through transparent surfaces like the colour itself. Any other channel, and a colour channel with a filter, takes the value of the frontmost surface that is opaque enough to count. That choice is all the `"filter"` parameter changes at present: the named filter itself is not applied, and every channel is filtered into pixels like the colour.

A channel declared twice must be declared the same way both times.

## Example

The scene renders two plastic spheres once and writes two files: the finished image and the highlight alone. It uses the shipped `ambientlight` and `distantlight` shaders and `aovsplit.sl` above; compile that with `oshader aovsplit.sl` first. The file, `aov-two-outputs.rib`:

```
Option "shaderformat" "default" ["rslo"]
Hider "reyes"
Format 320 240 1
PixelSamples 2 2
DisplayChannel "varying color specularpart"
Display "aov-beauty.png" "file" "rgb"
Display "+aov-specular.png" "file" "specularpart"
Projection "perspective" "fov" 40
Translate 0 0 6
WorldBegin
  LightSource "ambientlight" 1 "float intensity" [0.15]
  LightSource "distantlight" 2 "point from" [-1 1 -1] "point to" [0 0 0] "float intensity" [1]
  Surface "aovsplit"
  AttributeBegin
    Color [0.8 0.3 0.2]
    Translate -1.1 0 0
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    Color [0.2 0.4 0.8]
    Translate 1.1 0 0
    Sphere 1 -1 1 360
  AttributeEnd
WorldEnd
```

{{< figs >}}
{{< fig src="aov-beauty.png" caption="aov-beauty.png: the finished colour" >}}
{{< fig src="aov-specular.png" caption="aov-specular.png: the specularpart output alone" >}}
{{< /figs >}}

## Compatibility

Several displays with `+`, and a mode that names a shader output variable or a geometric quantity, are part of RISpec 3.2. `DisplayChannel`, its parameters, comma-separated modes and the `"matte"` holdout of a channel follow PhotoRealistic RenderMan's later practice; they are not in RISpec 3.2. openRender does not apply `"quantize"` or `"dither"` per channel, nor the channel's own `"filter"`.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-24" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-24" "RISpec 3.3 draft" >}}
