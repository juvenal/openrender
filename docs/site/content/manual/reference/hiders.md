---
title: "Hiders"
---

A hider is the part of the renderer that makes the final image; each implements a different rendering algorithm. Choose one with `Hider "<name>"`.

`reyes` (default)
: A scanline renderer in the style of the Reyes architecture: primitives are split and deferred until needed, then diced into grids and rasterized. Rendering and forgetting keeps the memory footprint small. The RISpec token `hidden` maps to this hider.

`raytrace`
: Makes the image by ray tracing: it shoots `PixelSamples` rays per pixel and filters them with `PixelFilter`.

`zbuffer`
: A stripped-down Reyes without motion blur, depth of field or transparency.

`photon`
: Computes photon maps in a preprocessing pass and makes no image: it shoots photons from the scene's lights. It supports dispersion (`Option "hider" "samplespectrum"`).

Only `reyes` writes [transparency shadow maps](/manual/reference/transparency-shadow-maps). `reyes` and `raytrace` support arbitrary output channels; `zbuffer` does not.
