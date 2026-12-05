# Contract: internal interface changes (spec 060; Principle VIII rule 6)

Every change below stays inside one domain or crosses a boundary only through an interface that already exists. No include or link edge is added;
`tests/architecture/allowlist.txt` gains nothing. Versioned interfaces: `kRendererServicesVersion` does **not** step (no member, request or answer
of `CRendererServices` changes); the `.slo` format takes one optional MINOR addition, 2.2.0, recorded only by a module that carries the
new node, every other module keeping its bytes (approved, Q3); spec 058 takes services version 2.8.0 (approved, Q6); no plug-in ABI changes.

## Graphics State: `SShaderParameterHooks` (owned by State, implemented by Shading, installed by the core)

```cpp
struct SShaderParameterHooks {
        unsigned int (*usedParameters)(const CAttributes &);              // unchanged
        CVariable *(*findParameter)(const CAttributes &, const char *);   // unchanged
        unsigned int (*timeGlobals)(const CAttributes &);                 // new: OR of the bound shaders' and active lights' CShader::timeGlobals
};
```

- With no hooks installed the answer is 0 (as for `usedParameters`).
- `CAttributes::timeGlobals` (new `unsigned int`) is recomputed with `usedParameters`, on every path that recomputes it, and copied with the attributes.
- Consumer: the renderer core's `noteObject` (`render/rendererFrame.cpp`), which already reads `CAttributes`. Edge: core to State, existing.

## Shading internals (no other domain sees them)

| Item | Contract |
|---|---|
| `libshader::shadowEndpoints` (`shading/shadowRay.{h,cpp}`) | given the state, the call's points and `L`, returns the side (`Light`, `Receiver`, `None`) and fills the far ends; one function for both backends; traces nothing |
| `CShadingContext::shadowLightState()` | removed: `shadowEndpoints` answers its question (side `None`) and keeps #236's answer, warning text and once-per-process flag (moved into `shadowRay.cpp`) |
| Ray rule (after #288) | every ray a traced `shadow()` makes goes to `traceTransmission`, which shoots bundles through `libshader::traceBundle` (gated by `enterRayLevel()` at `maxdepth`); any single-ray probe 060 might add calls the gated `libshader::traceRay`/`ITracer::traceRay` or `occluded`, never `CHider::traceRayImpl` (Hiders, protected, ungated). `ITracer` and `tracer.h` are not edited; `kRendererServicesVersion` stays 2.8.0 |
| `libshader::solarDirection` (`shading/solarCone.h`) | given `axis`, `angle`, the receiver's `Ns`, `costheta` and `D_w`, gives `L` (contracts/solar.md); one function for the four `solar` entry points |
| `CShadedLight::distant` | `true` only for an entry saved by the end of a `solar` block |
| `CShader::timeGlobals`, `CShader::deprecationWarned` | data-model section 5 |
| `CShadowLookup` | `shadow()`'s parameter list in both backends (`plBegin(CShadowLookup, ...)`, `jitParameterList<CShadowLookup>`) |
| `CTraceLookup::bind` | gains `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides`; `sampleBase` warns once per shader |
| `traceBias()` | moves from a file-static in `shaderPl.cpp` to `shaderPl.h` (`libshader::traceBias`) so the traced rays read the attribute's value |

## Shading to Texturing (`CTextureSystem`, reached through `CRendererServices::textureSystem()`, existing edge)

```cpp
struct TextureOpt {
        RtFilterFunc filter;
        float blur;
        float width, swidth, twidth;
        float fill;
        float samples;
        float traceSamples;
        float bias;
        TextureSampleStream stream;
        float sblur, tblur;   // new, trailing: the s and t blur of a shadow or deep-shadow lookup; equal to blur when the call gives none
};
```

Filled only by `CShadingContext::textureOptions()`, from scratch slots that every texture-family `init` sets (`CTextureLookup::init`,
`CTextureLookup::staticInit`, `CEnvironmentLookup::init`, `CShadowLookup::init`), so no lookup reads an indeterminate value. The environment and
2D-texture lookups do not read the new fields. `TextureOpt` is Texturing's
struct, not a member of the services interface, so the services version does not step; every consumer is rebuilt with the tree.

## Texturing internals

| Item | Contract |
|---|---|
| `CTextureSystem::handle(name, kind)` | `Texture` and `Environment` resolve in separate name families; `Info` searches environments then textures and inserts into the family of what it loads (#104) |
| `CTiffImageInput::readImage` | reads strip and tiled TIFFs (#256) |
| `sourceFormat(filename)` | a suffix the table knows decides as today; an unknown suffix whose first bytes are a TIFF magic number gives `ESourceTiff`, for both backends (#265, spec 048's one table) |
| `texmake.cpp` | a failed `readImage` reports an error and writes no output |

## Compiler

| Item | Contract |
|---|---|
| `rslo.cpp` builtins | `shadow` gains `f=SFpppp!` and `c=SFpppp!` |
| `builtinTables.cpp` | regenerated (`test_libshader_compiler_table_drift --emit`); the two new rows carry the one-point rows' bits exactly |
| `CScriptContext::illuminanceDepth` | maintained by `CIlluminationLoop::getCode` (contracts/compiler-diagnostics.md) |
| `llvmEmitter.cpp` | the `shadow` branch chooses one- or four-point by its point operands and fails loudly on another shape; emits `op_shadow4_{f,c}`; writes `openrender.shader.timeglobals` when the IR names a time global |

## Runtime entry points (JIT)

| Entry | Change |
|---|---|
| `op_shadow_f_v3`, `op_shadow_c_v3` | signature unchanged; the far end, the bias and the deprecation are decided at run time (an old `.slo` gets them without recompiling) |
| `op_shadow4_f`, `op_shadow4_c` | new: `(float *dst, int sd, const char *const *namepp, const float *chan, const float *const P[4], const int sP[4], int n, const int *tags, TEXTURE_PL_PARAMS)` |
| `op_solar_begin`, `op_solar0_begin` | signature unchanged; `L` per contracts/solar.md |

## `.slo` format

| Item | Contract |
|---|---|
| `openrender.shader.timeglobals` | optional named metadata, one string operand, the decimal bitmask, written only when non-zero. Absent: the loader takes the stored mask's time bits when the module declares none of `op_shadow*`, `op_environment*`, `op_transmission*`, `op_visibility*` (the only rows that carry a time bit), else 0. For a module compiled by 060 or later that rule agrees with the node by construction; for an older module it is exact unless the module both names `time` and calls one of those builtins (recompile it) |
| recorded version | 2.2.0 only for a module carrying the node (approved, Q3); every other module keeps its bytes and its recorded version; `SLO_FORMAT_MINOR` 2 in `common/sloFormat.h` with a history entry |
