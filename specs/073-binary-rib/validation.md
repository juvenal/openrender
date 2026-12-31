# Validation record: spec 073 (binary RIB)

Measured on macOS (arm64, the tree of branch 073-binary-rib, master 60fc206e merged), every job through `cpujob`. Linux is validated at the end of converge, not per phase.

## Phase 0: test infrastructure and baselines

See `oracle/` and `tests/rib_binary/baseline/README` (committed as dff753fd). The writer defect found there is GitHub #528 (the RIB writer prints a string's address when a parameter's inline type differs from its declaration): the two scenes it affects stay `unstable` in the manifest and are compared on their calls only; the Phase 2 writer design cites it.

## Phase 1: the reader (US1, US2, US7)

### Red (T018)

The guard `OPENRENDER_073_RED_TESTS` ON, the product unmodified (the filter files and the `rib.l`, `rib.y` and `rib.h` edits taken out of the tree), each test target built alone:

- Compile red: `test_rib_binary_chunks` (`use of undeclared identifier 'ribSetInputChunkLimit'`) and `test_rib_binary_limits` (`'ribInputFilter.h' file not found`).
- The programs values, mixed, errors, tables and readarchive_name build and fail at run time; `text_unchanged` builds and is green (green on arrival).
- `ctest -L rib_binary`: 61 tests (without the full-size test and the fuzz smoke), 48 failed or not run (10 of them did not build), 13 passed: the encoder self-test, the 8 shards, `FullRecords`, `ByteClass` and `RawControlBytes` of T015 (green on arrival, as T015 requires: 174 call logs and 173 written files compared in shard 0), and `Errors_HandlerAbort` (an abort handler ends the process at a bad byte; the text reader already did that for a high byte: it is a regression test, red only after a change that breaks it).

### Green (T026, T027)

- Build: `cpujob 073-p1-build cmake --build build --config Release -j4`, no warning of ours; `ribRender`, `ribVector`, `ribOut` and `ribpreview` link (the filter is in both source lists of `src/ri/CMakeLists.txt`).
- `ctest -L 'rib_binary|rib_parse' -E Limits_FullSize`: 87 of 87: the 61 tests of Phase 1, the fuzz smoke and 25 of `rib_parse`, `GzipRib_*` and the lexer tests (green on the unmodified product too). The fuzz smoke (`RibBinary_Fuzz_Smoke`, 2000 generated inputs, `-DOPENRENDER_073_FUZZ=ON`, off by default) passes: no input crashed the parse and no two reader messages share an offset, 3.3 s.
- `RibBinary_Limits_FullSize` (the real 2^26 limits: a string of 2^26 bytes parses, 2^26 + 1 is `CODE_LIMIT`; an array of 2^26 elements parses, 2^26 + 1 is `CODE_LIMIT`): 17.1 s.
- Found by that test: flex refills its buffer in the middle of a token by rescanning the token read so far, so a token of 64 MiB cost the square of its length divided by the size of a read. With flex's 8192-byte read the test ran past its 30 minute timeout, and with the filter handing over 64 KiB it was still past 12 minutes. `rib.l` now sets `YY_READ_BUF_SIZE` to 1 MiB (the initial buffer stays 16 KiB) and the filter hands the scanner a payload in pieces of up to 1 MiB when no earlier text waits in its queue (RunProgram never has a statement held back for a payload that has not arrived). Result: 17.1 s.
- T015 compares the byte classes "between tokens" and "inside an array" for the bytes 0x00 to 0x7f and 0xff only: 0x80 to 0xfe start a binary token there now, which is the feature (254 of the 1536 comparisons are skipped, listed in the test).
- T014: "one more entry beyond the table is CODE_LIMIT" is unreachable (a token is one or two bytes), so the test covers the full populations of 256 one-byte and 65,536 two-byte tokens.

### Mutations (T030)

Each mutation applied to the filter or the scanner, the tree built, `ctest -L rib_binary -E 'Limits_FullSize|Fuzz'` run, the change reverted (the files compared with the saved copies afterwards):

