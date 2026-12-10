---
title: "Application Note #4 — The RenderMan Client Library and RIB"
weight: 4
sidebar: references
---

A program that describes scenes through the RenderMan C interface can do two things with them: hand them straight to the
renderer, or write them out as RIB to render later, elsewhere or many times. With openRender the choice is made by the
argument of `RiBegin()`; every other call in the program stays the same.

## Choosing the destination

| `RiBegin(...)` | What happens to the calls |
|---|---|
| `RiBegin(RI_NULL)` | openRender renders them in this process |
| `RiBegin("scene.rib")` | they are written to `scene.rib` as RIB |
| `RiBegin("\|orender")` | they are written as RIB into a pipe to the command after the `\|`; `orender` with no file name reads its standard input, so this renders in a separate process |

A name that starts with `#` is reserved for openRender's own use (`orender` passes frame ranges and network settings this
way) and renders in this process.

`RiEnd()` finishes the session and closes the file or the pipe. One session is open at a time: calling `RiBegin()` again
before `RiEnd()` is an error.

## Writing RIB

The file the writer produces is plain text, one request per line, with three structure comments at the top (see
[Application Note #2](/references/pixars-renderman/application-notes/an-02/)). `RiArchiveRecord()` adds comments and
structure comments of your own.

openRender writes only the text encoding of RIB. PhotoRealistic RenderMan could also write and read a binary encoding;
openRender can do neither. What it offers instead is compression: a RIB file written with gzip is read by `orender` (and
by `ReadArchive`) exactly like a plain one. The writer compresses a file:

- when the file name contains `.z`, `.Z` or `.zip`; a name that only ends in `.gz` is not enough;
- or when the program asks for it before `RiBegin()`:

```
RtString gzip = "gzip";
RiOption("rib", "compression", &gzip, RI_NULL);
RiBegin("scene.rib");
```

The value `"none"` turns compression off again. The setting holds for the rest of the program, for every file opened
after it. When openRender renders rather than writes, `Option "rib"` is not an option it knows, and it reports an error.

### What the writer cannot write

A few calls have no RIB form, or none that openRender writes. In a RIB-writing session:

| Call | Result |
|---|---|
| `RiProcedural()` | an error, nothing written, whatever the procedure: `DelayedReadArchive`, `RunProgram` and `DynamicLoad` included |
| `RiTransformPoints()` | an error; it returns a null pointer |
| `RiCustomDisplay()` | an error: a display that calls back into the program cannot be stored in a file |
| `RiDisplayChannel()` | written as a `Display` line instead of a `DisplayChannel` line, so the file it makes does not say what the program said |

To get a `Procedural` line into the file, write it as text with `RiArchiveRecord(RI_VERBATIM, ...)`.

### Parameter types

The writer has to know the type of every parameter to write its values. It knows the standard variables, openRender's own
option and attribute names, and the parameters of the standard shaders (`Ka`, `Kd`, `Ks`, `Kr`, `roughness`,
`specularcolor`, `intensity`, `lightcolor`, `from`, `to`, `coneangle`, `beamdistribution`, `mindistance`,
`maxdistance`, `background`, `distance`, `amplitude`, `texturename`, `fov`). For anything else, declare the name with
`RiDeclare()` or give its type in place (`"float frequency"`); see
[Application Note #7](/references/pixars-renderman/application-notes/an-07/).

## Why write RIB

- **Rendering elsewhere.** A RIB file can be rendered on another machine, by `orender` on a render farm, or split between
  machines with network rendering, while the program that made it has finished.
- **Rendering again.** A file can be rendered at other resolutions and quality settings without running the modeling
  program again. Frames can be selected with `orender -f`.
- **Debugging.** A RIB file shows exactly what the program asked for, in a form a person can read and edit.
- **Assembling.** Parts written once (a set, a character) can be read by many scenes with `ReadArchive`.

Writing RIB costs disk space and the time to write and read it again. When the scene is rendered once, right away,
`RiBegin(RI_NULL)` avoids both.

## Linking a program

An installed openRender provides a CMake package. Its main libraries are:

| Target | Library | Use |
|---|---|---|
| `openRender::RIBRender` | `libRIBRender` | renders, and can also write RIB |
| `openRender::RIBOut` | `libRIBOut` | writes RIB only: `RiBegin(RI_NULL)` reports that rendering is not available in this build |

```
find_package(openRender CONFIG REQUIRED)
add_executable(makescene makescene.c)
target_link_libraries(makescene PRIVATE openRender::RIBRender)
```

The targets carry the include directory, so the program includes `ri.h` by name. Static libraries are available as the
component `Static` (`openRender::RIBRender_static`, `openRender::RIBOut_static`).

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-04" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-04" "RISpec 3.3 draft" >}}
