# openRender Language Bindings Guide

## Overview

openRender provides first-class language bindings for **Python** and **Lua**, allowing developers to drive the renderer through a RenderMan-compliant `Ri` interface. These bindings are designed to mirror the C API as closely as possible, making it easy to translate existing RIB generation logic or C-based renderer calls into high-level scripts.

## Supported Languages

### Python Binding
The Python binding provides a `Ri` class that implements the standard RenderMan Interface.

- **Capabilities**:
  - Full RIB generation support (geometry, shading, transforms, motion blocks, solid CSG).
  - Standard RIB preamble emission: Automatically writes `##RenderMan RIB-Structure 1.1` and creator metadata when `Begin()` is called.
  - Flexible output: write to `stdout`, files, or pipe directly to the `orender` process.
  - Comprehensive block nesting and parameter handling.
- **Source**: `src/python/prman.py`
- **Installed to**: `${PREFIX}/python/prman.py` (self-contained) or `${PREFIX}/share/openRender/python/prman.py` (FHS)

### Lua Binding
The Lua binding provides a full RIB-emitting interface, mirroring the functionality of the Python and C bindings.

- **Capabilities**:
  - complete RIB spec coverage including graphics state, camera/display options, and all geometric primitives.
  - `Ri:HierarchicalSubdivisionMesh` (spec 010-full-subdivision-support) — per-face/per-level tag overrides layered on a base `Ri:SubdivisionMesh`, following the same argument-marshalling shape (`prman.lua:568,573`). Lua-only, matching `Ri:SubdivisionMesh`/`RiSubdivisionMeshV` itself, which has no Python binding either.
  - Standard RIB preamble emission: Automatically writes `##RenderMan RIB-Structure 1.1` and creator metadata when `Begin()` is called.
  - Support for compound RIB features like `MotionBegin`, `SolidBegin`, and `ObjectInstance`.
  - Validated test suite for file output and process pipe modes.
- **Source**: `src/lua/prman.lua`
- **Installed to**: `${PREFIX}/lua/prman.lua` (self-contained) or `${PREFIX}/share/openRender/lua/prman.lua` (FHS)

## Examples: Animated Colorcircles

A comprehensive example, `colorcircles`, demonstrates how to use the bindings to generate a 101-frame animation of a colored sphere grid with per-frame Z-rotation and scale transformations.

- **C/C++ Example**: Located in `examples/bindings/c/`, with a cross-platform Makefile.
- **Python Example**: Located in `examples/bindings/python/`, including a README with run commands.
- **Lua Example**: Located in `examples/bindings/lua/`, mirroring the animated grid logic.

Each example includes documentation on prerequisites and usage, providing a practical starting point for building complex scene generators in your language of choice.

## Integration & Tests

The bindings are integrated into the CMake build system as proper install targets (added in commit `f01c59c`). The install destination can be customized at configure time:

```bash
cmake .. -DOPENRENDER_PYTHONDIR=/usr/lib/python3/dist-packages \
         -DOPENRENDER_LUADIR=/usr/share/lua/5.4
```

Regression tests validate:
- Correct RIB syntax generation.
- Pipe-based communication with the renderer.
- Handling of complex nested blocks (e.g., Solid modeling, Motion blur).

## The `Bxdf` helper (spec 035)

Both bindings write the `Bxdf` statement exactly as `ribOut` and a hand-written RIB do (`Bxdf "name" "handle" <parameters>`, the handle left out
when absent), so the order against `Surface` is the call order:

- Python: `ri.Bxdf("plastic", None, {"float roughness": 0.2})` and `ri.Bxdf("diffuse", "h1")` (`def Bxdf(self, name, handle=None, parameterlist=None)`).
- Lua: `ri:Bxdf("plastic", nil, { ["float roughness"] = 0.2 })` (`function Ri:Bxdf(name_str, handle_str, parameterlist)`); a table with more than
  one key writes its keys in an unspecified order, so give a parameter list one key when the text must be exact.

`Bxdf_Bindings_python` and `Bxdf_Bindings_lua` (label `bxdf`) check the text. The C API is `RiBxdf(name, handle, ...)` and `RiBxdfV`.

## The `Pattern` helper and `reference` parameters (spec 034)

Both bindings write `Pattern "name" "handle" <parameters>` exactly as `ribOut` and a hand-written RIB do. The handle is mandatory: a missing or empty one raises at the call (the helper never writes
a statement the parser rejects). A parameter that is a connection is an entry whose key is the declaration, `reference <type> <name>`, and whose value is the string `handle:output`; it is written as
`"reference color Kd" ["chk:Cout"]`. The call order is the statement order, so a `Pattern` comes before the `Surface`, `Displacement` or `Bxdf` that names it.

- Python: `ri.Pattern("checker", "chk", {"float frequency": 8})`, `ri.Pattern("scale", "sc", {"reference color Kd": "chk:Cout"})` and `ri.Surface("matte", {"reference color Kd": "sc:Cout"})`
  (`def Pattern(self, name, handle, parameterlist=None)` in `src/python/prman.py`).
- Lua: `ri:Pattern("checker", "chk", { ["float frequency"] = 8 })` and `ri:Surface("matte", { ["reference color Kd"] = "sc:Cout" })`
  (`function Ri:Pattern(name_str, handle_str, parameterlist)` in `src/lua/prman.lua`); a table with more than one key writes its keys in an unspecified order.

`Pattern_Bindings_python`, `Pattern_Bindings_lua` and `Pattern_Bindings_SameText` (label `networks`) check the text, and that the two helpers write the same scene byte for byte
(`tests/python/test_prman_pattern.py`, `tests/lua/test_prman_pattern.lua`). The C API is `RiPattern(name, handle, ...)` and `RiPatternV`.
