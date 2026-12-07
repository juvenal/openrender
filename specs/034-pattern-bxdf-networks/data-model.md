# Data Model: Pattern and Bxdf shader networks (spec 034)

Every entity below belongs to one domain, and the domain is named. Exact signatures are in `contracts/`. Research entries R1 to R21 give the reasons.

## Infra (`src/common/`, `libRIBCommon`)

### EVariableClass (`rendererc.h`, extended)

| Enumerator | Value | Meaning |
|---|---|---|
| `CONTAINER_UNIFORM` ... `CONTAINER_CONSTANT` | 0 to 4 | unchanged |
| `CONTAINER_REFERENCE` | 5 (appended) | an inline `reference <type> <name>` declaration: the value is one string `"<handle>:<output>"`, `type` is the target type |

### CVariable for a reference declaration (layout unchanged)

| Field | Value |
|---|---|
| `container` | `CONTAINER_REFERENCE` |
| `type` | the declared target type (`TYPE_FLOAT`, `TYPE_COLOR`, `TYPE_POINT`, `TYPE_VECTOR`, `TYPE_NORMAL`, `TYPE_MATRIX`; `TYPE_STRING` parses and is refused later) |
| `numItems` | `n` for `reference <type>[n]` (parses, refused later), else 1 |
| `numFloats` | 1 (one string value) |
| `name` | the parameter name |

`parseReference(&var, "reference color Kd")` (new, `variable.h`) answers it; `parseVariable()` refuses a `reference` declaration as it refuses any unknown word (the scanner recognises `reference` as a keyword only while `parseReference()` runs; under `parseVariable()` it is an ordinary identifier, so `reference color Kd` fails where a type is expected, and a parameter named `reference`, `"float reference"`, parses exactly as today), so
`Declare`, `Attribute`, `Option`, primitives and every other existing call site report "not declared" exactly as today.

## Scene Interface (`src/ri/parse/`, `src/ri/output/`)

| Element | Form |
|---|---|
| RIB | `Pattern "<shader>" "<handle>" <parameterlist>`; the handle is a mandatory second string (`RIB_PATTERN RIB_TEXT RIB_TEXT ribPL`) |
| C API (`ri.h`) | `RtVoid RiPattern(RtToken name, RtToken handle, ...)`, `RtVoid RiPatternV(RtToken name, RtToken handle, RtInt n, RtToken tokens[], RtPointer params[])` |
| Validity | `VALID_BXDF_BLOCKS` (attribute blocks, before `WorldBegin` included; never in `ObjectBegin`) |
| Back-end hook | `virtual void CRiInterface::RiPatternV(...)`: default ignores (preview, any non-rendering back-end) |
| ribOut | `Pattern "name" "handle"` then the parameter list as given; a `CONTAINER_REFERENCE` value written as a string |
| Reference value | `["<handle>:<output>"]` or the bare `"<handle>:<output>"`; split at the last `:`; both parts non-empty |

## Graphics State (`src/ri/state/`)

### CPatternTable (spec 025, unchanged code)

| Operation | Used by 034 |
|---|---|
| `define(handle, ShaderGroupRef)` | `CRendererContext::RiPatternV` on success, on `getAttributes(TRUE)` (copy-on-write) |
| `lookup(handle)` | `ShaderGroupBuilder` and `buildBxdfNetwork` when a reference resolves, against the binding's attributes |
| scope | value semantics: `AttributeBegin` clones, `AttributeEnd` drops; a nested definition shadows, a same-scope redefinition replaces in place |

The entry is a `ShaderGroupRef` to a node: a plain `CShaderInstance` (a node without references) or a `CShaderGroup` (a node with references). State never
interprets it (spec 025 FR-015). Shading turns it back with `patternNodeOf()` (a checked cast: `nullptr` for anything that is not a `CShaderInstance`, a
`CBxdfInstance` included).

### CAttributes (unchanged fields)

