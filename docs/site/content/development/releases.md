---
title: "Release notes"
date: 2026-08-29
---

openRender 1.4.15 is the current version, published on 25 December 2026. Its packages are on the
[releases page](https://github.com/juvenal/openrender/releases), and
[Installing and running](/manual/reference/installing-and-running#releases) lists them; you can also build it from source
or install a [nightly build](/manual/reference/installing-and-running#nightly-builds) of `master`.
A build of `master` names itself `X.Y.Z-dev.S.F` (`orender -v`): `X.Y.Z` is the last milestone `master` has passed
(1.4.0 until spec 047), `S` counts the spec merges since it and `F` the fix merges since the last spec. A nightly build
names itself `X.Y.Z-nightly.YYYYMMDD`, the date it was built. The notes below record what each version contains, and
changes made in development builds.

## Versions

openRender follows Semantic Versioning. Each minor version is the merge of one spec:

| Version | Spec | What it brings |
|---|---|---|
| 1.0 | 022 | Domain separation |
| 1.1 | 039 | Sobol sampling |
| 1.2 | 030 | The hider table and the `classic` integrator |
| 1.3 | 054 | One shading rate on every hider |
| 1.4 | 042 | The `direct` integrator |
| 1.5 | 047 | Full RSL 2.0 |
| 1.6 | 049 | The OSL shading backend |
| 1.7 | 050 | The `pathtrace` integrator |
| 1.8 | 051 | Full runtime plug-in loading |

Each of 1.0 to 1.4 has a release line, made from its spec's merge commit, and every one is published on the releases
page: 1.0.0, 1.0.5, 1.1.0, 1.1.5, 1.2.0, 1.2.5, 1.3.0, 1.3.5, 1.4.0 and 1.4.15. The versions between them are not
published: a fix ported to a line raises its patch version, and only the version at the line's tip is tagged. openRender's version is independent of the versions of its plug-in interfaces,
shader formats, saved files and network protocol.

## openRender 1.4.15 (25 December 2026)

1.4.15 is 1.4.0 with fifteen fixes from `master`, each raising the patch version by one. It is built from `release/1.4`
and passed that commit's full test suite.

| Version | Issue | Fix |
|---|---|---|
| 1.4.1 | [#370](https://github.com/juvenal/openrender/issues/370) | RIB strings take RISpec 3.2's escape sequences |
| 1.4.2 | [#373](https://github.com/juvenal/openrender/issues/373) | the RIB lexer no longer echoes unmatched text to stdout |
| 1.4.3 | [#383](https://github.com/juvenal/openrender/issues/383) | raytrace pixels beyond the filter's support get no weight |
| 1.4.4 | [#166](https://github.com/juvenal/openrender/issues/166) | the default pixel filter is `gaussian 2 2` |
| 1.4.5 | [#157](https://github.com/juvenal/openrender/issues/157) | the JIT passes `fresnel()` its arguments in order |
| 1.4.6 | [#403](https://github.com/juvenal/openrender/issues/403) | the compiler's passes respect what `fresnel`, `debug` and `texture3d` read and write |
| 1.4.7 | [#294](https://github.com/juvenal/openrender/issues/294) | ambient and bound area lights follow a moving default space |
| 1.4.8 | [#155](https://github.com/juvenal/openrender/issues/155) | an orthographic camera has depth of field |
| 1.4.9 | [#167](https://github.com/juvenal/openrender/issues/167) | the shader cache answers by name and format |
| 1.4.10 | [#437](https://github.com/juvenal/openrender/issues/437) | `continue` skips the rest of the loop body on every lane |
| 1.4.11 | [#438](https://github.com/juvenal/openrender/issues/438) | `break` leaves the loop at once on every lane that takes it |
| 1.4.12 | [#433](https://github.com/juvenal/openrender/issues/433) | `break N` and `continue N` act on the Nth enclosing loop |
| 1.4.13 | [#442](https://github.com/juvenal/openrender/issues/442) | `sloinfo --rslo` fails on a file that is not a readable `.rslo` |
| 1.4.14 | [#418](https://github.com/juvenal/openrender/issues/418) | a test of per-thread shadeop data checks each render |
| 1.4.15 | [#279](https://github.com/juvenal/openrender/issues/279) | cell shading traces only from points a camera ray sees |

## openRender 1.0.5, 1.1.5, 1.2.5 and 1.3.5 (1 January 2027)

Each is its line's `.0` version with the same five fixes from `master`, each raising the patch version by one. They are
built from `release/1.0` to `release/1.3` and passed each commit's full test suite. 1.4.15 stays the current version.

| Version | Issue | Fix |
|---|---|---|
| X.Y.1 | [#360](https://github.com/juvenal/openrender/issues/360) | `orender -v` and `oshader -v` print a version that can carry a pre-release marker |
| X.Y.2 | [#368](https://github.com/juvenal/openrender/issues/368) | `orender` reads gzip-compressed RIB files, and the RIB writer writes them |
| X.Y.3 | [#369](https://github.com/juvenal/openrender/issues/369) | a syntax error in a RIB file is an error, and `orender` exits with status 255 |
| X.Y.4 | [#298](https://github.com/juvenal/openrender/issues/298) | the RIB writer writes every `Option` the renderer accepts |
| X.Y.5 | [#370](https://github.com/juvenal/openrender/issues/370) | RIB strings take RISpec 3.2's escape sequences, so a Windows path is written `"C:\\dir"` |

## openRender 1.4.0 (24 December 2026)

What 1.4.0 contains, in short.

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
