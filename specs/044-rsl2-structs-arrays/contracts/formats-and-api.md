# Contract: Formats, Stamp, Compiler API

## 1. Version steps

| Interface | Now | After | Who records or sees it |
|---|---|---|---|
| `.rslo` format | 2.0.0 | 2.1.0 | Only an object with a layer-1 construct; every other says 2.0.0 (`RSLO_FORMAT_MINOR_BASE` 0, `RSLO_FORMAT_MINOR_LAYER1` 1) |
| `.slo` format | 2.2.0 | 2.3.0 | Same: `SLO_FORMAT_MINOR_LAYER1` 3; others keep 0, 1 or 2 by the rules of today |
| Compiler API | 1.0.0 | 1.1.0 | Every caller |
| `kRendererServicesVersion`, `libRSLShade` API, shadeop, closure, light, display | unchanged | | |

The history comments in `common/rsloFormat.h`, `common/sloFormat.h` and the table in `RSLCompile.h` get one row each. An older renderer
refuses a layer-1 object by its minor version with the message it has today (phase 3 checks this for both loaders and records the text). If
spec 067 steps one of these numbers first, 044 takes the next free MINOR.

A `.slo` module with a layer-1 construct records 2.3.0 whether or not it calls a DSO operand or reads `time`; the nodes of those two features
are written by their own rules, and their readers look for the node, not for the number (checked in phase 3).

## 2. `.rslo` 2.1

```text
#!version 2.1.0
#!language 2.0
#!name "probe"
surface
...
#!variables:
resizable uniform float weights
resizable varying color samples
varying color light_colour_3[8]
```

`#!language` follows `#!version` and appears at most once. `resizable` precedes the storage word; the name has no brackets. The loader gives
such a variable a header slot. Both parsers accept the two forms when the minor version is 1 or more and reject them otherwise.

## 3. `.slo` 2.3

Named metadata `openrender.shader.language` with one string operand, `"2.0"`. In `openrender.shader.vars` a resizable variable has a storage
kind of its own and its slot size in bytes; the loader turns it into a uniform slot of that size.

## 4. Metadata

`ShaderMetadata::languageVersion` (and `languageVersion` in `OrRslcShaderInfo`) is `"2.0"` for a stamped object, `""` otherwise. Locals are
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
