---
title: "Shading Library"
date: 2026-12-11
---

The shading engine is also a library. `libRSLShade` runs compiled shaders, `.rslo` or `.slo`, in a program that is not a
renderer: a shader editor, a preview, a baking tool, a test harness. The program loads a shader from a file or from
memory, creates instances of it, sets their parameters, and asks for the shader to be evaluated at a batch of points. What
comes back is arrays of numbers: the colour and opacity of a surface, the displaced points and normals of a displacement,
or the direction, colour and opacity of a light. This page is for the programmer who wants that. The full developer guide
is `DEVNOTES_DETAILS/SHADING_LIBRARY.md` in the source tree. To compile a shader in the same program, see the
[compiler library](/manual/reference/compiler-library).

## Version

The programming interface is versioned as the plug-in interfaces are: RSLShade API 1.0.0. The table is the version
history of the header `RSLShade.h`.

| Version | Change |
|---|---|
| 1.0.0 | First version (spec 052): sessions, loading `.rslo` and `.slo` from a path or memory, instances, scenes of light instances, grid and point-set evaluation of surface, displacement and light shaders, the host table (attributes, options, renderer information, coordinate systems, texture files and images). |

Until the current milestone closes, a minor step may break compatibility, and its row says so.

## A program that also renders

If your program also renders with openRender, there is one rule. Destroy every session before `RiBegin`, and release
every shader, instance and scene of it too. No library session may exist between `RiBegin` and `RiEnd`; make a new one
after `RiEnd`. The library cannot detect a breach, and what happens then is undefined.

## Linking

The headers `RSLShade.h` (strict C17) and `RSLShade.hpp` (C++20) install with the other public headers. With CMake:

```cmake
find_package(openRender CONFIG REQUIRED)
target_link_libraries(mytool PRIVATE openRender::RSLCompile openRender::RSLShade)
```

The library is shared only. Link `openRender::RSLCompile` as well if the program compiles shaders. Use the library with
the shading engine or the compiler, never with the shader inspection library (`libRSLInfo`).

## Running a shader

```c
#include <RSLShade.h>

OrRslsSessionDesc desc = {0};
desc.structSize = sizeof desc;
desc.apiVersion = OR_RSLS_API_VERSION;
desc.host = &myHost;                       /* what the shader may ask of your program */
OrRslsSession *session = NULL;
orRslsSessionCreate(&desc, &session, NULL);

OrRslsShader *shader = NULL;
orRslsShaderLoadFile(session, "plastic.rslo", OR_RSLS_FORMAT_AUTO, &shader, NULL);

OrRslsInstance *instance = NULL;
orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, NULL, &instance, NULL);
float Kd = 0.7f;
orRslsInstanceSetFloats(instance, "Kd", OR_RSLS_VAR_FLOAT, 1, 0, &Kd, NULL);

/* batch: the points, in camera space; outputs: where the colours go */
OrRslsEvaluation what = { sizeof what, instance, NULL, NULL, NULL };
orRslsEvaluate(session, &what, &batch, &outputs, NULL);

orRslsInstanceRelease(instance);
orRslsShaderRelease(shader);
orRslsSessionDestroy(session);
```

A batch is a grid or a set of points. Only the positions `P` are required: what you leave out, the library takes from the
engine's own rules, the same as for a primitive of the renderer. The session limits the number of points in a batch (256
by default, up to 100000); a larger batch is refused, never split.

## What your program provides

A shader can ask for an attribute, an option, a coordinate system or a texture. The session description takes up to five
optional functions for that, and the library asks them while a shader runs. A function you leave out answers "not
available" and the shader degrades as it does in the renderer. Your functions run on the thread that called the library.
They must not call the library, and they must not wait for anything a thread inside the library holds, because the
library calls them while it holds internal locks.

A texture comes from your program as an image in memory (a description and a read), or as a path.

## Lights

A scene is a list of light instances. A surface evaluated with a scene runs the lights in the order they were added, as
the renderer's light loop does. A light can also be evaluated alone, which gives its direction, colour and opacity at each
point.

## When something goes wrong

Every call returns a status, and a call that takes a result pointer hands back the records of the call: a severity, a
category, the shader or object it concerns and the message. A callback on the session sees every record as it happens.
The library writes nothing to stdout or stderr, reads no environment variable and does not end your process. What a
shader prints with `printf()` or `debug()` arrives as a record too.

There is one limit: an allocation failure inside LLVM, which the `.slo` format needs, ends the process, because LLVM is
built without exceptions.

## Handles

Sessions, shaders, instances and scenes are handles. A handle that has been released is refused, never used. A handle
value is not reused for another object until its slot has been reused about four billion times, when the count wraps.
Do not release a handle while another thread is using it.

## Threads

A session and a loaded shader may be used from several threads at once. An instance takes one evaluation at a time: a
second, concurrent evaluation of the same instance is refused. The tests show behaviour on the platforms and the thread
counts they ran, macOS and Linux with up to eight threads, and nothing more.

## Not offered in 1.0

Pattern networks, closures, a host ray service, volume shaders, area lights and environment maps from memory are
reserved. Asking for one is refused with a status that names it, and `orRslsCapabilities` reports that none is offered.
