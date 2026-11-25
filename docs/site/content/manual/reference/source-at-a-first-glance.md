---
title: "Source tree"
date: 2025-12-10
aliases:
  - /manual/reference/source-at-a-glance/
---

The layout of a clone of the repository. The source tree is built with CMake; see [Building from source](/development/building).

## Top level

| Directory | Contents |
|---|---|
| `CMake/` | CMake modules: the flex and bison rules, the shader compile rule, the package configuration, the public header list and the vcpkg triplets. |
| `DEVNOTES_DETAILS/` | Developer notes on single subjects; `DEVNOTES.md` beside it is the status overview. |
| `doc/` | An older static HTML documentation set. The maintained documentation is this site, under `docs/site/`. |
| `docs/` | This site (`docs/site/`), its link checker (`docs/tools/`), reference documents (`docs/references/`) and architecture notes. |
| `examples/` | Example RIB scenes (`rib/`), a display driver (`display/`), a DSO shadeop (`dsotest/`) and binding examples in C, Python and Lua (`bindings/`). |
| `geometry/` | Sample models as RIB files, installed with openRender. |
| `man/` | Manual pages for `orender`, `oshader`, `otexmake`, `sloinfo`, `rsloinfo` and `orender-wire`. |
| `scripts/` | `setup-vcpkg-macos.sh`, which sets up a shared vcpkg checkout for macOS builds. |
| `shaders/` | The shipped shaders as `.sl` sources, and the shader headers in `shaders/includes/`. The build compiles them into the build tree. |
| `specs/` | Design documents, one directory per feature. |
| `src/` | The source code (below). |
| `tests/` | Unit, regression and image tests, run with `ctest`. |
| `textures/` | Two sample textures. |

## src

| Directory | Contents |
|---|---|
| `common/` | `libRIBCommon`: shared infrastructure (math, memory arenas, diagnostics, statistics, sampling, the RenderMan tokens, the plug-in version check, the shader format versions). |
| `display/` | The display drivers: `file` (TIFF and PNG), `framebuffer`, `openexr`, `rgbe` and `oiio`, and the driver interface `dsply.h`. |
| `imageio/` | `libRIBImageIO`, the OpenImageIO image library, built only with `OPENRENDER_ENABLE_OIIO`. |
| `include/` | The shared plug-in convention `orplugin.h` / `orplugin.hpp`, and the logging header. |
| `libshader/` | The shading language: the compiler, the shader inspection reader, the shader metadata API and the shading engine (below). |
| `lua/` | `prman.lua`, the Lua binding. |
| `orender/` | The `orender` program. |
| `oshader/` | The `oshader` shader compiler program. |
| `otexmake/` | The `otexmake` texture preparation program. |
| `precomp/` | `precomp`, a program that generates numeric tables used by the renderer. It is built but not installed. |
| `preview/` | `orender-wire`, the scene and data viewer: its library and the macOS and Linux front ends. |
| `procedures/` | The loader for procedural (`dlo.h`), implicit-surface (`implicit.h`) and `DynamicLoad` modules. |
| `python/` | `prman.py`, the Python binding. |
| `ri/` | The RenderMan Interface and the renderer (below). |
| `rslo/` | Compatibility only: old CMake target names and a forwarding `rslo.h`. |
| `shadeop/` | `libRIBShadeop`: the DSO shadeop loader and its interface `shadeop.h`. |
| `sloinfo/` | The `sloinfo` program (installed also as `rsloinfo`). See [Shader inspection](/manual/reference/shader-library). |

## src/libshader

| Directory | Contents |
|---|---|
| `compiler/` | The shading language compiler, which writes `.rslo` and, with the JIT, `.slo`. |
| `runtime/` | The `.rslo` inspection parser and `rslo.h`, part of `libRSLInfo`. |
| `metadata/` | `libRSLInfo`: the shader metadata API and its readers for both formats. |
| `shading/` | `libRSLRuntime`: the shading engine, the interpreter, the JIT and both shader loaders. |
| `include/` | The shading engine's API headers and the shader metadata header (not installed). |
| `tests/` | Tests of the compiler and of the compiled shaders. |

## src/ri

| Directory | Contents |
|---|---|
| `core/` | Core headers shared by the renderer's parts (rays, shaders, shading state, noise). |
| `dataviewer/` | Readers that let `orender-wire` show photon maps, irradiance caches, point clouds and brick maps. |
| `geometry/` | The primitives: tessellation, dicing, ray intersection, CSG, subdivision, blobbies, area-light sampling. |
| `hiders/` | The hiders (reyes, zbuffer, raytrace, photon) and the code they share: sampler, compositor, pixel filter. |
| `output/` | The RIB writer. |
| `parse/` | The RIB parser and the RenderMan Interface entry points (`ri.h`). |
| `render/` | The renderer core: frames, displays, the imager, network rendering. |
| `state/` | The graphics state: attributes, options, transforms, declarations, the camera. |
| `texture/` | Textures, texture baking, point clouds, brick maps, the irradiance cache and the photon store. |
| `transport/` | The integrators and their registry. |
