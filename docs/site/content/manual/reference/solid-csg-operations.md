---
title: "Solid modelling (CSG)"
---

Constructive solid geometry (CSG) builds a solid from other solids with three boolean operations: union, intersection and difference. In RIB you write it with `SolidBegin` and `SolidEnd` (RISpec 3.2, section 5.9).

openRender does not turn a solid into a mesh. `SolidEnd` records the boolean tree over the original primitives. The solid is resolved the first time a ray reaches it or a bucket dices it. Each operand keeps its exact geometry, so a seam is the true intersection curve at any resolution. The raytrace, reyes and zbuffer hiders all render solids.

## Syntax

```
SolidBegin "operation"
  ...
SolidEnd
```

The operation is one of four strings:

| Operation | Result |
|---|---|
| `"primitive"` | A leaf. It holds ordinary geometry and no nested solid block. |
| `"union"` | Inside any of its operands. |
| `"intersection"` | Inside all of its operands. |
| `"difference"` | Inside the first operand and outside every later one. |

A boolean block holds nested `SolidBegin`/`SolidEnd` blocks, one per operand. Blocks nest to any depth:

```
SolidBegin "difference"
  SolidBegin "primitive"
    Sphere 1 -1 1 360
  SolidEnd
  SolidBegin "primitive"
    TransformBegin
      Translate 0 0 0.9
      Sphere 0.6 -0.6 0.6 360
    TransformEnd
  SolidEnd
SolidEnd
```

`SolidBegin` does not save the transform or the attributes. Wrap a leaf's own transform in `TransformBegin`/`TransformEnd`, as above, or it carries into the next operand.

A solid block may sit inside `ObjectBegin`/`ObjectEnd` and inside any attribute or transform block.

### Operands

- An operand encloses a volume. A point is inside the operand when a ray from it crosses the operand's surfaces an odd number of times.
- Several primitives in one `"primitive"` block combine by that parity: where two of them overlap, the overlap counts as outside. To merge overlapping shapes, give each one its own operand under `"union"`.
- An operand built from several surfaces must be closed, for example a cube from six bilinear patches.
- A single open quadric (a `Cylinder`, a `Cone`, a cut `Sphere`, a partial sweep) is closed with flat caps. The caps carry the operand's shaders and attributes.
- A single open surface that is not a quadric encloses nothing. It is ignored with a warning.
- Points, curves, implicit surfaces, DSO geometry and object instances cannot be operands. They are dropped with a warning.
- `Procedural` primitives are accepted. They expand the first time the solid is needed.

### Shading

Each face of a solid is shaded by the operand it comes from, with that operand's shaders and attributes. The wall of a cut-away belongs to the operand that was subtracted. That surface is turned to face out of the solid.

### Retired attribute

`Attribute "solid" "float tessellationtolerance" [x]` is still accepted and has no effect. The first use in a frame prints one notice:

```
The "solid" "tessellationtolerance" attribute no longer has any effect
```

### Statistics

With `Option "statistics" "endofframe" [2]` in the scene and `orender -x 3`, a frame that holds a solid prints a `CSG` section with four counters: classifications, seam splits, instances resolved and procedural expansions.

## Sample image

{{< figs >}}
{{< fig src="images/csg-drilled-cube.png" caption="A cube intersected with a sphere, minus three cylinders along the x, y and z axes" >}}
{{< /figs >}}

The scene is `difference(intersection(cube, sphere), cylinder x, cylinder y, cylinder z)`. The cube's faces are red and the sphere's surface is gold. The first cylinder sets blue, and the other two inherit it, because `SolidBegin` does not scope attributes. The cylinders' surfaces form the walls of the bores. It is rendered with the raytrace hider and the shipped `.rslo` shaders.

## Recreate this image

The scene uses the raytrace hider. It uses only shaders shipped with openRender, so there is nothing to compile.

