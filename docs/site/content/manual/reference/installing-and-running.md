---
title: "Installing / running openRender"
---

openRender is a renderer with no modelling interface. It reads RIB files (the RenderMan Interface Bytestream), and it can be linked into a program as a C/C++ library through the RenderMan interface (`ri.h`).

## Requirements

Building needs flex, bison and libtiff, among others (see `INSTALL.md` in the source tree). OpenEXR is optional; it is needed only for the `openexr` display driver.

## Install layout

A self-contained install puts everything under one directory, which becomes `ORENDERHOME`. A non-self-contained install is also possible. The installed tree has `bin/`, `include/`, `lib/`, `displays/` and `doc/`; `bin/` holds:

- `orender`: the RIB renderer.
- `oshader`: the shading-language compiler.
- `rsloinfo`: information about a compiled shader.
- `otexmake`: the texture tool.

## Running

Set `ORENDERHOME` to the installation root and add `$ORENDERHOME/bin` to `PATH`. Search paths for external resources are set with `Option "searchpath"` (see [Options](/manual/reference/options)).

```
orender scene.rib
```
