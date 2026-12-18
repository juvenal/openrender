---
title: "Release notes"
date: 2026-08-29
---

openRender 1.0.0, the current version, is in development and has no tagged release yet; build it from source as
[Installing and running](/manual/reference/installing-and-running) describes. A development build names itself
`1.0.0-dev.N` (`orender -v`); a larger `N` is a later build of `master`. The notes below record changes made in
development builds.

## openRender 1.0.0 (in development)

What 1.0.0 contains, in short.

**Shading.** A second shader backend: `oshader --jit` compiles a shader to LLVM bitcode (`.slo`), which the renderer turns into native code when it loads the shader. The bytecode interpreter (`.rslo`) remains, and the format is chosen per primitive (`Attribute "shade" "shaderformat"`), for the whole scene (`Option "shaderformat" "default"`), or else by the build's default, `.rslo`. A shader whose preferred format is missing or refused loads in the other format. Imager shaders run with the seven variables the specification gives them (`Ci`, `Oi`, `alpha`, `P`, `time`, `ncomps`, `dtime`), after exposure and before quantization. See [Imager shaders](/manual/reference/imager-shaders).

**Geometry.**

- [Solid CSG operations](/manual/reference/solid-csg-operations): union, intersection and difference, nested to any depth. Implicit surfaces, DSO geometry, points, curves and object instances cannot be operands.
- [Subdivision surfaces](/manual/reference/subdivision-surfaces): the Catmull-Clark and Loop schemes, the `hole`, `crease`, `corner`, `interpolateboundary`, `facevaryinginterpolateboundary`, `facevaryingpropagatecorners` and `creasemethod` tags, per-face overrides through `HierarchicalSubdivisionMesh` (Catmull-Clark only), and motion blur.
- [NURBS trim curves](/manual/reference/nurbs-trim-curves): one point-in-trim test serves both REYES dicing and ray intersection, so a trimmed surface has the same holes under every hider.
- [Blobby implicit surfaces](/manual/reference/blobby-implicit-surfaces): all four field primitives (constant, ellipsoid, segment, repelling plane) and all eight combining operations (add, multiply, maximum, minimum, subtract, divide, negate, identity).

**Hiders.** The REYES and ray-trace hiders share one per-pixel sample generator and one compositor for transparency and matte objects, and the reyes, zbuffer and raytrace hiders share one pixel-filter step, so they no longer each implement these on their own. See [Hiders](/manual/reference/hiders).

**Tools.**

- [orender-wire](/tools/orender-wire), a viewer for RIB scenes and for the data files a render writes: photon maps, irradiance caches, point clouds and brick maps. It uses Metal on macOS and GTK 4 on Linux.
- The `framebuffer` display driver shows the image in a separate helper program, `orender-fb-macos` or `orender-fb-linux`, and sends it the pixels over a local socket.
- Python and Lua bindings, `prman.py` and `prman.lua`, write RIB from a script: to standard output, to a `.rib` file, or into a renderer started as a command.

## Development build (2026-08-27)

- Fixed a `.rslo` interpreter crash triggered by comparing a varying-indexed
  element of a `uniform string` array against a string, e.g. `usarr[findex]
  == "a"` where `findex` is a varying value (such as a loop counter or a
  per-point computed index). Shaders using this pattern used to crash; they
  now render correctly under both the interpreter (`.rslo`) and JIT (`.slo`)
  backends.
- Investigated the LLVM JIT (`.slo`) shading backend's per-instruction call
  overhead for computations that only need to run once per shader invocation
  rather than once per shading point. A targeted fix was implemented and
  independently verified as functioning correctly, but controlled
  measurement found it produced no measurable wall-clock improvement on any
  tested shader — JIT-rendered shaders continue to run at roughly the same
  speed relative to the interpreter as before (about 1.05x-1.4x depending on
  the shader, unchanged within measurement noise). JIT shading correctness
  is unaffected either way.
