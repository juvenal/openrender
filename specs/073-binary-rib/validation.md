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

## Phase 2: the writer (T033 to T053; US3, US4, US7, US8)

### Red (T041)

- Configure: `-DOPENRENDER_073_RED_TESTS=ON`. First build: `test_rib_binary_writer_policy`, `test_rib_binary_vocabulary` and `test_rib_binary_format_list` did not compile (`ribBinaryEncoder.h`, `ribOutFormats.h`, `RI_FORMAT` and `RI_ASCIISTYLE` did not exist). The other four programs built and their 46 registered tests ran: 44 failed or did not run, 2 passed.
  - Failed: the eight corpus shards ("the file holds no binary token"), `Gzip`, `Families`, `Coverage` (one uncovered request, `ReadArchiveV`: a test exemption, see below), `BigArray`, `LongString`, `ManyParameters` (after the `anyBinary` check was added to the helper; before it, it passed because it compared ASCII round trips), `Comments`, `RawRecords`, `ArchiveBegin`, `GzipBinary`, `GzNames`, `SizeRatio`, the six `Controls_*` tests.
  - Not run (no program): every `WriterPolicy_*`, `Vocabulary_*` and `FormatList_*` test.
  - Green on arrival: `RibBinary_Controls_OrenderUnknownOption` (R13 holds on the starting tree: `orender` says `Unknown option: "rib"`; `rendererContext.cpp` is not edited) and `RibBinary_WriterPolicy_*` none.
- A test-side correction after the first green attempt, not a weakening: the text writer is not call-exact itself. It renumbers `LightSource` ids from 1, splits `Attribute "visibility" "specular" "transmission"` into two statements, does not round-trip `DisplayChannel`, `MakeLatLongEnvironment` or `Attribute "shade" "shaderformat"` in some scenes, and prints numbers with `%g` (six digits). The round-trip test therefore writes each scene in text as well and requires: (1) the binary file reads back to what the text file reads back to, the numbers compared as the text prints them; (2) where the text file reads back to the original (to the six digits), the binary file reads back to the original exactly, bit for bit, and a line of the binary file's calls that equals an original line to the printed digits but not to the bit fails; (3) otherwise the scene is counted and printed as a text-writer limit. Of the 1386 scenes, 568 are in (3): first differing request AttributeV 347 (a multi-parameter statement is split), LightSourceV 186 (handle renumbering), SurfaceV 23, Procedural 5, ImagerV 4, OptionV 2, PolygonV 1. The existing text writer is unchanged in these respects (FR-027); none is filed new here, they are limits of the text writer that the binary writer inherits by sharing its call sequence.

### Green (T050)

- `cpujob 073-p2-green ctest -L 'rib_binary|rib_parse|scene_interface|common|state' -j4`: 288 of 288 pass, with `RibBinary_TextUnchanged_*` (11), `SceneInterface_WriterText`, `SceneInterface_Services`, `RibOut_CreationDateStraddle`, `Common_VocabularyConsistency`, `Common_VariableDeclarations`, and all 46 Phase 2 tests (`WriterRoundtrip` 11, `WriterPolicy` 14, `WriterLarge` 3, `WriterSpecial` 6, `Controls` 7, `Vocabulary` 3, `FormatList` 2). `Direct_DocPaths` and `Direct_DocPaths_Mutation` (they read `declared_set.txt`) pass.
- The Phase 2 tests are out of the red guard in `tests/rib_binary/CMakeLists.txt`; the tree is configured with `OPENRENDER_073_RED_TESTS=OFF`.

### Mutations (T051)

Each patch was applied to the staged source, built with `cpujob`, run against the Phase 2 labels and reverted (`git diff -- src` is empty afterwards). Every one fails a named test:

| # | Mutation | Failing tests |
|---|---|---|
| 1 | a double (`0245`) for a non-integral value | `WriterPolicy_NonIntegral`, `WriterPolicy_FloatBits` |
| 2 | no negative-zero rule | `WriterPolicy_NonIntegral`, `WriterPolicy_FloatBits` |
| 3 | a string defined at its first use | `WriterPolicy_StringTokens`, `_TokenNamespaces`, `_TokenTableFull`, `_StringForms`, `_Arrays`, `_ArrayLengthFields` |
| 4 | request table shared by all writers | `WriterPolicy_FreshTables` |
| 5 | no 1-byte to 2-byte token switch | `WriterPolicy_TokenTableFull`, `_TokenNamespaces` |
| 6 | the `out()` binary branch falls into the ASCII body | 27 tests (the eight corpus shards, `Gzip`, `Families`, most `WriterPolicy_*`, `WriterLarge_*`, `WriterSpecial_*`, `RunProgramEnv`) |
| 7 | `RIFORMAT` ignored | 31 tests, among them `Controls_Precedence`, `_EnvUnknown`, `_ReadAtCreation`, `_RunProgramEnv` and the corpus shards |
| 8 | the environment read before the option | `Controls_Precedence` |
| 9 | a string truncated at 1000 bytes in binary | `WriterLarge_LongString`, `WriterPolicy_StringForms` |
| 10 | `gzip` listed with `HAVE_ZLIB` undefined | `FormatList_NoZlib` |

