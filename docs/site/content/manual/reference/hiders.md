---
title: "Hiders"
---

A hider is the part of the renderer that makes the final image; each implements a different rendering algorithm. Choose one with `Hider "<name>"`.

`reyes` (default)
: A scanline renderer in the style of the Reyes architecture: primitives are split and deferred until needed, then diced into grids and rasterized. Rendering and forgetting keeps the memory footprint small. The RISpec token `hidden` maps to this hider. The older name `stochastic` still selects it, but it is deprecated and prints a warning: use `reyes`.

`raytrace`
: Makes the image by ray tracing: it shoots `PixelSamples` rays per pixel and filters them with `PixelFilter`.

`zbuffer`
: A stripped-down Reyes without motion blur, depth of field or transparency.

`photon`
: Computes photon maps in a preprocessing pass and makes no image: it shoots photons from the scene's lights. It supports dispersion (`Option "hider" "samplespectrum"`).

Only `reyes` writes [transparency shadow maps](/manual/reference/transparency-shadow-maps). `reyes` and `raytrace` support arbitrary output channels; `zbuffer` does not.

## Why there are several

Scanline rendering is usually much faster than ray tracing, but on its own it cannot give exact reflections and shadows. Reyes also keeps little in memory, because it renders a primitive and forgets it, while a ray tracer may need the whole scene at hand for a ray that could hit anything. The two combine: under every hider a shader can call `trace()`, `transmission()` and the other ray-traced functions, so a scanline render can still trace the reflections and shadows that need it.

## What each hider does

| | `reyes` | `raytrace` | `zbuffer` |
|---|---|---|---|
| Motion blur | yes | yes | no |
| Depth of field | yes | yes | no |
| Jittered samples | yes | yes | no: one sample at the centre of each subpixel |
| Transparency | yes | yes | no |
| Occlusion culling | yes | no | yes |
| Level of detail | yes | yes | no |

The `photon` hider makes no image, so none of these apply to it.
