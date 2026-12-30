# Contract: `ribconvert`

**Spec**: FR-024, FR-025, D12, D13 (issue #496 for `Procedural`)

```
ribconvert [-ascii | -binary] [-gzip] [-style indented[,wide]] [-o output] [input ...]
ribconvert -h | --help
```

| Item | Rule |
|---|---|
| Inputs | each is a RIB file (plain or gzip, text, binary or mixed), `-` for standard input; with none, standard input. Read in order into one output |
| Output | `-o name` (a `.gz` name compresses), otherwise standard output |
| Format | `-ascii` or `-binary`; with neither, `RIFORMAT`, else ascii. `-gzip` or `RICOMPRESSION`. `-style` or `RIASCIISTYLE` |
| `ReadArchive` | expanded: the archive's statements appear in the output |
| `IfBegin`, `ElseIf`, `Else`, `IfEnd` | written through, never evaluated |
| `Procedural` | an error naming the request (the writer cannot write it: GitHub #496); the statement is dropped, the rest converts |
| Comments | plain `#` comments are dropped; structure comments (`##...`, `#!...`) and `ArchiveRecord` statements are kept (D12) |
| Start-up | through `RiBeginBackEnd("ribout", ...)`: no `.orenderrc`, no `ORENDERHOME`, no network |
| Exit status | the rows of `src/orender/exitStatus.h`: 0 success, 1 usage error, 255 when any error was reported |
| Dependencies | `libRIBOut` and `libRIBCommon` only; no renderer-core, shading, geometry or hider file (FR-025) |
| Documents | `man/ribconvert.1`, installed by the man glob; `ribconvert --help` prints the table above |

Round trip (SC-006): `ribconvert -binary a.rib | ribconvert -ascii` yields a scene whose call log equals `a.rib`'s up to the six-digit text form of floats, and binary to binary is byte-identical when the second run reads what the first wrote.