The scene, `csg-drilled-cube.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# CSG sample: (cube intersected with a sphere) minus three cylinders, one per axis.
# Hider: raytrace. Shaders: shipped plastic, ambientlight, distantlight (.rslo).
# The cube and the sphere set their own Color. The first cylinder sets blue, and the other two
# inherit it (SolidBegin does not scope attributes). Each face shows its operand:
#   red   = the cube's flat faces
#   gold  = the sphere's rounded edges and corners
#   blue  = the walls of the three bores (the cylinders' surfaces)
Hider "raytrace"
PixelSamples 4 4
Format 640 480 1
Display "csg-drilled-cube.tif" "file" "rgb"
Projection "perspective" "fov" [35]
Clipping 0.1 1000
Translate 0 0 6
Rotate -25 1 0 0
Rotate 30 0 1 0
WorldBegin
  LightSource "ambientlight" 1 "intensity" [0.2]
  LightSource "distantlight" 2 "intensity" [0.9] "from" [5 5 -5] "to" [0 0 0]
  LightSource "distantlight" 3 "intensity" [0.3] "from" [-6 2 -2] "to" [0 0 0]
  Surface "plastic" "float Ks" [0.4] "float roughness" [0.15]
  SolidBegin "difference"
    SolidBegin "intersection"
      SolidBegin "primitive"
        Color [0.85 0.3 0.25]
        TransformBegin
          Scale 2 2 2
          Patch "bilinear" "P" [-0.5 -0.5 0.5 -0.5 -0.5 -0.5 0.5 -0.5 0.5 0.5 -0.5 -0.5]
          Patch "bilinear" "P" [-0.5 -0.5 0.5 -0.5 0.5 0.5 -0.5 -0.5 -0.5 -0.5 0.5 -0.5]
          Patch "bilinear" "P" [0.5 0.5 -0.5 -0.5 0.5 -0.5 0.5 0.5 0.5 -0.5 0.5 0.5]
          Patch "bilinear" "P" [0.5 0.5 -0.5 0.5 0.5 0.5 0.5 -0.5 -0.5 0.5 -0.5 0.5]
          Patch "bilinear" "P" [0.5 -0.5 0.5 0.5 0.5 0.5 -0.5 -0.5 0.5 -0.5 0.5 0.5]
          Patch "bilinear" "P" [-0.5 0.5 -0.5 0.5 0.5 -0.5 -0.5 -0.5 -0.5 0.5 -0.5 -0.5]
        TransformEnd
      SolidEnd
      SolidBegin "primitive"
        Color [0.95 0.78 0.35]
        Sphere 1.35 -1.35 1.35 360
      SolidEnd
    SolidEnd
    SolidBegin "primitive"
      Color [0.3 0.5 0.95]
      Cylinder 0.55 -1.5 1.5 360
    SolidEnd
    SolidBegin "primitive"
      TransformBegin
        Rotate 90 0 1 0
        Cylinder 0.55 -1.5 1.5 360
      TransformEnd
    SolidEnd
    SolidBegin "primitive"
      TransformBegin
        Rotate 90 1 0 0
        Cylinder 0.55 -1.5 1.5 360
      TransformEnd
    SolidEnd
  SolidEnd
WorldEnd
```

The three cylinders are separate operands. In one operand they would combine by parity, and the centre, where all three overlap, would count as outside.

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender csg-drilled-cube.rib
```

The image is written to `csg-drilled-cube.tif` in that folder.

## Limitations

- Within one operand, overlapping primitives cancel by parity. Use `"union"` to merge them.
- A lone open surface or mesh that is not a quadric is ignored.
- Points, curves, implicit surfaces, DSO geometry and object instances cannot be operands.
- A procedural's expansion cannot open a solid of its own. Such a block is reported and discarded.
- A camera ray gets no `Interior`/`Exterior` volume step, on a solid or on any other surface. See the Interior and Exterior shaders page.
