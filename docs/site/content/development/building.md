---
title: "Building from source"
date: 2025-12-10
---

openRender is built with CMake 3.19 or newer and a C++20 compiler. The compilers, libraries and packages each platform needs are listed in [Installing and running](/manual/reference/installing-and-running); `INSTALL.md` in the repository has the same list.

## Configure and build

```
git clone https://github.com/juvenal/openrender.git
cd openrender
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -j4 --output-on-failure -LE 'determinism-sweep|gi_determinism_long'
```

The `ctest` line runs the everyday test set. It leaves out the full determinism sweep and the long global-illumination forms, which take much longer; run them alone with `-L '^determinism-sweep$'` or `-L '^gi_determinism_long$'`.

flex and bison are required: the repository holds no generated parser sources. On macOS, use Homebrew's bison; the system bison is too old. The system flex is fine.

The build also compiles every shipped shader into `build/shaders/`, as `.rslo` and, with the JIT, `.slo`. Editing a shader, a shader header or the compiler recompiles the shaders on the next build.

## Build options

| Option | Default | Meaning |
|---|---|---|
| `OPENRENDER_ENABLE_JIT` | `ON` | Build the LLVM JIT, which runs `.slo` shaders. `OFF` skips LLVM entirely and builds the interpreter alone. |
| `OPENRENDER_LLVM_MIN_VERSION` | `15` | The oldest LLVM major version the JIT accepts. An older LLVM switches the JIT off with a warning; no LLVM at all switches it off with a status message. |
| `INSTALL_SELFCONTAINED` | `ON` | `ON`: everything installs under the prefix, which becomes `ORENDERHOME` (`bin/`, `lib/`, `include/`, `shaders/`, `displays/`, ...). `OFF`: a system (FHS) layout, with data under `share/openRender/`, plug-ins under `lib/openRender/` and headers under `include/openRender/`. |
| `OPENRENDER_ENABLE_OIIO` | `OFF` | Build the OpenImageIO image backend and the `oiio` display driver (below). |
| `OPENRENDER_TSAN` | `OFF` | Build with ThreadSanitizer. Turns the JIT off and leaves out the macOS viewer. Use a separate build directory. |
| `OPENRENDER_VERSION_PRERELEASE` | `dev.S.F` | The pre-release marker of the version strings: `orender -v` prints `X.Y.Z-dev.S.F`, where `X.Y.Z` is the version in the root `CMakeLists.txt`, `S` counts the spec merges since that version's milestone and `F` the fix merges since the last spec. The default is kept in the same file and raised as `master` moves on. An empty value builds a plain `X.Y.Z`. The environment variable of the same name is read when the option is not given. |
| `OPENRENDER_COMPAT_SOVERSION` | the major version | The SOVERSION of the shared libraries; set an older major to stay compatible with an older ABI. |
| `OPENRENDER_PYTHONDIR` | `python` (self-contained), `share/openRender/python` (FHS) | Where `prman.py` is installed. |
| `OPENRENDER_LUADIR` | `lua` (self-contained), `share/openRender/lua` (FHS) | Where `prman.lua` is installed. |

On macOS the minimum deployment target is 13.3 unless `CMAKE_OSX_DEPLOYMENT_TARGET` is set.

The JIT needs LLVM 15 or newer. CMake looks for any installed LLVM and compares its version with `OPENRENDER_LLVM_MIN_VERSION` itself, so a newer LLVM is accepted. On macOS without vcpkg, Homebrew's `llvm` is found through `llvm-config`.
{.tip}

## vcpkg on macOS

By default the macOS build links libtiff, libpng, zlib, OpenEXR and LLVM from Homebrew. Homebrew's packages are built for the macOS version of Homebrew's own build machines, which may be newer than openRender's deployment target. To build them for that target instead, use vcpkg:

```
scripts/setup-vcpkg-macos.sh
```

The script clones and bootstraps a shared vcpkg checkout (by default `~/.vcpkg`) and prints two `export` lines, for `VCPKG_ROOT` and `VCPKG_INSTALLED_DIR`, to add to your shell profile; it does not edit the profile itself. With `VCPKG_ROOT` set, a plain `cmake -S . -B build` uses vcpkg with no further flags, and every checkout that points at the same `VCPKG_INSTALLED_DIR` shares one set of compiled libraries. The first build of LLVM through vcpkg takes a long time; later builds reuse it.

The choice between Homebrew and vcpkg is made at a build directory's first configure. Setting or unsetting `VCPKG_ROOT` later has no effect on that directory: delete it, or use a new one, when you switch.
{.warn}

## Optional: OpenImageIO

`-DOPENRENDER_ENABLE_OIIO=ON` (off by default) adds an OpenImageIO image backend (`libRIBImageIO`), the `oiio` display driver and the `Option "imageio"` selection. It needs OpenImageIO 3.0 or newer. If OpenImageIO is missing or older, the configure warns and builds without it.

- macOS with vcpkg: the `oiio` feature installs into a directory of its own, `<VCPKG_INSTALLED_DIR>-oiio`, never the shared one; the configure refuses the shared directory.
- macOS with Homebrew: `brew install openimageio`. This combination has not been tested; the tested ones are vcpkg's static OpenImageIO on macOS and a shared build in a prefix on Linux.
- Linux: Ubuntu 24.04's OpenImageIO (2.4.17) is too old. Build OpenImageIO 3.1.14 into a prefix with `-DOpenImageIO_BUILD_MISSING_DEPS=all` and configure openRender with `-DOpenImageIO_ROOT=<prefix>`. OpenColorIO 2.3 is required (`BUILD_MISSING_DEPS=all` builds it).

OpenImageIO 3.1.14's first configure stops at a tag check on its pystring dependency, because the upstream branch it pins has moved. In `<build>/deps/pystring` run `git fetch --unshallow`, then `git checkout -B master 381829c2c1696ffec9277b339952a9588e6e67cf`, and configure again. Do not set `OpenImageIO_DEPENDENCY_BUILD_ALLOW_UNVERIFIED_TAGS=ON`.
{.warn}

CI and the release builds do not include OpenImageIO in this release. More detail: `INSTALL.md` and `DEVNOTES_DETAILS/IMAGE_IO.md`.

## Installing

```
cmake --install build
```

The prefix is `CMAKE_INSTALL_PREFIX`, set at configure time. What to set after installing, and how to run a first render, is in [Installing and running](/manual/reference/installing-and-running).
