---
title: "The RenderMan Overview"
sidebar: references
---

In 1993 Pixar published a short paper that explained why the RenderMan Interface existed. It is not a technical document: the
[specification](/references/renderman-rispec) is. It is the case for having a standard at all, and it still describes the
place openRender occupies.

## What the paper argued

Interactive workstations of the time drew shaded polygons in real time, and the paper treated that as a stage, not an end point.
The goal it named was a picture as convincing as a photograph, made by an ordinary computer. Rendering research had settled
enough for that to be practical, so the work left to do was elsewhere: in describing scenes well enough to render them that way.

Its central point was that shape alone is not enough. A model that is to look real must also say what its surfaces are made of,
where the light comes from and what it passes through on the way. The paper put the cost of a realistic picture mostly in
shading, so a scene description had to give materials and lights as much care as geometry. That is why the interface has a
programmable shading language and does not stop at a fixed lighting model.

It then argued for one fixed boundary between programs that build scenes and programs that render them. With a standard there, a
modeller could be written once for any renderer, and a renderer could improve without every modeller changing. The comparison it
drew was with page description in desktop publishing, where one shared language let layout programs and printers develop
separately.

The interface itself was meant to be small, consistent and mathematically sound. It covered geometry (polygons, patches,
NURBS, solids built from other solids), visual attributes written in the shading language, and the camera and image. It left out
on purpose everything about interaction: windows, input, picking, text. It was meant to be fed by existing modellers, with room left for what a renderer
could add, such as ray tracing and motion blur.

## Where openRender stands

openRender is a renderer on the far side of that boundary, and it keeps both of the interface's forms:

- **RIB.** `orender` renders a RIB file or a RIB stream, so any program that writes RIB can drive it.
- **The C interface.** Programs link openRender's libraries and call the `Ri` procedures declared in `ri.h`. The same calls can
  write RIB instead of rendering: `RiBegin` with a file name writes that file.
- **Scripting.** `prman.py` and `prman.lua` write RIB from Python and Lua, to a file or straight to a renderer's input.

The parts the paper insisted on are there:

- **Shading as a language.** Shaders are written in the RenderMan Shading Language and compiled with `oshader`, to bytecode for
  openRender's interpreter or to native code through LLVM. See
  [Installing / running openRender](/manual/reference/installing-and-running#compiling-shaders).
- **Geometry beyond polygons.** NURBS with trim curves, subdivision surfaces, quadrics, blobbies and solids. See
  [NURBS and trim curves](/manual/reference/nurbs-trim-curves) and [Solid modelling (CSG)](/manual/reference/solid-csg-operations).
- **Room to grow.** Ray tracing, motion blur, depth of field, area lights and global illumination all work behind the same
  interface. How complete openRender is today, section by section, is on the
  [RISpec page](/references/renderman-rispec).

Photorealistic rendering on a desktop machine, the paper's goal, is what openRender does: it is free software (LGPL 2.1) that
runs on an ordinary computer. Its interactive tool, [orender-wire](/tools/orender-wire), draws a RIB scene as a wireframe to help
place the camera, and leaves the picture to `orender`.

RenderMan® is a registered trademark of Pixar.

{{< pixar-original "/references/pixars-renderman/overview-pixar" >}}
