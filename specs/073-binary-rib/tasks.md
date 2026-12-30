---
description: "Task list for spec 073, binary RIB read and written"
---

# Tasks: Binary RIB, Read and Written (RISpec Appendix C Encoding)

**Input**: `specs/073-binary-rib/` (spec.md, plan.md, research.md, data-model.md, contracts/, quickstart.md)

**Organisation**: one section per phase of plan.md (Phase 0 to Phase 8), in the plan's order, as the maintainer asked; every task carries the user story it serves (`[US1]` to `[US8]`) when it serves one. Within a phase the tests come first and are red before any product code is written (constitution III); each phase ends with its green run, a mutation run and `-L architecture`. Format: `- [ ] Tnnn [P] [USn] what, in which file`. `[P]` means a different file with no dependency on an unfinished task.

**Rules for every phase** (CLAUDE.md "Spec-kit agent rules"):

- Every build and test goes through `~/.claude/bin/cpujob <label> <command>` (`-j4`; sweeps `-j2`). Ask the coordinator before the first one of a session. Never run a test binary directly.
- Per phase, on macOS: the build; the phase's own labels with red/green and mutation evidence; `ctest --test-dir build -L architecture`. The everyday suite and Linux are not run per phase: CI (`master-gate`) validates each pushed phase and the next starts only when it is green.
- No task depends on the merge to master. No threshold is widened and no test is disabled to get green. A reference or schema that an existing test reads is changed only where a task below says so, one by one, and the report names it (list at the end of this file).
- Never write the Linux validation host's name, address or user in a tracked file.
- Run clang-format on an edited file only if it was clean before.

**Evidence lines.** Each phase has an *Evidence* task that records, in `specs/073-binary-rib/validation.md`: the red run (test names failing before the code), the green run, and each mutation (a one-line change to the product, the test that fails, the revert).

## Phase 0: Test infrastructure first, and the starting tree's baselines (all stories)

**Note for the maintainer**: the coordinator merges master into the branch before implement starts. Phase 0 begins on that merged tip, and every baseline below is captured on it with no `src/` edit of spec 073 yet.

**Goal**: a `rib_binary` label, an encoder written independently of the product's, a call-log double, the fuzz harness skeleton and the text baselines that FR-027 compares with. Everything new is red or unregistered-until-needed; nothing in `src/` changes.

- [ ] T001 Create `tests/rib_binary/CMakeLists.txt` (label `rib_binary`, `ORENDERHOME` and `SHADERS` set as `tests/unit/rib_parse/CMakeLists.txt` does) and add `add_subdirectory(rib_binary)` in `tests/CMakeLists.txt` (existing file, one line).
- [ ] T002 [P] Write `tests/rib_binary/vector_encoder.h`: a test-only Table C.1 encoder written from `contracts/binary-encoding.md` section 1 and RISpec 3.2 Appendix C, including none of the product's headers. One named function per form and width (numbers 0200 to 0217, short and long strings with 1 to 4 length bytes, single, double, encoded request, float arrays with 1 to 4 length bytes, request and string-token definitions with 1 and 2 byte tokens, token use, the 0377 marker) and a `rawBytes()` escape for malformed streams.
- [ ] T003 [P] Write `tests/rib_binary/test_vector_encoder_selftest.cpp`: the encoder against hand-computed bytes (at least one vector per row of the form table and each boundary: 0 and -1 as 1 byte, 127/128 and -128/-129 widths, 2^31, a fixed-point 1.5, a 15 and a 16 byte string, array lengths 255/256 and 65535/65536). Red until T001 registers it; green with no product code.
- [ ] T004 [P] Write `tests/rib_binary/call_log.h`: a `CRiInterface` double that records every call (name, then each argument; floats as their 32-bit pattern, strings byte for byte, token-value lists in order) as one text line, so two parses are equal when their logs are equal (`data-model.md` section 8). Reuse the helpers of `tests/unit/scene_interface/scene_interface_testing.h` where they fit.
- [ ] T005 [P] Write `tests/rib_binary/fuzz_rib.cpp` (skeleton): feeds a byte buffer to `ribParse` through a temporary file, with a memory cap and a time cap, and checks only that the process survives; the mutators and the vector seeds are added in Phase 1. Register it behind `-DOPENRENDER_073_FUZZ=ON` (off by default, run on a sanitizer build with `-j2`).
- [ ] T006 [US7] Capture the text baselines on the merged tip, before any 073 source edit: for every scene of `examples/rib/` and of the text corpus the byte oracle uses, the call log of its parse (T004) and the bytes `CRibOut` writes for it, into `tests/rib_binary/baseline/` (recorded files, one per scene, with the capture command in a README line). These are new files, never regenerated afterwards.
- [ ] T007 [US7] Capture the byte oracle's starting-tree records for the spec: `tools/oracle.py --spec specs/073-binary-rib` (records in `specs/073-binary-rib/oracle/`, shared script, no edit of it), through `cpujob`.
- [ ] T008 Evidence: run `cpujob 073-p0 ctest --test-dir build -L rib_binary`; record the self-test green and every other `rib_binary` test absent or red; run `-L architecture` (unchanged).

## Phase 1: Reader: the input filter, the scanner rules, errors, limits, `ReadArchive` (US1, US2, US7)

