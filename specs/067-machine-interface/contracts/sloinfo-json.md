# Contract: `sloinfo --json` (schema 1.0.0)

`sloinfo --json <file>` prints one JSON object on stdout. Several files, or no file argument (the shaders of the current directory), print one array. Each object comes from `describeShaderFile` alone. Schema: [schema/sloinfo.schema.json](schema/sloinfo.schema.json).

The exit status is 0 when every file has status `found`, else 1. Without `--json` nothing changes. Nothing is printed on stderr for a file whose object says why it failed.

| Field | Type | Present |
|---|---|---|
| `type` | `"shader"` | always |
| `schema` | string `"1.0.0"` | always |
| `file` | string, as given | always |
| `status` | `found`, `notFound`, `noMetadata`, `unsupported` | always |
| `format` | `"rslo"` or `"slo"` | when the reader gives it |
| `typeName`, `name` | string | `found` |
| `formatVersion`, `languageVersion` | string | when the file records them |
| `usedParameters` | integer | when the format records it |
| `hasJitEntry` | boolean | `.slo` |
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

- Names are the members of `ShaderMetadata` and `ShaderParameterMetadata`. The enumerator's number is internal and is not published. The `type` of the object itself is its kind (`"shader"`), as in every object of this interface; the shader's type is `typeName`.
- A `float` is written so that it reads back to the same `float`. A value that is not finite is the string `"Infinity"`, `"-Infinity"` or `"NaN"`.
- `locals` is unused by the API and is not published.
- Labels, ranges and widgets are not shader metadata. Fields for structs and arrays (spec 044) are MINOR additions.
- A MINOR version can add fields and values of a list of names, as in [events.md](events.md), "Rules for consumers".
