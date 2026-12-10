---
title: "Solid modelling (CSG)"
---

Constructive solid geometry (CSG) builds a solid from other solids with three boolean operations: union, intersection and difference. In RIB you write it with `SolidBegin` and `SolidEnd` (RISpec 3.2, section 5.9).

openRender does not turn a solid into a mesh. `SolidEnd` records the boolean tree over the original primitives. Each operand keeps its exact geometry, so a seam is the true intersection curve at any resolution. The raytrace, reyes and zbuffer hiders all render solids, and a solid looks the same in all three.

## How a solid is resolved

The outermost `SolidEnd` stores the solid's definition for the rest of the frame. Nothing is computed yet. A placement of the solid is resolved the first time it is needed: when a ray first reaches its bound, when a bucket first dices it, or when an area light samples it as an emitter. A solid that is never needed does no CSG work and never expands its procedurals. Each `ObjectInstance` of a solid is a placement of its own and is resolved on its own.

The hiders then decide the solid's surface where they render it:

- The raytrace hider keeps or rejects each ray hit on an operand's surface according to the boolean tree.
- The reyes and zbuffer hiders dice a patch that straddles a seam at micropolygons of half a pixel or smaller and split it further where it is still too large. A mask then drops the micropolygons that lie outside the solid, keeping every one that touches the seam, so the seam is drawn to within one micropolygon and no gap opens along it.

Which parts of an operand belong to the solid is decided on the undisplaced surface. A displacement shader moves the surface but does not change where the seam falls on it.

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

- The order of operands matters only for `"difference"`. Union and intersection give the same solid in any order.
- Primitives written directly inside a boolean block, outside any `"primitive"` block, are accepted. Together they form the block's first operand, ahead of the nested blocks.
- `SolidBegin` and `SolidEnd` save and restore the attributes, as every begin-end pair of RISpec but the transform and motion pairs does: a `Color` or `Surface` set inside an operand stays with that operand, and the next operand starts from the attributes current at its own `SolidBegin`. The transform is not saved: wrap a leaf's own transform in `TransformBegin`/`TransformEnd`, as above, or it carries into the next operand.
- A solid block may sit inside `ObjectBegin`/`ObjectEnd` and inside any attribute or transform block. Inside an object, though, its operands cannot have attributes of their own: see below.

## Operands

### Closed operands

An operand encloses a volume. A point is inside the operand when a ray from it crosses the operand's surfaces an odd number of times.

- Several primitives in one operand combine by that parity: where two of them overlap, the overlap counts as outside. To merge overlapping shapes, give each one its own operand under `"union"`.
- An operand built from several primitives must be closed by its author, for example a cube from six bilinear patches. The renderer does not check this: an operand of two or more primitives is always treated as closed, and a gap in it gives wrong insides.
- Polygon meshes, patch meshes, NURBS, subdivision surfaces and blobbies can be operands. A single closed mesh or surface is checked and accepted.

### Open quadrics and their caps

An operand that is one quadric which does not enclose a volume by itself is closed by caps, so it acts as the solid that the quadric outlines:

| Quadric | Caps |
|---|---|
| `Sphere` cut in z | A flat disk over each cut. |
| `Cylinder` | A flat disk over each end. |
| `Cone` | A flat disk over the base. |
| `Paraboloid` | A flat disk over the top, and over the bottom when `zmin` is above 0. |
| `Hyperboloid` | A flat disk over each end. |
| Any of these with a partial sweep (`thetamax` below 360) | Two flat faces over the gap. A hyperboloid gets them only when it is not twisted, that is when its two points and its axis lie in one plane. |
| `Torus` with a partial sweep | The tube's circular cross-sections at both ends. |
| `Torus` cut across its tube (`phimin`/`phimax`) | A cone-shaped surface joining the two cut circles. |

The caps use the quadric's shaders and attributes, face out of the solid, and are drawn only where they lie on the solid's surface.

A lone `Disk`, or a `Hyperboloid` whose two points have the same z (a flat ring), encloses nothing. It is an empty operand, with no warning.

```
SolidBegin "intersection"
  SolidBegin "primitive"
    Sphere 1 -1 1 360
  SolidEnd
  SolidBegin "primitive"
    Cylinder 1.2 -0.5 0.5 180
  SolidEnd
SolidEnd
```

Here the half-sweep cylinder is closed by its two end disks and a flat face along the gap, and the result is the half of the sphere's middle band on one side of that face. The scene `examples/rib/tests/csg-open-quadric-caps-raytrace.rib` renders it.

### Open operands that are not quadrics

An operand that is one open surface or mesh other than a quadric, such as an open NURBS sheet or an open polygon mesh, encloses nothing. It is ignored: none of it renders. Once per operand per frame, however many times the solid is instanced, the renderer prints:

```
A solid operand is not closed and is ignored: a lone open surface or mesh encloses no volume
```

### Empty operands

