---
title: "Hiders"
date: 2025-12-08
---

# Hiders

openRender can generate images using raytracing or scan line rendering. As it is often the case, scan line rendering is much faster than raytracing. However, such methods may not support accurate reflections/shadows. Since openRender supports both types of algorithms, you can combine the best of the two worlds: speed of scan-line rendering and the accuracy of raytracing. A hider is the section of the renderer that is responsible for creating the final image. Essentially, every hider implements a different rendering algorithm. You can switch between defined hiders using  Hider command. openRender defines the following hiders:

| Hider | Description |
|-------|-------------|
| **raytrace** | As the name implies, this hider creates the final image using raytracing. This involves shooting bunch of rays for every pixel (defined by  PixelSamples) and then filtering and summing the color of every ray (defined by `PixelFilter`). |
| **reyes** | (Default) This hider creates the final image using scan-line techniques very similar to Pixar's Reyes architecture. Every specified primitive is split into smaller primitives and deferred until needed. If the projected size of a subdivided primitive is small enough, a regular grid is sampled on the patch and the polygons in this grid are rendered using scan-line methods. Notice that a raytracer may need to keep the entire scene geometry in the memory in case a future ray can intersect them. On the other hand, the deferred and render-and-forget feature of this rendering algorithm allows it to keep a very small memory footprint. The RISpec-standard token `hidden` also maps to this hider. The legacy name `stochastic` is a deprecated openRender-specific alias, recognized for a limited time for backward compatibility. |
| **zbuffer** | This hider is a stripped down version of Reyes. It does not support motion blur, depth of field or transparency. If your scene does not involve these effects, this hider can generate an equal quality output with the Reyes hider. *Note: This hider is recommended for simpler scenes for better performance.* |
| **photon** | This hider is used to compute photonmaps in a preprocessing step. This hider does not create an image. The renderer simply goes through the light sources defined in a scene and shoots photons.  \
**New in 1.7.2** The photon hider supports dispersion of light. |

The following table summarizes the capabilities of each hider:

| Hider | TSM | J | T | OC | AOS | SS | MB | DOF | LOD |
|-------|-----|---|---|----|-----|----|----|-----|-----|
| reyes | X | X | X | X | X | X | X | X | X |
| raytrace |  | X | X |  | X | X | X | X | X |
| zbuffer |  |  |  | X |  | X |  |  |  |
| photon |  |  |  |  |  |  |  |  |  |

Where:

- TSM - Transparency Shadow Map
- J - Jittering
- T - Transparency
- OC - Occlusion Culling
- AOS - Arbitrary Output Samples
- SS - Super Sampling
- MB - Motion Blur
- DOF - Depth Of Field
- LOD - Level Of Detail

## ShadingRate and PixelSamples

`ShadingRate` and `PixelSamples` are one pair of controls with one meaning on every hider. `ShadingRate` is the area, in pixels, that one shading evaluation covers: the `reyes` and `zbuffer` hiders dice every surface into micropolygon grids of that size and shade the grid vertices, and the `raytrace` hider shades the camera hits the same way (see below). `PixelSamples` is the number of visibility samples per pixel and nothing else: raising it gives smoother edges and better depth of field and motion blur, but it does **not** shade more finely on any hider. A procedural pattern that is finer than the shading rate aliases on every hider; the cure is a smaller `ShadingRate`, not more `PixelSamples`. (Until the camera hits of the raytrace hider were cell-shaded, the raytrace hider shaded every hit separately, so `PixelSamples` did supersample shading there: that is the `hits` value of the option below.)

## Shading the camera hits of the raytrace hider

```rib
Option "shadingrate" "string camerahits" ["cells"]   # the default
Option "shadingrate" "string camerahits" ["hits"]    # the legacy value
```

| Value | What the raytrace hider does with a camera hit |
|-------|-----------------------------------------------|
| `cells` (default) | The hit is shaded on the surface's REYES grid (a *cell*): the grid the `reyes` hider would dice for that surface at the same `ShadingRate`, shaded once, with the same sample identities, and interpolated at the hit's parameters. The shading, the filter width (the square root of `ShadingRate` pixels) and the derivatives are REYES's, so the two hiders agree on what a pixel shows. |
| `hits` | The starting behaviour, kept for one release: every hit is shaded at its own point, with a footprint of one pixel, and `ShadingRate` is ignored. |

The option is read when the world block begins (`WorldBegin`), is scoped like the other options and is written back by the RIB writer. A token other than `camerahits` reports `Unknown shadingrate option: <token>` and a value other than `cells` or `hits` reports `shadingrate camerahits: unknown value "<value>" (hits or cells)`; in both cases the setting is left as it was. Only camera hits are affected: reflections, refractions, shadows, gather and the other secondary rays keep their own footprints. The `reyes` and `zbuffer` hiders ignore the option.

