---
title: "Application Note #9 — PhotoRealistic RenderMan Options and Attributes"
weight: 9
sidebar: references
---

The options and attributes a scene written for PhotoRealistic RenderMan uses, and what each becomes in openRender. The
standard ones are requests of the RenderMan Interface Specification and mean the same thing in every renderer that
implements it; the PRMan ones were PhotoRealistic RenderMan's own `Option` and `Attribute` names, and openRender keeps
several of them under the same names.

The tables give no default values. openRender's defaults are on the [Options](/manual/reference/options) and
[Attributes](/manual/reference/attributes) pages, and for the standard requests in
[Application Note #1](/references/pixars-renderman/application-notes/an-01/#when-the-scene-says-nothing).
[Application Note #8](/references/pixars-renderman/application-notes/an-08/) has the status of every request.

## Standard options

These are set before `WorldBegin` and hold for the frame.

| Request | Standard | openRender |
|---|---|---|
| `Display` | RISpec | Yes. Several displays per frame; drivers `file`, `framebuffer`, `openexr`, `rgbe` and others (see [Display drivers](/manual/reference/display-drivers)) |
| `Format`, `CropWindow`, `ScreenWindow` | RISpec | Yes |
| `FrameAspectRatio` | RISpec | Yes; a ratio that disagrees with `Format` shortens the image in one direction |
| `Imager` | RISpec | Yes; give its parameters a type (`"color bgcolor"`) |
| `Projection` | RISpec | `"perspective"` and `"orthographic"`; orthographic when the scene does not say |
| `Clipping` | RISpec | Yes |
| `DepthOfField` | RISpec | Yes |
| `Shutter` | RISpec | Yes |
| `PixelVariance` | RISpec | Accepted, no effect: openRender takes a fixed number of samples per pixel |
| `PixelSamples` | RISpec | Yes |
| `PixelFilter` | RISpec | Yes, the five standard filters and four more (see [Application Note #8](/references/pixars-renderman/application-notes/an-08/#camera-and-image)) |
| `Exposure`, `Quantize` | RISpec | Yes, for colour and for depth (`"rgba"` and `"z"`) |
| `Hider "hidden"` | RISpec | Yes: openRender's reyes hider (see [Hiders](/manual/reference/hiders)) |

## PRMan's options

| PRMan | openRender |
|---|---|
| `Option "limits" "bucketsize" [x y]` | Same name and meaning (see [Limits](/manual/reference/options#limits)) |
| `Option "limits" "gridsize" [n]` | Same name and meaning |
| `Option "limits" "texturememory" [k]` | Same name and meaning, in kilobytes |
| `Option "limits" "eyesplits" [n]` | Same name and meaning |
| `Option "shadow" "bias0"`, `"bias1"` | No such option: openRender reports an error. Shadow-map lookups use the object's ray-tracing bias, `Attribute "trace" "float bias"` (see [Ray tracing](/manual/reference/attributes#ray-tracing)) |
| `Option "searchpath" "shader" [...]`, `"texture" [...]` | Same names, and openRender adds `archive`, `procedural`, `display`, `geometry` and `resource` (see [Search paths](/manual/reference/options#search-paths)). Directories are separated by `:`; `@` stands for the previous value |
| `Option "rib" "format" "binary"` | No binary RIB, read or written. When a program writes RIB, `Option "rib" "compression" "gzip"` before `RiBegin` compresses it (see [Application Note #4](/references/pixars-renderman/application-notes/an-04/)) |
| `Display ... "merge" [1]`, `"origin" [x y]` | Not supported; the display drivers' own parameters are on [Display drivers](/manual/reference/display-drivers) |
| `Hider "hidden" "jitter" [0]` | Works: `jitter` is a float in openRender, from 0 (no jitter) up to 0.99, and `[1]` is taken as 0.99 (see [Hider](/manual/reference/options#hider)) |

## Standard attributes

Attributes are set anywhere and saved and restored by `AttributeBegin`/`AttributeEnd`.

| Request | Standard | openRender |
|---|---|---|
| `Color`, `Opacity` | RISpec | Yes |
| `TextureCoordinates` | RISpec | Yes |
| `LightSource`, `Illuminate` | RISpec | Yes |
| `Surface`, `Displacement`, `Atmosphere` | RISpec | Yes |
| `ShadingRate` | RISpec | Yes, on every hider; on the raytrace hider it sets how finely what the camera sees is shaded |
| `ShadingInterpolation` | RISpec | `"smooth"` and `"constant"` on every hider; on the raytrace hider it applies to what the camera sees, not to reflections |
| `Matte` | RISpec | Yes |
| `GeometricApproximation "flatness"` | RISpec | Ignored with a warning. openRender's types are `"motionfactor"` and `"focusfactor"` (see [Application Note #3](/references/pixars-renderman/application-notes/an-03/#shading-rate)) |
| `Orientation`, `ReverseOrientation`, `Sides` | RISpec | Yes |
| `Basis` | RISpec | Yes |
| `TrimCurve` | RISpec | Yes, with openRender's `Attribute "trimcurve" "sense"` to choose the side kept (see [Trim curves](/manual/reference/attributes#trim-curves)) |

## PRMan's attributes

| PRMan | openRender |
|---|---|
| `Attribute "dice" "binary" [1]` | Same name and meaning (see [Dicing](/manual/reference/attributes#dicing)) |
| `Attribute "displacementbound" "sphere" [r] "coordinatesystem" ["shader"]` | Same names and meaning |
| `Attribute "identifier" "name" ["ball"]` | Same: the name prefixes every message about the object, and shaders read it as `attribute("identifier:name", ...)` |

## What PRMan did not implement

Application Note #9 ended with requests of the specification that PhotoRealistic RenderMan accepted but did not carry out
at the time. Their status in openRender:

| Request | openRender |
|---|---|
| `ColorSamples` | Partial: `Color` and `Opacity` take its number of values and its matrix converts them to RGB; everything else is RGB |
| `RelativeDetail` | Stored and readable by shaders, but it does not change which `DetailRange` level is drawn |
| `AreaLightSource` | Yes: the geometry declared in its attribute block emits the light (see [Area lights](/manual/reference/area-lights)) |
| `Interior`, `Exterior` | Yes, for the rays a surface shader traces (see [Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders)) |
| `Bound` | Accepted, not used: openRender computes every bound itself |
| `DetailRange` (with `Detail`) | Yes: openRender picks the level by the size of the `Detail` bound on the screen, and the reyes and zbuffer hiders fade between levels |

## openRender's own

Most of openRender's options and attributes have no counterpart in this note: ray-tracing visibility and hit modes, the
irradiance cache, photon maps, area-light sampling, the sampler, the image I/O backend and others. They are listed on the
[Options](/manual/reference/options), [Attributes](/manual/reference/attributes) and
[User attributes and options](/manual/reference/user-attributes-and-options) pages.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-09" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-09" "RISpec 3.3 draft" >}}
