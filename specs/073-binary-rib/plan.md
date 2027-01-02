# Implementation Plan: Binary RIB, Read and Written (RISpec Appendix C Encoding)

**Branch**: `073-binary-rib` | **Date**: 2026-12-29 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/073-binary-rib/spec.md` (GitHub #476)

## Summary

Every RIB reader goes through one flex scanner (`src/ri/parse/rib.l`), every C writer through one class (`CRibOut`). The plan keeps both
single points and adds one new piece on each side, so the ASCII paths stay byte for byte what they are:

- **Reading: a pull decoder in the scanner's input layer.** A per-file `CRibInputFilter` sits between `gzread`/`fread` and flex (`YY_INPUT`). It
  passes ASCII through unchanged, tracks only what it needs to know where a token may start (inside a string, inside a comment), and turns
  each Table C.1 token into text the existing scanner already understands: an encoded request becomes its name, an encoded string becomes a
  quoted, escaped ASCII string, a float array becomes `[ ... ]`. A number is the one thing that cannot become text without a decimal round trip
  (FR-004), so it becomes a private marker the scanner has a rule for: the byte `\001` and the eight hex digits of the IEEE single's bits, which
  the rule turns into `RIB_FLOAT` directly. An error becomes the marker `\002` plus a queued record, so the scanner reports it when it reaches
  that point of the stream, in order, and returns `RIB_UNKNOWN_CHARACTER`, which the grammar's existing `error` production already recovers from
  by discarding tokens up to the next request. The grammar (`rib.y`) keeps its productions. The filter is per file, so the request and string
  tables are fresh per `ribParse` call and per `ReadArchive` (FR-008) by construction.
- **Writing: a token encoder fed by the writer's own format strings.** In binary mode `CRibOut::out()` hands the format string and its arguments to
  `CRibBinaryEncoder`, which walks the directives (`%g`, `%d`, `%i`, `%s`: the only four the file uses), keeps the exact numeric value of each, and
  emits Table C.1 tokens. The 346 `out()` call sites are not edited, and the ASCII branch of `out()` is the existing code, so FR-027 holds by
  construction. Binary output is a separate byte-oriented path (FR-019) with its own staging buffer, so the #380 scratch-buffer bug does not
  reach it.
- **Around them:** `Option "rib" "format"`, `"asciistyle"`, `RIFORMAT`, `RICOMPRESSION`, `RIASCIISTYLE` (Scene Interface); the `ribconvert` program,
  which registers a `"ribout"` back-end and starts through `RiBeginBackEnd`, so it reads no `.orenderrc`; the `Geometry` statement's entity-file
  reader (`ribParseEntity`: the whole file read by the scanner and executed as written) in both contexts; the Python and Lua bindings; the `rib` object of `orender --capabilities` (schema 1.1.0 for that
  report alone); documents.

## Technical Context

**Language/Version**: C++20 and flex/bison (`rib.l`, `rib.y`; flex 2.6.4), CMake >= 3.19, `-Werror`; Python 3 and Lua (bindings, tests)

**Primary Dependencies**: none new. zlib is mandatory in this tree (`find_package(ZLIB REQUIRED)`, `HAVE_ZLIB` is always 1). The code keeps its `#ifdef HAVE_ZLIB` branches as today; the format-list header lists `gzip` exactly when the macro is defined, and a unit test compiles it both ways

**Storage**: files and streams only (plain, gzip, standard input, descriptors, pipes); no persistent state

**Testing**: CTest labels `rib_parse` (existing, extended) and a new `rib_binary`; conformance vectors made by a test-only encoder independent of the
product's; a recording `CRiInterface` double (a call log) for value-for-value comparison; a chunk-size seam in the input layer; a fuzz harness in a
sanitizer build; the byte oracle (`tools/oracle.py --spec specs/073-binary-rib`); `-L architecture`; `-L '^machine_interface$'`

**Target Platform**: macOS and Linux (constitution VI). The Linux validation host is called "the Linux validation host" in every tracked file

**Project Type**: library and tools (Scene Interface domain, one new program, two bindings)

**Performance Goals**: no regression of ASCII read speed beyond measurement noise (an informational measurement, never a pass or fail on a
number); binary output of the largest mesh scene at most 60% of the text size (SC-007)

**Constraints**: with no binary input and no new option or variable every ASCII scene parses and writes as today (FR-027); no new `RIE_*` value; no
new cross-domain edge; the converter depends on the Scene Interface alone; no host name, address or user name in a tracked file

**Scale/Scope**: about 700 lines of new reader code, 600 of writer code, 350 for the converter, 250 per binding; documents; tests

