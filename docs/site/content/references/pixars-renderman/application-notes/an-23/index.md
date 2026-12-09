---
title: "Application Note #23 — Using Procedural Primitives in PhotoRealistic RenderMan"
weight: 23
sidebar: references
---

A procedural primitive is geometry that is not described in the scene file itself. The scene gives a bounding box and a way to make the geometry, and the renderer makes it only when something reaches that box. Geometry that never comes into view costs nothing, and a large scene can be split into pieces that load on demand.

openRender has the three built-in procedurals of the RenderMan Interface Specification 3.2: `DelayedReadArchive`, `RunProgram` and `DynamicLoad`. A program that calls the C interface can also pass its own subdivide and free functions to `RiProcedural`.

## The RIB form

```
Procedural "DelayedReadArchive" ["archive_inc.rib"] [-1 1 -1 1 -1 1]
Procedural "RunProgram" ["generator" "arg1 arg2"] [-2 2 -2 2 -2 2]
Procedural "DynamicLoad" ["module.so" "init"] [-3 3 -3 3 -3 3]
```

The first array holds the procedural's string arguments, the second the bounding box in object space: x min, x max, y min, y max, z min, z max. `DelayedReadArchive` takes one string; `RunProgram` and `DynamicLoad` take two. Any other count, or another procedural name, is an error and the statement is skipped.

## When the geometry is made

The renderer stores the procedural with the attributes and transformation in force at the statement. It expands the procedural the first time the reyes or zbuffer hider dices its box, or the first time a ray reaches the box under the raytrace hider. Several threads can reach the same box: the expansion runs once.

During the expansion the procedural runs in the graphics state it was declared in. Whatever geometry it creates inherits those attributes, and can itself contain more procedurals, which expand the same way.

The `detail` value passed to the expansion is the area, in pixels, that the box covers on screen. It is infinite when a corner of the box lies behind the camera.

## DelayedReadArchive

```
Procedural "DelayedReadArchive" ["archives/csg-sphere-operand.rib"] [-1.5 1.5 -1.5 1.5 -1.5 1.5]
```

The file is read like a `ReadArchive` when the box is reached. It is looked up on the archive search path, `Option "searchpath" "archive"` (see [Search paths](/manual/reference/options#search-paths)).

## RunProgram

The first string is a command, run through the shell, so it can carry its own arguments. The second string is the request sent to it. For each expansion openRender:

1. starts the command once, with the environment variable `OPENRENDER_RUNPROGRAM` set to 1;
2. writes one line to its standard input: the detail, a space, and the request in square brackets, as in `1234.500000 [arg1 arg2]`, then closes the input;
3. reads RIB from its standard output until the byte `\377` (octal 377) or the end of the stream.

A generator written in C against openRender's RenderMan library can call `RiBegin(RI_NULL)`: when `OPENRENDER_RUNPROGRAM` is set, the library writes the RIB to standard output, starts inside the world block, and `RiEnd` writes the closing `\377`.

RISpec describes a helper that stays running and answers many requests over one connection. openRender starts a new process for every expansion and sends it a single request. A generator written as a loop still works, because its input ends after the first request.
{.warn}

## DynamicLoad

```
Procedural "DynamicLoad" ["/path/to/mygen.so" "any text"] [-1 1 -1 1 -1 1]
```

The first string is the shared object, the second is passed to it. The module exports the three functions RISpec names, with C linkage:

```
RtPointer ConvertParameters(char *parameters);
void Subdivide(RtPointer data, RtFloat detail);
void Free(RtPointer data);
```

Each expansion calls `ConvertParameters` with the second string, `Subdivide` with what it returned and the detail, then `Free`. `Subdivide` creates geometry with the ordinary `Ri` calls, `RiProcedural` included. A function the module does not export is skipped.

The module is opened with the name exactly as written. A relative name is tried as given and then from the current directory. It is not looked up on any search path, and no extension is added, so write the full file name.

The module is loaded once per frame, however many procedurals name it. It stays loaded until the frame's geometry is destroyed, so procedurals its `Subdivide` created can still call into it.

### Versioning

A generator may declare the interface version it was built for. Include `dlo.h` and write once, at file scope:

```
OR_DYNAMICLOAD_DECLARE_VERSION()
```

The current version is 1.0.0. A generator built for a different major version is refused. A generator that declares no version is accepted without a warning, unlike the other plug-in kinds. See [Plug-in ABI](/manual/reference/plugin-abi) for the rules every plug-in follows.

## From C

```
RiProcedural(data, bound, RiProcDelayedReadArchive, RiProcFree);
```

The RIB parser passes the built-in procedurals a record of its own that holds the two strings and the bound, and `RiProcFree` deletes that record. RISpec's `RiProcFree` calls the C `free()` on the data. When a program builds its own data for a procedural, it should pass its own free function rather than `RiProcFree`.

## Compatibility

`Procedural`, the three built-in procedurals, `RiProcFree` and the three `DynamicLoad` entry points are part of RISpec 3.2. openRender differs in three places:

- `RunProgram` gets one request per process.
- `RiProcFree` frees the parser's own record, not memory from the C `free()`.
- `DynamicLoad` does not search for the module. RISpec's list of typical options has `Option "searchpath" "procedural"` for these modules; openRender has that search path, but uses it for other plug-ins, not for `DynamicLoad`.

The version symbol of a `DynamicLoad` module is openRender's own.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-23" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-23" "RISpec 3.3 draft" >}}