**Goal**: `YY_INPUT` goes through a per-file `CRibInputFilter`; Table C.1 decodes to the values of FR-004 for plain, gzip, standard-input and descriptor streams in any chunking; Table C.2's four errors are reported once each and resynchronise; the limits hold; a text file reads exactly as before.

**Independent test**: render `/tmp` binary scene from the quickstart step 2 and run the Phase 1 labels green.

### Tests first (red)

- [ ] T009 [P] [US1] `tests/rib_binary/test_values.cpp`: for every form and width of the vector encoder, the call log of the binary scene equals the call log of the same scene in text (FR-001, FR-004, SC-001): integers and fixed-point exact, a single bit for bit, a double narrowed to float exactly as `atof`'s text, float arrays equal to text `[ ... ]`, strings with every byte value except NUL, NaN and both infinities delivered as they are (Q2), a negative zero. Cites `data-model.md` `CRibInputFilter.out` and `contracts/binary-encoding.md` section 2.
- [ ] T010 [P] [US1] `tests/rib_binary/test_mixed.cpp`: text and binary in one file (FR-002), plain and gzip (FR-003), a file named by `-`, a `|N` descriptor and a pipe; a RunProgram-style stream ending with the `0377` marker (FR-007) ends the parse where the text form does; `ReadArchive` of a text file from a binary file and of a binary file from a text file, and a binary `ReadArchive` request with its string (FR-006).
- [ ] T011 [P] [US1] `tests/rib_binary/test_chunks.cpp`: the same scenes at input chunk sizes 1, 2, 3, 7 and 4096 through the seam `ribSetInputChunkLimit` (T020), and gzip streams flushed after every byte; the call log equals the unchunked one (FR-009, SC-003). Truncating a valid stream at every byte offset is `protocolbotch` or a clean end, never a crash or a hang (SC-004).
- [ ] T012 [P] [US2] `tests/rib_binary/test_errors.cpp`: the four names of Table C.2 each produced by a named vector (`badtoken`: every reserved first byte; `badripcode`: an undefined code and a malformed request name; `badstringtoken`; `protocolbotch`: truncation inside each form and a malformed definition); one message per error with the name, the file and the byte offset (FR-012); the codes `CODE_BADTOKEN`, `CODE_SYNTAX`, `CODE_LIMIT` (D4); no new `RIE_` value; the next request after each error parses and the dropped statement reached no interface call (FR-013); `ErrorHandler "abort"` stops at the first one; an embedded NUL truncates the string with one warning (D5).
- [ ] T013 [P] [US2] `tests/rib_binary/test_limits.cpp`: a string of 2^26 bytes parses and 2^26+1 is `CODE_LIMIT`; an array of 2^26 elements parses (generated, not stored) and 2^26+1 is `CODE_LIMIT`; a claimed 2^32 bytes in a file of 20 bytes is refused at once as `protocolbotch` (FR-014, D11, Q3); the peak allocation of a claim of 64 MiB over a 20-byte stream stays under 1 MiB. Constants named in one header (T017).
- [ ] T014 [P] [US1] `tests/rib_binary/test_tables.cpp`: request and string-token definitions are per file (FR-008, D1): an included archive starts empty and does not disturb the includer's table, the same code means different requests in two files, a second `ribParse` in one process starts empty, redefinition of a code or token replaces it, a definition after use is accepted, 256 codes and 65,536 tokens are the caps (cites `data-model.md` `CRibInputFilter.requests` and `CRibInputFilter.strings`).
- [ ] T015 [P] [US7] `tests/rib_binary/test_text_unchanged.cpp`: every scene of the T006 baseline parses to its recorded call log; a generated file holding every byte value 0x00 to 0xff in each position class (between tokens, in a string, in a comment, after a backslash, in an array) gives the same scanner result as the starting tree's recorded one, a raw `\001` or `\002` outside a string or comment is still `RIB_UNKNOWN_CHARACTER` with the text of GitHub #373 (R6); `RibParse_*`, `RibStringEscapes_*` and `RibLexer_NoEchoToStdout` unchanged.
- [ ] T016 [P] [US2] `tests/rib_binary/test_readarchive_name.cpp`: a `ReadArchive` name of 255, 256, 257 and 4096 bytes never overflows (FR-014); built with AddressSanitizer in the fuzz tree and run in the ordinary tree as a survival check.
- [ ] T017 [US2] Extend `tests/rib_binary/fuzz_rib.cpp` (T005): seeds from every vector, byte flips, truncations, length-field mutations and random streams; each input must end with every refusal named exactly once. Registered only with `OPENRENDER_073_FUZZ`.
- [ ] T018 Evidence (red): build the tests and run `cpujob 073-p1-red ctest --test-dir build -L rib_binary`; record which fail and that `rib_parse` and the T015 baseline are green on the unmodified product.

### Implementation