A hit that no cell can serve is shaded as a `hits` hit, with the footprint of `ShadingRate` (the square root of it times the pixel): an implicit surface (no two-dimensional parameter space; its hit is shaded with a local tangent frame and the ray's footprint, so `Du()`, `Dv()`, `area()` and `specularhitmode` work, and `u`, `v`, `s` and `t` are 0), a DSO object, a procedural that does not resolve to dicable surfaces, and a hit on a part of a surface that REYES would cull (a lens ray at the border of the frame). The end-of-frame statistics count them: `Cell grids: <shaded> (shaded) <layouts> (layouts) <fallback hits> (fallback hits)`.

## When a surface is shaded in time

A frame is **static for shading** when the shutter is closed or motion sampling is off, or when nothing in the frame changes with the shutter time: there is no camera motion, no moving object (an object with a moving transformation, or a primitive whose vertices or parameters carry motion keys), no bound shader (displacement, surface, atmosphere, interior, exterior or any bound light) that reads `time`, `dtime` or `dPdtime`, and no procedural that has not been expanded. The decision is made once, before rendering, from what the scene declares, and it is conservative: a shader that merely calls `shadow()`, `environment()`, `visibility()` or `transmission()` counts as reading the time, and a frame that is not provably static is not static. A classic light source has no motion in this renderer; a bound area light moves with its emitter, which is an object like any other.

- In a static frame every hider shades each surface once, at time 0. The images are the ones the renderer made before the option existed.
- In a frame that is not static, the `reyes` hider (and the `raytrace` hider with `cells`) shades each surface at 17 times, 0, 1/16, 2/16 ... 1, with the same parameters and the same sample identities on both hiders, and a pixel at time *t* blends the two shadings that bound it. A light, an occluder or a shader that moves over the shutter therefore reaches a static surface on both hiders (GitHub #196, fixed by this change). With `hits` the `reyes` hider keeps shading a surface at times 0 and 1 only, and the raytrace hider shades each ray at the ray's own time.
- The `zbuffer` hider shades at time 0 in every frame. It does no motion blur, and RISpec 3.2 section 6 says a renderer that does not support motion blur uses the values at the start of the shutter.

## Known limits

- RISpec 3.2 section 4.2.8, `ShadingInterpolation "constant"`: the `cells` value gives a pixel the value of its quad's first corner, as `reyes` and `zbuffer` do (GitHub #204). The hits that fall back to per-hit shading (above) and every hit under the legacy `hits` value are shaded per hit, so `"constant"` has no effect on them.
- With `cells`, a camera hit shades the whole grid of its cell, and that grid can include vertices no camera ray sees: the far side of a closed surface at its silhouette, and back-facing vertices. A surface shader that traces from every point (a mirror that calls `trace()` or `gather()` on `faceforward(N, I)`) traces from those vertices too; there the normal faces inward, the reflected rays hit the inside of the same object, whose hits trace again, down to the ray-depth limit (`Option "trace" "maxdepth"`). The image is unaffected (those vertices contribute nothing to a visible pixel), but the cost can be large: on the 4 by 4 pixel scenes of the trace-request replay, 12 `gather()` requests became about 5 million. The `reyes` hider shades the same vertices and has always paid the same cost. Use `hits` for such a scene, or a smaller `maxdepth` (GitHub #279, open).
- A point shaded at a time inside the shutter reads the `"object"`, `"shader"`, `"light"`, `"world"` and named coordinate systems as they are at that time (GitHub #278), on every hider: a pattern in the space of a moving object moves with it. Limits: a shader parameter whose default is written in a named space is still converted once, at bind time, with the shutter-open matrix; an instruction whose operands are all uniform is evaluated at the time of its first shading point (approximate only for a raytrace `hits` batch, where every ray has its own time); and a rotating camera is read along the chord of the two keys, not the arc.
- The raytrace hider intersects `Points` and `Curves` (GitHub #195). A point is a disc of the point's `width` (or `constantwidth`, default 1) that faces the ray: any ray that passes within half the width of the point's centre hits it, so a camera ray sees the same disc as the `reyes` and `zbuffer` hiders do and a shadow, reflection or transmission ray is blocked from any direction. A point is shaded once, at its centre, with no derivatives (RISpec 3.2 section 5.5): `u`, `v`, `du`, `dv`, `dPdu` and `dPdv` read 0 and `N` is (0, 0, -1), as on the other hiders. A point has no grid, so it is shaded per hit under both values of `camerahits`. A curve is a ribbon turned to face the eye, tessellated like any other free-form surface, and its camera hits are cell-shaded like theirs. Both obey the ray-visibility attributes (`Attribute "visibility"`), so a point or curve blocks a `transmission()` or `shadow()` probe only if it carries `"transmission"` set. The first ray that reaches a `Points` primitive sorts its points in space and groups them eight to a leaf, which is done in about a second for a million points; a million points are traced in about the time `reyes` takes. Every segment of a `Curves` primitive is tessellated the first time a ray reaches it, so a scene with tens of thousands of hair segments costs more memory and time on this hider than on `reyes` (20,000 segments: about 1.5 s and 50 MB against 0.2 s and 26 MB).
- The tessellation the raytrace hider uses to intersect a surface still comes from the ray footprint, not from `ShadingRate`; only the shading of the camera hits follows `ShadingRate`.
- In a frame that is not static, shading takes up to 17 times as many evaluations per surface; measured on the test scenes the whole render costs 1.0 to 1.6 times as much for the `reyes` hider, and 11 times for one 0.09 s area-light scene (`perf-phase5.md` of spec 054).

How close the two hiders are is measured by the parity tests: with `cells` the flat-shaded teapot differs from the `reyes` image by 2.2 on the 8 by 8 block-average metric (`Parity_flatshade-cells`, `hits`: 2.7), and a pattern finer than a pixel at `ShadingRate 1` by 0.02 (`Parity_hifreq-cells`; with `hits` 21.9). See `DEVNOTES_DETAILS/HIDER_PARITY.md`.

### Implementation notes

The cell layout and the hit-to-cell mapping are in `src/ri/geometry/cellMap.h` and `src/ri/hiders/cellShading.h`; both hiders shade a grid at a time stratum through `shadeGridStratum` (`src/ri/hiders/gridShading.cpp`); the static-for-shading decision is `frameShadingTime` (`src/ri/state/frameShadingTime.h`), decided by the renderer core before the render threads start. The tests are `-L cellshading`.
