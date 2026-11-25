---
title: "Subdivision surfaces"
---

A subdivision surface is a smooth surface defined by a polygon cage. openRender takes it with `SubdivisionMesh`, with two schemes, `"catmull-clark"` and `"loop"`. Tags mark edges, vertices and faces for special treatment: creases, sharp corners, holes and boundary rules. `HierarchicalSubdivisionMesh` adds per-face overrides of those tags.

## SubdivisionMesh

```
SubdivisionMesh scheme nvertices vertices tags nargs intargs floatargs ...parameterlist...
```

- `scheme` is `"catmull-clark"` or `"loop"`. Any other scheme is an error and the mesh is not drawn.
- `nvertices` gives the vertex count of each face. `vertices` lists the vertex indices of all faces.
- `tags` is an array of tag names. `nargs` holds two numbers per tag: how many integers and how many floats it takes from `intargs` and `floatargs`.
- The four tag arrays must always be written. A mesh with no tags uses `[] [] [] []`.
- The parameter list must include `"P"`.

```
SubdivisionMesh "catmull-clark" [4 4 4 4 4 4]
  [0 2 3 1  4 6 7 5  5 1 3 4  2 0 7 6  6 4 3 2  1 5 7 0]
  ["crease" "crease"] [5 1  5 1] [1 5 7 0 1  3 4 6 2 3] [10 10]
  "P" [25 -25 -25  25 25 -25  25 -25 25  25 25 25
       -25 25 25  -25 25 -25  -25 -25 25  -25 -25 -25]
```

This cube cage has two crease tags. Each takes 5 integers (a closed chain of 5 vertex indices around the bottom or top face) and 1 float (the sharpness).

## Catmull-Clark tags

| Tag | Integers | Floats | Effect |
|---|---|---|---|
| `"hole"` | face indices | none | The listed faces are not drawn. |
| `"crease"` | a chain of vertex indices | 1: sharpness | Every pair of consecutive vertices in the chain must be an edge of the mesh; those edges get the sharpness. Values above 10 are set to 10. An edge that does not exist is reported as an error. |
| `"corner"` | vertex indices | 1 for all, or 1 per vertex | The listed vertices become sharp corners. Any other float count is an error. |
| `"interpolateboundary"` | none | none | Every boundary edge gets sharpness 10, so the surface reaches the boundary of the cage. |
| `"facevaryinginterpolateboundary"` | 1: 0, 1 or 2 | none | How facevarying data is interpolated at boundaries. Default 2. |
| `"facevaryingpropagatecorners"` | 1: 0 or 1 | none | Used only when the facevarying boundary mode is 1. Default 0. |
| `"creasemethod"` | 1: 0 or 1 | none | How crease sharpness decreases at each subdivision step: 0 (normal) lowers it by 1; 1 (chaikin) blends it with the other sharp edge at a crease vertex. Default 0. |

A bad argument to one of the last three tags prints a warning and uses the default. An unknown tag name is an error.

Without `"interpolateboundary"`, a face that touches the boundary of an open mesh is not drawn. A small open mesh in which every face touches the boundary draws nothing at all. Add the tag to open meshes.
{.warn}

## The Loop scheme

`"loop"` takes meshes made only of triangles. A mesh with any other face prints a warning and draws nothing. The triangles are refined twice with the Loop rules and drawn as a polygon mesh; the result is an approximation, not the limit surface. Tags are ignored for Loop meshes.

## HierarchicalSubdivisionMesh

This openRender call takes the arguments of a Catmull-Clark `SubdivisionMesh` plus four arrays of overrides: face indices, levels, tag names and values. The four arrays must have the same length, or the call is an error.

```
HierarchicalSubdivisionMesh "catmull-clark" [4 4 4 4]
  [0 1 4 3  1 2 5 4  3 4 7 6  4 5 8 7]
  ["interpolateboundary" "facevaryinginterpolateboundary"] [0 0  1 0] [0] []
  [0] [0] ["facevaryinginterpolateboundary"] [2.0]
  "P" [-0.6 0.6 0  0 0.6 0  0.6 0.6 0
       -0.6 0 0  0 0 0  0.6 0 0
       -0.6 -0.6 0  0 -0.6 0  0.6 -0.6 0]
  "facevarying float[2] st" [
    0.0 1.0  0.5 1.0  1.0 0.0  0.0 0.5
    0.5 1.0  1.0 1.0  1.0 0.5  0.0 1.0
    0.0 0.5  1.0 1.0  0.5 0.0  0.0 0.0
    0.3 0.3  1.0 0.5  1.0 0.0  0.5 0.0
  ]
```

Here face 0, at level 0, uses facevarying boundary mode 2 while the rest of the mesh uses mode 0. The mesh is the one in the test scene `examples/rib/tests/subdiv-hierarchical-tag-override-precedence-raytrace.rib`.

- Only `"catmull-clark"` is accepted.
- An override takes effect only at level 0. An override at a higher level is accepted and has no effect.
- An override of a face that does not exist, or with a negative level, prints a warning and is skipped. The rest of the mesh is drawn.
- The override tags: `"hole"` removes the face; `"crease"` sets the value on every edge of the face (at most 10); `"corner"` sets it on every vertex of the face; `"interpolateboundary"` turns the tag on for the whole mesh; `"facevaryinginterpolateboundary"`, `"facevaryingpropagatecorners"` and `"creasemethod"` set the value for that face only, ahead of the mesh-wide tag.

## Hiders and motion

