---
title: "NURBS and trim curves"
---

`NuPatch` draws a non-uniform rational B-spline (NURBS) surface. `TrimCurve` cuts regions out of it. You describe closed loops of 2D curves in the surface's (u,v) parameter space, and the part of the surface inside the loops is not drawn. The attribute `"trimcurve" "sense"` keeps the inside and drops the rest.

## NuPatch

```
NuPatch nu uorder uknot umin umax nv vorder vknot vmin vmax ...parameterlist...
```

- `nu` and `nv` are the control-point counts in u and v. `uorder` and `vorder` are the orders (degree + 1).
- `uknot` and `vknot` are the knot vectors.
- Give the control points as `"P"` (x y z) or `"Pw"` (homogeneous x y z w).
- `umin`, `umax`, `vmin` and `vmax` are read but not applied. The whole range of the knot vectors is drawn.

## TrimCurve

```
TrimCurve ncurves order knot min max n u v w
```

| Array | Length | Meaning |
|---|---|---|
| `ncurves` | one per loop | The number of curves in each loop. The length of this array is the number of loops. |
| `order` | one per curve | The order of each curve. Order 2 is a polyline. |
| `knot` | n + order per curve | The knot vectors of all curves, one after the other. |
| `min`, `max` | one per curve | The parameter range of each curve that is used. |
| `n` | one per curve | The number of control points of each curve. |
| `u`, `v`, `w` | n per curve | The control points of all curves, one after the other. |

- The curves of one loop connect head to tail, and the loop should be closed.
- Trim coordinates are values of the patch's knot vectors. For a patch with knots from 0 to 1, the trim space is the unit square.
- A point of the surface is trimmed when it lies inside an odd number of loops. A loop inside another loop is therefore an island that is drawn again.
- Because the test counts crossings, the direction a loop runs in does not matter. Clockwise and counter-clockwise loops trim the same way.
- `w` is a true homogeneous weight, so a loop can hold rational curves: a circular hole can be made of exact quadratic arcs rather than a polygon.
- Each curve is turned into a polyline of 8 segments per knot span before the test.
- Trimming removes surface and adds nothing: a trimmed hole is open, with no wall or cap along its edge.

### Trim state

- `TrimCurve` is an attribute. `AttributeBegin` and `AttributeEnd` save and restore it.
- Every `NuPatch` that follows uses the current loops, until the scope ends or a new `TrimCurve` replaces them. A new `TrimCurve` replaces the loops; it does not add to them.
- To trim with several loops, give them all in one `TrimCurve`.
- A `TrimCurve` with nine empty arrays removes the trim for the rest of the scope:

```
TrimCurve [] [] [] [] [] [] [] [] []
```

- A patch takes its loops and its sense when it is declared. Statements after the `NuPatch` do not change it, and an `ObjectInstance` of a trimmed patch keeps the loops and the sense of its definition.
- Only `NuPatch` uses trim curves. Other primitives ignore them.
- The RIB writer writes `TrimCurve` back out.

### The sense attribute

```
Attribute "trimcurve" "sense" ["inside"]
Attribute "trimcurve" "sense" ["outside"]
```

`"inside"` is the default: the region inside the loops is cut away. `"outside"` keeps only the region inside the loops, so the same loops act as a cookie cutter; without it you would have to add a loop around the whole parameter range by hand. Any other value is an error and leaves the sense unchanged.

The sense is read when the `NuPatch` is declared, not when the `TrimCurve` is, so it must be in effect at the patch.

### Malformed loops

- A loop whose end does not meet its start is closed with a straight line, with a warning that names the loop:

```
RiTrimCurve loop 0 is not closed (start != end); treating as implicitly closed
```

- A loop with a weight `w` of 0 or less is ignored. The other loops still apply, and the patch is still drawn:

```
RiTrimCurve loop 0 has a control point with a non-positive weight; loop discarded
```

- Each warning is printed once per loop, however many times the patch is instanced.

## Hiders

The trim test belongs to the surface, not to a hider. It is built once per patch, when the patch is declared, and every hider uses that one test: the reyes and zbuffer hiders apply it when they dice the patch, and the raytrace hider applies it to each ray hit. The hiders cannot disagree about which side of a loop is cut.

