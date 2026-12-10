---
title: "Application Note #11 — Modeling for Efficient Rendering"
weight: 11
sidebar: references
---

The same picture can be described to a renderer in many ways, and some of them render much faster than others. This page
is about the choices a modeler or an exporter makes before the scene reaches the renderer: which primitives to use,
how to group them, and which attributes tell the renderer what it may skip. For the controls set at render time
(shading rate, samples, buckets), see [Application Note #3](/references/pixars-renderman/application-notes/an-03/).

## Use curved primitives for curved surfaces

openRender's reyes and zbuffer hiders work on curved surfaces directly. A sphere, a cylinder, a bicubic patch or a NURBS
surface is cut into pieces small enough for the image and diced into grids of micropolygons as the camera needs them:
a curved primitive close to the camera gets more micropolygons, the same primitive far away gets fewer, and there are
never facets to see. A sphere given as `Sphere` is one primitive; the same sphere as a thousand polygons is a thousand
pieces to read, store, bound and dice, and still shows its facets in silhouette and in highlights.

So, where the model allows:

- **Quadrics** (`Sphere`, `Cylinder`, `Cone`, `Disk`, `Hyperboloid`, `Paraboloid`, `Torus`) for the shapes they
  describe. A part of one, a hemisphere or a section of a cylinder, is a quadric with a smaller sweep or height range
  (`thetamax`, `zmin`, `zmax`), not a whole quadric cut by a solid.
- **Patches and NURBS** (`Patch`, `PatchMesh`, `NuPatch`) for smooth free-form surfaces, with `TrimCurve` for holes.
- **Subdivision surfaces** (`SubdivisionMesh`) for smooth shapes of any topology, from a control mesh far lighter than
  the polygons that would approximate them (see [Subdivision surfaces](/manual/reference/subdivision-surfaces)).

Rays are another matter. The raytrace hider and the rays shaders trace intersect polygons, bilinear patches, spheres and
disks directly, and `Points` as discs that face the ray; every other curved surface, `Curves` included, is tessellated
when rays first reach it, and the tessellations are kept in a cache whose size `Option "limits" "int geocachememory"` sets
(see [Limits](/manual/reference/options#limits)).

## Polygons: quads and meshes

openRender keeps a four-sided polygon as one quadrilateral and cuts every other polygon, and every polygon with holes,
into triangles. Each triangle and each quadrilateral is then diced as a piece of its own. A mesh of quadrilaterals
therefore makes half as many pieces as the same mesh split into triangles: when a model has pairs of triangles that form
convex quadrilaterals, give them to the renderer as quadrilaterals.

Give polygons that share vertices as one `PointsPolygons` (or `PointsGeneralPolygons`) mesh rather than as separate
`Polygon` requests. A mesh stores each vertex once, with its primitive variables, and the file is smaller and quicker to
read.

## Instance repeated geometry

Geometry used many times can be described once between `ObjectBegin` and `ObjectEnd` and placed with
`ObjectInstance`, which keeps the file small and quick to read; openRender creates the geometry again at each instance.
Put only geometry in the object block. Which attributes the instances get is set by
`Option "limits" "int inheritattributes"` (see [Limits](/manual/reference/options#limits)). Geometry that is not needed until late, or not at all, can come from a
`DelayedReadArchive` procedural, which reads its file only when the renderer reaches the bound (see
[RIB resources](/manual/reference/rib-resources)).

## Use solids only where they are needed

`SolidBegin` builds shapes by union, intersection and difference (see
[Solid CSG operations](/manual/reference/solid-csg-operations)). openRender evaluates a solid while it renders: each
point of a surface inside a solid is classified against the solid's other operands to decide whether it is kept. That
work is spent on every point that is diced or hit, including the points it throws away. Keep the operands that remove
material small and close to the region they remove, and use partial quadrics and trim curves instead of a solid when
they can make the same shape.

## Tell the renderer what it may skip

- **Sides.** openRender draws both sides of a surface by default. A closed object can never show its inside: declare it
  with `Sides 1`. The reyes and zbuffer hiders then draw only the side that faces the camera, and the parts of the
  object that face away are never shaded.
- **Lights.** A light that cannot reach an object still costs time at every point of it, until the renderer finds that
  it adds nothing. `Illuminate` turns a light off for the objects that follow, in the attribute block where it is given:
  turn off, for example, the spotlight aimed at the floor while declaring the walls.
- **Ray visibility.** Objects are invisible to traced rays unless an `Attribute "visibility"` setting makes them visible
  (see [Visibility](/manual/reference/attributes#visibility)). Make visible only what must appear in reflections,
  refractions, ray-traced shadows or occlusion: every visible object is one more to intersect.
- **Displacement bounds.** A displaced object needs `Attribute "displacementbound"`. The bound is in the object's own
  coordinates unless `"string coordinatesystem"` names another system: a shader that displaces in another space, for
  example `"shader"` or `"world"`, needs the bound in that same space, or it will be too large or too small. A bound
  that is too large makes the object more expensive; one that is too small loses parts of it (see
  [Dicing](/manual/reference/attributes#dicing)).

## Shader parameters on primitives

Many objects that use the same shader with different parameter values do not need a `Surface` request each. Bind the
shader once, then give each primitive the values that differ as primitive variables with the parameter's name: a
primitive variable named like a parameter of the bound shader overrides that parameter for the primitive, per face or
per vertex. Fewer shader statements mean fewer shader instances to create and keep.

```
Surface "plastic"
Polygon "P" [0 0 0  1 0 0  1 1 0  0 1 0] "uniform float Ks" [0.9]
Polygon "P" [2 0 0  3 0 0  3 1 0  2 1 0] "uniform float Ks" [0.1]
```

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-11" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-11" "RISpec 3.3 draft" >}}
