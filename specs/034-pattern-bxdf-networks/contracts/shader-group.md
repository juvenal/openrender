# Contract: shader groups of several layers (Shading)

Replaces spec 033's `contracts/shader-group.md` "Seams for spec 034". Implements FR-010 to FR-013, FR-019, US2, US6. Research R1 to R3, R10, R13.

## Builder (`src/libshader/shading/shaderGroup.h`)

```cpp
namespace openrender::shading {
    class ShaderGroupBuilder {
        public:
            explicit ShaderGroupBuilder(ShadingSystem &system);
            void begin();
            // Stage: parameter toParameter of the layer bound next (toLayer must be nullptr or "") is fed by output fromParameter of the pattern node
            // named fromLayer, resolved in the binding's attributes->patterns when shader()/node() runs. false only for a toLayer that names
            // something else (CODE_BUG).
            bool connect(const char *fromLayer, const char *fromParameter, const char *toLayer, const char *toParameter, EVariableType declaredType);
            // find(); check each staged connection (contracts/reference-parameters.md #6 to #13); on refusal: one diagnostic, false, nothing keyed.
            // Then bind() and setParameters(np, tokens, values) with the literals only. Every check that can refuse runs before bind().
            bool shader(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens, const void **values);
            // A pattern node: shader() plus the node rules (surface type, no STORAGE_GLOBAL parameter). request.type is kAnyShaderType, so bind() does not
            // check the type: the node rules are checked on the find() description first, in the same pass and before bind(), so a refused Pattern
            // takes no key (FR-008; the node rules come before the reference checks).
            bool node(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens, const void **values);
            // A CShaderGroup (one reference) when connections were staged, else the bound instance; nullptr if nothing was bound
            CShaderInstance *end();
    };
}
```

- A second `shader()`/`node()` in one `begin()`/`end()` is a caller error (O-6, approved 2026-12-03): `error(CODE_BUG, "ShaderGroupBuilder: a group binds one shader; its other layers are pattern nodes named through connect()\n")`, false.
- The "not supported before spec 034" refusal and its `CODE_INCAPABLE` text are removed. `ShadingSystem_GroupOneLayer` changes its expectation to the new
  behaviour (spec-mandated by FR-010; no test is disabled).
- `CRendererContext::getShader()` is unchanged for every binding with no reference: `begin`, `shader`, `end`, and `end()` returns the plain instance (byte identity).

## Assembly (in `end()`)

Given the terminal `T` and the resolved staged connections `(node_k, output_k, parameter_k)` in statement order:

```text
layers = []; seen = {}; edges = []
for each k in order:
    visit(node_k)                       // depth first
    edges += SEdge{source = terminalOf(node_k), output = output_k, dest = T, parameter = parameter_k}
visit(E):
    if E is a CShaderGroup:
        for each L in E.network.layers: add(L)                 // already in dependency order
        edges += E.network.edges                                // endpoints are instances: nothing to remap
        add(E.terminal)                                         // E's own instance becomes an ordinary layer here
    else: add(E)
add(L): if L not in seen: seen += L; layers.append(L); attach L
deduplicate edges (same source, output, dest, parameter)
connections = edges resolved against this network: sourceLayer = index of source in layers; destLayer = kTerminal if dest == T else index of dest
```

Indices are computed once per network and only for that network's `layers`; a network never reuses another network's indices. The order is topological (a
node's upstream precede it), deterministic (statement order, depth first) and each instance appears once (FR-010). A node with no consumer path is never added (US6:
lazy at the group level). A Bxdf's network is assembled the same way with `T = nullptr`; its own parameters are fed by `SBxdfConnection`s.

## Run (`libshader::groupPrepare`/`groupExecute`, `CShaderGroup`, `CShadingContext::runShaderNetwork`)

`groupPrepare(group)` returns the terminal's locals (`CShaderGroup::prepare` forwards); `groupRefreshMovingDefaults(group, ...)` reaches the terminal the same way. `groupExecute(group, locals)` calls `CShaderGroup::execute`:

```text
runShaderNetwork(network, terminalLocals):            // returns nodeLocals
    saved = (ss->currentShaderInstance, ss->currentLocals)   // restored on every exit: the backends set both and restore neither
    n0 = numRealVertices; nv = numVertices
    nodeLocals[i] = layers[i]->prepare(shaderStateMemory, varying, n0)         // defaults copied for 3 * n0 vertices
    for i in order: layers[i]->refreshMovingDefaults(nodeLocals[i], nv, ss->shutterFraction)   // GitHub #285 (amended 2026-12-05 at implement, F7: #285 moving defaults)
    for i in order:
        composite = copy of ss->varying; for g in the standard-global list: composite[g] = scratch copy of varying[g] (data-model.md)
        swap ss->varying = composite
        { LightingGate gate(ss, true); layers[i]->execute(context, nodeLocals[i]); }   // the layer's own backend (rslo or slo)
        restore ss->varying
        observer(layers[i], nv) if installed
        for c in connections with sourceLayer == i:
            dest = (c.destLayer == kTerminal) ? terminalLocals[c.destEntry] : nodeLocals[c.destLayer][c.destEntry]   // kTerminal never occurs with terminalLocals null
            copy per the container rule (contracts/reference-parameters.md)   // a connection overwrites what the primitive-variable dispatch wrote into the terminal's parameter
    (ss->currentShaderInstance, ss->currentLocals) = saved
then CShaderGroup::execute calls terminal->execute(context, locals)
```

- A node's defaults written in a moving named space follow the shutter like a plain shader's (GitHub #285, services 2.8.0) (amended 2026-12-05 at implement, F7: #285 moving defaults): `shade()`'s refresh reaches the terminal through `CShaderGroup::refreshMovingDefaults` (it forwards to the terminal: the base body is a no-op, so the override is required), and the node layers, whose locals exist only inside `runShaderNetwork`, are refreshed there with the state's `numVertices` and `shutterFraction` (read from the state, not from the composite varying), each by its own backend; a connection copy then overwrites a connected parameter as it overwrites a default. No new API, no services step.
- Every layer runs over every vertex of the batch, the derivative vertices of a ray hit included (US2.5): `nv` is the state's current count.
- The composite (R3: a fixed list of the standard globals a surface shader can name, copied for every node) makes every global write of a node invisible to the batch, to the other nodes and to the terminal: `Ci`, `Oi`, `N`, `P`, ... are not results (FR-007, A10).
- `LightingGate` saves and restores the previous `lightingSuppressed` (it moves to `shading.h`; `closureStep.cpp` uses the same class). With it closed, `illuminance`
  runs its body for no light, `ambient()`/`diffuse()`/`specular()`/`phong()` add nothing, `gather()` misses, `occlusion()`/`indirectdiffuse()` give their "no joy" value,
  and `lightsExecuted` and the light cache are untouched, so the terminal's lights run as they would without the network (US2.8).
- The message-passing builtins a node calls read the object's bound shaders as for any shader; a connected parameter of the terminal holds its default until the
  terminal runs (cross-layer messages are out of scope: Q3).
- A node's draws are keyed by its own instance (`ss->currentShaderInstance` is the layer while it runs: `execute.cpp:493`, `sloBackend.cpp:141`).
- Nothing per batch is stored on the group, the network or a node: two threads may run one group at once.

### Sites

| Site | With a group |
|---|---|
| `shade()` surface, displacement, atmosphere (`shading.cpp:1320-1346`, `1580`, `1602`, `1648`) | unchanged calls; atmosphere never holds a group |
| `shade()` with `displaceOnly` and message passing (`shading.cpp:1340-1347`) | the surface's group is prepared, not executed (its connected parameters hold their defaults) |
| `runSurfaceStep` (`closureStep.cpp:186`) | `executeClosures` gets `terminalOf(surface)` after `runShaderNetwork` (unreachable while no backend emits closures) |
| `planSurfaceStep` (`closureStep.cpp:84`) | `emitsClosures(*terminalOf(surface))` |
| volume step (`shading.cpp:763`), imager (`imager.cpp:93`), lights | never a group (Interior, Exterior, Imager and lights refuse references: FR-013) |

### Cost of a scene with no reference

No `CShaderGroup` exists: `shaderInstanceOf()` returns the plain instance and every call is the one made today. The only added work is the reference scan of the
four consumer statements' parameter lists at RIB time.

## Test seam

```cpp
void setNetworkRunObserver(void (*observer)(const CShaderInstance *layer, int numVertices)); // nullptr in production
```
