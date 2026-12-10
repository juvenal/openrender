---
title: "Application Note #27 — Smooth Derivatives in PhotoRealistic RenderMan"
weight: 27
sidebar: references
---

A shader asks for derivatives when it calls `Du()`, `Dv()`, `Deriv()`, `area()`, `calculatenormal()` or the two-argument `filterstep()`, or reads `du` or `dv`. The renderer cannot differentiate a shader's expression symbolically; it computes the expression at several nearby points and takes differences. PhotoRealistic RenderMan's smooth derivatives based the differentials on the size a micropolygon should have at the shading rate, rather than on the size the dicer actually produced, so that they stay continuous from one grid to the next. openRender has one method per kind of shading, described here, and no option, attribute or compiler switch that changes it.

## On a grid: reyes and zbuffer

The reyes and zbuffer hiders shade a whole grid of points at once. `Du(x)` at a point is the difference of `x` between its two neighbours along u, divided by twice the grid's spacing in u: a central difference. At the first and last point of a row, which have only one neighbour, it is the difference with that neighbour over one spacing. `Dv()` does the same along v.

Only points of the same grid are compared. Where two grids meet, each takes one-sided differences at its own edge, and nothing smooths the derivative across the seam.

A point that a conditional switched off, for instance inside a `solar()` block that skips the points facing away from the light, is not read: its neighbours take their differences with the active points only, and its own derivative is 0.

The global `du` and `dv` on a grid are not the grid spacing. They are an estimate, for each point, of how far u and v change across the area the point stands for: the shading rate times the width of a pixel at that depth, divided by the length of `dPdu` (or `dPdv`), and corrected for the angle between the surface and the viewing direction. They never exceed 1. So `Du(x)*du`, the width `filterwidth.slh` and `filterstep()` use, is the change of `x` across that area.

In PhotoRealistic RenderMan's terms, `du` and `dv` are already smooth: they follow from the shading rate, not from how the grid was diced. The derivative functions are not: `Du()` and `Dv()` divide by the grid's actual spacing.

## At a ray hit: raytrace

What the camera sees on the raytrace hider is shaded on a grid, the same grid the reyes hider would dice, so the derivatives there are the grid's, as above.

A reflection, refraction or shadow ray hits points that are not on a grid, and so does a camera ray when no grid can serve it (an implicit surface, for instance) or when the scene asks for one shading per camera ray with `Option "shadingrate" "string camerahits" ["hits"]`. When a shader needs derivatives at such a hit, the hit is shaded together with two more points of the same surface: one at `u + du` and one at `v + dv`. `du` and `dv` come from the width of the ray at the hit, projected onto the surface with the same angle correction as on a grid, and capped at 1. `Du(x)` is then the difference of `x` between the extra point and the hit, divided by `du`: a one-sided difference.

The two extra points cost two more shading points per hit, so a shader that uses no derivatives is cheaper. A shader that never asks for derivatives is shaded at the hit alone.

## Points and other single points

Some shading runs on separate points with no neighbours: `Points` primitives, the `Interior` and `Exterior` volume step, and the light shader of a bound area light at its sample points. There `Du()` and `Dv()` return 0, and no extra points are shaded.

## Both shader formats

The JIT calls the same difference routines as the interpreter, so `.rslo` and `.slo` shaders get the same derivatives. Only `filterstep()` differs: under the JIT it ignores derivatives altogether. See [Application Note #25](/references/pixars-renderman/application-notes/an-25).

## Compatibility

RISpec 3.2 defines the derivative functions and `du`, `dv`, but does not say how a renderer computes them. The choice between smooth and dicing-based derivatives, and the shader-compiler switches for it, were PhotoRealistic RenderMan's own; openRender's `oshader` has no such switch.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-27" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-27" "RISpec 3.3 draft" >}}