- [ ] T019 [US1] `src/ri/parse/ribInputFilter.h` and `.cpp`: `CRibInputFilter` per `data-model.md` section 1 (`CRibInputFilter.source`, `.sourceSize`, `.offset`, `.requests` 256, `.strings` 65,536, `.errors`, `.text` states, `.resync`): pull decoding with its own 64 KiB buffer and blocking refill, ASCII pass-through that tracks only string and comment state, marker `\001`+8 hex digits for numbers (R2), quoted strings through `ribEncodeString` (R3), arrays streamed lazily (R4), `0377` passed through, reserved bytes `badtoken`, request names 1 to 40 letters, NUL truncation, resync rules (R5, R6). Includes `common/` only (`SceneInterface_NoCoreInclude`).
- [ ] T020 [US1] Declare in `src/ri/parse/rib.h`: `ribSetInputChunkLimit(size_t)` (test seam, 0 in production) read by the filter, and the named limit constants `kRibMaxStringBytes` (2^26) and `kRibMaxArrayElements` (2^26) in `ribInputFilter.h`. Cites `data-model.md` `CRibInputFilter.in[]`.
- [ ] T021 [US1] `src/ri/parse/rib.l`: `YY_INPUT` reads through the current filter in builds with and without `HAVE_ZLIB` (keeping the spec 067 `CInterruptibleRead` scope and cancel rules); add the rules `\001[0-9a-f]{8}` (sets `yylval->real` from the bits, returns `RIB_FLOAT`) and `\002` (pops one `SRibFilterError`, reports it with the file and offset, sets `ribErrorReported`, returns `RIB_UNKNOWN_CHARACTER`); keep the catch-all rule (`RibLexer_NoEchoToStdout`).
- [ ] T022 [US1] `src/ri/parse/rib.l` file stack: `TRibFile` gains the filter pointer; the `ReadArchive` rule creates one for the archive, the `<<EOF>>` and `\377` rules delete it and restore the includer's (FR-006, FR-008).
- [ ] T023 [US2] `src/ri/parse/rib.l`: the `ReadArchive` rule's name buffer is sized to `ribleng` instead of `char fileName[256]` (R10, FR-014).
- [ ] T024 [US1] `src/ri/parse/rib.y`: `ribParse` creates the filter after opening the input and deletes it before closing; the saved statics gain the filter pointer; `ribAbandonArchives()` deletes the stacked filters; `riberror()` stays silent for the one parse error that follows a reported binary error (R5).
- [ ] T025 Add `ribInputFilter.cpp` to the parser sources in `src/ri/CMakeLists.txt` (existing file; the list that `ri_sources` reads) and its test targets to `tests/rib_binary/CMakeLists.txt`.
- [ ] T026 Build with `cpujob 073-p1-build cmake --build build --config Release -j4`; fix warnings (`-Werror`).
- [ ] T027 [US1] Run `cpujob 073-p1-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4 --output-on-failure` until every Phase 1 test and every existing `rib_parse` test is green.
- [ ] T028 [US2] Build the fuzz tree (AddressSanitizer and UndefinedBehaviorSanitizer, a separate build directory) and run `cpujob 073-p1-fuzz ctest --test-dir build-fuzz -L rib_binary -j2` plus 100,000 fuzz inputs; any crash, leak or unnamed refusal is a failing task, fixed in the filter.
- [ ] T029 Mutation runs, each reverted: swap the byte order of the single; make a short string one byte too long; read the fraction-byte count from the wrong bits; skip the resync flag; drop the table reset in the `ReadArchive` rule; return the errors from the filter instead of the marker; accept length 2^26+1; pass `\001` through unchanged in text; make the `ReadArchive` buffer 256 again. Each must fail a named test.
- [ ] T030 [US7] Run `cpujob 073-p1-arch ctest --test-dir build -L architecture`; confirm no allowlist or metrics line moved (SC-008).
- [ ] T031 Evidence: write the Phase 1 section of `specs/073-binary-rib/validation.md` (red, green, mutations, fuzz count, the read-speed spot check that Phase 8 repeats).

## Phase 2: Writer: the binary encoder, format and compression, environment, tokens (US3, US4)

**Goal**: `CRibOut` writes Appendix C binary, plain or gzip, chosen by `Option "rib" "format"`, `RIFORMAT`, `"compression"` and `RICOMPRESSION`; what it writes reads back to the same calls; text output is untouched.

**Independent test**: quickstart steps 1 (writer half) and 4.

### Tests first (red)

