# Contract: the capability report (schema 1.0.0)

`orender --capabilities` prints text; `orender --capabilities --json` prints one JSON object on one line, on stdout. Both exit 0, need no scene, start no renderer, open no display and write no file. Nothing but the report reaches stdout. No signal handler is installed: a signal ends the process as it does any program (D3). Schema: [schema/capabilities.schema.json](schema/capabilities.schema.json).

The text is for people and has no fixed format. Programs read the JSON. Consumers ignore unknown fields.

| Field | Type | Content | Source |
|---|---|---|---|
| `type` | `"capabilities"` | | |
| `schema` | string | `"1.0.0"` | |
| `version` | string | openRender version | `openrender_version_string()` |
| `build` | object | `jit` (boolean); `llvm`, `oiio`, `openexr`: version string, or null when the build has none | build macros, library query |
| `shaderFormats` | array of string | the formats this build loads, in the order the renderer tries them when a scene states no preference | shader backends, `OPENRENDER_DEFAULT_FORMAT` |
| `hiders` | array | `name`, `aliases` (array of `name`, `deprecated`), `provides` (array of `name`, `version`) | hider registry |
| `integrators` | array | `name`, `aliases`, `requires`, `optional` (as `provides`) | integrator registry |
| `bxdfs` | array | `name`, `parameters` (array of `name`, `type`, `default`, `connectable`, and `min`, `max` where the table limits them) | Bxdf registry |
| `displays` | array | `name`, `path`, `version` (string), `versioned` (boolean), `status` | display path |
| `searchPaths` | object | `shader`, `texture`, `display`, `procedural`: arrays of directories | `COptions` |
| `rcFile` | string | the `.orenderrc` a render would read; absent when there is none **(M4)** | `$ORENDERHOME` |
| `interfaces` | object | `display`, `shadeop`, `dlo`, `implicit`, `rendererServices`, `closure`, `bxdf`, `hider`, `integrator`, `light`: version strings | the interface headers |

Rules:

- `default` is a number, an array of three numbers (a colour) or a string. `type` is `float`, `int`, `color` or `string`.
- OpenColorIO is added by spec 061 as `build.ocio`, a MINOR step.
- **`shaderFormats`**: the default format first (`rslo`), then the others by the priority they registered with: `["rslo","slo"]` with the JIT and `["rslo"]` without it. `Option` and `Attribute "shaderformat"` change the order for a scene; the report has no scene and does not show that.
- **Displays**: every `*.dsply` file in the directories of the display path, the current directory included, is loaded, read and unloaded. A file that is not a display (a shadeop or a procedural) is left out. The first file of a name wins, as in a render. `status` is `ok`, `unversioned` (an old driver with no version symbol, taken as 1.0.0, `versioned` false), `unsupported` (a version this build refuses) or `load-failed` (then there is no `version` and `versioned` is false). Loading a module runs its initialisers, as a `Display` statement does. The rows come in the order of the display path, and by name within a directory; `path` is the directory as the renderer stores it (below) followed by the file name, `<name>.dsply`.
- **`load-failed` (the maintainer, 2026-12-22)**: a file of the display path whose first bytes are the header of an executable image (ELF `7f 45 4c 46`; Mach-O `feedface`, `feedfacf`, `cefaedfe`, `cffaedfe`, or a universal file `cafebabe`, `bebafeca`) and that the loader refuses (a truncated or corrupt module, a module for another architecture) gets a row with status `load-failed`. A file with no such header (a text file that is called `x.dsply`) is not a module and gets no row. A module that loads and exports neither `orDisplayAbiVersion` nor `displayStart` is not a display and gets none either.
- **Text printed by a module**: while modules are loaded, read and unloaded, whatever they print on stdout goes to stderr, in the text form and in the JSON form **(D12)**. The JSON on stdout is always one valid object.
- **A directory of the display path that cannot be read** is skipped with one message on stderr; the report is complete for the others and the status is 0 **(D13)**. A directory that does not exist is skipped in silence, as a render does **(O4)**.
- **Bxdf parameters**: `min` is reported for every `float`, `int` and `color` parameter (the table's own minimum, 0 when it states none); `max` only where the table's maximum is not below its minimum (a table that states none has none); a `string` parameter has neither, and its `default` is `""` when the table gives none. `connectable` is true only for a `float` or `color` parameter of a table that declares connectable members (interface 1.1.0 or later, `structSize` covering `buildPoint`) and whose entry is non-zero (1 and 2 both count); an `int` or `string` parameter is never connectable. The Bxdfs come in the order they registered (the built-ins first).
- **Version strings**: an interface version is `MAJOR.MINOR.PATCH`; `build.llvm` is `MAJOR.MINOR` of the LLVM the build was made with (null without the JIT); `build.openexr` is the version the build was made with (null without OpenEXR); `build.oiio` is the version of OpenImageIO the build links (null when `OPENRENDER_ENABLE_OIIO` is off).
- `tsm` and the names the renderer maps to the `file` driver (`shadow`, `zfile`, `tiff`, `png`) are not modules and are not listed.
- **`searchPaths`** are the built-in defaults with the environment expanded, each directory in the form the renderer stores it, with its trailing `/` (`./`, `/dir/`): a program that joins a name onto it appends the name with no separator, as a render does. A `path` of a display is that form of its directory plus the file name. A scene or the `.orenderrc` file can change them (M4). The report never parses `.orenderrc`; `rcFile` is absent when `ORENDERHOME` is not set or the file does not exist.
- A hider or integrator that a program registers before the report is asked for is in it.
- A MINOR version can add fields and values of a list of names, as in [events.md](events.md), "Rules for consumers".
