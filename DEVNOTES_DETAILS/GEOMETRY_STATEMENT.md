# Geometry RIB Statement Support

## Overview

The openRender renderer supports the `Geometry` RIB statement as specified in RenderMan Interface Specification 3.2 (section 5.8, where the meaning of a `Geometry` primitive is the renderer's own). The first argument is the geometry name (RiToken); the renderer looks up a RIB file by that name in the geometry search path and reads it whole, as a **RIB Entity File** (RISpec 3.2 Appendix D.2), executing it in the current graphics state. Since spec 073 the file is read by the one RIB reader, so it may be plain text, gzip, binary or a mix.

## Syntax (spec-compliant)

``` RIB
Geometry "name" [ ...parameterlist... ]
```

- **name** — Geometry identifier. The renderer looks for `name.rib` in the geometry search path (`Option "searchpath" "geometry"`, the `GEOMETRIES` environment variable, and the installed `geometry` directory).
- **parameterlist** — Optional implementation-specific parameters (may be omitted).

## The entity file

`name.rib` holds one entity: a single top-level `AttributeBegin` ... `AttributeEnd` block whose first entry is `Attribute "identifier" "name" ["name"]`, and usually a `Bound`. For example `geometry/cube.rib`:

``` RIB
##RenderMan RIB-Structure 1.0 Entity
# cube.rib
AttributeBegin
  Attribute "identifier" "name" ["cube"]
  Bound -0.5 0.5 -0.5 0.5 -0.5 0.5
  TransformBegin
    Polygon "P" [-0.5 -0.5 0.5 -0.5 -0.5 -0.5 0.5 -0.5 -0.5 0.5 -0.5 0.5]
    ...
  TransformEnd
AttributeEnd
```

- Every request of the file is executed as written, in the **current** graphics state, including the entity's own attribute block, its identifier and its `Bound`. No separate retained object is created.
- The identifier is compared with the name asked for. A mismatch, or no identifier, is a warning and the entity loads anyway.
- If the block contains another `Geometry "other"`, that geometry is read and expanded recursively. Circular includes are detected and reported, and the depth is limited to 32.
- What is not checked (openRender's reading of Appendix D.2): the `##RenderMan RIB-Structure 1.1 Entity` header hint, the `Bound`, the identifier being the first entry, and the entity being centred on the origin.

## Messages

The Scene Interface reports what is wrong with a file, with the same text in the renderer and in `orender-wire`. A warning is said once per file in a process, an error every time. The texts are in `specs/073-binary-rib/contracts/entity-file.md`; in short:

| Situation | Outcome |
|---|---|
| the identifier is not the name asked for, or there is none | warning, loads |
| no top-level block (an empty file included) | error |
| more than one top-level block | warning, all load |
| a request outside the block | warning, executed |
| the file ends inside its block | error, the reader closes the block |
| an `AttributeEnd` with nothing open | error, not executed (it cannot close the caller's block) |
| the old form (below) | warning, loads |

"Could not open geometry file" (`CODE_NOFILE`), the circular-include error and the depth-limit error are the caller's.

## The old form (deprecated)

Before spec 073 a geometry file wrapped its entity in `ObjectBegin "name"` ... `ObjectEnd`, and only the contents of that block were executed. That form still loads for one release, with one deprecation warning per file; the wrapper pair is not executed (an `ObjectBegin`/`ObjectEnd` pair inside the block is). It will not load in a later release. All the shipped files were converted by deleting those two lines and nothing else.

## Files

- `geometry/` holds the nine shipped models (`asian_dragon`, `buddha`, `bunny`, `cube`, `dragon`, `gumbo`, `killeroo`, `teapot`, `vase`); the install takes `geometry/*.rib`.
- `tests/geometry/` holds the two models the tests use (`test_cube.rib`, renamed from `geometry/test_geometry.rib` because its identifier is `test_cube`, and `test_object.rib`). They are not installed.

## Implementation Reference

### Key Components

- **Main Entry Point:** `CRendererContext::RiGeometryV` (`src/ri/render/rendererContext.cpp`). This method switches between built-in geometry types (`implicit`, `dlo`) and the named-geometry expansion.
- **Expansion Logic:** `CRendererContext::loadAndExecuteNamedGeometry` (the same file). It checks the circular-include stack and the depth limit, checks that the file opens, and calls `ribParseEntity`. `CRibGeometryContext::loadNamedGeometry` (`src/preview/libribpreview/ribGeometryContext.cpp`, `orender-wire`) does the same without a stack.
- **The Reader:** `ribParseEntity(fileName, geometryName)` in `src/ri/parse/rib.{h,y}`. It parses the file with `ribParse`, so the filter, the tables and the offsets are the file's own, and follows the blocks the file opens and closes to report what it holds. It refuses only the old wrapper pair and an `AttributeEnd` that closes nothing, and closes a block the file left open. A nested ordinary `ribParse` has no such tracking.
- **Recursion & Safety:** the expansion stack (`geometryExpandStack`) prevents infinite recursion; the maximum depth is 32 (`kGeometryExpandStackMax`).
- There is no temporary file any more.