### Architecture (T052)

`ctest -L architecture`: 55 of 55 pass; `-L plugin_abi`: 74 of 74. No allowlist, domain-map or metrics line moved: `ribBinaryEncoder.cpp` includes `common/` and the standard library only (`SceneInterface_RibOutNoCore`), and is in both `ri_sources` and `ribOut_sources` (`libRIBVector` compiles it).

### Size (SC-007; `RibBinary_WriterSpecial_SizeRatio`, asserted at 0.60 for the largest)

| Scene | source | text | binary | binary / text |
|---|---|---|---|---|
| `examples/rib/tests/subdiv-rolling-teapot-large.rib` | 658,733 | 568,512 | 305,666 | 0.538 |
| `examples/rib/tests/subdiv-large-mesh-raytrace.rib` | 83,893 | 83,742 | 66,246 | 0.791 |
| `examples/rib/tests/subdiv-large-mesh-reyes.rib` | 83,887 | 83,736 | 66,240 | 0.791 |

### GitHub #528 (decided 2026-12-31; fixed here; `Closes #528` on the Phase 2 commit)

- Cause: `RiAttributeV` and `RiOptionV` in `ribOut.cpp` have 26 fallback sites that strip a token's inline type and call `RiAttribute`/`RiOption` with the bare name; the bare name reaches a branch written for the declared type (`transmission` is an `int`, so a string's address was printed).
- Fix: one helper, `writeInlineMismatch(statement, name, token, param)`, called at the 26 sites. When the inline type or count differs from the declared one it writes `<statement> "<name>"` and then the inline token through `writePL` (text and binary writers alike); otherwise it returns false and the old path runs, so the text is byte-identical wherever the types agree (`"integer"` equals `"int"`). It returns false too when the token is bare or the name is not declared: **still open: #544** (an inline-declared name that is declared nowhere still gets the `Unknown ... option` error).
- Test: `RibBinary_WriterPolicy_TypeMismatch`; both shadow scenes are in the round-trip corpus with no exclusion.
- Baseline: the two lines of `tests/rib_binary/baseline/manifest.txt` for `tests/shadow/scenes/four_maxdepth_surface_{raytrace,reyes}_rslo.rib` moved from `unstable` to recorded values, captured with `baseline_capture` on this tree into a scratch directory (no other line, and neither `full/` nor `byteclass/` file, was copied from it; the call-log columns are as before):
  - `four_maxdepth_surface_raytrace_rslo.rib`: written `exit 0`, sha256 `ead6e1491b7694eb3e7a6c2f065715c16488b7bf94150a4e9114e77acacfcf10`, 908 bytes.
  - `four_maxdepth_surface_reyes_rslo.rib`: written `exit 0`, sha256 `f1965de13c88f7839427c50eb9eabf5c61945a1af52c2dbf8dc96e95523808fe`, 902 bytes.
  - The scratch capture differed from the committed `baseline/` in those two manifest lines and, besides, in two `byteclass/` files (`array.txt`, `between.txt`: some lines `WorldEnd` and `Translate ...` absent in the scratch copy). Not copied and not investigated further: the committed files are the record, and `RibBinary_TextUnchanged_ByteClass` (the tree's parse against the committed files) passes. A question for the maintainer: is it worth finding out why a second capture differs there (it looks like a dependence on the work directory's leftovers)?
- `test_text_unchanged.cpp`: the comment of the header and the comment on the `unstable` skip are updated; the code of the skip is unchanged. The approved T040 edit is three `unsetenv` lines in the child of `pass()`.
- The 8 `examples/rib/tests/transmission-dest-*` scenes use `"integer transmission"` (the same type) and do not move; no image or oracle record moves. NEWS.md has the line; spec.md FR-027 lists #528 as the second exception; T041a is in tasks.md.

### The declared set (T049; approved)

`tests/unit/scene_interface/reference/declared_set.txt`: `variables 127` became `variables 129` and two rows were appended, `v 127 format type=9 container=1 storage=0 entry=- numFloats=1 numItems=1 marker=0x0` and `v 128 asciistyle ...` (same fields). Regenerated with the capture program (no `--recapture`); the diff against the committed file is exactly those two rows and the count. Discrepancy note: the declared set was 127 to 129, not 125 to 127 as the task text had it (gotcha 50 still says 125: text written at spec 054, not a fact of this tree).

### Other findings of the phase

