# Research: Binary RIB, Read and Written

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-29, master `fb1dc405` (origin master was `2938738c` when checked)

Every fact below was read from the tree named; no build or test was run (the stage runs none). Section A is what was measured, section B the
decisions (R1 to R18) with their alternatives, section C the questions for the maintainer.

## A. Measured facts

**A1. The readers.** Every RIB reader ends in `ribParse` (`src/ri/parse/rib.y`, near line 3224), which opens its input with `gzopen`/`gzdopen`/`fopen` and sets the
global `ribin`. The call sites: `rendererContext.cpp:7042` and `:7049` (`RiReadArchiveV`: a located file, or `-` and `|N`), `rendererContext.cpp:6438` (the
`Geometry` statement's extracted text), `ri.cpp:487` and `:491` (`.orenderrc`, once for `CRibOut` with a `CRiStandardSession` and the arena, once in the renderer),
`ribGeometryContext.cpp:840` and `:901` (the preview's twins of the two renderer sites), `previewContext.cpp:212` (`orender-wire` itself). `RunProgram` and
`DelayedReadArchive` reach it through `RiReadArchiveV` (`ri.cpp:1810` to `1870`: a pipe is passed as `"|fd"`), so a RunProgram stream is a `ribParse` of a
descriptor. `-P:N` servers read no RIB: the scene is replayed over the network protocol, and the "`-P:N` temporary file" of the issue is the `Geometry`
statement's `osTempname` file (`rendererContext.cpp:6438`).

**A2. The scanner.** `rib.l` is 311 lines. `YY_INPUT` is defined only `#ifdef HAVE_ZLIB` (`gzread((gzFile)ribin, buf, maxlen)` inside a `CInterruptibleRead`
scope, with the spec 067 cancel rules); without zlib flex's default `fread` is used. A file switch happens in four places, each of which saves or restores
`ribin`, `ribFile`, `ribLineno` and the flex buffer: the `ReadArchive` rule (pushes a `TRibFile`), the `<<EOF>>` rule and the `\377` rule (pop it), and
`ribAbandonArchives()` in `rib.y`; plus `ribParse` itself, which saves `ribin`, `ribFile`, `ribLineno`, `ribStack` and the buffer when it is nested
(`ribDepth > 0`). The `\377` rule (`yyterminate()` at depth 0, a pop otherwise) sits before the catch-all `.`, which returns `RIB_UNKNOWN_CHARACTER` (#373).
The string rule is `\"([^\"\\]|\\(.|\n))*\"` and a string may span lines; `#!.*` is a structure comment, `#.*` a comment. The `ReadArchive` rule copies the quoted
text with `strcpy` into `char fileName[256]`: a name of 256 bytes or more overflows the stack (a fixed buffer today, on hostile input).

**A3. flex's own input call cannot decode binary.** The installed flex is 2.6.4. In the generated scanner (`build/src/ri/lex.rib.cpp`, line 2664) `yyinput()` returns `0`
at the end of the input, and `0` is also a NUL byte read from the buffer, so a decoder that pulled bytes with `input()` could not tell the end of a file from
a zero byte (a float 0.0 is four of them). The scanner also has `%option noinput nounput`; only `noinput` would have to go.

**A4. The grammar's recovery already does what Table C.2 asks.** `rib.y` ends its request list with an `error` production whose comment says `riberror()` has
already reported it and `yyerrstatus` is 3, so the tokens that follow are discarded silently until one that can start a request. `riberror()` prints "RIB Parse
error" through `error(CODE_SYNTAX, ...)` (unless a cancel was requested). A binary error that returns `RIB_UNKNOWN_CHARACTER` therefore resynchronises to the next
request with no grammar change; what it would add is a second, generic message.

**A5. The writer.** `CRibOut` (`ribOut.cpp`, 2488 lines) has 346 `out(` call sites; the only directives in their format strings are `%d` (47), `%i` (50),
`%g` (324) and `%s` (357). Every `%s` of a string value is `ribQuoted(x).c_str()`, except the filter names (`"PixelFilter \"%s\" ..."`: a constant inside literal quotes) and the two header comments
(`##Creator`, `##CreationDate`). `out()` and `vout()` format into `scratch` (`ribOutScratchSize` = 1000) with `vsnprintf` and write `l` bytes where
`l` is the length the formatting **would have had**: a request that formats to more than 999 bytes writes `l` bytes from a 1000-byte buffer. That is GitHub
#380, open; it is not changed here (the ASCII output stays what it is: FR-027) and the binary path does not use `scratch`. The text writer has no block depth:
`CRibAttributes` tracks only `uStep` and `vStep`.

**A6. Options.** `preferCompressedRibOut` (an `int`, default `FALSE`, defined in `ribOut.cpp:45`) is set by `CRibOut::RiOptionV` (inside a writer) and by `RiOptionV` in `ri.cpp`
when `renderMan == NULL` (before `RiBegin`); `CRibOut`'s constructor reads it (`ribOut.cpp:111`). A name that ends `.gz`, `.z` or `.Z` is compressed regardless. In a rendered
scene `Option "rib"` is an unknown option: `rendererContext.cpp:2496` reports `Unknown option: "rib"`, so the render path is untouched by this spec. The tokens
`RI_RIB` and `RI_COMPRESSION` live in the triple `src/ri/parse/ri.h:289-290`, `src/common/riVocabulary.h:250-251` and `src/common/riTokens.cpp:208-209`; `RI_BINARY`
("binary", the `dice` attribute value) exists already and is the right string for `format`. `"compression"` is declared in `declarations.cpp:150` and in
`CRibOut::declareDefaultVariables` (`ribOut.cpp:2408`); `"format"` and `"asciistyle"` are declared nowhere, and no scene, test or example in the tree uses a bare
`"format"` parameter (searched `examples/`, `tests/`, `shaders/`), so declaring them as strings changes no existing parse.

**A7. Back-ends.** `RiRegisterBackEnd(key, factory)` and `RiBeginBackEnd(key, argument)` (`ri.cpp:298`, `riHooks.h:42`) start a light session: a `CRiStandardSession`, `RiInit()`,
the factory's context installed, with **no `.orenderrc`, no displays and no network**. `RiBegin(name)` with a file name resolves `CRibOut` through the other hook
(`RiRegisterRibOutFactory`) and then reads `$ORENDERHOME/.orenderrc` if the variable is set, so a converter that used it would put the user's startup options
into its output. `CRibOut` is built into `libRIBOut` (`ribOut_sources`, `src/ri/CMakeLists.txt`), which already links the parser and builds without the renderer core;
`CRibOut` tracks the basis steps itself (`getBasisSteps`), so parsing through it validates `PatchMesh` correctly. `man/*.1` is installed by a glob.

**A8. The `Geometry` statement.** `CRendererContext::loadAndExecuteNamedGeometry` (`rendererContext.cpp:6380` to `6458`, with the helpers `isLineObjectBeginWithName` and
`lineStartsWith` in the anonymous namespace above it, 6347 to 6378) opens the file with `fopen`, copies the lines between the matching `ObjectBegin "name"` and its
`ObjectEnd` (by line prefix and a depth count) to a temporary file and `ribParse`s that. `CRibGeometryContext::loadNamedGeometry` (`ribGeometryContext.cpp:797`
to about `:905`) is its twin. Both keep a circular-include stack (32 deep). Neither handles gzip or binary; both copy the original text, so a text object keeps its
full numeric precision.

**A9. The bindings** (`src/python/prman.py`, 600 lines; `src/lua/prman.lua`, 762) write RIB text themselves through one `_write`/`_to_rib`, two-space block indent
always, no string escaping; `Option("rib", ...)` before `Begin` is dropped, after it is written into the file. `Bindings_FirstScene_Python` and `_Lua` pin the output
byte for byte against `tests/bindings/first_scene.rib`; `docs/RI_API.md` generates its call table from the sources (`Docs_RiApiTable`).

**A10. The capability report** (spec 067): `capabilities.cpp` (renderer core) fills `SCapabilities`; `capabilityReport.cpp` writes it (text and `--json`, the string
`"1.0.0"` at line 144); `capabilities.schema.json` has a title "orender --capabilities --json 1.0.0" and a required list; `test_capabilities_cli.cmake` pins `"1.0.0"`.
The guide as the #405 worktree leaves it (not merged): header lines "Schema version of orender (the event stream and the capability report): 1.0.0" and "Schema version
of sloinfo: 1.1.0", `schema` rows at lines 81, 315 (orender) and 341 (sloinfo), and a closing paragraph that says each program has its own number and that "the event stream and
the capability report of `orender` share one". That last clause is what this spec changes.

**A11. Other specs** (their worktrees, 2026-12-29): 064 does not edit `capabilities.cpp` or `rendererContext.cpp` and expects 073 in the first; 045 touches `src/libshader/` only.

## B. Decisions

### R1. Where to decode (D2): a pull decoder in the input layer
**Decision.** `CRibInputFilter` (`ribInputFilter.{h,cpp}`) reads from the source (`gzread` or `fread`) into its own buffer, decodes with ordinary blocking pulls (so a token that spans
any number of reads is simply read on), and gives flex text through `YY_INPUT`. It is defined for builds with and without zlib. One instance per file.
**Rationale.** The issue names the input layer; A3 rules out decoding inside actions with `input()`; the filter's own end-of-input is a value (-1), so a NUL is a byte;
chunk independence (FR-009) is a property of a pull decoder; tables per file (FR-008) follow from one instance per file; the grammar and every text rule stay as they are.
**Alternatives.** (a) Actions that read the rest of a token with `input()`: A3. (b) A flex rule per fixed-length form (`\200`...): long strings and arrays have data-dependent
lengths a regular expression cannot count. (c) Decode in the grammar: about 150 productions and a second tokenizer. (d) Read the whole file first and convert it: breaks
standard input, pipes and RunProgram streaming, and allocates the file.

### R2. How a decoded number reaches the grammar (FR-004)
**Decision.** The filter writes the marker byte `\001` and the 8 lower-case hex digits of the IEEE single's bit pattern; a new scanner rule `\001[0-9a-f]{8}` sets `yylval->real`
from those bits and returns `RIB_FLOAT`. An integer or fixed-point value is computed as a double (value bytes as a signed integer, divided by 256 to the fraction-byte
count) and narrowed to float; a double (`0245`) is narrowed to float; a single (`0244`) is taken as it is. NaN and infinities are delivered as they are (Q2).
**Rationale.** No value passes through decimal text; the result equals `(float)atof(text)` for every text number (the same narrowing), which `RibBinary_ValuesEqualText`
checks. Nine bytes of stream per number is the cost; a float array is 9 bytes of text per 4 of input, bounded by the 16 KB flex buffer per read.
**Alternatives.** `%.9g` text (exact for singles, but FR-004 says no decimal text); a side queue of floats (an ordering contract between producer and scanner for no gain);
four raw bytes after the marker (NUL and newline in a flex match).

### R3. Strings and encoded requests
**Decision.** An encoded string (short, long, or a use of a defined token) is written to flex as a quoted string with `ribEncodeString` (`common/ribString.h`), which the existing string rule and
`ribDecodeString` turn back into the same bytes; an embedded NUL truncates the string at the NUL with one warning (D5). An encoded request is written as its name followed by one space;
a request is defined by `0314 code <string>` and the name must be 1 to 40 ASCII letters, otherwise `protocolbotch` at the definition. A string that defines a string token or a request may be
given encoded or as an ASCII quoted string (the filter parses the ASCII form with the same escape rules, because the table allows both).
**Rationale.** The request names never have to be listed a second time: the scanner's own rules recognise them, so the table cannot drift from the scanner. `ReadArchive` needs no special
case: its regular expression sees `ReadArchive "name"` with the string adjacent, whether the request and the string were binary or text, and the same is true of every other request
(FR-006). The letters-only rule keeps a definition from injecting a statement into the stream.
**Alternatives.** A request table in the scanner (130 names to keep in step, with a drift test); pushing the name through `yy_scan_string` (flex's push-back is a fatal error when
the buffer is full).

### R4. Floats arrays
**Decision.** `0310` to `0313` with a 1 to 4 byte count make `[`, one `\001xxxxxxxx` per element and `]`. The elements are decoded as the filter's output is drained, never all at
once, so a claimed count costs only the bytes actually read. A count above the limit (R7), or above what the known remaining size can hold, is refused (`CODE_LIMIT`); a stream that ends inside an array is `protocolbotch`.

### R5. Errors, resynchronisation and their order
**Decision.** The four Table C.2 names map as D4 says: `badtoken`, `badripcode` and `badstringtoken` are `CODE_BADTOKEN`, `protocolbotch` is `CODE_SYNTAX`, a refused size `CODE_LIMIT`. The
filter does not call `error()` itself, because it runs ahead of the scanner by up to one flex buffer and the handler may abort: it queues a record (kind, byte offset, the byte or the length)
and writes the marker `\002`; a scanner rule for `\002` pops the record, reports it with the file name and the offset, and returns `RIB_UNKNOWN_CHARACTER`, after which the existing
`error` production discards tokens up to the next request. The message reads `badripcode at byte 1234 of "scene.rib": request code 17 is not defined`. A flag set by that rule makes the
one `riberror()` call that follows stay silent (so each error is one named message). While a resynchronisation is open the filter drops an invalid top-bit byte and reports no further
binary error; it closes when the filter writes an encoded request or an ASCII letter at the start of a token.
**Rationale.** Reported in the order the scanner reaches it, so an earlier request's own diagnostics come first and `ErrorHandler "abort"` stops where the text path would. Memory is bounded
(at most one record per flex buffer's markers) and every refused input is one named message (SC-005).
**Alternatives.** Report from the filter (reorders messages and aborts early); a new grammar token for binary errors (edits `rib.y`, a second recovery path to keep equal).

### R6. Raw marker bytes in text, strings and comments
**Decision.** Outside strings and comments a raw byte `\001` or `\002` in the input is passed to flex as `\006`, which no rule matches, so it is a `RIB_UNKNOWN_CHARACTER` exactly as before; inside
strings and comments every byte is passed as it is. **Rationale.** A text file that today produces the #373 error for a control byte gives the same error afterwards (FR-027), and the markers
can only be written by the filter. `RibInputFilter_AsciiPassThrough` feeds every byte value in every position class and compares the scanner's tokens with the starting tree's.

### R7. The end marker, the reserved range and the limits (D11)
**Decision.** At a token start `0377` is passed through (the scanner's existing rule ends the parse); `0247` to `0307`, `0321` to `0376` are `badtoken`. A string longer than 64 MiB or an array of
more than 2^26 elements is refused with `CODE_LIMIT`; with a known size (a plain file: `stat` at open, minus the filter's offset) a length that exceeds what remains is refused at once as `protocolbotch`
(truncated). Allocation never exceeds the bytes actually read plus one 64 KiB step, whatever the claimed length (Q3 asks the maintainer to confirm the two numbers).

### R8. Per-file filters at every place a file changes (FR-008)
**Decision.** `ribParse` creates the filter after it opens the input and deletes it before it closes it; a nested `ribParse` saves the outer pointer with the other saved statics; the `ReadArchive`
rule creates one and stores the outer in its `TRibFile`; the `<<EOF>>`, `\377` and `ribAbandonArchives` paths delete the inner and restore the outer. `YY_INPUT` reads through the current
pointer. **Rationale.** The same four places already save and restore `ribin`. A test seam (`ribSetInputChunkLimit`, default 0) caps what the filter asks of its source so the chunk tests (1, 2, 3, 7 bytes) run
in the ordinary parser; the gzip tests also write a stream with a flush after every byte.

### R9. ASCII untouched (FR-027) and its cost
**Decision.** With no byte of the input outside `\t \n \r` and `0x20..0x7e` the filter copies the input unchanged and the scanner sees the same bytes in the same chunks of at most flex's request.
The filter tracks the string and comment state byte by byte (a backslash skips one byte, a quote ends a string, `#` ends at the newline). **Cost** is measured in the closing phase (R18); the plan
does not state a number. **Alternative.** A fast path that scans a chunk for a special byte first: not needed unless the measurement asks for it.

### R10. The `ReadArchive` name buffer
**Decision.** The rule's `char fileName[256]` becomes a buffer sized to `ribleng`, and `riLocateFile` receives it as before. **Rationale.** FR-014: the hostile input of A2 is a real overflow today for text and binary alike.

### R11. The writer (D3)
**Decision.** `out()` and `vout()` keep their ASCII bodies behind `if (!binary)`. In binary mode `out()` goes to `CRibBinaryEncoder::format(fmt, va_list)`, which walks the format: literal text is
tokenised (`#...` to the newline is a comment written as it is; `"` opens a string until its closing quote, with the writer's own escapes; `[` and `]` are written as ASCII; a word is a request name; white
space is dropped), `%g` gives the exact `double` of the argument (a float widened), `%d` and `%i` the integer, `%s` the argument text (a quoted string from `ribQuoted`, or the inside of a string the format opened).
Policy: a scalar `%g` whose value is integral, finite, not negative zero and within 32 bits is the shortest integer token, any other scalar a single (`0244`), an array of `%g` a `0310` array, an array with any `%d`
or `%i` the `[` ... `]` bracket form with integer tokens; a request is defined at its first use in order (code 0 up, at most 256, the rest written as ASCII words); a string of 4 bytes or more is defined as a
token at its second use and referenced after, never when the table is full (65,536); the table of strings seen once is capped at the same size. `vout()` (the `ArchiveRecord` and the RunProgram marker) writes raw bytes.
**Rationale.** Exactness (FR-020) needs the argument values, which a format-fed encoder has and a text-to-binary transcoder would not; the ASCII branch is untouched (FR-027); the directives are four. A new
directive in a future `out()` format string makes the encoder refuse (`CODE_BUG`) and the round-trip test over every request fails on it.
**Alternatives.** Rewrite the 346 sites to a typed token interface (rejected: Complexity Tracking); transcode the formatted text (loses the exact values: `%g` keeps six digits).

### R12. The `Geometry` statement (FR-011, Q1)
**Decision.** A new Scene Interface function `ribParseNamedObject(fileName, objectName)` in `rib.y` parses the geometry file **itself**, so the filter, the tables and the offsets are the file's own, and executes
only the body of the object whose `ObjectBegin "name"` matches: the `RIB_OBJECT_BEGIN RIB_TEXT` production that matches sets the selection, nested `ObjectBegin` and `ObjectEnd` count the depth, the `ObjectEnd`
at depth zero ends the parse (the `YYACCEPT` path `ribAbandonArchives` already has), and a file-level flag makes `check()` in `ri.cpp` return at once for every request outside the object, with the
diagnostic sink muted there, so what the line scan never read is still not read. The renderer and the preview call it in place of their line scans and delete the two helper functions; the
circular-include stack stays in the callers. The named-object not found and `ObjectEnd` not found messages stay (the function returns whether it found and ended the object).
**Rationale.** Binary and gzip need the decoder state of the original stream (a definition made before the object is used inside it), so extracting bytes or text and parsing the copy cannot work;
re-encoding the object through `CRibOut` would round float values to six digits and cannot write `Procedural` (#496).
**Alternatives.** Keep the line scan for plain text and use the scanner only for gzip and binary (two readers; recommended against in Q1); a `CRiInterface` filter forwarding the object's calls (about 200 virtual
methods).

### R13. Options, environment and tokens (FR-016, FR-022, FR-023)
**Decision.** New tokens `RI_FORMAT` ("format") and `RI_ASCIISTYLE` ("asciistyle") in the triple (gotcha 22); the values are literals as for `"gzip"` and `"none"` today, and `"binary"` is `RI_BINARY`.
`"format"` and `"asciistyle"` are declared as strings in `declarations.cpp` and `declareDefaultVariables`. The three controls become a small struct in `ribOut.cpp` with a tri-state each (unset, a value),
set by `CRibOut::RiOptionV` and by `ri.cpp`'s pre-`RiBegin` branch; `preferCompressedRibOut` stays for the existing callers and a name's suffix still forces gzip. A writer resolves, when it is created: the option, else
`RIFORMAT`/`RICOMPRESSION`/`RIASCIISTYLE` read with `osEnvironment`, else the default; an unknown value is one warning (`CODE_BADTOKEN`) and the default for the environment, an error for the option as
`"compression"` has today. A RunProgram child inherits the environment and `RiBegin(RI_NULL)` with `OPENRENDER_RUNPROGRAM` set writes to standard output through the same resolution (D7).

### R14. `asciistyle` (FR-023, D8)
**Decision.** `indented` adds one tab per open block to each line: a depth counter in `CRibOut` moved by the `*Begin`/`*End` methods (`FrameBegin`, `WorldBegin`, `AttributeBegin`, `TransformBegin`, `SolidBegin`, `ObjectBegin`, `MotionBegin`,
`ResourceBegin`, `ArchiveBegin`, `IfBegin`; `ElseIf` and `Else` print one level out and `IfEnd` closes) and a line-start flag in `out()`'s ASCII branch that is consulted only when the style is on; `wide` is accepted and changes nothing. The default branch is the existing code.

### R15. `ribconvert` (FR-024, FR-025; D12, D13)
**Decision.** `ribOut.cpp` registers a second self-registering hook, `RiRegisterBackEnd("ribout", factory)` (argument: the output name, or null for standard output), next to the existing `RiRegisterRibOutFactory`. `ribconvert`
sets the writer options with `RiOption("rib", ...)` before `RiBeginBackEnd`, starts it (so no `.orenderrc` is read and `ORENDERHOME` plays no part), calls `ribParse` once per input in the order given, and ends the session.
`ReadArchive` is expanded by the scanner, `IfBegin` and relatives are written through (the parser never evaluates them), a `Procedural` is the writer's own error (GitHub #496), plain `#` comments are not kept and `#!`
comments and `ArchiveRecord` statements are (D12). Exit status: 0, 1 for a usage error, 255 when any error was reported (a handler counts severities), taken from `src/orender/exitStatus.h`'s table by including that header
(a header-only table; the tool is not a domain). Links `ribOut` and `openrendercommon` only.

### R16. The bindings (FR-026)
**Decision.** Each binding gets a small `_Encoder`/`Encoder` class beside its text writer that implements D3 over the call's own values, and `Begin` resolves option, then environment, then default as the C writer does. Python
writes through `sys.stdout.buffer`, `open(name, "wb")` or `gzip.open`; Lua through `io.stdout`, `io.open(name, "wb")` and `io.popen(cmd, "w")`, with `string.pack`. Byte identity between the two is tested with one
shared call list that both run. With no `format` set the existing text path is not touched (`Bindings_FirstScene_*`). `Option("rib", ...)` before `Begin` is stored and consumed (Python and Lua alike), after `Begin` it
is written as today except for the three controls, which are not written (D6, FR-026). Lua older than 5.3 has no `string.pack`: Q4.

### R17. The capability report (FR-028)
**Decision.** A header `src/ri/output/ribOutFormats.h` lists the formats (`ascii`, `binary`), the compressions (`gzip` under `HAVE_ZLIB`, else none) and the styles (`indented`, `wide`); `capabilities.cpp` copies them into
`SCapabilities::rib`; `capabilityReport.cpp` writes the required object `rib` and one text line `RIB: formats ascii binary; compressions gzip; ascii styles indented wide`; the `schema` string of the capability report and the
schema file's title become 1.1.0, the new object is added to its required list, `test_capabilities_cli.cmake` and the report tests move to 1.1.0 for that report only, `--events` stays at 1.0.0 and `sloinfo` is the #405 pull
request's. The guide's header, its schema rows and its closing paragraph state the number of each output separately. `MachineInterface_SchemaMutation` renames `rib` and its three members in turn.

### R18. Tests, the oracle, fuzz and the measurement
**Decision.** (1) The vectors come from a test-only encoder written from Table C.1 independently of the product's encoder (the product's writer is checked against the reader and the reader against the independent vectors,
so one wrong reading of the table cannot hide in both). (2) The call log double records every `CRiInterface` call with its arguments; text and binary forms of the same scene must give equal logs. (3) The fuzz harness
feeds mutated vectors and random streams to `ribParse` on an AddressSanitizer and UndefinedBehaviorSanitizer build (`-j2`, one million inputs, `cpujob`) with a memory cap and checks that every refusal gives one named
message. (4) The byte oracle (`tools/oracle.py --spec specs/073-binary-rib`) runs on the text corpus on both platforms; no scene of the oracle contains a byte of the new forms. (5) The ASCII read-speed measurement
(informational) reads the largest text scene 20 times with the starting tree's parser and 20 times with the new one (a parse-only driver), and records the two medians in the validation notes.

## C. Questions for the maintainer (each with its recommended answer; the plan is written to the recommended one)

**Answered 2026-12-29: the maintainer approved all four as recommended** (Q1 (a), Q2 deliver as they are, Q3 64 MiB and 2^26, Q4 Lua 5.3 or newer, else one warning and text). They are recorded in the spec's Clarifications.

**Q1. How does the `Geometry` statement find its named object (R12)?**
(a) **Recommended: parse the geometry file itself and execute only the named object** (`ribParseNamedObject`): one reader for text, gzip and binary; a text file gives the same object and scene; requests outside the object
are parsed but not executed and their diagnostics are muted, so a file that today loads cleanly still does. Cost: new selection state in `rib.y` and a skip flag in `check()`.
(b) Keep the line scan for plain text and add the scanner path only for gzip and binary: two readers, no change for text, a binary object needs the new path anyway.
(c) Re-encode the object through the writer into a temporary binary file: rounds nothing (binary is exact) but cannot copy a `Procedural` (GitHub #496), so a text object with one would stop loading.

**Q2. NaN and infinity in a binary number (R2).** The text form has no NaN, and `1e999` already reads as infinity. **Recommended: deliver both as they are** (they are valid IEEE values; what the renderer does with them is the call's
own validation, as for text). Alternative: refuse a NaN as `protocolbotch` with the name in the message.

**Q3. The two limits (R7).** **Recommended: a string of at most 64 MiB (2^26 bytes) and an array of at most 2^26 elements (256 MiB of floats)**; larger is `CODE_LIMIT`; allocation is bounded by the bytes read in any case. A real
mesh array of 10 million values is far under both. Alternative: a lower string limit (16 MiB) if no RenderMan `Procedural` data string needs more.

**Q4. Lua without `string.pack` (R16).** `string.pack` exists from Lua 5.3. **Recommended: binary output needs Lua 5.3 or newer; on an older interpreter `format "binary"` gives one warning and ASCII output** (as the missing gzip does).
Alternative: a hand-written single-precision converter in pure Lua for 5.1 and 5.2.
