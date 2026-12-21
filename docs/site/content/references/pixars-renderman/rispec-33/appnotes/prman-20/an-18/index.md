---
title: "Using the RiPoints Primitive"
draft: true
sidebar: references
weight: 13
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Using the RiPoints Primitive”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/appnote.18.html>, retrieved 21 December 2026.*

---

## Using the **RiPoints** Primitive

*Updated August, 2003*

### Motivation

![Firework Picture](fire.gif) The new **RiPoints** primitive is intended to be used for small particles such as sparks, snowflakes, or raindrops. They are optimized for the case where the intended particle is small, taking up at most a couple of pixels on the screen.

### Why should I use points instead of bilinears or spheres?

**RiPoints** are much cheaper in terms of memory and in terms of shading time. Each point is only shaded once, and generates only a single "microdisk," which is completely round. You can efficiently render large numbers of particles using the point primitive.

### Why shouldn't I use points?

Since points are only shaded at a single point, they have no access to derivative information. If you want your particle to have differing shading accross its surface, or if the particle takes up multiple pixels, you might want to use bilinear patches or spheres.

In other words, one should *not* use **Points** if:

- you care about the *shape* of the particle
- you care about the *shading* of the particle

### The Syntax

The RIB syntax for **RiPoints** is:

> **Points "P"** \[ *particle locations ...* \] **"width"** \[ *particles radii ...* \] ...

The corresponding C calls would be

> **RiPoints**(RtInt npoints, *parameterlist*);
>
> **RiPointsV**(RtInt npoints, RtInt nargs, RtToken name\[\], RtPointer value\[\]);

The width of the points is defined in the current object coordinate system, and defaults to 1.0. You can specify either a single width value for all points using the **"constantwidth"** parameter, which is defined as a uniform float, or give individual points separate widths by using the varying float variable **"width"**.

### Examples

Points are nearly ideal for generating star fields. The following image consists of about five thousand stars, randomly colored.

![](stars.gif)

Points may be motion blurred as well. In this picture, the camera has been rotated to generate a picture reminscent of star trails.

![](blurstars.gif)

Points may be used to create fire or explosion effects. In the following image, a particle system was used to generate one hundred thousand particles originating from four sources. The following shader was used to sum up particle intensities:

```
	surface particle( )
	{
	    Ci = Cs;
	    Oi = 0;
	}
```

Note that the shader sets the opacity, Oi, to 0 causing the particle intensities to accumulate. At the center of an explosion where many particles overlap this gives the illusion of a glowing hot center.\
 

![](fountain.gif)
