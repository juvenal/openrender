# Contract: `Option "shadingrate" "camerahits"` (RIB and RI)

**Requirements**: FR-050, FR-051, FR-053; US4, US5. **Domains**:
- Scene Interface: tokens, `ribOut`;
- Graphics State: `COptions`, `FrameParams`, the declarations;
- the renderer core: `RiOptionV`, `beginFrameParams()`, `initDeclarations()`.

The name and the values were approved on 2026-11-23 (plan.md Q1). RISpec 3.2 §4.1.4 allows implementation-specific options set by `RiOption`,
and options are frozen at `RiWorldBegin`. The value is read once per frame at frame begin, so it conforms (plan.md, "RISpec 3.2 conformance").

## Syntax

```
Option "shadingrate" "string camerahits" ["cells"]
Option "shadingrate" "string camerahits" ["hits"]
```

| Token | Type | Values | Default before the flip | Default after the flip |
|---|---|---|---|---|
| `camerahits` | `string` (uniform, 1 value) | `hits`, `cells` | `hits` | `cells` (`hits` stays one release as the documented legacy value) |

- **Meaning.**
  - `cells`: a raytrace camera hit (depth 0, primary or transparency continuation) is shaded on the REYES grid that contains it and
    interpolated at its (u, v) (contracts/cell-shading.md).
  - `hits`: shade per hit, as before this spec.
  - Reyes and zbuffer always shade cells. Since RQ3 (NQ7, approved), `"cells"` also turns on reyes's time strata (zbuffer has none: RQ5) for frames that are not static
    for shading (#196), and `"hits"` keeps the starting tree's model on every hider. That makes `"hits"` the legacy value for every hider
    for one release after the flip.
- **Scope.** One value per frame: `beginFrameParams()` copies it from `COptions` into `FrameParams::cameraHits`. It is not an attribute and
  not a hider parameter.
- **Errors** (US4 scenario 3):
  - an unknown token: `CODE_BADTOKEN` "Unknown shadingrate option: <token>";
  - an unknown value: `CODE_RANGE` "shadingrate camerahits: unknown value \"<v>\" (hits or cells)";
  - in both cases the setting is left unchanged and the frame renders with the value in force. Never `CODE_LOG` (it is not forwarded to
    the handler: CLAUDE.md gotcha 45).
- **Byte identity** (FR-050). With the value `hits`, or with no statement, every image, depth and AOV of every hider is byte-identical to
  the starting tree, until the flip phase changes the default.

## The four layers (CLAUDE.md "Attributes system"; gotcha 22)

1. **Tokens.** `RI_SHADINGRATE_OPTION` ("shadingrate"; the name is chosen so that it does not collide with the `RiShadingRate` call),
   `RI_CAMERAHITS`, `RI_HITS` and `RI_CELLS`, in `ri.h`/`ri.cpp` and in `src/common/riVocabulary.h`/`riTokens.cpp`
   (`Common_VocabularyConsistency` keeps the three lists equal).
2. **Parsing.** A `RiOptionV` branch in `rendererContext.cpp`, next to `RI_AREALIGHT`.
3. **Storage and query.** `COptions::cameraHits` (default from one `constexpr` that the flip phase changes). `COptions::find()` answers
   `"shadingrate:camerahits"` for the `option()` builtin and the services' `getAttribute`.
4. **Pre-declaration.** `"shadingrate:camerahits"` as `uniform string`, in `CRenderer::initDeclarations()` (`rendererDeclarations.cpp`) and
   in the standard session's declarations (`CRiStandardSession`), so a RIB-writer session round-trips the statement.

Plus `ribOut.cpp`: the Option is written bare and read back through the standard declarations (the `Option "arealight"` pattern).

## Tests (contracts/tests.md)

- `CellOption_Parse`: both values, the default, a misspelt token, an unknown value; checks the message codes and the unchanged setting.
- `CellOption_RibRoundTrip`: `ribOut` writes the statement and reading it back gives the same value.
- `CellOption_FrameParams`: `FrameParams::cameraHits` follows the Option in force at `WorldBegin`.
- `CellOption_ReyesStaticFrames`: reyes and zbuffer scenes that are static for shading render byte-identically with `hits` and with `cells`;
  the open-shutter controls `arealight-emittermotion-static0-*` and `blobby-motion-still-*` are among them (NQ1).
