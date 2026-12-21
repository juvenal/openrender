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
- **Displays**: every `*.dsply` file in the directories of the display path, the current directory included, is loaded, read and unloaded. A file that is not a display (a shadeop or a procedural) is left out. The first file of a name wins, as in a render. `status` is `ok`, `unversioned` (an old driver with no version symbol, taken as 1.0.0, `versioned` false), `unsupported` (a version this build refuses) or `load-failed` (then there is no `version`). Loading a module runs its initialisers, as a `Display` statement does.
- **Text printed by a module**: while modules are loaded, read and unloaded, whatever they print on stdout goes to stderr, in the text form and in the JSON form **(D12)**. The JSON on stdout is always one valid object.
- **A directory of the display path that cannot be read** is skipped with one message on stderr; the report is complete for the others and the status is 0 **(D13)**. What happens for a directory that does not exist is **open, O4** in the spec; the recommendation is to skip it in silence, as a render does.
- `tsm` and the names the renderer maps to the `file` driver (`shadow`, `zfile`, `tiff`, `png`) are not modules and are not listed.
- **`searchPaths`** are the built-in defaults with the environment expanded. A scene or the `.orenderrc` file can change them (M4). The report never parses `.orenderrc`; `rcFile` is absent when `ORENDERHOME` is not set or the file does not exist.
- A hider or integrator that a program registers before the report is asked for is in it.
- A MINOR version can add fields and values of a list of names, as in [events.md](events.md), "Rules for consumers".