| Slot | May hold after 034 |
|---|---|
| `surface()`, `displacement()` | a plain instance, or a `CShaderGroup` (with references) |
| `bxdf()` | a `CBxdfInstance` (its network, if any, is inside it) |
| `atmosphere()`, `interior()`, `exterior()`, lights, imager (`COptions`) | a plain instance only (references refused: Q2) |
| `usedParameters` | the hook's answer: the union over every layer of every slot's group (FR-016, FR-017); a Bxdf's network counts only while a closure consumer is installed (FR-017) |

## Shading (`src/libshader/shading/`, `src/libshader/closures/`, `libRSLRuntime`)

### CShaderNetwork (new, `shaderNetwork.h`), immutable after construction, shared across threads

| Field | Type | Notes |
|---|---|---|
| `terminal` | `const CShaderInstance *` | the instance the network feeds (the group's terminal), or `nullptr` for a Bxdf's network; identity only, not owned |
| `layers` | `std::vector<CShaderInstance *>` | the node instances in dependency order, each once; one reference held per entry (`attach`/`detach`) |
| `edges` | `std::vector<SEdge>` | the persistent form: every connection of the network, endpoints as **instances** |
| `connections` | `std::vector<SConnection>` | the run form: `edges` resolved to indices of **this** network's `layers` (or `kTerminal`), computed once in `end()` |
| `usedParameters` | `unsigned int` | OR of `requiredParameters()` over `layers` |

### SEdge (persistent; what assembly copies from one network into another)

| Field | Type | Notes |
|---|---|---|
| `source` | `const CShaderInstance *` | the node layer whose output is read |
| `output` | `const CVariable *` | the output parameter in `source`'s parameter list (`entry`, container, `numFloats`) |
| `dest` | `const CShaderInstance *` | the layer whose parameter is fed: a node, or a group's terminal instance |
| `parameter` | `const CVariable *` | the parameter in `dest`'s parameter list |
| `pair` | `enum { Exact, ColorPointLike }` | A3's pair: the floats are copied as they are; kept for diagnostics and tests |

Assembly never copies indices: when node `E` (a `CShaderGroup`) joins a consumer's group, `E.network.edges` are copied as they are (their endpoints are instances,
and `E`'s terminal instance becomes an ordinary layer of the consumer), then `connections` is recomputed for the new `layers`.

### SConnection (run form, per network)

| Field | Type | Notes |
|---|---|---|
| `sourceLayer` | `int` | index into this network's `layers` |
| `sourceEntry` | `int` | the output's `entry` in the source layer's frame |
| `sourceUniform` | `bool` | the output's container is uniform/constant |
| `destLayer` | `int` | index into `layers`, or `kTerminal` (-1) when `dest == terminal` |
| `destEntry` | `int` | the parameter's `entry` in the destination frame |
| `destUniform` | `bool` | the destination's container is uniform/constant (only uniform -> uniform reaches here; varying -> uniform is refused) |
| `numFloats` | `int` | 1, 3 or 16 (the output's per-item float count) |

Copy rule, per batch after the source layer ran: varying -> varying copies `numFloats * numVertices` floats; uniform -> varying broadcasts `numFloats` floats to every
one of `numVertices`; uniform -> uniform copies `numFloats` floats. `numVertices` is the state's current count (the tripled count on a ray hit with derivatives).

### The standard-global copy (R3)

A fixed list, computed once per process from the renderer's declarations: the globals `VARIABLE_P` to `VARIABLE_ALPHA` that the RSL compiler lets a surface shader
name (`rslo.cpp:1169-1196`), each with its container and `numFloats`. Before each node runs, each is copied into a scratch buffer (varying: `numFloats *
numVertices` floats, uniform: `numFloats`) and the composite table points at the copies. The list does not depend on the node's `usedParameters`, so nothing rests on
the `.slo` metadata recording a global the shader only writes.

### CShaderGroup (new, `shaderGroup.h`): `final : public CShaderInstance`

| Member | Behaviour |
|---|---|
| ctor | takes the terminal (one reference) and the network (shared ownership: a node's group and every group built from it may share layers, never the vector); copies `flags`, `data`, `instanceKey`, aliases `parameters` and attaches `xform` from the terminal |
| dtor | clears `parameters` (not owned), detaches the terminal |
| `execute(ctx, locals)` | `ctx->runShaderNetwork(*network, locals)`, then `terminal->execute(ctx, locals)` |
| `prepare(mem, varying, n)` | `terminal->prepare(mem, varying, n)` (the terminal's own locals) |
| `requiredParameters()` | `terminal->requiredParameters() | network->usedParameters` |
| `getParameter`, `getParameterShape`, `getName`, `shaderDescription`, `setParameters` | the terminal's |
| `refreshMovingDefaults(locals, n, fraction)` | `terminal->refreshMovingDefaults(...)` (amended 2026-12-05 at implement, F7: #285 moving defaults): the base body is a no-op, so a facade that does not override it gives the terminal no refresh; the node layers are refreshed by `runShaderNetwork` |
| `illuminate` | unreachable (a light never has references): `assert(false)` and nothing |
| `terminal()` | the terminal instance (`terminalOf()` uses it) |

It takes no instance key of its own (the terminal took one at its bind). It counts in `stats.numShaderInstances` as any instance does.

### Helpers (`shaderGroup.h`, `shaderRefs.h`)

| Function | Answer |
|---|---|
| `CShaderInstance *terminalOf(CShaderInstance *)` | the group's terminal, or the instance itself |
| `CShaderInstance *patternNodeOf(const ShaderGroupRef &)` | checked cast for a table entry, `nullptr` if not an instance |
| `void setNetworkRunObserver(void (*)(const CShaderInstance *layer, int numVertices))` | test seam, null in production (US6) |

### ShaderGroupBuilder (extended, contracts/shader-group.md)

State: the staged connections (`SStagedReference`: handle, output, destination parameter, declared type), the bound terminal, the resolved nodes.

| Call | Effect |
|---|---|
| `begin()` | clears the staged list and the terminal |
| `connect(from, output, to, parameter, declaredType)` | stages; `to` must be null or empty (the layer bound next); resolution and checks happen in `shader()`/`node()` |
| `shader(request, ...)` | `find()`; check every staged reference (R9); on any refusal: one diagnostic, return false, nothing keyed; else `bind()`, `setParameters(literals)` |
| `node(request, ...)` | as `shader()` with `request.type = kAnyShaderType`, **with** the node rules checked on the `find()` description in the same pass, before `bind()`: type `SL_SURFACE`, no `STORAGE_GLOBAL` parameter (R4); a refusal takes no key |
| `end()` | `CShaderGroup` if connections were staged and resolved, else the instance; `nullptr` if nothing was bound |

### CShadingContext (extended)

| Member | Notes |
|---|---|
| `float ***runShaderNetwork(const CShaderNetwork &, float **terminalLocals)` | allocates node locals from `shaderStateMemory` with `numRealVertices`; per layer: composite varying (the standard-global copy), `LightingGate`, `layer->execute()`, restore, then copy every connection out of that layer into node locals or `terminalLocals` (`destLayer == kTerminal`; null for a Bxdf network); the observer fires once per layer run; after preparing the node locals and before the first layer runs, `layer->refreshMovingDefaults(nodeLocals[i], numVertices, shutterFraction)` for every layer (amended 2026-12-05 at implement, F7: #285 moving defaults); saves `currentShaderInstance` and `currentLocals` on entry and restores them on every exit; returns the per-layer locals (valid until `shade()`'s `memEnd`), which `runBxdfStep` reads |
| `LightingGate` (moved from `closureStep.cpp`) | RAII; saves the previous `lightingSuppressed` and restores it (nesting-safe) |

### CBxdfInstance (`closures/bxdfInstance.h`, extended)

| Field | Type | Notes |
|---|---|---|
| `network` | `std::shared_ptr<const CShaderNetwork>` | null without references (then nothing below is used) |
| `connections` | `std::vector<SBxdfConnection>` | one per connected parameter |
| `numbers` | `std::vector<float>` | 3 floats per table parameter: the statement's typed, defaulted, range-handled literal values (a copy of `RiBxdfV`'s locals) |
| `strings` | `std::vector<std::string>` | one per table parameter: owned copies (the RIB parser's arena is rewound after every statement, gotcha 40) |
| `stringPointers` | `std::vector<const char *>` | one per parameter, `strings[p].c_str()` (a string parameter's value is the address of a `const char *`, as `create` receives it) |
| `values` | `std::vector<const void *>` | one per parameter, pointing into `numbers` or `stringPointers` (stable: none of the vectors is resized after construction) |

Filled only when the statement has references; a Bxdf without references stores nothing new and calls `build` as today. Per point, `runBxdfStep` copies `values`
into an arena array and replaces the connected entries with that point's clamped values.

### SBxdfConnection

| Field | Type | Notes |
|---|---|---|
| `param` | `int` | the table parameter index |
| `sourceLayer`, `sourceEntry`, `sourceUniform`, `numFloats` | as in `SConnection` (indices into the Bxdf's own network) | `numFloats` is 1 (float) or 3 (color, or a point-like output into a color) |
| `exclusiveMin` | `bool` | the table's `connectable[param] == 2`: a value at or below the minimum is clamped to `nextafterf(minValue, +inf)`, for `dielectric`'s `ior` `nextafterf(0, 1)` (O-2) |
| `warnKey` | `std::string` | the per-frame warning key: `"bxdfclamp:" + handle-or-address + ":" + param name` |

### OrBxdfTable 1.1.0 (`closures/bxdfAbi.h`, C17), appended members

| Member | Type | Notes |
|---|---|---|
| `connectable` | `const unsigned char *` | `numParams` entries or `NULL`: 0 no, 1 yes, 2 yes with an exclusive minimum |
| `buildPoint` | `const OrClosureNode *(*)(const OrBxdfData *, const void *const *values, const OrBxdfPoint *, const OrClosureAllocator *)` | `values` as `create`'s, this point's, never NULL entries |

Present when `header.structSize >= offsetof(OrBxdfTable, buildPoint) + sizeof(buildPoint)`. `OrBxdfParam` and `OrBxdfPoint` are unchanged.

## Renderer core (`src/ri/render/rendererContext.cpp`)

| Statement | 034 behaviour (contracts/pattern-statement.md, contracts/reference-parameters.md) |
|---|---|
| `RiPatternV` | `-P:N` client returns; empty handle refused; split; builder `connect()` x k, `node()`, `end()`; define in the table |
| `RiSurfaceV`, `RiDisplacementV` | no reference: today's `getShader()`; with references: the builder; a refusal binds nothing (the previous binding stays) |
| `RiBxdfV` | references checked against the table and resolved by `buildBxdfNetwork` before `create`; a refusal binds nothing |
| `RiLightSourceV`, `RiAreaLightSourceV`, `RiAtmosphereV`, `RiInteriorV`, `RiExteriorV`, `RiImagerV` | a reference refuses the statement, `CODE_INCAPABLE`, naming the shader type; the lights' failure exit clears `pendingInstanceKey` |

## State transitions

- **Node**: `Pattern` statement -> (checks pass) bound instance with one key -> defined in the scope's table -> referenced by groups (each holds a reference) ->
  released when the table entry is replaced or its scope ends and no group holds it.
- **Group**: consumer statement with references -> built once, immutable -> held by the slot (and by tables, for a node with references) -> per batch:
  `prepare` (terminal), `execute` (nodes in order, copies, terminal) -> released with the last holder.
- **Bxdf network**: `Bxdf` statement with references -> network on the `CBxdfInstance` -> runs only in `runBxdfStep` (a consumer installed) -> released with the instance.