An operand with no geometry is the empty set in its place. That covers an empty block, an ignored open surface, a lone disk and a procedural that expands to nothing. `union(A, empty)` is `A`, `intersection(A, empty)` is empty, and `difference(empty, B)` is empty.

When only one operand of a solid contributes anything, that operand is drawn exactly as written: an open cylinder stays open, with no caps.

### Procedural operands

`Procedural` primitives (`DelayedReadArchive`, `RunProgram`, `DynamicLoad`) are accepted inside a `"primitive"` block and directly inside a boolean block. A procedural expands when the solid is resolved, into its own operand, and the procedurals it creates expand in turn. The result renders like the same geometry written inline.

- A `SolidBegin` emitted by a procedural's expansion is an error, reported once with the same message as a block nested in `"primitive"`. That block and everything in it are discarded.
- An archive that cannot be opened prints the usual archive error and adds nothing. The rest of the operand still renders.

### Primitives that cannot be operands

Points, curves, implicit surfaces (`Geometry "implicit"`), DSO geometry (`Geometry "dlo"`) and `ObjectInstance` cannot take part in a solid. Inside a solid block they are dropped and not rendered. Once per operand per frame the renderer prints:

```
A primitive in a SolidBegin block is not supported as a solid operand and is ignored (implicit surfaces, DSO geometry, points, curves and object instances cannot take part in a solid)
```

