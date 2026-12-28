# Contract: Formats, Stamp, Compiler API

## 1. Version steps

| Interface | Now | After | Who records or sees it |
|---|---|---|---|
| `.rslo` format | 2.0.0 | 2.1.0 | Only an object with a layer-1 construct; every other says 2.0.0 (`RSLO_FORMAT_MINOR_BASE` 0, `RSLO_FORMAT_MINOR_LAYER1` 1) |
| `.slo` format | 2.2.0 | 2.3.0 | Same: `SLO_FORMAT_MINOR_LAYER1` 3; others keep 0, 1 or 2 by the rules of today |
| RSL language level (the marker) | none | `format 2.0` | Only an object that uses a feature exclusive to RSL 2.0 (a layer-1 construct); `#!format 2.0` in a `.rslo`, the node `openrender.shader.format` in a `.slo` |
| Compiler API | 1.0.0 | 1.1.0 | Every caller |
| `kRendererServicesVersion`, `libRSLShade` API, shadeop, closure, light, display | unchanged | | |

The history comments in `common/rsloFormat.h`, `common/sloFormat.h` and the table in `RSLCompile.h` get one row each. The two steps are ordinary
SemVer MINOR steps (the maintainer, 2026-12-23): the minor says that the file may use a newer file feature (the `resizable` storage word, the
`#!format` line, the `.slo` nodes) and is not by itself the reason to refuse an object. What refuses is the **language marker** of sections 2 and 3,
a separate mark with its own version (the language level, "2.0") that is written only into an object that uses a feature exclusive to RSL 2.0; a
renderer that cannot run RSL 2.0 refuses an object that carries it, with a clear message. A plain RSL object carries no marker, so its bytes do not
change; `format 1.0` is never written. If spec 067 steps one of these numbers first, 044 takes the next free MINOR.

**The reader's rule (decided 2026-12-23, built in Phase 3).** A newer MINOR of the same MAJOR loads with one warning, as the plug-in ABIs do
(`checkPluginVersion`'s newer-MINOR rule, gotcha 27); another MAJOR is refused as before. `formatVersionVerdict` in `src/common/formatVersion.h` (the one verdict of the shader formats, the saved files and the network handshake; GitHub #427 added it, spec 044 moved the shader loaders onto it) answers `Readable`, `NewerMinor` (the loader warns) or `Unreadable` (another MAJOR; refused as before). `formatVersionReadable` and `formatVersionNewerMinor` are gone. The warning is one record per load, through each reader's existing message
path: the `error`/`warning` of the engine's `.rslo` parser (`shading/rslo.l`), the `.slo` loader's diagnostic, the inspection parser's stdout line
(`runtime/rslo.l`, as its refusal is today), and, for `libRSLShade`, the engine's record. Texts (`common/rsloFormat.h`, `common/sloFormat.h`):

| Reader | Warning |
|---|---|
| `.rslo` | `this file is .rslo format <f>, newer than the .rslo format <r> this renderer reads (same major); it is loaded, and what it uses beyond <r> may not run` |
| `.slo` | `its .slo format is <f>, newer than the <r> this renderer reads (same major); it is loaded, and what it uses beyond <r> may not run` |

The refusal of another MAJOR keeps its text, except that the parenthesis reads `(same major; a newer minor loads with a warning)` where it said
`(same major, minor up to <m>)`. `LibShader_Format_rslo_newer_refused` and `LibShader_Format_slo_newer_refused` become `..._newer_minor_loads` and
`..._newer_major_refused` cases (maintainer's approval of the diffs pending, validation.md).

A `.slo` module with a layer-1 construct records 2.3.0 whether or not it calls a DSO operand or reads `time`; the nodes of those two features
are written by their own rules, and their readers look for the node, not for the number (checked in phase 3).

## 2. `.rslo` 2.1

```text
#!version 2.1.0
#!format 2.0
#!name "probe"
surface
...
#!variables:
resizable uniform float weights
resizable varying color samples
varying color light_colour_3[8]
```

`#!format` follows `#!version` and appears at most once; its value is the language level, `2.0`. `resizable` precedes the storage word; the
name has no brackets. The loader gives such a variable a header slot. Both parsers accept the two forms when the minor version is 1 or more and
reject them otherwise. An object of minor 1 or more with no `#!format` line is an ordinary object (it loads; the marker is what says RSL 2.0).
A language level the reader does not run (a value other than `2.0`) is refused (diagnostics.md section 5).

## 3. `.slo` 2.3

Named metadata `openrender.shader.format` with one string operand, `"2.0"` (the language level, as `#!format` in a `.rslo`). In `openrender.shader.vars` a resizable variable has a storage
kind of its own and its slot size in bytes; the loader turns it into a uniform slot of that size. The storage word is `resizable` and the size field
carries the slot size in bytes (the encoding `Rsl2_FormatVersions_Slo` builds: `[name, type, "resizable", writable, "<bytes>", default]`).

## 4. Metadata

`ShaderMetadata::languageVersion` (and `languageVersion` in `OrRslcShaderInfo`) is the marker's value, `"2.0"`, for a marked object, `""` otherwise. Locals are
not published. `sloinfo` prints a language line only when the field is set. `Compiler_MetadataEqualsReader` covers a struct shader and a
resizable shader in both formats.

## 5. Compiler API 1.1.0

```c
typedef struct OrRslcCapabilities {
    ...                            /* as in 1.0.0 */
    uint32_t compilableLanguages;  /* RSL1, and RSL2 since 1.1.0: see rsl2Layers for how much of it */
    ...
    uint32_t rsl2Layers;           /* 1.1.0: bit (1u << (layer - 1)); bit 0 = structs and resizable arrays */
} OrRslcCapabilities;
```

- Appended at the end; `orRslcCapabilities` copies the smaller of the caller's `structSize` and its own, so a 1.0.0 caller is unaffected.
- `rsl2Layers` bit 0 and the RSL2 bit of `compilableLanguages` are set together, in the phase where both formats run every layer-1 construct
  (phase 11 of the plan, when `raresizedef` and `==` on arrays of structs arrive), not before.
- The comments that say RSL 2.0 is refused (lines 67, 136, 174 and 216 of the header) change. `RSLCompile.hpp` gets the field.
- `orRslcResultLanguage` gives the level used. `oshader --help` describes `-std=rsl2` as "compile as RSL 2.0 (structs and resizable arrays)";
  the recorded help and transcript change with it.

## 6. Binding

A resizable array belongs to one execution, so no loader, cache or group code knows about it beyond the slot size. A `Pattern` output or a
shader parameter is never a struct or a resizable array, so networks are unchanged.