No `NEEDS CLARIFICATION` remains in this section. Four questions for the maintainer are in `research.md` (Q1 to Q4) with recommended answers; the plan
is written to the recommended ones.

## Constitution Check

*GATE: passes before Phase 0 and again after Phase 1 design.*

- **I Clean code**: the decoder is a small state machine in its own file with a named constant for every limit; the writer's directive walk is one function.
- **II Language standards**: C++20; the new headers are internal.
- **III TDD**: every implement phase starts with red tests (vectors, call-log comparisons, the sanitizer harness), with mutation runs for the checks
  that read documents or schemas (`MachineInterface_SchemaMutation`, `MachineInterface_DocPaths` and its mutation run).
- **IV CLI**: `ribconvert` takes POSIX short options with GNU-style long options (`-a/--ascii`, `-b/--binary`, `-z/--gzip`, `-i/--inline-archives`, `-I/--archive-path`, `-o/--output`, `-h/--help`), parsed getopt_long style, with the exit-status table, standard input and output; the capability report gains a machine-readable field.
- **V Minimal dependencies**: none added.
- **VI Platform**: POSIX only.
- **VII Documentation and site**: the docs-site row of Application Note #9 and the site's RIB pages are updated by the documentation session's flow; no
  test, build step or developer document points at a site page (`MachineInterface_DocPaths` reads `man/`, the guide, the schema files and the help
  only; the new document checks read `DEVNOTES_DETAILS/RIB_GUIDE.md` and `docs/constraints/073-binary-rib.txt`).
- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site; checks on
      documentation read the developer documents

**Principle VIII, domain separation:**

- [x] Domains touched: **Scene Interface** (`src/ri/parse/`, `src/ri/output/`, the generated parsers), **renderer core** (the `Geometry` reader in
      `rendererContext.cpp` and the capability report in `capabilities.cpp`), the preview (`src/preview/libribpreview`, a Scene Interface consumer),
      tools (`ribconvert`) and bindings. Graphics State only through `declarations.cpp` (two declared names). No Geometry, Hiders, Shading, Texturing,
      Transport, DSO, Procedures or Display file is edited.
- [x] No new cross-domain dependency. The filter and the encoder include `common/` only. `ribconvert` links `ribOut` (the Scene Interface library) and
      `openrendercommon`, as the preview links the parser; it names no renderer-core type (`SceneInterface_NoCoreInclude` and
      `SceneInterface_RibOutNoCore` cover `src/ri/parse/` and `src/ri/output/`). The capability report (renderer core, the composition root) reads the Scene
      Interface's format list through one new header; the core may depend on every domain.
- [x] Every added or altered cross-domain dependency has its interface in the design artifacts: none is added; the Scene Interface's own additions (the
      `"ribout"` back-end, the format list, the entity-file entry) are in [contracts/](contracts/).
- [x] No hider-specific special case; nothing here touches a hider.
- [x] No plug-in interface (shadeop, procedural, display) changes; their ABI versions are untouched.
- [x] Registered violations: none touched. `ribOut` and the parser keep their allowlist lines; the plan adds none (SC-008).

**Post-design re-check**: the design adds one source file per side in the Scene Interface and no include edge, so the table is unchanged.
`rendererContext.cpp` loses its line-scan reader (the anonymous-namespace line-scan helpers and the body of `loadAndExecuteNamedGeometry`; the line numbers of the starting tree are dropped, the code is located by name after the pre-implement merge of master) and gains a call to one Scene Interface function, `ribParseEntity` (the circular-include stack, the depth limit and "Could not open geometry file" stay); that file is in spec 064's area (see "Files shared with 045 and 064").

## Project Structure

### Documentation (this feature)

```text
specs/073-binary-rib/
├── plan.md              # this file
├── research.md          # Phase 0: measured facts, decisions R1..R18, questions Q1..Q4
├── data-model.md        # Phase 1: the filter, the encoder, the option set, the capability object, the converter run
├── quickstart.md        # Phase 1: how to see each story work
├── contracts/
│   ├── binary-encoding.md      # reader: forms, widths, the stream the scanner receives, errors, limits; writer: policy
│   ├── output-controls.md      # Option, environment, precedence, asciistyle, the bindings
│   ├── ribconvert.md           # command line, exit status, what is converted
│   ├── capabilities-rib.md     # the `rib` object, schema 1.1.0 of the capability report, the guide's version statement
│   └── entity-file.md          # the Geometry statement's reader: a RIB Entity File (RISpec 3.2 Appendix D.2)
├── checklists/requirements.md
└── tasks.md             # not made by this stage
```

