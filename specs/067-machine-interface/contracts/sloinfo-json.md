# Contract: `sloinfo --json` (schema 1.0.0)

`sloinfo --json <file>` prints one JSON object on stdout. Several files print one array, in the order given. Each object comes from `describeShaderFile` alone. Schema: [schema/sloinfo.schema.json](schema/sloinfo.schema.json).

The exit status is 0 when every file has status `found`, else 1. Without `--json` nothing changes. Nothing is printed on stderr for a file whose object says why it failed.

With no file argument, `sloinfo --json` prints an empty array on stdout and the usage text on stderr, and exits 1. That is the status `sloinfo` has today with no argument, in any directory: it prints its usage and lists nothing (`src/sloinfo/sloinfo.cpp:203-210`). No listing is added **(O3)**; `man/sloinfo.1`, which says the program lists the current directory, is corrected.

`--json` combines with `--rslo` and `--slo` (maintainer, 2026-12-22): the three options come in any order, before or after the file names, and `--rslo` or `--slo` forces the reader of that format for every file, as they do for the text output. `--json --rslo f.slo` is the `.rslo` reader's answer for `f.slo` (`notFound`) and `--json --slo f.rslo` the `.slo` reader's (`noMetadata`, or `unsupported` in a build with no JIT). Invoked as `rsloinfo`, the program forces `.rslo`, and `--rslo` wins over `--slo` when both are given, as in the text form (decided by the maintainer, 2026-12-22). The usage text is the starting tree's, byte for byte, with or without `--json`; the option is documented in `man/sloinfo.1` only.

**Known limitation (GitHub #442).** The `.rslo` reader answers `found`, with the file's name and no parameters, for a file that is not `.rslo` (a `.slo`, say) and prints `syntax error` on standard output, in the text form as well. `--json --rslo F.slo` therefore prints text before the object. This spec does not change the reader and does not test it.

No signal handler is installed (D3).

| Field | Type | Present |
|---|---|---|
| `type` | `"shader"` | always |
| `schema` | string `"1.0.0"` | always |
| `file` | string, as given | always |
| `status` | `found`, `notFound`, `noMetadata`, `unsupported` | always |
| `format` | `"rslo"` or `"slo"` | `found`; else when the reader gives it |
| `typeName`, `name` | string | `found` |
| `formatVersion`, `languageVersion` | string | when the file records them |
| `usedParameters` | integer | when the format records it |
| `hasJitEntry` | boolean | `found` and `.slo` |
| `parameters` | array | `found`; in the order of the file |

| Parameter field | Type | Present |
|---|---|---|
| `name`, `storage` | string | always |
| `type` | `float`, `color`, `point`, `vector`, `normal`, `matrix`, `string` | always: the API's enumerator as a word |
| `typeName` | string | always: the type as the file spells it |
| `arraySize` | integer | always; 1 for a scalar |
| `output` | boolean | always |
| `space` | string | when the default records one |
| `defaultFloats` | array of number | `.rslo`, numeric types; item after item, flat: 3 per colour, point, vector or normal, 16 per matrix |
| `defaultStrings` | array of string | `.rslo`, strings |
| `defaultText` | string | `.slo`: the stored text |

- The schema enforces the "present" column for a `found` object: its `oneOf` requires `format`, `typeName`, `name` and `parameters`, and `hasJitEntry` when the format is `slo` **(D14)**. An object with another status needs none of them.
- Names are the members of `ShaderMetadata` and `ShaderParameterMetadata`. The enumerator's number is internal and is not published. The `type` of the object itself is its kind (`"shader"`), as in every object of this interface; the shader's type is `typeName`.
- A `float` is written so that it reads back to the same `float`. A value that is not finite is the string `"Infinity"`, `"-Infinity"` or `"NaN"`.
- `locals` is unused by the API and is not published.
- Labels, ranges and widgets are not shader metadata. Fields for structs and arrays (spec 044) are MINOR additions.
- A MINOR version can add fields and values of a list of names, as in [events.md](events.md), "Rules for consumers".
