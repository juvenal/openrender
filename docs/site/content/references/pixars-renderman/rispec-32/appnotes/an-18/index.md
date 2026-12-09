---
title: "Application Note #18 — Using the RiPoints Primitive"
draft: true
sidebar: references
weight: 18
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**PhotoRealistic RenderMan\
Application Note \#18**

\

March, 1997

<img src="fire.gif" alt="Firework Picture" />

### Motivation

The new **`RiPoints`** primitive is intended to be used for small particles such as sparks, snowflakes, or raindrops. They are optimized for the case where the intended particle is small, taking up at most a couple of pixels on the screen.

### Why should I use points instead of bilinears or spheres?

**`RiPoints`** are much cheaper in terms of memory and in terms of shading time. Each point is only shaded once, and generates only two micropolygons. You can efficiently render rather large point clouds using the point primitive.

### Why shouldn't I use points?

Since points are only shaded at a single point, they have no access to derivative information. If you want your particle to have differing shading accross its surface, or if the particle takes up multiple pixels, you might want to use bilinear patches or spheres.

In other words, one should *not* use ` Points ` if:

- you care about the *shape* of the particle
- you care about the *shading* of the particle

### The Syntax

The RIB syntax for **`RiPoints`** is:

> **Points "P"** \[ *particle locations ...* \] **"width"** \[ *particles radii ...* \] ...

The corresponding C calls would be

> **RiPoints**(RtInt npoints, *parameterlist*);
>
> **RiPointsV**(RtInt npoints, RtInt nargs, RtToken name\[\], RtPointer value\[\]);

The width of the points is defined in the current object coordinate system, and defaults to 1.0. You can specify either a single width value for all points using the `"constantwidth"` parameter, which is defined as a uniform float, or give individual points separate widths by using the varying float variable `"width"`.

### Examples

Points are nearly ideal for generating star fields. The following image consists of about five thousand stars, randomly colored.

![](stars.gif)

Points may be motion blurred as well. In this picture, the camera has been rotated to generate a picture reminscent of star trails.

![](blurstars.gif)

Points may be used to create fire or explosion effects. In the following image, a particle system was used to generate one hundred thousand particles originating from four sources. The following shader was used to sum up particle intensities:

\
    surface particle( )\
    {\
        Ci = Cs;\
        Oi = 0;\
    }\

Note that the shader sets the opacity, Oi, to 0 causing the particle intensities to accumulate. At the center of an explosion where many particles overlap this gives the illusion of a glowing hot center.

![](fountain.gif)

### What happens if you look too closely...

The current implementation of points converts each point into a pair of quadrilaterals that form a hexagon, aligned to have normals pointing directly out of the screen. If you improperly scale points, you can see this underlying geometry. Users should not use points as a hexagon primitive: future versions of *PhotoRealistic Renderman* may choose to implement points differently.

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