A solid itself can still be instanced: put the solid block inside `ObjectBegin`/`ObjectEnd` and instance the object.
RISpec allows no attributes inside an object block, so the renderer refuses `Color`, `Surface`, `AttributeBegin` and the other
attribute calls there with a "Bad scope" error, and the operands of an instanced solid cannot be told apart by colour or
shader. Every operand is shaded with the attributes that were current at `ObjectBegin`; the attributes in effect where
the object is instanced do not reach the operands (GitHub #280). Set what the solid needs before `ObjectBegin`.

## Shading

Each face of a solid is shaded by the operand it comes from, with that operand's shaders and attributes, as it would be outside any solid. Inside an object block the operands share the attributes current at `ObjectBegin` (above). The wall of a cut-away belongs to the operand that was subtracted. That surface is turned to face out of the solid, and so are the caps.

## Interior / Exterior shading

A solid is no special case for `Interior` and `Exterior` volume shaders. The rule is the one every surface follows, described on the [Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders) page. Because the surface of a solid faces outward everywhere, cavity walls included, a ray that a surface shader sends out of the solid reads `Exterior`, and a ray sent into the material or into a cut-away reads `Interior`. A camera ray gets no volume step, so the fog shows only on the rays the surface shader traces:

```
Attribute "visibility" "int specular" [1]
Surface "mirror" "float Ka" [0.3] "float Kr" [0.8]
Interior "fog" "distance" 4 "background" [0.9 0.1 0.1]
Exterior "fog" "distance" 4 "background" [0.1 0.1 0.9]
SolidBegin "difference"
    SolidBegin "primitive"
        Sphere 1 -1 1 360
    SolidEnd
    SolidBegin "primitive"
        TransformBegin
            Translate 0 0 -0.9
            Sphere 0.6 -0.6 0.6 360
        TransformEnd
    SolidEnd
SolidEnd
```

This is `examples/rib/tests/csg-sphere-sphere-difference-interior-raytrace.rib`. Seen from outside, the reflections off the solid are tinted blue by the `Exterior` fog, and the rays that go into the cut-away are tinted red. In its companion, `csg-sphere-sphere-difference-interior-raytrace-inside.rib`, the camera sits inside the material, so every reflection leaves into the interior side and is tinted red. Both use a mirror, because a surface that traces nothing spawns no rays for a volume to act on.

## Retired attribute

`Attribute "solid" "float tessellationtolerance" [x]` is still accepted and has no effect. The first use in a frame prints one notice, and later uses in that frame print nothing:

```
The "solid" "tessellationtolerance" attribute no longer has any effect
```

A negative value is still reported as an invalid value.

## Statistics

When a frame contains a solid, the end-of-frame statistics include a `CSG` section with four counters, printed even when they are zero:

| Counter | Counts |
|---|---|
| `CSG classifications` | Inside/outside tests of a point against an operand. |
| `CSG seam splits` | Splits of a reyes or zbuffer patch that straddles a seam. |
| `CSG instances resolved` | Solid placements resolved, each at most once. |
| `CSG procedural expansions` | Procedural operands expanded. |

A solid that stays off screen reports zero for all four. The statistics need `Option "statistics" "endofframe" [2]` (or higher) in the scene. `orender` prints no informational messages by default, so run it with `-x 3`, or set `ORENDER_INSTR_LEVEL=info`:

```
orender -x 3 scene.rib
```

## Errors

None of these stops the render:

| Input | Diagnostic | What happens |
|---|---|---|
| `SolidBegin` with another operation string | `CODE_BADTOKEN`: `Unknown solid operation: ...` | The block is treated as `"union"`. |
| `SolidBegin` nested in a `"primitive"` block | `CODE_BADTOKEN`: `SolidBegin/SolidEnd cannot be nested inside a "primitive" solid block` | The nested block and its contents are dropped. The rest of the leaf renders. |
| `SolidEnd` with no open `SolidBegin` | `CODE_NESTING`: `Bad scope for "RiSolidEnd"` | The statement is ignored. |

The scenes `examples/rib/tests/csg-malformed-bogus-operation.rib`, `csg-malformed-nested-in-primitive.rib` and `csg-malformed-unmatched-solidend.rib` show each case. `csg-procedural-missing-archive.rib` shows a procedural operand whose archive is missing: the archive error is printed once and the block's own sphere renders.

## Sample image

{{< figs >}}
{{< fig src="images/csg-drilled-cube.png" caption="A cube intersected with a sphere, minus three cylinders along the x, y and z axes" >}}
{{< /figs >}}

The scene is `difference(intersection(cube, sphere), cylinder x, cylinder y, cylinder z)`. The cube's faces are red and the sphere's surface is gold. Each cylinder sets blue: `SolidBegin` scopes attributes, so a colour does not carry into the next operand. The cylinders' surfaces form the walls of the bores. It is rendered with the raytrace hider and the shipped `.rslo` shaders.

## Recreate this image

The scene uses the raytrace hider. It uses only shaders shipped with openRender, so there is nothing to compile.

The scene, `csg-drilled-cube.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# CSG sample: (cube intersected with a sphere) minus three cylinders, one per axis.
# Hider: raytrace. Shaders: shipped plastic, ambientlight, distantlight (.rslo).
# Each operand sets its own Color (SolidBegin scopes attributes). Each face shows its operand:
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
      Color [0.3 0.5 0.95]
      TransformBegin
        Rotate 90 0 1 0
        Cylinder 0.55 -1.5 1.5 360
      TransformEnd
    SolidEnd
    SolidBegin "primitive"
      Color [0.3 0.5 0.95]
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

## Example scenes

All under `examples/rib/tests/`:

- `csg-sphere-cube-union-raytrace.rib`, `csg-sphere-cube-intersection-raytrace.rib`, `csg-sphere-cube-difference-raytrace.rib`: the three operations on one pair of operands, each also as `-reyes` and `-zbuffer`.
- `csg-hero-raytrace-800.rib` (also `-reyes-800`, `-zbuffer-800` and the `-1600` sizes): a sphere minus an open cylinder, seen straight down the hole.
- `csg-open-quadric-caps-raytrace.rib` (also `-reyes`, `-zbuffer`): the caps of a half-sweep cylinder.
- `csg-nested-tree-4-level-raytrace.rib`: a tree nested four levels deep.
- `csg-object-instance-reuse-raytrace.rib`: one solid placed several times with `ObjectInstance`.
- `csg-nurbs-rational-sphere-union-raytrace.rib`, `csg-subdivision-sphere-union-raytrace.rib`, `csg-polymesh-box-difference-raytrace.rib`, `blobby-csg-difference-raytrace.rib`: closed NURBS, subdivision, polygon mesh and blobby operands.
- `csg-nurbs-sphere-union-raytrace.rib`, `csg-polymesh-open-raytrace.rib`: an open NURBS sheet and an open polygon mesh, each ignored with the "not closed" warning.
- `csg-coincident-union-raytrace.rib`, `csg-coincident-difference-raytrace.rib`: operands with coincident faces.
- `csg-procedural-operand-raytrace.rib`, `csg-procedural-open-cylinder-raytrace.rib`: procedural operands, each rendering like its `-inline` twin.
- `csg-hero-two-shaders-raytrace.rib`, `csg-hero-translucent-raytrace.rib`, `csg-hero-displaced-raytrace.rib`, `csg-secondary-rays-raytrace.rib`: a different shader per operand, a translucent operand, a displaced operand, and reflection and shadow rays through the hole.
- `csg-sphere-sphere-difference-interior-raytrace.rib` and `-inside`: `Interior` and `Exterior` fog on a mirrored solid.
- `csg-offscreen-stats-raytrace.rib`: a solid behind the camera, which reports zero in every counter.
- `csg-tolerance-inert-raytrace.rib`: the retired tolerance attribute, set three times, with a single notice.

## Limitations

- Within one operand, overlapping primitives cancel by parity. Use `"union"` to merge them.
- An operand of two or more primitives is not checked for gaps.
- A lone open surface or mesh that is not a quadric is ignored.
- Points, curves, implicit surfaces, DSO geometry and object instances cannot be operands.
- A procedural's expansion cannot open a solid of its own. Such a block is reported and discarded.
- A camera ray gets no `Interior`/`Exterior` volume step, on a solid or on any other surface.

## See also

- [Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders): volume shaders on the rays a solid's surface traces.
- [NURBS and trim curves](/manual/reference/nurbs-trim-curves), [Subdivision surfaces](/manual/reference/subdivision-surfaces), [Blobbies](/manual/reference/blobby-implicit-surfaces): primitives that can be operands.
