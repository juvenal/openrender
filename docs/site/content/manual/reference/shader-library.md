---
title: "Shader inspection"
date: 2025-12-10
---

A program can read a compiled shader's name, type and parameters without starting the renderer. openRender has a small C interface for this, `rslo.h`, and a command-line tool built on the same library, `sloinfo`.

## The library

The interface is declared in `rslo.h`, which is installed with the other public headers: in `include/` of a self-contained install, in `include/openRender/` of an FHS install. It is implemented by `libRSLInfo`, installed shared and static. In CMake:

```
find_package(openRender CONFIG REQUIRED)
target_link_libraries(myprogram PRIVATE openRender::RSLInfo)
```

The static archive is `openRender::RSLInfo_static`, available with `COMPONENTS Static`. The old names still resolve for one release: `openRender::shader_runtime` and `openRender::shader_runtime_static` in an installed package, `libshader_runtime` and `rslo` inside the source tree.

`libRSLInfo`, the shading engine `libRSLRuntime` and the compiler library `libshader_compiler` each contain a parser with the same generated symbols. Never link two of them into one program.
{.warn}

## Reading a shader

```
TRSLObjectShader *rsloGet(const char *name, const char *searchpath);
void rsloDelete(TRSLObjectShader *shader);
```

`rsloGet` reads one `.rslo` file and returns its description, or `NULL` when no file is found. It reads the interpreter format only: it does not read `.slo` (LLVM bitcode) files. The name may be given with or without its extension; a trailing `.rslo` or `.sdr` is stripped. The file is looked for in this order:

1. `name.rslo`, then `name.sdr`, relative to the current directory (or as an absolute path);
2. the name exactly as given;
3. each directory of `searchpath`, a colon-separated list, trying `name.rslo` and then `name.sdr` in each. A `%VARIABLE%` in the list is replaced by the value of that environment variable. `searchpath` may be `NULL`.

Free the result with `rsloDelete`.

## The structures

`TRSLObjectShader`:

| Field | Meaning |
|---|---|
| `name` | The shader's name, as recorded in the file. A file with no recorded name gives its file name without the directory and the extension. |
| `type` | `SHADER_SURFACE`, `SHADER_DISPLACEMENT`, `SHADER_VOLUME`, `SHADER_LIGHT` or `SHADER_IMAGER`. |
| `parameters` | A linked list of `TRSLObjectParameter`, in the order the shader declares them. |

`TRSLObjectParameter`:

| Field | Meaning |
|---|---|
| `name` | The parameter's name. |
| `type` | `TYPE_FLOAT`, `TYPE_VECTOR`, `TYPE_NORMAL`, `TYPE_POINT`, `TYPE_COLOR`, `TYPE_MATRIX` or `TYPE_STRING`. |
| `container` | `CONTAINER_UNIFORM` or `CONTAINER_VARYING`. An `output` parameter declared with neither keyword is uniform. |
| `writable` | Non-zero for an `output` parameter. |
| `numItems` | The array length, or 1 for a single value. |
| `space` | The coordinate system the default of a point, vector, normal or color is written in, or `NULL`. |
| `defaultValue` | The default value (below). |
| `next` | The next parameter, or `NULL`. |

For a single value, `defaultValue.scalar` holds a float, `defaultValue.vector` points to 3 floats (point, vector, normal, color), `defaultValue.matrix` to 16 floats and `defaultValue.string` to a string (`NULL` when the shader gives no default). For an array, `defaultValue.array` points to `numItems` values of the same union, each read the same way.

A program that prints the parameters of the shader named on its command line, looking in the directories of `SHADERS`:

```
#include <stdio.h>
#include <stdlib.h>
#include "rslo.h"

int main(int argc, char *argv[]) {
    if (argc < 2)
        return 1;

    TRSLObjectShader *shader = rsloGet(argv[1], getenv("SHADERS"));
    if (shader == NULL) {
        fprintf(stderr, "no shader %s\n", argv[1]);
        return 1;
    }

    printf("%s\n", shader->name);
    for (TRSLObjectParameter *p = shader->parameters; p != NULL; p = p->next)
        printf("  %s%s [%d]\n", p->writable ? "output " : "", p->name, p->numItems);

    rsloDelete(shader);
    return 0;
}
```

## sloinfo and rsloinfo

`sloinfo` prints a compiled shader's type, name and language level (`1.0` or `2.0`), then each parameter with its storage, type, array length and default value. It reads both formats and tells a `.slo` file from a `.rslo` file by its first bytes. `rsloinfo`, installed as a link to `sloinfo`, always reads the `.rslo` format.

```
sloinfo plastic.rslo
sloinfo --slo plastic.slo
rsloinfo plastic
```

| Option | Meaning |
|---|---|
| `--rslo` | Read the file as `.rslo`. |
| `--slo` | Read the file as `.slo`. A build without the LLVM JIT cannot read `.slo` files and says so. |

A `.rslo` name is looked for in the current directory, then in the directories of the `SHADERS` environment variable. A `.slo` file is read from the path given.

A build tree has no `rsloinfo` link: the link is made at install time. In a build tree, use `sloinfo --rslo`.
{.tip}

For the version rules of the two shader formats, see [File format versions](/manual/reference/version-management).
