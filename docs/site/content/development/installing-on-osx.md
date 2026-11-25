---
title: "FAQ: Installing on macOS"
date: 2026-08-29
---

Build instructions for macOS live with every other platform's in
[Installing / running openRender](/manual/reference/installing-and-running#macos).
They are kept in one place on purpose: this page and that one used to carry
the same instructions in duplicate, and they drifted.

The short version:

```
brew install cmake libtiff libpng bison
brew install llvm openexr             # optional components

git clone https://github.com/juvenal/openrender.git
cd openrender
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Three macOS-specific points, all handled by the build system rather than by
you:

- **Homebrew's bison is required, and does not need to be on your `PATH`.**
  macOS ships bison 2.3, too old for openRender's grammars. Homebrew's is
  keg-only for exactly that reason, so CMake looks for it in
  `/opt/homebrew/opt/bison/bin` and `/usr/local/opt/bison/bin` (and in
  `/opt/homebrew/bin` and `/usr/local/bin`) before it falls back to the
  system one.
- **Homebrew's flex is optional.** CMake prefers it when it is installed, in
  the same places as bison, and otherwise uses the system flex in
  `/usr/bin/flex`, which is recent enough.
- **Homebrew's LLVM is found the same way.** It is keg-only too, and CMake
  looks for it in `/opt/homebrew/opt/llvm` and `/usr/local/opt/llvm`. It
  enables the JIT shading backend; without it the build still succeeds and
  shaders run through the bytecode interpreter.

Homebrew's libraries are built for the macOS version Homebrew built them on,
which can be newer than the build's deployment target (macOS 13.3); the
linker warns about it. To build those libraries yourself for that target, run
`scripts/setup-vcpkg-macos.sh` once and export the `VCPKG_ROOT` and
`VCPKG_INSTALLED_DIR` lines it prints: CMake then takes libpng, libtiff, zlib,
OpenEXR and LLVM from vcpkg instead of Homebrew. The choice is made at a build
directory's first configure, so switch in a fresh build directory. Building
LLVM this way takes well over an hour the first time.

See also [FAQ: Why won't openRender run?](/development/faq) for help
diagnosing a build or run that goes wrong.