- [ ] T032 [P] [US3] `tests/rib_binary/test_writer_roundtrip.cpp`: for every scene of the corpus (T006) and a scene per request family of `ribOut.cpp`, write binary through `CRibOut`, read it with the Phase 1 reader and compare the call log with the text parse of the same scene (FR-017, FR-020); every request that `CRibOut` writes is covered (the test lists them from the `RiXxx` methods and fails on an uncovered one); floats bit for bit, integers exact.
- [ ] T033 [P] [US3] `tests/rib_binary/test_writer_policy.cpp`: D3 and `contracts/binary-encoding.md` section 5 byte for byte: an integral scalar is the shortest integer token (0, -1, 127, 128, -129, 32767, 2^31-1, 2^31, -2^31), negative zero and non-finite are singles, never a double; an all-`%g` array is one float array with the shortest length field, an array with an integer is bracket form; requests defined at first use in order and the 257th is an ASCII word; a string of 4 bytes or more is defined at its second use, tokens 1 byte up to 256 entries then 2 bytes, no definition when the table is full (65,536); tables are fresh per writer (cites `data-model.md` `CRibBinaryEncoder.requestCodes` and `CRibBinaryEncoder.stringTokens`).
- [ ] T034 [P] [US3] `tests/rib_binary/test_writer_large.cpp`: a request that formats to more than 1000 bytes (a long string, a 10,000-value array) is written whole in binary and reads back equal (FR-019); the text path's behaviour for the same request is left as it is (GitHub #380 stays open, no assertion about it).
- [ ] T035 [P] [US3] `tests/rib_binary/test_writer_special.cpp`: header comments and structure comments stay text; `ArchiveRecord` and the RunProgram `"\n\377"` are raw; `ArchiveBegin` to a file writes binary; a gzip binary file reads back; `.gz`, `.z`, `.Z` names force gzip with the other controls unset; the size of the largest mesh scene in binary is at most 60% of its text (SC-007; recorded, asserted at 60%).
- [ ] T036 [P] [US4] `tests/rib_binary/test_controls.cpp`: option over environment over default for format and compression (FR-016, FR-022); unknown environment value is one `CODE_BADTOKEN` warning and the default; unknown option value is an error naming it; the controls are read when a writer is created, a later `Option "rib"` applies to the next writer (D6); `Option "rib"` before `RiBegin` (the `ri.cpp` branch) and inside a writer both work; a RunProgram child inherits the environment (D7); `orender` still reports `Unknown option: "rib"` for the scene's `Option "rib"` (R13, `rendererContext.cpp:2496` unchanged).
- [ ] T037 [P] [US4] `tests/rib_binary/test_vocabulary.cpp`: `RI_FORMAT` and `RI_ASCIISTYLE` exist in `ri.h`, `riVocabulary.h` and `riTokens.cpp` in step (gotcha 22; `Common_VocabularyConsistency` stays green), `"format"` and `"asciistyle"` are declared string variables.
- [ ] T038 [US7] Extend `tests/rib_binary/test_text_unchanged.cpp` (T015): with no option and no variable `CRibOut` writes the T006 baseline bytes for every scene, and `tests/unit/scene_interface/test_writer_text.cpp` and `test_ribout_creationdate.cpp` stay green.
- [ ] T039 Evidence (red): `cpujob 073-p2-red ctest --test-dir build -L rib_binary`; record the failing set.

### Implementation

