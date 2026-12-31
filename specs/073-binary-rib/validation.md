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
- T029, the targeted sanitizer tree: NOT complete, stopped on findings as instructed. `build-fuzz` (ASan and UBSan, JIT off, `OPENRENDER_073_FUZZ=ON`, only the rib_binary programs, `fuzz_rib` and what they link; 340 MB, 10 GB free before and after; deleted after the run).
  - `ctest -L rib_binary -j2` on that tree: 58 of 64 pass, `RibBinary_Fuzz_Smoke` (2000 inputs) passes. `RibBinary_VectorEncoderSelfTest` was not built in that tree (Not Run).
  - Finding 1, test code: `RibBinary_Limits_String`, `_Array`, `_Order`, `_PeakAllocation` and `_FullSize` abort with `AddressSanitizer: attempting free on address which was not malloc()-ed` at exit. `test_limits.cpp` replaces the global `operator new` (the `counted()` malloc at line 35) to measure peak allocation; a string that `libRIBRender`'s static initialiser (`ImfCompression`) allocates through it is freed by ASan's own `operator delete`. The product is not involved. The checks of these tests ran (FullSize reports 4 failed checks only because its child process aborted at exit under ASan).
  - Finding 2, product, pre-existing: 100,000-input fuzz run (`fuzz_rib ... --generate 100000 7`, stopped by me after 38066+ inputs and about 12 minutes, so 100,000 were NOT reached) found two inputs that abort with `AddressSanitizer: heap-buffer-overflow` (WRITE of size 1, one byte before an arena block) and UBSan `addition of unsigned offset ... overflowed` at `src/ri/parse/rib.l:297`, the string rule: `yylval->string[strlen(yylval->string)-1] = '\0'`. Trigger: a quoted string whose first byte after the opening quote is a NUL (`22 00` in the text path). flex's rule accepts the NUL, `rstrdup(ribtext+1)` stops at it and returns an empty string, and `strlen - 1` is `-1`. That line is unchanged from master (`git show master:src/ri/parse/rib.l`), so it is a defect of the text parser reachable without the binary reader; spec 073 does not touch it. Both inputs are kept in the scratchpad (`p1fuzz/f1.rib`, `f2.rib`, `report-f1.txt`; a 178-byte and a 149-byte file of random bytes with `"` NUL in them).
  - Not fixed around, as instructed. Needs a decision of the maintainer: fix the string rule in this spec (guard `strlen == 0`; the binary reader never produces a NUL in a string) or file a GitHub issue and keep the fuzz generator from producing `"` + NUL until it is fixed. T029 stays open; T105 (the one-million run) depends on it.
