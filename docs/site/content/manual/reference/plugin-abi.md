---
title: "Plug-in ABI"
date: 2026-10-31
---

openRender loads display drivers, shader DSO operands and geometric procedurals from
modules on disk. Each kind carries an interface version, and the renderer checks it
before it calls anything in the module. This page is for the author of such a module:
what the versions mean, what is shared between the kinds, what warning an old module
gets, and how to move a display driver to the current interface. The full rules are in
`DEVNOTES_DETAILS/PLUGIN_ABI.md` and `DEVNOTES_DETAILS/DISPLAY_PLUGIN_GUIDE.md` in the
source tree.

## Versioning rules

An interface version is `MAJOR.MINOR.PATCH`. The current versions are:

| Kind of plug-in | Interface | Declared with |
|---|---|---|
| Display driver | display 2.0.0 | `OR_DISPLAY_DECLARE_VERSION()` in `dsply.h` |
| Shader DSO operand | shadeop 1.1.0 | `SHADEOP_DECLARE_VERSION()` in `shadeop.h` |
| DLO geometry | dlo 1.0.0 | `DLO_DECLARE_VERSION()` in `dlo.h` |
| Implicit surface | implicit 1.0.0 | `IMPLICIT_DECLARE_VERSION()` in `implicit.h` |
| `DynamicLoad` generator | dynamicload 1.0.0 | `OR_DYNAMICLOAD_DECLARE_VERSION()` in `dlo.h` (optional) |

Declare the version once, at file scope, and rebuild against the installed header when
you change it. The renderer then decides by MAJOR:

- a MAJOR it supports loads, silently;
- a MINOR newer than the renderer's loads with one warning;
- any other MAJOR is rejected, with one error naming the file and both versions;
- PATCH never matters.

A MAJOR changes only when the interface breaks for existing modules. A MINOR adds
something a module can ignore, and a PATCH fixes something without changing the
interface. These numbers are independent of the version of the renderer's own shared
libraries: neither the new `libRIBShadeop` library nor display 2.0.0 changed it.

## What the kinds share

Every header includes `orplugin.h`, which defines the version encoding, the export
macros, the status codes and the header every function table starts with; `orplugin.hpp`
adds an optional C++ convenience. The display interface is a function table
(`OrDisplayPlugin`). The shadeop, dlo and implicit interfaces keep their original shape,
a table of declarations or a few named functions, so that existing modules keep loading.

Ownership is the same everywhere: whoever allocates frees; what the host hands you is
`const` and valid for a stated window; no C++ exception may leave an entry point.

## Modules without a version

A module that declares no version is treated as 1.0.0 and prints one warning per module
per process. **Unversioned modules will be rejected from openRender 1.2.0.** Declare the
version and rebuild before then. (`DynamicLoad` generators never warn: the declaration is
optional for them.)

## Migrating a display driver to 2.0.0

A display driver written for the old interface (`displayStart`, `displayData`,
`displayRawData`, `displayFinish`) still loads, through an adapter, but it changes in
three ways: pointers its parameter callback returns are copies, so writes through them are
lost; the callback answers only inside `displayStart`; and `displayRawData` is ignored.
To move it to 2.0.0:

1. Include `dsply.h` and declare the version with `OR_DISPLAY_DECLARE_VERSION()`.
2. Export `orDisplayPlugin`, returning a static `OrDisplayPlugin` table of `start`,
   `data` and `finish`.
3. Read the parameters you need from the `OrDisplayInfo` that `start` receives, with
   `orDisplayFindParameter`, instead of calling a callback later.
4. Write each tile in `data`; tiles are disjoint and may arrive from several threads at
   once. Free your instance in `finish`, which runs once after the last tile.

`examples/display/simpledisplay.c` is a complete driver that follows these steps and
writes a PPM; `examples/display/README.md` has the compile line. The headers it needs
are installed in `<ORENDERHOME>/include` for the self-contained layout and in the
`openRender` subdirectory of the system include directory for the FHS layout, and
`find_package(openRender CONFIG)` supplies the right one to a CMake build.

## What a display driver receives

`start` gets an `OrDisplayInfo`: the output name with frame numbers filled in, the display type as written in the RIB, the mode, the image size, the channel descriptors and the parameters. The parameters of the `Display` line come first, then the ones the renderer adds for every display. `orDisplayFindParameter` returns the first match, so a parameter written on the `Display` line wins over the renderer's of the same name and type.

| Parameter | Type | Value |
|---|---|---|
| `quantize` | 4 floats | zero, one, minimum and maximum of the display's quantizer: the one `Quantize "custom"` set, else the depth quantizer for a `"z"` display and the colour quantizer for the others |
| `dither` | float | the dither amplitude of the same quantizer |
| `near`, `far` | float | the clipping planes |
| `Nl` | 16 floats | the world-to-camera matrix |
| `NP` | 16 floats | the world-to-NDC matrix |
| `screen` | 16 floats | the renderer's screen matrix |
| `gamma`, `gain` | float | the `Exposure` values |
| `Software` | string | the renderer's name |
| `type` | string | the display type, as in `OrDisplayInfo` |

Every name and value is the host's own copy, so a driver can change them without harm.

The contract the host keeps, in short (the full text is in the comment at the top of `dsply.h`):

- `start` runs once per display, on one thread. Any status but OK means the display did not start: no `data`, no `finish`.
- `data` can run on several threads at once, for disjoint tiles of the same display. The pixels are floats in the channel layout of the descriptors, with no quantizing or clamping applied: the driver quantizes them itself, from the `quantize` and `dither` parameters, as the built-in drivers do. The buffer is a copy that the driver may change, valid during the call only.
- A `data` call that does not return OK disables the display. No new `data` call starts after it.
- `finish` runs exactly once for every display that started, after the last `data` call has returned, on one thread. Free the instance there.
- Different displays can be in `data` at the same time, even displays of the same module. Protect module-wide state yourself.
- The module is unloaded only after every display using it has finished.

The host side is `src/ri/render/displayHost.cpp`.
