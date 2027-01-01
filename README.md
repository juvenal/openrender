# openRender

[![License](https://img.shields.io/badge/license-LGPL--2.1-blue.svg)](https://opensource.org/licenses/LGPL-2.1)
[![Language](https://img.shields.io/badge/language-C++-blue.svg)](https://isocpp.org/)
[![Standard](https://img.shields.io/badge/C++-C++20-blue.svg)](https://en.cppreference.com/w/cpp/compiler_support)

openRender is an open-source, RenderMan-compliant photorealistic renderer. It reads RIB scenes, runs RenderMan Shading
Language (RSL) shaders and renders them with Reyes and ray tracing. openRender incorporates code from Pixie, the
renderer written by Okan Arikan and its contributors, and extends it to make openRender a fully compliant RenderMan PBR
renderer in the style of RenderMan's RIS: physically based materials (`Bxdf`), shading networks (`Pattern`) and
selectable light transport (`Integrator`), alongside the classic RSL shading pipeline.

Documentation: <https://juvenal.github.io/openrender/> · Releases: <https://github.com/juvenal/openrender/releases>

## Contents

- [Status](#status)
- [Features](#features)
- [The road to PBR](#the-road-to-pbr)
- [Installing](#installing)
- [Building from source](#building-from-source)
- [Usage](#usage)
- [Project layout](#project-layout)
- [Contributing](#contributing)
- [License](#license)
- [Authors](#authors)

## Status

The current release is **openRender 1.4.15**. Each minor version marks a milestone: 1.4 added the `direct`
integrator; 1.5 will complete RSL 2.0, 1.6 adds OSL, 1.7 a path-tracing integrator and 1.8 runtime plug-ins. `master`
is ahead of the latest release, and `orender -v` prints its version with a development marker. The
[roadmap](https://juvenal.github.io/openrender/roadmap/) shows what has landed and what comes next.

## Features

### Scene description

- The RenderMan Interface: RIB files (plain or gzip-compressed), conditional RIB, archives and resources, a C API, and
  Python (`prman.py`) and Lua (`prman.lua`) bindings.
- The RIS-style statements `Integrator`, `Bxdf` and `Pattern`. A `reference` parameter connects a pattern's output to
  a material's or a shader's parameter, so materials can be driven by shading networks.
- Geometry: polygons and meshes, bilinear and bicubic patches, NURBS with trim curves, subdivision surfaces
  (Catmull-Clark and Loop, hierarchical meshes, the RISpec tags), quadrics, curves, points, blobbies, implicit
  surfaces, procedurals, DSO objects and CSG solids.
- Motion blur (transformation, deformation and camera rotation) and depth of field, on every hider.

### Rendering

- Hiders: `reyes` (the default), `zbuffer`, `raytrace` and `photon`, chosen with `Hider`. `ShadingRate` means the
  same thing on all of them.
- Integrators: `classic` (the default; the RSL shaders compute the colour) and `direct` (direct lighting of `Bxdf`
  materials at every visibility sample, with light sampling and multiple importance sampling).
- Materials: the built-in Bxdfs `diffuse`, `plastic`, `conductor`, `dielectric` and `emissive`, built on a closure
  model laid out like OSL's.
- Lights: RSL light shaders, and area lights bound to geometry with `AreaLightSource`.
- Global illumination: photon maps, irradiance caches, point clouds and brick maps, ray-traced occlusion and indirect
  diffuse. Results are the same across runs and thread counts.
- `Interior`, `Exterior` and `Atmosphere` volume shaders, and imager shaders.
- Multithreaded (`-t:n`), multiprocess (`-P:n`) and network rendering.

### Shading

- RSL with two back ends that give the same images: an interpreter (`.rslo`) and an LLVM JIT compiler (`.slo`).
- **RSL 2.0**: structs and resizable arrays compile today; class shaders and co-shaders come next, and the complete
  RSL 2.0 is the 1.5 milestone.
- **OSL**: planned for 1.6, alongside RSL.
- `oshader`, the shader compiler, and `sloinfo`, which describes compiled shaders (as text or JSON).
- Libraries for other programs: `libRSLCompile` compiles shaders, and `libRSLShade` runs them in a host that has no
  renderer.

### Images and textures

- Output: TIFF, PNG, OpenEXR and Radiance RGBE files, a framebuffer window, deep shadow maps and any number of arbitrary
  output variables.
- Textures: tiled texture, environment and shadow maps, made with `otexmake` from TIFF, PNG, OpenEXR and RGBE images.
- **OpenImageIO** (optional, version 3.0 or newer, `-DOPENRENDER_ENABLE_OIIO=ON`): an image backend that reads source
  images and bakes textures, and an `oiio` display driver.
- Versioned plug-in interfaces for display drivers, shader DSOs and procedurals.

### Tools

- `orender`, the renderer, with a machine interface for other programs: `--events` writes a JSON Lines stream of a
  render's frames, progress, statistics and messages, and `--capabilities` reports what the build can do.
- `orender-wire`, an interactive wireframe preview of RIB scenes, on macOS and Linux.

## The road to PBR

openRender keeps the classic RenderMan pipeline working while it builds a physically based one beside it. A scene
chooses between them per frame with `Integrator` and per object with `Surface` or `Bxdf`; a scene that uses neither
statement renders exactly as before.

| Milestone | Version | State |
| --- | --- | --- |
| Hider and integrator registries, `Integrator "classic"` | 1.2 | Released |
| One shading rate on every hider; the OpenImageIO backend | 1.3 | Released |
| Closures and `Bxdf`, `Pattern` networks, the light service, `Integrator "direct"` | 1.4 | Released |
| RSL 2.0: structs and resizable arrays done; class shaders and co-shaders next | 1.5 | In progress |
| OSL shaders alongside RSL | 1.6 | Planned |
| A path-tracing integrator | 1.7 | Planned |
| Runtime plug-ins for hiders, integrators and Bxdfs | 1.8 | Planned |

## Installing

The [releases page](https://github.com/juvenal/openrender/releases) has, for each version, self-contained Linux archives
(x86_64 and arm64), `.deb` packages, a macOS (Apple silicon) installer and archive, and the desktop packages.
[Installing and running](https://juvenal.github.io/openrender/manual/reference/installing-and-running/) describes each
one.

## Building from source

Requirements:

- A C++20 compiler with `<format>`: GCC 13 or newer, or Clang 17 or newer. Ubuntu 24.04 is the supported Linux
  baseline.
- CMake 3.19 or newer.
- flex and bison (both required; on macOS use Homebrew's bison, because the system one is too old).
- libtiff, libpng and zlib. Optional: OpenEXR; LLVM 15 or newer for the JIT (`-DOPENRENDER_ENABLE_JIT=OFF` builds the
  interpreter only); OpenImageIO 3.0 or newer.

```bash
git clone https://github.com/juvenal/openrender.git
cd openrender
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j4
ctest --test-dir build -L visual       # optional: the visual regression suite
```

On macOS the libraries come from Homebrew by default, or from vcpkg when `VCPKG_ROOT` is set (see
`scripts/setup-vcpkg-macos.sh`). [INSTALL.md](INSTALL.md) covers the details, the install layouts and every CMake
option.

## Usage

```bash
orender scene.rib                    # render a RIB file
orender -t:4 scene.rib               # with 4 threads
orender -f 1:10 scene.rib            # frames 1 to 10 only
orender -p scene.rib                 # show progress
orender --capabilities               # what this build supports
orender --events - scene.rib         # a JSON Lines event stream on standard output

oshader plastic.sl                   # compile a shader for the interpreter (.rslo)
oshader --jit plastic.sl             # compile it for the JIT (.slo)
sloinfo plastic.rslo                 # describe a compiled shader
```

For network rendering, start a server on each machine with `orender -r <port>`, then render with
`orender scene.rib -s host1:port1,host2:port2`. `man orender` lists every option.

A small physically based scene: a plastic sphere on a diffuse floor, lit by a disk area light. A light declared inside an
attribute block is switched off when the block ends, so `Illuminate 1 1` switches it on for the rest of the scene. A scene with no `LightSource` before `WorldBegin` also
gets the default ambient light, which `Integrator "direct"` skips with a one-line notice.

```
Integrator "direct"
Display "sphere.tif" "file" "rgba"
Format 400 300 1
PixelSamples 4 4
Projection "perspective" "fov" [40]
Translate 0 -0.5 6
WorldBegin
  Attribute "visibility" "int transmission" [1]
  AttributeBegin
    AreaLightSource "arealight" 1 "float intensity" [4]
    Translate 0 3 0
    Rotate 90 1 0 0
    Disk 0 0.75 360
  AttributeEnd
  Illuminate 1 1
  AttributeBegin
    Bxdf "plastic" "float roughness" [0.2]
    Translate 0 0.5 0
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    Bxdf "diffuse"
    Rotate -90 1 0 0
    Disk -0.5 5 360
  AttributeEnd
WorldEnd
```

[Closures, Bxdf and closuremode](https://juvenal.github.io/openrender/manual/reference/closures/) and
[Patterns and connected parameters](https://juvenal.github.io/openrender/manual/reference/patterns/) describe the
materials and the shading networks.

## Project layout

```
├── CMake/            CMake modules and vcpkg triplets
├── docs/             The documentation site (Hugo) and the process documents
├── examples/         Example RIB scenes
├── man/              Manual pages
├── shaders/          The shipped RSL shader library
├── specs/            Feature specifications, one directory each
├── src/
│   ├── common/       Shared infrastructure (libRIBCommon)
│   ├── ri/           The RenderMan interface and the renderer: scene parsing, graphics state, geometry,
│   │                 hiders, integrators, textures and rendering
│   ├── libshader/    The shader compiler (libRSLCompile), the shading engine (libRSLRuntime), closures,
│   │                 lights, shader metadata (libRSLInfo) and the shading runtime library (libRSLShade)
│   ├── imageio/      The optional OpenImageIO backend (libRIBImageIO)
│   ├── display/      Display drivers
│   ├── shadeop/      Shader DSO operands
│   ├── procedures/   Procedural geometry plug-ins
│   ├── orender/      The renderer program
│   ├── oshader/      The shader compiler program
│   ├── sloinfo/      The shader inspector
│   ├── otexmake/     The texture maker
│   ├── preview/      orender-wire, the wireframe preview
│   └── python/, lua/ Language bindings
├── tests/            Unit, visual regression and architecture tests
├── ChangeLog.md      What changed in each release
├── NEWS.md           Release news, in more detail
├── DEVNOTES.md       Developer notes and status
└── INSTALL.md        Building and installing
```

## Contributing

Contributions are welcome: pull requests, bug reports, feature requests and documentation. Every change reaches
`master` through a pull request that passes the full test suite on macOS and Linux; `DEVNOTES.md` and
`DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` describe the process.

- Write C++20 and format edited files with the repository's `.clang-format`.
- Keep existing RIB files and shaders working, and follow RISpec 3.2 where it defines a behaviour.
- Add tests with new functionality, and update the documentation.

## License

openRender is licensed under the GNU Lesser General Public License v2.1 (LGPL-2.1). See [LICENSE.md](LICENSE.md) for
the full text; [COPYING.md](COPYING.md) points to the same.

## Authors

### Current maintainer

- **Juvenal A. Silva Jr.** <juvenal.silva@v2-labs.press>

### Pixie

openRender incorporates code from Pixie, created by **Okan Arikan**, with contributions from George Harker, Gary Oliver
and Kirk Bailey, Bruce Walter, Moritz Moeller, Jordan Smith, Mayur Patel, Ashton Edwin-Kent, Eliot Mack and Raphael
Sebbe.

For the complete list, see [AUTHORS.md](AUTHORS.md).
