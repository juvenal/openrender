---
title: "Imager shaders"
---

An imager shader runs on finished pixels. It sees each pixel's filtered colour and alpha and can change them before the image reaches the display drivers. Typical uses are a background fill, a colour grade or a vignette.

## The Imager statement

```
Imager "background" "color bgcolor" [0.2 0.4 0.8]
```

- Put `Imager` before `WorldBegin`. It is a frame option, not an attribute.
- After `WorldBegin` the statement is ignored with a warning, and the imager already set stays in effect.
- A later `Imager` before `WorldBegin` replaces an earlier one. One imager is active per frame.
- Parameters you leave out take the defaults declared in the shader.
- If the shader cannot be found, the renderer reports `Failed to find shader` and renders the frame with no imager.

Give every parameter an inline type, such as `"color bgcolor"`, or `Declare` it first. An undeclared name such as `"bgcolor"` makes the parser drop the whole statement. You then get a warning that the imager was not loaded, and the frame renders without it.
{.warn}

## Writing an imager

Declare the shader with the `imager` type and compile it with `oshader` like any other shader. The globals an imager can use:

| Global | Type | Value on entry |
|---|---|---|
| `Ci` | color | the pixel's filtered colour |
| `Oi` | color | the pixel's alpha in all three channels |
| `alpha` | float | the pixel's alpha |
| `P` | point | the pixel's raster position: (x + 0.5, y + 0.5, 0), with (0, 0) at the top-left corner of the image |
| `ncomps` | float | 3 |
| `time` | float | the shutter open time |
| `dtime` | float | shutter close minus shutter open |

To put a colour behind the image, add `(1 - alpha) * colour` to `Ci`. The shipped `background` shader does exactly that.

The pixel buffer stores one alpha value, not three opacities. When the shader finishes, the renderer averages the three channels of `Oi`. If that average differs from `alpha`, the average becomes the pixel's alpha. Otherwise `alpha` is kept. To set the alpha, write the same value to both `Oi` and `alpha`.

The renderer does not clamp the values the imager writes.

## When it runs

This is the order RISpec 3.2 gives: the imager sits between the exposure and the quantizer.

1. The hider renders a bucket and the pixel filter produces its pixels.
2. `Exposure` gain and gamma are applied to the colour and the alpha.
3. The imager runs on every pixel of the bucket.
4. The pixels go to every active display. Quantization comes after the imager.

The imager also runs on the parts of the image outside a `CropWindow`, which the renderer fills with zeros. It runs once per pixel, after filtering, not once per sample. Each render thread runs it with its own shading context.

## Shipped imagers

| Shader | Parameters | Effect |
|---|---|---|
| `background` | `color bgcolor = 1`, `color background = 1` | adds `(1 - alpha) * bgcolor * background` to `Ci`, then sets `Oi` and `alpha` to 1 |
| `uvgradient` | `float xresolution = 1`, `float yresolution = 1` | a test shader: writes `P` divided by the resolution into red and green |

## Sample image

{{< figs >}}
{{< fig src="images/imager-vignette.png" caption="Three spheres over a blue-to-sand gradient with darkened corners" >}}
{{< /figs >}}

The scene holds only three spheres. Everything behind them comes from the `vignette` imager: it fills the empty pixels with a vertical gradient and darkens the frame toward the corners. Without the `Imager` statement the same spheres sit on black, with no darkening.

## Recreate this image

The scene uses the reyes hider. It needs one custom imager, `vignette.sl`; every other shader is shipped.

The shader, `vignette.sl`:

```
/*
 * vignette.sl -- imager: a vertical gradient behind the image, then a vignette.
 *
 * P is the pixel's raster position (x, y, 0), with (0.5, 0.5) at the centre of
 * the top-left pixel. The image size is passed in, so the shader needs no query.
 */
imager
vignette (color topcolor = color(0.20, 0.35, 0.65);
          color bottomcolor = color(0.85, 0.75, 0.60);
          float xresolution = 640;
          float yresolution = 480;
          float strength = 0.6)
{
    float sx = P[0] / xresolution;
    float sy = P[1] / yresolution;
    color bg = mix(topcolor, bottomcolor, sy);
    float dx = sx - 0.5;
    float dy = sy - 0.5;
    float r2 = 2 * (dx * dx + dy * dy);

    Ci = Ci + (1 - alpha) * bg;
    Ci = Ci * (1 - strength * r2);
    Oi = 1;
    alpha = 1;
}
```

The scene, `imager-vignette.rib`:

```
##RenderMan RIB-Structure 1.0
# Imager shaders: three spheres over an empty background. The "vignette"
# imager fills the empty pixels with a vertical gradient and darkens the
# corners of the whole frame. Remove the Imager statement for the plain
# render: the same spheres over black.
version 3.03
Display "imager-vignette.tif" "file" "rgb"
Format 640 480 1
PixelSamples 4 4
Hider "reyes"
Imager "vignette"
    "color topcolor" [0.2 0.35 0.65]
    "color bottomcolor" [0.85 0.75 0.6]
    "float xresolution" [640]
    "float yresolution" [480]
    "float strength" [0.6]
Projection "perspective" "fov" 35
Clipping 0.1 1000
Translate 0 0 9.5
WorldBegin
    LightSource "ambientlight" 1 "intensity" [0.2]
    LightSource "distantlight" 2 "intensity" [0.9] "from" [5 5 -5] "to" [0 0 0]
    Surface "plastic"
    AttributeBegin
        Color [0.9 0.3 0.2]
        Translate -2.2 0 0
        Sphere 1 -1 1 360
    AttributeEnd
    AttributeBegin
        Color [0.9 0.8 0.3]
        Sphere 1 -1 1 360
    AttributeEnd
    AttributeBegin
        Color [0.25 0.5 0.9]
        Translate 2.2 0 0
        Sphere 1 -1 1 360
    AttributeEnd
WorldEnd
```

Save the files in one empty folder. From that folder, with `R` set to the root of a built openRender checkout, compile the shader and render:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/oshader/oshader vignette.sl
$R/build/src/orender/orender imager-vignette.rib
```

The image is written to `imager-vignette.tif` in that folder.

## Known limitations

- An imager has no shaded object. Calling `ambient()` in an imager crashes the renderer (GitHub #146).
- `Exposure` gamma and gain are applied to the alpha as well as the colour before the imager runs (GitHub #189).
- Writing `alpha` alone leaves the pixel's alpha unchanged; write the same value to `Oi` too (GitHub #213).
- A non-uniform `Oi` such as `(1, 0.5, 0)` is stored as its average. Per-channel opacity is lost.
- The imager always sees three colour channels (`ncomps` is 3).
