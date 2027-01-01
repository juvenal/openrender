---
title: "Installing / running openRender"
---

openRender is a renderer with no modelling interface. It reads RIB files (the RenderMan Interface Bytestream), and it can be linked into a program as a C/C++ library through the RenderMan interface (`ri.h`). This manual does not teach that interface: a book such as *The RenderMan Companion* does, and [the RISpec page](/references/renderman-rispec) lists what openRender implements of it.

You can install a [release](#releases), install a [nightly build](#nightly-builds) of `master`, or build openRender from source, with CMake, from the repository at [github.com/juvenal/openrender](https://github.com/juvenal/openrender).

## Releases

The released versions are on the [releases page](https://github.com/juvenal/openrender/releases), tagged `vX.Y.Z`. 1.4.15 is the current one; 1.0.0, 1.0.5, 1.1.0, 1.1.5, 1.2.0, 1.2.5, 1.3.0, 1.3.5 and 1.4.0 are published too. Each was built from its release line, `release/X.Y`, and passed that commit's full test suite; its notes list the tests skipped because of open issues. A release has the same packages as a nightly build, in the table below.

## Nightly builds

When `master` has changed, a nightly build of it is published as a prerelease on the [releases page](https://github.com/juvenal/openrender/releases), tagged `vX.Y.Z-nightly.YYYYMMDD`. Each build has passed the full test suite, and its notes list the tests skipped because of open issues. A nightly build is a test build, not a release. The newest 14 are kept.

| Package | Layout | Runs on |
|---|---|---|
| `openrender_*.deb` | [system](#install-layout) | Ubuntu 24.04, on Intel/AMD (`amd64`) or ARM (`arm64`), with the distribution's libraries and its LLVM 18 |
| `openrender-*-linux-*.tar.gz` | [self-contained](#install-layout) | Linux with glibc 2.39 or newer, on `x86_64` or `aarch64` |
| `openrender-*-macos-arm64.pkg` and `.tar.gz` | [self-contained](#install-layout) | macOS on Apple Silicon; the installer is not signed or notarized |

On Linux the `openrender-desktop` package, `.deb` or archive, is optional. It holds the programs that need a desktop, the `framebuffer` display's window and [orender-wire](/tools/orender-wire), and needs GTK 4. Its archive unpacks over the main one. There is no package for Intel Macs or for Windows. `SHA256SUMS` holds the checksum of every file.

## Prerequisites

Required:

- A C++20 compiler with `<format>` and `<source_location>`: GCC 13 or newer, Clang 17 or newer with libc++, or Clang with libstdc++ 13 or newer. GCC 11 and 12 cannot build the tree, which rules out the stock compiler of Ubuntu 22.04.
- CMake 3.19 or newer.
- libtiff, libpng and zlib.
- flex and bison. The RIB and shading-language parsers are generated during the build and the repository holds no generated copies, so both are mandatory. The configure step stops and names the one that is missing.

Optional, each enabling a component:

- LLVM 15 or newer: the JIT shading backend (`oshader --jit`, `.slo` shaders). Without it the configure prints `LLVM not found -- JIT shader path disabled, shaders run interpreted`, and every shader runs in the bytecode interpreter.
- OpenEXR with Imath (OpenEXR 3), or with IlmBase (OpenEXR 2.5 or newer): the `openexr` display driver.
- On Linux, X11 for the framebuffer window helper `orender-fb-linux`, which also uses Wayland, wayland-protocols and libdecor when they are present.
- On Linux, GTK 4 (4.10 or newer), libadwaita (1.4 or newer), libepoxy and OpenGL for the `orender-wire` viewer. On macOS the viewer and the framebuffer use the system frameworks and need no extra packages.
- OpenImageIO 3.0 or newer, for the optional OpenImageIO image backend and the `oiio` display driver. It is off by default; see [Building](/development/building#optional-openimageio).

## Building

The same commands work on every platform:

```
git clone https://github.com/juvenal/openrender.git
cd openrender
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local/openrender
cmake --build build --config Release
```

Then run the test suite, and install:

```
ctest --test-dir build
cmake --install build
```

Choose the install directory with `CMAKE_INSTALL_PREFIX` when you configure. The renderer's default search paths and the location of its `.orenderrc` are compiled in from it, so `cmake --install --prefix` with another directory does not move everything (GitHub #23).

### Building without the JIT

```
cmake -S . -B build -DOPENRENDER_ENABLE_JIT=OFF
```

LLVM is then not looked for at all. You get the bytecode interpreter, which renders every shader the JIT does. `.slo` files are not built or loaded: a scene that asks for `"slo"` gets a warning and the `.rslo` is used. Nothing else in the renderer changes. In such a build `ctest` lists every `-slo` test as disabled, and the test `SloGates_JitlessDisabled` checks that.

### macOS

The dependencies come from [Homebrew](https://brew.sh):

```
brew install cmake libtiff libpng bison
brew install llvm openexr        # optional components
```

- You do not need Homebrew's flex: the system flex is recent enough.
- You do need Homebrew's bison. macOS ships bison 2.3, which is too old for the grammars. Homebrew's bison is not put on your `PATH`, but the build looks for it in `/opt/homebrew/opt/bison/bin` and `/usr/local/opt/bison/bin` by itself.
- Homebrew's LLVM is not on your `PATH` either; the build finds it through `llvm-config` in `/opt/homebrew/opt/llvm/bin` or `/usr/local/opt/llvm/bin`.

If Homebrew lives somewhere else, point CMake at it with `-DCMAKE_PREFIX_PATH=<your Homebrew prefix>`.

Homebrew's packages are built for the macOS version Homebrew builds on, which can be newer than the macOS version openRender targets. `INSTALL.md` in the source tree describes how to take the libraries from vcpkg instead.

### Linux

Ubuntu 24.04 LTS is the supported baseline, and its default archive has everything:

```
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake pkg-config \
  flex bison \
  libtiff-dev libpng-dev zlib1g-dev \
  llvm-18-dev \
  libopenexr-dev libimath-dev \
  libx11-dev libwayland-dev wayland-protocols libdecor-0-dev \
  libgtk-4-dev libadwaita-1-dev libepoxy-dev libgl-dev
```

The last two lines are for the windows: X11, Wayland and libdecor for the framebuffer helper, GTK 4, libadwaita, libepoxy and OpenGL for `orender-wire`. `libx11-dev` is required for the framebuffer helper; the other packages are looked for and skipped when absent. Any LLVM from 15 up works in place of `llvm-18-dev`; leave it out with `-DOPENRENDER_ENABLE_JIT=OFF`.

On other distributions the package names differ, but the set is the same, and the configure step names anything it cannot find.

### Windows

Generate a Visual Studio solution with CMake and build it; `INSTALL.md` has the commands for Visual Studio 2019 and newer. Windows is not tested: the development and the test runs happen on macOS and Linux.

## Install layout

The layout is chosen with `INSTALL_SELFCONTAINED` (on by default):

| Layout | Everything goes to | `ORENDERHOME` |
|---|---|---|
| self-contained (`-DINSTALL_SELFCONTAINED=ON`) | one directory, the install prefix: `bin/`, `lib/`, `include/`, `shaders/`, `displays/`, `procedurals/`, `textures/`, `ribs/`, `geometry/`, ... | the install prefix, for example `/usr/local/openrender` |
| system (`-DINSTALL_SELFCONTAINED=OFF`) | the usual system directories: programs in `<prefix>/bin`, libraries in `<prefix>/lib`, data in `<prefix>/share/openRender`, display drivers and procedurals in `<prefix>/lib/openRender` | `<prefix>/share/openRender`, for example `/usr/local/share/openRender` |

`bin/` holds:

| Program | What it does |
|---|---|
| `orender` | the RIB renderer |
| `oshader` | the shading-language compiler |
| `sloinfo` | lists the parameters of a compiled shader, `.rslo` or `.slo`; `rsloinfo` is a link to it |
| `otexmake` | the texture tool (`-imageio legacy` or `-imageio oiio` chooses the image library, see [Options](/manual/reference/options#image-io-options)) |
| `orender-wire` | the interactive viewer for RIB scenes and for precomputed data files (photon maps, caches, point clouds, brick maps); a link to the program in `libexec/` (see [orender-wire](/tools/orender-wire)) |

## Running

Set `ORENDERHOME` to the directory in the table above, and add the `bin` directory to `PATH`. With bash:

```
export ORENDERHOME=/usr/local/openrender
export PATH=$PATH:$ORENDERHOME/bin
```

You can put these lines in `~/.profile`. With tcsh, in `~/.tcshrc`:

```
setenv ORENDERHOME /usr/local/openrender
set path=($path $ORENDERHOME/bin)
```

On Windows, add `ORENDERHOME` in System Properties, Environment Variables.

The programs of a self-contained install find their libraries in `../lib` by themselves, so `LD_LIBRARY_PATH` (`DYLD_LIBRARY_PATH` on macOS) is needed only if you move the libraries.

Then render:

```
orender scene.rib
```

### Exit status

| Status | Meaning |
|--------|---------|
| 0 | The render finished and no error was reported. Warnings, such as a deprecated `Hider` name or an unknown command-line option, do not change the status. |
| 1 | A command-line error, found before anything is rendered: an option without its value (`-c`, `-s`, `-k`, `-f`), client and server options combined, a RIB file that does not exist with `-P:n`, or subprocesses that could not be started. |
| 255 | At least one error or severe error was reported while the RIB files were read or rendered, for example a RIB syntax error or a RIB file that cannot be found. |

The 255 status is set at the end, so the frames are still rendered and their images written: a script must check the status, not only whether the image exists. `-q` hides the messages, not the status. With `ErrorHandler "abort"` the renderer stops at the first error with status 255, and an image file it had already opened may be incomplete. An error reported while the renderer starts, before the RIB files are read, such as a failed connection to a render server, does not change the status.

### The `.orenderrc` file

At start-up the renderer reads `$ORENDERHOME/.orenderrc`, before your RIB files. It is plain RIB, and the install puts the project's copy there. The shipped file sets the default shader format and the search paths, which include the directories under `%ORENDERHOME%`, a `Format` and `PixelSamples`. Edit it to change the defaults for every render. Without `ORENDERHOME` the file is not read.

To check which file was read, render with the log level at INFO: `orender -x 3 scene.rib` prints `Loaded .orenderrc defaults from '<path>'`.

Search paths for shaders, textures and other resources can also be set in a scene with `Option "searchpath"` (see [Options](/manual/reference/options#search-paths)).

## Compiling shaders

`oshader` compiles a RenderMan Shading Language (`.sl`) file into an `.rslo` file, the interpreter's bytecode:

```
oshader my_shader.sl
```

The output is named after the shader the file declares, not after the file: a file that declares `surface myshader` produces `myshader.rslo`. `-o <file>` names the output yourself.

### JIT-compiled shaders

In a build with LLVM, `oshader --jit` compiles the shader to LLVM bitcode, a `.slo`:

```
oshader --jit -o my_shader.slo my_shader.sl
```

The renderer loads both formats. `Attribute "shade" "shaderformat"` chooses one for a primitive and `Option "shaderformat" "default"` for the whole scene.

A `.slo` or `.rslo` you compile yourself is not rebuilt by anything: after you change a shader, compile it again. (The shaders in the source tree are rebuilt by the build whenever they or `oshader` change.)

### The `.sdr` extension

`oshader --legacy-sdr my_shader.sl` writes the bytecode under the older `.sdr` extension. `sloinfo` and `rsloinfo` look for `.rslo` first and fall back to `.sdr`. The renderer looks for `.rslo` and `.slo` files only.
