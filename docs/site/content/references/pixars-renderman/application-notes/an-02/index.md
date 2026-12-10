---
title: "Application Note #2 — Creating a Properly Structured RIB File"
weight: 2
sidebar: references
---

A RIB file is more useful when a program other than the renderer can find its way around it: a render queue that wants
to know how many frames there are, a tool that swaps one model for another, a person reading it. RenderMan's answer is
two kinds of structure. The first is the nesting of the requests themselves (frames, the world, attribute and transform
blocks). The second is a set of comment lines starting with `##`, the RIB structuring conventions of the RenderMan
Interface Specification 3.2, Appendix D. This page says what openRender does with each.

## What openRender writes

When a program calls `RiBegin()` with a file name, openRender's RIB writer starts the file with three structure
comments:

```
##RenderMan RIB-Structure 1.1
##Creator openRender <version>
##CreationDate <date and time>
```

`RiArchiveRecord()` adds lines of its own. Its first argument chooses the kind:

| Type | Written as |
|---|---|
| `RI_COMMENT` (`"comment"`) | `#` followed by the text and a newline |
| `RI_STRUCTURE` (`"structure"`) | `##` followed by the text and a newline |
| `RI_VERBATIM` (`"verbatim"`) | the text and a newline |

So a program can write any structure comment the conventions define:

```
RiArchiveRecord(RI_STRUCTURE, "Scene %s", "office");
RiArchiveRecord(RI_STRUCTURE, "Frames %d", 24);
RiArchiveRecord(RI_COMMENT, "camera from the layout pass");
```

The specification says verbatim text gets no newline; openRender's writer adds one. Any other type is an error and
writes nothing.

## What openRender reads

The RIB reader treats `##` lines as comments: it skips them like any other line that starts with `#`. Nothing in a
structure comment changes how openRender renders a file, so a file with no structure comments renders exactly as the
same file with them. The `##Include`, `##Shaders` or `##CapabilitiesNeeded` conventions, for example, have no effect.

One kind of comment is passed on: a line starting with `#!`. When a C program reads a RIB file with
`RiReadArchive(name, callback, RI_NULL)`, openRender calls `callback` once for each `#!` line, with the text that follows
the `#!` as its only argument. A program can use that to find its own markers in a file. This is openRender's own
convention, not the specification's: there the callback receives the record type and the text of every user data record
and structure comment. `##` lines never reach the callback.

The `version` request that some writers put at the top of a file (`version 3.04`) is accepted and ignored. When
openRender renders, `RiArchiveRecord()` does nothing.

## The structure openRender does use

The block structure of the requests is what organises a file for openRender:

- **Frames.** Each `FrameBegin n` ... `FrameEnd` is one image. `orender -f` renders some of them only: `-f 5` renders frame
  5, `-f 1:10` frames 1 to 10, `-f 1:2:10` every second frame from 1 to 10 (frames 1, 3, 5, 7 and 9). The frames left out
  are read but not rendered.
- **Options before the world.** Whatever a frame sets before `WorldBegin` (resolution, camera, display) belongs to that
  frame; put it inside `FrameBegin`/`FrameEnd` so one frame's settings do not leak into the next.
- **Attribute blocks.** Put each object, with its shaders and transformation, in its own `AttributeBegin`/`AttributeEnd`
  block, so it can be cut out, replaced or moved without touching its neighbours.
- **Archives.** `ReadArchive "file.rib"` reads another RIB file in place, found on the archive search path
  (`Option "searchpath" "string archive"`). `ArchiveBegin`/`ArchiveEnd` records a fragment inside the file for later
  `ReadArchive` calls, and `DelayedReadArchive` reads a file only when the renderer reaches its bound (see
  [RIB resources](/manual/reference/rib-resources)).
- **Names.** `Attribute "identifier" "name" ["chair"]` names the objects that follow. openRender prints the name in
  front of every error and warning about them, and a shader can read it with `attribute("identifier:name", s)`.

## An example

A file laid out this way:

```
##RenderMan RIB-Structure 1.1
##Scene office
##Frames 2
Option "searchpath" "string archive" ["models:@"]
FrameBegin 1
    Format 640 480 1
    Display "office.0001.tif" "file" "rgba"
    Projection "perspective" "fov" [45]
    Translate 0 -1.5 8
    WorldBegin
        LightSource "ambientlight" 1 "float intensity" [0.2]
        LightSource "distantlight" 2 "point from" [1 4 -2] "point to" [0 0 0]
        AttributeBegin
            Attribute "identifier" "name" ["desk"]
            ReadArchive "desk.rib"
        AttributeEnd
        AttributeBegin
            Attribute "identifier" "name" ["chair"]
            Translate 1.2 0 -0.5
            ReadArchive "chair.rib"
        AttributeEnd
    WorldEnd
FrameEnd
FrameBegin 2
    ...
FrameEnd
```

The `##` lines are for the tools that manage the file; openRender reads past them. The search path line keeps the models
in their own directory: `@` stands for the path as it was before, so the default directories are still searched after
`models` (see [Search paths](/manual/reference/options#search-paths)).

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-02" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-02" "RISpec 3.3 draft" >}}