Under reyes and zbuffer, a piece of the patch that crosses a trim loop is split again, up to the eye-split limit. A piece that still crosses the loop at that limit is dropped. There is no partial coverage at a trim edge: a piece of the patch (reyes, zbuffer) or a ray hit (raytrace) is either kept or dropped, so the edge is only as smooth as the pixel samples make it.

## Example

{{< figs >}}
{{< fig src="images/nurbs-trim.png" caption="Left: a star-shaped trim loop with the default sense. Right: the same loop with sense \"outside\"." alt="Two bent orange and blue NURBS sheets; a star is cut out of the left one and only the star of the right one is kept" >}}
{{< /figs >}}

The right sheet of the image:

```
AttributeBegin
  Translate 1.4 0 0
  Color [0.15 0.45 0.9]
  Attribute "trimcurve" "sense" ["outside"]
  TrimCurve [1] [2] [0 0 1 2 3 4 5 6 7 8 9 10 10] [0] [10] [11]
    [0.5 0.4236 0.1957 0.3764 0.3119 0.5 0.6881 0.6236 0.8043 0.5764 0.5]
    [0.82 0.6052 0.5989 0.4598 0.2411 0.37 0.2411 0.4598 0.5989 0.6052 0.82]
    [1 1 1 1 1 1 1 1 1 1 1]
  NuPatch 4 4 [0 0 0 0 1 1 1 1] 0 1 4 4 [0 0 0 0 1 1 1 1] 0 1
    "Pw" [
      -1.2 -1.3 0 1   -0.4 -1.3 -0.7 1   0.4 -1.3 -0.7 1   1.2 -1.3 0 1
      -1.2 -0.43 0 1  -0.4 -0.43 -0.7 1  0.4 -0.43 -0.7 1  1.2 -0.43 0 1
      -1.2 0.43 0 1   -0.4 0.43 -0.7 1   0.4 0.43 -0.7 1   1.2 0.43 0 1
      -1.2 1.3 0 1    -0.4 1.3 -0.7 1    0.4 1.3 -0.7 1    1.2 1.3 0 1
    ]
AttributeEnd
```

The loop is one order-2 curve with 11 points, the last equal to the first. It needs 11 + 2 = 13 knots. The patch is a bicubic sheet bent toward the camera, with knots from 0 to 1, so the star is centred at (0.5, 0.5).

## Recreate this image

The scene uses the raytrace hider and the shipped `plastic`, `matte`, `ambientlight` and `distantlight` shaders, so there is nothing to compile. It is rendered with raytrace because under reyes the right-hand sheet disappears (see the limitations below).

