# openRender Language Bindings Guide

How to use the C, Python and Lua interfaces, with samples and a table of every call in the three languages, is
[`docs/RI_API.md`](../docs/RI_API.md): that document is the only copy of the user-facing description (the site's manual
page is built from it). This file keeps the maintainers' notes on the two bindings.

## The bindings

- **Python**: `src/python/prman.py`, class `Ri`. Installed to `${PREFIX}/python/prman.py` (self-contained) or
  `${PREFIX}/share/openRender/python/prman.py` (FHS); `OPENRENDER_PYTHONDIR` overrides it.
- **Lua**: `src/lua/prman.lua`, class `Ri` (construct with `Ri:new()`). Installed to `${PREFIX}/lua/prman.lua` or
  `${PREFIX}/share/openRender/lua/prman.lua`; `OPENRENDER_LUADIR` overrides it.

Both are pure RIB writers: neither links the renderer, and `Begin` sends the text to standard output, a `.rib` file or a
command it starts. Both have `SubdivisionMesh`; `HierarchicalSubdivisionMesh` (spec 010) is Lua only (`prman.lua`), and
`MakeBump` is in neither. The call table of `docs/RI_API.md` is generated from `ri.h`, `prman.py` and `prman.lua` by
`docs/tools/ri-api-table.py`, so a method added to either binding changes the table: run the script and commit the
document with the change (`Docs_RiApiTable` fails otherwise).

## Examples and tests

- `examples/bindings/{c-c++,python,lua}/first_scene.*`: one lit sphere in each language, shown in `docs/RI_API.md`.
  `tests/bindings/` (label `bindings`) compiles the C one against `ribRender` and renders it in process and through RIB,
  checks that the Python and Lua ones write `tests/bindings/first_scene.rib` (the `##` header lines aside), and renders
  that file with `orender`. A change to a sample that changes its RIB changes that reference too.
- `examples/bindings/*/colorcircles.*`: a 101-frame animation in each language, not run by any test.
- `tests/python/test_prman*.py` and `tests/lua/test_prman*.lua`: the helper tests. `test_prman.py` and `test_prman.lua`
  are not registered in CTest; the integrator, `Bxdf` and `Pattern` ones are (labels `helpers`, `bxdf`, `networks`).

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

## The `surfacefallback` parameter (spec 042)

`Option "shade" "string surfacefallback"` and `Attribute "shade" "string surfacefallback"` choose what the `direct` integrator does with a surface that cannot give it closures (a
classic RSL `Surface`): `"emission"` (the default: the surface contributes nothing but the emission its colour path carries), `"hybrid"` (the surface keeps its own colour path) or `"error"`
(the surface is refused with one `CODE_INCAPABLE` report per shader per frame and the default surface renders instead). An unknown value is a `CODE_RANGE` error and keeps the previous
one; the attribute wins over the option. The `classic` integrator never reads it.

The two helpers need no new function: `ri.Option("shade", {"string surfacefallback": "hybrid"})` and `ri.Attribute("shade", {"string surfacefallback": "error"})` in Python,
`ri:Option("shade", { ["string surfacefallback"] = "hybrid" })` and `ri:Attribute("shade", { ["string surfacefallback"] = "error" })` in Lua write the statements through their
generic writers. `Fallback_Token_Bindings_python` and `Fallback_Token_Bindings_lua` (label `direct`) check the text (`tests/python/test_prman_fallback.py`,
`tests/lua/test_prman_fallback.lua`).
