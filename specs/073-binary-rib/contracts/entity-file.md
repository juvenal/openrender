# Contract: the `Geometry` statement's reader (a RIB Entity File)

**Spec**: FR-011 | Question Q1, as revised when phase 4 was designed (recorded in spec.md, Clarifications).

`void ribParseEntity(const char *fileName, const char *geometryName)` in `src/ri/parse/rib.h`, implemented in `rib.y`, called by `CRendererContext::loadAndExecuteNamedGeometry` and `CRibGeometryContext::loadNamedGeometry` in place of their line scans. It returns nothing: what it finds wrong is reported through the Scene Interface, so the renderer and `orender-wire` print the same text and the preview has no messages of its own for it.

`Geometry "cube"` finds `cube.rib` through the geometry search path (as it always did) and the file is a **RIB Entity File** (RISpec 3.2 Appendix D.2): one top-level `AttributeBegin`/`AttributeEnd` block that holds the entity, whose first entry is `Attribute "identifier" "name" ["cube"]`, and an optional `Bound`.

## Reading

| Item | Rule |
|---|---|
| Reading | the file is parsed whole by the ordinary scanner and grammar: plain, gzip, text, binary and mixed; its own tables; included archives expanded |
| Execution | every request is executed as written: the block's own `AttributeBegin`/`AttributeEnd`, the identifier and the `Bound` included. There is no name selection, no skipped request and no muted message |
| Text files | the statements execute with the same values as before (the text is read, not re-formatted) |
| The caller keeps | "Could not open geometry file: %s" (`CODE_NOFILE`), the circular-include check "Geometry '%s': circular include detected" and the depth limit of 32 "Geometry expansion stack overflow" (`CODE_NESTING`); the callers open the file once to know that it opens, and close it |
| Removed | `isLineObjectBeginWithName`, `lineStartsWith`, the temporary file, and the preview's twins and its own messages |

## Tracking (observed while the file is parsed; it changes nothing but the two rows marked *)

The reader follows the blocks the file opens and closes, to tell what the file holds. A nested ordinary `ribParse` (an archive, a file read by another statement) has tracking of its own and never the entity's; the entity's is intact when it returns.

| Item | Rule |
|---|---|
| The entity | a top-level `AttributeBegin` (nothing open) starts a block; its matching `AttributeEnd` ends it. Blocks of other kinds (`ObjectBegin`, `TransformBegin`, a nested `AttributeBegin`) only nest |
| The identifier | the first `Attribute "identifier" "name"` read at the first block's own level (a nested block's identifier is not the entity's); compared with the name asked for, exactly |
| Outside | a request read while no block is open, other than a block's delimiters, the wrapper's and a comment (a `##` structure hint included), is *outside* |
| Wrapper* | `ObjectBegin "text"` read with nothing open and no block yet, and its `ObjectEnd`, are the deprecated wrapper: **not forwarded**. An `ObjectBegin`/`ObjectEnd` pair inside the block, or between blocks, is forwarded as usual |
| Stray end* | an `AttributeEnd` read with nothing open is refused (not executed), so it cannot close the caller's block |
| End of file | a block or object left open is closed by the reader (`RiAttributeEnd` or `RiObjectEnd`, innermost first), so the caller's blocks stay balanced |

## Messages (text, code, outcome)

A warning marked "once" is said once per file and kind in a process (keyed by the path); an error is said every time.

| | Condition | Severity and code | Text |
|---|---|---|---|
| M1 | the identifier is not the name asked for | warning, `CODE_CONSISTENCY`, once; the entity loads | `Geometry "%s": the entity in "%s" is named "%s" (Attribute "identifier" "name"); it is loaded as it is` |
| M2 | the file uses the old wrapper | warning, `CODE_BADTOKEN`, once; loads without the wrapper pair | `The geometry file "%s" wraps its entity in ObjectBegin "%s" ... ObjectEnd. That form is deprecated and will not load in a later release; write the entity as one top-level AttributeBegin/AttributeEnd block (RISpec 3.2 Appendix D.2)` |
| M3 | no `Attribute "identifier" "name"` in the block | warning, `CODE_CONSISTENCY`, once; loads | `Geometry "%s": the entity in "%s" has no Attribute "identifier" "name"; it is loaded as it is` |
| M4 | no top-level block (an empty file included) | error, `CODE_MISSINGDATA`, reported at the end of the file | `Geometry "%s": "%s" holds no entity (no top-level AttributeBegin/AttributeEnd block)` |
| M5 | more than one top-level block | warning, `CODE_CONSISTENCY`, once; all blocks load, the identifier check applies to the first | `Geometry "%s": "%s" holds %d entities; a RIB Entity File holds one (RISpec 3.2 Appendix D.2). All are loaded` |
| M6 | a request outside the block | warning, `CODE_CONSISTENCY`, once, with the line of the first; executed | `Geometry "%s": "%s" has a request outside its entity's block (line %d); it is executed as written` |
| M7a | the file ends inside its block (or object) | error, `CODE_NESTING`; the reader closes it | `Geometry "%s": "%s" ends inside its AttributeBegin block` (or `ObjectBegin`) |
| M7b | an `AttributeEnd` with nothing open | error, `CODE_NESTING`; not executed | `Geometry "%s": "%s" has an AttributeEnd with no AttributeBegin (line %d); it is ignored` |

The first `%s` is the name asked for, the second the file as the search found it. The messages end with a line feed like every other Scene Interface message.

Order, for a file: the messages of the reading (M2, M7b) come as the file is read; at the end of the file M7a, then M4 (and nothing more), else M5, M1 or M3, then M6.

## Not checked

openRender's reading of Appendix D.2 is: the `##RenderMan RIB-Structure 1.1 Entity` header hint is not required (an older `1.0` hint loads as well), a `Bound` is optional, the identifier need not be the first entry of the block, the entity need not be centred on the origin, and the wrapper's own name is not compared (only the identifier). RISpec 3.2 section 5.8 leaves the meaning of `Geometry` to the renderer.

## The old form

Until the next release a file written as `ObjectBegin "name"` ... the block ... `ObjectEnd` (the form the shipped files had before spec 073) still loads, with M2 once. The shipped files were converted in the same spec, by deleting those two lines and nothing else (tests/rib_binary/geometry_original.sha256 holds the SHA-256 of each as it was).

## Behaviour notes (confirmed by the maintainer with phase 4)

- In `orender-wire` the error "Could not open geometry file" now comes from the Scene Interface's diagnostics (`CODE_NOFILE`), like the renderer's; the preview printed its own `fprintf` before, and its other reader messages are gone.
- A statement that produces an error of its own (for instance a request whose arguments are refused) still counts as a request outside the block for M6, because the reader counts statements, not successes.
- A file in the old form (the `ObjectBegin "name"` wrapper) prints M2 once per file. The shipped files are converted and print nothing.
- M7a for an object left open reads "ends inside its ObjectBegin block".
