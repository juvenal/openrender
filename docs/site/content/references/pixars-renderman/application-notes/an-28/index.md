---
title: "Application Note #28 — Using the Subdivision Mesh Primitive"
weight: 28
sidebar: references
---

openRender draws subdivision surfaces with `SubdivisionMesh`, as the RenderMan Interface Specification 3.2 defines it. Everything about it in openRender is on one page of the manual: [Subdivision surfaces](/manual/reference/subdivision-surfaces). This note only points you to the parts of that page you will need.

- **The statement and its tag arrays.** How `nvertices`, `vertices`, `tags`, `nargs`, `intargs` and `floatargs` fit together, with a cube cage that has creases: [SubdivisionMesh](/manual/reference/subdivision-surfaces#subdivisionmesh).
- **Schemes.** `"catmull-clark"`, the only scheme RISpec defines, and `"loop"` for triangle cages. Any other scheme is an error and the mesh is not drawn: [The two schemes](/manual/reference/subdivision-surfaces#the-two-schemes) and [The Loop scheme](/manual/reference/subdivision-surfaces#the-loop-scheme).
- **Tags.** `"hole"`, `"crease"`, `"corner"` and `"interpolateboundary"` from RISpec, and the facevarying and crease-method tags: [Catmull-Clark tags](/manual/reference/subdivision-surfaces#catmull-clark-tags).
- **Open meshes.** What happens at the boundary of a cage that is not closed: [Open meshes](/manual/reference/subdivision-surfaces#open-meshes).
- **Texture coordinates.** `facevarying` data, such as `st` coordinates with seams, has tags of its own: [Facevarying data](/manual/reference/subdivision-surfaces#facevarying-data). For the classes themselves, see [Application Note #22](/references/pixars-renderman/application-notes/an-22).
- **Per-face overrides.** `HierarchicalSubdivisionMesh`, which openRender adds: [HierarchicalSubdivisionMesh](/manual/reference/subdivision-surfaces#hierarchicalsubdivisionmesh).
- **Motion blur, CSG, instancing.** [Motion and other features](/manual/reference/subdivision-surfaces#motion-and-other-features).
- **What does not work yet.** [Known limitations](/manual/reference/subdivision-surfaces#known-limitations).

The page also has a scene you can render: [Example](/manual/reference/subdivision-surfaces#example).

## Compatibility

`SubdivisionMesh` with the `"catmull-clark"` scheme and the four standard tags is part of RISpec 3.2. The `"loop"` scheme, the facevarying and crease-method tags and `HierarchicalSubdivisionMesh` go beyond it.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-28" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-28" "RISpec 3.3 draft" >}}