- `RibBinary_WriterRoundtrip_Coverage` exempts `ReadArchiveV` with the reason that the reader expands a `ReadArchive` statement into the archive's own statements, so the writer is reached only by an API call (covered by `WriterSpecial_ArchiveBegin`).
- A warning (`warning()`) goes to standard output and an error to standard error; the controls test redirects the child's standard output to its standard error to count the one `CODE_BADTOKEN` warning.
- New files: `ribBinaryEncoder.{h,cpp}`, `ribOutFormats.h`, the tests and scenes of `tests/rib_binary/` listed by `git status`; changed: the token triple, `declarations.cpp`, `ribOut.{h,cpp}`, `ri.cpp`, `src/ri/CMakeLists.txt`.

### Linux gate: `WriterPolicy_IntegerRange` (after the Phase 2 commit)

- master-gate (Linux, GCC 13) failed `RibBinary_WriterPolicy_IntegerRange` only. Cause, in the test and not the encoder: the scene wrote `FrameBegin 2147483647`, the grammar reads the number as a float and casts `(int) $2` (`rib.y`), 2147483647 is 2147483648.0 as a float, and the cast of that is undefined: INT_MAX on ARM (macOS, passed), INT_MIN on x86_64 (Linux; checked with a 5-line probe built with `g++ -O2` on the Linux validation host). The reader's cast is still open: #547.
- Fix: the scene carries floats that are exact (`2147483520` is the largest float below 2^31, and `-2147483648`); 2^31-1 and -2^31 as `int` go to the encoder directly through `%d` and are compared with the reference bytes. Nothing was loosened. `ctest -L rib_binary` 113 of 113 on macOS.

## Phase 3: `asciistyle` and `RIASCIISTYLE` (T054 to T059a; US6)

### Red (T055)

