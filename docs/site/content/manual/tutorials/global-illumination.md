---
title: "Global Illumination"
date: 2025-12-10
---

`occlusion()` and `indirectdiffuse()` are expensive: each new sample traces many rays. The irradiance cache keeps the samples and interpolates between them, and it can be saved to a file. This tutorial bakes a cache in one pass and reuses it in a second. The calls, photon maps and caustics are described in [Global illumination](/manual/reference/global-illumination).

The scene is the one behind the occlusion images of that page: a teapot on a floor, lit only by the shipped `ambientocclusion` light, which returns `1 - occlusion(P, Nf, numSamples)`. Use `occlusion()` for this kind of work: under `.rslo` shaders, `indirectdiffuse()` currently traces no rays (GitHub #173).

## The cache file

Two attributes name the cache and say what to do with it:

```
Attribute "irradiance" "string handle" ["teapot.icache"] "string filemode" ["w"]
```

| `filemode` | Reads the file | Computes new samples | Writes the file |
|---|---|---|---|
| `"w"` (the default) | no | yes | yes |
| `"r"` | yes | yes, kept for this frame only | no |
| `"rw"` | yes | yes | yes, with the new samples added |
| `"R"` | yes | no | no |
| anything else | no | yes, kept for this frame only | no |

The file is written when the frame ends. With no `handle` (the default is empty) nothing is read or written: the cache lives for one frame. A cache that is read is found through the texture search path, which starts with the current directory by default.

In `"R"` mode a point that no cached sample covers gets no new sample: `occlusion()` returns 1 (fully occluded) and `indirectdiffuse()` returns black there. Use `"r"` when parts of the scene may not be covered.

A shader can override both per call with the `"handle"` and `"filemode"` parameters of `occlusion()` and `indirectdiffuse()` (see [Cache files](/manual/reference/global-illumination#cache-files)).

## Pass 1: bake the cache

The first frame of `gi_occlusion.rib` writes the cache:

```
LightSource "ambientocclusion" 1 "numSamples" [64]
Attribute "visibility" "int diffuse" [1]
Attribute "irradiance" "string handle" ["teapot.icache"] "string filemode" ["w"] "float maxerror" [0.6]
Attribute "cull" "hidden" [0]
Attribute "cull" "backfacing" [0]
Attribute "dice" "rasterorient" [0]
```

`"visibility" "int diffuse"` makes the objects visible to the occlusion rays. The other three attributes matter for a bake under the reyes and zbuffer hiders, where only shaded points add samples to the cache:

- `"cull" "hidden" [0]` shades surfaces that something else hides from the camera.
- `"cull" "backfacing" [0]` shades surfaces that face away from the camera.
- `"dice" "rasterorient" [0]` dices without regard to the view, so surfaces seen at a grazing angle are shaded as densely as the others.

## Pass 2: reuse it

The second frame reads the cache back, and computes new samples only where the first left gaps:

```
Attribute "irradiance" "string handle" ["teapot.icache"] "string filemode" ["r"] "float maxerror" [0.6]
```

{{< figs >}}
{{< fig src="images/GI_occlusion_pass1.png" caption="Pass 1: the samples are extrapolated while the cache fills" >}}
{{< fig src="images/GI_occlusion_pass2.png" caption="Pass 2, reading the cache of pass 1" >}}
{{< /figs >}}

## How dense the cache is

- `maxerror` (default 0.6) decides how far a cached sample may be used from where it was taken. A larger value lets each sample cover more, so fewer new samples are computed; a smaller one asks for more. Raising it on the reuse pass makes that pass rely more on the baked samples. A `maxerror` of 0 keeps no samples at all.
- `maxpixeldist` (default 20) caps the radius a sample covers, measured in shading-point spacings.
- Because that cap follows the spacing of the shaded points, the density follows `ShadingRate` and the image resolution. Under the reyes and zbuffer hiders `PixelSamples` does not change it. A cache baked at a fine shading rate is also denser than it needs to be, which makes the passes that reuse it slower (GitHub #179).
