---
title: "Basics, Running openRender"
---

openRender renders a description of a scene: its geometry (polygons, NURBS, subdivision surfaces, ...), how surfaces look (colour, opacity, shaders), the camera (resolution, focal parameters) and the transformations that place everything.

Every RenderMan command has a text form, used in RIB files, and a C function form; both give the same result:

```
Rotate 90 1 0 0          # RIB
RiRotate(90, 1, 0, 0);   /* C */
```

To render a RIB file:

```
orender scene.rib
```

To drive openRender from a program, include `ri.h`.