No hider contains subdivision code. Every hider reaches a subdivision mesh through the same interface as any other primitive. A subdivision mesh under transform motion (a `MotionBegin` block around `Translate` or `Rotate`) is motion blurred under the reyes and raytrace hiders. Facevarying data keeps a distinct value for each face corner at a shared vertex, so seams in texture coordinates are preserved.

## Example

{{< figs >}}
{{< fig src="images/subdivision.png" caption="The killeroo, and one cube cage three times: no tags (left), creases on the top and bottom edge loops (middle), sharp corners (right)." alt="The killeroo kangaroo model seen from the side, with an orange blob, a green sharp-rimmed drum and a blue cube with pinned corners on the floor in front of it" >}}
{{< /figs >}}

The killeroo is `geometry/killeroo.rib`, a model made of 466 Catmull-Clark `SubdivisionMesh` statements. The scene reads it with `Geometry "killeroo"`, which finds the file on the geometry search path. The three cubes use the cage above with no tags, with the two crease tags, and with this corner tag:

```
["corner"] [8 1] [0 1 2 3 4 5 6 7] [10]
```

## Recreate this image

The scene uses the raytrace hider and the shipped `plastic`, `matte`, `ambientlight` and `distantlight` shaders, so there is nothing to compile. It reads the killeroo with `Geometry "killeroo"`, so `GEOMETRIES` points at the checkout's `geometry` folder.

The scene, `subdivision.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# The killeroo (geometry/killeroo.rib, Catmull-Clark subdivision meshes) seen from the side,
# with three copies of one closed 8-vertex cube cage in front of it:
#   left:   no tags (the cage subdivides to a rounded blob)
#   middle: "crease" on the top and bottom edge loops, sharpness 10 (a sharp-rimmed drum)
#   right:  "corner" on all eight vertices, sharpness 10 (the corners stay pinned)
# Meant for the raytrace hider. Needs GEOMETRIES to point at the repository's geometry/ directory.
Hider "raytrace"
Display "subdivision.tif" "file" "rgb"
Format 640 480 1
PixelSamples 2 2
Projection "perspective" "fov" 30
Translate 0 0 760
Rotate -15 1 0 0
Rotate -90 1 0 0
Rotate 90 0 0 1
Translate 0 50 90

WorldBegin
  LightSource "ambientlight" 1 "intensity" [0.15]
  LightSource "distantlight" 2 "intensity" [0.85] "from" [300 250 400] "to" [0 0 0]
  LightSource "distantlight" 3 "intensity" [0.3] "from" [200 -300 100] "to" [0 0 0]

  # Floor
  AttributeBegin
    Color [0.5 0.5 0.5]
    Surface "matte"
    Polygon "P" [-1000 -1000 -141.5  1000 -1000 -141.5  1000 1000 -141.5  -1000 1000 -141.5]
  AttributeEnd

  # The killeroo
  AttributeBegin
    Color [0.85 0.8 0.7]
    Surface "matte"
    Geometry "killeroo"
  AttributeEnd

  Sides 2
  Surface "plastic"

  # Left: no tags
  AttributeBegin
    Translate 220 60 -116.5
    Color [0.9 0.45 0.1]
    SubdivisionMesh "catmull-clark" [4 4 4 4 4 4]
      [0 2 3 1  4 6 7 5  5 1 3 4  2 0 7 6  6 4 3 2  1 5 7 0]
      [] [] [] []
      "P" [25 -25 -25  25 25 -25  25 -25 25  25 25 25
           -25 25 25  -25 25 -25  -25 -25 25  -25 -25 -25]
  AttributeEnd

  # Middle: creases along the top and bottom edge loops
  AttributeBegin
    Translate 220 -50 -116.5
    Color [0.2 0.6 0.3]
    SubdivisionMesh "catmull-clark" [4 4 4 4 4 4]
      [0 2 3 1  4 6 7 5  5 1 3 4  2 0 7 6  6 4 3 2  1 5 7 0]
      ["crease" "crease"] [5 1  5 1] [1 5 7 0 1  3 4 6 2 3] [10 10]
      "P" [25 -25 -25  25 25 -25  25 -25 25  25 25 25
           -25 25 25  -25 25 -25  -25 -25 25  -25 -25 -25]
  AttributeEnd

  # Right: sharp corners on all eight vertices
  AttributeBegin
    Translate 220 -160 -116.5
    Color [0.15 0.45 0.9]
    SubdivisionMesh "catmull-clark" [4 4 4 4 4 4]
      [0 2 3 1  4 6 7 5  5 1 3 4  2 0 7 6  6 4 3 2  1 5 7 0]
      ["corner"] [8 1] [0 1 2 3 4 5 6 7] [10]
      "P" [25 -25 -25  25 25 -25  25 -25 25  25 25 25
           -25 25 25  -25 25 -25  -25 -25 25  -25 -25 -25]
  AttributeEnd
WorldEnd
```

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
export GEOMETRIES="$R/geometry"
$R/build/src/orender/orender subdivision.rib
```

The image is written to `subdivision.tif` in that folder.

## Known limitations

- Without `"interpolateboundary"`, boundary faces of an open Catmull-Clark mesh are not drawn (see the caveat above).
- A corner's sharpness loses its fractional part after the first subdivision step: 1.9 renders as 1 (GitHub #218).
- The Loop scheme ignores tags without a warning (GitHub #220), takes triangles only, and draws a fixed two-level refinement rather than the limit surface.
- `HierarchicalSubdivisionMesh` accepts only Catmull-Clark meshes, and overrides above level 0 have no effect.
- Crease sharpness is limited to 10.
