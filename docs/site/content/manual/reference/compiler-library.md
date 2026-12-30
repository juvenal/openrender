---
title: "Compiler Library"
date: 2026-11-26
---

The shader compiler is also a library. `libRSLCompile` compiles a `.sl` source to a `.rslo` or a `.slo` from a file or
from memory, to a file or to memory, and hands back the diagnostics, the shader's name and type, the detected language
level and the shader's parameters as values. `oshader` is a small program over this library, so what the library does is
what `oshader` does. This page is for a program that wants to compile shaders itself: a tool, an editor, a build system, a
renderer plug-in. The full developer guide is `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` in the source tree.

## Version

The programming interface is versioned as the plug-in interfaces are: compiler API 1.2.0. The table is the version
history of the header `RSLCompile.h`.

| Version | Change |
|---|---|
| 1.0.0 | First version (spec 043): sessions, compile from a path or memory to a path or memory, `.rslo` and `.slo`, language detection (RSL 1 compiles, RSL 2.0 is detected and refused), diagnostics, metadata. |
| 1.1.0 | Spec 044: the capabilities say which layers of RSL 2.0 compile (`rsl2Layers`; layer 1, structs and resizable arrays, does). Added at the end, so a 1.0.0 caller is unaffected. The refusal names the construct and the spec that will add it, and an object records its language level. |
| 1.2.0 | Issue 405: every object records its language level, so the metadata's `languageVersion` is `"1.0"` for a shader that stays within RISpec 3.2 (it was empty) and `"2.0"` for one that uses anything beyond. |

The interface stays 1.x until a real breaking change; until the current milestone closes a minor step may break
compatibility, and its row says so.

## Linking

The headers `RSLCompile.h` (strict C17) and `RSLCompile.hpp` (C++20) install with the other public headers. With CMake:

```cmake
find_package(openRender 1.0 CONFIG REQUIRED)
target_link_libraries(mytool PRIVATE openRender::RSLCompile)            # the shared library

find_package(openRender 1.0 CONFIG REQUIRED COMPONENTS Static)
target_link_libraries(mytool PRIVATE openRender::RSLCompile_static)     # the static archive
```

The static archive writes `.rslo` only: it carries no LLVM, and `orRslcCapabilities` says so. Ask the library what it can
do instead of assuming. The old names `openRender::shader_compiler` and `openRender::shader_compiler_static` resolve for
one release. The shared library can be linked into a program together with the shading engine or the inspection library.

## Compiling

```c
#include <RSLCompile.h>

OrRslcSessionDesc desc = {0};
desc.structSize = sizeof desc;
desc.apiVersion = OR_RSLC_API_VERSION;
OrRslcSession *session = NULL;
orRslcSessionCreate(&desc, &session);

OrRslcInput in = {0};
in.structSize = sizeof in;
in.kind = OR_RSLC_INPUT_PATH;
in.path = "plastic.sl";

OrRslcResult *result = NULL;
OrStatus status = orRslcCompile(session, NULL, &in, NULL, &result);   /* NULL output: memory */
if (status == OR_STATUS_OK) {
    const void *object; size_t size;
    orRslcResultObject(result, &object, &size);                         /* the .rslo bytes */
}
orRslcResultRelease(result);
orRslcSessionDestroy(session);
```

In C++ the same is `openrender::rslc::Session::create()` and `session.compileFile("plastic.sl")`; the `Result` it returns
owns the object and the diagnostics. A compile that fails is a status, never the end of your process: the result holds
the diagnostics and no object, and the session is ready for the next compile.

Input can be a path or a memory buffer with a logical name, output a path (written atomically, never left partial) or
memory. Include directories and defines are options of the session or of the call; the library reads no environment
variable, so a tool that wants `SHADERS_INCLUDE` or `PPINC` reads them and passes the directories in.

## Diagnostics

Each message is a record with a severity, a category (`io`, `preprocess`, `syntax`, `semantic`, `emit`, `usage`,
`internal`, `resolution`, `message`, `language`), the file, the line and the column, the message and a ready-made text in
the form `oshader` prints (`file(line) Error: message`). A callback on the session sees each record as it happens, and the
result keeps the first 1000 (a different cap is an option) and counts the rest.

## Language level

`orRslcDetectLanguage` says whether a source is RSL 1 or RSL 2.0 without compiling it. The first layer of RSL 2.0,
structs and resizable arrays, compiles (spec 044). The rest is refused with `OR_STATUS_UNSUPPORTED`, no object and a
record that names the first construct and its line, for instance `not supported by this library version yet: a class
shader (planned for spec 045)`: class shaders, methods, struct member functions, inheritance, `this`, `::` and private
members. The option `language` forces a level (`oshader -std=`). Every object is a `.rslo` of format 2.1.0 or a `.slo`
of format 2.3.0 and records its language level: 1.0 for a shader that stays within RISpec 3.2, 2.0 for one that uses
anything beyond it (see [file format versions](/manual/reference/version-management)).

## Metadata

The result carries the shader's parameters as the shader inspection tools would read them from the object: name, type,
storage class, array size, output flag, and the default value (as numbers or strings for a `.rslo`, as the stored text
for a `.slo`). No file has to be read back.

## Threads

Independent sessions can be used from different threads at once, and give the same objects a serial run would; the
compiler takes one internal lock around each compile. A single session is not safe to share without your own lock.

## Command line

`oshader` is the example consumer. It adds `-std=auto|rsl1|rsl2` and `--diagnostics=json`, and its exit status is 0 for
success, 1 for a usage error, 2 for a preprocessor error (a missing `#include`, `#error`: no object is written), 3 for a
compile error or a refused RSL 2.0 construct. See `man/oshader.1`.
