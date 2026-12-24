---
title: "Application Note #10 — The Viewing Transformation"
weight: 10
sidebar: references
---

The RenderMan Interface has no camera object. The camera is the coordinate system the scene starts in, a projection
from that system onto a screen, and a mapping from the screen to the pixels of the image. This page follows a point
through those steps in openRender, and shows which request controls each one.

## Camera space

Before `WorldBegin` the current coordinate system is the camera's: the eye at the origin, x to the right, y up, and the
view along the positive z axis. It is a left-handed system. Every transformation given before `WorldBegin` changes what
"world" means relative to the camera: at `WorldBegin`, the current transformation becomes the world-to-camera
transformation and is saved as the `"world"` coordinate system.

So the camera is placed by moving the world in front of it. To look at the origin from a point 7 units away, raised
20 degrees and turned 30 degrees around the vertical axis:

```
Translate 0 0 7         # push the world 7 units in front of the eye
Rotate -20 1 0 0        # tilt it: the camera now looks down on it
Rotate 30 0 1 0         # turn it around its vertical axis
WorldBegin
```

The requests read from the camera outwards: the last one is applied to the world first. A transformation can also be
given as a whole matrix with `Transform` or `ConcatTransform`. To check a camera without rendering, open the scene in
[orender-wire](/tools/orender-wire).

A `MotionBegin` block around a transformation before `WorldBegin` moves the camera during the shutter interval: the
whole image is blurred, and a rotating camera sweeps along an arc, not a straight line.

## The projection

`Projection` takes camera space to screen space:

- **`"orthographic"`** drops z: a point's screen x and y are its camera x and y. Objects keep their size at any
  distance. **This is the default**: a scene with no `Projection` request is orthographic, as the specification
  requires.
- **`"perspective"`** divides x and y by z, scaled so that the field of view `"fov"` (in degrees, 90 by default) spans
  the shorter side of the screen window. Distant objects are smaller.

No other projection is available. The figures render the same scene and camera three ways: with no `Projection`; with
no `Projection` and a wider screen window; and with `Projection "perspective" "fov" [40]`.

![No Projection request: orthographic, default screen window](an10-default.png)

![Orthographic with ScreenWindow -3 3 -2.25 2.25](an10-ortho-wide.png)

![Projection perspective, fov 40](an10-perspective.png)

{.warn}
openRender has the `Perspective` request, which should add a perspective step to the current transformation. In the
current code, any transformation given before it is lost, and the inverse of the transformation is not kept up to date (GitHub #259).
Use `Projection "perspective"`.

`Clipping near far` limits the depth range that is rendered, in camera units; the near distance cannot go below
0.000001. `ClippingPlane` adds a clipping plane of your own, but openRender applies it only to the rays that shaders trace, not
to what the camera sees on any hider (GitHub #260; see
[Application Note #8](/references/pixars-renderman/application-notes/an-08/#camera-and-image)).

## The screen window

Screen space is a plane in which `ScreenWindow left right bottom top` marks the rectangle that becomes the image. When
the scene does not set it, openRender derives it from the frame aspect ratio *a* (width over height):

| Frame | Default screen window |
|---|---|
| wider than high (a > 1) | x from -a to a, y from -1 to 1 |
| higher than wide (a ≤ 1) | x from -1 to 1, y from -1/a to 1/a |

So a perspective `fov` spans the image's height in a landscape frame and its width in a portrait one. A smaller screen
window zooms in, a larger one zooms out, and an off-centre one shifts the view without turning the camera, as a shift
lens does. With an orthographic projection the screen window is the only control of scale: the default window is 2 units
high, so an object larger than that, in camera units, does not fit.

## From the screen to the pixels

- `Format xres yres pixelaspect` sets the resolution, 640 by 480 with square pixels unless the scene says otherwise.
- `FrameAspectRatio` sets the frame aspect ratio when it should not follow from `Format`. If the two disagree, openRender
  shortens the image in one direction until they match: it keeps the width and lowers the height when the given ratio
  is wider than the resolution's, and the other way round.
- `CropWindow xmin xmax ymin ymax` renders only part of the frame, given as fractions of the image from its top left
  corner.

Two more coordinate systems describe positions in the image. NDC (normalized device coordinates) runs from (0, 0) at the
top left corner of the screen window to (1, 1) at the bottom right; raster coordinates are NDC multiplied by the
resolution, so they count pixels, from the top left, downwards.

{.warn}
A shader that transforms a point to `"NDC"`, `"raster"` or `"screen"` gets the camera-space point back at present: the
renderer does not yet give shaders these three spaces (GitHub #253). [Application Note #6](/references/pixars-renderman/application-notes/an-06/#a-reflection-map)
shows how to project a point in the shader instead.

## Depth of field

`DepthOfField fstop focallength focaldistance` turns on depth of field for either projection; the default f-stop is
infinite, which keeps everything sharp. With an orthographic projection the circle of confusion, in camera units, is
`aperture * (z / focaldistance - 1)` with `aperture = focallength / (2 * fstop)`: it grows linearly with the distance
from the focal plane (the reyes and raytrace hiders; the z-buffer hider has no depth of field).

## A checklist for a camera that shows nothing

1. Is there a `Projection "perspective"` request? Without one the scene is orthographic.
2. Is the world in front of the camera, at a positive z, and between the `Clipping` distances?
3. Are the transformations in the right order? The one written last is applied to the world first.
4. Does the screen window match the frame? A `ScreenWindow` copied from another scene can crop or stretch the view.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-10" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-10" "RISpec 3.3 draft" >}}
