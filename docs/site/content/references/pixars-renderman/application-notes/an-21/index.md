---
title: "Application Note #21 — Using Level of Detail"
weight: 21
sidebar: references
---

An object far from the camera covers a few pixels, yet a detailed model of it costs as much to read, dice and shade as
when it fills the frame. Level of detail lets a scene give several versions of one object and lets the renderer pick, for
each frame, the one that suits the object's size on screen. Near the boundary between two versions both are drawn
partly, so the switch does not pop from one frame to the next.

## What is standard

Level of detail is part of RISpec 3.2 and uses three requests:

| Request | Scope | Meaning |
|---|---|---|
| `Detail [xmin xmax ymin ymax zmin zmax]` | attribute | the bound of the object, in the current coordinate system; its size on screen is the object's detail |
| `DetailRange [minvisible lowertransition uppertransition maxvisible]` | attribute | the range of detail in which the representations that follow are drawn |
| `RelativeDetail scale` | option | a factor applied to every detail, to trade quality for speed across a whole scene |

openRender implements `Detail` and `DetailRange` as RISpec describes them. `RelativeDetail` is accepted and stored, and a
shader can read it with `option("RelativeDetail", ...)`, but openRender does not multiply the detail by it: changing it
has no effect on which representation is drawn (GitHub #263).
{.warn}

## How openRender measures detail

`Detail` projects the eight corners of the bound to the screen at once, using the camera of the current frame, and takes
the area in pixels that the box covers. That number is the detail of everything that follows in the attribute block,
until the next `Detail`. When a corner of the box lies behind the camera, the detail is infinite, so the most detailed
representation is chosen. Without any `Detail`, the detail is 0.

`DetailRange` compares the current detail with its four numbers when the request is read:

| Detail | What happens to the geometry that follows |
|---|---|
| below `minvisible` or above `maxvisible` | discarded at once; it is never stored |
| between `minvisible` and `lowertransition` | drawn, fading in: from not at all at `minvisible` to fully at `lowertransition` |
| between `lowertransition` and `uppertransition` | drawn fully |
| between `uppertransition` and `maxvisible` | drawn, fading out: from fully at `uppertransition` to not at all at `maxvisible` |

Give `Detail` before the `DetailRange` requests it applies to, and put each representation in its own attribute block, so
that each one has its own range. Make the ranges meet: one version's transition up should be the next one's transition
down, so that their fades add up to one object.

The fade is a dissolve: in the transition, each pixel sample draws the representation or not according to a random value
of its own compared with the representation's share. The reyes hider and the raytrace hider fade this way. The zbuffer
hider has no fade: in a transition it draws the representation fully.

## An example

Eight copies of one object recede from the camera. Each declares its bound once and offers three versions: a red sphere
for large detail, a green octahedron for medium and a blue cube for small. The ranges are in pixels of screen area:

```
AttributeBegin
  Translate -1 -0.5 5
  Detail [-1 1 -1 1 -1 1]
  AttributeBegin
    DetailRange [9000 14000 1e30 1e30]
    Color [0.9 0.25 0.2]
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    DetailRange [1500 2500 9000 14000]
    Color [0.3 0.8 0.3]
    PointsPolygons [3 3 3 3 3 3 3 3] [0 2 4  2 1 4  1 3 4  3 0 4  2 0 5  1 2 5  3 1 5  0 3 5]
        "P" [1 0 0  -1 0 0  0 1 0  0 -1 0  0 0 -1  0 0 1]
  AttributeEnd
  AttributeBegin
    DetailRange [0 0 1500 2500]
    Color [0.25 0.4 0.9]
    PointsPolygons [4 4 4 4 4 4] [0 1 3 2  2 3 7 6  6 7 5 4  4 5 1 0  1 5 7 3  4 0 2 6]
        "P" [-0.8 -0.8 -0.8  0.8 -0.8 -0.8  -0.8 0.8 -0.8  0.8 0.8 -0.8  -0.8 -0.8 0.8  0.8 -0.8 0.8  -0.8 0.8 0.8  0.8 0.8 0.8]
  AttributeEnd
AttributeEnd
```

At 320 × 240 with a 40° field of view, the nearest copy (5 units away) has a detail of about 27000 pixels and the farthest
(38 units) about 400. The copies at 7 and 16 units fall inside transitions, so they show two versions dissolved into each
other.

![Eight objects receding into the distance: near ones are red spheres, middle ones green octahedra, far ones blue cubes; two of them are a speckled mix of two shapes.](lod.png)

The whole scene, `lod.rib`, repeats that block for the eight positions after a camera and two lights:

```
Format 320 240 1
PixelSamples 4 4
Display "lod.tif" "file" "rgb"
Projection "perspective" "fov" 40
WorldBegin
  LightSource "ambientlight" 1 "float intensity" [0.25]
  LightSource "distantlight" 2 "point from" [-1 2 -3] "point to" [0 0 0] "float intensity" [0.9]
  Surface "plastic"
  ...
WorldEnd
```

## Level of detail with procedural primitives

The real saving comes when the detailed version is not even read unless it is needed. Put each version in a procedural
primitive (`Procedural "DelayedReadArchive"`, `"RunProgram"` or `"DynamicLoad"`) inside its `DetailRange` block: a version
whose range excludes the current detail is discarded before its procedural is ever expanded, and the one that is drawn is
expanded only when the renderer reaches its bound. A `RunProgram` or `DynamicLoad` procedural is also told the screen area
of its own bound when it is expanded, so it can choose how much to generate by itself.

## What level of detail does not do

- It does not simplify a model: every version is one you supply.
- It does not change shading rate or dicing. A small object is already diced coarsely because it is small on screen; level
  of detail only chooses which description is used.
- It is decided per frame from the camera: an object that changes size during a motion-blurred frame keeps one choice
  for the whole frame.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-21" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-21" "RISpec 3.3 draft" >}}