- [ ] T040 [US4] Add `RI_FORMAT` ("format") and `RI_ASCIISTYLE` ("asciistyle") to the token triple: `src/ri/parse/ri.h`, `src/common/riVocabulary.h`, `src/common/riTokens.cpp` (existing files; gotcha 22). The value `"binary"` reuses `RI_BINARY`.
- [ ] T041 [US4] Declare `format` and `asciistyle` as strings: append them at the **end** of the standard declarations in `src/ri/state/declarations.cpp` (so no existing variable's global number moves) and in `CRibOut::declareDefaultVariables` in `src/ri/output/ribOut.cpp` next to `compression`.
- [ ] T042 [US3] `src/ri/output/ribOutFormats.h` (new, header-only): the formats (`ascii`, `binary`), compressions (`gzip` under `HAVE_ZLIB`) and styles (`indented`, `wide`) of the build, read by Phase 7.
- [ ] T043 [US3] `src/ri/output/ribBinaryEncoder.h` and `.cpp`: `CRibBinaryEncoder` per `data-model.md` section 4 (`CRibBinaryEncoder.state`, `.array`, `.requestCodes` 256, `.stringTokens` 65,536, `.seenOnce`), entry points `format`, `raw`, `flush`, `finish`; the directive walk for `%g %d %i %s` only (anything else is `CODE_BUG`); the emission rules of D3. Includes `common/` only (`SceneInterface_RibOutNoCore`).
- [ ] T044 [US3] `src/ri/output/ribOut.h` and `ribOut.cpp`: members `binary`, `encoder`; `out()` and `vout()` keep their ASCII bodies untouched behind `if (!binary)` and call the encoder otherwise; a 64 KiB staging buffer written through the existing gzip/`FILE` path; `finish()` in the destructor and before an `ArchiveBegin` switch.
- [ ] T045 [US4] `src/ri/output/ribOut.cpp` and `src/ri/parse/ri.cpp`: the control struct of `data-model.md` section 5 (format, compression, asciistyle tri-states) set by `CRibOut::RiOptionV` and by the pre-`RiBegin` branch of `RiOptionV`; `preferCompressedRibOut` kept for existing callers; resolution at writer creation: option, then `RIFORMAT`/`RICOMPRESSION`/`RIASCIISTYLE` read with `osEnvironment`, then default (R13).
- [ ] T046 Add `ribBinaryEncoder.cpp` to `ribOut_sources` (and the build list `ribRender` uses) in `src/ri/CMakeLists.txt`; add the Phase 2 test targets.
- [ ] T047 [US4] Update the declared-set reference `tests/unit/scene_interface/reference/declared_set.txt`: `variables 127` becomes 129 and the two new rows are appended after the last row; no other row changes (the test that reads it, and `tests/direct/check_doc_paths.cmake`, must stay green). **Edits an existing reference; reported to the maintainer.**
- [ ] T048 Build (`cpujob 073-p2-build ...`), then `cpujob 073-p2-green ctest --test-dir build -L 'rib_binary|rib_parse|scene_interface|common|state' -j4 --output-on-failure` until green.
- [ ] T049 Mutation runs, each reverted: write a double for a non-integral value; skip the negative-zero rule; define a string at its first use; reset no table per writer; drop the 1-byte to 2-byte token switch; let `out()` binary branch fall into the ASCII body; ignore `RIFORMAT`; read the environment before the option; truncate at 1000 bytes in binary. Each must fail a named test.
- [ ] T050 Run `cpujob 073-p2-arch ctest --test-dir build -L architecture` and `-L plugin_abi`; no allowlist line moves.
- [ ] T051 Evidence: Phase 2 section of `validation.md`, including the SC-007 size figures.

## Phase 3: `asciistyle` and `RIASCIISTYLE` (US6)

**Goal**: `indented` and `wide` shape text output; with neither, the output is byte-identical to the starting tree.

- [ ] T052 [P] [US6] `tests/rib_binary/test_asciistyle.cpp` (red first): `indented` writes one tab per open block for each of `FrameBegin`, `WorldBegin`, `AttributeBegin`, `TransformBegin`, `SolidBegin`, `ObjectBegin`, `MotionBegin`, `ResourceBegin`, `ArchiveBegin` and `IfBegin`, with `Else` and `ElseIf` one level out and `IfEnd` closing; nested depth 5; text with the style unset equals the T006 baseline bytes; `wide` changes nothing (D8); `indented,wide` accepted; a binary writer ignores the style; `RIASCIISTYLE` and the option precedence as T036; an unknown style follows the unknown-value rule; the file reads back to the same call log (FR-023, SC-006).
- [ ] T053 Evidence (red): `cpujob 073-p3-red ctest --test-dir build -L rib_binary`.
- [ ] T054 [US6] `src/ri/output/ribOut.h` and `ribOut.cpp`: members `indented`, `blockDepth`, `atLineStart`; the begin/end methods move the depth; the line-start test in `out()`'s ASCII branch runs only when the style is on, so the default path is the existing code (cites `data-model.md` `CRibOut` new members).
- [ ] T055 Build and run `cpujob 073-p3-green ctest --test-dir build -L 'rib_binary|rib_parse|scene_interface' -j4`; the baseline comparison is green.
- [ ] T056 Mutation runs, each reverted: indent with the style unset; skip `Else`'s outdent; count depth on `*End` before the line is written; make `wide` change a line. Each fails a named test.
- [ ] T057 Run `-L architecture`; Evidence: Phase 3 section of `validation.md`.

## Phase 4: The `Geometry` statement reads the file with the one reader (US1, FR-011)

**Goal**: `loadAndExecuteNamedGeometry` and the preview's `loadNamedGeometry` parse the geometry file itself and execute only the named object; plain, gzip and binary geometry files work; the line scan and its temporary file are gone.

**Edits `src/ri/render/rendererContext.cpp`, which is spec 064's area: only lines 6347 to 6458 of the starting tree (the anonymous namespace and `loadAndExecuteNamedGeometry`), nothing else in the file.**

- [ ] T058 [US1] Find the existing tests and scenes that use the `Geometry` statement (`grep -rn 'Geometry "' tests examples --include=*.rib` and the tests that load them); list them in `validation.md` as the unchanged-scene set and record their current results on the merged tip.
- [ ] T059 [P] [US1] `tests/rib_binary/test_named_object.cpp` (red first, renderer side, `CRendererContext` with a recording interface where possible, otherwise an `orender` run through a cmake script): a geometry file in text, gzip, binary and mixed gives the object's calls equal to the text one (FR-011); nested `ObjectBegin`/`ObjectEnd`; requests outside the object are not executed and their messages are muted (Q1); definitions made before the object are used inside it (binary); object not found and not ended report their existing messages; the circular-include stack and its depth limit of 32 behave as today; a text object keeps its full float precision.
- [ ] T060 [P] [US1] `tests/rib_binary/test_named_object_preview.cpp` (red first): the same cases through `CRibGeometryContext::loadNamedGeometry` (`orender-wire`'s context), linking `libribpreview`.
- [ ] T061 Evidence (red): `cpujob 073-p4-red ctest --test-dir build -L rib_binary`.
- [ ] T062 [US1] `src/ri/parse/rib.y` and `rib.h`: `ribParseNamedObject(fileName, objectName, bool *found)` per `contracts/named-object.md`: selection state, nested depth, the file-level skip flag, diagnostics muted while skipping, `YYACCEPT` at the matching `ObjectEnd`; `src/ri/parse/ri.cpp`: `check()` returns at once while the skip flag is set.
- [ ] T063 [US1] `src/ri/render/rendererContext.cpp` lines 6347 to 6458: replace the line scan, the temporary file and the two helpers `isLineObjectBeginWithName` and `lineStartsWith` with a call to `ribParseNamedObject`; keep the circular-include stack and both messages. Run `git diff --stat` and record the changed line range in `validation.md` for spec 064.
- [ ] T064 [US1] `src/preview/libribpreview/ribGeometryContext.cpp` `loadNamedGeometry` (about lines 797 to 905): the same replacement.
- [ ] T065 Build; run `cpujob 073-p4-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4` and the unchanged-scene set of T058 (by name), plus the preview's tests; all green with no reference moved.
- [ ] T066 Mutation runs, each reverted: execute the requests outside the object; do not count nested `ObjectBegin`; stop at the first `ObjectEnd` whatever its depth; leave the diagnostics unmuted; reset the filter between the file's start and the object. Each fails a named test.
- [ ] T067 Run `-L architecture`; Evidence: Phase 4 section of `validation.md`.

## Phase 5: `ribconvert` (US5)

**Goal**: a new program converts between forms through the Scene Interface alone (FR-024, FR-025, D12, D13).

- [ ] T068 [P] [US5] `tests/rib_binary/test_ribconvert.cmake` (red first; a script run through `add_test`): text to binary to text equals the call log of the original (SC-006); binary to binary a second time is byte-identical to the first output; `-gzip` and `-o` with a `.gz` name; `-ascii`, `-binary`, `RIFORMAT` and `RICOMPRESSION` precedence of D13; several inputs make one stream in order; no input and `-` read standard input; no `-o` and `-o -` write standard output; `ReadArchive` is expanded; `IfBegin`, `ElseIf`, `Else`, `IfEnd` written through unevaluated; a `Procedural` is the writer's error naming the request (GitHub #496) and the rest still converts; plain `#` comments dropped, `#!` and `ArchiveRecord` kept (D12); an `ORENDERHOME` holding an `.orenderrc` with an `Option` does not appear in the output (no `.orenderrc`); exit status 0, 1 for a usage error and 255 for a reported error.
- [ ] T069 [P] [US5] `tests/rib_binary/test_ribconvert_help.cmake` (red first): `ribconvert -h` prints the table of `contracts/ribconvert.md`; `man/ribconvert.1` names every option of the help and every exit status of `src/orender/exitStatus.h`'s table; a `_Mutation` run changes one option in a copy of the man page and must fail (the pattern of `MachineInterface_DocPaths`).
- [ ] T070 [P] [US5] `tests/rib_binary/test_ribconvert_deps.cmake` (red first): the program's link line and its loaded libraries are `libRIBOut` (or `ribOut`), `libRIBCommon` and the system libraries only, no renderer-core, shading, geometry or hider image (FR-025).
- [ ] T071 Evidence (red): `cpujob 073-p5-red ctest --test-dir build -L rib_binary`.
- [ ] T072 [US5] `src/ri/output/ribOut.cpp`: `RiRegisterBackEnd("ribout", factory)` (argument: the output name, or null for standard output) in the writer's own translation unit, next to the existing writer-factory registration (gotcha 31: keep it in the unit a consumer references).
- [ ] T073 [US5] `src/ribconvert/main.cpp` and `src/ribconvert/CMakeLists.txt` (new; model: `src/otexmake/CMakeLists.txt`): the command line of D13, `globalArena.init()`, `RiOption("rib", ...)` before `RiBeginBackEnd("ribout", ...)`, one `ribParse` per input in order, an error-counting handler, `RiEndBackEnd`, exit status from `src/orender/exitStatus.h` (header only). Links `ribOut` and `openrendercommon` only.
- [ ] T074 [US5] Add `add_subdirectory(ribconvert)` to `src/CMakeLists.txt` (existing file, one line).
- [ ] T075 [P] [US5] `man/ribconvert.1` (new; installed by the existing man glob): synopsis, options, inputs and output, what is kept and dropped (D12), `RIFORMAT`, `RICOMPRESSION`, `RIASCIISTYLE`, exit status, the `Procedural` limit (GitHub #496), see also.
- [ ] T076 [US5] `tests/architecture/domain-map.txt`: add `prefix  src/ribconvert/  Consumer` (existing file, one line, as `src/otexmake/` has). **Edits an existing reference; reported to the maintainer.**
- [ ] T077 Build; `cpujob 073-p5-green ctest --test-dir build -L 'rib_binary|rib_parse' -j4`; run `-L architecture` (the new directory classifies, no allowlist line moves).
- [ ] T078 Mutation runs, each reverted: start through `RiBegin` (reads the `.orenderrc`); evaluate `IfBegin`; keep `#` comments; exit 0 after an error; link `ribRender`. Each fails a named test.
- [ ] T079 Evidence: Phase 5 section of `validation.md`.

## Phase 6: Python and Lua bindings (US4, FR-026)

**Goal**: both bindings take the output controls and write binary themselves, byte-identical to each other; with no control they write what they write today.

- [ ] T080 [P] [US4] `tests/rib_binary/test_bindings_binary.cmake` (red first; Python and Lua registered only where the interpreter is found, as `tests/bindings/CMakeLists.txt` does): one shared call list run by both bindings with `format` binary gives byte-identical files (the `##CreationDate` line aside, SC-009); the file reads back, through `ribconvert -ascii`, to the same call log as the binding's text output; the encoding policy of D3 holds (the policy vectors of T033 applied to the bindings' output).
- [ ] T081 [P] [US4] `tests/rib_binary/test_bindings_controls.cmake` (red first): `Begin` resolves the stored `Option("rib", ...)`, then `RIFORMAT`, `RICOMPRESSION`, `RIASCIISTYLE`, then the default; the three controls are not written into the file; binary streams are opened in binary mode (a binary file with a 0x0a byte and a 0x1a byte is intact); Python gzip through its `gzip` module reads back; Lua with gzip asked for gives one warning and an uncompressed file; Lua with `string.pack` removed and `format "binary"` gives one warning and a text file (Q4); with `asciistyle` unset both keep the two-space indent, once set `indented` is tabs (FR-026).
- [ ] T082 [US7] Evidence (red): `cpujob 073-p6-red ctest --test-dir build -L 'rib_binary|bindings'`; `Bindings_FirstScene_*` green on the unmodified bindings.
- [ ] T083 [P] [US4] `src/python/prman.py`: an encoder class beside the text writer implementing D3 over each call's values; `Begin` resolves the controls; binary output through `sys.stdout.buffer`, `open(name, "wb")` and `gzip.open`; the text path untouched.
- [ ] T084 [P] [US4] `src/lua/prman.lua`: the same with `string.pack`, `io.open(name, "wb")` and the pipe opened as the text path opens it (binary mode), the one-warning fallbacks for gzip and for Lua older than 5.3; the text path untouched.
- [ ] T085 [P] [US4] `docs/RI_API.md`: document the controls in the hand-written part only; run `Docs_RiApiTable` and edit its generated parts only if the check reports a difference from the source (it reads the call table, which does not change). **Edits an existing document read by an existing test only if that check says so; reported.**
- [ ] T086 Run `cpujob 073-p6-green ctest --test-dir build -L 'rib_binary|bindings' -j4`; `Bindings_FirstScene_Python`, `_Lua`, `_RenderRib` and `Docs_RiApiTable` green with no reference changed.
- [ ] T087 Mutation runs, each reverted: write a double in Python; use a different token order in Lua; open the output in text mode; write `Option("rib")` into the file; read the environment before the stored option. Each fails a named test.
- [ ] T088 Evidence: Phase 6 section of `validation.md`.

## Phase 7: The capability report's `rib` object, schema 1.1.0 (US8)

**Goal**: `orender --capabilities` reports the RIB formats, compressions and styles; only the capability report's schema number moves, additively (D10, FR-028).

**Precondition (read, not a task that waits on master)**: before T093 read `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` as the merged tip has it. If the #405 pull request is already in, its per-tool version text is the base; if not, the edit is written against the file as it stands and the later merge takes both edits (plan: files shared with the #405 pull request).

- [ ] T089 [P] [US8] Update the tests that pin the capability report, red first: `tests/machine_interface/test_capabilities_cli.cmake` (line 46: `"1.0.0"` becomes `"1.1.0"`; add the `rib` object checks and the text line `RIB: formats ascii binary; compressions gzip; ascii styles indented wide`, with `compressions` empty and the line shortened where the build has no zlib), `tests/machine_interface/test_capabilities.cpp` (the `rib` object equals `ribOutFormats.h`), `tests/machine_interface/test_doc_paths.cpp` (the check that the three programs write one version: capabilities 1.1.0, events and `sloinfo` as the merged guide states them). **Edits three existing tests; reported to the maintainer.**
- [ ] T090 [P] [US8] Update `tests/machine_interface/schema_instances/capabilities.json` (the valid instance: `"schema": "1.1.0"`, add a `rib` object) and confirm `MachineInterface_SchemaMutation` renames `rib` and each of its three members in turn and every copy is refused (extend the case list only if it is not derived from the schema's `required`). **Edits an existing fixture; reported.**
- [ ] T091 Evidence (red): `cpujob 073-p7-red ctest --test-dir build -L '^machine_interface$'`; record the failing set.
- [ ] T092 [US8] `src/ri/render/capabilities.h` and `capabilities.cpp`: `SCapabilityRib` (`formats`, `compressions`, `asciiStyles`) filled from `ribOutFormats.h`; `src/orender/capabilityReport.cpp`: write the required `rib` object and the `RIB:` text line, and the `"1.1.0"` string (line 144 of the starting tree); `--events` and `sloinfo` untouched. (Spec 064 does not edit these files; the integrator "2.2.0" shows without an edit.)
- [ ] T093 [US8] `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json`: title "orender --capabilities --json 1.1.0", `schema` const 1.1.0, `rib` added to `required` with its three required members and no additional properties (contracts/capabilities-rib.md). **Edits an existing schema; reported.**
- [ ] T094 [US8] `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`: the version statement lists each output with its number, document the `rib` object, replace the sentence that the event stream and the capability report share a number. **Edits an existing guide read by `MachineInterface_DocPaths`; reported.**
- [ ] T095 [US8] `man/orender.1`: one sentence on the `rib` block of `--capabilities` only if `MachineInterface_DocPaths` requires it; otherwise untouched.
- [ ] T096 Build; `cpujob 073-p7-green ctest --test-dir build -L '^machine_interface$' -j4 --output-on-failure` green, including the `_Mutation` run of `MachineInterface_DocPaths`; `-L architecture`.
- [ ] T097 Mutation runs, each reverted: omit `rib` from the report; rename `asciiStyles`; leave the schema at 1.0.0; list `gzip` in a build without zlib. Each fails a named test.
- [ ] T098 Evidence: Phase 7 section of `validation.md`.

## Phase 8: Close: fuzz, speed, documents, the three things outside the gate (all stories)

**Goal**: converge-ready: the documents say what the code does, the three runs that the gate leaves out are done on macOS and on the Linux validation host.

- [ ] T099 [US7] Measure the ASCII read speed: the largest text scene of the corpus parsed 20 times with the starting tree's parser (the merged tip's build kept aside) and 20 times with this tree's, medians recorded in `validation.md` (informational, never pass or fail on a number; if the new median is more than noise worse, report it).
- [ ] T100 [US2] Full fuzz run on the sanitizer tree: `OPENRENDER_073_FUZZ=ON`, one million inputs through `cpujob 073-p8-fuzz ... -j2`; every refusal named once, no crash, no leak, peak memory under the cap; the counts recorded.
- [ ] T101 [P] `DEVNOTES_DETAILS/RIB_GUIDE.md`: the binary form (forms, errors, limits), the output controls, `asciistyle`, `ribconvert`, the named-object reader, the bindings; the facts a test needs a document to state go to `docs/constraints/073-binary-rib.txt` (`key: value` lines, `docs/constraints/README.md`: the limits 2^26, the 256 and 65,536 table sizes, the schema number 1.1.0, the error names).
- [ ] T102 [P] `tests/rib_binary/check_doc_paths.cmake` (`RibBinary_DocPaths` and its `_Mutation` run): `RIB_GUIDE.md` and `man/ribconvert.1` against `docs/constraints/073-binary-rib.txt`, the headers and `contracts/`, never `specs/`, the site or a release file (constitution VII); the mutation changes one fact in a copy and must fail.
- [ ] T103 [P] `docs/RI_API.md` and `DEVNOTES_DETAILS/BINDINGS_GUIDE.md`: the binding controls and the Lua 5.3 note (Q4).
- [ ] T104 [P] `NEWS.md` and `DEVNOTES.md`: the spec's entry (never `ChangeLog.md`); `CLAUDE.md`: a gotcha for the binary RIB reader and writer (the filter, the markers `\001` and `\002`, per-file tables, the `rib_binary` label, `ribconvert`), kept to the length of its neighbours.
- [ ] T105 Registry: move nothing to Resolved unless an entry of `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` is closed by this spec (none is expected; state that in `validation.md`).
- [ ] T106 The converge-end runs, on macOS and on the Linux validation host, each through `cpujob`: the tests named in `tests/ci/nightly-only.txt`; `cpujob 073-p8-sweep ctest --test-dir build -L '^determinism-sweep$' -j2`; `tools/oracle.py --spec specs/073-binary-rib` against the T007 records (every text scene unchanged). Add the new `rib_binary` tests that the gate should skip, if any is slow, to `tests/ci/nightly-only.txt` with its measured time. **Edits an existing list only if a test is slow; reported.**
- [ ] T107 Final phase check: `-L architecture`, `-L rib_binary`, `-L rib_parse`, `-L '^machine_interface$'`, `-L bindings`; the final converge commit carries `Closes #476` and the spec's own issue (look up "Spec 073" on GitHub before drafting; the PR body lists both).
- [ ] T108 Evidence: the closing section of `validation.md` (SC-001 to SC-010 each with the test that shows it).

## Dependencies and order

- Phase 0 before everything. Phase 1 before 2, 4 and 5 (the round trip reads what the writer wrote; the converter and the named-object reader use the reader). Phase 2 before 5, 6 and 7. Phases 3, 6 and 7 do not depend on one another. Phase 8 last.
- Inside each phase: the red tests, then the implementation in the order written, then build, green, mutation, architecture, evidence.
- Parallel `[P]` tasks touch different files: the test files of a phase, `prman.py` against `prman.lua`, the documents of Phase 8.

## Implementation strategy

MVP is Phase 0 and Phase 1 (US1, US2, US7): any binary scene renders and views, hostile input is survived, text is untouched. Phase 2 adds the writer (US3, US4), then the increments of Phases 3 to 7 in any order; each phase is pushed and green on CI before the next starts.

## Existing tests, references and schemas these tasks edit (for the maintainer)

| Task | File | Change |
|---|---|---|
| T001 | `tests/CMakeLists.txt` | one `add_subdirectory(rib_binary)` line |
| T025, T046 | `src/ri/CMakeLists.txt` | new sources (build file, not a test) |
| T047 | `tests/unit/scene_interface/reference/declared_set.txt` | `variables 127` to 129, two rows appended at the end |
| T076 | `tests/architecture/domain-map.txt` | one `prefix  src/ribconvert/  Consumer` line |
| T085 | `docs/RI_API.md` | hand-written part; generated parts only if `Docs_RiApiTable` asks |
| T089 | `tests/machine_interface/test_capabilities_cli.cmake`, `test_capabilities.cpp`, `test_doc_paths.cpp` | capability schema `"1.0.0"` to `"1.1.0"`, the `rib` object and its text line |
| T090 | `tests/machine_interface/schema_instances/capabilities.json` | `"1.1.0"` and a `rib` object |
| T093 | `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json` | title, `schema`, `rib` required |
| T094 | `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` | version statement and `rib` object |
| T106 | `tests/ci/nightly-only.txt` | only if a new test is slow |

No threshold is widened, no test is disabled and no image reference is re-captured.