### Source code (repository root)

```text
src/ri/parse/
├── rib.l                  # edited: YY_INPUT goes through the filter (the `HAVE_ZLIB` branch and the existing fallback); two marker rules; the ReadArchive name buffer is sized to the name; the file stack records the filter
├── rib.y                  # edited: ribParse makes and saves the filter; riberror stays silent for an error the scanner already reported; ribParseEntity (research R12)
├── ribInputFilter.{h,cpp} # NEW: CRibInputFilter, the pull decoder (common/ includes only)
└── ri.cpp                 # edited: RiOptionV before RiBegin reads "format" and "asciistyle" (the environment is read in the writer)
src/ri/output/
├── ribOut.{h,cpp}         # edited: the binary branch of out(), the options, the environment, indentation, the "ribout" back-end registration
├── ribBinaryEncoder.{h,cpp}  # NEW: CRibBinaryEncoder, the token encoder and its policy
└── ribOutFormats.h        # NEW: the formats, compressions and styles this build handles (read by the capability report)
src/ri/state/declarations.cpp, CRibOut::declareDefaultVariables               # two declared names: "format", "asciistyle"
src/common/{riVocabulary.h,riTokens.cpp}, src/ri/parse/ri.h                    # token triple: RI_FORMAT, RI_ASCIISTYLE (gotcha 22)
src/ribconvert/            # NEW: main.cpp, CMakeLists.txt (links ribOut, openrendercommon and the system zlib); added in src/CMakeLists.txt
man/ribconvert.1           # NEW (installed by the existing man glob)
src/ri/render/rendererContext.cpp                       # edited: loadAndExecuteNamedGeometry calls the Scene Interface reader
src/preview/libribpreview/ribGeometryContext.cpp        # edited: loadNamedGeometry likewise
src/ri/render/capabilities.{h,cpp}, src/orender/capabilityReport.cpp      # the rib object
DEVNOTES_DETAILS/machine-interface/capabilities.schema.json, DEVNOTES_DETAILS/MACHINE_INTERFACE.md
src/python/prman.py, src/lua/prman.lua, docs/RI_API.md
tests/unit/rib_parse/ (extended), tests/rib_binary/ (NEW: vectors, chunks, errors, fuzz, writer, converter, bindings, capability)
```

**Structure Decision**: both new pieces live in the Scene Interface, one file pair each, so the existing build lists (`ri_sources` in `src/ri/CMakeLists.txt`
and `ribOut_sources`) gain two sources each; `ribconvert` is a new directory under `src/` next to `otexmake`.

## Implementation phases (the plan's input to the tasks stage)

Each phase is one push to the pull request: build, the phase's labels with red and green evidence and a mutation run, `-L architecture`; then CI.

