# `oshader --diagnostics=json` (O-22, approved by the maintainer; recorded here by T089)

One JSON object per record on stderr, one object per line, UTF-8, in the order the records are made (source order). The progress lines
(`Compiling <name>`, `... compiled <name>`) are not records and are unchanged. A record's text line is NOT printed in this mode.

| Key | Type | Value |
|---|---|---|
| `severity` | string | `"info"`, `"warning"` or `"error"` (`OrRslcSeverity`) |
| `category` | string | `"io"`, `"preprocess"`, `"syntax"`, `"semantic"`, `"emit"`, `"usage"`, `"internal"`, `"resolution"`, `"message"` or `"language"` (`OrRslcCategory`; an unknown value prints `"unknown"`) |
| `source` | string | the file or logical name the record refers to (`OrRslcDiagnostic.sourceName`; `""` if none) |
| `line` | number | 1-based; 0 when unknown |
| `column` | number | 1-based; 0 when unknown (always 0 in API 1.0.0) |
| `message` | string | the message alone, without the `<file>(<line>) Error:` prefix (`OrRslcDiagnostic.message`) |

Escaping: `"` as `\"`, `\` as `\\`, the control characters U+0000 to U+001F as `\b`, `\f`, `\n`, `\r`, `\t` or `\u00XX`; every other byte is written as it is
(UTF-8). `--diagnostics=text` is the default form and is accepted; any other value prints `Unknown diagnostics format '<v>'` and exits 1.
`Oshader_DiagnosticsJson` asserts and the implementation uses only these keys.
