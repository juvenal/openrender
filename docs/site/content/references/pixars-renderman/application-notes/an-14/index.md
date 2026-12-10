---
title: "Application Note #14 — Interrogating PhotoRealistic RenderMan Shaders and Pixar Looks"
weight: 14
sidebar: references
---

A modelling program that lets people pick a shader and edit its parameters has to know what those parameters are without
compiling or running the shader: their names, types, storage classes and default values. PhotoRealistic RenderMan supplied
a small C library for that, and a second one for Pixar's Looks, a packaging format of its own. Neither is part of the
RenderMan Interface. openRender answers the same question with its own tools and its own library.

## What is standard

Nothing here is RISpec 3.2: the specification describes how a shader is written and bound, not how a program reads a
compiled shader. Shader objects are not portable either. openRender reads only its own two formats, `.rslo` (the
interpreter's) and `.slo` (the JIT's), both written by `oshader`. To use a shader written for another renderer, compile its
source with `oshader` (see [Application Note #17](/references/pixars-renderman/application-notes/an-17/)).

## From the command line: sloinfo

`sloinfo` prints a compiled shader's type and name, then one line per parameter with its storage class, type and array
length, and the default value under it:

```
sloinfo plastic.rslo
sloinfo --slo plastic.slo
```

It tells the two formats apart by the file's first bytes; `--rslo` and `--slo` force one. `rsloinfo` is the same program
reading `.rslo` only. A `.rslo` shader can be named without its extension and is then looked for in the current directory
and in the directories of the `SHADERS` environment variable; a `.slo` is read from the path given. A build without the
LLVM JIT cannot read `.slo` files and says so. The options and the output are described in
[The shader library, sloinfo and rsloinfo](/manual/reference/shader-library#sloinfo-and-rsloinfo).

## From a program: the C interface

The library behind `.rslo` inspection is `libRSLInfo`, and its C interface is the installed header `rslo.h`:

```
TRSLObjectShader *rsloGet(const char *name, const char *searchpath);
void rsloDelete(TRSLObjectShader *shader);
```

`rsloGet()` finds the shader along a colon-separated search path and returns its name, its type (surface, displacement,
volume, light or imager) and a linked list of parameters. Each parameter carries its name, type, storage class, whether it
is an `output` parameter, its array length, the coordinate system its default is written in, and the default value.
`rsloDelete()` frees the result. The search order and the structures are in
[The shader library, Reading a shader](/manual/reference/shader-library#reading-a-shader).

This interface reads `.rslo` shaders only. The same information for a `.slo` shader is read by `sloinfo` through an
internal C++ interface that is not installed.

A program that links `libRSLInfo` must not also link the shading engine, `libRSLRuntime`: the two contain parsers built
with the same symbol prefix.
{.warn}

## Inside a render

A shader can ask about the shaders around it while it runs: `surface()`, `displacement()`, `atmosphere()` and
`lightsource()` read another shader's parameters, and `shadername()` returns a shader's name. These are RISpec 3.2's
message-passing functions; see [Shading Language functions, Message passing and information](/manual/reference/sl-functions#message-passing-and-information).

## Looks

openRender has no equivalent of Pixar's Looks and no library to read them. The closest openRender practice is a RIB
archive that binds shaders with their parameter values, read where it is needed with `ReadArchive`.

## In short

| Pixar | openRender |
|---|---|
| a library that reads a compiled shader's parameters | `rsloGet()` / `rsloDelete()` in `libRSLInfo` (`rslo.h`), `.rslo` shaders |
| a command that lists a shader's parameters | `sloinfo` (both formats), `rsloinfo` |
| Looks | none; a RIB archive with the shader bindings |

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-14" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-14" "RISpec 3.3 draft" >}}
