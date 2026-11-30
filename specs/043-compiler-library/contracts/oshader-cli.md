# Contract: `oshader` over the library

`src/oshader/oshader.cpp` becomes a front end over `RSLCompile.h`/`.hpp` (FR-024, US6). Everything below is observable
behaviour that must equal master's for the same inputs (SC-007), except the rows marked **new** or **changed**, which are
open items in plan.md.

## What stays in the CLI

| Concern | Today | After |
|---|---|---|
| Arguments | `-I`/`-D` (attached and spaced, #12), `-o`, `-nw`, `-ne`, `-ri`, `-q`, `-d <level>`, `-x <n>`, `-v`/`-version`/`--version`, `-h`/`-help`/`--help`, `--legacy-sdr`, `--jit`, unknown-option message (suppressed by `-nw`/`-ne`), `Output filename expected`, `-I expects a path`, `-D expects a symbol` | identical |
| `-std=auto\|rsl1\|rsl2` | none | **new** (D12, FR-014): maps to `OrRslcOptions.language`; an unknown value prints `Unknown language level '<v>'` and exits 1 |
| `--diagnostics=json` | none | **new** (approved O-5): one JSON object per record on stderr instead of the record's text; the key names are the approved O-22 ones (plan.md). `--diagnostics=text` is the default form and is accepted; any other value prints `Unknown diagnostics format '<v>'` and exits 1 (approved at the Phase 4 review) |
| Wildcards | `osEnumerate` | identical |
| `SHADERS_INCLUDE` | `:`-separated; its entries were the first `-i` the preprocessor was given | identical: the include directories are searched in today's order, `SHADERS_INCLUDE` first, then the `-I` ones in command-line order, then `PPINC`'s entries or `/usr/include` (SC-007; approved at the Phase 4 review) |
| `PPINC` / `/usr/include` | inside the preprocessor | **moved** (approved O-8): the CLI appends `PPINC`'s entries, or `/usr/include`, last |
| `OPENRENDER_DUMP_IR` | read by the library | **moved**: the CLI sets `OR_RSLC_FLAG_DUMP_IR` |
| DSO search path | `.` with each `-I` prepended | identical, passed as `shadeopDirs` (last `-I` first, then `.`) |
| Output name | `-o` as given (`.slo` replaces or appends the extension with `--jit`); else `<shader>.rslo`, `<shader>.sdr` (`--legacy-sdr`), `<shader>.slo` (`--jit`) | identical; the shader name comes from `orRslcResultShaderName` (see below) |
| Progress | `Compiling <basename>` before, `... compiled <basename>` after, on stderr | identical |
| Diagnostics | printed by the compiler as they happen | printed by the CLI's callback as they happen: `text` + `\n` to the record's `stream`, filtered by `-nw` (warnings), `-ne` (errors), which silence ONLY the compiler's own errors and warnings (categories syntax and semantic, and the failure to write the object): the preprocessor's lines, the emitter's and the IR dumps are always printed, and a compiler fatal error is printed even under `-ne`, as the old `fatal()` did (approved at the Phase 4 review); `-ri` sets `OR_RSLC_FLAG_RESOLUTION_INFO` |
| `--jit` without LLVM | `oshader: --jit requires LLVM support (not compiled in)`, exit 1 | identical, decided from `orRslcCapabilities` (US6 scenario 3) |
| Help and version text | `printVersion`/`printUsage` | identical plus the new option lines (approved O-4: `oshader_help.txt` updated once) |

Output path and naming: when the output name depends on the shader name (no `-o`), the CLI compiles to memory, reads
`orRslcResultShaderName`, then writes `<name>.<ext>` itself through the same atomic write the library uses for path outputs
(a small helper in the CLI); with `-o` it passes a path output. The bytes are the same either way (`Compiler_Bytes137`).

## Exit codes (approved O-3: as today)

| Code | When |
|---|---|
| 0 | every file compiled; also `No input files` (today's `exit(0)`) and `--help`/`--version` |
| 1 | no argument (help printed), `-o` with several inputs, unknown log level, `--jit` without LLVM, a **preprocessor fatal error** (`orRslcResultAborted == OR_RSLC_ABORT_PREPROCESS`: missing input file, bad option, out of memory, pushback overflow, unexpected end of file) |
| 2 | "Error in preprocessing" (`ERR_PREPROCESS`, never returned today): a compile whose preprocessor reported an error (`#error`, an unopenable `#include`, an invalid directive, an unterminated `#if`, ...): `orRslcResultPreprocessErrors() > 0`, no output file, no `... compiled` line (O-21, spec FR-032, RISpec 3.2 B.4; GitHub #206). **Changed on purpose**: today such a compile exits 0 and writes the object. A compile with preprocessor errors **and** parse errors exits 2, not 3 (the preprocessor errors win; today's exit 3 moves to 2); a fatal abort (1 or 255) still wins over both |
| 3 | compile errors (`OR_STATUS_ERROR`), an output write failure, an RSL 2.0 refusal (`OR_STATUS_UNSUPPORTED`) |
| 255 | a **compiler fatal error** (`OR_RSLC_ABORT_COMPILE`; today `exit(-1)`) |

The loop stops at the first file that fails, as today (`error == ERR_NONE` loop condition); after a fatal error the remaining
files are not compiled (today the process ended).

## Includes and links (US6 scenario 1, FR-003)

`src/oshader/` includes only `RSLCompile.h`/`RSLCompile.hpp`, `common/global.h`, `common/os.h`, `logging.h` (its own `-d`
handling) and the standard library; it links `libRSLCompile` and `openrendercommon`. `Oshader_PublicApiOnly` (label
`architecture`) reads `src/oshader/*.cpp`'s includes and `oshader`'s link line and fails on anything else. In archcheck's
`CONSUMER` section `oshader`'s three compiler-internal edges become one or two public-header edges (DB-024). `oshader` prints each record's `text` itself, from its own callback; the library's legacy text-rendering helper is internal and unexported and only the internal default sink calls it.

## Transcript test

`Oshader_Transcript` (label `rslcompile`) runs a corpus of at least 20 invocations (every option, a wildcard, `-o` with one and
two inputs, `-nw`/`-ne`/`-ri`, a source with warnings and errors, a missing `#include` and a `#error` (both non-fatal today; FR-032 changes their exit status from 0 to 2 and removes their output file and `... compiled` line, with stdout and stderr byte-identical to master's except that the `... compiled <name>` line is absent, the exit status 2 instead of 0 and no output file written: the reference, captured on the pre-change tree, is changed for these two cases in two reviewed tasks, one per platform), a missing
input file (preprocessor fatal), a compiler fatal error, an unwritable output, `--jit` on a JIT build) from a scratch directory, and compares stdout, stderr and the exit status with
`tests/rslcompile/reference/{macos,linux}/oshader_transcript.txt`, **captured once on the pre-change tree** (a capture target that
refuses to overwrite an existing reference unless `-DOR043_RECAPTURE=ON`, the spec 037 mechanism). Paths in the transcript are
relative to the scratch directory. The `--jit` case has a JIT and a no-JIT expected output (`oshader: --jit requires LLVM support
(not compiled in)`, exit 1), chosen by the build's capability, so the test also passes in the no-JIT tree. Captured on macOS
and on Linux at Phase 0 (before any compiler change). `-std=...` and `--diagnostics=json` are not in the transcript, because a capture on the pre-change tree cannot contain them; `Oshader_StdOption` and `Oshader_DiagnosticsJson` test them with hand-written expectations and no captured reference; `oshader_help.txt` pins the `--help` and no-argument texts.