| # | Mutation | Failed | First tests |
|---|----------|--------|-------------|
| 1 | the single's byte order swapped | 17 | Values_Single, Values_NonFinite, Values_NegativeZero, Mixed_*, Chunks_* |
| 2 | a short string one byte too long | 24 | Values_Strings, Values_FloatArrays, Values_RequestsAndTokens, Limits_String, Mixed_*, Chunks_* |
| 3 | the fraction-byte count from the wrong bits | 11 | Values_Integers, Values_FixedPoint, Mixed_RunProgramMarker, Chunks_* |
| 4 | the resync flag never set | 1 | Errors_BadToken |
| 5 | the tables shared by every filter | 2 | Tables_PerFile, Tables_SecondParseEmpty |
| 6 | the errors kept by the filter and never marked in the text | 14 | Errors_*, Limits_String, Limits_Array, Limits_Order, Tables_*, Chunks_TruncateEveryOffset |
| 7 | a length of limit + 1 accepted | 2 | Limits_String, Limits_Order |
| 8 | the remaining size checked before the limit | 2 | Limits_String, Limits_Order |
| 9 | one namespace for 1-byte and 2-byte tokens | 3 | Tables_TokenNamespaces, Tables_Redefinition, Errors_BadStringToken |
| 10 | `\001` passed through unchanged in text | 1 | TextUnchanged_RawControlBytes |
| 11 | the ReadArchive name buffer 256 bytes again | 4 | ReadArchiveName_255, _256, _257, _4096 |

Mutation 4 is caught by one test only (`Errors_BadToken`, the run of reserved bytes); a second test of the resynchronisation would be cheap if the maintainer wants it.

### Architecture (T031)

`ctest -L architecture`: 55 of 55; no allowlist, domain-map or metrics line moved (the filter includes `common/` only).

### Read speed (informational; Phase 8 repeats it against the starting tree's build)

`orender -q` on 1.5 million `Translate x y z` statements, three runs each: the text file (50.5 MB) 0.43, 0.35, 0.35 s real; the same statements in binary (25.5 MB: encoded request and three singles each) 0.39 s, 0.39 s, 0.39 s. There is no starting-tree build in this phase, so there is no comparison; the byte-for-byte equality of every text scene with the recorded call logs is T015.

### Follow-up of the maintainer's approval (T028, the second resync test, T029)

- T028 done: `tests/ci/nightly-only.txt` takes `RibBinary_Limits_FullSize | 17 s` (approved, one line appended).
- The `YY_READ_BUF_SIZE` change in `rib.l` (1 MiB read size, `YY_BUF_SIZE` 16384) changes how the existing text parser reads. The byte oracle at the end of converge has to confirm that text output is unchanged; the text-unchanged tests (`RibBinary_TextUnchanged_*`) already pass.
- Second resync test: `RibBinary_Errors_ResyncMixedKinds` (a bad request code, a bad string token and a reserved byte in one dropped request give one message; a cut definition after a bad string token; the next error after the parse resumed at an ASCII word is reported). `RibBinary_Errors_*` passes 10/10. Mutation 4 (the resync flag is never set) now fails two tests: `Errors_BadToken` and `Errors_ResyncMixedKinds` (2 of 62 failed; sources identical to the saved copies after the revert).
- T029 first attempt (stopped on two findings, both answered by the maintainer and fixed below): the Limits tests aborted under ASan (my own allocation counter) and the 100,000-input run found the lexer's write before a string block (#538).

### #538 and the sanitizer tree (T029, second attempt)

