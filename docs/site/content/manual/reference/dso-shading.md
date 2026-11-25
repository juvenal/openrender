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