The scene, `nurbs-trim.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# Two copies of one bent bicubic NURBS sheet with the same star-shaped trim loop.
# Left: the default trim sense ("inside"): the star is cut out of the sheet.
# Right: Attribute "trimcurve" "sense" ["outside"]: only the star is kept.
# Meant for the raytrace hider.
Hider "raytrace"
Display "nurbs-trim.tif" "file" "rgb"
Format 640 480 1
PixelSamples 4 4
ShadingRate 1
Projection "perspective" "fov" 40
Translate 0 0 6

WorldBegin
  LightSource "ambientlight" 1 "intensity" [0.15]
  LightSource "distantlight" 2 "intensity" [0.9] "from" [-2 3 -4] "to" [0 0 0]
  LightSource "distantlight" 3 "intensity" [0.3] "from" [3 1 -2] "to" [0 0 0]

  # Back wall, seen through the cut-out star
  AttributeBegin
    Color [0.6 0.6 0.65]
    Surface "matte"
    Polygon "P" [-6 -5 2  6 -5 2  6 5 2  -6 5 2]
  AttributeEnd

  Sides 2
  Surface "plastic"

  # Left sheet: default sense, the star is cut away
  AttributeBegin
    Translate -1.4 0 0
    Color [0.9 0.45 0.1]
    TrimCurve [1] [2] [0 0 1 2 3 4 5 6 7 8 9 10 10] [0] [10] [11]
      [0.5 0.4236 0.1957 0.3764 0.3119 0.5 0.6881 0.6236 0.8043 0.5764 0.5]
      [0.82 0.6052 0.5989 0.4598 0.2411 0.37 0.2411 0.4598 0.5989 0.6052 0.82]
      [1 1 1 1 1 1 1 1 1 1 1]
    NuPatch 4 4 [0 0 0 0 1 1 1 1] 0 1 4 4 [0 0 0 0 1 1 1 1] 0 1
      "Pw" [
        -1.2 -1.3 0 1   -0.4 -1.3 -0.7 1   0.4 -1.3 -0.7 1   1.2 -1.3 0 1
        -1.2 -0.43 0 1  -0.4 -0.43 -0.7 1  0.4 -0.43 -0.7 1  1.2 -0.43 0 1
        -1.2 0.43 0 1   -0.4 0.43 -0.7 1   0.4 0.43 -0.7 1   1.2 0.43 0 1
        -1.2 1.3 0 1    -0.4 1.3 -0.7 1    0.4 1.3 -0.7 1    1.2 1.3 0 1
      ]
  AttributeEnd

  # Right sheet: sense "outside", only the star is kept
  AttributeBegin
    Translate 1.4 0 0
    Color [0.15 0.45 0.9]
    Attribute "trimcurve" "sense" ["outside"]
    TrimCurve [1] [2] [0 0 1 2 3 4 5 6 7 8 9 10 10] [0] [10] [11]
      [0.5 0.4236 0.1957 0.3764 0.3119 0.5 0.6881 0.6236 0.8043 0.5764 0.5]
      [0.82 0.6052 0.5989 0.4598 0.2411 0.37 0.2411 0.4598 0.5989 0.6052 0.82]
      [1 1 1 1 1 1 1 1 1 1 1]
    NuPatch 4 4 [0 0 0 0 1 1 1 1] 0 1 4 4 [0 0 0 0 1 1 1 1] 0 1
      "Pw" [
        -1.2 -1.3 0 1   -0.4 -1.3 -0.7 1   0.4 -1.3 -0.7 1   1.2 -1.3 0 1
        -1.2 -0.43 0 1  -0.4 -0.43 -0.7 1  0.4 -0.43 -0.7 1  1.2 -0.43 0 1
        -1.2 0.43 0 1   -0.4 0.43 -0.7 1   0.4 0.43 -0.7 1   1.2 0.43 0 1
        -1.2 1.3 0 1    -0.4 1.3 -0.7 1    0.4 1.3 -0.7 1    1.2 1.3 0 1
      ]
  AttributeEnd
WorldEnd
```

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender nurbs-trim.rib
```

The image is written to `nurbs-trim.tif` in that folder.

## Known limitations

- `umin`, `umax`, `vmin` and `vmax` of `NuPatch` are not applied.
- Trim edges have no partial coverage: each piece of the patch or ray hit is kept or dropped.
- Under reyes, a part of a patch that the trim keeps can disappear when it lies between the points the dicer probes: the sense `"outside"` sheet of the sample renders nothing (GitHub #216). `Attribute "dice" "numprobes" [16 16]` on the patch works around it; the raytrace hider is not affected.
- Under reyes, sharp corners of a trim loop can get small rectangular notches, because a piece still crossing the loop at the eye-split limit is dropped; raytrace draws them clean (GitHub #223).
- Curves are flattened at a fixed 8 segments per knot span. A tight curve with few spans is drawn as a coarse polygon.

The RIB parser does not check the `TrimCurve` array lengths against `ncurves`, `order` and `n`. A wrong count reads the wrong values instead of reporting an error. Check that `knot` holds n + order values for every curve (GitHub #217).
{.warn}

## See also

- [Subdivision surfaces](/manual/reference/subdivision-surfaces): the other way to build a surface that is not a rectangle.
- [Solid modelling (CSG)](/manual/reference/solid-csg-operations): cutting solids rather than parameter space.
- [Blobbies](/manual/reference/blobby-implicit-surfaces): surfaces defined by fields.