- Fix 1, GitHub #538 ("The RIB lexer writes before a string that starts with a NUL byte"): the string rule of `src/ri/parse/rib.l` cut the closing quote with `yylval->string[strlen(yylval->string)-1] = '\0'`. A string whose first byte after the opening quote is a NUL copies as empty (`rstrdup` stops at the NUL), so the index was -1. The rule now cuts only `if (yylval->string[0] != '\0')`. Nothing else of the rule changed (a NUL inside a string still shortens it as before; that quirk is left alone).
- The test: `tests/rib_binary/test_nul_string.cpp`, `RibBinary_NulString_{First,AfterText,Ordinary}`. The program replaces the global `operator new` with sixteen canary bytes before every block of 512 KiB or more (the arena pages are 1 MB) and checks them after the parse in a child; under AddressSanitizer the wrapper is off and the sanitizer's report ends the child, which the case reads as a failure. `First` is a file whose first token is `"` NUL `x"` (the string is the first allocation of the arena's page, so the byte before it is before the block); `AfterText` has the NUL string as an array element after other text and checks the rest of the file still reads; `Ordinary` is the control (`"abc"` first).
- Red on the unmodified rule (macOS, `ctest -R RibBinary_NulString`): `First` fails (`test_nul_string.cpp:128: !damaged`, the canary before the page was overwritten), `AfterText` and `Ordinary` pass (the write there lands inside the page, not before it). 2 of 3 pass.
- Green with the guard: 3 of 3 pass; the same 3 pass under ASan and UBSan. No reference, threshold or existing test was edited.
- Fix 2, my own `test_limits.cpp`: the counting `operator new` put a 16-byte header before each block, so a block that libRIBRender's static initialiser (OpenEXR) allocated through it was freed by the sanitizer's own `operator delete` ("attempting free on address which was not malloc()-ed"). The counter now hands out plain malloc blocks and reads their size from the allocator (`malloc_size` on macOS, `malloc_usable_size` elsewhere). No limit of the test changed (the allowance of 64 KiB + 4 x 1000 + 64 KiB is the same). `RibBinary_Limits_{String,Array,Order,PeakAllocation}` pass on the normal tree and under ASan.
- T029: `build-fuzz` (ASan and UBSan, `-fno-omit-frame-pointer -g1`, the JIT off, OIIO off, `OPENRENDER_073_FUZZ=ON`, only the rib_binary programs, `fuzz_rib` and what they link; 350 MB after the build, 353 MB after the runs, 13 GB free before; deleted after the run).
  - `ctest -L rib_binary -j2` on that tree: 67 of 67 pass (the Limits tests, `RibBinary_Limits_FullSize` (51.6 s under ASan), `RibBinary_Fuzz_Smoke` (2000 inputs, 15.4 s) and the three NulString tests included), 0 sanitizer reports in the log.
  - `fuzz_rib <work> --generate 100000 7` (the same seed as the first attempt): `0 of 100025 input(s) did not survive` (the 100,000 generated inputs and the 25 fixed ones), no ASan or UBSan report. The program runs one input at a time in a child, so `-j2` does not apply to it; it ran under `cpujob` with a 6000 s limit, about 16 minutes of wall time.
  - Same seed as the first attempt, whose two failing inputs (generated near input 38,066) are among those inputs; none fails now.
- The one-million run of T105 stays for the end of converge.

### The flex version of the macOS gate (rib.l, `YY_BUF_SIZE` and `YY_READ_BUF_SIZE`)

- Cause: the macOS jobs of `master-gate` use Homebrew's flex (the log of the run on b6fad360 shows `flex 2.7.21`, found "preferring Homebrew over system" by `CMake/openRenderUseFlex.cmake`); the local tree and the Ubuntu 24.04 job use flex 2.6.4. flex 2.6.4 writes its two defaults under `#ifndef`, after the section-1 `%{ %}` code, so the two `#define`s at the top of `rib.l` came first and the defaults were skipped. flex 2.7 writes `#define YY_READ_BUF_SIZE 8192` and `#define YY_BUF_SIZE (2 * YY_READ_BUF_SIZE)` before that code, so the same two lines were redefinitions, and `-Werror=macro-redefined` stopped `rib_generated.cpp` (`ribRender_obj` and `ribVector_obj`) on the runner. Linux and my local build never saw it.
- Reproduced here with flex 2.7.26 (Homebrew's bottle, unpacked in the scratchpad, not installed; `flex --prefix=rib --outfile=...` as the CMake macro calls it): `rib.l:6:9: error: 'YY_BUF_SIZE' macro redefined` and `rib.l:7:9: ... 'YY_READ_BUF_SIZE' macro redefined`, with the previous definitions at the flex-generated lines 665 and 656, exactly the runner's two errors.
- Fix: `#undef YY_BUF_SIZE` and `#undef YY_READ_BUF_SIZE` before the two `#define`s (with a comment). The values are unchanged: 16384 and 1048576.
- After the fix, with flex 2.7.26: `ribRender_obj` and `ribVector_obj` compile. With the system flex 2.6.4 (the version of Ubuntu 24.04): the whole tree builds. In the preprocessed `rib_generated.cpp` of both flex versions the scanner reads `rib_create_buffer( ribin, 16384 )` (the start of a file and the three other sites) and `if ( num_to_read > 1048576 )` (the read). The preprocessed files are `flex27/out/pp27.cpp` and `pp264.cpp` in the scratchpad.
- On the 2.6.4 build: `ctest -L 'rib_binary|rib_parse'` 92 of 92 (`RibBinary_Limits_FullSize` 18.9 s, so the 1 MiB read is in effect) and `ctest -L architecture` 55 of 55.
- Not run: the Apple system flex of an older macOS (2.5.35 on some releases) was not available; the `#undef` form needs nothing from flex and is valid for a macro that is not defined.
