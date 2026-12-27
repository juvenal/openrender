---
title: "FAQ"
date: 2026-08-29
---

## Troubleshooting

- [Why won't openRender run?](#why-wont-openrender-run): common issues and solutions
- [What's wrong with my render?](/development/whats-wrong-with-my-render): rendering problems and fixes
- [How do I install on macOS?](/development/installing-on-osx): installation notes for macOS

## Why won't openRender run?

This is a list of things to check if you can't get openRender to build or run.

## Are the requirements satisfied?

Install a [release](/manual/reference/installing-and-running#releases)
(1.4.15 is the current one) or a
[nightly build](/manual/reference/installing-and-running#nightly-builds), a
test build of `master`, for Linux or macOS on Apple Silicon, or build it
from source. To build it,
the full prerequisite list is in
[Installing / running openRender](/manual/reference/installing-and-running#prerequisites),
but the ones that most often go missing are:

- **libtiff, libpng and zlib**: required. Textures and output images go
  through them.
- **flex and bison**: required for every build. The parsers are generated
  from their grammars at build time, and no generated copy is kept in the
  repository. On macOS, bison must be Homebrew's, because the system bison is
  version 2.3 and too old. See
  [Installing on macOS](/development/installing-on-osx).
- **LLVM 15 or newer**: optional. Without it, CMake prints
  `LLVM not found -- JIT shader path disabled, shaders run interpreted` and
  the renderer uses the bytecode shader interpreter. That is a working
  configuration, not a broken one.
- **X11** (Linux only): the framebuffer display helper `orender-fb-linux`
  links against it. macOS uses a native helper and needs no X11.

If configuration fails, read the CMake output: it names each dependency it
could not find.

## Is the install where the renderer looks?

The default search paths for shaders, textures, display drivers, archives and
procedurals are compiled into the renderer from the install prefix given when
the build was configured. Each of them starts with the current directory and
can be extended with an environment variable: `SHADERS`, `TEXTURES`,
`DISPLAYS`, `RIBS`, `PROCEDURALS`, `MODULES` and `GEOMETRIES`.

So set the prefix when you configure, not when you install:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local/openrender
cmake --build build --config Release
cmake --install build
```

Giving a different `--prefix` to `cmake --install` fails in the default
self-contained layout (GitHub #23).

## Check that `ORENDERHOME` is set

`ORENDERHOME` is the directory that holds the renderer's `.orenderrc`, the
defaults read before every scene. The framebuffer display also looks for its
helper program in `$ORENDERHOME/bin`; with `ORENDERHOME` unset it looks next to
`orender` instead, and then on the `PATH`. Which directory to use depends on
the install layout:

- **Self-contained** (the default, `-DINSTALL_SELFCONTAINED=ON`): everything
  lives under the install prefix, and `ORENDERHOME` is that prefix, for
  example `export ORENDERHOME=/usr/local/openrender`. The programs find their
  libraries in `lib/` next to `bin/` by themselves.
- **System / FHS layout** (`-DINSTALL_SELFCONTAINED=OFF`): programs go to
  `<prefix>/bin`, libraries to `<prefix>/lib`, and the renderer's data and
  `.orenderrc` to `<prefix>/share/openRender`. That last path is
  `ORENDERHOME`. If the loader does not search `<prefix>/lib`, add it to
  `LD_LIBRARY_PATH` (Linux) or `DYLD_LIBRARY_PATH` (macOS).

You will usually also want the install's `bin/` on your `PATH`.

To confirm the renderer found its home, run a scene with
`orender -x 3 scene.rib` (log level INFO) and look for the line
`Loaded .orenderrc defaults from '...'`.

## Errors about libtiff

libtiff is used for reading textures and writing final images. If you get
complaints about an incompatible version, install a current one through your
platform's package manager (`brew install libtiff` on macOS, your
distribution's `libtiff` development package on Linux) and reconfigure so
CMake picks the new one up.

## Errors about X11 (Linux)

The framebuffer display opens its window through a separate helper process,
`orender-fb-linux`. When it was built with Wayland support (CMake finds the
Wayland libraries through pkg-config) and `WAYLAND_DISPLAY` is set, it opens a
Wayland window; otherwise it uses X11. If a render that uses the framebuffer fails to show anything under
X11, check that `DISPLAY` is set, that the X server is running, and that
`xauth` permissions let you open a window on that display.

This does not apply to macOS, which uses a native helper (`orender-fb-macos`)
and needs no X11 at all. Renders that write to a file rather than the
framebuffer need neither.

## Compiling seems to hang

`src/libshader/shading/execute.cpp` and `src/ri/hiders/stochastic.cpp` take
much longer to compile than the other files. This is expected. The first
expands the macros of every shading opcode and builtin function into the
interpreter; the second includes a generated header of more than 13,000 lines,
twice, with one rasterizer routine for each combination of options, so that at
render time the code that runs is exactly the one needed and no more.

If a build appears stuck, check whether it is compiling one of these two files
before assuming it has hung. A parallel build (`cmake --build build -j 4`)
keeps the other files moving meanwhile.
