---
title: "DSO shading"
---

Shader DSO operands are C/C++ functions in a shared library that a shader calls as if they were built in. Include `shadeop.h` and declare a table of the functions the library provides:

```
SHADEOP_TABLE(myfun) = {
    {"float myfun_f(vector)", "myinit_f", "mycleanup_f"},
    {"vector myfun_v(float,float,float)", "", ""},
    {""}
};
```

Each row is a prototype, the name of its init function and the name of its cleanup function (`""` for none); an empty row ends the table. Several rows can implement the same name with different prototypes.

```
SHADEOP_INIT(fn)      /* void *fn(int ctx, void *texturectx) */
SHADEOP(fn)           /* void fn(void *initdata, int argc, void *argv[]) */
SHADEOP_CLEANUP(fn)   /* void fn(void *initdata) */
```

- The init function's result is the opaque handle passed to the function and to the cleanup; a row with no init function gets a NULL handle.
- `argv[0]` points to the return value; for a void function it is unused and the arguments start at `argv[1]`.
- One library can hold several operands. Every library in the search directories is scanned for the name.

The compiler finds the libraries through `oshader -I <dir>`, the renderer through the procedural search path (`Option "searchpath" "procedural"`).

## Threads

`exec` can run on several shading threads at once. Without anything more, every call of an operand gets the same handle, the one its init function returned once for the whole process, so data behind that handle must be safe to share.

For data of its own on each thread, a module declares a second table, parallel to the first, with one row per operand naming a per-thread init and cleanup (`""` for none):

```
SHADEOP_THREAD_TABLE(myfun) = {
    {"mythreadinit_f", "mythreadcleanup_f"},
    {"", ""}
};

SHADEOP_THREAD_INIT(fn)      /* void *fn(void *initdata, int thread) */
SHADEOP_THREAD_CLEANUP(fn)   /* void fn(void *initdata, void *threaddata) */
```

- The thread init runs on a shading thread the first time that thread calls the operand, once per thread. Different threads can run it at the same time.
- What it returns is passed as the handle to every later call of the operand on that thread. NULL is a valid value.
- The thread cleanup runs once for each thread init, at `RiEnd`, after the last call that used the data and before the module is unloaded. It may run on another thread.

The thread table needs shadeop 1.1.0, the current interface.

## Plug-in versions

A module declares its interface version once, at file scope, with `SHADEOP_DECLARE_VERSION()`, and the renderer checks it when it loads the module. A module that declares none is treated as the original interface and gets one warning; such modules will be rejected from openRender 1.2.0, so rebuild against the installed `shadeop.h`. The rules are on the [Plug-in ABI](/manual/reference/plugin-abi) page.

## DSO operands in `.slo` shaders

A shader compiled with `oshader --jit` calls a DSO operand the same way an interpreter (`.rslo`) shader does, and renders the same image. Compile it with the operand's module on the compiler's path:

```
oshader --jit -I <module directory> shader.sl
```

The renderer looks every operand up again each time it loads the shader, so the module must also be on the procedural search path of the render. If an operand is missing, the renderer warns, `Failed to locate DSO function <name> (<prototype>)`, and loads the shader's `.rslo` instead, which reports the missing operand in turn. Keep both formats of a shader that may be rendered without its module. A `.slo` that calls an operand needs a renderer that reads `.slo` format 2.1.0; every other `.slo` keeps format 2.0.0.
