---
description: "Task list for spec 073, binary RIB read and written"
---

# Tasks: Binary RIB, Read and Written (RISpec Appendix C Encoding)

**Input**: `specs/073-binary-rib/` (spec.md, plan.md, research.md, data-model.md, contracts/, quickstart.md)

**Organisation**: one section per phase of plan.md (Phase 0 to Phase 8), in the plan's order; every task in a story phase carries the user story it serves (`[US1]` to `[US8]`) when one story applies. Setup (Phase 0) and closing (Phase 8) tasks carry none. Within a phase the tests come first and are red before any product code is written (constitution III); each phase ends with its green run, a mutation run and `-L architecture`. Format: `- [ ] Tnnn [P] [USn] what, in which file`. `[P]` means a different file with no dependency on an unfinished task.

**Rules for every phase** (CLAUDE.md "Spec-kit agent rules"):

- Every build and test goes through `~/.claude/bin/cpujob <label> <command>` (`-j4`; sweeps and the fuzz tree `-j2`). Ask the coordinator before the first one of a session. Never run a test binary directly.
- Per phase, on macOS: the build; the phase's own labels with red/green and mutation evidence; `ctest --test-dir build -L architecture`. The everyday suite and Linux are not run per phase: CI (`master-gate`) validates each pushed phase and the next starts only when it is green.
- No task depends on the merge to master. No threshold is widened and no test is disabled to get green. A reference, list or schema that an existing test reads is changed only where a task below says so, one by one, each shown to the maintainer before it is written (list at the end of this file).
- Never write the Linux validation host's name, address or user in a tracked file.
- Run clang-format on an edited file only if it was clean before.
- **Guarded red tests (the pattern of `tests/machine_interface/CMakeLists.txt`).** A test of a phase is registered inside a guard that is off by default (`OPENRENDER_073_RED_TESTS`; guarded targets are left out of `all` while it is off). Red evidence is taken by configuring with it ON and building and running the phase's targets one by one: a test that does not compile because the symbol it needs does not exist yet is recorded as "red: does not compile", any other as "red: fails". The last code task of each phase lifts that phase's tests out of the guard, and the green run is with the guard off. A test that is green on arrival (the baseline checks of text) is registered outright.
- **Roles that are not tasks here.** The coordinator merges master into the branch before implement; sends orender-docs-and-site the spec landing notice (spec, PR, merge commit, closes, marker, change, details, docs edited; the Application Note #9 row of the docs site is theirs, and no task of this spec edits the site); raises the version marker (`OPENRENDER_VERSION_PRERELEASE`) at the completion PR; and announces the `CLAUDE.md` edit to the other sessions.

**Evidence lines.** Each phase has an *Evidence* task that records, in `specs/073-binary-rib/validation.md`: the red run (test names failing before the code), the green run, and each mutation (a one-line change to the product, the test that fails, the revert).

## Phase 0: Test infrastructure first, and the starting tree's baselines

**Note for the maintainer**: the coordinator merges master into the branch before implement starts (master has moved since the plan: #405 is merged as PR #497 and #499 as PR #514). Phase 0 begins on that merged tip, and every baseline below is captured on it with no `src/` edit of spec 073 yet.

**Goal**: a `rib_binary` label, an encoder written independently of the product's, a call-log double, the fuzz harness skeleton and the text baselines that FR-027 compares with. Everything new is guarded or green on arrival; nothing in `src/` changes.

- [X] T001 Create `tests/rib_binary/CMakeLists.txt` (label `rib_binary`, `ORENDERHOME` and `SHADERS` set as `tests/unit/rib_parse/CMakeLists.txt` does, the `OPENRENDER_073_RED_TESTS` guard of the rules above) and add `add_subdirectory(rib_binary)` in `tests/CMakeLists.txt` (existing file, one line).
- [X] T002 [P] Write `tests/rib_binary/vector_encoder.h`: a test-only Table C.1 encoder written from `contracts/binary-encoding.md` section 1 and RISpec 3.2 Appendix C, including none of the product's headers. One named function per form and width (numbers 0200 to 0217, short and long strings with 1 to 4 length bytes, single, double, encoded request, float arrays with 1 to 4 length bytes, request and string-token definitions with 1 and 2 byte tokens, token use, the 0377 marker) and a `rawBytes()` escape for malformed streams.
- [X] T003 Write `tests/rib_binary/test_vector_encoder_selftest.cpp` after T002: the encoder against hand-computed bytes (at least one vector per row of the form table and each boundary: 0 and -1 as 1 byte, 127/128 and -128/-129 widths, 2^31, a fixed-point 1.5, a 15 and a 16 byte string, array lengths 255/256 and 65535/65536). Green on arrival with no product code.
- [X] T004 [P] Write `tests/rib_binary/call_log.h`: a `CRiInterface` double that records every call (name, then each argument; floats as their 32-bit pattern, strings byte for byte, token-value lists in order) as one text line, so two parses are equal when their logs are equal (`data-model.md` section 8). Reuse the helpers of `tests/unit/scene_interface/scene_interface_testing.h` where they fit.
- [X] T005 [P] Write `tests/rib_binary/fuzz_rib.cpp` (skeleton): feeds a byte buffer to `ribParse` through a temporary file, with a memory cap and a time cap, and checks only that the process survives; the mutators and the vector seeds are added in Phase 1. Register it behind `-DOPENRENDER_073_FUZZ=ON` (off by default; it runs in the sanitizer tree of T029).
- [X] T006 Capture the text baselines on the merged tip, before any 073 source edit, with a test-only program `tests/rib_binary/baseline_capture.cpp` (modelled on `tests/unit/scene_interface/test_writer_text.cpp`: it parses a scene into `CRibOut` and into T004): for every scene of `examples/rib/` and of the text corpus the byte oracle uses, the call log of its parse and the bytes `CRibOut` writes (the `##CreationDate` line masked); and for the byte-class matrix of T015 (every byte 0x00 to 0xff in each position class: between tokens, in a string, in a comment, after a backslash, in an array, in a `ReadArchive` name) the scanner result and the messages. Recorded files in `tests/rib_binary/baseline/`, one per scene or class, with the capture command in a README line. They are new files, never regenerated afterwards.
- [X] T007 Capture the byte oracle's starting-tree records for the spec: `tools/oracle.py --spec specs/073-binary-rib` (records in `specs/073-binary-rib/oracle/`, shared script, no edit of it), through `cpujob`.
- [X] T008 Evidence: run `cpujob 073-p0 ctest --test-dir build -L rib_binary`; record the self-test green and every other `rib_binary` test absent or guarded; run `-L architecture` (unchanged).

## Phase 1: Reader: the input filter, the scanner rules, errors, limits, `ReadArchive` (US1, US2, US7)

**Goal**: `YY_INPUT` goes through a per-file `CRibInputFilter`; Table C.1 decodes to the values of FR-004 for plain, gzip, standard-input and descriptor streams in any chunking; Table C.2's four errors are reported once each and resynchronise; the limits hold; a text file reads exactly as before.

**Independent test**: render a binary scene from quickstart step 2 and run the Phase 1 labels green.

### Tests first (red)

- [X] T009 [P] [US1] `tests/rib_binary/test_values.cpp`: for every form and width of the vector encoder, the call log of the binary scene equals the call log of the same scene in text (FR-001, FR-004, SC-001): integers and fixed-point exact, a single bit for bit, a double narrowed to float exactly as `atof`'s text, float arrays equal to text `[ ... ]`, strings with every byte value except NUL, NaN and both infinities delivered as they are (Q2), a negative zero. Cites `data-model.md` `CRibInputFilter.out` (what is decoded and handed on) and `contracts/binary-encoding.md` section 2.
- [X] T010 [P] [US1] `tests/rib_binary/test_mixed.cpp`: text and binary in one file (FR-002), plain and gzip (FR-003), a file named by `-`, a `|N` descriptor and a pipe; a RunProgram-style stream, read from a child's output, ending with the `0377` marker (FR-010) ends the parse where the text form does; a `DelayedReadArchive` of a binary file; a binary `.orenderrc` through the renderer's own start-up read; `orender-wire` reading a binary scene through `RiBeginBackEnd("preview", ...)` (FR-001: every reader); `ReadArchive` of a text file from a binary file and of a binary file from a text file, and a binary `ReadArchive` request with its string (FR-006).
- [X] T011 [P] [US1] `tests/rib_binary/test_chunks.cpp`: the same scenes at input chunk sizes 1, 2, 3, 7 and 4096 through the seam `ribSetInputChunkLimit` (T020), and gzip streams flushed after every byte; the call log equals the unchunked one (FR-009, SC-003). Truncating a valid stream at every byte offset is `protocolbotch` or a clean end, never a crash or a hang (SC-005).
- [X] T012 [P] [US2] `tests/rib_binary/test_errors.cpp`: the four names of Table C.2 each produced by a named vector (`badtoken`: every reserved first byte; `badripcode`: an undefined code and a malformed request name; `badstringtoken`; `protocolbotch`: truncation inside each form and a malformed definition); one message per error with the name, the file (`<stdin>` for standard input, `|N` for a descriptor) and the byte offset (FR-012); the codes `CODE_BADTOKEN`, `CODE_SYNTAX`, `CODE_LIMIT` (D4); no new `RIE_` value; the next request after each error parses and the dropped statement reached no interface call (FR-013); `ErrorHandler "abort"` stops at the first one; an embedded NUL truncates the string with one warning (D5).
- [X] T013 [P] [US2] `tests/rib_binary/test_limits.cpp`: the checks run with the limits lowered through the seam `ribSetLimitsForTest` (T020), on both sides of each: a string of the limit parses and one byte more is `CODE_LIMIT`; an array of the limit parses and one element more is `CODE_LIMIT`; **order (D11)**: a claim above the limit in a 20-byte file (2^32 bytes, and limit + 1) is `CODE_LIMIT`, and a claim within the limit that exceeds the 20 bytes that remain is `protocolbotch` at once; the peak allocation of a claim of the limit over a 20-byte stream stays under one 64 KiB step plus the bytes read. A second test, `Limits_FullSize` (listed in `tests/ci/nightly-only.txt` by T028), runs the real constants (a string of 2^26 bytes and an array of 2^26 elements, generated and consumed by a counting double, never stored). Cites `data-model.md` `CRibInputFilter.in[]` (the pull step of 64 KiB).
- [X] T014 [P] [US1] `tests/rib_binary/test_tables.cpp`: request and string-token definitions are per file (FR-008, D1): an included archive starts empty and does not disturb the includer's table, the same code means different requests in two files, a second `ribParse` in one process starts empty, redefinition of a code or token replaces it, a definition after use is accepted; 256 codes are the cap; the 1-byte and 2-byte string-token namespaces are separate (1-byte token 5 and 2-byte token 5 are two strings), up to 256 and up to 65,536 entries, and one more in either is `CODE_LIMIT` (cites `data-model.md` `CRibInputFilter.requests` and `CRibInputFilter.strings`).
- [X] T015 [P] [US7] `tests/rib_binary/test_text_unchanged.cpp`: every scene of the T006 records parses to its recorded call log; every file of the byte-class matrix gives the recorded scanner result and the recorded messages (the six UTF-8 comment scenes among them); a raw `\001` or `\002` outside a string or comment is still `RIB_UNKNOWN_CHARACTER` and gives the message of GitHub #373 (R6); `RibParse_*`, `RibStringEscapes_*` and `RibLexer_NoEchoToStdout` unchanged.
- [X] T016 [P] [US2] `tests/rib_binary/test_readarchive_name.cpp`: a `ReadArchive` name of 255, 256, 257 and 4096 bytes never overflows (FR-014); built with AddressSanitizer in the fuzz tree and run in the ordinary tree as a survival check.
- [X] T017 [US2] Extend `tests/rib_binary/fuzz_rib.cpp` (T005): seeds from every vector, byte flips, truncations, length-field mutations and random streams; each input must end with every refusal named exactly once.
- [X] T018 [US1] Evidence (red): with the guard ON, build each Phase 1 test target on its own with `cpujob 073-p1-red cmake --build build --target <name> -j4` and run `cpujob 073-p1-red ctest --test-dir build -L rib_binary`; record which fail to compile and which fail, and that `rib_parse` and the T015 checks are green on the unmodified product.

### Implementation

- [X] T019 [US1] `src/ri/parse/ribInputFilter.h` and `.cpp`: `CRibInputFilter` per `data-model.md` section 1 (`CRibInputFilter.source`, `.sourceSize`, `.offset`, `.in[]` with `.inPos` and `.inEnd` (the 64 KiB buffer and its blocking refill), `.out` (drained by `read()`), `.text` states, `.requests`, `.strings`, `.errors`, `.resync`, `.eof`) and `SRibFilterError` per section 2 (`SRibFilterError.kind` with its six values and the D4 mapping to `CODE_BADTOKEN`, `CODE_SYNTAX`, `CODE_LIMIT`; `SRibFilterError.offset`; `SRibFilterError.value`): pull decoding, ASCII pass-through that tracks only string and comment state, marker `\001`+8 hex digits for numbers (R2), quoted strings through `ribEncodeString` (R3), arrays streamed lazily (R4), `0377` passed through, reserved bytes `badtoken`, request names 1 to 40 letters, NUL truncation, resync rules (R5, R6), the size limit checked before the remaining size (D11). Includes `common/` only (`SceneInterface_NoCoreInclude`).
- [X] T020 [US1] Declare in `src/ri/parse/rib.h` the test seams `ribSetInputChunkLimit(size_t)` (0 in production, read by the filter) and `ribSetLimitsForTest(size_t maxString, size_t maxArray)` (restores the defaults when called with 0), and the named constants `kRibMaxStringBytes` (2^26) and `kRibMaxArrayElements` (2^26) in `ribInputFilter.h`.
- [X] T021 [US1] `src/ri/parse/rib.l`: `YY_INPUT` reads through the current filter in the `HAVE_ZLIB` branch and in the existing `fread` fallback (keeping the spec 067 `CInterruptibleRead` scope and cancel rules); add the rules `\001[0-9a-f]{8}` (sets `yylval->real` from the bits, returns `RIB_FLOAT`) and `\002` (pops one `SRibFilterError`, reports it with the file and offset, sets `ribErrorReported`, returns `RIB_UNKNOWN_CHARACTER`); keep the catch-all rule (`RibLexer_NoEchoToStdout`).
- [X] T022 [US1] `src/ri/parse/rib.l` file stack: `TRibFile` gains the filter pointer; the `ReadArchive` rule creates one for the archive, the `<<EOF>>` and `\377` rules delete it and restore the includer's (FR-006, FR-008).
- [X] T023 [US2] `src/ri/parse/rib.l`: the `ReadArchive` rule's name buffer is sized to `ribleng` instead of `char fileName[256]` (R10, FR-014).
- [X] T024 [US1] `src/ri/parse/rib.y`: `ribParse` creates the filter after opening the input and deletes it before closing; the saved statics gain the filter pointer; `ribAbandonArchives()` deletes the stacked filters; `riberror()` stays silent for the one parse error that follows a reported binary error (R5).
- [X] T025 [US1] Add `parse/ribInputFilter.cpp` to **both** source lists of `src/ri/CMakeLists.txt`: `ri_sources` (which `ribRender` and `ribVector` derive from) and the explicit whitelist `ribOut_sources`, which compiles `rib_generated.cpp`: without the second entry `libRIBOut` and `ribconvert` do not link. Add the Phase 1 test targets to `tests/rib_binary/CMakeLists.txt`.
- [X] T026 [US1] Build with `cpujob 073-p1-build cmake --build build --config Release -j4`; fix warnings (`-Werror`); confirm that `ribRender`, `ribVector`, `ribOut` and `ribpreview` all link.
- [X] T027 [US1] Lift the Phase 1 tests out of the guard and run `cpujob 073-p1-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4 --output-on-failure` until every Phase 1 test and every existing `rib_parse` test is green.
- [X] T028 [US2] `tests/ci/nightly-only.txt`: add `Limits_FullSize` of T013 with its measured time (measure the run first through `cpujob`; the list's format is `test | reason`), so that it is out of the gate from the phase that adds it. **Edits an existing list; shown to the maintainer before it is written.**
- [X] T029 [US2] Build the sanitizer tree, after asking the coordinator: first `df -h /Volumes/Projects` (the volume is short of space; about 5.4 GB were free when this task was written, and a second tree may not fit: report the figure and stop if it does not), then a separate build directory (`build-fuzz`) configured with `-DOPENRENDER_ENABLE_JIT=OFF -DOPENRENDER_073_FUZZ=ON -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` and the matching linker flags, built with `cpujob 073-p1-fuzz-build cmake --build build-fuzz -j2`; run `cpujob 073-p1-fuzz ctest --test-dir build-fuzz -L rib_binary -j2` plus 100,000 fuzz inputs; any crash, leak or unnamed refusal is a failing task, fixed in the filter. Remove the tree's object files when the phase's evidence is written, if space is short.
- [X] T030 [US1] Mutation runs, each reverted: swap the byte order of the single; make a short string one byte too long; read the fraction-byte count from the wrong bits; skip the resync flag; drop the table reset in the `ReadArchive` rule; return the errors from the filter instead of the marker; accept length limit + 1; check the remaining size before the limit; share one namespace for 1-byte and 2-byte tokens; pass `\001` through unchanged in text; make the `ReadArchive` buffer 256 again. Each must fail a named test.
- [X] T031 [US7] Run `cpujob 073-p1-arch ctest --test-dir build -L architecture`; confirm no allowlist or metrics line moved (SC-008).
- [X] T032 [US1] Evidence: write the Phase 1 section of `specs/073-binary-rib/validation.md` (red, green, mutations, fuzz count, the read-speed spot check that Phase 8 repeats).

## Phase 2: Writer: the binary encoder, format and compression, environment, tokens (US3, US4)

**Goal**: `CRibOut` writes Appendix C binary, plain or gzip, chosen by `Option "rib" "format"`, `RIFORMAT`, `"compression"` and `RICOMPRESSION`; what it writes reads back to the same calls; text output is untouched.

**Independent test**: quickstart steps 1 (writer half) and 4.

### Tests first (red)

- [X] T033 [P] [US3] `tests/rib_binary/test_writer_roundtrip.cpp`: for every scene of the corpus (T006) and a scene per request family of `ribOut.cpp`, write binary through `CRibOut`, read it with the Phase 1 reader and compare the call log with the text parse of the same scene (FR-017, FR-020, SC-004); every request that `CRibOut` writes is covered (the test lists them from the `RiXxx` methods and fails on an uncovered one); floats bit for bit, integers exact.
- [X] T034 [P] [US3] `tests/rib_binary/test_writer_policy.cpp`: D3 and `contracts/binary-encoding.md` section 5 byte for byte: an integral scalar is the shortest integer token (0, -1, 127, 128, -129, 32767, 2^31-1, -2^31), 2^31 and above, negative zero and non-finite are singles, never a double; an all-`%g` array is one float array with the shortest length field, an array with an integer is bracket form; requests defined at first use in order and the 257th is an ASCII word; a string of 4 bytes or more is defined at its second use, tokens 1 byte up to 256 entries and then 2 bytes up to 65,536 entries (separate namespaces), no definition when the table is full; tables are fresh per writer (cites `data-model.md` `CRibBinaryEncoder.requestCodes` and `CRibBinaryEncoder.stringTokens`).
- [X] T035 [P] [US3] `tests/rib_binary/test_writer_large.cpp`: a request that formats to more than 1000 bytes (a long string, a 10,000-value array) is written whole in binary and reads back equal (FR-019); the text path's behaviour for the same request is left as it is (GitHub #380 stays open, no assertion about it).
- [X] T036 [P] [US3] `tests/rib_binary/test_writer_special.cpp`: header comments and structure comments stay text; `ArchiveRecord` and the RunProgram `"\n\377"` are raw; an `ArchiveBegin` archive written to a file is binary and is read back by `ReadArchive` (the RIB statement) and by `RiReadArchive` (the API call) (FR-021); a gzip binary file reads back; `.gz`, `.z`, `.Z` names force gzip with the other controls unset; the size of the largest mesh scene in binary is at most 60% of its text (SC-007; recorded, asserted at 60%).
- [X] T037 [P] [US4] `tests/rib_binary/test_controls.cpp`: option over environment over default for format and compression (FR-016, FR-022); unknown environment value is one `CODE_BADTOKEN` warning and the default; unknown option value is an error naming it; the controls are read when a writer is created, a later `Option "rib"` applies to the next writer (D6); `Option "rib"` before `RiBegin` (the `ri.cpp` branch) and inside a writer both work; a RunProgram child inherits the environment (D7); `orender` still reports `Unknown option: "rib"` for the scene's `Option "rib"` (R13: the `else` branch of `CRendererContext::RiOptionV` in `rendererContext.cpp` is not edited).
- [X] T038 [P] [US4] `tests/rib_binary/test_vocabulary.cpp`: `RI_FORMAT` and `RI_ASCIISTYLE` exist in `ri.h`, `riVocabulary.h` and `riTokens.cpp` in step (gotcha 22; `Common_VocabularyConsistency` stays green), `"format"` and `"asciistyle"` are declared string variables.
- [X] T039 [P] [US8] `tests/rib_binary/test_format_list.cpp`: `ribOutFormats.h` is compiled in two translation units, one with `HAVE_ZLIB` defined and one with it undefined: the first lists `gzip` among the compressions, the second lists none; both list `ascii`, `binary`, `indented` and `wide` (FR-028, SC-010; the tree itself always has zlib, so the guarded case is checked at the header).
- [X] T040 [US7] Extend `tests/rib_binary/test_text_unchanged.cpp` (T015): with no option and no variable `CRibOut` writes the T006 bytes for every scene, and `tests/unit/scene_interface/test_writer_text.cpp` and `test_ribout_creationdate.cpp` stay green.
- [X] T041 [US3] Evidence (red): the guarded build and run as in T018 for the Phase 2 tests; record the failing set.
- [X] T041a [US3] GitHub #528 (decided 2026-12-31: fixed here, `Closes #528` on the Phase 2 commit): the helper `writeInlineMismatch` in `src/ri/output/ribOut.cpp`, called at the 26 Attribute and Option fallback sites of `CRibOut::RiAttributeV` and `RiOptionV`: when a parameter's inline type or count differs from the declared one, the statement is written with the inline token through `writePL` (text and binary alike); otherwise the old path runs, so the text is byte-identical wherever the types agree. Test: `RibBinary_WriterPolicy_TypeMismatch` (and the two `four_maxdepth_surface_*_rslo.rib` scenes in the round-trip corpus with no exclusion). The two manifest lines of `tests/rib_binary/baseline/manifest.txt` move from `unstable` to recorded hashes (captured with `baseline_capture`, edited only on those two lines), the comments of `test_text_unchanged.cpp` are updated and its code is not, an FR-027 exception in spec.md and a NEWS.md line. The inline-declared name that is declared nowhere stays as it is: GitHub #544, still open.

### Implementation

- [X] T042 [US4] Add `RI_FORMAT` ("format") and `RI_ASCIISTYLE` ("asciistyle") to the token triple: `src/ri/parse/ri.h`, `src/common/riVocabulary.h`, `src/common/riTokens.cpp` (existing files; gotcha 22). The value `"binary"` reuses `RI_BINARY`.
- [X] T043 [US4] Declare `format` and `asciistyle` as strings: append them at the **end** of the standard declarations in `src/ri/state/declarations.cpp` (so no existing variable's global number moves) and in `CRibOut::declareDefaultVariables` in `src/ri/output/ribOut.cpp` next to `compression`.
- [X] T044 [US3] `src/ri/output/ribOutFormats.h` (new, header-only): the formats (`ascii`, `binary`), compressions (`gzip` under `HAVE_ZLIB`, none otherwise) and styles (`indented`, `wide`) of the build, read by Phase 7 and by T039.
- [X] T045 [US3] `src/ri/output/ribBinaryEncoder.h` and `.cpp`: `CRibBinaryEncoder` per `data-model.md` section 4 (`CRibBinaryEncoder.sink`, `.state`, `.word`, `.string`, `.array`, `.requestCodes` (256), `.stringTokens` (1-byte up to 256, 2-byte up to 65,536), `.seenOnce`), entry points `format`, `raw`, `flush`, `finish`; the directive walk for `%g %d %i %s` only (anything else is `CODE_BUG`); the emission rules of D3. Includes `common/` only (`SceneInterface_RibOutNoCore`).
- [X] T046 [US3] `src/ri/output/ribOut.h` and `ribOut.cpp`: the members `CRibOut.binary` and `CRibOut.encoder` (`data-model.md` section 5, "`CRibOut` new members"); `out()` and `vout()` keep their ASCII bodies untouched behind `if (!binary)` and call the encoder otherwise; a 64 KiB staging buffer written through the existing gzip/`FILE` path; `finish()` in the destructor and before an `ArchiveBegin` switch.
- [X] T047 [US4] `src/ri/output/ribOut.cpp` and `src/ri/parse/ri.cpp`: the control struct of `data-model.md` section 5 (`Writer controls.format`, `.compression`, `.asciistyle`: the tri-states and values of that table) set by `CRibOut::RiOptionV` and by the pre-`RiBegin` branch of `RiOptionV`; `preferCompressedRibOut` kept for existing callers; resolution at writer creation: option, then `RIFORMAT`/`RICOMPRESSION`/`RIASCIISTYLE` read with `osEnvironment`, then default (R13).
- [X] T048 [US3] Add `output/ribBinaryEncoder.cpp` to **both** lists of `src/ri/CMakeLists.txt`: `ri_sources` (it also holds `output/ribOut.cpp`, so `ribRender` and `ribVector` compile the encoder) and `ribOut_sources`; add the Phase 2 test targets.
- [X] T049 [US4] Update the declared-set reference `tests/unit/scene_interface/reference/declared_set.txt`: `variables 127` becomes 129 and the two new rows are appended after the last row; no other row changes (the test that reads it, and `tests/direct/check_doc_paths.cmake`, must stay green). **Edits an existing reference; shown to the maintainer before it is written.**
- [X] T050 [US3] Build (`cpujob 073-p2-build ...`), lift the Phase 2 tests out of the guard, then `cpujob 073-p2-green ctest --test-dir build -L 'rib_binary|rib_parse|scene_interface|common|state' -j4 --output-on-failure` until green.
- [X] T051 [US3] Mutation runs, each reverted: write a double for a non-integral value; skip the negative-zero rule; define a string at its first use; reset no table per writer; drop the 1-byte to 2-byte token switch; let the `out()` binary branch fall into the ASCII body; ignore `RIFORMAT`; read the environment before the option; truncate at 1000 bytes in binary; list `gzip` with `HAVE_ZLIB` undefined. Each must fail a named test.
- [X] T052 [US7] Run `cpujob 073-p2-arch ctest --test-dir build -L architecture` and `-L plugin_abi`; no allowlist line moves.
- [X] T053 [US3] Evidence: Phase 2 section of `validation.md`, including the SC-007 size figures.

## Phase 3: `asciistyle` and `RIASCIISTYLE` (US6); needs Phase 2 (the token, the declarations and the option and environment resolution) and Phase 1 (read-back)

**Goal**: `indented` and `wide` shape text output; with neither, the output is byte-identical to the starting tree.

- [X] T054 [P] [US6] `tests/rib_binary/test_asciistyle.cpp` (red first): `indented` writes one tab per open block for each of `FrameBegin`, `WorldBegin`, `AttributeBegin`, `TransformBegin`, `SolidBegin`, `ObjectBegin`, `MotionBegin`, `ResourceBegin`, `ArchiveBegin` and `IfBegin`, with `Else` and `ElseIf` one level out and `IfEnd` closing; nested depth 5; text with the style unset equals the T006 bytes; `wide` changes nothing (D8); `indented,wide` accepted; a binary writer ignores the style; `RIASCIISTYLE` and the option precedence as T037; an unknown style follows the unknown-value rule; the file reads back to the same call log (FR-023, SC-004).
- [X] T055 [US6] Evidence (red): the guarded build and run as in T018.
- [X] T056 [US6] `src/ri/output/ribOut.h` and `ribOut.cpp`: members `CRibOut.indented`, `CRibOut.blockDepth` and `CRibOut.atLineStart` (`data-model.md` section 5, "`CRibOut` new members"); the begin/end methods move the depth; the line-start test in `out()`'s ASCII branch runs only when the style is on, so the default path is the existing code.
- [X] T057 [US6] Build, lift the guard and run `cpujob 073-p3-green ctest --test-dir build -L 'rib_binary|rib_parse|scene_interface' -j4`; the baseline comparison is green.
- [X] T058 [US6] Mutation runs, each reverted: indent with the style unset; skip `Else`'s outdent; count depth on `*End` before the line is written; make `wide` change a line. Each fails a named test.
- [X] T059 [US6] Run `-L architecture`; Evidence: Phase 3 section of `validation.md`.
- [X] T059a [US6] The baseline capture tool and the byte-class difference (Q1 of the Phase 2 report): find why a second capture on a later tree differs in `baseline/byteclass/array.txt` and `between.txt`, say whether the committed records are right, and fix the tool without changing a committed record (`baseline/README` stays as it is). Done by documenting the limit in the header and the end-of-run note of `tests/rib_binary/baseline_capture.cpp`; the finding is in `validation.md`.

## Phase 4: The `Geometry` statement reads a RIB Entity File with the one reader (US1, FR-011)

**Goal**: `loadAndExecuteNamedGeometry` and the preview's `loadNamedGeometry` read the geometry file whole with the one RIB reader (`ribParseEntity`) and execute it as written, as a RIB Entity File (RISpec 3.2 Appendix D.2); plain, gzip, binary and mixed files work; the line scan, its temporary file and the preview's own messages are gone; the eleven geometry files are converted, and the two test models are renamed and moved out of `geometry/`. (Re-cut when the maintainer chose the entity-file design over the name selection: no skip flag, no muted sink, no edit of `ri.cpp` or of the lexer; `contracts/entity-file.md`.)

**Edits `src/ri/render/rendererContext.cpp`, which is spec 064's area: only the anonymous-namespace helpers of the named-geometry line scan and `loadAndExecuteNamedGeometry`, nothing else in the file. The line numbers of the plan are dropped: locate the code by name on the merged tip.**

- [X] T059b [US6] (found while designing this phase, Phase 3's writer) `src/ri/output/ribOut.cpp`: `RiElseIfV` and `RiElse` close and reopen a level only when `blockDepth > 0`, so an `Else`, `ElseIf` or `IfEnd` with no `IfBegin` before it does not move the indentation of what follows. The case `UnbalancedElse` (`RibBinary_AsciiStyle_UnbalancedElse`) in `tests/rib_binary/test_asciistyle.cpp`, red first.
- [X] T060 [US1] Find the existing tests and scenes that use the `Geometry` statement and record their current results on the merged tip: the 35 tests that render the shipped models (26 `Visual_*`, `Parity_flatshade`, `Parity_flatshade-cells`, `Parity_aov`, `Parity_aov-cells`, `Parity_depthdefault` and `TeapotOrientation_{front,below}_{reyes,raytrace}`), 35 of 35 passing on the unchanged tree, and the list of the 41 scenes of the byte-oracle record that name a shipped model (`tools/geometry-scenes.txt`). The 32 `DeterminismSweep_` entries that use them are left to the converge sweep.
- [X] T061 [P] [US1] `tests/rib_binary/test_geometry_entity.cpp` (red first, renderer side: a `CRendererContext` that records the calls, a recording sink, a child process per case; `geometry_session.h` is the shared part): a geometry file in text, gzip, binary and mixed gives the entity's calls equal to the text one; the block, its identifier and its `Bound` are executed as written; no `Bound` and no hint are not messages; the eight messages of `contracts/entity-file.md` (M1 to M7b) with their texts, codes and outcomes, the warnings once per file and the errors every time; the old wrapper loads with one warning and its pair is not forwarded, an `ObjectBegin`/`ObjectEnd` inside the block is; a file that ends inside its block is closed, so the caller's block is balanced; a stray `AttributeEnd` does not close the caller's block; the circular-include stack and its depth limit of 32 behave as today; "Could not open geometry file"; text numbers are the floats the text says; a geometry file read from inside an entity has tracking of its own and the outer's is intact afterwards.
- [X] T062 [P] [US1] `tests/rib_binary/test_geometry_entity_preview.cpp` (red first): the same through `CRibGeometryContext::loadNamedGeometry` (`orender-wire`'s context, `ribpreview_load`): the forms draw the same vertices, the messages are the Scene Interface's with the renderer's text, and the preview prints nothing of its own.
- [X] T062a [P] [US1] `tests/rib_binary/test_geometry_files.cpp` and the fixture `tests/rib_binary/geometry_original.sha256` (the SHA-256 of each of the eleven files as it was, from git): each of the eleven has one top-level block named by its stem, no wrapper line and no message; putting the wrapper lines back gives the SHA-256 of the original; the old form gives the same calls as the new with one deprecation warning; `geometry/*.rib` (what the install takes) is exactly the nine shipped models (`RibBinary_GeometryFiles_NotInstalled`); `Geometry "test_cube"` and `Geometry "test_object"` load through the renderer from `tests/geometry`.
- [X] T063 [US1] Evidence (red): the guarded build and run as in T018.
- [X] T064 [US1] `src/ri/parse/rib.y` and `rib.h`: `void ribParseEntity(const char *fileName, const char *geometryName)` per `contracts/entity-file.md`: the tracking state (blocks, wrapper, identifier, outside requests, the open-block stack), handed to the parse through a pending pointer that `ribParse` makes current and restores (an ordinary nested parse has none), the wrapper pair and the stray `AttributeEnd` refused, a block left open closed at the end, the eight messages with the once-per-file set. No edit of `ri.cpp` or of the lexer.
- [X] T065 [US1] `src/ri/render/rendererContext.cpp`: replace the line scan, the temporary file and the two helpers `isLineObjectBeginWithName` and `lineStartsWith` in `loadAndExecuteNamedGeometry` with a call to `ribParseEntity`; keep the circular-include stack, the depth limit and "Could not open geometry file". Run `git diff --stat` and record the changed hunks (by function name) in `validation.md` for spec 064.
- [X] T066 [US1] `src/preview/libribpreview/ribGeometryContext.cpp` `loadNamedGeometry`: the same replacement, with the preview's own `fprintf` messages removed.
- [X] T066a [US1] Convert the eleven files by deleting only their `ObjectBegin` and `ObjectEnd` lines; `git mv geometry/test_geometry.rib tests/geometry/test_cube.rib` and `git mv geometry/test_object.rib tests/geometry/test_object.rib` (so the install glob `geometry/*.rib` takes nine files). The install proof (a `DESTDIR` install, never `--prefix`) is in `validation.md`.
- [X] T067 [US1] Build; lift the guard; run `cpujob 073-p4-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4`, the 35 tests of T060 by name, the preview's tests and `tools/oracle.py --check base` over the 41 scenes of `tools/geometry-scenes.txt` (zero differences); all green with no reference moved.
- [X] T068 [US1] Mutation runs, each reverted: forward the wrapper pair; do not give a nested parse tracking of its own; drop the identifier comparison; do not close a block left open; say a warning at every load instead of once per file. Each fails a named test.
- [X] T069 [US1] Run `-L architecture`; Evidence: Phase 4 section of `validation.md`, the docs of the statement (`DEVNOTES_DETAILS/GEOMETRY_STATEMENT.md`, `man/orender-wire.1`, the Geometry row of `DEVNOTES.md`); the spec's `NEWS.md` entry and the guide sections stay in T106 and T109.

## Phase 5: `ribconvert` and the visual-scene conversion test (US5)

**Goal**: a new program converts between forms through the Scene Interface alone (FR-024, FR-025, D12, D13); every visual scene converted to binary renders as its text form (SC-002).

- [ ] T070 [P] [US5] `tests/rib_binary/test_ribconvert.cmake` (red first; a script run through `add_test`): text to binary to text equals the call log of the original (SC-004); binary to binary a second time is byte-identical to the first output; `-z`/`--gzip` and `-o`/`--output` (also `--output=file`) with a `.gz` name; `-a`/`--ascii`, `-b`/`--binary`, `RIFORMAT` and `RICOMPRESSION` precedence of D13; combined short options (`-bz`) and `--` before a name that starts with a dash; `--ascii --binary` together is a usage error; no style flag exists (`--style` is a usage error) and `RIASCIISTYLE` is honoured; several inputs make one stream in order; no input and `-` read standard input; no `-o` and `-o -` write standard output; `ReadArchive` is expanded; `IfBegin`, `ElseIf`, `Else`, `IfEnd` written through unevaluated; a `Procedural` is the writer's error naming the request (GitHub #496) and the rest still converts; plain `#` comments dropped, `#!` and `ArchiveRecord` kept (D12); an `ORENDERHOME` holding an `.orenderrc` with an `Option` does not appear in the output (no `.orenderrc`); exit status 0, 1 for a usage error and 255 for a reported error.
- [ ] T071 [P] [US5] `tests/rib_binary/test_ribconvert_help.cmake` (red first): `ribconvert -h` and `ribconvert --help` print the table of `contracts/ribconvert.md` and exit 0; `man/ribconvert.1` names every option of the help (short and long) and every exit status of `src/orender/exitStatus.h`'s table; a `_Mutation` run changes one option in a copy of the man page and must fail (the pattern of `MachineInterface_DocPaths`).
- [ ] T072 [P] [US5] `tests/rib_binary/test_ribconvert_deps.cmake` (red first): the program's link line and its loaded libraries are `libRIBOut` (or `ribOut`), `libRIBCommon` and the system libraries only, no renderer-core, shading, geometry or hider image (FR-025).
- [ ] T073 [P] [US5] `tests/rib_binary/test_visual_binary.cmake` (red first; SC-002; listed nightly-only by T080): for every scene of `tests/visual` (the scene list the `visual` label registers, read from the same source), convert the RIB with `ribconvert --binary`, render the binary file and the text file with the same hider, format and `ORENDERHOME` settings as the visual test, and compare the two images with `-L visual`'s own metric (the 8x8 block-average diff) at that test's own threshold; on reyes, zbuffer and raytrace where the scene runs on them. One test registration per scene, named `RibBinary_Visual_<scene>`; a mixed text-and-binary scene is one more case.
- [ ] T074 [US5] Evidence (red): the guarded build and run as in T018.
- [ ] T075 [US5] `src/ri/output/ribOut.cpp`: `RiRegisterBackEnd("ribout", factory)` (argument: the output name, or null for standard output) in the writer's own translation unit, next to the existing writer-factory registration (gotcha 31: keep it in the unit a consumer references).
- [ ] T076 [US5] `src/ribconvert/main.cpp` and `src/ribconvert/CMakeLists.txt` (new; model: `src/otexmake/CMakeLists.txt`): the command line of D13 parsed with `getopt_long` (short `abzo:h`, long `ascii`, `binary`, `gzip`, `output`, `help`; the help names the constitution IV conventions), `globalArena.init()`, `RiOption("rib", ...)` before `RiBeginBackEnd("ribout", ...)`, one `ribParse` per input in order, an error-counting handler, `RiEndBackEnd`, exit status from `src/orender/exitStatus.h` (header only). Links `ribOut` and `openrendercommon` only.
- [ ] T077 [US5] Add `add_subdirectory(ribconvert)` to `src/CMakeLists.txt` (existing file, one line).
- [ ] T078 [P] [US5] `man/ribconvert.1` (new; installed by the existing man glob): synopsis with the short and long options, inputs and output, what is kept and dropped (D12), `RIFORMAT`, `RICOMPRESSION`, `RIASCIISTYLE`, exit status, the `Procedural` limit (GitHub #496), see also.
- [ ] T079 [US5] `tests/architecture/domain-map.txt`: add `prefix  src/ribconvert/  Consumer` (existing file, one line, as `src/otexmake/` has). **Edits an existing reference; shown to the maintainer before it is written.**
- [ ] T080 [US5] `tests/ci/nightly-only.txt`: add the `RibBinary_Visual_*` tests of T073, each with its measured time and the reason (the list's format is `test | reason`; measure the run first through `cpujob`). **Edits an existing list; shown to the maintainer before it is written.**
- [ ] T081 [US5] Build; lift the guard; `cpujob 073-p5-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4` and the T073 set once with `-j2`; run `-L architecture` (the new directory classifies, no allowlist line moves).
- [ ] T082 [US5] Mutation runs, each reverted: start through `RiBegin` (reads the `.orenderrc`); evaluate `IfBegin`; keep `#` comments; exit 0 after an error; link `ribRender`; accept `--ascii --binary` together; leave a visual scene's `Display` name out of the conversion. Each fails a named test.
- [ ] T083 [US5] Evidence: Phase 5 section of `validation.md`.

## Phase 6: Python and Lua bindings (US4, FR-026)

**Goal**: both bindings take the output controls and write binary themselves, byte-identical to each other; with no control they write what they write today.

- [ ] T084 [P] [US4] `tests/rib_binary/test_bindings_binary.cmake` (red first; Python and Lua registered only where the interpreter is found, as `tests/bindings/CMakeLists.txt` does): one shared call list run by both bindings with `format` binary gives byte-identical files (the `##CreationDate` line aside, SC-009); the file reads back, through `ribconvert --ascii`, to the same call log as the binding's text output; the encoding policy of D3 holds (the policy vectors of T034 applied to the bindings' output).
- [ ] T085 [P] [US4] `tests/rib_binary/test_bindings_controls.cmake` (red first): `Begin` resolves the stored `Option("rib", ...)`, then `RIFORMAT`, `RICOMPRESSION`, `RIASCIISTYLE`, then the default; the three controls are not written into the file; binary streams are opened in binary mode (a binary file with a 0x0a byte and a 0x1a byte is intact); Python gzip through its `gzip` module reads back; Lua with gzip asked for gives one warning and an uncompressed file; Lua with `string.pack` removed and `format "binary"` gives one warning and a text file (Q4); with `asciistyle` unset both keep the two-space indent, once set `indented` is tabs (FR-026).
- [ ] T086 [US4] Evidence (red): the guarded build and run as in T018, plus `-L bindings`; `Bindings_FirstScene_*` green on the unmodified bindings.
- [ ] T087 [P] [US4] `src/python/prman.py`: an encoder class beside the text writer implementing D3 over each call's values; `Begin` resolves the controls; binary output through `sys.stdout.buffer`, `open(name, "wb")` and `gzip.open`; the text path untouched.
- [ ] T088 [P] [US4] `src/lua/prman.lua`: the same with `string.pack`, `io.open(name, "wb")` and the pipe opened as the text path opens it (binary mode), the one-warning fallbacks for gzip and for Lua older than 5.3; the text path untouched.
- [ ] T089 [P] [US4] `docs/RI_API.md`: document the controls in the hand-written part only; run `Docs_RiApiTable` and edit its generated parts only if the check reports a difference from the source (it reads the call table, which does not change). **Edits an existing document read by an existing test only if that check says so; shown to the maintainer.**
- [ ] T090 [US4] Lift the guard; run `cpujob 073-p6-green ctest --test-dir build -L 'rib_binary|bindings' -j4`; `Bindings_FirstScene_Python`, `_Lua`, `_RenderRib` and `Docs_RiApiTable` green with no reference changed.
- [ ] T091 [US4] Mutation runs, each reverted: write a double in Python; use a different token order in Lua; open the output in text mode; write `Option("rib")` into the file; read the environment before the stored option. Each fails a named test.
- [ ] T092 [US4] Evidence: Phase 6 section of `validation.md`.

## Phase 7: The capability report's `rib` object, schema 1.1.0 (US8)

**Goal**: `orender --capabilities` reports the RIB formats, compressions and styles; only the capability report's schema number moves, additively (D10, FR-028).

**Precondition**: #405 is merged (PR #497) and master has moved again (#499 is PR #514). The line numbers and wording the plan quoted are dropped. After the coordinator's pre-implement merge of master, re-read `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`, `capabilities.schema.json`, `src/orender/capabilityReport.cpp`, `tests/machine_interface/test_capabilities_cli.cmake` and `test_doc_paths.cpp` as they then stand, and write against them.

- [ ] T093 [US8] Re-read the five files named in the precondition on the merged tip and record in `validation.md` what each says about schema numbers, so the edits below are written against the files as they stand.
- [ ] T094 [P] [US8] Update the tests that pin the capability report, red first: `tests/machine_interface/test_capabilities_cli.cmake` (the `schema` pin `"1.0.0"` becomes `"1.1.0"` for the capability report only; add the `rib` object checks and the text line `RIB: formats ascii binary; compressions gzip; ascii styles indented wide`), `tests/machine_interface/test_capabilities.cpp` (the `rib` object equals `ribOutFormats.h`), `tests/machine_interface/test_doc_paths.cpp` (the check of the schema versions: capabilities 1.1.0, events and `sloinfo` as the merged guide states them, one number per tool). **Edits three existing tests; shown to the maintainer before they are written.**
- [ ] T095 [P] [US8] Update `tests/machine_interface/schema_instances/capabilities.json` (the valid instance: `"schema": "1.1.0"`, add a `rib` object) and confirm `MachineInterface_SchemaMutation` renames `rib` and each of its three members in turn and every copy is refused (extend the case list only if it is not derived from the schema's `required`). **Edits an existing fixture; shown to the maintainer.**
- [ ] T096 [US8] Evidence (red): `cpujob 073-p7-red ctest --test-dir build -L '^machine_interface$'`; record the failing set.
- [ ] T097 [US8] `src/ri/render/capabilities.h` and `capabilities.cpp`: `SCapabilityRib` per `data-model.md` section 6 (`SCapabilityRib.formats`, `SCapabilityRib.compressions`, `SCapabilityRib.asciiStyles`, copied from `ribOutFormats.h`); `src/orender/capabilityReport.cpp`: write the required `rib` object and the `RIB:` text line, and the `"1.1.0"` string for the capability report; `--events` and `sloinfo` untouched. (Spec 064 does not edit these files; the integrator "2.2.0" shows without an edit.)
- [ ] T098 [US8] `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json`: title "orender --capabilities --json 1.1.0", `schema` const 1.1.0, `rib` added to `required` with its three required members and no additional properties (contracts/capabilities-rib.md). **Edits an existing schema; shown to the maintainer before it is written.**
- [ ] T099 [US8] `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`: the version statement lists each output with its number as the merged guide has it, document the `rib` object, and say that the capability report is at 1.1.0 while the event stream stays at 1.0.0. **Edits an existing guide read by `MachineInterface_DocPaths`; shown to the maintainer.**
- [ ] T100 [US8] `man/orender.1`: one sentence on the `rib` block of `--capabilities` only if `MachineInterface_DocPaths` requires it; otherwise untouched.
- [ ] T101 [US8] Build; lift the guard; `cpujob 073-p7-green ctest --test-dir build -L '^machine_interface$' -j4 --output-on-failure` green, including the `_Mutation` run of `MachineInterface_DocPaths`; `-L architecture`.
- [ ] T102 [US8] Mutation runs, each reverted: omit `rib` from the report; rename `asciiStyles`; leave the schema at 1.0.0; list `gzip` with `HAVE_ZLIB` undefined (T039). Each fails a named test.
- [ ] T103 [US8] Evidence: Phase 7 section of `validation.md`.

## Phase 8: Close: fuzz, speed, documents, the three things outside the gate

**Goal**: converge-ready: the documents say what the code does, the three runs that the gate leaves out are done on macOS and on the Linux validation host.

- [ ] T104 Measure the ASCII read speed: the largest text scene of the corpus parsed 20 times with the starting tree's parser (the merged tip's build kept aside) and 20 times with this tree's, medians recorded in `validation.md` (informational, never pass or fail on a number; if the new median is more than noise worse, report it).
- [ ] T105 Full fuzz run on the sanitizer tree of T029 (check `df -h /Volumes/Projects` first): `OPENRENDER_073_FUZZ=ON`, one million inputs through `cpujob 073-p8-fuzz ... -j2`; every refusal named once, no crash, no leak, peak memory under the cap; the counts recorded (SC-005).
- [ ] T106 [P] `DEVNOTES_DETAILS/RIB_GUIDE.md`: the binary form (forms, errors, limits, the token namespaces), the output controls, `asciistyle`, `ribconvert` (the POSIX and long options), the entity-file reader, the bindings; the facts a test needs a document to state go to `docs/constraints/073-binary-rib.txt` (`key: value` lines, `docs/constraints/README.md`: the limits 2^26, the 256, 256 and 65,536 table sizes, the schema number 1.1.0, the error names).
- [ ] T107 [P] `tests/rib_binary/check_doc_paths.cmake` (`RibBinary_DocPaths` and its `_Mutation` run): `RIB_GUIDE.md` and `man/ribconvert.1` against `docs/constraints/073-binary-rib.txt`, the headers and `contracts/`, never `specs/`, the site or a release file (constitution VII); the mutation changes one fact in a copy and must fail.
- [ ] T108 [P] `docs/RI_API.md` and `DEVNOTES_DETAILS/BINDINGS_GUIDE.md`: the binding controls and the Lua 5.3 note (Q4).
- [ ] T109 [P] `NEWS.md` and `DEVNOTES.md`: the spec's entry (never `ChangeLog.md`); `CLAUDE.md`: a gotcha for the binary RIB reader and writer (the filter, the markers `\001` and `\002`, per-file tables, the `rib_binary` label, `ribconvert`), kept to the length of its neighbours. The coordinator announces the `CLAUDE.md` edit to the other sessions and raises the version marker at the completion PR; this task does neither.
- [ ] T110 Registry: move nothing to Resolved unless an entry of `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` is closed by this spec (none is expected; state that in `validation.md`).
- [ ] T111 The converge-end runs, on macOS and on the Linux validation host, each through `cpujob`: the tests named in `tests/ci/nightly-only.txt` (`Limits_FullSize` and the `RibBinary_Visual_*` tests included); `cpujob 073-p8-sweep ctest --test-dir build -L '^determinism-sweep$' -j2`; `tools/oracle.py --spec specs/073-binary-rib` against the T007 records (every text scene unchanged).
- [ ] T112 Final phase check: `-L architecture`, `-L rib_binary`, `-L rib_parse`, `-L '^machine_interface$'`, `-L bindings`; the final converge commit carries `Closes #476` (the spec's own issue, "Spec 073"); the PR body lists #476 and every other issue this spec closes (none is expected; GitHub #496 stays open).
- [ ] T113 Evidence: the closing section of `validation.md` (SC-001 to SC-010 each with the test that shows it).

## Dependencies and order

- Phase 0 before everything. Phase 1 before 2, 4 and 5 (the round trip reads what the writer wrote; the converter and the entity-file reader use the reader). Phase 2 before 3, 5, 6 and 7 (the token, the declarations and the controls). Once Phase 2 is done, Phases 3, 6 and 7 do not depend on one another. Phase 8 last.
- Inside each phase: the red tests, then the implementation in the order written, then build, green, mutation, architecture, evidence.
- Parallel `[P]` tasks touch different files: the test files of a phase, `prman.py` against `prman.lua`, the documents of Phase 8.

## Parallel examples

- Phase 1 tests: T009, T010, T011, T012, T013, T014, T015 and T016 are different files and run in parallel; T017 follows T005.
- Phase 2 tests: T033, T034, T035, T036, T037, T038 and T039 in parallel.
- Phase 5 tests: T070, T071, T072 and T073 in parallel; T078 beside T076.
- Phase 6: T087, T088 and T089 in parallel.

## Implementation strategy

MVP is Phase 0 and Phase 1 (US1, US2, US7): any binary scene renders and views, hostile input is survived, text is untouched. Phase 2 adds the writer (US3, US4), then the increments of Phases 3 to 7 (Phase 3 after Phase 2; 6 and 7 in any order); each phase is pushed and green on CI before the next starts.

## Requirement coverage

| Requirement | Tasks |
|---|---|
| FR-001 | T009, T010, T019, T021 |
| FR-002, FR-003 | T010, T015 |
| FR-004, FR-005 | T009, T019 |
| FR-006 | T010, T022 |
| FR-007 | T009, T014 |
| FR-008 | T014, T022 |
| FR-009 | T011, T020 |
| FR-010 | T010, T019 |
| FR-011 | T060, T061, T062, T064, T065, T066 |
| FR-012, FR-013 | T012, T019, T021, T024 |
| FR-014 | T013, T028, T016, T023, T019 |
| FR-015 | T005, T017, T029, T105 |
| FR-016, FR-017 | T033, T036, T037, T042, T047 |
| FR-018, FR-019 | T034, T035, T036, T045, T046 |
| FR-020 | T033 |
| FR-021 | T036 |
| FR-022 | T037, T047 |
| FR-023 | T054, T056 |
| FR-024 | T070, T071, T075, T076, T078 |
| FR-025 | T072, T076 |
| FR-026 | T084, T085, T087, T088 |
| FR-027 | T006, T015, T040, T007, T111 |
| FR-028 | T039, T044, T094, T097, T098, T099 |
| FR-029 | T106, T107, T108, T089, T078, T109 (the site row is the documentation session's, from the coordinator's landing notice) |
| SC-001 | T009, T012 |
| SC-002 | T073, T080 |
| SC-003 | T011 |
| SC-004 | T033, T070, T054 |
| SC-005 | T011, T017, T105 |
| SC-006 | T015, T007, T111 |
| SC-007 | T036 |
| SC-008 | T031, T052, T059, T069, T081, T101, T112 |
| SC-009 | T084 |
| SC-010 | T039, T097, T094 |

## Existing tests, references, lists and schemas these tasks edit (each shown to the maintainer before it is written)

| Task | File | Change |
|---|---|---|
| T001 | `tests/CMakeLists.txt` | one `add_subdirectory(rib_binary)` line |
| T025, T048 | `src/ri/CMakeLists.txt` | new sources in `ri_sources` and `ribOut_sources` (build file, not a test) |
| T049 | `tests/unit/scene_interface/reference/declared_set.txt` | `variables 127` to 129, two rows appended at the end |
| T077 | `src/CMakeLists.txt` | one `add_subdirectory(ribconvert)` line |
| T079 | `tests/architecture/domain-map.txt` | one `prefix  src/ribconvert/  Consumer` line |
| T028, T080 | `tests/ci/nightly-only.txt` | `Limits_FullSize` (Phase 1) and the `RibBinary_Visual_*` tests (Phase 5), with measured times |
| T089 | `docs/RI_API.md` | hand-written part; generated parts only if `Docs_RiApiTable` asks |
| T094 | `tests/machine_interface/test_capabilities_cli.cmake`, `test_capabilities.cpp`, `test_doc_paths.cpp` | capability schema `"1.0.0"` to `"1.1.0"`, the `rib` object and its text line, the per-tool version check |
| T095 | `tests/machine_interface/schema_instances/capabilities.json` | `"1.1.0"` and a `rib` object |
| T098 | `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json` | title, `schema`, `rib` required |
| T099 | `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` | version statement and `rib` object |
| T108, T109, T106 | `docs/RI_API.md`, `DEVNOTES_DETAILS/BINDINGS_GUIDE.md`, `RIB_GUIDE.md`, `NEWS.md`, `DEVNOTES.md`, `CLAUDE.md` | documentation (no test reads a release file) |

`.specify/feature.json` is rewritten by every spec branch (keep the later spec's value on merge). No threshold is widened, no test is disabled and no image reference is re-captured.
