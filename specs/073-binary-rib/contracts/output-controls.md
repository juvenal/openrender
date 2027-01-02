# Contract: output controls

**Spec**: FR-016 to FR-018, FR-022, FR-023, FR-026

## Controls

| Control | Option (before or inside a writer) | Environment variable | Values | Default |
|---|---|---|---|---|
| format | `Option "rib" "string format" ["ascii"]` or `["binary"]` | `RIFORMAT` | `ascii`, `binary` | `ascii` |
| compression | `Option "rib" "string compression" ["gzip"]` or `["none"]` (as today) | `RICOMPRESSION` | `gzip`, `none` | `none` |
| ascii style | `Option "rib" "string asciistyle" ["indented"]` or `["wide"]`, or both as `"indented,wide"` | `RIASCIISTYLE` | `indented`, `wide` | neither |

## Rules

1. **Precedence**, for each control: an `Option "rib"` value, else the environment variable, else the default. An option wins over the environment.
2. **When it is read.** A writer resolves the three controls when it is created (`RiBegin` with a file or `-`, an `ArchiveBegin` that opens a file, `RiBeginBackEnd("ribout", ...)`). A later `Option "rib"` in the same file changes nothing already open and is applied to the next writer (D6).
3. **Names.** A file name ending `.gz`, `.z` or `.Z` is written compressed whatever the controls say, as today. A compressed binary stream is the binary bytes through gzip.
4. **Unknown values.** From the environment: one warning (`CODE_BADTOKEN`) naming the variable and the default taken. From an option: an error naming the option and value, as `"compression"` gives today. `wide` is accepted and changes nothing (D8). A binary writer ignores `asciistyle`.
5. **`indented`.** One tab per open block, on each line. Blocks are `FrameBegin`, `WorldBegin`, `AttributeBegin`, `TransformBegin`, `SolidBegin`, `ObjectBegin`, `MotionBegin`, `ResourceBegin`, `ArchiveBegin` and `IfBegin`; `Else` and `ElseIf` print one level out. With the style unset the output is byte-identical to the starting tree.
6. **The renderer.** `orender` treats `Option "rib"` in a scene as it does today (an unknown option). The controls act on writers only.
7. **A RunProgram child** writing to standard output through `RiBegin(RI_NULL)` resolves the controls the same way and inherits the environment (D7).
8. **Bindings (FR-026).** `Begin` resolves the stored `Option("rib", ...)`, then the environment, then the default, as the C writer does. Python writes through `sys.stdout.buffer`, `open(name, "wb")` or its `gzip` module; Lua through `io.stdout`, `io.open(name, "wb")` and the pipe as given; Lua has no gzip, so gzip asked for gives one warning and uncompressed output (spec.md, the FR-026 clarification); binary needs Lua 5.3's `string.pack` (otherwise one warning and ASCII; Q4). With no control set the bindings keep their two-space indent. The binary output of the two bindings is byte-identical for the same calls, the date line aside. The three controls are not written into the file by `Option("rib", ...)`.
