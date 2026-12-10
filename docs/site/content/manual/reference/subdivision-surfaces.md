---
title: "Subdivision surfaces"
---

A subdivision surface is a smooth surface defined by a polygon cage. Unlike a patch mesh, the cage needs no rectangular grid: faces can have any number of sides, so one mesh can describe a whole closed shape that would need many NURBS patches. openRender takes it with `SubdivisionMesh`, with two schemes, `"catmull-clark"` and `"loop"`. Tags mark edges, vertices and faces for special treatment: creases, sharp corners, holes and boundary rules. `HierarchicalSubdivisionMesh` adds per-face overrides of those tags.

## SubdivisionMesh

```
SubdivisionMesh scheme nvertices vertices tags nargs intargs floatargs ...parameterlist...
```

- `scheme` is `"catmull-clark"` or `"loop"`. Any other scheme is an error (`Unknown subdivision scheme`) and the mesh is not drawn.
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

This cube cage has two crease tags. `nargs` is read in pairs: the first tag takes 5 integers and 1 float, and so does the second. The integers are read in order from `intargs`: `1 5 7 0 1` is a closed chain of vertices around the bottom face, `3 4 6 2 3` one around the top face. The floats are read the same way from `floatargs`: sharpness 10 for each chain.

## The two schemes

`"catmull-clark"` is the general scheme. Faces may have any number of sides; faces that are not quads are split into quads first. A vertex inside the mesh may have any valence of 3 or more. The surface between the cage's vertices is evaluated as the limit surface of the scheme.

