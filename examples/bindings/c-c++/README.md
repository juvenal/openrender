# RenderMan Interface — C/C++ Binding Example

`colorcircles.c` demonstrates how to drive openRender (or any RenderMan-compatible
renderer) through the C `Ri*` API. It generates a 101-frame animation of colored
spheres arranged in a 3-D grid and rotating around the Z axis. `first_scene.c` is a
smaller start: one lit sphere, the same scene as `../python/first_scene.py` and
`../lua/first_scene.lua`. [`docs/RI_API.md`](../../../docs/RI_API.md) explains the
interface in C, Python and Lua.

## Prerequisites

| Requirement | macOS | Linux |
|-------------|-------|-------|
| Compiler | Xcode Command Line Tools (`clang`) or Homebrew `gcc` | `clang` or `gcc` |
| openRender build | `cmake --build build --config Release` from project root | same |

The Makefile links against `openrender/lib/libRIBRender` and `libRIBCommon`
(on Linux both are needed) and includes `ri.h` from `openrender/include`:
it expects a self-contained install in the repository's
`openrender/` directory. Configure with
`-DCMAKE_INSTALL_PREFIX="$(pwd)/openrender"` from the repository root, then run
`cmake --install build` (a plain `cmake --build` does not write that directory).

## Building

Run `make` from **this directory** (`examples/bindings/c-c++/`):

```bash
make
```

The Makefile auto-detects the OS and prefers `clang`; to override the compiler:

```bash
make CC=gcc
```

This produces the `colorcircles` and `first_scene` executables in the current
directory. Each embeds a relative rpath so it can find `libRIBRender` without setting
`DYLD_LIBRARY_PATH` or `LD_LIBRARY_PATH`.

To remove the built binaries:

```bash
make clean
```

## Running

`colorcircles` takes a single argument: either a RIB filename, or `#` to render in
the program's own process.

**Write RIB to a file** (inspect or post-process the scene):

```bash
./colorcircles scene.rib
```

**Render in this process** (all 101 frames in one shot):

```bash
SHADERS="$(pwd)/../../../openrender/shaders" \
ORENDERHOME="$(pwd)/../../../openrender" \
DISPLAYS="$(pwd)/../../../openrender/displays" \
GEOMETRIES="$(pwd)/../../../openrender/geometry" \
./colorcircles '#'
```

Each frame is written to `colorSpheres.NNN.tif` (1280 × 720) in the working directory.

## How it works

`ColorSpheres(n, s)` iterates over an *n×n×n* grid and maps the (x, y, z) grid
position to an RGB color, placing a scaled sphere at each cell. The outer loop in
`main()` animates 101 frames: each frame adds a 15° Z rotation and slightly shrinks
the spheres, producing a spiral-collapse effect.

The call to `RiBegin(renderer)` with a filename argument writes the scene as RIB to
that file (a name starting with `|` writes it into a pipe to that command); passing
`"#"`, or `RI_NULL`, renders it in the program's own process.
