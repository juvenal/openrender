# The RenderMan Interface in C, Python and Lua

A program can describe a scene to openRender in three languages instead of writing a RIB file by hand:

| Language | What it is | What it does with the scene |
|---|---|---|
| C and C++ | `ri.h` and the renderer library `libRIBRender` | renders it in the program's own process, or writes it as RIB to a file or a pipe |
| Python | `prman.py`, a class `Ri` with one method per call | writes it as RIB to standard output, a file, or a program it starts (`orender`) |
| Lua | `prman.lua`, the same class for Lua | the same as Python |

All three follow the RenderMan Interface Specification 3.2 (RISpec): the calls have the same names and the same arguments as
RIB statements (`RiSphere(...)` in C, `ri.Sphere(...)` in Python, `ri:Sphere(...)` in Lua, `Sphere ...` in RIB), so a RIB file
and a program that makes the same scene read almost line for line alike. This document explains how to use them: starting and
ending a session, parameter lists, handles, errors, building a C program, loading the Python and Lua modules, and what each one
covers. The table at the end lists every call in the three languages, with the RISpec 3.2 section that defines it.

The meaning of each call (what `Projection` does, what a `Sphere`'s arguments are) is the specification's, and is not repeated
here: read the section the table names.

## A first scene

The same scene in the three languages: an orange plastic sphere lit by an ambient and a distant light, rendered to
`first_scene.tif`, 320 by 240 pixels. The files are in `examples/bindings/`, and the tests (label `bindings`) compile and run them,
so they work with the current tree; the Python and Lua ones run where the interpreter is installed.

C, [`examples/bindings/c-c++/first_scene.c`](../examples/bindings/c-c++/first_scene.c):

<!-- BEGIN generated: examples/bindings/c-c++/first_scene.c -->
```c
/*
 * first_scene.c: one lit sphere through the C RenderMan Interface.
 *
 *   first_scene               render in this process (writes first_scene.tif)
 *   first_scene scene.rib     write the scene as RIB instead of rendering it
 *   first_scene "|orender"    write RIB into a pipe to another program
 *
 * The same scene is written by first_scene.py and first_scene.lua.
 */
#include <ri.h>

int main(int argc, char *argv[]) {
    /* RI_NULL renders in this process; any other name is a RIB file, or a pipe when it starts with '|' */
    RiBegin(argc > 1 ? argv[1] : RI_NULL);

    RiDisplay("first_scene.tif", RI_FILE, RI_RGBA, RI_NULL);
    RiFormat(320, 240, 1.0f);
    RtFloat fov = 30.0f;
    RiProjection(RI_PERSPECTIVE, RI_FOV, &fov, RI_NULL);
    RiTranslate(0.0f, 0.0f, 5.0f);

    RiWorldBegin();
    RtFloat ambient = 0.1f;
    RiLightSource(RI_AMBIENTLIGHT, RI_INTENSITY, &ambient, RI_NULL);
    RtFloat intensity = 1.0f;
    RiLightSource(RI_DISTANTLIGHT, RI_INTENSITY, &intensity, RI_NULL);

    RiAttributeBegin();
    RtColor orange = {1.0f, 0.3f, 0.1f};
    RiColor(orange);
    RtFloat ks = 0.6f;
    RiSurface(RI_PLASTIC, RI_KS, &ks, RI_NULL);
    RiSphere(1.0f, -1.0f, 1.0f, 360.0f, RI_NULL);
    RiAttributeEnd();
    RiWorldEnd();

    RiEnd();
    return 0;
}
```
<!-- END generated -->

Python, [`examples/bindings/python/first_scene.py`](../examples/bindings/python/first_scene.py):

<!-- BEGIN generated: examples/bindings/python/first_scene.py -->
```python
#!/usr/bin/env python3
# first_scene.py: one lit sphere through the Python binding (prman.py).
#
#   first_scene.py              write the scene as RIB to standard output
#   first_scene.py scene.rib    write it to a file (the name must end in .rib)
#   first_scene.py orender      run orender and send the scene to it (writes first_scene.tif)
#
# The same scene is written by first_scene.c and first_scene.lua.
import os
import sys

# Find prman.py: PRMAN_PYTHON_DIR if set, else the source tree this file sits in
here = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.environ.get("PRMAN_PYTHON_DIR", os.path.join(here, "..", "..", "..", "src", "python")))

from prman import Ri

ri = Ri()
ri.Begin(sys.argv[1] if len(sys.argv) > 1 else None)

ri.Display("first_scene.tif", ri.FILE, ri.RGBA)
ri.Format(320, 240, 1.0)
ri.Projection(ri.PERSPECTIVE, {"fov": 30.0})
ri.Translate(0.0, 0.0, 5.0)

ri.WorldBegin()
ri.LightSource(ri.AMBIENTLIGHT, {"intensity": 0.1})
ri.LightSource(ri.DISTANTLIGHT, {"intensity": 1.0})

ri.AttributeBegin()
ri.Color([1.0, 0.3, 0.1])
ri.Surface(ri.PLASTIC, {"Ks": 0.6})
ri.Sphere(1.0, -1.0, 1.0, 360.0)
ri.AttributeEnd()
ri.WorldEnd()

ri.End()
```
<!-- END generated -->

Lua, [`examples/bindings/lua/first_scene.lua`](../examples/bindings/lua/first_scene.lua):

<!-- BEGIN generated: examples/bindings/lua/first_scene.lua -->
```lua
#!/usr/bin/env lua
-- first_scene.lua: one lit sphere through the Lua binding (prman.lua).
--
--   first_scene.lua              write the scene as RIB to standard output
--   first_scene.lua scene.rib    write it to a file (the name must end in .rib)
--   first_scene.lua orender      run orender and send the scene to it (writes first_scene.tif)
--
-- The same scene is written by first_scene.c and first_scene.py.

-- Find prman.lua: PRMAN_LUA_DIR if set, else the source tree this file sits in
local here = debug.getinfo(1, "S").source:sub(2):match("(.*[/\\])") or "./"
package.path = (os.getenv("PRMAN_LUA_DIR") or (here .. "../../../src/lua")) .. "/?.lua;" .. package.path

local Ri = require("prman").Ri

local ri = Ri:new()
ri:Begin(arg[1])

ri:Display("first_scene.tif", ri.FILE, ri.RGBA)
ri:Format(320, 240, 1.0)
ri:Projection(ri.PERSPECTIVE, { fov = 30.0 })
ri:Translate(0.0, 0.0, 5.0)

ri:WorldBegin()
ri:LightSource(ri.AMBIENTLIGHT, { intensity = 0.1 })
ri:LightSource(ri.DISTANTLIGHT, { intensity = 1.0 })

ri:AttributeBegin()
ri:Color({ 1.0, 0.3, 0.1 })
ri:Surface(ri.PLASTIC, { Ks = 0.6 })
ri:Sphere(1.0, -1.0, 1.0, 360.0)
ri:AttributeEnd()
ri:WorldEnd()

ri:End()
```
<!-- END generated -->

The Python and Lua scripts write exactly this RIB, after three `##` header lines that name the program and the date. The C
program, given a file name, writes the same statements in its own number format:

<!-- BEGIN generated: tests/bindings/first_scene.rib -->
```
Display "first_scene.tif" "file" "rgba"
Format 320 240 1.0
Projection "perspective" "fov" [30.0]
Translate 0.0 0.0 5.0
WorldBegin
  LightSource "ambientlight" 1 "intensity" [0.1]
  LightSource "distantlight" 2 "intensity" [1.0]
  AttributeBegin
    Color [1.0 0.3 0.1]
    Surface "plastic" "Ks" [0.6]
    Sphere 1.0 -1.0 1.0 360.0
  AttributeEnd
WorldEnd
```
<!-- END generated -->

To try them, set `ORENDERHOME` to the installed openRender (see "Before you render" below). The C line below is for a
self-contained install, where the headers and libraries are under `$ORENDERHOME`; for a system install use `<prefix>/include/openRender`
and `<prefix>/lib`.

```sh
# C: compile against the installed headers and library, then render in the program's own process
cc first_scene.c -I"$ORENDERHOME/include" -L"$ORENDERHOME/lib" -lRIBRender -lRIBCommon -Wl,-rpath,"$ORENDERHOME/lib" -o first_scene
./first_scene                  # renders first_scene.tif
./first_scene scene.rib        # writes the scene as RIB instead

# Python and Lua: write RIB, or pipe it into orender
python3 first_scene.py > scene.rib
python3 first_scene.py orender # renders first_scene.tif
lua first_scene.lua orender
```

## Before you render

A render needs the shaders, display drivers and other resources of an installed openRender. The renderer finds them through
`$ORENDERHOME/.orenderrc`, a RIB file it reads when a session starts, which sets the search paths. So set `ORENDERHOME` to the
install directory (the install prefix of a self-contained install, `<prefix>/share/openRender` of a system install) before you run a
program that renders, and put `$ORENDERHOME/bin` on `PATH` so that `orender` is found. Without `ORENDERHOME` the file is not read
and a scene finds only what its own `Option "searchpath"` statements name.

`.orenderrc` is read by every C session, and by `orender`. A C session that writes RIB reads it too, and writes its statements at
the top of the RIB it makes (after the `##` header lines); with `ORENDERHOME` unset, it writes only the scene. The Python and Lua
bindings never read it: `orender` reads it when it renders their RIB.

## Sessions: Begin and End

Every scene is one session, from `Begin` to `End`; the calls between them are the scene. In C there is one session at a time per
process (a second `RiBegin` before `RiEnd` is an error). The name given to `Begin` decides where the scene goes, and it means
different things in C and in the two bindings.

### C: `RiBegin(name)`

| `name` | What the session does |
|---|---|
| `RI_NULL` | renders the scene in this process |
| `"#"` | renders the scene in this process, like `RI_NULL`; options may follow (below) |
| a name that starts with `\|`, such as `"\|orender"` | writes RIB into a pipe to that command (run with `popen`) |
| any other name, such as `"scene.rib"` | writes RIB to that file; the file is gzip-compressed when the name contains `.z`, `.Z` or `.zip`, or when `Option "rib" "string compression" ["gzip"]` was given |

After `"#"` the name may carry options, separated by spaces:

| Option | Effect |
|---|---|
| `frames:<first>:<last>`, `frames:<first>:<step>:<last>` or `frames:<frame>` | render only the frames in that range; the other `FrameBegin`/`FrameEnd` blocks are skipped |
| `fbonly:` | send every image to the framebuffer only, as `orender -d` does |
| `rib:<file> net:<servers>` | a network render of `<file>` (both are needed); `orender` builds this string for its network options (`-c`, `-s`, `-P:<n>`) |

For example `RiBegin("# frames:10:20")` renders frames 10 to 20 of the scene.

One more case: when the environment variable `OPENRENDER_RUNPROGRAM` is set (the renderer sets it for a `RunProgram` procedural),
`RiBegin(RI_NULL)` writes RIB to standard output and starts inside the world block, which is what a `RunProgram` generator must
produce.

`RiEnd()` ends the session: a rendering session releases the renderer, a RIB session closes its file or pipe. The image itself
is rendered at `RiWorldEnd()`.

### Python and Lua: `ri.Begin(name)`

The bindings never render by themselves: they write RIB text, and rendering happens when that text reaches `orender`.

| `name` | Where the RIB goes |
|---|---|
| `None` (Lua: `nil`), `""` or `"render"` | standard output |
| a name that ends in `.rib`, such as `"scene.rib"` | that file |
| anything else, such as `"orender"` or `"orender -t 4"` | a command the binding starts; the RIB goes to its standard input |

`Begin` takes a second argument, `options`, a string added to the command line. Only names ending in `.rib` are files: a name such
as `"scene.rib.gz"` is taken as a command, so write compressed RIB through a pipe to `gzip` (`ri.Begin("gzip -c > scene.rib.gz")` in
Lua, which passes the line to the shell; Python splits the line itself and runs no shell, so redirect the script's standard output
instead). [#319](https://github.com/juvenal/openrender/issues/319) asks for a way to name a file that does not end in `.rib`.

`orender` with no file name reads RIB from its standard input, so `ri.Begin("orender")` renders the scene as it is written.
`ri.End()` closes the file or the pipe, and for a command waits until it has finished (Python; Lua closes the pipe, which also waits).

Every `Begin` writes three header lines first: `##RenderMan RIB-Structure 1.1`, `##Creator openRender <version>` and
`##CreationDate <date>`.

#### Binary RIB, compression and the ASCII style

`Begin` can write binary RIB (RISpec 3.2 Appendix C), gzip-compressed RIB, and RIB indented with tabs. Three controls choose, as they do for
the C writer (`Option "rib"` and the environment variables):

| Control | `Option("rib", ...)` key | Environment variable | Values (the first is the default) |
|---|---|---|---|
| format | `format` | `RIFORMAT` | `ascii`, `binary` |
| compression | `compression` | `RICOMPRESSION` | `none`, `gzip` |
| ASCII style | `asciistyle` | `RIASCIISTYLE` | `indented`, `wide`, or both, separated by a comma |

`Begin` takes a control from an `Option("rib", ...)` called before it, else from its environment variable, else the default. A value
that is none of those listed gives one warning on standard error and the default (for an option, the control stays as it was). A control
set after `Begin` applies to the next `Begin`; the file already open does not change. The three controls are kept by the binding and are
not written into the file; any other key of `Option("rib", ...)` is written as before. An empty environment variable counts as unset.

```python
ri.Option("rib", {"format": "binary"})    # Lua: ri:Option("rib", {format = "binary"})
ri.Begin("scene.rib")
```

With no control set, the output is what the bindings have always written. A binary file is the same scene: read back, it gives the same
calls as the text (`ribconvert --ascii` turns it into text). The header lines are text, as the C writer writes them, and so are the
records of `ArchiveRecord`.

- **Types.** The encoding follows the type a value has in the language, so that the two bindings write the same bytes. In Python a
  value is an integer (`int`, `bool`) or a float, in Lua `math.type` says which. An integer, or a float that is a whole number that fits in
  32 bits, is an integer token; any other number is a single-precision float (the writer never writes a double). An array of floats only
  is one float array; an array that has an integer or a string in it is written with brackets. So `Transform([1, 0, 0, 0, ...])` with
  integers is the bracket form and the same call with floats is a float array: both read back as the same matrix. The C writer
  writes a float array for a `Transform` whatever the numbers are; the bindings follow the language. Write `1.0` to get a float array.
- **Python** writes binary output to `sys.stdout.buffer`, to a file opened `"wb"` or to a pipe that is not a text pipe, and compresses with
  its `gzip` module (a file, standard output or a pipe; the compressed stream is closed by `End`).
- **Lua has no gzip.** Asking for `gzip` gives one warning and an uncompressed file. Binary output needs `string.pack`, which is Lua 5.3
  or newer: with an older Lua, `format` `binary` gives one warning and a text file. Write compressed RIB from Lua through a pipe, as
  above.
- **The ASCII style.** With no style set, the bindings indent two spaces for each open block, as before. Once a style is set,
  `indented` means one tab for each open block and a style without it means no indent (flush left); `wide` changes nothing else. A binary
  file has no indent and ignores the style.
- **Names.** A name that ends in `.rib` is a file and any other name is a command. A name such as `"scene.rib.gz"` is still a command: with
  `compression` `gzip` it is not turned into a file name ([#319](https://github.com/juvenal/openrender/issues/319), open, asks for a way to
  name a file that does not end in `.rib`; that is not decided here).

## The structure of a scene

Inside a session the calls nest in blocks, each opened and closed by a pair of calls, and the rules are RISpec's (section 4):

| Block | Opened and closed by | What it holds |
|---|---|---|
| frame | `FrameBegin(n)`, `FrameEnd()` | one image of an animation; optional for a single image |
| world | `WorldBegin()`, `WorldEnd()` | the scene itself: lights and geometry. Calls before it set up the camera and the image |
| attribute | `AttributeBegin()`, `AttributeEnd()` | saves and restores the attributes (colour, shaders, transformation) for what is inside |
| transform | `TransformBegin()`, `TransformEnd()` | saves and restores only the transformation |
| motion | `MotionBegin(times)`, `MotionEnd()` | one call repeated at each time, for motion blur |
| solid | `SolidBegin(op)`, `SolidEnd()` | constructive solid geometry |
| object | `ObjectBegin()`, `ObjectEnd()` | geometry defined once and placed many times with `ObjectInstance` |

Calls before `WorldBegin` are options of the whole image (`Display`, `Format`, `Projection`, `PixelSamples`...); the
transformation current at `WorldBegin` becomes the camera's. The bindings indent the RIB they write by block, so the output
shows the nesting.

## Parameter lists

Many calls end with a parameter list: pairs of a name and a value, such as a shader's parameters (`"Kd" 0.5`) or a primitive's
per-vertex data (`"P"` the positions, `"Cs"` the colours). A name the renderer already knows is written alone: the standard names
(`"P"`, `"Cs"`, `"fov"`...) and the parameters of the shader being bound (`"Kd"` of `plastic`). Any other name needs its type, either
inline, `"float Kd"`, `"color specularcolor"`, `"varying color Cs"`, or declared once for the rest of the session with `Declare`.

One exception: `Projection` refuses the typed `"float fov"` and accepts only `"fov"` (it compares the name as written; `Option`,
`Attribute` and `Display` accept typed names; [#317](https://github.com/juvenal/openrender/issues/317)).

### In C

C passes a parameter list as arguments: a token, then a pointer to its values, repeated, ended by `RI_NULL`. The values are always
passed by pointer, even a single number:

```c
RtFloat kd = 0.8f;
RtColor spec = {1.0f, 1.0f, 1.0f};
RiSurface("plastic", "float Kd", &kd, "color specularcolor", spec, RI_NULL);
```

Every call that takes a parameter list has a second form whose name ends in `V`, which takes the list as a count and two arrays.
Use it when the list is built at run time:

```c
RtToken tokens[2] = {"float Kd", "color specularcolor"};
RtPointer values[2] = {&kd, spec};
RiSurfaceV("plastic", 2, tokens, values);
```

`ri.h` defines tokens for the standard names (`RI_P`, `RI_CS`, `RI_KD`, `RI_FOV`...): `RI_KD` is the string `"Kd"`. A token and the
same string are interchangeable.

Geometry is passed the same way. A square with one colour per corner:

```c
RtPoint corners[4] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
RtColor colours[4] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}};
RiPolygon(4, RI_P, corners, RI_CS, colours, RI_NULL);
```

### In Python

A parameter list is a dictionary, whose keys are the names (with their type, inline) and whose values are a number, a string or a
list. Its order is the order of the RIB written:

```python
ri.Surface("plastic", {"float Kd": 0.8, "color specularcolor": [1, 1, 1]})
ri.Polygon({"P": [-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0],
            "Cs": [1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1]})
```

Points, colours and matrices are flat lists of numbers. A single value may be given without a list; it is written as a list of one
(`"float Kd" [0.8]`). Arguments that are not in the parameter list are plain arguments, in the order of the C call, and a C array
argument is a list: `ri.Color([1.0, 0.3, 0.1])`, `ri.MotionBegin([0, 1])`, `ri.Basis("bezier", 3, "bezier", 3)`.

### In Lua

The same, with a table for the parameter list and for arrays. A name with a space must be written as `["float Kd"]`:

```lua
ri:Surface("plastic", { ["float Kd"] = 0.8 })
ri:Polygon({ P = { -1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0 } })
```

A Lua table has no order, so a parameter list of several entries is written in an unspecified order. The scene is the same in any
order; only the text differs. When the exact text matters (a test that compares files), give each call a list of one entry.

## Handles: lights and objects

Some calls return a handle that later calls use:

| Call | C | Python and Lua |
|---|---|---|
| `LightSource`, `AreaLightSource` | `RtLightHandle` | the light's number (1, 2, ...), written into the RIB |
| `ObjectBegin` | `RtObjectHandle` | the object's number, likewise |
| `Declare` | the declared token | the name |

A light handle turns a light off or on for the geometry that follows, with `Illuminate`; an object handle places a copy of the
object:

```python
key = ri.LightSource("spotlight", {"float intensity": 2})
ri.Illuminate(key, 0)          # the next objects are not lit by the spotlight

box = ri.ObjectBegin()
ri.Sphere(0.5, -0.5, 0.5, 360)
ri.ObjectEnd()
ri.ObjectInstance(box)
```

## Errors

In C, `RiErrorHandler` chooses what happens when a call fails (an unknown shader, a call in the wrong block, a bad parameter). Call
it after `RiBegin`: it sets the handler of the current session.

| Handler | Effect |
|---|---|
| `RiErrorPrint` | prints the message and goes on (the default) |
| `RiErrorIgnore` | goes on without a message |
| `RiErrorAbort` | ends the program (`exit`) on an error or a severe error, without a message; a warning or an information message is not printed |
| a function of your own | `void handler(RtInt code, RtInt severity, const char *message)`; `code` and `severity` are the `RIE_` values of `ri.h` |

The three built-in handlers set the global `RiLastError` to the code of the last error or severe error; it starts as `RIE_NOERROR`.

The bindings check nothing: they write what they are given, and `orender` reports the errors when it reads the RIB.
`ri.ErrorHandler("print")`, `"ignore"` or `"abort"` writes an `ErrorHandler` statement for it. In a RIB file, `ErrorHandler "ignore"`
currently installs the print handler, so the messages are still printed
([#318](https://github.com/juvenal/openrender/issues/318)); `orender -q` silences them.

## Building a C program

The headers and libraries are part of every install. `ri.h` is in the install's include directory: `<prefix>/include` for a
self-contained install, `<prefix>/include/openRender` for a system install.

| Library | CMake target | Use it for |
|---|---|---|
| `libRIBRender` | `openRender::RIBRender` | a program that renders, or that both renders and writes RIB |
| `libRIBOut` | `openRender::RIBOut` | a program that only writes RIB; it does not contain the renderer, and `RiBegin(RI_NULL)` reports that rendering is not available |
| static archives | `openRender::RIBRender_static`, `openRender::RIBOut_static` | the same, linked into the program |

Link `libRIBCommon` (`openRender::RIBCommon`) as well: the `RI_*` tokens (`RI_PLASTIC`, `RI_FOV` and the rest) live there. On
macOS `libRIBRender` and `libRIBOut` re-export it, so a link without it happens to work there; on Linux it fails with
`undefined reference to symbol 'RI_...'`. The static archives bring it in themselves.

With CMake, the installed package gives the targets, with their include directory and dependencies:

```cmake
cmake_minimum_required(VERSION 3.19)
project(myscene C)
find_package(openRender CONFIG REQUIRED)   # set CMAKE_PREFIX_PATH to the install prefix
add_executable(myscene myscene.c)
target_link_libraries(myscene PRIVATE openRender::RIBRender openRender::RIBCommon)
```

Without CMake, name the include directory and the library yourself, as in "A first scene". Add an rpath (or set
`LD_LIBRARY_PATH`, `DYLD_LIBRARY_PATH` on macOS) so the program finds the shared library when it runs. `ri.h` is plain C and also
compiles as C++.

## Loading the Python and Lua modules

The install copies `prman.py` to `<prefix>/python` and `prman.lua` to `<prefix>/lua` (system install: `<prefix>/share/openRender/python`
and `.../lua`; the CMake options `OPENRENDER_PYTHONDIR` and `OPENRENDER_LUADIR` choose other directories). Neither needs anything
but the language itself: Python 3, and Lua 5.4 or 5.5 (the versions the tests run).

Python:

```python
import sys
sys.path.append("/usr/local/openrender/python")   # or set PYTHONPATH
from prman import Ri
ri = Ri()
```

Lua:

```lua
package.path = "/usr/local/openrender/lua/?.lua;" .. package.path   -- or set LUA_PATH
local Ri = require("prman").Ri
local ri = Ri:new()
```

The samples in `examples/bindings/` find the modules in the source tree instead, or in the directory named by `PRMAN_PYTHON_DIR`
or `PRMAN_LUA_DIR`.

Both classes also carry the standard tokens as constants (`ri.PERSPECTIVE` is `"perspective"`, `ri.FILE` is `"file"`, `ri.RGBA`
is `"rgba"`), the same names as the C `RI_` tokens without the prefix.

## What each language covers

C has every call. The bindings have every call that has a RIB statement, with these differences:

- **Function values are strings.** In C, a pixel filter, an error handler and a procedural's generator are functions
  (`RiGaussianFilter`, `RiErrorPrint`, `RiProcDelayedReadArchive`). RIB names them with a string, and so do the bindings:
  `ri.PixelFilter("gaussian", 2, 2)`, `ri.ErrorHandler("print")`, `ri.Procedural("DelayedReadArchive", ["sub.rib"], bound)`.
  The step filters (`RiBoxStepFilter`...) have no RIB name.
- **Calls that only make sense in a process are C only**: `RiContext`, `RiGetContext`, `RiTransformPoints` (it returns the
  transformed points to the caller), `RiCustomDisplay` (it takes your display functions) and `RiProcFree`.
- **Missing from the bindings**: `MakeBump`; `HierarchicalSubdivisionMesh` in Python (Lua has it); both are
  [#319](https://github.com/juvenal/openrender/issues/319). `Deformation` and `GeometricRepresentation` are missing too, but the renderer
  does not implement them either. To write a statement a binding has no method for, pass the RIB text yourself: `ri.ArchiveRecord(ri.VERBATIM, 'MakeBump "in.tif" "out.tx" "periodic" "periodic" "box" 1 1')`.
- **Additions beyond RISpec 3.2** are in all three: `Integrator`, `Bxdf`, `Pattern`, `Resource`, `ArchiveBegin`, `IfBegin` and the
  rest marked "not in 3.2" in the table, with `Option`, `Attribute` and `Display` parameters described in the renderer's manual.

## Larger examples

`examples/bindings/` also holds `colorcircles`, in each language: a 101-frame animation of a grid of coloured spheres, showing
frames, nested attribute blocks and per-frame transformations. Each directory has a README with the commands to build and run it.

## Every call

One row per call. A call with a parameter list has a `V` form too (`RiSphereV`), named with it. "no" means the binding has no
method for it (see "What each language covers"). The last column is the section of RISpec 3.2 that defines the call; "not in 3.2"
marks a call that RISpec 3.2 does not define: an extension from later RenderMan versions or openRender's own, or a call of RISpec 3.1
that 3.2 dropped (`MakeBump`, `Deformation`).

<!-- BEGIN generated: call table -->
142 C calls (51 with a `V` form), 113 Python methods, 114 Lua methods.

| C call | C arguments | Python (`prman.Ri`) | Lua (`prman.Ri`) | RISpec 3.2 |
|---|---|---|---|---|
| `RiDeclare` | `const char *name, const char *declaration` | `Declare(name, declaration)` | `Declare(name, declaration)` | 3 |
| `RiGetContext` | `void` | no | no | 4 |
| `RiContext` | `RtContextHandle` | no | no | 4 |
| `RiBegin` | `RtToken name` | `Begin(name=None, options="")` | `Begin(name, options)` | 4 |
| `RiEnd` | `void` | `End()` | `End()` | 2.1 |
| `RiFrameBegin` | `RtInt number` | `FrameBegin(number)` | `FrameBegin(number)` | 4 |
| `RiFrameEnd` | `void` | `FrameEnd()` | `FrameEnd()` | 4 |
| `RiWorldBegin` | `void` | `WorldBegin()` | `WorldBegin()` | 4 |
| `RiWorldEnd` | `void` | `WorldEnd()` | `WorldEnd()` | 4 |
| `RiFormat` | `RtInt xres, RtInt yres, RtFloat aspect` | `Format(xres, yres, aspect)` | `Format(xres, yres, aspect)` | 4 |
| `RiFrameAspectRatio` | `RtFloat aspect` | `FrameAspectRatio(aspect)` | `FrameAspectRatio(aspect)` | 4.1.1 |
| `RiScreenWindow` | `RtFloat left, RtFloat right, RtFloat bot, RtFloat top` | `ScreenWindow(left, right, bottom, top)` | `ScreenWindow(left, right, bottom, top)` | 4 |
| `RiCropWindow` | `RtFloat xmin, RtFloat xmax, RtFloat ymin, RtFloat ymax` | `CropWindow(xmin, xmax, ymin, ymax)` | `CropWindow(xmin, xmax, ymin, ymax)` | 4.1.1 |
| `RiProjection`, `RiProjectionV` | `const char *name, ...` | `Projection(name, parameterlist=None)` | `Projection(name, parameterlist)` | 4.1.1 |
| `RiClipping` | `RtFloat hither, RtFloat yon` | `Clipping(near, far)` | `Clipping(near, far)` | 4.1.1 |
| `RiClippingPlane` | `RtFloat x, RtFloat y, RtFloat z, RtFloat nx, RtFloat ny, RtFloat nz` | `ClippingPlane(x, y, z, nx, ny, nz)` | `ClippingPlane(x, y, z, nx, ny, nz)` | 4.1.1 |
| `RiDepthOfField` | `RtFloat fstop, RtFloat focallength, RtFloat focaldistance` | `DepthOfField(fstop, focallength, focaldistance)` | `DepthOfField(fstop, focallength, focaldistance)` | 4.1.1 |
| `RiShutter` | `RtFloat smin, RtFloat smax` | `Shutter(smin, smax)` | `Shutter(smin, smax)` | 4.1.1 |
| `RiPixelVariance` | `RtFloat variation` | `PixelVariance(variation)` | `PixelVariance(variation)` | 4.1.2 |
| `RiPixelSamples` | `RtFloat xsamples, RtFloat ysamples` | `PixelSamples(xsamples, ysamples)` | `PixelSamples(xsamples, ysamples)` | 4.1.2 |
| `RiPixelFilter` | `RtFilterFunc function, RtFloat xwidth, RtFloat ywidth` | `PixelFilter(filterfunc, xwidth, ywidth)` | `PixelFilter(filterfunc, xwidth, ywidth)` | 4.1.2 |
| `RiExposure` | `RtFloat gain, RtFloat gamma` | `Exposure(gain, gamma)` | `Exposure(gain, gamma)` | 4.1.2 |
| `RiImager`, `RiImagerV` | `const char *name, ...` | `Imager(name, parameterlist=None)` | `Imager(name, parameterlist)` | 4.1.2 |
| `RiQuantize` | `RtToken type, RtInt one, RtInt qmin, RtInt qmax, RtFloat ampl` | `Quantize(type, one, qmin, qmax, ampl)` | `Quantize(type_str, one, qmin, qmax, ampl)` | 4.1.2 |
| `RiDisplay`, `RiDisplayV` | `const char *name, RtToken type, RtToken mode, ...` | `Display(name, type, mode, parameterlist=None)` | `Display(name, type, mode, parameterlist)` | 4 |
| `RiCustomDisplay`, `RiCustomDisplayV` | `const char *name, RtToken mode, RtDisplayStartFunction, RtDisplayDataFunction, RtDisplayFinishFunction, ...` | no | no | not in 3.2 |
| `RiDisplayChannel`, `RiDisplayChannelV` | `RtToken channel, ...` | `DisplayChannel(channel, parameterlist=None)` | `DisplayChannel(channel, parameterlist)` | not in 3.2 |
| `RiGaussianFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"gaussian"` | the string `"gaussian"` | 4.1.2 |
| `RiBoxFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"box"` | the string `"box"` | 4.1.2 |
| `RiTriangleFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"triangle"` | the string `"triangle"` | 4.1.2 |
| `RiMitchellFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"mitchell"` | the string `"mitchell"` | not in 3.2 |
| `RiCatmullRomFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"catmull-rom"` | the string `"catmull-rom"` | 4.1.2 |
| `RiBlackmanHarrisFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"blackman-harris"` | the string `"blackman-harris"` | not in 3.2 |
| `RiSincFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"sinc"` | the string `"sinc"` | 4.1.2 |
| `RiBesselFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"bessel"` | the string `"bessel"` | not in 3.2 |
| `RiDiskFilter` | `RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth` | the string `"disk"` | the string `"disk"` | not in 3.2 |
| `RiGaussianStepFilter` | `RtFloat t, RtFloat edge, RtFloat width` | no | no | not in 3.2 |
| `RiBoxStepFilter` | `RtFloat t, RtFloat edge, RtFloat width` | no | no | not in 3.2 |
| `RiTriangleStepFilter` | `RtFloat t, RtFloat edge, RtFloat width` | no | no | not in 3.2 |
| `RiMitchellStepFilter` | `RtFloat t, RtFloat edge, RtFloat width` | no | no | not in 3.2 |
| `RiCatmullRomStepFilter` | `RtFloat t, RtFloat edge, RtFloat width` | no | no | not in 3.2 |
| `RiHider`, `RiHiderV` | `RtToken type, ...` | `Hider(type, parameterlist=None)` | `Hider(type_str, parameterlist)` | 4.1.3 |
| `RiIntegrator`, `RiIntegratorV` | `RtToken name, ...` | `Integrator(name, parameterlist=None)` | `Integrator(name_str, parameterlist)` | not in 3.2 |
| `RiColorSamples` | `RtInt N, RtFloat *nRGB, RtFloat *RGBn` | `ColorSamples(nRGB, RGBn)` | `ColorSamples(nRGB, RGBn)` | 4.1.3 |
| `RiRelativeDetail` | `RtFloat relativedetail` | `RelativeDetail(relativedetail)` | `RelativeDetail(relativedetail)` | 4.1.3 |
| `RiOption`, `RiOptionV` | `const char *name, ...` | `Option(name, parameterlist=None)` | `Option(name, parameterlist)` | 4.1.4 |
| `RiAttributeBegin` | `void` | `AttributeBegin()` | `AttributeBegin()` | 4 |
| `RiAttributeEnd` | `void` | `AttributeEnd()` | `AttributeEnd()` | 4 |
| `RiColor` | `RtColor Cs` | `Color(Cs)` | `Color(Cs)` | 4 |
| `RiOpacity` | `RtColor Cs` | `Opacity(Os)` | `Opacity(Os)` | 4.2.1 |
| `RiTextureCoordinates` | `RtFloat s1, RtFloat t1, RtFloat s2, RtFloat t2, RtFloat s3, RtFloat t3, RtFloat s4, RtFloat t4` | `TextureCoordinates(s1, t1, s2, t2, s3, t3, s4, t4)` | `TextureCoordinates(s1, t1, s2, t2, s3, t3, s4, t4)` | 4.2.2 |
| `RiLightSource`, `RiLightSourceV` | `const char *name, ...` | `LightSource(name, parameterlist=None)` | `LightSource(name, parameterlist)` | 4.2.3 |
| `RiAreaLightSource`, `RiAreaLightSourceV` | `const char *name, ...` | `AreaLightSource(name, parameterlist=None)` | `AreaLightSource(name, parameterlist)` | 4.2.3 |
| `RiIlluminate` | `RtLightHandle light, RtBoolean onoff` | `Illuminate(light, onoff)` | `Illuminate(light, onoff)` | 4.2.3 |
| `RiSurface`, `RiSurfaceV` | `const char *name, ...` | `Surface(name, parameterlist=None)` | `Surface(name, parameterlist)` | 4.2.4 |
| `RiBxdf`, `RiBxdfV` | `RtToken name, RtToken handle, ...` | `Bxdf(name, handle=None, parameterlist=None)` | `Bxdf(name_str, handle_str, parameterlist)` | not in 3.2 |
| `RiPattern`, `RiPatternV` | `RtToken name, RtToken handle, ...` | `Pattern(name, handle, parameterlist=None)` | `Pattern(name_str, handle_str, parameterlist)` | not in 3.2 |
| `RiAtmosphere`, `RiAtmosphereV` | `const char *name, ...` | `Atmosphere(name, parameterlist=None)` | `Atmosphere(name, parameterlist)` | 4.2.6 |
| `RiInterior`, `RiInteriorV` | `const char *name, ...` | `Interior(name, parameterlist=None)` | `Interior(name, parameterlist)` | 4.2.6 |
| `RiExterior`, `RiExteriorV` | `const char *name, ...` | `Exterior(name, parameterlist=None)` | `Exterior(name, parameterlist)` | 4.2.6 |
| `RiShadingRate` | `RtFloat size` | `ShadingRate(size)` | `ShadingRate(size)` | 4.2.7 |
| `RiShadingInterpolation` | `RtToken type` | `ShadingInterpolation(type)` | `ShadingInterpolation(type_str)` | 4.2.8 |
| `RiMatte` | `RtBoolean onoff` | `Matte(onoff)` | `Matte(onoff)` | 4.2.9 |
| `RiBound` | `RtBound bound` | `Bound(bound)` | `Bound(bound)` | 4.2.10 |
| `RiDetail` | `RtBound bound` | `Detail(bound)` | `Detail(bound)` | 4.2.11 |
| `RiDetailRange` | `RtFloat minvis, RtFloat lowtran, RtFloat uptran, RtFloat maxvis` | `DetailRange(minvis, lowtran, uptran, maxvis)` | `DetailRange(minvis, lowtran, uptran, maxvis)` | 4.2.11 |
| `RiGeometricApproximation` | `RtToken type, RtFloat value` | `GeometricApproximation(type, value)` | `GeometricApproximation(type_str, value)` | 4.2.12 |
| `RiGeometricRepresentation` | `RtToken type` | no | no | not in 3.2 |
| `RiOrientation` | `RtToken orientation` | `Orientation(orientation)` | `Orientation(orientation)` | 4.2.13 |
| `RiReverseOrientation` | `void` | `ReverseOrientation()` | `ReverseOrientation()` | 4.2.13 |
| `RiSides` | `RtInt nsides` | `Sides(nsides)` | `Sides(nsides)` | 4.2.13 |
| `RiIdentity` | `void` | `Identity()` | `Identity()` | 4.3 |
| `RiTransform` | `RtMatrix transform` | `Transform(transform)` | `Transform(transform)` | 4.1.1 |
| `RiConcatTransform` | `RtMatrix transform` | `ConcatTransform(transform)` | `ConcatTransform(transform)` | 4.3 |
| `RiPerspective` | `RtFloat fov` | `Perspective(fov)` | `Perspective(fov)` | 4.3 |
| `RiTranslate` | `RtFloat dx, RtFloat dy, RtFloat dz` | `Translate(dx, dy, dz)` | `Translate(dx, dy, dz)` | 4 |
| `RiRotate` | `RtFloat angle, RtFloat dx, RtFloat dy, RtFloat dz` | `Rotate(angle, dx, dy, dz)` | `Rotate(angle, dx, dy, dz)` | 4 |
| `RiScale` | `RtFloat dx, RtFloat dy, RtFloat dz` | `Scale(sx, sy, sz)` | `Scale(sx, sy, sz)` | 4.3 |
| `RiSkew` | `RtFloat angle, RtFloat dx1, RtFloat dy1, RtFloat dz1, RtFloat dx2, RtFloat dy2, RtFloat dz2` | `Skew(angle, dx1, dy1, dz1, dx2, dy2, dz2)` | `Skew(angle, dx1, dy1, dz1, dx2, dy2, dz2)` | 4.3 |
| `RiDeformation`, `RiDeformationV` | `const char *name, ...` | no | no | 16.5 |
| `RiDisplacement`, `RiDisplacementV` | `const char *name, ...` | `Displacement(name, parameterlist=None)` | `Displacement(name, parameterlist)` | 4.2.5 |
| `RiCoordinateSystem` | `RtToken space` | `CoordinateSystem(space)` | `CoordinateSystem(space)` | 4.3.1 |
| `RiCoordSysTransform` | `RtToken space` | `CoordSysTransform(space)` | `CoordSysTransform(space)` | 4.3.1 |
| `RiTransformPoints` | `RtToken fromspace, RtToken tospace, RtInt npoints, RtPoint *points` | no | no | 4.3.1 |
| `RiTransformBegin` | `void` | `TransformBegin()` | `TransformBegin()` | 4 |
| `RiTransformEnd` | `void` | `TransformEnd()` | `TransformEnd()` | 4 |
| `RiAttribute`, `RiAttributeV` | `const char *name, ...` | `Attribute(name, parameterlist=None)` | `Attribute(name, parameterlist)` | 4.4 |
| `RiPolygon`, `RiPolygonV` | `RtInt nvertices, ...` | `Polygon(parameterlist=None)` | `Polygon(parameterlist)` | 5.1 |
| `RiGeneralPolygon`, `RiGeneralPolygonV` | `RtInt nloops, RtInt *nverts, ...` | `GeneralPolygon(nvertices, parameterlist=None)` | `GeneralPolygon(nvertices, parameterlist)` | 5.1 |
| `RiPointsPolygons`, `RiPointsPolygonsV` | `RtInt npolys, RtInt *nverts, RtInt *verts, ...` | `PointsPolygons(nvertices, vertices, parameterlist=None)` | `PointsPolygons(nvertices, vertices, parameterlist)` | 5.1 |
| `RiPointsGeneralPolygons`, `RiPointsGeneralPolygonsV` | `RtInt npolys, RtInt *nloops, RtInt *nverts, RtInt *verts, ...` | `PointsGeneralPolygons(nloops, nvertices, vertices, parameterlist=None)` | `PointsGeneralPolygons(nloops, nvertices, vertices, parameterlist)` | 5.1 |
| `RiBasis` | `RtBasis ubasis, RtInt ustep, RtBasis vbasis, RtInt vstep` | `Basis(ubasis, ustep, vbasis, vstep)` | `Basis(ubasis, ustep, vbasis, vstep)` | 5.2 |
| `RiPatch`, `RiPatchV` | `RtToken type, ...` | `Patch(type, parameterlist=None)` | `Patch(type_str, parameterlist)` | 5.2 |
| `RiPatchMesh`, `RiPatchMeshV` | `RtToken type, RtInt nu, RtToken uwrap, RtInt nv, RtToken vwrap, ...` | `PatchMesh(type, nu, uwrap, nv, vwrap, parameterlist=None)` | `PatchMesh(type_str, nu, uwrap, nv, vwrap, parameterlist)` | 5.2 |
| `RiNuPatch`, `RiNuPatchV` | `RtInt nu, RtInt uorder, RtFloat *uknot, RtFloat umin, RtFloat umax, RtInt nv, RtInt vorder, RtFloat *vknot, RtFloat vmin, RtFloat vmax, ...` | `NuPatch(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist=None)` | `NuPatch(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)` | 5.2 |
| `RiTrimCurve` | `RtInt nloops, RtInt *ncurves, RtInt *order, RtFloat *knot, RtFloat *amin, RtFloat *amax, RtInt *n, RtFloat *u, RtFloat *v, RtFloat *w` | `TrimCurve(ncurves, order, knot, min, max, n, u, v, w)` | `TrimCurve(ncurves, order, knot, min, max, n, u, v, w)` | 5.2 |
| `RiSphere`, `RiSphereV` | `RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...` | `Sphere(radius, zmin, zmax, thetamax, parameterlist=None)` | `Sphere(radius, zmin, zmax, thetamax, parameterlist)` | 5.4 |
| `RiCone`, `RiConeV` | `RtFloat height, RtFloat radius, RtFloat thetamax, ...` | `Cone(height, radius, thetamax, parameterlist=None)` | `Cone(height, radius, thetamax, parameterlist)` | 5.4 |
| `RiCylinder`, `RiCylinderV` | `RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...` | `Cylinder(radius, zmin, zmax, thetamax, parameterlist=None)` | `Cylinder(radius, zmin, zmax, thetamax, parameterlist)` | 5.4 |
| `RiHyperboloid`, `RiHyperboloidV` | `RtPoint point1, RtPoint point2, RtFloat thetamax, ...` | `Hyperboloid(point1, point2, thetamax, parameterlist=None)` | `Hyperboloid(point1, point2, thetamax, parameterlist)` | 5.4 |
| `RiParaboloid`, `RiParaboloidV` | `RtFloat rmax, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...` | `Paraboloid(rmax, zmin, zmax, thetamax, parameterlist=None)` | `Paraboloid(rmax, zmin, zmax, thetamax, parameterlist)` | 5.4 |
| `RiDisk`, `RiDiskV` | `RtFloat height, RtFloat radius, RtFloat thetamax, ...` | `Disk(height, radius, thetamax, parameterlist=None)` | `Disk(height, radius, thetamax, parameterlist)` | 5.4 |
| `RiTorus`, `RiTorusV` | `RtFloat majorrad, RtFloat minorrad, RtFloat phimin, RtFloat phimax, RtFloat thetamax, ...` | `Torus(majorrad, minorrad, phimin, phimax, thetamax, parameterlist=None)` | `Torus(majorrad, minorrad, phimin, phimax, thetamax, parameterlist)` | 5.4 |
| `RiCurves`, `RiCurvesV` | `RtToken degree, RtInt ncurves, RtInt nverts[], RtToken wrap, ...` | `Curves(type, nvertices, wrap, parameterlist=None)` | `Curves(type_str, nvertices, wrap, parameterlist)` | 5.5 |
| `RiProcedural` | `void *data, RtBound bound, RtVoid (*subdivfunc)(void *, RtFloat), RtVoid (*freefunc)(void *)` | `Procedural(procname, args, bound)` | `Procedural(procname, args, bound)` | 5.7 |
| `RiGeometry`, `RiGeometryV` | `RtToken type, ...` | `Geometry(name, parameterlist=None)` | `Geometry(name, parameterlist)` | 5.8 |
| `RiPoints`, `RiPointsV` | `RtInt npts, ...` | `Points(parameterlist=None)` | `Points(parameterlist)` | 5.5 |
| `RiSubdivisionMesh`, `RiSubdivisionMeshV` | `RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], ...` | `SubdivisionMesh(scheme, nvertices, vertices, tags=None, nargs=None, intargs=None, floatargs=None, parameterlist=None)` | `SubdivisionMesh(scheme, nvertices, vertices, tags, nargs, intargs, floatargs, parameterlist)` | 5.3 |
| `RiHierarchicalSubdivisionMesh`, `RiHierarchicalSubdivisionMeshV` | `RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], RtInt noverrides, RtInt overrideFaceIndex[], RtInt overrideLevel[], RtToken overrideTags[], RtFloat overrideValues[], ...` | no | `HierarchicalSubdivisionMesh(scheme, nvertices, vertices, tags, nargs, intargs, floatargs, overrideFaceIndex, overrideLevel, overrideTags, overrideValues, parameterlist)` | not in 3.2 |
| `RiBlobby`, `RiBlobbyV` | `RtInt nleaf, RtInt ncode, RtInt code[], RtInt nflt, RtFloat flt[], RtInt nstr, RtString str[], ...` | `Blobby(nleaf, code, floats, strings, parameterlist=None)` | `Blobby(nleaf, code, floats, strings, parameterlist)` | 5.6 |
| `RiProcDelayedReadArchive` | `void *data, RtFloat detail` | the string `"DelayedReadArchive"` | the string `"DelayedReadArchive"` | 5.7 |
| `RiProcRunProgram` | `void *data, RtFloat detail` | the string `"RunProgram"` | the string `"RunProgram"` | 5.7 |
| `RiProcDynamicLoad` | `void *data, RtFloat detail` | the string `"DynamicLoad"` | the string `"DynamicLoad"` | 5.7 |
| `RiProcFree` | `void *` | no | no | 5.7 |
| `RiSolidBegin` | `RtToken type` | `SolidBegin(operation)` | `SolidBegin(operation)` | 4 |
| `RiSolidEnd` | `void` | `SolidEnd()` | `SolidEnd()` | 4 |
| `RiObjectBegin` | `void` | `ObjectBegin()` | `ObjectBegin()` | 4 |
| `RiObjectEnd` | `void` | `ObjectEnd()` | `ObjectEnd()` | 4 |
| `RiObjectInstance` | `RtObjectHandle handle` | `ObjectInstance(handle)` | `ObjectInstance(handle)` | 5.10 |
| `RiMotionBegin`, `RiMotionBeginV` | `RtInt N, ...` | `MotionBegin(times)` | `MotionBegin(times)` | 4 |
| `RiMotionEnd` | `void` | `MotionEnd()` | `MotionEnd()` | 4 |
| `RiMakeTexture`, `RiMakeTextureV` | `const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...` | `MakeTexture(picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist=None)` | `MakeTexture(picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist)` | 7.1.1 |
| `RiMakeBump`, `RiMakeBumpV` | `const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...` | no | no | 16.5 |
| `RiMakeLatLongEnvironment`, `RiMakeLatLongEnvironmentV` | `const char *pic, const char *tex, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...` | `MakeLatLongEnvironment(picturename, texturename, filterfunc, swidth, twidth, parameterlist=None)` | `MakeLatLongEnvironment(picturename, texturename, filterfunc, swidth, twidth, parameterlist)` | 7.1.2 |
| `RiMakeCubeFaceEnvironment`, `RiMakeCubeFaceEnvironmentV` | `const char *px, const char *nx, const char *py, const char *ny, const char *pz, const char *nz, const char *tex, RtFloat fov, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...` | `MakeCubeFaceEnvironment(px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist=None)` | `MakeCubeFaceEnvironment(px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist)` | 7.1.2 |
| `RiMakeShadow`, `RiMakeShadowV` | `const char *pic, const char *tex, ...` | `MakeShadow(picturename, texturename, parameterlist=None)` | `MakeShadow(picturename, texturename, parameterlist)` | 7.1.3 |
| `RiMakeBrickMap`, `RiMakeBrickMapV` | `int n, const char **src, const char *dest, ...` | `MakeBrickMap(src, dest, parameterlist=None)` | `MakeBrickMap(src, dest, parameterlist)` | not in 3.2 |
| `RiErrorHandler` | `RtErrorHandler handler` | `ErrorHandler(handler)` | `ErrorHandler(handler)` | 7.2 |
| `RiErrorIgnore` | `RtInt code, RtInt severity, const char *message` | the string `"ignore"` | the string `"ignore"` | 7.2 |
| `RiErrorPrint` | `RtInt code, RtInt severity, const char *message` | the string `"print"` | the string `"print"` | 7.2 |
| `RiErrorAbort` | `RtInt code, RtInt severity, const char *message` | the string `"abort"` | the string `"abort"` | 7.2 |
| `RiResource`, `RiResourceV` | `RtToken handle, RtToken type, ...` | `Resource(handle, type, parameterlist=None)` | `Resource(handle, type_str, parameterlist)` | not in 3.2 |
| `RiResourceBegin` | `void` | `ResourceBegin()` | `ResourceBegin()` | not in 3.2 |
| `RiResourceEnd` | `void` | `ResourceEnd()` | `ResourceEnd()` | not in 3.2 |
| `RiArchiveBegin`, `RiArchiveBeginV` | `RtToken name, ...` | `ArchiveBegin(name, parameterlist=None)` | `ArchiveBegin(name, parameterlist)` | not in 3.2 |
| `RiArchiveEnd` | `void` | `ArchiveEnd()` | `ArchiveEnd()` | not in 3.2 |
| `RiIfBegin`, `RiIfBeginV` | `const char *expr, ...` | `IfBegin(expr, parameterlist=None)` | `IfBegin(expr, parameterlist)` | not in 3.2 |
| `RiElseIf`, `RiElseIfV` | `const char *expr, ...` | `ElseIf(expr, parameterlist=None)` | `ElseIf(expr, parameterlist)` | not in 3.2 |
| `RiElse` | `void` | `Else()` | `Else()` | not in 3.2 |
| `RiIfEnd` | `void` | `IfEnd()` | `IfEnd()` | not in 3.2 |
| `RiArchiveRecord` | `RtToken type, const char *format, ...` | `ArchiveRecord(type, message)` | `ArchiveRecord(type_str, message)` | 7.3 |
| `RiReadArchive`, `RiReadArchiveV` | `RtString filename, RtArchiveCallback callback, ...` | `ReadArchive(name, callback=None, parameterlist=None)` | `ReadArchive(name, callback, parameterlist)` | 7.3 |
<!-- END generated -->

This table and the samples above are generated from `src/ri/parse/ri.h`, `src/python/prman.py`, `src/lua/prman.lua`,
`docs/references/RISpec3_2.md` and the files in `examples/bindings/` by `docs/tools/ri-api-table.py`. After changing any of them,
run `python3 docs/tools/ri-api-table.py`; the test `Docs_RiApiTable` fails while the document is out of date.