`"loop"` is the triangle scheme. It is meant for cages that are already triangulated, where Catmull-Clark would impose a quad structure. See [the Loop scheme](#the-loop-scheme) below for what openRender draws.

A face at a vertex shared by a single edge, or at a vertex whose faces do not fit together, is skipped with a warning (`Subdivision mesh has hanging vertex`, `Subdivision mesh is degenerate (face N)`). The rest of the mesh is drawn.

## Catmull-Clark tags

| Tag | Integers | Floats | Effect |
|---|---|---|---|
| `"hole"` | face indices | none | The listed faces are not drawn. They still shape their neighbours, so the edge of the hole is smooth, not torn. |
| `"crease"` | a chain of vertex indices | 1: sharpness | Every pair of consecutive vertices in the chain must be an edge of the mesh; those edges get the sharpness. Values above 10 are set to 10. |
| `"corner"` | vertex indices | 1 for all, or 1 per vertex | The listed vertices become sharp corners, pulled toward the cage. |
| `"interpolateboundary"` | none | none | Every boundary edge gets sharpness 10, so the surface reaches the boundary of the cage. |
| `"facevaryinginterpolateboundary"` | 1: 0, 1 or 2 | none | How facevarying data is interpolated at its seams. Default 2. |
| `"facevaryingpropagatecorners"` | 1: 0 or 1 | none | Used only when the facevarying boundary mode is 1. Default 0. |
| `"creasemethod"` | 1: 0 or 1 | none | How crease sharpness decreases at each subdivision step. Default 0. |

### Sharpness

Sharpness is not an on/off switch. At each subdivision step an edge's sharpness drops by 1, and the edge is sharp only while its sharpness is above 0. A sharpness of 1 or 2 therefore gives a soft, rounded fillet; 10 keeps the edge sharp through every step that matters and reads as a hard crease.

With `"creasemethod"` 1 (chaikin), at a vertex where exactly two sharp edges meet, each edge's new sharpness is a blend of three parts its own and one part the other edge's, minus 1. Creases of different sharpness then fade into each other along the chain instead of each on its own. Try it where creases meet. Method 0 (normal) subtracts 1 from each edge independently.

### Facevarying data

A facevarying variable, such as texture coordinates `st`, stores one value per face corner, so two faces that meet at a vertex can carry different values there. That difference is a seam. `"facevaryinginterpolateboundary"` decides what happens to it:

| Mode | Seams |
|---|---|
| 0 | Every seam is smoothed: the distinct values at a vertex are averaged. |
| 1 | Seams are smoothed, except at a corner of the mesh's own boundary when `"facevaryingpropagatecorners"` is 1. |
| 2 | Every distinct corner value is kept, so seams stay where they are. The default. |

### Open meshes

Without `"interpolateboundary"`, a quad that touches the boundary of an open mesh is not drawn. The visible surface stops short of the cage's edge, and a small open mesh in which every face touches the boundary draws nothing at all. Add the tag to open meshes.
{.warn}

### Errors in tags

- An unknown tag name is an error naming the tag (`Unknown subdivision tag`). The tag is skipped and the rest of the mesh is drawn.
- A `"crease"` pair that is not an edge of the mesh is an error naming the two vertices; the other edges of the chain still get the sharpness. A crease with other than one float is an error.
- A `"corner"` with a float count other than 1 or one per vertex is an error, and the tag is not applied.
- A `"hole"` with floats is an error; the faces are still holes.
- A bad argument to `"facevaryinginterpolateboundary"`, `"facevaryingpropagatecorners"` or `"creasemethod"` prints a warning and uses the default.

## The Loop scheme

`"loop"` takes meshes made only of triangles. A mesh with any other face prints a warning naming the first such face (`Loop subdivision requires an all-triangle mesh; face N has M vertices`) and draws nothing. openRender does not triangulate the mesh for you: if a Loop mesh is missing, look for that warning.

The triangles are refined twice with the Loop rules and drawn as a polygon mesh. The result is an approximation, not the limit surface. Tags are ignored for Loop meshes.

## HierarchicalSubdivisionMesh

This openRender call takes the arguments of a Catmull-Clark `SubdivisionMesh` plus four arrays of overrides: face indices, levels, tag names and values. Each override applies one tag to one face, ahead of the mesh-wide tags.

```
HierarchicalSubdivisionMesh "catmull-clark"
  [ 4 4 4 4 4 4 4 4 4 ]
  [
    0 1 5 4
    1 2 6 5
    2 3 7 6
    4 5 9 8
    5 6 10 9
    6 7 11 10
    8 9 13 12
    9 10 14 13
    10 11 15 14
  ]
  ["interpolateboundary"] [0 0] [] []
  [4] [0] ["hole"] [0.0]
  "P" [
    -0.6  0.6 0   -0.2  0.6 0    0.2  0.6 0    0.6  0.6 0
    -0.6  0.2 0   -0.2  0.2 0    0.2  0.2 0    0.6  0.2 0
    -0.6 -0.2 0   -0.2 -0.2 0    0.2 -0.2 0    0.6 -0.2 0
    -0.6 -0.6 0   -0.2 -0.6 0    0.2 -0.6 0    0.6 -0.6 0
  ]
```

This 3 by 3 grid of quads keeps the mesh-wide `"interpolateboundary"` and makes face 4, the centre one, a hole. It is the mesh of `examples/rib/tests/subdiv-hierarchical-override-raytrace.rib`. A second example, `subdiv-hierarchical-tag-override-precedence-raytrace.rib`, gives one face facevarying mode 2 while the rest of the mesh uses mode 0.

- Only `"catmull-clark"` is accepted.
- The four override arrays must have the same length. Otherwise the call is an error and nothing is drawn.
- An override takes effect only at level 0. An override at a higher level is accepted and has no effect: openRender evaluates the deeper levels as the limit surface and never builds a mesh for level 1 or 2 that such an override could change.
- An override of a face that does not exist, or with a negative level, prints a warning and is skipped. An override with an unknown tag prints a warning and is skipped. The rest of the mesh is drawn.
- The override tags: `"hole"` removes the face; `"crease"` sets the value on every edge of the face (at most 10); `"corner"` sets it on every vertex of the face; `"interpolateboundary"` turns the tag on for the whole mesh; `"facevaryinginterpolateboundary"`, `"facevaryingpropagatecorners"` and `"creasemethod"` set the value for that face only.

## Motion and other features

No hider contains subdivision code. Every hider reaches a subdivision mesh through the same interface as any other primitive.

- **Motion blur.** A mesh under a moving transform (`Translate` or `Rotate` in a motion block) is blurred under the reyes and raytrace hiders. A mesh written twice inside a `MotionBegin` block, with a different `"P"` each time, keeps both time samples and is deformation blurred; `examples/rib/presentation/08_subdiv_organic_starfish_coral_mblur.rib` shows both kinds.
- **CSG.** Catmull-Clark and Loop meshes can be operands of a solid. A closed mesh encloses a volume; see [Solid modelling (CSG)](/manual/reference/solid-csg-operations).
- **Instancing.** Both schemes work inside `ObjectBegin`/`ObjectEnd` and with `ObjectInstance`.
- **RIB output.** The RIB writer writes `SubdivisionMesh` and `HierarchicalSubdivisionMesh` back out, overrides included.
- **Photon maps.** Subdivision meshes take part in a photon pass like any other geometry.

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

- Without `"interpolateboundary"`, boundary faces of an open Catmull-Clark mesh are not drawn (see [Open meshes](#open-meshes)).
- A corner's sharpness loses its fractional part after the first subdivision step: 1.9 renders as 1 (GitHub #218).
- The Loop scheme ignores tags without a warning (GitHub #220), takes triangles only, and draws a fixed two-level refinement rather than the limit surface.
- `HierarchicalSubdivisionMesh` accepts only Catmull-Clark meshes, and overrides above level 0 have no effect.
- Crease sharpness is limited to 10.

## See also

- [Solid modelling (CSG)](/manual/reference/solid-csg-operations): subdivision meshes as operands of a solid.
- [NURBS and trim curves](/manual/reference/nurbs-trim-curves): the patch-based way to build a surface that is not a rectangle.
- [Blobbies](/manual/reference/blobby-implicit-surfaces): smooth surfaces defined by fields rather than by a cage.
