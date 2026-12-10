---
title: "Application Note #3 — How to Render Quickly Using PhotoRealistic RenderMan"
weight: 3
sidebar: references
---

Rendering time is spent in a few places: shading, sampling visibility, dicing and splitting geometry, reading textures,
tracing rays. Most of the controls that trade quality for time are standard RenderMan requests; the rest are
openRender options and attributes. This page goes through them in the order that usually pays off. The original note was
written for PhotoRealistic RenderMan; where openRender has the same control it says so, and where it differs, how.

For a short list of habits, see also [Performance and quality tips](/manual/reference/performance-and-quality-tips).

## Render less while you work

- **Resolution.** A test render at a quarter of the final `Format` shades and samples a sixteenth of the pixels.
- **A crop window.** `CropWindow xmin xmax ymin ymax`, in fractions of the image, renders only the pixels inside the
  window. Keep the window inside 0 to 1, with each minimum below its maximum.
- **One frame.** `orender -f 12 scene.rib` renders frame 12 only and reads past the others.
- **Progress.** `orender -p` prints the share of buckets done; `orender -t` prints statistics after each frame
  (`Option "statistics" "int endofframe"` sets the level of detail, see
  [Statistics](/manual/reference/options#statistics)).

## Shading rate

`ShadingRate` is the area, in pixels, that one shading sample may cover. The default is 1:
about one shaded point per pixel. Shading is usually the largest cost, so this is the most effective control there is:
`ShadingRate 4` shades about a quarter as many points, at the price of blurrier, blockier shading. It is an attribute, so
a background object can use a coarse rate while the hero object keeps a fine one.

The rate applies on every hider. The raytrace hider shades what the camera sees on the same grids the reyes hider dices,
and reads each pixel's colour off them. Reflections, refractions and shadow rays are shaded where they hit, at the width of
the ray. `Option "shadingrate" "string camerahits" ["hits"]` brings back the old raytrace behaviour, one shading per camera
ray, which ignores the rate; it is kept for one release.

openRender can raise the rate by itself where the image is blurred anyway, but only when the scene asks:

- `GeometricApproximation "motionfactor" f` coarsens the shading of moving objects in proportion to how far they move on
  the screen.
- `GeometricApproximation "focusfactor" f` coarsens the shading of objects out of focus, in proportion to their circle of
  confusion. The default, 0, keeps the rate as written; 0.5 is a common setting.

## Pixel samples and the filter

`PixelSamples x y` sets how many visibility samples each pixel takes; the default is 2 by 2. It does not change how many
points are shaded, only how finely edges, motion blur and depth of field are sampled, so raising it costs less than
lowering the shading rate. On the raytrace hider each sample is still a ray to trace, so the cost of finding the hits grows
with the sample count.

`PixelFilter` defaults to a Catmull-Rom filter 2 pixels wide. A wider filter reads more samples per pixel.

## Buckets, grids, textures and splits

These are openRender options, with the same names PhotoRealistic RenderMan used. Their defaults and limits are in
[Limits](/manual/reference/options#limits):

- `Option "limits" "int bucketsize[2]"`: the size of the block of pixels rendered at once.
- `Option "limits" "int gridsize"`: the most points shaded together. Larger grids shade faster and use more memory.
- `Option "limits" "int texturememory"`: the texture cache, in kilobytes. If a scene reads the same texture tiles
  over and over, a larger cache saves the reads.
- `Option "limits" "int eyesplits"`: the most times a primitive that crosses the plane of the eye is split.

## Threads and processes

openRender renders with one thread per processor core by default. `orender -t:4` uses 4 threads and
`Option "limits" "int numthreads"` sets the count from the scene. `orender -P:4` starts 4 rendering processes on this
machine, and `-s` sends buckets to network servers. The image is the same whatever the number of threads or processes
(see [Multithreading](/manual/reference/multithreading) and
[Network parallel rendering](/manual/reference/network-parallel-rendering)).

## Motion blur and depth of field

Motion blur is off until `Shutter` opens the shutter: the default shutter opens and closes at time 0, and with no open
interval openRender samples no motion. `Option "hider" "int samplemotion" [0]` turns motion sampling off for a frame
whose shutter is open; shaders can still read `dPdtime`. Depth of field is off until `DepthOfField` sets a finite
f-stop.

openRender keeps only the first and the last position of a motion block, so extra keys in the middle do not slow it down,
and do not change the image either.

## RIB files

PhotoRealistic RenderMan could read RIB in a binary encoding, which is smaller and quicker to parse. openRender reads only
the text encoding. It reads gzip-compressed RIB directly, though, so large files can be stored compressed. See
[Application Note #4](/references/pixars-renderman/application-notes/an-04/) for writing them.

## Displacement

A displacement shader needs a bound: `Attribute "displacementbound" "float sphere" [r]` says how far the surface may
move, in the coordinate system named by `"string coordinatesystem"`. Too small a bound lets parts of the displaced
surface go missing; too large a bound makes the object cost more than it needs to. Set it to what the shader actually
does (see [Dicing](/manual/reference/attributes#dicing)).

The ray tracer displaces surfaces too, by default, and that is expensive (see [Ray tracing](/manual/reference/attributes#ray-tracing)).
`Attribute "trace" "int displacements" [0]` turns it off for objects whose displacement does not show in reflections or
shadows.

## Ray tracing and global illumination

- Objects are invisible to traced rays until you make them visible: `Attribute "visibility"` with `"int specular"`,
  `"int diffuse"` or `"int transmission"` set to 1 (see [Visibility](/manual/reference/attributes#visibility)). Make
  visible only what needs to be seen in reflections or cast ray-traced shadows.
- `Option "trace" "int maxdepth"` caps how deep reflections of reflections go. It limits every ray a shader traces, the
  single probes of `visibility()`, the float `trace()` and `occlusion()` included: a call made at the limit traces nothing.
- `occlusion()` and `indirectdiffuse()` are much cheaper with the irradiance cache, written in one pass and read in the
  next (see [Irradiance cache](/manual/reference/attributes#irradiance-cache)).
- A bound area light runs its shader once per sample: `Option "arealight" "int samples"` and `"string mode" ["fast"]`
  lower the count (see [Area lights](/manual/reference/area-lights)).

## Layers

A scene can be rendered in parts and composited afterwards, so that a change to one part re-renders only that part.
`Matte 1` makes an object a holdout: it hides what is behind it and leaves its own pixels transparent. Arbitrary output
variables (`DisplayChannel` and extra `Display` lines) write several images from one render (see
[Display drivers](/manual/reference/display-drivers)).

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-03" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-03" "RISpec 3.3 draft" >}}