| Phase | What | Stories | Gate (own labels) |
|---|---|---|---|
| 0 | Test infrastructure first: the independent vector encoder, the call-log double, the chunk seam in the input layer (default off), the fuzz harness skeleton. All new tests red | all | the harness itself, red |
| 1 | Reader: `CRibInputFilter`, the two marker rules, the `YY_INPUT` redirect (the `HAVE_ZLIB` branch and the existing `fread` fallback), per-file filter switching at the places `ribin` changes, the `ReadArchive` name buffer fix, `riberror` suppression, the limits | US1, US2, US7 | `rib_binary` (vectors, widths, mixing, gzip, standard input and descriptor, chunk sizes 1/2/3/7, truncation at every byte, the four errors and resynchronisation, `ReadArchive` on both archive paths, the RunProgram marker), `rib_parse`, the oracle on text |
| 2 | Writer: `CRibBinaryEncoder`, the binary branch of `out()`, `Option "rib" "format"`, `RIFORMAT`, `RICOMPRESSION`, the tokens and declared names, the staging buffer and its flush rules, archives (`ArchiveBegin`) | US3, US4 | `rib_binary` (round trip of every request `CRibOut` writes, gzip, `ArchiveBegin`, RunProgram), SC-007 size, `rib_parse` |
| 3 | `asciistyle` and `RIASCIISTYLE` (block depth in `CRibOut`) | US6 | style tests; the default output byte-identical |
| 4 | The `Geometry` statement reads a RIB Entity File with the scanner in both contexts (`ribParseEntity`); the eleven files converted; the two test models renamed and moved to `tests/geometry/` | US1 (FR-011) | the existing geometry scenes unchanged (35 tests and the byte oracle); new gzip, binary and mixed geometry files; the messages |
| 5 | `ribconvert`: the token-level program (filter, scanner, emitter), the man page, the writer gaps the scenes showed | US5 | converter tests; a round trip through the converter; the nightly-only conversion of every visual scene (SC-002) |
| 6 | Bindings: Python and Lua controls and binary output | US4 (FR-026) | `Bindings_FirstScene_*` unchanged; new byte-identity and read-back tests |
| 7 | Capability report: the `rib` object, schema 1.1.0, the guide, `MachineInterface_*` | US8 | `-L '^machine_interface$'` with the moved number |
| 8 | Close: the fuzz run on a sanitizer build, the ASCII read-speed measurement, documents (`RIB_GUIDE.md`, `docs/RI_API.md`, man pages, the project's notes, a gotcha), `docs/constraints/073-binary-rib.txt` | all | the landing notice to orender-docs-and-site (the Application Note #9 row is theirs); converge: `nightly-only` tests, the determinism sweep, the byte oracle, macOS and Linux |

Dependencies: 1 before 2 (the round trip reads what the writer wrote), 1 before 4 and 5, 2 before 3, 5, 6 and 7. Phases 3, 6 and 7 are independent of one another once 2 is done.

## Files shared with specs 045 and 064

The plan read the other two specs' current documents (their worktrees hold a spec each and, for 064, a plan and research).

- **064** states that it does not edit `src/ri/render/capabilities.cpp` (it reads `OR_INTEGRATOR_ABI_VERSION`) and expects 073 there; it edits `src/ri/render/`
  (`renderer.cpp`, `rendererJobs.cpp`, `rendererDisplay.cpp`, `rendererTransport.cpp`, `rendererFrame.*`), `src/ri/hiders/` and `src/ri/transport/film.h`,
  **not** `rendererContext.cpp`. 073 edits `rendererContext.cpp` in one place (the Geometry reader: the line-scan helpers and `loadAndExecuteNamedGeometry`) and nothing else in it.
  `capabilities.cpp` and `capabilityReport.cpp`: 073 adds the `rib` object, and 064's integrator 2.2.0 step changes what the integrator line prints, so both change
  what the report says: **`capabilities.schema.json` and the tests that pin the report are shared**, with no ordering.
- **045** edits `src/libshader/` and the compiler and says it adds no RIB statement. No source file is shared.
- **Shared by all three**: `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, the `OPENRENDER_VERSION_PRERELEASE` marker in the root `CMakeLists.txt`,
  `tests/CMakeLists.txt`, `tests/ci/*`, `docs/constraints/`, `.specify/feature.json` (keep the later spec's value on merge), `src/CMakeLists.txt` (073 adds
  the `ribconvert` line) and `src/ri/CMakeLists.txt` (073 adds two sources; 064 adds its own).
- **Shared with the #405 work, now merged** (PR #497; master has moved again, #499 is PR #514): `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`, `capabilities.schema.json`, `capabilityReport.cpp`, `tests/machine_interface/test_capabilities_cli.cmake` and `test_doc_paths.cpp`. #405 moves `sloinfo --json` to 1.1.0 and states that each tool keeps its own number; 073 moves the capability report alone to 1.1.0 and the event stream stays at 1.0.0. The line numbers the plan once quoted are dropped: the coordinator merges master before implement, and Phase 7 re-reads those files as they stand then.
- **Spec 073 alone**: `src/ri/parse/rib.l`, `rib.y`, `ri.cpp` (the pre-`RiBegin` option branch), `src/ri/output/`, `src/ribconvert/`, the preview's
  `ribGeometryContext.cpp`, the eleven geometry files (`geometry/*.rib` and the two that move to `tests/geometry/`: only their wrapper lines, and a rename), the bindings, `tests/unit/rib_parse/`, `tests/rib_binary/`, `tests/bindings/`.

## Complexity Tracking

No constitution violation to justify. Two choices that look heavy and are not:

| Choice | Why needed | Simpler alternative rejected because |
|---|---|---|
| A filter plus two scanner rules instead of actions that read the rest of a token themselves | flex's `yyinput()` answers 0 both at the end of the input and for a NUL byte, and binary tokens are full of NULs (measured in the generated scanner, `lex.rib.cpp` line 2664); the filter also gives chunk independence and per-file tables for free | reading through `yyinput` needs flex internals to tell a NUL from the end; decoding in the grammar would edit about 150 productions |
| Feeding the encoder from the writer's format strings instead of rewriting the 346 `out()` sites | the ASCII output must stay identical and only some of the sites are covered by tests today | rewriting every site to a typed interface risks FR-027 for the sites no test pins |
