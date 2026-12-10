---
title: "Application Notes"
sidebar: references
---

Pixar wrote its application notes in the 1990s to explain parts of the RenderMan Interface and of its own renderer,
PhotoRealistic RenderMan. Each page below takes one note: what it is about, which parts are standard RenderMan Interface and which
were PhotoRealistic RenderMan's own, and how to do the same in openRender. There is no note #5 in this collection.

- [#1 — A Brief Introduction to The RenderMan Interface](/references/pixars-renderman/application-notes/an-01): a first scene,
  and the ideas behind options, attributes, transformations and shaders.
- [#2 — Creating a Properly Structured RIB File](/references/pixars-renderman/application-notes/an-02): the comment conventions
  that let other programs read the layout of a RIB file.
- [#3 — How to Render Quickly Using PhotoRealistic RenderMan](/references/pixars-renderman/application-notes/an-03): the settings
  that trade image quality for rendering time.
- [#4 — The RenderMan Client Library and RIB](/references/pixars-renderman/application-notes/an-04): writing RIB from a C program
  through the interface library.
- [#6 — Simulating Reflections in a Flat Surface](/references/pixars-renderman/application-notes/an-06): mirror reflections made
  with a texture rendered from the mirrored camera.
- [#7 — Reserved RenderMan Parameter Names](/references/pixars-renderman/application-notes/an-07): the parameter names the
  interface already gives a meaning to.
- [#8 — RenderMan Quick Reference](/references/pixars-renderman/application-notes/an-08): every interface call on a few pages.
- [#9 — PhotoRealistic RenderMan Options and Attributes](/references/pixars-renderman/application-notes/an-09): the renderer's own
  settings, set with `Option` and `Attribute`.
- [#10 — The Viewing Transformation](/references/pixars-renderman/application-notes/an-10): placing and aiming the camera, and
  how the camera transformation is built.
- [#11 — Modeling for Efficient Rendering](/references/pixars-renderman/application-notes/an-11): how the way a model is built
  changes rendering time and memory.
- [#12 — Using Displacement Shaders](/references/pixars-renderman/application-notes/an-12): moving a surface with a shader, and
  telling the renderer how far it may move.
- [#13 — Properties of RenderMan Noise Functions](/references/pixars-renderman/application-notes/an-13): the range and the
  statistics of the noise functions' values.
- [#14 — Interrogating PhotoRealistic RenderMan Shaders and Pixar Looks](/references/pixars-renderman/application-notes/an-14):
  reading a compiled shader's name, type and parameters from a program.
- [#15 — Making Shadows with RenderMan](/references/pixars-renderman/application-notes/an-15): shadow depth maps, from rendering
  one to looking it up in a light shader.
- [#16 — Cellnoise](/references/pixars-renderman/application-notes/an-16): a noise function that is constant over each unit cell.
- [#17 — Converting Shaders to use new Shading Language Features](/references/pixars-renderman/application-notes/an-17): updating
  older shaders to the newer types and functions of the language.
- [#18 — Using the RiPoints Primitive](/references/pixars-renderman/application-notes/an-18): large numbers of small particles
  drawn as points.
- [#19 — Using the RiCurves Primitive](/references/pixars-renderman/application-notes/an-19): thin ribbons for hair, fur and grass.
- [#20 — Writing Atmosphere Shaders](/references/pixars-renderman/application-notes/an-20): volume shaders for fog and light in
  the air.
- [#21 — Using Level of Detail](/references/pixars-renderman/application-notes/an-21): giving one object several models and
  letting its size on screen choose between them.
- [#22 — Class Specifiers for Primitive Variables](/references/pixars-renderman/application-notes/an-22): how many values a
  primitive variable takes and how they are interpolated over the surface.
- [#23 — Using Procedural Primitives in PhotoRealistic RenderMan](/references/pixars-renderman/application-notes/an-23): geometry
  produced on demand by an archive, a program or a plug-in.
- [#24 — Using Arbitrary Output Variables in PhotoRealistic RenderMan, with Applications](/references/pixars-renderman/application-notes/an-24):
  writing values computed by shaders to extra images.
- [#25 — Basic Shader Antialiasing](/references/pixars-renderman/application-notes/an-25): keeping procedural patterns from
  aliasing by filtering them in the shader.
- [#26 — Soft Shadows in PhotoRealistic RenderMan](/references/pixars-renderman/application-notes/an-26): shadows with soft edges
  from lights that have a size.
- [#27 — Smooth Derivatives in PhotoRealistic RenderMan](/references/pixars-renderman/application-notes/an-27): how derivatives
  are computed across a surface, and keeping them free of seams.
- [#28 — Using the Subdivision Mesh Primitive](/references/pixars-renderman/application-notes/an-28): smooth surfaces from a
  polygon control mesh, with creases and corners.
- [#29 — Fractional Matte Objects](/references/pixars-renderman/application-notes/an-29): objects that cut a partly transparent
  hole in the image.
- [#30 — Interpreting Frame Statistics](/references/pixars-renderman/application-notes/an-30): reading the statistics the renderer
  prints after a frame.
- [#31 — Blobby Implicit Surfaces](/references/pixars-renderman/application-notes/an-31): smooth shapes that merge, defined by
  fields added together.
{.index}
