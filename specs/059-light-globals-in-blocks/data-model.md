# Data Model: L, Cl and Ol in Light Blocks (spec 059)

Internal structures only: nothing here is a public header, a plug-in ABI, a file format or a renderer-services member (research R11).
Field names are proposals for the implement stage; the invariants are the requirements.

## 1. Light-block globals (Shading, both backends)

The three entries `VARIABLE_L`, `VARIABLE_CL`, `VARIABLE_OL` (`common/rendererc.h`) of a shading state's varying table.

| When | `L` | `Cl` | `Ol` | Set by |
|------|-----|------|------|--------|
| A surface (or displacement) starts | 0 | 0 | 0 | `shade()` (#236, unchanged; factored as `zeroLightGlobals()`) |
| A light (classic, area-bound sample, ambient) starts | 0 | 0 | **1** | `CShadingContext::clearLightGlobals()` at the five run sites (R4) |
| A light's `illuminate`/`solar` block ends | saved per light | saved per light | **saved per light** | `saveLighting` (interpreter), `jitIlluminateEnd`/`jitSolarEnd` (JIT) |
| A surface's `illuminance` enters a light's pass | that light's saved `L` | its `Cl` | **its `Ol`** | the copy-in (interpreter macro, JIT `enterLight`), only where the point's tag is 0 |
| An atmosphere starts | 0 | 0 | 0 | **new**: `shade()` before the atmosphere call (R5) |
| An Interior/Exterior step starts | 0 | 0 | 0 | `shadeVolumeSegments()` (zeroes every global; unchanged) |
| After a light loop or a `diffuse()`/`specular()`/`ambient()` | the last light's | the last light's | the last light's (1 by default) | unchanged behaviour, documented as it is (ruling Q3, research R6); nothing restores 0 at the loop exit |

Validation rules: RISpec 3.2 §12.2 ("If either Cl or Ol are not set, they default to black and opaque"); Table 12.1 (`Ol` is
available inside `illuminance`); identical in `.rslo` and `.slo` (FR-019).

## 2. `CShadedLight` (Shading, `libshader/shading/shading.h`)

One entry per execution of a light's `illuminate` or `solar` block (or per area-light sample run); the entries of a shading call form
the `lights` list an `illuminance` walks, and are recycled through `freeLights`.

| Field | Type | Meaning | Change |
|-------|------|---------|--------|
| `savedState` | `float **` | `[0]` = `L` (negated, as the receiver sees it), `[1]` = `Cl`, `[2 + i]` = the light's i-th global or mutable parameter, in the instance's parameter order | **layout unchanged** (FR-009) |
| `savedOl` | `float *` | **new**: `Ol` per vertex, 3 floats each, as the light left it | allocated with `savedState[0]`/`[1]`, kept on recycling |
| `lightTags` | `int *` | the points the light ran on | unchanged |
| `instance` | `CShaderInstance *` | the light | unchanged |
| `next` | `CShadedLight *` | list link | unchanged |

Invariants:

- Every allocation sets `savedOl` (`ralloc` does not zero): a list entry gets a buffer of `3 * numVertices` floats, an ambient entry
  (`alights`, never on `lights`) gets `NULL`. The four ambient allocation sites are `runAmbientLights`, `callAmbient`, `prepareAmbient`
  and the photon hider's.
- `savedOl` is written by the same three save sites that write `savedState[1]` and read by the same copy-in sites that read it (R3),
  never by anything that reads `savedState[2 + i]`.
- An area-light run's `savedOl` is never scaled by `V / (n p_A)` (FR-013).

State transitions of one entry: allocated or recycled at the end of an `illuminate`/`solar` block, pushed on `lights`; read on each
`illuminance` pass that reaches it; moved to `freeLights` when `iterateLights` runs the lights again (or `clearlighting()`).

## 3. Light construct and shader type (Shader compiler)

| Construct | AST node | Allowed shader types (mask) | Error when refused |
|-----------|----------|-----------------------------|--------------------|
| `illuminance` | `CIlluminationLoop` | `SLC_SURFACE \| SLC_VOLUME` (the volume half is an extension beyond RISpec 3.2 §12.3, FR-001) | `"illuminance" is valid only in surface and volume shaders, not in a <type> shader` |
| `illuminate` | `CIlluminateSolar` (begin opcode `illuminate`) | `SLC_LIGHT` | `"illuminate" is valid only in light shaders, not in a <type> shader` |
| `solar` | `CIlluminateSolar` (begin opcode `solar`) | `SLC_LIGHT` | `"solar" is valid only in light shaders, not in a <type> shader` |

New node fields: the allowed mask, the source file and line of the keyword (recorded by the construct's start rule), and a
`contextReported` flag. The check runs in `getCode()` during the variable-collection traversal only.

Removed: `CScriptContext::requiredShaderContext` and everything that writes or reads it.

## 3b. Builtin function and its shader-type mask (Shader compiler, FR-023)

| Entity | Where | Meaning |
|--------|-------|---------|
| mask | `CFunctionPrototype::compatibleShaders` (existing, set by `addBuiltInFunction`'s third argument) | the shader types the builtin may be called from; **0 means no restriction** |
| call site | `CBuiltinExpression` (existing), **new** fields: file, line (recorded at construction), `contextReported` | one call of a builtin in the source |

Rule: in the collection traversal, a call site whose prototype has a non-zero mask that excludes `shaderType` reports once:
`Function "<name>" is valid only in <types> shaders, not in a <type> shader`. A call inside a function is checked only when the function
is inlined. Masks (final, ruling Q5; research R13):

| Builtins | Mask |
|----------|------|
| `Du`, `Dv`, `Deriv` | surface, displacement, volume, light (the light half relaxes master's mask; RISpec §15.1 states no restriction) |
| `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`, `lightsource` | surface, volume (the volume half is an extension beyond RISpec 3.2 §15.6, which ties them to surface `illuminance`) |
| `specularbrdf` and every other builtin | no restriction |

## 4. Scope-restricted global reads in functions (Shader compiler)

| Entity | Where | Meaning |
|--------|-------|---------|
| global scope mask | `CScriptContext::globalVarScope` (existing) | the shader types a global is valid in; `L`, `Cl`, `Ol` gain `SLC_VOLUME` |
| deferred read record | **new** list on `CFunction`: (global name, file, line) | a read of a scope-restricted global made while `shaderType == 0`, recorded on the nearest named function (block and loop pseudo-functions are skipped) |
| checked flag | **new** `bool` on `CFunction` | the function's records and `extern` mappings were checked once |

Rule: when a function is inlined (`CFuncallExpression::getCode`, collection traversal), every record and every `extern` that maps to a
global whose mask excludes `shaderType` is reported with the existing message `Variable "<name>" is not valid in this shader type`,
at the read's own location. A function that is never inlined is never checked.

## 5. Light-construct boundaries and operand-written outputs (IR passes)

| Entity | Members | Used by |
|--------|---------|---------|
| `if` / `else` / `endif` | `if` (depth +1), `else` (boundary inside the same level: flush, no depth change; FR-025), `endif` (depth -1); `else` counted +1 before, so a variable assigned after the construct was flushed at every later boundary (research R9, measured) | ConstFold |
| light-construct begin | `illuminance`, `illuminate`, `solar` | ConstFold (boundary, depth +1), LICM (`isLoopBegin`, existing) |
| `gather` construct | `gather`, `gatherElse`, `gatherEnd`: `gather` (depth +1 and flush), `gatherElse` (flush, no depth change), `gatherEnd` (depth -1 and flush) | ConstFold only (FR-024) |
| light-construct end | `endilluminance`, `endilluminate`, `endsolar` | ConstFold (boundary, depth -1), LICM (`loopEndOpcode`, existing) |
| operand-written outputs of an instruction | message builtins (`surface`, `displacement`, `atmosphere`, `incident`, `opposite`, `attribute`, `option`, `rendererinfo`, `textureinfo`, `lightsource`): the last operand; `gatherHeader`: operands 6, 8, ...; `occlusion`, `indirectdiffuse`: operands 4, 6, ... | **one helper** `irOperandOutputs()` (`passes/irOutputs.{h,cpp}`), called by UniformLifting (replacing its private copy), LICM (`loopDefs`), CSE (invalidation) and ConstFold (erasure, FR-022) |

Rules (contracts/ir-pass-light-constructs.md): a variable assigned (as a result or as an operand-written output) inside a light construct
or a `gather` construct is not a known constant at the construct's begin, at its boundaries or after its end; a variable written through an
operand is not a known constant after the writing instruction; a reader of an operand-written output of the loop body is never
hoisted out of it; a CSE entry that reads a variable is dropped when an instruction writes that variable through an operand.
