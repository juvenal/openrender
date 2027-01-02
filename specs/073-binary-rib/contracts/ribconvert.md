# Contract: `ribconvert`

**Spec**: FR-024, FR-025, D12, D13 (revised in phase 5: a converter of tokens)

```
ribconvert [-a | --ascii | -b | --binary] [-z | --gzip] [-i | --inline-archives] [-I dir | --archive-path=dir]
          [-o output | --output output] [--] [input ...]
ribconvert -h | --help
```

| Item | Rule |
|---|---|
| Inputs | each is a RIB file (plain or gzip, text, binary or mixed), `-` for standard input; with none, standard input. Read in order into one output. A file that cannot be read is an error; the inputs after it are still converted |
| Output | `-o name` (a `.gz` name, `-z` or `RICOMPRESSION=gzip` compress), otherwise standard output. An output that cannot be written is an error before anything is read |
| Options | POSIX short options and GNU-style long options, parsed as `getopt_long` does (combined short options, `--output=name`, `--` ends the options; constitution IV). Both `--ascii` and `--binary` is a usage error. There is no style flag and `RIASCIISTYLE` is not read |
| Format | `--ascii` or `--binary`; with neither, `RIFORMAT`, else ascii. `--gzip` or `RICOMPRESSION`. A value that is not a choice is a warning on standard error and the default is used |
| Nothing is parsed | tokens in, tokens out: no renderer, no Scene Interface, no declarations, no shader lookup, no `.orenderrc`, no `ORENDERHOME`, no network. `IfBegin`, `ElseIf`, `Else`, `IfEnd`, `Procedural`, a request nothing knows, wrong arguments and a parameter that is not declared are written like every other statement |
| Comments | every comment (`#`, `##`, `#!`, the input's header) is written in its place, in text and in binary; `ribconvert` writes no header of its own |
| Numbers | text in, text out: the token as it was. From binary: the shortest decimal that reads back as the same float (a whole number up to 2^24 as digits only); an integer of a binary file becomes the float the reader reads. To binary: the float the lexer reads (`(float) atof`), written by the encoder's rule. A NaN or infinity in a binary input is one error |
| Lines | text in, text out keeps the input's white space; a statement that came from binary starts a line; an input that does not end in a line end gets one before the next input |
| `ReadArchive` | written as it is; the archive is not read and need not exist. With `-i`, the archive takes its place: a name with a directory as given, else the `-I` directories in the order given, the working directory, the directories of `RIBS` and the installed ribs directory, then the name with its separators turned to `_`; nesting to a depth of 32; a missing archive, a self-including chain or a chain deeper than 32 is one error (exit 255) and the statement stays as written. An archive is read through its own tables (text, binary or gzip) |
| Binary errors | `badtoken`, `badripcode`, `badstringtoken`, `protocolbotch` and the limits are reported by the reader's own message (with the file and the byte offset); the run stops there, the output so far is kept, exit 255. A NUL in a binary string is a warning: the string ends there and the run goes on |
| Exit status | the rows of `src/orender/exitStatus.h`: 0 success (and after `--help`), 1 usage error, 255 when any error was reported |
| Dependencies | `libRIBOut`, `libRIBCommon` and the system zlib only; no renderer-core, shading, geometry or hider file (FR-025) |
| Documents | `man/ribconvert.1`, installed by the man glob; `ribconvert --help` prints the table above |

Round trip (SC-004, US5): text to text is the input itself; `ribconvert --binary a.rib | ribconvert --ascii` yields a file whose call log equals `a.rib`'s bit for bit (every float), text to binary to text to binary is the first binary, and binary to binary is byte-identical.