- Configure `-DOPENRENDER_073_RED_TESTS=ON`, the new `tests/rib_binary/test_asciistyle.cpp` (ten tests, `RibBinary_AsciiStyle_*`) against the unchanged writer: 7 of 10 fail (`Blocks` on every one of its ten blocks, `Nested5`, `IfElse`, `Wide`, `Precedence`, `UnknownOption`, `ReadBack`: no indented file has a tab). Green on arrival, as designed: `Default` (it writes the starting tree's form, and so checks the literals of the other tests), `BinaryIgnores` and `UnknownEnv` (the single-name style check of Phase 2 already behaved so for these values).

### Green (T056, T057)

- `resolveControls()` keeps the style as a set of flags (bit 0 `indented`, bit 1 `wide`): `styleFlagsOf` parses a comma list, white space around a name ignored, a name twice is one flag, an unknown name, an empty name or a list with an empty item is invalid (option: error naming the value; `RIASCIISTYLE`: one `CODE_BADTOKEN` warning naming the variable, no style). `CRibOut` gets `indented`, `blockDepth` and `atLineStart`; the ten `*Begin` methods open a block after their line is written and the `*End` methods close one before theirs (`Else` and `ElseIf` one level out); `out()` and `vout()` take the ASCII body unchanged unless `indented`, when `indentedOut()` writes a tab per open block in front of each non-empty line. A binary writer never sets `indented`; `wide` is accepted and changes nothing (D8).
- The Phase 2 tests were not touched and stay green.
- `ctest -L 'rib_binary|rib_parse|scene_interface'`: 195 of 195; with `common` and `state`: 298 of 298 (the guard is off, `OPENRENDER_073_RED_TESTS=OFF`). `RibBinary_TextUnchanged_*` (11) and `SceneInterface_WriterText` pass: with the style unset the text output is the starting tree's.
- `RibBinary_AsciiStyle_ReadBack` writes every one of the 1386 scenes of the corpus flat and indented: 1384 indented files hold a tab (the other two have no block), each indented file equals the flat file with its leading tabs taken off, and both read back to the same calls.

### Mutations (T058)

| # | Mutation | Failing tests |
|---|---|---|
| 1 | indent when no style is set | `AsciiStyle_Default`, `_Precedence`, `_UnknownEnv`, `_Blocks`, `_UnknownOption`, `_ReadBack` |
| 2 | `Else` not outdented | `AsciiStyle_IfElse` |
| 3 | the depth of `AttributeEnd` counted after its line | `AsciiStyle_Nested5`, `_Wide`, `_Blocks`, `_Precedence`, `_UnknownOption` |
| 4 | `wide` alone indents | `AsciiStyle_Wide`, `_Precedence`, `_Default` |

(a first attempt at the first mutation did not compile, `-Werror` on the unused `style`, and was redone in a form that builds; the reverted source equals the staged source.)

### Architecture (T059)

`ctest -L architecture`: 55 of 55. No allowlist, domain-map or metrics line moved.

### Q1 and T059a: why a second capture of the baselines differs

- Finding: `baseline_capture` parses the byte-class files with the reader of the tree it runs on. On a tree with the Phase 1 reader a byte 0x80 to 0xfe between tokens or inside an array starts a binary token. A scratch capture on the Phase 2 tree differed from the committed records in 121 blocks of `byteclass/between.txt` (bytes 0x81 to 0xfe) and 116 blocks of `byteclass/array.txt` (0x82 to 0xfe) and in no block of `string`, `comment`, `backslash` or `readarchive`; the manifest, `full/` and the written bytes were equal apart from the two lines #528 moved on purpose. So it is not a dependence on the work directory: the committed records, captured on the tree before any 073 edit, are right, and they are what T015 compares for the bytes 0x00 to 0x7f and 0xff (254 of the 1536 comparisons are skipped by design, Phase 1 section).
- Fix: none to a record. The header comment of `tests/rib_binary/baseline_capture.cpp` states where a capture is valid and the tool prints a note at the end of a run; `baseline/README` is unchanged.

### The Linux skip of `TextUnchanged_*`

The 11 `RibBinary_TextUnchanged_*` tests skip on Linux by design (their baselines are macOS's, `test_text_unchanged.cpp` lines 8 to 12 and 233 to 236, and the comment at their registration in `tests/rib_binary/CMakeLists.txt`). Linux is covered by the byte oracle on both platforms at the end of converge (FR-027, SC-006). The reader's cast of a number outside the int range, which the Linux gate found through `WriterPolicy_IntegerRange`, is still open: #547.

## Phase 4: the `Geometry` statement reads a RIB Entity File (T059b to T069; US1, FR-011)

The phase was re-cut by the maintainer: the file of `Geometry "name"` is read whole, as written, with `ribParseEntity` (no name selection, no skip flag, no muted sink, no edit of `ri.cpp` or of the lexer). Tree: HEAD 805fcef7 plus the phase. Every job went through `cpujob`.

### T060: the baseline on the unchanged tree (805fcef7)

35 of 35 tests that render the shipped models pass (log `p4-unchanged-base.log`): the 26 `Visual_*` scenes, `Parity_flatshade`, `Parity_flatshade-cells`, `Parity_aov`, `Parity_aov-cells`, `Parity_depthdefault` and `TeapotOrientation_{front,below}_{reyes,raytrace}`. The byte-oracle scenes that name a shipped model with a `Geometry` statement are 41 of the 1368 scenes of `oracle/base-macos.json` (case t1); their paths are in `tools/geometry-scenes.txt`. The parse-only corpus scenes `tests/RIB/test_geometry.rib` and `test_geometry_usage.rib` (`Geometry "test_cube"`, `"test_object"`) render nothing: their manifest lines, `baseline/full` records and the oracle start indexes of specs 041 and 042 are unchanged.

### T059b: `Else`, `ElseIf` and `IfEnd` with no `IfBegin` (Phase 3's writer)

`RiElseIfV` and `RiElse` moved the indentation level when `blockDepth` was 0: `Else` at depth 0 left the following line with a leading tab. `RibBinary_AsciiStyle_UnbalancedElse` (new, depth 0 and inside a world block) was red for that reason (`Else\n\tFormat ...`), and is green after the guard `const bool out1 = blockDepth > 0;` in `ribOut.cpp`. All 11 `RibBinary_AsciiStyle*` tests pass. Reverting the guard makes the case fail again (shown before the fix).

### Red (T063)

The red state keeps the reader (`rib.y`, `rib.h`), because the tests link `ribParseEntity`, and keeps the two callers, the eleven files and the two test models as they were (the old line scan, the wrapper lines, the models in `geometry/`), built with `-DOPENRENDER_073_RED_TESTS=ON`. 27 of the 28 new tests fail, for the reason that the old callers give ("Named geometry 'cube' not found in file ...", "Geometry 'test_cube' not found in geometry path", the wrapper lines still in the files). `GeometryEntity_CouldNotOpen` passes on the old code too: the message is the callers', unchanged (a guard, not a red test). A first red run had the sink installed before `RiWorldBegin`, so every case carried "Every display failed to start"; found by the run, fixed in `geometry_session.h` (the sink is installed after `RiWorldBegin`).

### Green (T064 to T067)

- `RibBinary_GeometryEntity_*` 19, `RibBinary_GeometryEntityPreview_*` 4 and `RibBinary_GeometryFiles_*` 5: 28 of 28. The guard `OPENRENDER_073_RED_TESTS` is OFF in the tree and the three programs are registered outright.
- `ArchiveInside` found a defect in the reader on its first green run: the line of a request outside the block was read at the end of the statement, after a nested parse (a `Bound` whose handler reads an archive through the API) had changed `ribCommandLineno`; the line now comes from the statement's own start (`TEntityRead::statementLine`). A nested ordinary parse has no entity tracking.
- `ctest -L 'rib_binary|rib_parse'`: 177 of 177 (152 `rib_binary`, 25 `rib_parse`).
- The 35 tests of T060, by name: 35 of 35.
- `tools/oracle.py --spec specs/073-binary-rib --build build --check base --scenes specs/073-binary-rib/tools/geometry-scenes.txt --jobs 2`: checked 41 renders (41 scenes, case t1) against base: 0 differing.
- No reference, threshold, list or count moved. The eleven geometry files differ from their originals by their two wrapper lines and nothing else (`git diff --numstat`: 0 added, 2 removed in each; the two test models are renames). `RibBinary_GeometryFiles_RewrapHash` puts the lines back and gets the original SHA-256 of each file (`tests/rib_binary/geometry_original.sha256`, from `git show HEAD:...`; `vase.rib` is CRLF).

### Mutations (T068)

Each mutation was applied to `src/ri/parse/rib.y`, rebuilt, run against the three programs and reverted (the reverted source equals the saved final source).

| # | mutation | fails |
|---|---|---|
| 1 | the wrapper's `ObjectBegin` is forwarded | `GeometryEntity_Deprecated`, `_WrapperNested`, `GeometryEntityPreview_Messages`, `GeometryFiles_WrappedEqualsEntity` |
| 2 | a nested ordinary parse inherits the entity's tracking (`if (entityNext != NULL) entity = entityNext;`) | `GeometryEntity_ArchiveInside` (a first form that drops the assignment altogether removed all tracking and failed 22 tests: too blunt, replaced) |
| 3 | the identifier is not compared with the name asked for | `GeometryEntity_Mismatch`, `_Once`, `_NestedParse`, `GeometryEntityPreview_Messages` |
| 4 | a block left open is not closed at the end of the file | `GeometryEntity_Unbalanced` |
| 5 | the once-per-file warnings are said at every load | `GeometryEntity_Once`, `_Deprecated` |

The T059b mutation (no guard) was shown red above.

### Architecture (T069)

`ctest -L architecture`: 55 of 55. No allowlist, domain-map or metrics line moved.

### The install (DESTDIR, never `--prefix`)

`DESTDIR=<scratch> cmake --install build`: the installed `geometry/` holds exactly `asian_dragon buddha bunny cube dragon gumbo killeroo teapot vase` (9 files); no `test_cube`, `test_object` or `test_geometry` anywhere in the installed tree. The install rule `file(GLOB geometry_rib_files geometry/*.rib)` is unchanged.

### `rendererContext.cpp` for spec 064 (hunks by function name; nothing else in the file changed)

1. The anonymous namespace above `loadAndExecuteNamedGeometry`: the two helpers `isLineObjectBeginWithName` and `lineStartsWith` are removed; `kGeometryExpandStackMax`, `geometryExpandStack` and `geometryExpandDepth` stay.
2. `CRendererContext::loadAndExecuteNamedGeometry`: the line scan, the temporary file and their messages are replaced by a `fopen` test (the same "Could not open geometry file" error, `CODE_NOFILE`) and a call to `ribParseEntity(filename, objectName)` between the push and the pop of the expansion stack. The circular-include check, the depth limit and the caller `RiGeometryV` are unchanged.

### Things to know

- `src/ribconvert/main.cpp` and `tests/rib_binary/ribconvert_tool.cpp` are formatted with the repo's `.clang-format`; the existing files edited (`ribOut.{h,cpp}`, `ribInputFilter.{h,cpp}`) were not clean before and are not reformatted.

- The text of M7a for an object left open says "ends inside its ObjectBegin block"; the approved text was "or `inside ObjectBegin`" and the exact phrase was mine (flagged in the report).
- In `orender-wire` the "Could not open geometry file" error now comes from the Scene Interface's diagnostics; the preview printed its own `fprintf` before.
- The statements that produce an error (a request whose own arguments are refused) still count as a request outside the block for M6.
- Still open: #547 (a number outside the int range read as int); it is not touched here.

## Phase 5: `ribconvert` and the visual-scene conversion test (T070 to T083)

Phase 5 was done twice. The first design ran the parser and `CRibOut` for every input; on the visual set it failed 122 of 295 scenes for reasons that are not the conversion's (a writer that drops a statement, a parameter no declaration types, a comment the lexer drops). The maintainer approved a token-level converter on 2026-12-31 (research R13, contract `ribconvert.md`); this section records that design. The first design's numbers (red 318 of 318, green 24 of 24, 173 of 295) are kept only in this paragraph.

### What was written

- `src/ribconvert/main.cpp` and `CMakeLists.txt` (links `ribOut`, `openrendercommon` and the system zlib), `add_subdirectory(ribconvert)` in `src/CMakeLists.txt`, `man/ribconvert.1`. The program reads each input through `CRibInputFilter` (binary decoded, ASCII passed through), splits the text into tokens with its own byte scanner and writes them: text as they were (a number from binary as the shortest decimal that `(float) atof` reads back as the same float), binary through `CRibBinaryEncoder`. It parses nothing, reads no `.orenderrc`, `ORENDERHOME` or `RIASCIISTYLE`, writes no header of its own, and stops at the first error of a binary stream keeping the output so far (exit 255). `-i/--inline-archives` and `-I/--archive-path` (repeatable) replace a `ReadArchive` statement by the archive; without `-i` the statement is written as it is.
- `src/ri/parse/ribInputFilter.{h,cpp}`: `trackBinaryRequests()` (default off) and `binaryRequestAt(offset)`, the offset of the leading space of each decoded binary request in the text handed out so far, so that a statement that came from binary starts a line. The parser does not call them: its path is unchanged.
- T075 reverted what the first design added to `ribOut.cpp`/`ribOut.h`: the `"ribout"` back-end registration and the `CRibOut(FILE *, bool)` constructor. What stays in the writer is the repair of the gaps the visual scenes showed, below.
- Tests: `test_ribconvert.cmake` (25 cases, `RibBinary_Ribconvert_<Case>`, rewritten), `test_ribconvert_help.cmake` (`RibBinary_RibconvertHelp_{Help,ManPage,ManPage_Mutation}`: seven options, `RIBS`, depth of 32), `test_ribconvert_deps.cmake` (`RibBinary_RibconvertDeps_{Link,Mutation}`: the system zlib is allowed as `ZLIB::ZLIB`, the forbidden list and the mutation runs are unchanged), `test_visual_binary.cmake` (`RibBinary_Visual_<scene>` for the 293 scenes `add_visual_test` registers, `_mixed` now with no copying of `Declare` lines, `_registry`), and `ribconvert_tool.cpp` (`vector <kind> <out>`: named binary streams the scripts cannot write, from `vector_encoder.h`).
- Unchanged from the first design: the macro line in `tests/visual/CMakeLists.txt` (`ctest -N -V -R '^Visual_'` before and after is identical, 300 tests), `tests/architecture/domain-map.txt` (`prefix  src/ribconvert/  Consumer`) and `tests/ci/nightly-only.txt` (`RibBinary_Visual_teapot-motion-raytrace | 54 s`).

### The writer gaps, the handle fault, and the manifest

The first design showed that `CRibOut` (which `RiBegin` with a file name also uses) did not write five things. All are fixed in `src/ri/output/ribOut.cpp`/`ribOut.h`:

| statement | before | after |
|---|---|---|
| `Attribute "user" ...` | dropped with no message | written through `writePL` |
| `Attribute "irradiance" "maxpixeldist"` | "Unknown" error | `[%g]` |
| `Attribute "photon" "iorrange"` | "Unknown" error | `[%g %g]` |
| `Attribute "trace" "samplemotion"` | "Unknown" error | `[%i]` |
| `LightSource`, `AreaLightSource` | the writer numbered lights 1..n and wrote `Illuminate 1 1` for a string handle | the scene's own handle (a string or a number), and `Illuminate` names it; a light with no handle still takes the next number, past every numeric handle written so far |

(Phase 5's first part had already fixed `Attribute "blobby" "tolerance"`, `"trimcurve" "sense"`, `"shade" "shaderformat"` and `"camerahitmode"`; their 143 manifest lines were approved and are installed.) The renderer keys a light's instance on its handle, so renumbering changed a light's identity: this is a fault in the text the writer produced, not only a gap.

Other handle-taking requests, checked: `ObjectBegin` and `ObjectInstance` are renumbered 1..n by the writer, but `RiObjectBegin()` takes no handle in the renderer, so it is semantically neutral and every corpus scene with an `ObjectBegin` (12) already uses 1..n: no line moves, left as it is. `Bxdf` and `Pattern` handles are written as given (no counter).

**The manifest lines that move for these repairs: 153 (approved and installed, after the approved 143).** Only the written-bytes columns move; every call-log column and every exit status is unchanged. 104 scenes change light handles only; 48 change light handles and `Illuminate` (`Illuminate "p0" 1` for `Illuminate 1 1`); 1 adds `Attribute "user" "float level" [2 ]` (`tests/RIB/writer/if_blocks.rib`, +37 bytes, the only corpus user of `Attribute "user"`; no corpus scene uses `maxpixeldist`, `iorrange` or `samplemotion`, so those three were checked on a scratch scene read back through the call log, not by the manifest). Evidence, as for the 143: for all 153, reversing the new text (remove the `Attribute "user"` lines, renumber `LightSource` and `AreaLightSource` handles to the counter 1..n in order and map the `Illuminate` arguments) gives exactly the old baseline's hash and byte count (153 of 153); the text written by the converter equals what the capture records; the call logs read back equal in 93 of 153 and in the other 60 differ only for the causes the baseline already carries (dropped inline types of declared variables, a `Procedural` the writer cannot write, `displacementbound` coordinate system, undeclared `id` and `location` parameters), with the `__handleid` of every light identical.

With these 153 lines, 4 full records (`baseline/full/`: `bowl`, `csg-cone-sphere`, `polygon` and `tests_RIB_writer_if_blocks`) and one existing reference (`tests/unit/scene_interface/reference/writer/if_blocks.rib`, which gains the line `Attribute "user" "float level" [2 ] ` after `##CreationDate <date>`) are the only tests that move. The maintainer approved all of it (2027-01-02) and it is applied: the manifest is the second capture's (153 lines moved), the four records are copied from it, and `if_blocks.rib` gains the one line `Attribute "user" "float level" [2 ] ` (the whole reference directory was diffed against a fresh run of the test's own writer: that line is the only difference). No other test, record or reference moved.

### Red (T074)

The program was written before the tests were reworked, so the red run is a stub run: the cases were run against a program that does nothing (`/usr/bin/true` as `RIBCONVERT`, the scripts run by `cmake -P`): 25 of 25 cases fail, 17 with their own assertion messages and 8 with a CMake error at the first file the stub did not write.

### Green (T081)

- `-L '^(rib_binary|rib_parse)$'`: 207 of 207 (before the approved lines were applied: 198, the nine failures being the `TextUnchanged` shards and `FullRecords`).
- `RibBinary_Ribconvert_*` (25), `RibBinary_RibconvertHelp_*` (3), `RibBinary_RibconvertDeps_*` (2): 30 of 30.
- `-L '^rib_binary_visual$' -j2`: **295 of 295**, 202 s wall (404 s of test time). No exception but GitHub #102: in `sphere-texture3d-bake3d-reyes` and `-slo` the point cloud `017_texture3d_bake3d_probe.ptc` is written in thread-completion order and differs between two text renders of the same scene, so it is compared by size; every other file of every scene is byte-identical.
- `-L architecture`: 55 of 55. No allowlist or `metrics-baseline` line moved.
- Regression, the labels that touch `ribOut.cpp` and the filter (`-R '^(SceneInterface|RibOut|Blobby|Pattern|Bindings|Python|Lua|Plugin|RibParse|RibWriter|RibStringEscapes)'`): 77 of 77 (76 before the reference line was applied; the failure was `SceneInterface_WriterText`).

### Calibrations while writing the cases (none a weakening)

A statement that came from binary is `Word` plus one space: a request with no arguments is written `Else` and the last statement of a binary input `WorldEnd ` (a trailing space before the line end); a bare word in a binary stream is a request, so the test input of `NoParser` quotes the word `all`; `["a"]["b"]` keeps the brackets as typed, a float array from binary is `[ 1 2 ]`; an inlined archive leaves the line end of its `ReadArchive` statement behind, and the emitter drops it (`skipLineEndOfStatement`), so the archive is followed by the next statement with no blank line.

### Mutations (T082), each reverted, each failing named tests

| # | mutation | fails |
|---|---|---|
| 1 | drop the comments | `RoundTrip`, `SeveralInputs`, `ReadArchiveInline`, `Comments` |
| 2 | print a number with `%g` (six digits) | `RoundTrip`, `ExactNumbers`, `MixedInput` |
| 3 | exit 0 after an error | `SeveralInputs`, `Stdout`, `ReadArchiveSearch`, `ReadArchiveLimits`, `ExactNumbers`, `BinaryErrors`, `ExitStatus` |
| 4 | link `ribRender` | `RibconvertDeps_Link` and `_Mutation` |
| 5 | accept `--ascii --binary` together | `AsciiAndBinary`, `ExitStatus` |
| 6 | `-i` inlines nothing | `ReadArchiveInline`, `ReadArchiveSearch`, `ReadArchiveLimits` |
| 6b | inline by default | `RoundTrip`, `ReadArchive`, `ReadArchiveInline` |
| 7 | binary input not run through the filter | 15 of 25, among them `RoundTrip`, `MixedInput`, `BinaryErrors`, `ExactNumbers` |
| 8 | number words sent to the encoder as words | 9 of 25, among them `RoundTrip`, `ExactNumbers`, `Strings`, `Verbatim` |
| 9 | the name after `Display` left out of the conversion | `RibBinary_Visual_teapot-matte-reyes` |

`RibBinary_RibconvertHelp_ManPage_Mutation` and `RibBinary_RibconvertDeps_Mutation` are their own mutation runs (an option, an environment variable, a status entry and the archive depth changed in a copy of the page; `ribRender`, `libRSLRuntime`, `ribVector`, `RSLInfo` and `ribpreview` added to the link line and the loaded images).

### Things to know

- A self-contained install scans the executables `orender oshader otexmake sloinfo` in the root `CMakeLists.txt` (line 860); `ribconvert` is not in that list. The maintainer decided (f) to add it in the documentation and install phase; not changed here.
- The dependency test now allows the system zlib (`ZLIB::ZLIB`): the converter reads and writes gzip itself. This is an edit of this phase's own new test, not of an existing one.
- A filter error stops the whole run (the inputs after it are not converted); a missing input file or a missing archive does not.
- GitHub #569 (`MakeLatLongEnvironment` written as `MakeBump`) and #496 (`CRibOut` cannot write `Procedural`) are still open and no longer reach the converter; #102 is the one named exception of the visual set; still open: #547 and #544, not touched.


## Phase 6: the Python and Lua bindings (US4, FR-026; T084 to T092)

### Approvals
Tests 1 to 10, the driver files (`calls_scene.txt`, `calls_policy.txt`, `policy_expected.txt`), the edits of `prman.py`, `prman.lua`, the registration block and the new `docs/RI_API.md` subsection were approved by the maintainer through the coordinator. Decisions with the approval: (a) a name such as `scene.rib.gz` stays a command (GitHub #319, still open, cited in a comment of `prman.lua` and in `RI_API.md`); (b) the type of a value comes from the language, and one case shows that the int and float forms of one `Transform` read back equal (`TransformTypes`); the identity test compares after the three header lines and compares the `##Creator` line, which is the same in both bindings (only `##CreationDate` differs). No existing test, reference, list, schema or count was edited.

### Contract correction
`contracts/output-controls.md` rule 8 said Lua compressed "through a pipe to `gzip`, or one warning and uncompressed output where no `gzip` can be started". The FR-026 clarification of `spec.md` says Lua has no gzip: gzip asked for gives one warning and uncompressed output. Rule 8 now says that; the code and the tests follow the clarification.

### New tests (20, label `rib_binary`)
`RibBinary_Bindings_Identical` (both interpreters found), `RibBinary_Bindings_{ReadBack,Policy,TransformTypes}_{Python,Lua}`, `RibBinary_BindingsControls_{Precedence,NotWritten,BinaryMode,Gzip,Style,Unknown}_{Python,Lua}` and `RibBinary_BindingsControls_LuaNoPack_Lua`. Each language is registered only where its interpreter is found (and a Lua without `string.pack` has none); here Python 3.15.3 and Lua 5.5.1.

### Red (T086), the unmodified bindings
`cpujob 073-p6-red`: 20 of 20 new tests failed (log `p6/red.log`), `Bindings_FirstScene_Python` and `_Lua` and `Docs_RiApiTable` passed. Reasons: binary never written (`ReadBack`, `Policy`, `Identical`, `TransformTypes`: the file is text), the controls written into the file as `Option "rib"` (`NotWritten`), not honoured (`Precedence`, `Style`: two spaces for every style; `Unknown`: no warning), files opened in text mode (`BinaryMode`), no gzip (`Gzip`, Python), no warning (`Gzip` and `LuaNoPack`, Lua).

### Green (T090)
- `-L 'rib_binary|bindings'`: 503 of 503 (the 20 new included). No reference changed.
- The 77 regression names plus `Helpers_Prman*`, `Fallback_Token_Bindings_*`, `Bxdf_Bindings_*`, `Pattern_Bindings_*` and `Docs_*`: 86 of 86. `Bindings_FirstScene_*` and `Docs_RiApiTable` green (the call table does not change: the encoder and the control helpers are private).
- `-L architecture`: 55 of 55.

### Mutations (T091), each reverted, each failing named tests
| # | mutation | fails |
|---|---|---|
| 1 | Python writes a non-integral scalar as a double | `Bindings_Identical`, `Bindings_Policy_Python` |
| 2 | Lua repeats a token use after its definition (a different token order) | `Bindings_Identical`, `Bindings_ReadBack_Lua`, `Bindings_Policy_Lua` |
| 3 | Lua opens its output in text mode | `BindingsControls_BinaryMode_Lua` |
| 4 | Python writes `Option("rib")` with its controls into the file | `BindingsControls_NotWritten_Python` |
| 5 | Python reads the environment before the stored option | `BindingsControls_Precedence_Python`, `_Unknown_Python` |
| 6 | Lua reads the environment before the stored option | `BindingsControls_Precedence_Lua`, `_Unknown_Lua` |

After the mutations the bindings tests were rerun: 28 of 28.

### Things to know
- Known quirks of the existing Lua text path, left alone: `{...}` with a nil hole drops the later arguments (`ipairs` stops at the first nil), a dictionary with several keys is written in `pairs` order, and an empty table `{}` is written as nothing (in binary too).
- Python's text stdout keeps its old behaviour (`_stream` is not reset by `End`); a binary or compressed writer resets it.
- The bindings type an array by the language (an array of integers is the bracket form); the C writer writes a float array for a `Transform` whatever the numbers are. Both read back to the same values.
