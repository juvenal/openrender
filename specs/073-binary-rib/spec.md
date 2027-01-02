# Feature Specification: Binary RIB, Read and Written (RISpec Appendix C Encoding)

**Feature Branch**: `073-binary-rib`

**Created**: 2026-12-28

**Status**: specified, clarified, planned and analysed (the analyze findings of 2026-12-30 are applied). The maintainer's answers of 2026-12-28 and 2026-12-29 and the plan's four answers (Q1 to Q4 of `research.md`) are applied (Clarifications). No question is open and no `[NEEDS CLARIFICATION]` marker remains. Next: implement.

**Input**: GitHub issue #476, "Spec 073: binary RIB (RISpec Appendix C encoding), read and written". The feature description is the block the issue marks for this stage; the rest of the issue is research. Spec number 073 is fixed. The spec was written on master `fb1dc405`, which is **the starting tree**: every "unchanged" below is measured against it. Nothing was built or run for this stage; every statement about the code was read from the source.

## Measured starting point

- **openRender reads and writes ASCII RIB only.** A binary-encoded file from another RenderMan tool fails with errors; the compact form cannot be written. Application Note #9's row in the docs site says "No binary RIB, read or written."
- **Reading: one lexer.** Every RIB reader goes through `ribParse` (`src/ri/parse/rib.l`, `rib.y`). The callers are the renderer (`rendererContext.cpp`, `RiReadArchiveV`), `.orenderrc` (`ri.cpp`), `orender-wire` (`ribGeometryContext.cpp`, `previewContext.cpp`) and the nested parse that `RunProgram` and `DelayedReadArchive` use (`RiProcRunProgram`, `RiProcDelayedReadArchive` in `ri.cpp`, which call `RiReadArchiveV`, the generator's output arriving as `|<fd>`).
- **The lexer has no binary rule.** A byte from `0200` up outside a string or a comment reaches the catch-all rule and is a `RIB_UNKNOWN_CHARACTER` syntax error (GitHub #373). No valid scene can contain such a byte today, so giving those bytes a meaning cannot change a scene that parses now.
- **The byte `0377` ends a parse today.** A lexer rule treats it as the RunProgram end marker: it ends the nested parse (or the top-level one). `RiEnd` of a RunProgram child writes `"\n\377"` through `RiArchiveRecord` (`ri.cpp`). The same byte is in Table C.1's reserved range.
- **Input comes in chunks of any size.** `YY_INPUT` calls `gzread` (`rib.l`), so a token can end at any chunk boundary. Files, standard input and descriptors are opened with `gzopen`/`gzdopen` in `ribParse`, so plain and gzip input are one path.
- **Every number reaches the grammar as a float.** The lexer returns `RIB_FLOAT` from `atof`; integer parameters are converted from it by the grammar. Integers above 2^24 are therefore not exact today, ASCII included.
- **`ReadArchive` is matched by a lexer regular expression, never by the grammar.** The rule copies the quoted name into a `char fileName[256]` with `strcpy`, so a long name is an overflow on hostile input today. There are two archive paths: the lexer's own file stack, and `RiReadArchiveV` followed by a nested `ribParse` (used by `DelayedReadArchive`, `RunProgram` and a call from C). A `ReadArchive` the parser meets is always **expanded** in the lexer, even when the active context is a RIB writer.
- **UTF-8 in existing scenes.** Six `examples/rib/tests/teapot-*.rib` scenes carry UTF-8 bytes (`Bézier`) in `#` comments, and strings may too. Bytes inside an ASCII string and inside a comment must keep their meaning.
- **A second, line-based reader exists.** The `Geometry` statement finds a named object in a geometry file with `fgets` and string matching on `ObjectBegin`, then parses the extracted text through a temporary file: `CRendererContext::loadAndExecuteNamedGeometry` (`rendererContext.cpp`, plain `fopen`, so no gzip either) and its twin in `CRibGeometryContext` (`ribGeometryContext.cpp`, used by `orender-wire`). A binary or gzip geometry file cannot work through it. The issue's "`-P:N` temporary file" is this code; a `-P:N` server is sent scene data by the client over its own channels and reads no RIB (the plan confirms). The files it reads are the eleven of `geometry/`, each wrapped in an `ObjectBegin "name"` ... `ObjectEnd` pair around one attribute block, which is not what RISpec 3.2 Appendix D.2 calls a RIB Entity File (one attribute block, with an `Attribute "identifier" "name"` entry and a `Bound`, and no object wrapper).
- **Writing: one class.** `CRibOut` (`src/ri/output/ribOut.{h,cpp}`) writes ASCII only, through `out()` and `vout()`, which format into a fixed 1000-byte scratch buffer and then write the formatted length. A text-formatted path cannot carry binary bytes, and a formatted piece longer than the buffer reads past it, which is the open bug GitHub #380 (not fixed here; the binary path does not use `out()`). Numbers are written with `%g`, which keeps six significant digits: **ASCII output is not an exact copy of the values the program gave, and a binary float is.**
- **Gzip output is chosen by file-name suffix or by `Option "rib" "compression"`**, before `RiBegin` (`RiOptionV` in `ri.cpp`, through the global `preferCompressedRibOut`) and inside a writer (`CRibOut::RiOptionV`). `"format"` is not handled anywhere. The declared set (`declarations.cpp`, `CRibOut::declareDefaultVariables`) has `compression` and no `format`; in the render path `Option "rib"` appears to be an unknown option (the plan measures this).
- **`CRibOut` cannot write a `Procedural` statement:** `RiProcedural` reports "Failed to output procedural geometry" (`ribOut.cpp`). No issue records it yet (searched 2026-12-28); the stage report carries a draft. `IfBegin`, `ElseIf`, `Else` and `IfEnd` are written through, not evaluated.
- **The Python and Lua bindings write RIB text themselves; they do not go through `CRibOut`.** Both are one class `Ri` with one method per call over a single text writer (`_write(cmd, *args)` and a value formatter `_to_rib`), checked against each other byte for byte by the tests (`Bindings_FirstScene_Python`, `_Lua`, label `bindings`).
  - **Python** (`src/python/prman.py`, 600 lines): `Begin(name, options)` opens `sys.stdout` for no name or `"render"`, `open(name, "w")` (text mode) for a name ending `.rib`, and otherwise starts `name options` with `subprocess.Popen(..., stdin=PIPE, text=True)`. `_write` indents by block depth with two spaces always, writes `str(number)` (a Python float prints exactly) and quotes strings **without escaping**. It writes the header (`##RenderMan RIB-Structure 1.1`, `##Creator`, `##CreationDate`) itself. `Option(name, parameterlist)` just writes an `Option` line, so `Option("rib", ...)` before `Begin` is dropped (`_write` does nothing without a stream) and after `Begin` is written into the file. There is no gzip and no environment variable. The standard library has `struct` and `gzip`.
  - **Lua** (`src/lua/prman.lua`, 762 lines): the same design over `io.stdout`, `io.open(name, "w")` and `io.popen(cmd, "w")`; numbers go through `tostring`, strings are quoted without escaping, the indentation is two spaces per block. The tests run Lua 5.4 or 5.5 (`docs/RI_API.md`), which have `string.pack`. The standard library has no gzip.
- **Not related:** `RI_BINARY` (`"binary"`) is the `dice` attribute value, not a format.
- **The machine interface (spec 067)** reports hiders, integrators, Bxdfs, display drivers and build libraries in `orender --capabilities` (schema 1.0.0, `capabilityReport.cpp`, `DEVNOTES_DETAILS/machine-interface/capabilities.schema.json`). It lists no RIB format. The data is gathered by `collectCapabilities()` (`src/ri/render/capabilities.cpp`, renderer core). Today `orender --events`, `orender --capabilities` and `sloinfo --json` each write `"1.0.0"` in `schema` (pinned by tests) and the guide says one number covers the three. The bug-fix session's work on GitHub #405 (not merged when this spec was written; its text is in a worktree) changes the rule to one number **per tool**: `sloinfo --json` goes to 1.1.0 and the `orender` outputs stay at 1.0.0. A MINOR step adds fields.

## What RISpec 3.2 says, and where this spec goes past it

RISpec 3.2 governs. The 3.1, 3.2 and 3.3 copies in the docs site agree on the points below. This spec states each rule in its own words and never copies the specification's text.

- **Appendix C.2, "Binary encoding" (Table C.1).** A byte with the top bit clear is plain 7-bit text; a byte with the top bit set starts a compressed token, except inside a string constant and inside the bytes that follow a compressed token's first byte. The compressed tokens are:
  - `0200` to `0217`: a number, the first byte holding the count of value bytes (1 to 4) and of fraction bytes (0 to 3); the value bytes are a signed big-endian integer and the last fraction-count of them lie after the radix point;
  - `0220` to `0237`: a string of up to 15 bytes, the length in the token;
  - `0240` to `0243`: a longer string, with a 1 to 4 byte unsigned big-endian length;
  - `0244` and `0245`: an IEEE single and double, most significant byte first;
  - `0246`: an encoded request, followed by a one-byte code;
  - `0310` to `0313`: an array of singles with a 1 to 4 byte length;
  - `0314`: defines a request code, followed by the code byte and the request's name as a string;
  - `0315` and `0316`: define a string token of 1 or 2 bytes, the defined string following in encoded or plain form;
  - `0317` and `0320`: use a defined string token of 1 or 2 bytes;
  - the rest (`0247` to `0307`, `0321` to `0377`): reserved.

  An encoded string has no escape sequences. At most 256 requests can be encoded. Binary and text forms may be mixed freely.
- **Table C.2, the RIB errors.** The binary ones are `badripcode` (an undefined request code), `badstringtoken` (an undefined string token), `badtoken` (a byte with the top bit set that is no valid token) and `protocolbotch` (a malformed encoding, such as a definition without its string). After a syntax error the scanner resynchronizes by discarding tokens until a valid request token; no more than one request, with its parameters, has to be lost. The specification names three ways to handle errors: ignore, report and continue (the default), stop at the first.
- **Definition lifetime: RISpec 3.1, 3.2 and 3.3 define none.** Searched on 2026-12-28 (Appendix C of all three, section 2.2, `ReadArchive` in section 7, `RunProgram` and `DelayedReadArchive` in section 5, the 3.3 quick reference):
  - Appendix C says a request code or a string token "must be defined before use" and that a token refers to a string "previously defined"; it never says how long a definition lasts, whether a new file or archive starts afresh, or what a definition does to a nested file. The three copies agree.
  - Section 2.2 calls RIB both a transport protocol to a rendering server and an archive file format, so the stream (a connection, a file) is the unit the encoding is defined over.
  - Section 7 (3.2 and 3.3; `ReadArchive` is new in 3.2) says each command of an archive is parsed and executed as if it were called directly or written in-line in the calling file, "essentially a RIB-file include mechanism". That states the meaning of the *requests*; it says nothing about encoding state, and a definition is not a request. Section 5 says the output of a `RunProgram` or `DelayedReadArchive` is read "as though read from a file (as with `ReadArchive`)".
  - Result, per the maintainer's rule: nothing clear, so a **fresh table per file** (D1). The one text that could be read the other way is the in-line sentence; if read literally for encoding state it would make the table shared and let a nested file's definitions persist, which breaks a file that is correct standalone.
- **Not in Appendix C, openRender's choices.** The specification fixes no lifetime for definitions (see above), no rule for an embedded NUL, no limit for lengths and no writer policy (which numbers become integers, when a string is defined). Figure C.1, the example byte stream, is an image the repository's copies do not carry; this spec builds its own conformance vectors.
- **Output control is PRMan's, not Appendix C's** (RISpec 3.3 quick reference: "RIB Output", `catrib` and `-catrib`): `Option "rib" "format" ["ascii"|"binary"]`, `Option "rib" "compression" ["gzip"]` with the environment variables `RIFORMAT` and `RICOMPRESSION`, and `Option "rib" "string asciistyle"` with `RIASCIISTYLE` (flags `indented` and `wide`; PRMan's default text is left-aligned with an approximate line length, `wide` makes one line per request). All of these are extensions beyond RISpec 3.2 and follow PRMan's names.

## Clarifications

### Session 2026-12-28 (first round)

The maintainer answered the first round.

- Q1, the `Geometry` named-object reader: yes, it reads binary and gzip files; it moves onto the RIB lexer. `rendererContext.cpp` is in spec 064's area, so that edit stays small and the plan names its lines. (FR-011)
- Q2, the converter: a new program `ribconvert`, installed with a man page. Revised in phase 5 (approved 2026-12-31): it converts tokens and parses nothing, so it writes every statement (`IfBegin` and its relatives, `Procedural`, a request nothing knows) and every comment as it finds them, writes `ReadArchive` as it is and expands it only under `-i/--inline-archives` (`-I dir/--archive-path=dir` adds to the search path); `CRibOut`'s inability to write `Procedural` (GitHub #496) no longer reaches the converter. (FR-024)
- Q3, definition scope (D1): follow RISpec; where it defines nothing clear, a fresh table per `ribParse` call and per `ReadArchive` level, dropped on return. Found: it defines nothing (the search is in the RISpec section). (FR-008, D1)
- Q4, the other defaults are accepted (the writer's choices, the error mapping, NUL truncation with one warning, the format read when a writer is created, `wide` a no-op, the length limit, a starting-point section that names files), with two changes: the Python and Lua bindings get the output controls too (FR-026), and the RIB formats are reported by `orender --capabilities` as an additive step of spec 067's schema (FR-028). Both are settled in the second round.

### Session 2026-12-29 (second round)

- Q: How do Python and Lua take the output controls? → A: as proposed. `Begin` resolves the stored `Option("rib", ...)` (`format`, `compression`, `asciistyle`; stored, not written into the file), then `RIFORMAT`, `RICOMPRESSION` and `RIASCIISTYLE`, then the default. Streams are opened in binary mode when the output is binary. With no `asciistyle` set the bindings keep today's two-space indentation. Python uses its `gzip` module; Lua has no gzip (one warning, uncompressed output). Python and Lua binary output is byte-identical. (FR-026)
- Q: Which fields and which schema step for the capability report? → A: a required `rib` object holding `formats`, `compressions` and `asciiStyles`, and a `RIB:` line in the text report. Only the capabilities schema steps, from 1.0.0 to 1.1.0, additively; `--events` stays at 1.0.0 and so does `sloinfo --json` (the #405 rule: each tool, and so each output, keeps its own number). The guide's version statement for `orender` is rewritten to say which output is at which number. (FR-028)
- Q: What is `ribconvert`'s command line, and what does it keep? → A: as recommended (D13 and D12). The `Procedural` limit of `CRibOut` is GitHub #496. (FR-024)

### Session 2026-12-29 (plan questions)

The maintainer approved the plan and answered its four questions as recommended (`research.md` section C).

- Q1, how the `Geometry` statement finds its named object: the file is parsed by the one RIB reader (text, gzip, binary and mixed alike) and only the requests between the matching `ObjectBegin` and its `ObjectEnd` are executed; the messages of the requests outside the object are muted. The line scan and its temporary file go. (FR-011)
- Q1, revised when phase 4 was designed: the `Geometry "name"` file is a RIB Entity File (RISpec 3.2 Appendix D.2, the design the maintainer chose over the name selection above). The one reader takes `name.rib` whole, in any form, and executes it as written, with no selection, no skip flag and no muted message, and no edit of `ri.cpp` or of the lexer. The entity is one top-level `AttributeBegin`/`AttributeEnd` block whose first entry is `Attribute "identifier" "name" ["name"]`, with an optional `Bound`. A mismatch between the identifier and the name asked for warns and still loads. The old `ObjectBegin "name"` wrapper loads for one release with one deprecation warning per file, and then goes; the wrapper pair is not forwarded. All eleven files are converted in this spec by deleting only the wrapper lines (their original SHA-256 is recorded), and the two test models are renamed and moved out of `geometry/` (`geometry/test_geometry.rib` to `tests/geometry/test_cube.rib`, `geometry/test_object.rib` to `tests/geometry/test_object.rib`) so that the install, which takes `geometry/*.rib`, no longer ships them. The eight messages are approved texts (`contracts/entity-file.md`). (FR-011)
- Q2, NaN and infinity in a binary number: delivered as they are, like any other value; what the call does with them is its own validation, as for text. (FR-004)
- Q3, limits: a string may be at most 64 MiB (2^26 bytes) and an array at most 2^26 elements; anything larger is `CODE_LIMIT`, and allocation never exceeds the bytes actually read. (FR-014, D11)
- Q4, Lua without `string.pack` (older than Lua 5.3): `format "binary"` gives one warning and the binding writes text. (FR-026)

### Session 2026-12-30 (analyze findings)

The maintainer approved every finding of the analyze stage as recommended.

- Q: `ribconvert`'s options (constitution IV: POSIX arguments, `--help`)? -> A: POSIX with long options, parsed getopt_long style: `-a/--ascii`, `-b/--binary`, `-z/--gzip`, `-i/--inline-archives`, `-I/--archive-path`, `-o/--output`, `-h/--help`. There is no style flag, and `ribconvert` reads no `RIASCIISTYLE`: it writes the input's own text. (D13, FR-024)
- Q: zlib? -> A: zlib is mandatory in this tree (`find_package(ZLIB REQUIRED)`, `HAVE_ZLIB` is always 1); the `HAVE_ZLIB` guards stay as they are and the format list is tested at header level with the macro defined and undefined. (SC-010, FR-028)
- Q: the Application Note #9 row? -> A: written by orender-docs-and-site from the spec landing notice; no task of this spec edits the site. The coordinator raises the version marker at the completion PR and announces the CLAUDE.md edit. (FR-029)
- Q: SC-002? -> A: a nightly-only test converts the `tests/visual` scenes with `ribconvert`, renders them and compares with the `visual` label's own metric at its threshold. (SC-002)
- The rest (limit order, token namespaces, guarded red tests, phase order, the fuzz tree, stale line numbers after the merge of master) is applied as written in tasks.md and the design documents.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Render and view a binary RIB from another tool (Priority: P1)

A user has RIB written by another RenderMan tool, or by a modeler that writes compact RIB, perhaps gzip-compressed, perhaps mixing text and binary requests. They give it to `orender`, to `orender-wire`, or name it in a `ReadArchive`, and it renders or previews exactly as the same scene in text would.

**Why this priority**: it is the reason for the spec. Today such a file fails, and RIB from the wider ecosystem is often binary.

**Independent Test**: take every visual test scene, convert it to binary (by a test-only encoder or the story-5 converter), render both forms on reyes, zbuffer and raytrace, and compare the images byte for byte.

**Acceptance Scenarios**:

1. **Given** a scene in binary RIB, **When** it is rendered, **Then** the image equals the one rendered from the text form of the same scene, on all three camera hiders.
2. **Given** a gzip-compressed binary RIB, standard input carrying binary RIB, or a `|<fd>` descriptor carrying it, **When** it is read, **Then** the result is the same as from a plain file.
3. **Given** a text file with a `ReadArchive` of a binary archive (and the reverse), **When** it is read, **Then** both forms are expanded and the scene is the same as with two text files.
4. **Given** a stream that mixes text requests and binary tokens (a text request name followed by binary parameters, or the reverse), **When** it is read, **Then** each token is read by its own encoding.
5. **Given** the same binary input delivered one byte at a time, or in any chunk size, **When** it is read, **Then** the result is identical to reading it whole.
6. **Given** a RunProgram generator whose output is binary and whose payload contains `0377` bytes, **When** the renderer expands it, **Then** the stream ends at the generator's end marker and not before.
7. **Given** `orender-wire` or `.orenderrc` naming binary RIB, **When** it opens it, **Then** it reads it as the renderer does.

---

### User Story 2 - Damaged or hostile binary input is reported and survived (Priority: P1)

A user feeds a truncated, corrupted or deliberately malformed binary file. The program reports what is wrong, where, and by which of the specification's error names, skips the damaged request, and goes on. It never crashes, reads outside its input, or allocates without bound.

**Why this priority**: a reader of a binary format on files from other tools is a place where hostile input arrives; the safety rule is as important as the feature.

**Independent Test**: a conformance case for each of the four binary errors, a truncation at every byte of a valid stream, and a fuzz run over the decoder in a sanitizer build.

**Acceptance Scenarios**:

1. **Given** an encoded request whose code was never defined, **When** it is read, **Then** a `badripcode` error is reported and the scanner resynchronizes at the next request.
2. **Given** an undefined string token, a reserved or unknown top-bit byte, or a definition with no string, **When** each is read, **Then** `badstringtoken`, `badtoken` and `protocolbotch` are reported, respectively.
3. **Given** a string or array whose length field claims 4 GiB, **When** it is read, **Then** the claim is refused with an error and nothing that large is allocated.
4. **Given** a file that ends in the middle of a token, **When** it is read, **Then** `protocolbotch` is reported and the parse ends cleanly.
5. **Given** an error in one request and a valid request after it, **When** the file is read, **Then** the later request is executed and the render finishes; the exit status is the one an ASCII syntax error gives (spec 067's table).
6. **Given** any message above, **When** it is shown, **Then** it names the file and a byte offset (binary has no lines).

---

### User Story 3 - Write compact RIB (Priority: P1)

A user, or a program that writes RIB (a C program through `RiBegin("file.rib")`, an archive written during a render), asks for the compact form, alone or with gzip, to cut file size and parse time. A reader, openRender's or another tool's, gets back the same scene.

**Why this priority**: the other half of the conformance item, and what makes the reader testable end to end.

**Independent Test**: write a scene's RI calls as binary and read the file back through the parser into a call log; it equals the call log of the original text. (The text `CRibOut` writes rounds floats to six digits, so the comparison is against the program's own calls or against the text file the program read, never against text written and read again.)

**Acceptance Scenarios**:

1. **Given** `Option "rib" "format" ["binary"]` before `RiBegin`, **When** the program writes a scene, **Then** the file holds binary tokens for numbers, strings, requests and float arrays, and its structure comments (`##RenderMan RIB-Structure`, `##Creator`, `##CreationDate`, `ArchiveRecord` text) are readable text.
2. **Given** `"format" ["ascii"]` or no option, **When** the program writes, **Then** the output is byte for byte what it is today.
3. **Given** binary and gzip both asked for, **When** the program writes, **Then** the file is a gzip stream of binary RIB.
4. **Given** every request and every value type the writer supports, **When** its binary output is read back, **Then** the RI calls equal the original calls, value for value (floats exactly).
5. **Given** a string that appears many times, **When** it is written, **Then** it is defined once and used by reference afterwards, and each request name is defined once.
6. **Given** a string of any length or a float array of any length, **When** it is written, **Then** it is complete; nothing is cut at an internal buffer size.

---

### User Story 4 - Choose the output form without changing the program (Priority: P2)

A user sets `RIFORMAT` and `RICOMPRESSION` in the environment of a program that writes RIB and gets the compact or compressed form with no code change. A value the program sets with `Option` wins.

**Why this priority**: PRMan's convention, and the way a pipeline switches a whole tool chain.

**Independent Test**: run a RIB-writing test program with each combination of environment and option; check the encoding and the compression of the result.

**Acceptance Scenarios**:

1. **Given** `RIFORMAT=binary` and no option, **When** a program writes RIB, **Then** the output is binary; with `RIFORMAT=ascii` or unset it is text.
2. **Given** `RICOMPRESSION=gzip`, **When** a program writes RIB, **Then** the output is gzip (`none` or unset: not).
3. **Given** the environment says binary and the program's `Option` says `ascii`, **When** it writes, **Then** the output is text.
4. **Given** an unrecognised value in the environment, **When** the program writes, **Then** one warning is given and the default is used.
5. **Given** the same variables and the same `Option` calls in a Python or a Lua program (FR-026), **When** it writes RIB, **Then** it follows the same rules and writes the same encoding as the C writer would for the same calls.

---

### User Story 5 - Convert a RIB file between forms (Priority: P2)

A user converts any RIB (text, binary, mixed, gzip) to text, binary or gzip, to inspect a binary file, to shrink a text one, or to compare two scenes, as `catrib` does in PRMan.

**Why this priority**: it is the practical way to look at binary RIB and the test tool for the whole spec.

**Independent Test**: convert each visual scene text to binary to text and compare the call logs; run the tool with `--ascii`, `--binary`, `--gzip`, a file and `-`.

**Acceptance Scenarios**:

1. **Given** a binary file, **When** the tool is run with `--ascii`, **Then** it writes text that reads back as the same scene (floats shown with the writer's six digits).
2. **Given** a text file and `--binary --gzip`, **When** the tool is run, **Then** the output is a gzip stream of binary RIB.
3. **Given** no output name or `-`, **When** the tool is run, **Then** it writes to standard output.
4. **Given** a damaged input, **When** the tool is run, **Then** it reports the errors of story 2 and exits with the status the exit-status table gives.

---

### User Story 6 - Choose the look of text output (Priority: P2)

A user who writes text RIB can ask for tab-indented blocks (`indented`), for one line per request (`wide`), or both, with `Option "rib" "string asciistyle"` or `RIASCIISTYLE`. With neither, the output stays as it is.

**Why this priority**: a PRMan output convention the maintainer selected; low risk, small value.

**Independent Test**: write one scene with each flag combination; check the indentation by block depth and that the default bytes are unchanged.

**Acceptance Scenarios**:

1. **Given** `indented`, **When** a program writes text RIB, **Then** each request is preceded by tabs equal to its block depth.
2. **Given** no style, **When** it writes, **Then** the bytes are what they are today.
3. **Given** an unknown flag, **When** it is set, **Then** one warning is given and the known flags still apply.
4. **Given** binary output, **When** a style is set, **Then** the style is ignored.
5. **Given** a Python or Lua program that sets the style (FR-026), **When** it writes text RIB, **Then** the output follows it; without a style the binding writes what it writes today.

---

### User Story 7 - Nothing changes for text RIB (Priority: P1)

A user who never meets binary RIB, sets no new option and no new variable, sees no change: every image, file, hash and `ribOut` output is byte for byte what it is today.

**Why this priority**: the spec adds a reader and a writer to the most shared parser of the project.

**Independent Test**: the byte oracle (`tools/oracle.py --spec specs/073-binary-rib`) over the shared scene corpus on macOS and Linux, the `-L rib_parse` and `-L architecture` labels, and the six UTF-8 comment scenes.

**Acceptance Scenarios**:

1. **Given** any text scene, **When** it is parsed or written with no new option or variable, **Then** the result equals the starting tree's.
2. **Given** the six teapot scenes with UTF-8 comments, **When** they are read, **Then** they parse as today.
3. **Given** a RunProgram of a text generator, **When** it is expanded, **Then** its end marker works as today.

---

### User Story 8 - Ask the build what RIB it can read and write (Priority: P2)

A program that drives `orender` (a Blender add-on, a farm submitter) asks `orender --capabilities` which RIB encodings, compressions and text styles this build handles, before it chooses how to write a scene.

**Why this priority**: spec 067's machine interface is how such programs learn what a build supports; a build that cannot read or write gzip must say so (the tree requires zlib today, so the guarded case is checked at the format-list header).

**Independent Test**: run `orender --capabilities --json` and validate it against the 1.1.0 schema; compare the fields with the build's options.

**Acceptance Scenarios**:

1. **Given** a build with zlib, **When** the report is asked for, **Then** it lists `binary` and `ascii` formats and `gzip`; a build compiled without `HAVE_ZLIB` omits `gzip` (FR-028; checked at the header, because the tree itself always has zlib).
2. **Given** the text report, **When** it is printed, **Then** one line states the same facts.
3. **Given** a consumer written for schema 1.0.0, **When** it reads a 1.1.0 report, **Then** it ignores the new field, as the guide's reading rules say.
4. **Given** `orender --events`, **When** a render runs, **Then** its objects still say `"1.0.0"`.

---

### Edge Cases

- A top-bit byte inside an ASCII quoted string, its escape, or a `#` comment is text, not a token (UTF-8 names and comments).
- `0377` at a position where a token may start ends the RunProgram stream; `0377` inside a number, string, array or definition is data. The end marker wins over Table C.1's "reserved" rule at a token start.
- A number token with 1 to 4 value bytes and 0 to 3 fraction bytes (all 16 forms); the most negative value of each width; a fixed-point value; a double that does not fit a float (narrowed like every number).
- A string of 0, 15, 16, 255, 256, 65 535 and 65 536 bytes (every length-field width); an array of 0 floats.
- A 1-byte and a 2-byte string token; token 0; the highest token; a redefinition; a token defined by an encoded string and by a plain one; a definition whose string is itself an interpolation.
- Request code 0 and 255; a redefinition of a code to another request; 256 distinct requests.
- A chunk boundary inside every kind of token, in a gzip stream, and at the end of the input.
- A binary string holding a NUL byte (D5), a string that is not valid UTF-8, a very long `ReadArchive` file name (the 256-byte name buffer), an archive that includes itself, deep nesting.
- A parameter list that mixes encoded and plain names, values and arrays (`"P"` with a `0310` array; a text array of numbers where `0310` could stand).
- A binary request the text grammar would reject (wrong argument count): the same error as in text.
- `Option "rib" "format"` after `RiBegin`, in a writer already open, and inside an archive writer (D6).
- A writer whose destination is a pipe (`|program`), standard output, or a file whose name ends in `.gz`.
- `RIFORMAT=binary` in the environment of a RunProgram child writing to its standard output (the child inherits it).
- A geometry file with no top-level block (an empty file, only comments, only requests), with two blocks, with a request outside its block, with no identifier, with an identifier that is not the name asked for, with a block that the file never closes, and with an `AttributeEnd` that closes nothing (it must not close the caller's block).
- A geometry file in the old form: the wrapper alone, and with an `ObjectBegin`/`ObjectEnd` pair of its own inside the block (that pair is forwarded, the wrapper's is not); the deprecation warning once per file however many statements read it.
- A geometry file that reads another (`Geometry` inside the block): each has tracking of its own and the outer file's is intact afterwards; a file that asks for itself; a chain of more than 32.

## Requirements *(mandatory)*

### Functional Requirements

**Reading**

- **FR-001**: Every reader MUST decode every compressed token of Table C.1 (numbers and fixed-point numbers, short and long strings, singles, doubles, encoded requests, request definitions, string definitions, string uses, float arrays) in a plain file, a gzip file, standard input, a descriptor (`|N`), a `ReadArchive` (both archive paths), a RunProgram or `DelayedReadArchive` stream and `.orenderrc`. "Every reader" is the renderer, `orender-wire` and every other caller of `ribParse`.
- **FR-002**: Text and binary tokens MUST mix freely at any token boundary, within a request and within a parameter list or array.
- **FR-003**: The top-bit rule MUST NOT apply inside an ASCII quoted string and its escapes, inside a `#` comment, or inside the bytes that belong to a compressed token. A byte from `0200` up where a token may start and that is no valid token is `badtoken`.
- **FR-004**: Decoded values MUST be the values the writer put in: a single is the same float, a double is narrowed to float like every number, an integer or fixed-point number is its exact value (the value bytes as a signed integer divided by 256 to the number of fraction bytes), and a float array makes the same values as a text `[ ... ]` of them. No value passes through decimal text. A NaN or an infinity in a single or a double is delivered as it is, like any other value.
- **FR-005**: An encoded string MUST give the same string as the ASCII string of the same characters, with no escape processing. An embedded NUL is handled as D5 says.
- **FR-006**: An encoded request MAY stand for any request the text grammar accepts, `ReadArchive` included (today matched only by the lexer, with its file name in a fixed buffer). A request's arguments are checked as in text.
- **FR-007**: A string defined with `0315` or `0316` (given encoded or plain) MUST be usable wherever a string is, through `0317` or `0320`, for every request's string arguments and values; an undefined token is `badstringtoken`.
- **FR-008**: Request codes and string tokens MUST be scoped to their file: a fresh, empty table at every `ribParse` call and every `ReadArchive` (both archive paths), dropped on return, with a nested file neither seeing nor changing its parent's table (D1; RISpec defines no lifetime).
- **FR-009**: The decoded result MUST NOT depend on where the input's chunks end, including a one-byte chunk and a token that spans a gzip block.
- **FR-010**: The RunProgram end marker `0377` MUST keep its meaning where a token may start and MUST NOT be seen inside a compressed token's bytes.
- **FR-011**: The `Geometry "name"` statement, in the renderer (`loadAndExecuteNamedGeometry`) and in `orender-wire` (`CRibGeometryContext`), MUST read the file `name.rib` of the geometry search path whole with the one RIB reader, in any form (plain, gzip, text, binary, mixed), and execute it as written. The file is a RIB Entity File (RISpec 3.2 Appendix D.2): one top-level `AttributeBegin`/`AttributeEnd` block whose first entry is `Attribute "identifier" "name" ["name"]`, with an optional `Bound`; the block, the identifier and the `Bound` are executed as written. The line scan, the temporary file and the preview's own messages go; the circular-include check, the depth limit of 32 and "Could not open geometry file" stay in the callers. The Scene Interface reports, with the texts of `contracts/entity-file.md`: an identifier that is not the name asked for (warning, loads), a missing identifier (warning, loads), no top-level block (error), more than one block (warning, all load), a request outside the block (warning, executed), a file that ends inside its block (error, the reader closes it) and an `AttributeEnd` that closes nothing (error, not executed, so it cannot close the caller's block). The old `ObjectBegin "name"` wrapper MUST still load for one release, with one deprecation warning per file, and then goes; its pair is not forwarded. All eleven files of the tree MUST be converted to entity files by deleting only the wrapper lines; the two test models (`test_geometry.rib`, renamed `test_cube.rib`, and `test_object.rib`) MUST move to `tests/geometry/`, so that they are no longer installed with the shipped geometry. For a text file the scene it gives is the one it gave (the existing geometry scenes and the byte oracle are the check).
  - Mechanism: `ribParseEntity(fileName, geometryName)` in `src/ri/parse/rib.{h,y}` (research R12). No name selection, no skip flag, no muted message, no change of `ri.cpp` or of the lexer; the parser follows the blocks the file opens, to report what it holds, and refuses only the wrapper pair and a stray `AttributeEnd`. openRender's reading of Appendix D.2 (what it does not check: the header hint, the `Bound`, the identifier being first, the origin) is in `contracts/entity-file.md`.
- **FR-012**: The four binary errors of Table C.2 MUST be reported, with the specification's name in the message, through the existing diagnostic codes and `RIE_*` values and with **no new `RIE_` value** (`ri.h`, `riVocabulary.h` and `riTokens.cpp` stay in step, gotcha 22). The message gives the file (`<stdin>` for standard input, `|N` for a descriptor) and a byte offset. D4 maps the names to codes.
- **FR-013**: After an error the scanner MUST resynchronize by discarding input up to the next request token (a text request name or an encoded request) and go on, losing no more than that one request. Whether the first error stops the parse is for the existing error handler (`ErrorHandler "abort"`), as in text.
- **FR-014**: A malformed or hostile stream MUST NEVER crash, read outside its input, overflow a fixed buffer (the `ReadArchive` name included) or allocate without bound. A length is checked first against the documented limit (D11, `CODE_LIMIT`) and then, for a stream of known size, against what remains (`protocolbotch`); a claim of 2^32 bytes is refused. A truncated token is `protocolbotch`.
- **FR-015**: A fuzz test MUST cover the decoder and the `ReadArchive` path, in a sanitizer build.

**Writing**

- **FR-016**: `Option "rib" "format" ["ascii"|"binary"]` MUST select the encoding of RIB written by `CRibOut`, before `RiBegin` (`ri.cpp`) and in the writer, like `"compression"` today. `"ascii"` is the default. An unknown value is an error naming it, as for `"compression"`. The tokens are declared wherever `compression` is declared and in every place a token needs (gotcha 22, the declaration sets), and a scene that carries the option renders as it does today (D6).
- **FR-017**: Binary output MUST combine with gzip, by the existing means (the `"compression"` option, a `.gz`, `.z` or `.Z` name).
- **FR-018**: Binary output MUST encode numbers, strings and float arrays in the compressed forms, define each request name used and each repeated string once and refer to it afterwards (D3), and keep the structure comments and `ArchiveRecord` text as readable text. The RunProgram end marker a generator writes at `RiEnd` MUST stay a raw `\n\377` after a complete request.
- **FR-019**: Binary output MUST be produced by a byte-oriented path of its own, never by formatted text, and MUST NOT truncate a string or array at any internal buffer size.
- **FR-020**: Writing binary RIB and reading it back MUST give the same RI calls as the program made, value for value (floats exactly; integers exactly up to 2^24, beyond which the project's float representation already limits them). The call log of the binary round trip equals the call log of reading the original text.
- **FR-021**: An archive written during a render (`ArchiveBegin`) MUST follow the same option and environment as any other writer, and a binary archive MUST be read back by `ReadArchive` and `RiReadArchive`.
- **FR-022**: The environment variables `RIFORMAT` (`ascii`, `binary`) and `RICOMPRESSION` (`gzip`, `none`) MUST set the writer's defaults; an `Option` given in the program wins; an unrecognised value is one warning and the default (D7).
- **FR-023**: `Option "rib" "string asciistyle"` (`indented`, `wide`, both comma-separated) and `RIASCIISTYLE` MUST be accepted for text output. The default output stays byte for byte what it is today. D8 settles what `wide` means, given that the default already writes one line per request.

**Converter**

- **FR-024**: A new program `ribconvert`, built and installed with a man page, MUST read any RIB (text, binary, mixed, gzip) and write text, binary or gzip (`-a/--ascii`, `-b/--binary`, `-z/--gzip`; an output file with `-o/--output`, or `-` or none for standard output; `RIFORMAT` and `RICOMPRESSION` as the defaults), report errors and exit as the exit-status table says. It MUST convert tokens and parse nothing: no renderer, no Scene Interface writer, no declarations and no shader lookup, so every statement (`IfBegin`, `ElseIf`, `Else`, `IfEnd`, `Procedural`, a request nothing knows, a parameter that is not declared) and every comment (`#`, `##`, `#!`, the input's header) is written as it is, in order, and `ribconvert` adds no header. A number from a binary input MUST be written as the shortest decimal that reads back as the same float, so that text to binary to text to binary keeps every float bit; a NaN or an infinity in a binary input is one error. `ReadArchive` MUST be written as it is; under `-i/--inline-archives` the archive takes its place, searched in the `-I/--archive-path` directories (repeatable, in the order given), then the working directory, `RIBS` and the installed ribs directory, nested to a depth of 32, and a missing or self-including archive is one error that leaves the statement in place. An error in a binary stream stops the run and keeps the output written so far (exit 255).
- **FR-025**: The converter MUST depend on the Scene Interface alone (no renderer core: `SceneInterface_NoCoreInclude`), like the preview does.

**The rest**

- **FR-026**: The Python and Lua bindings MUST take the output controls and write binary RIB themselves, as follows.
  - `Begin` resolves, in this order: a stored `Option("rib", ...)` given before it (keys `format`, `compression`, `asciistyle`; these are stored and not written into the file, as the C writer consumes them; any other `rib` key is written as today), then `RIFORMAT`, `RICOMPRESSION` and `RIASCIISTYLE`, then the default. An unrecognised value is one warning and the default. A `format` set after `Begin` applies to the next `Begin` (D6).
  - Binary output opens binary streams (Python: `sys.stdout.buffer`, `"wb"`, a pipe without text mode; Lua: `"wb"` and the pipe as given), keeps the header comments as text, and follows the encoding policy of the C writer (D3, written once in the guide).
  - Python compresses with its `gzip` module. Lua has no gzip: with gzip asked for, one warning is given and the output is uncompressed. Binary output from Lua needs Lua 5.3 or newer (`string.pack`); an older interpreter gives one warning and writes text.
  - With no `asciistyle` set, the bindings keep today's two-space indentation; once one is set it has the C writer's meaning (`indented` is tabs, otherwise flush left, `wide` changes nothing).
  - With no option and no variable a binding's output MUST equal today's (`Bindings_FirstScene_Python` and `_Lua` still pass), and a binding's binary output MUST read back to the same calls as its text output.
  - The Python and Lua binary output of the same calls MUST be byte-identical, the `##CreationDate` line aside.
- **FR-027**: With no binary input, no new option and no new variable, every image, data file, hash and `ribOut` output MUST be byte for byte identical to the starting tree (the byte oracle, macOS and Linux), with no threshold widened and no image or data reference re-captured (the declared-set reference of spec 038 grows by the two new names, an approved edit). The six UTF-8 comment scenes and the end marker of a text RunProgram MUST work as today. Two exceptions. The `schema` string and the new `rib` object of `orender --capabilities`, which FR-028 steps. And GitHub #528 (decided 2026-12-31, fixed in Phase 2): an `Attribute` or `Option` parameter whose inline type differs from the declared type of its name (`"string transmission"` given to `transmission`, declared `int`) is written with its inline token and its own value, where the starting tree wrote the string's address, so the `ribOut` text of `tests/shadow/scenes/four_maxdepth_surface_{reyes,raytrace}_rslo.rib`, which was not a function of the file, now is one. Where the inline type equals the declared one (`"integer transmission"`) the text is the starting tree's byte for byte; the two manifest lines of those scenes move from `unstable` to recorded bytes, and no image, oracle record or other reference moves. An inline-declared name that is declared nowhere is not part of it (GitHub #544, still open).
- **FR-028**: `orender --capabilities` MUST report the RIB encodings its build handles: a required top-level object `rib` with the string arrays `formats` (`["ascii","binary"]`), `compressions` (`["gzip"]` when `HAVE_ZLIB` is defined, as it always is in this tree; `[]` otherwise) and `asciiStyles` (`["indented","wide"]`), and one `RIB:` line in the text report. This is an additive MINOR step of the capabilities schema only, 1.0.0 to 1.1.0: the `schema` of the capability report says `"1.1.0"`; `--events` and `sloinfo --json` are unchanged by this spec (each tool keeps its own number). `capabilities.schema.json`, the guide (its statement of which output is at which number), the test that pins the capability report's number, and `MachineInterface_DocPaths` with its mutation run MUST be updated together.
- **FR-029**: The documents MUST be updated: `docs/RI_API.md`, `DEVNOTES_DETAILS/RIB_GUIDE.md`, `man/` for the converter and for `orender` if it changes, and the project's own notes. The Application Note #9 row of the docs site (`application-notes/an-09/index.md`) is written by orender-docs-and-site from the spec landing notice that the coordinator sends; no task of this spec edits the site, and no test or developer document points at it. No test requires a release file to state anything; a fact a test needs a document to state goes in `docs/constraints/073-binary-rib.txt`.

### Key Entities

- **Binary token**: a byte with the top bit set that starts a compressed value, request or definition, with the bytes that belong to it.
- **Definition table**: the request codes (at most 256) and string tokens (1 or 2 bytes) a stream has defined so far; its scope is D1.
- **Stream**: one input of `ribParse` (a file, standard input, a descriptor, an archive, a generator's output), plain or gzip, text, binary or both.
- **Output form**: the choice of encoding (text or binary), compression (none or gzip) and text style (indented, wide), resolved from the writer's `Option`, then the environment, then the default.
- **Binary error**: one of `badripcode`, `badstringtoken`, `badtoken`, `protocolbotch`, with the file and byte offset.
- **Conformance vector**: a hand-built byte string for one form of Table C.1 or one error of Table C.2, with its expected call log.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every form of Table C.1, every width boundary (value bytes 1 to 4, fraction bytes 0 to 3, length fields of 1 to 4 bytes, 1 and 2 byte tokens) and each of the four binary errors of Table C.2 has a conformance vector whose result is checked, in plain and gzip input.
- **SC-002**: Every visual test scene, converted to binary, renders byte-identical to its text form on reyes, zbuffer and raytrace; a scene that mixes text and binary does too. The visual-scene conversion runs as a nightly-only test (it converts with `ribconvert`, renders and compares with the `visual` label's own metric at its threshold).
- **SC-003**: Reading every conformance vector and every converted scene at chunk sizes 1, 2, 3, 7 and whole gives identical call logs.
- **SC-004**: A binary round trip of every scene written by the test programs equals the original call log, value for value, for every request `CRibOut` supports.
- **SC-005**: A truncation at every byte of each vector and a fuzz run of at least one million inputs on a sanitizer build end with no crash, no sanitizer report and no allocation beyond the stated limit; every refused input gives one named error.
- **SC-006**: With no binary input and no new option or variable, the byte oracle over the shared scene corpus, on macOS and Linux, and the `ribOut` outputs of the existing tests equal the starting tree's; the six UTF-8 comment scenes and the end marker of a text RunProgram are unchanged.
- **SC-007**: On the largest mesh scene of the visual set, binary output is at most 60% of the size of the text, before gzip.
- **SC-008**: The labels `-L rib_parse` and `-L architecture` pass; the determinism sweep needs no new entry unless clarify asks for one.
- **SC-009**: The Python and Lua binary output of the same scene is byte-identical (the date line aside) and reads back to the same calls as their text output; with no option and no variable both bindings write what they write today.
- **SC-010**: The capability report validates against the 1.1.0 schema, names the encodings the build handles, and the format-list header lists `gzip` exactly when `HAVE_ZLIB` is defined (a unit test compiles it both ways; the tree itself always has zlib).

## Assumptions

Recommended defaults for the maintainer to confirm. Each is also a question in the stage report.

- **D1 (definition scope)**: decided by the maintainer's rule. RISpec defines no lifetime (the RISpec section), so one fresh table per file, as FR-008 says. The cost: a file that relied on its parent's definitions reports `badripcode` or `badstringtoken`; the same file read alone reports the same.
- **D2 (where to decode)**: chosen by the plan: a pull decoder in the scanner's input layer that hands a number to the grammar as its bit pattern (`research.md` R1 and R2).  Originally left to the plan. The requirements are FR-004 (no value through decimal text) and FR-009 (chunk independence); the issue recommends handing the value to the grammar's number token directly.
- **D3 (writer choices)**: an integral value that fits is written as an integer token, any other value as a single (never a double); a parameter-list array of numbers as a `0310` array; a request is defined on its first use, in first-use order; a string is defined at its second use and never when that would not shrink the file. Exact thresholds are the plan's.
- **D4 (error mapping)**: `badtoken`, `badripcode` and `badstringtoken` report `CODE_BADTOKEN`; `protocolbotch` reports `CODE_SYNTAX`; a refused size reports `CODE_LIMIT`. Stopping at the first error (Appendix C's third mode) is not new: it is `ErrorHandler "abort"`.
- **D5 (embedded NUL)**: a binary string with a NUL is truncated at the NUL with one warning (the project's strings are C strings), not refused. Alternative: `protocolbotch`.
- **D6 (when the format is read)**: the format, like the compression, is read when a writer is created. An `Option "rib" "format"` given after `RiBegin` applies to the writers created afterwards (an `ArchiveBegin` archive), not to the open one. A scene rendered by `orender` that carries `Option "rib"` behaves as it does today.
- **D7 (environment)**: the C writer and the bindings read `RIFORMAT`, `RICOMPRESSION` and `RIASCIISTYLE`; a RunProgram child inherits them.
- **D8 (`wide`)**: openRender's text output already puts one request on one line, so `wide` is accepted and changes nothing; `indented` is the only style with an effect. PRMan's default "approximate line length" is not implemented.
- **D9 (bindings)**: decided (FR-026).
- **D10 (capabilities)**: decided (FR-028). The #405 rule gives each tool its own number, so only the capability report's `"1.0.0"` moves; the guide's header and its statement that the event stream and the capability report "share one" number are rewritten, and Phase 7 re-reads the guide as master has it after #405 (PR #497, merged) before writing.
- **D11 (limits; decided)**: a string is at most 64 MiB (2^26 bytes) and an array at most 2^26 elements; a larger claim is `CODE_LIMIT`. The size limit is checked first (`CODE_LIMIT`); then, for a stream of known size (a plain file), a length within the limit that exceeds what remains is refused at once as `protocolbotch`. Allocation never exceeds the bytes actually read plus one 64 KiB step. The values are named constants, documented and tested on both sides of each.
- **D12 (what the converter keeps; revised and approved in phase 5)**: everything. `ribconvert` is a token-level converter, so the lexer's habit of dropping `#` comments does not reach it: every comment is written in its place (in binary output too: the comment is a text token of the stream), `ReadArchive` stays a statement, and the program writes no header of its own. `ArchiveRecord` is not a statement of the grammar, so no rule for it is added to `rib.y`. Documented in the man page.
- **D13 (converter command line; amended 2026-12-30 for constitution IV, and in phase 5)**: `ribconvert [-a | --ascii | -b | --binary] [-z | --gzip] [-i | --inline-archives] [-I <dir> | --archive-path <dir>] [-o <file> | --output <file>] [<input> | -]...`, parsed getopt_long style (so `-bz` and `--output=file` work; `--` ends the options): several inputs make one output stream in the order given; no input or `-` reads standard input; no `-o` or `-o -` writes standard output; with neither `--ascii` nor `--binary`, `RIFORMAT` decides, then text; with no `--gzip`, `RICOMPRESSION` decides, then none; there is no style flag and `RIASCIISTYLE` is not read (the text written is the input's own); `-h` or `--help` prints the usage and exits 0. Giving both `--ascii` and `--binary` is a usage error. Exit status as the exit-status table: 0, 1 for a usage error, 255 for a reported error.
- Reading never needs an option: a reader tells the encodings apart by the byte.
- Integers above 2^24 stay inexact (a float is the number type of every RIB value, text included). This is noted in the guide, not fixed here.
- Windows is not a target of this spec; no Windows-specific path is removed or tested.
- The `ReadArchive` file-name buffer overflow is fixed as part of FR-014 because a binary long string can reach it; the text form's behaviour for a name that fits is unchanged.

### Out of Scope

- PRMan's later RIB features: `RiBegin` with a renderer name and arguments, `fullybuffered`, RIB in zip archives.
- A change to the text grammar or to the string escapes of gotcha 57.
- Integer precision above 2^24.
- Writing `Procedural` statements in `CRibOut` (an error as today; GitHub #496).
- Rib filter plug-ins (`-rif`).
- The `CRibOut` scratch-buffer bug, GitHub #380, and the Python and Lua bindings' lack of string escaping (they quote without escapes; binary strings need none). Both are separate.

### Files shared with specs 045 and 064 (merge conflicts to expect)

Specs 045 (compiler and shading) and 064 (hiders and renderer core) run in parallel. This spec's own files are in the Scene Interface (`src/ri/parse/rib.l`, `rib.y`, `ri.cpp`, `src/ri/output/ribOut.{h,cpp}`), a new converter directory, `src/preview/libribpreview/ribGeometryContext.cpp` and `tests/unit/rib_parse/`. The files the three specs can all touch:

- `.specify/feature.json` (tracked, one line; every spec branch rewrites it: keep the later spec's value on merge);
- `CLAUDE.md` (a gotcha and a Recent Changes entry each), `NEWS.md`, `DEVNOTES.md` and the root `CMakeLists.txt` version marker (each spec's completion PR raises it);
- `tests/CMakeLists.txt` (the new test directories), `tests/ci/*` lists, `docs/constraints/`;
- `src/common/riVocabulary.h`, `src/common/riTokens.cpp` and `src/ri/parse/ri.h` (the token triple, if a token is added), `src/ri/state/declarations.cpp` and `CRibOut::declareDefaultVariables` (the declared set);
- `src/ri/render/rendererContext.cpp` (renderer core, in 064's area) only if the `Geometry` reader or `RiReadArchiveV` changes (FR-011);
- `src/ri/render/capabilities.cpp`, `src/orender/capabilityReport.cpp`, `capabilityReport.h`, `capabilities.schema.json`, `DEVNOTES_DETAILS/MACHINE_INTERFACE.md` (#405, merged, edited the same lines), and the test that pins the capability report's number (D10: 064 may touch the hider listing in the same report);
- `src/python/prman.py`, `src/lua/prman.lua`, `docs/RI_API.md` and `tests/bindings/` (FR-026; no other spec is expected there).
