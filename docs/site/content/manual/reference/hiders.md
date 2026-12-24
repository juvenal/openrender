---
title: "Hiders"
---

A hider is the part of the renderer that makes the final image; each implements a different rendering algorithm. Choose one with `Hider "<name>"`.

`reyes` (default)
: A scanline renderer in the style of the Reyes architecture: primitives are split and deferred until needed, then diced into grids and rasterized. Rendering and forgetting keeps the memory footprint small. The RISpec token `hidden` maps to this hider. The older name `stochastic` still selects it, but it is deprecated and prints a warning: use `reyes`.

`raytrace`
: Makes the image by ray tracing: it shoots `PixelSamples` rays per pixel and filters them with `PixelFilter`. What the rays see is shaded on the same grids the `reyes` hider dices (see below).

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

## ShadingRate and PixelSamples

The two controls mean the same on every hider. `ShadingRate` is the area, in pixels, that one shading point covers: `reyes` and `zbuffer` dice every surface into grids of micropolygons of that size and shade the grid's points, and `raytrace` shades what its camera rays hit on the same grids. `PixelSamples` is the number of visibility samples per pixel and nothing else. Raising it smooths edges, depth of field and motion blur, but it does not shade more finely on any hider. A pattern finer than the shading rate aliases on every hider; the cure is a smaller `ShadingRate`.

## How the raytrace hider shades a camera hit

```
Option "shadingrate" "string camerahits" ["cells"]   # the default
Option "shadingrate" "string camerahits" ["hits"]    # the old behaviour, kept for one release
```

| Value | What the raytrace hider does with a camera hit |
|---|---|
| `cells` | Shades the grid the `reyes` hider would dice for that surface at the same `ShadingRate` once, and reads the hit's value off it at the hit's parameters. The shading, the filter width (the square root of `ShadingRate`, in pixels) and the derivatives are the same as on `reyes`, so the two hiders agree on what a pixel shows. |
| `hits` | Shades every hit at its own point, one pixel wide, and ignores `ShadingRate`. |

The option is read at `WorldBegin`. Only camera hits are affected: reflections, refractions, shadows, `gather()` and the other secondary rays are shaded where they hit, at the width of the ray. `reyes` and `zbuffer` ignore the option. An unknown token or value is reported and leaves the setting as it was.

