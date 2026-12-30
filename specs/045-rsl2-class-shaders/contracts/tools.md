# Contract: tools, metadata and `libRSLShade`

## `ShaderMetadata` and the readers (FR-028)

`ShaderMetadata::shaderClass` (empty for a classic shader): `kind`, `entries` (names in pipeline order), `members` (name, type word, storage word, array size, `public`). Filled by
`rsloMetadataReader`, `sloMetadataReader` (JIT builds) and the compiler's compile-time metadata (`api/metadata.cpp`); `Compiler_MetadataEqualsReader` compares them bit for bit for the 138
shaders (all empty) and for the class twins.

## `sloinfo`, `sloinfo --json`, `rsloinfo`

- Text: a class shader prints one more block after its parameters, `Class: <kind>`, `Entries: a, b, c` and `Members:` with one line each, in the style of the parameter lines. A classic shader's
  output is byte-identical (`Sloinfo_Output137`).
- `--json` schema **1.2.0**: an optional `class` object `{kind, entries[], members[]}` on a found shader, `members[]` items `{name, type, typeName, storage, arraySize, public}`. The 138 shaders'
  JSON changes only in the `schema` string; `DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json` (title and `schema` const) moves with it and `MachineInterface_SchemaMutation` renames the new required
  fields in turn. `languageVersion` is "2.0" for a class shader.
- `rsloinfo` prints the same text block.

## `oshader`

No new option. `-std=auto` detects a class (the RSL 2.0 level), `-std=rsl2` forces the level, `-std=rsl1` leaves `class` an identifier and the construct a parse error. `--diagnostics=json` carries the
records of FR-029. The help text changes only if a line names the layers.

## Compiler API 1.3.0 and `RSLCompile.hpp`

See [formats-and-api.md](formats-and-api.md). The C++ wrapper gains no function.

## `libRSLShade` (FR-030)

- Loads a class object from a buffer through the two parsers that learn `#!class` (E6, E7 of spec 052 are those parsers); a class `.slo` through `compileShaderFromBuffer` into its JITDylib with
  `<name>_init` and the per-entry functions.
- The construct step: runs at the first evaluation after the last `setParameters` of an instance, once, inside the instance's lock; a later `setParameters` marks it to run again; the arena lock rule
  of spec 052 (E3) applies. A new engine change, listed as E15 in the guide, unreachable from the renderer's path.
- Evaluation runs the class surface, displacement and volume through `shade()`'s stage driver. A class light the host offers runs through the classic light path; a class kind the library does not run
  (imager) and a class that uses a co-shader, an area light or a ray is reported with one record, never silently.
- Tests: `Shade_Class*` cases in `-L rslshade`: parity with the engine (relative, per spec 052's rule that engine parity is a comparison, not an independent oracle), hand-computed anchors for two
  classes, sessions and concurrency (two threads, the construct once), destruction before `RiBegin` (O-11).