A camera hit that no grid can serve is shaded on its own, with a footprint the square root of `ShadingRate` pixels wide: a hit on an implicit surface or a DSO object, which have no global two-dimensional parameters, on a procedural that does not turn into surfaces that can be diced, or on a part of a surface that `reyes` would cull (a lens ray at the border of the frame). The end-of-frame statistics count them on the `Cell grids:` line. An implicit-surface hit is shaded on a tangent frame of its own, so `du`, `dv`, `Du()`, `Dv()`, `area()` and `specularhitmode` work there, while `u`, `v`, `s` and `t` read 0 (GitHub #119). A DSO-object hit is shaded as a point, with `u`, `v`, `du`, `dv`, `dPdu` and `dPdv` all 0.

## Points and curves on the raytrace hider

The `raytrace` hider draws `Points` and `Curves` like any other primitive (GitHub #195). They show in reflections and refractions and block shadow rays on every hider, area lights included, under the usual ray-visibility attributes. A point or curve blocks `shadow()` or `transmission()` only if it has `Attribute "visibility" "int transmission" [1]`.

- A point is a disc of its `width` (or `constantwidth`, default 1) turned to face the ray. A camera ray sees the same disc as on `reyes` and `zbuffer`, and a shadow or reflection ray is blocked from any direction.
- A point is shaded once, at its centre, with no derivatives, as on the other hiders (RISpec 3.2 section 5.5): `u`, `v`, `du`, `dv`, `dPdu` and `dPdv` are 0 and `N` is (0, 0, -1). A point has no grid, so its camera hits are shaded on their own under both values of `camerahits`.
- A curve is a ribbon turned to face the eye. Its camera hits are shaded on grids like those of any other surface.
- A `Points` primitive is sorted in space the first time a ray reaches it: about a second for a million points, which then trace in about the time `reyes` takes. Every segment of a `Curves` primitive is tessellated the first time a ray reaches it, so many thin curves cost more here than on `reyes`: 20,000 hair segments took about 1.5 s and 50 MB, against 0.2 s and 26 MB on `reyes`.

## When surfaces are shaded in time

A frame is **static for shading** when the shutter is closed or motion sampling is off, or when nothing in it changes over the shutter: no camera motion, no moving object (a moving transformation, or a primitive whose vertices or parameters carry motion keys), no bound shader that reads `time`, `dtime` or `dPdtime`, and no procedural still to be expanded. The decision is made once, before rendering. A shader counts as reading the time when its code reads one of those globals, or, for a shader bound through [patterns](/manual/reference/patterns), when one of its pattern nodes does; a shader that only calls `shadow()`, `environment()`, `visibility()` or `transmission()` does not. A light source has no motion of its own, but a bound area light moves with its emitter.

- In a static frame every hider shades each surface once, at shutter open.
- In a frame that is not static, `reyes`, and `raytrace` with `cells`, shade each surface at 17 times across the shutter (0, 1/16, ..., 1), and a pixel sample at time *t* blends the two shadings around it. A moving light, occluder or shader therefore reaches a surface that does not move, on both hiders (GitHub #196). With `hits`, `reyes` shades a surface at shutter open (and at shutter close if it moves), and `raytrace` shades each ray at its own time.
- `zbuffer` shades at shutter open in every frame. It does no motion blur, and RISpec 3.2 section 6 has a renderer without motion blur use the values at shutter open.

## Limits

- `ShadingInterpolation "constant"` gives a pixel the value of its micropolygon's first corner on `reyes`, `zbuffer` and the `cells` of `raytrace`. A hit shaded on its own (above, or under `hits`) is not flattened.
- With `cells` a camera hit shades the whole grid of its cell, including points no camera ray sees: the far side of a closed surface at its silhouette, and points facing away. The rays a shader traces (`trace()`, `gather()`, `environment("raytrace")`, `transmission()` and a traced `shadow()`) start only from the corners of the quads that hold a camera hit; every other point is shaded, but its traced calls answer as if the ray hit nothing (a traced `shadow()` is unshadowed) (GitHub #279). A later hit that needs another quad shades the grid again with the union of the quads, at most four more times, then shades it whole. A pixel only reads the corners of the quad its hit falls in, so the image does not change: the byte oracle is identical over 1364 scenes.
- Some cells are shaded whole: a surface whose shader takes an explicit `Du`, `Dv` or `Deriv` of a value after tracing, and every cell under `Integrator "direct"`. `occlusion()` and `indirectdiffuse()` still run at every point, because their irradiance-cache records depend on one another, so a scene that uses them in a cell pays for the hidden points. `reyes` shades the same points and traces from all of them. Use `hits`, or for traced calls a smaller `maxdepth`, where that cost matters.
- A point shaded inside the shutter reads the `"object"`, `"shader"`, `"light"`, `"world"` and named coordinate systems as they are at its own time, on every hider, so a pattern made in a moving object's space moves with the object. A shader parameter whose default is written in `"shader"`, `"current"`, `"world"` or a named space, such as `point "shader" (0, 1, 0)`, follows its space too: a `varying` parameter at its own point's time, a `uniform` one at the time of the first shading point. Five cases still differ:
  - A parameter value that a RIB statement gives in a named space, such as `Surface "s" "point from" [0 1 0]`, is converted once, with the shutter-open matrix (GitHub #293).
  - Ambient lights and lights bound with `AreaLightSource` read such defaults at shutter open (GitHub #294).
  - A default written in `"object"` space is converted with the identity in every frame, static ones included, as if object space were camera space (GitHub #292).
  - An instruction whose operands are all uniform is worked out once, at the time of its first shading point. That is exact for a grid or a time stratum, and approximate only for `raytrace` with `hits`, where every ray has its own time.
  - A rotating camera's spaces are blended in a straight line between shutter open and shutter close, while the rasterizer and the rays follow the arc.
- The tessellation `raytrace` intersects still follows the width of the ray, not `ShadingRate`.
- A frame that is not static takes up to 17 shadings per surface: on the test scenes a `reyes` render costs 1.0 to 1.6 times as much.

## How close the hiders are

The parity tests measure it on an 8 by 8 block-average metric (0 to 255). With `cells`, the flat-shaded teapot on `raytrace` differs from the `reyes` image by 2.2 (`Parity_flatshade-cells`; 2.7 with `hits`), and a pattern finer than a pixel at `ShadingRate 1` by 0.02 (`Parity_hifreq-cells`; 21.9 with `hits`).

## For developers

The grid layout of a surface and the lookup of a hit in it are in `src/ri/geometry/cellMap.h` and `src/ri/hiders/cellShading.h`. Both hiders shade a grid at one time through `shadeGridStratum` (`src/ri/hiders/gridShading.cpp`). Whether a frame is static for shading is `frameShadingTime` (`src/ri/state/frameShadingTime.h`), decided by the renderer core before the render threads start. The tests are `ctest -L cellshading`.
