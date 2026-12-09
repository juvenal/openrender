# Research: RIS-style Pattern and Bxdf shader networks for RSL (spec 034)

**Date**: 2026-12-03. **Base**: worktree `034-pattern-bxdf-networks` at `428b889e` (master `030623ab` merged) when this was written; since the analyze stage (2026-12-04) the comparison base is master `13f58c75` (#284, #288 and #291 included; the tree outside `specs/` equals it, and the `src/` line numbers below were rechecked against it and still hold: #291 edited `shading.cpp` line for line at 191, 344 and 1278). Everything below was found by reading the
source unless a measurement is named. One measurement was made (M1); nothing was built or rendered in the worktree.

Each entry: **Decision**, **Rationale**, **Alternatives considered**. Entries marked **[maintainer, approved]** were open questions O-1 to O-6, approved by the maintainer as recommended on 2026-12-03 (plan.md "Maintainer decisions").

## Measurements

### M1. `varying matrix` is legal in RSL, in both formats (Q7's check)

A scratch shader `surface vm(varying matrix M = 1; output varying matrix Mout = 1; output varying color Cout = 0;)` that multiplies a varying
`matrix "current" (s, 0, 0, 0, 0, t, ...)` by `M` was compiled with the main checkout's `oshader` (read-only use, output in the session scratchpad):
`oshader -o vm.rslo` exit 0, `oshader --jit -o vm.slo` exit 0. The `.rslo` header keeps `varying matrix M = 1` and `output varying matrix Mout = 1`: the
unassigned varying parameter `M` is **not** lifted to uniform by the optimizer. **Decision**: `matrix` stays in the accepted `reference` types (FR-002). The
same measurement shows that an `output` parameter is written `output varying <type> <name>` in the object and that the loaders record it as
`STORAGE_MUTABLEPARAMETER` (`rslo.y:341`, `sloLoader.cpp:277`).

## Decisions

### R1. A multi-layer group is a `CShaderInstance` subclass (`CShaderGroup`), a facade over its terminal layer

**Decision**: a binding whose parameters carry resolved references becomes a `CShaderGroup final : public CShaderInstance` that holds the terminal layer (the
statement's own instance) and an immutable `CShaderNetwork` (the upstream node layers in dependency order and the connections). The slot holds the group;
`shaderInstanceOf()` keeps its `static_cast` and returns the group. Every virtual delegates to the terminal except `execute()` (runs the network, then the
terminal) and `requiredParameters()` (the union over every layer). `prepare()` returns **the terminal's own locals**, unchanged. The data members the
sites read directly (`parameters`, `flags`, `data`, `xform`, `instanceKey`) are copies of the terminal's (the parameter list is aliased, not owned).
A binding with no reference is not a group: it stays the plain instance (FR-010's "group of one layer is its instance").

**Rationale**: every shading, hook and services site converts the slot with `shaderInstanceOf()` first (`shading.cpp:1180-1346`, `shaderParameters.cpp`,
`rendererShadingServices.cpp:497` `selectMessageInstance`, `closureStep.cpp:53`). A facade gives FR-016's union, FR-017 for the shader slots (the Bxdf slot's network counts only with a consumer: R12) (through
`CAttributes::usedParameters`, read by `rendererFrame.cpp:48`) and FR-018 (message passing and `shadername()` read the terminal) with no caller changed,
which is the seam spec 033's contract promised ("no caller of the builder or of the run helpers changes"). Returning the terminal's locals from `prepare()`
keeps the primitive-variable dispatch (`pl.cpp` writes `locals[accessor][entry]`) and the `ACCESSOR_SURFACE` message reads exactly as they are.

**Alternatives considered**:
- *A `CShaderGroup : CShaderGroupRefTarget` that is not an instance* (spec 033's sketch). Every `shaderInstanceOf()` would have to become a checked
  resolver, and each of the ~20 sites would then see only the terminal: a site that was missed would silently run the terminal alone (no error, wrong
  image). Rejected.
- *Nodes inlined into the terminal's frame* (one locals block for all layers). Breaks the backend-neutral frame layouts and the JIT's compiled offsets.
  Rejected.

**Guard**: the composite is never handed to a backend. `IShaderBackend::execute`, `initialise` and `executeClosures` `static_cast` their argument to
`CProgrammableShaderInstance`; the three call sites that reach a backend from a slot value are `CShadingContext::execute` (`execute.cpp:184`, reached only
through an instance's own `execute()`), `closureStep.cpp:84` (`emitsClosures`) and `closureStep.cpp:186` (`executeClosures`). The two closure sites take
`terminalOf(surface)` (a new inline in `shaderGroup.h`: the group's terminal, or the instance itself), and `runSurfaceStep` runs the network into the
terminal's locals before `executeClosures` (unreachable today: no built-in backend emits closures, but spec 036 will not have to find it).

### R2. Node locals are allocated per call, inside the group's `execute()`, not in `prepare()`

**Decision**: `CShaderGroup::execute(context, locals)` calls `CShadingContext::runShaderNetwork(network, locals)` (a new member in `shading.cpp`), which
allocates each node's locals from the context's `shaderStateMemory` (inside `shade()`'s `memBegin`/`memEnd`) with `node->prepare(shaderStateMemory,
varying, numRealVertices)`, runs the nodes, copies the connections, and returns; the group then calls `terminal->execute(context, locals)`.

**Rationale**: a group is shared by every thread; nothing per batch may live on it. Preparing in `execute()` keeps `groupPrepare()`'s return value the
terminal's locals (R1) with no side table. Nodes take no primitive variables (R6), so nothing between `prepare()` and `execute()` needs their locals.
`prepare(n)` allocates `3 n` per varying variable (`shader.cpp:663`) for the ray-hit derivative vertices; `numRealVertices` is the pre-tripling count in every
`shade()` path (`shading.cpp:1356-1359`, `1518`), so the allocation covers `numVertices` in all of them.

**Alternatives considered**: a hidden prefix slot before the terminal's locals (needs the terminal's variable count, which only `CRslPayload` knows: a third
backend would not); a per-state map from locals pointer to network frame (lifetime bookkeeping for no gain). Rejected.

### R3. A node runs over a private copy of the globals it references, with the lighting gate closed

**Decision**: before each node runs, `runShaderNetwork` builds a composite varying table (the pattern of `iterateBoundAreaLight`, `shading.cpp:2254-2286`): a copy of
`ss->varying` in which every standard global a surface shader can name (the fixed list `VARIABLE_P` to `VARIABLE_ALPHA` of `rslo.cpp:1169-1196`, with each global's
container and float count; every one is allocated in every shading state, uniform ones with `numFloats` floats and varying ones with `numFloats * 3 * maxGridSize`: `newState()`, `shading.cpp:1748-1761`) points at a scratch copy seeded from the batch's
values; it swaps `ss->varying` for it around the node's `execute()` and restores it after. The list is fixed, not taken from the node's `usedParameters`: whether the
`.slo` metadata records a global the shader only writes was not verified, and a fixed list makes the question irrelevant. Cost: about 60 floats per vertex per node
per batch, only in scenes with networks; restricting the copy to the node's `usedParameters` is a later optimisation once the `.slo` side is checked. The lighting gate
(`CShadingState::lightingSuppressed`, spec 035 FR-019) is closed around every node run by `LightingGate`, which moves from `closureStep.cpp`'s anonymous namespace to
`shading.h` and **saves and restores the previous value** (a node run inside a `closures` surface step must not reopen the gate). `runShaderNetwork` also saves `currentShaderInstance`
and `currentLocals` of the state on entry and restores them on every exit: the backends set both and restore neither, and on the Bxdf path no terminal runs after the nodes to overwrite them (analyze L7).

**Rationale**: the RSL compiler declares no global read-only in a surface shader (`rslo.cpp:1169-1196`: `P`, `N`, `Ng`, `I`, `E`, `dPdu`, `dPdv`, `Cs`, `Os`, `Ci`,
`Oi`, `u`, `v`, `du`, `dv`, `s`, `t`, `time`, `alpha`, ... are all writable), so a node can write any of them. FR-007 and A10 make the node's `Ci` and `Oi`
(and every other global write) not a result; with the composite, the terminal sees the batch exactly as it would without the node, and node B never sees
node A's global writes. The gate makes `illuminance`, `illuminate` queries, the ambient builtins, `gather()` and `occlusion()`/`indirectdiffuse()` behave as if no light
or GI were present (FR-007, US2.8, US3.5) and never touches `lightsExecuted` or the light cache (`iterateLights` returns before them, `shading.cpp:2129`). A node's
`trace()` is not gated (spec Edge Cases: it behaves as in any surface shader).

**Alternatives considered**: save and restore only `Ci`/`Oi` around all nodes (a node writing `N` would change the terminal's `N`; node B would see node A's
writes); a composite of every global including AOVs (copies up to ~125 buffers per node per batch). Rejected.

### R4. A node's parameter that is a declared global (`STORAGE_GLOBAL`) is refused at the `Pattern` statement

**Decision**: a `Pattern` whose shader has any parameter the loader turned into `STORAGE_GLOBAL` (its name and type match a declared global variable, typically an
AOV: `rslo.y:349-366`) is refused, naming the parameter. A `reference` into a consumer parameter that is `STORAGE_GLOBAL` is refused too.

**Rationale**: such a parameter lives in the batch's global buffer, not in the node's locals (`varyingSizes` 0); `prepare()` writes its default straight into
`varying[entry]` (`shader.cpp:710-713`), so merely preparing the node would overwrite the batch's AOV, and the "output" flag is lost for it (the storage replaces
`STORAGE_MUTABLEPARAMETER`). Refusing is simple and keeps FR-007 ("only its `output` parameters are its result"). A user renames the parameter.

**Alternatives considered**: prepare the node against a composite in which those entries are scratch (works, but adds a prepare-time composite for a case no
scene needs); allow it and document the AOV write (contradicts FR-007). Rejected; listed as a known limitation.

### R5. References are validated against the description before any key is taken

**Decision**: the builder resolves and checks every staged reference against `ShadingSystem::find()`'s `CShader` (no instance, no key) before it calls
`ShadingSystem::bind()` (which takes the key). The node rules of `node()` (type surface, no `STORAGE_GLOBAL` parameter: R4) are checked on the same `find()` description in the same pass, before
`bind()`: a `Pattern` that a node rule refuses takes no key either (analyze M1, FR-008). A refused consumer statement returns before `bindSurface`/`bindDisplacement`/`bindBxdf`, so the previous
binding is unchanged (US1.4) and `pendingInstanceKey` is untouched. Today's "shader not found" path (which binds null) is unchanged.

**Rationale**: FR-008 and FR-009 (no key on refusal) and the `LightKey_NoLeakAcrossFailedLight` rule; byte identity of every scene without references.

### R6. Primitive variables bind to the terminal layer only; FR-016 corrected **[maintainer, approved: O-1]**

**Decision**: `findShaderParameter` keeps searching the terminal of each slot (displacement, surface, atmosphere) and does **not** search the nodes. A node
parameter takes no primitive variable in 034.

**Rationale**: the primitive-variable dispatch writes `locals[variable->accessor][variable->entry]` with the `CVariable` the lookup returned (`pl.cpp:99-108`,
`153-162`, `245`, ...). A node parameter carries `accessor = ACCESSOR_SURFACE` (a node is a surface shader) and an `entry` in the **node's** frame; the
locals the dispatch writes are the **terminal's** (R1). A primvar named like a node parameter would therefore be written into the terminal's frame at the
node's index: memory corruption, not a feature. RIS reaches primvars from patterns through a primvar node (`PxrPrimvar`), not by name binding, so this
matches the authoring model. FR-016's first half (the union of `usedParameters`) is implemented through R1.

**Alternatives considered**: give node parameters their own accessors (the accessor array is fixed at `NUM_ACCESSORS`, and a node shared by two groups has one
`CVariable` but would need a different slot in each); copy primvar values into node locals in the group run (needs the pl to dispatch into a second frame;
a new mechanism for a case the spec does not test). Rejected. **O-1, approved by the maintainer 2026-12-03: FR-016's second sentence was corrected in spec.md to match (primitive variables bind to the
terminal layer only; `findShaderParameter` does not search the nodes).**

### R7. `reference` is an inline-declaration class in `libRIBCommon`'s variable grammar: `CONTAINER_REFERENCE`

**Decision**: `variable.l` gains the keyword `reference` (token `VAR_REFERENCE`), **recognised only while `parseReference()` runs** (a scanner flag that entry point sets and clears; under `parseVariable()` the word is an
ordinary identifier, so a parameter named `reference` still parses as today: FR-021, analyze L2); `variable.y` accepts `reference <type> <name>` and `reference <type>[n] <name>`
and sets `container = CONTAINER_REFERENCE`, `type` = the declared target type, `numItems` = n (1 without brackets), `numFloats = 1` (the value is one
string). `EVariableClass` (`common/rendererc.h`) gains `CONTAINER_REFERENCE` **after** `CONTAINER_CONSTANT`, so no existing value moves (the inspection
library's `rslo.h` has its own enum and is untouched, gotcha 42). `CVariable`'s layout is unchanged. No RI token is added (`uniform`, `varying` are not RI
tokens either), so `Common_VocabularyConsistency` is unaffected. Types the grammar cannot spell (`struct`, `bxdf`) fail the parse.

The grammar is reached through **a second entry point**, `int parseReference(CVariable *, const char *declaration)` (declared in `variable.h`), which allows the
`reference` keyword; the existing `parseVariable()` refuses it (returns FALSE, exactly what it does today for any word it does not know). So the new class reaches
only the code that asks for it:
- the renderer core's split helper (the four consumer statements and the six statements that refuse a reference, contracts/reference-parameters.md);
- `ribOut`'s two `writePL` overloads, as the fallback after `parseVariable()` fails: a `CONTAINER_REFERENCE` value is written as one string (they switch on
  `type`, so `reference color` would otherwise print a `char **` as `%g %g %g`);
- `parameterListCheck` (`rib.y:213`, primitives), only to replace the generic "not declared" with "a reference parameter is accepted only by Pattern, Bxdf,
  Surface and Displacement".

Every other one of the 67 `parseVariable()` call sites (35 in `rendererContext.cpp`, 24 in `ribOut.cpp`, `declarations.cpp`, `pl.cpp`, `channelRegistry.cpp`,
`blobby.cpp`, `texture3d.cpp`, `shader.cpp`, `rib.y`) keeps today's behaviour: a `reference` declaration in `Declare`, `Attribute`, `Option`, `DisplayChannel`,
`Hider`, a primitive or a shader's own `setParameter` is "not declared", as any unknown declaration is now. No `switch (container)` can meet the new value.

**Rationale**: FR-002 ("the declaration and its handling live where the other inline-declaration classes are": the same grammar in `libRIBCommon`); `ribOut`, which
is Scene Interface and links no Shading, needs to know the value is a string; a single entry point that returned the new class to all 67 sites would need each
one audited (eight of them `switch` on the container with a `CODE_BUG` default).

**Alternatives considered**: `parseVariable()` itself returns `CONTAINER_REFERENCE` (67 call sites to audit and test); strip a leading `reference ` in the renderer
core only (ribOut would print garbage); a new `CVariable` field (changes the layout of a class every library shares). Rejected.

### R8. The reference value: one string `"<handle>:<output>"`, split at the last colon

**Decision**: the value must be exactly one string (`["chk:Cout"]` or the bare `"chk:Cout"`, both reach the core as a one-element string array: `rib.y:863-875`).
It is split at the **last** `:`; both parts must be non-empty. An RSL output name is an identifier and holds no colon, so a handle may contain colons.

### R9. Connection checks and the conversion rule

**Decision** (in this order; the first failure is the one reported, one diagnostic per statement, `CODE_BADTOKEN` unless named):
1. the declaration's type is one of `float`, `color`, `point`, `vector`, `normal`, `matrix`, and `numItems == 1` (`string`, arrays refused);
2. the value is well formed (R8);
3. the handle resolves in `attributes->patterns` **at this statement** (`CODE_BADHANDLE`; a forward reference, a handle from a closed scope and a cycle
   all fail here: A5);
4. the node declares that output, as an `output` parameter (`STORAGE_MUTABLEPARAMETER`), `numItems == 1`; the diagnostic lists the node's real output names;
5. the consumer declares the parameter, `numItems == 1`, not `output`, not `STORAGE_GLOBAL` (R4); for a Bxdf: the table has it and declares it connectable
   (R11);
6. the declared type equals the consumer parameter's type (a declaration that disagrees with the shader is an authoring error, refused naming both);
7. the output's type equals the parameter's type, or the pair is `color` with one of `point`/`vector`/`normal` in either direction (accepted, the three floats copied
   as they are, one `CODE_CONSISTENCY` warning per connection at the statement, PRMan's R10050); every other pair is refused naming both types (R10041);
8. container: a `varying` output into a `uniform` parameter is refused ("must be declared varying"); a `uniform` output into a `varying` parameter is broadcast.

A parameter given twice in one statement (two references, or a reference and a literal) is refused **[maintainer, approved: O-5]**: the alternatives (last wins as for literals;
the reference wins) both leave the author unsure which value runs.

### R10. Group assembly: the network is the transitive closure of the terminal's references

**Decision**: a node with references is itself stored as a `CShaderGroup` in the pattern table (its terminal is the node's own instance, its network its upstream).
When a consumer references node `E`, the builder adds `E`'s network layers (already in dependency order) and then `E`'s terminal instance, each **once**
(deduplicated by instance identity, depth-first in the order the references appear on the statement), and copies `E`'s edges, whose endpoints are
instances (so `E`'s terminal, an ordinary layer of the new group, needs no remapping); the run-time indices are computed once for each network's own `layers`
(data-model.md `SEdge`, `SConnection`). The result is a topological order by construction (a reference names an existing node, so the graph is a DAG: A5).
Nodes are identified by their instance (one key each, taken at their `Pattern` statement: FR-008, FR-012, US2.2).

**Lazy layers (US6, FR-019)** are structural: a group contains only the nodes reachable from its terminal, so a node nobody reads is in no group and never runs,
and a node read only by an unread node is not reachable either. A read node runs once per batch per group. No elimination pass exists to get wrong.
A test seam (`setNetworkRunObserver`, null in production, like spec 054's observers) counts node runs.

### R11. The Bxdf interface steps to 1.1.0 with `structSize`-guarded trailing table fields **[maintainer, approved: O-2, O-3]**

**Decision**: `OrBxdfTable` gains two trailing members after `build`, read only when `header.structSize` covers them:
```c
const unsigned char *connectable; /* numParams entries or NULL: 0 not connectable, 1 connectable, 2 connectable with an exclusive minimum */
const OrClosureNode *(*buildPoint)(const OrBxdfData *data, const void *const *values, const OrBxdfPoint *point, const OrClosureAllocator *alloc);
```
`OrBxdfParam` is not touched (it is laid out in static arrays: a new member changes the stride, a MAJOR break). `OR_BXDF_ABI_VERSION` becomes 1.1.0 (MINOR,
additive). A table that does not provide both (structSize too small, a NULL member, or `connectable[p] == 0`) is refused a `reference` on that parameter
(FR-014). A Bxdf with no `reference` calls `build` exactly as today (US3.2: trees byte for byte). The four built-ins provide both; their `buildPoint` assembles
the same private data struct from `values` and calls the same lobe code as `build`, so equal values give bit-identical trees.

The host clamps each connected value per point and per channel to `[minValue, maxValue]` exactly as the literal path clamps (`rendererContext.cpp` RiBxdfV step 3),
for `OR_BXDF_CLAMP` **and** `OR_BXDF_REFUSE` parameters (Q5: a connected value never refuses the frame), with one `CODE_RANGE` warning per (Bxdf instance,
parameter) per frame through `ClosureFrame::firstInFrame()` (key: the Bxdf's handle or address and the parameter name). A `connectable` value of 2 says the minimum
is exclusive: the host clamps to `nextafterf(minValue, +inf)`. Only `dielectric`'s `ior` uses it (its descriptor minimum is 0, inclusive, and `create` refuses 0:
`builtinBxdfs.cpp:182-186`). **O-2, approved by the maintainer 2026-12-03**: a connected `ior` at or below 0 is clamped to `nextafterf(0, 1)`
(the alternatives `FLT_MIN` and 1.0 were rejected).

Connected colours are **not** passed through `COptions::convertColor`: a connected value is already an RSL colour (three channels), while `ColorSamples`
conversion applies to RIB literals (RISpec 3.2 section 4.1.3). US3.1's "ColorSamples for a colour" is read as "a literal is converted, a connected value
is already converted" (**O-3, approved by the maintainer 2026-12-03**: `ColorSamples` converts literals only).

The step is visible in one more existing test: `tests/closures/test_bxdf_registry.cpp` registers a `p4_newer_minor` table at `OR_ABI_VERSION(1, 1, 0)` to test "a newer MINOR of the supported MAJOR loads
with a warning"; with the host at 1.1.0 that table is the host's own version, so the case moves to `(1, 2, 0)` (the third expectation change, tasks.md T074; analyze M4).

**Alternatives considered**: build per-point data with `create`/`destroy` per point (no ABI change, but FR-014 asks for an interface step, and `create`
allocates); a per-point override pointer array in `OrBxdfPoint` (makes every table read overrides even without references). Rejected.

### R12. Where a Bxdf's nodes run

**Decision**: `CBxdfInstance` gains an owned `CShaderNetwork` (null without references), a list of `SBxdfConnection` (parameter index, source layer, source
variable, channels, clamp rule) and, with references only, an owned copy of the statement's typed literal values (`RiBxdfV` builds them as locals and drops them
after `create`; the strings point into the RIB parser's arena, which is rewound per statement, gotcha 40, so they are copied). `runBxdfStep` runs `context.runShaderNetwork(network, nullptr)` before its build loop and passes, for each real point,
the merged value list (the statement's literals, and the connected values read from the node outputs at that point, clamped) to `buildPoint`. With no
consumer installed, `planSurfaceStep` returns the IR-026 plan before any of this (FR-015): the nodes never run. `usedShaderParameters` adds the network's
`usedParameters` only when `CShadingContext::defaultClosureConsumer() != nullptr`, mirroring the `PARAMETER_CS | PARAMETER_OS` term at
`shaderParameters.cpp:46-47` (FR-017 as narrowed at plan): without a consumer the hook's answer is exactly the no-reference answer, which keeps IR-026's byte identity (spec 035 risk R-4:
an extra derivative bit would change `du`/`dv`) and the frame's "static for shading" decision.

### R13. Builder API (spec 033's seam, given a body)

**Decision**:
```cpp
class ShaderGroupBuilder {
    explicit ShaderGroupBuilder(ShadingSystem &system);
    void begin();
    // Stage a connection into the layer the next shader() binds (toLayer nullptr or "") from output fromParameter of the pattern node named fromLayer.
    // fromLayer is resolved in the binding's attributes->patterns when shader() runs. declaredType is the reference declaration's type.
    bool connect(const char *fromLayer, const char *fromParameter, const char *toLayer, const char *toParameter, EVariableType declaredType);
    // Bind the terminal: find(), check the staged connections against the description (no key on refusal), bind(), setParameters(literals)
    bool shader(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens, const void **values);
    // A Pattern node: as shader(), plus the node rules (surface type, no STORAGE_GLOBAL parameter: R4), checked on the find() description before bind(); request.type is kAnyShaderType
    bool node(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens, const void **values);
    // The bound group: a CShaderGroup when connections were staged, else the plain instance; nullptr if nothing was bound
    CShaderInstance *end();
};
// The Bxdf form: checks staged connections against a table and builds the network the CBxdfInstance owns
std::unique_ptr<CShaderNetwork> buildBxdfNetwork(const OrBxdfTable &table, const CAttributes &attributes, std::span<const SStagedReference> refs,
                                                 std::vector<SBxdfConnection> &connections); // nullptr with the diagnostic on refusal
```
`connect()` and multi-layer groups are accepted; the `CODE_INCAPABLE` "before spec 034" text is removed (FR-010) and `ShadingSystem_GroupOneLayer`'s expectation
changes accordingly (a spec-mandated change of a test's expectation, not a disabled test). A second `shader()`/`node()` call in one group is a caller error
(`CODE_BUG`; **O-6, approved by the maintainer 2026-12-03**): the other layers of a group are pattern nodes named through `connect()`, never a second bound shader. The OSL-shaped string
`connect(fromLayer, fromParameter, toLayer, toParameter)` is kept so spec 049 can place an OSL group behind the same builder (reference doc section 11.1 step 2).

**Rationale**: handles resolve where they are written (A5), so the builder resolves them against the binding's attributes; Shading may read Graphics State
(`attributes.h` is already included by `shaderParameters.cpp`), so no new edge and no new interface.

### R14. Where `Pattern` lives in each layer of the Scene Interface

**Decision**: `RIB_PATTERN` (`rib.l`: `Pattern`), one rule `RIB_PATTERN RIB_TEXT RIB_TEXT ribPL` (the handle is mandatory: a missing handle is a syntax error);
`RiPattern(RtToken name, RtToken handle, ...)`/`RiPatternV` in `ri.h` and `ri.cpp` with `checkAttribute("RiPattern", VALID_BXDF_BLOCKS)`; a virtual
`CRiInterface::RiPatternV` that ignores the statement (the preview and every non-rendering back-end inherit it, as for `RiBxdfV`); `CRibOut::RiPatternV` writes
`Pattern "name" "handle" <pl>`; `CRendererContext::RiPatternV` does the work (contracts/pattern-statement.md). Python `Pattern(self, name, handle,
parameterlist=None)` and Lua `Ri:Pattern(name_str, handle_str, parameterlist)` write the statement; both refuse a missing or empty handle at the call.

### R15. Test shaders live in `tests/networks/shaders/`, not in `tests/shaders/probes/` **[maintainer, approved: O-4]**

**Decision**: the network test shaders (patterns with `output` parameters, consumers with `varying` parameters) live in a suite-local directory
`tests/networks/shaders/`, compiled by `tests/networks/CMakeLists.txt` with `CMake/CompileShader.cmake` exactly as `tests/closures/shaders` and
`tests/arealight/shaders` are, and the sweep entries get that directory in front of `OPENRENDER_TEST_SHADERPATH` (the block at `determinism-scenes.cmake:941`).

**Rationale**: `tests/shaders/probes/CMakeLists.txt` states that the 137-shader checks (`ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Compiler_Bytes137`,
`Compiler_Detection`, `Compiler_MetadataEqualsReader`, `ShaderMetadata_Shipped`, `Sloinfo_Output137`) read the probes directory too ("59 shipped + 78 here"). A probe
added there grows that set and needs a reference `.rslo` and two `shaders.sha256` lines captured on macOS **and** Linux. A suite-local directory keeps the 137
untouched, which is what FR-021 and FR-024 ("as the area-light and closure tests' do") ask. The coordinator's brief suggested `tests/shaders/probes/`; the plan
departs from it for this reason; **O-4, approved by the maintainer 2026-12-03**.

### R16. Byte identity is proven by four independent checks

**Decision**: (1) spec 054's byte oracle (`specs/054-shading-rate-all-hiders/tools/oracle.py`, `--record` on a build of this worktree before its first source edit (the starting tree: master `13f58c75`, plus spec artifacts only; tasks.md T007, not a detached worktree), `--check` on the
finished branch, every file of every scene of `examples/rib`, `examples/rib/tests`, the GI and contract scenes; long: a task at `-j2`, never in the plan stage);
(2) the 137-shader byte checks unchanged (no compiler change); (3) the instance-key tests (`LightKey_*`, `Bxdf_NoKey`, spec 039's key tests) unchanged, plus a new
`Network_NoReferenceIsPlainInstance` that asserts a binding with no reference is not a `CShaderGroup` and that `groupPrepare`/`groupExecute` take the old path;
(4) the everyday suite and the full determinism sweep (915 entries) green with no reference re-captured and no threshold widened. On Linux the sweep and the
everyday set run in the spec's own tree over ssh (project memory "GCC 13 -Werror on Linux validation").

### R17. Determinism

**Decision**: nothing new draws except the nodes' own shaders, which draw from their own instance key (FR-022, spec 039); groups add no sampler state. The order
of node runs is fixed by the group (R10). Instance keys of nodes come from the statement order (the core's `shaderOrdinal`), so `-P:N` servers, which parse the RIB
themselves, take the same keys. A node's identity is therefore its statement ordinal: a shader added after the node does not move it, a shader added before does (US5.3 says "draws", not "ordinal").
**Inherited and not changed (analyze M2, 2026-12-04):** `RiWorldBegin` resets `shaderOrdinal` to 0 when there is no `FrameBegin` (`currentOptions->frame < 0`), so a pre-world `Pattern` node takes
ordinal 0 and the world's default surface takes ordinal 0 again (the first user shader gets 2) (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader), hence the same key and correlated `random()`/noise streams; a pre-world `Displacement` already does this. With a `FrameBegin` the ordinals
continue. A fix would move the keys of existing scenes (FR-021), so 034 pins it with `Network_Keys_PreWorldSharesOrdinal` and drafts an issue (T113). The sweep entries (R18) run at the default configurations (`-t:1`, default, `-t:2`, `-t:4`, `-P:2`).

### R18. Test and scene inventory (counts are targets; tasks.md fixes them)

- `ctest -L networks` (new label): grammar and scope (`Pattern_*`), refusals (`Network_Refusal_*`, the US4 table, each asserting the diagnostic, the unchanged
  binding and the unchanged key sequence), probes with hand-computed pixels (`NetworkProbe_*`: chain of 2, chain of 3, one node into two parameters, one node into
  two objects, a two-output node, a uniform output into a varying parameter, `Du`/`Dv`/`Deriv` of a connected parameter, a node that reads `time`, a node that writes
  `Ci`/`Oi`/`N` and calls `illuminance`/`diffuse`), format mixes (`Network_Formats_*`: rslo, slo, mixed with distinct node names because of GitHub #167), lazy layers
  (`Network_Lazy_*`), the Bxdf path (`NetworkBxdf_*` with the test consumer: per-point closed-form trees, rslo/slo hash identity, the per-frame clamp warning,
  no-consumer IR-026 identity, the gate under `both`/`closures`), the hooks (`Network_UsedParameters_Union`, `Network_StaticForShading_Time`,
  `Network_PrimvarsBindTerminal`), messages (`Network_MessagesReadTerminal`), ribOut round trip, bindings (`Pattern_Bindings_python`, `_lua`), the preview ignore,
  the `-P:N` client, `Network_DocPaths`.
- `ctest -L bxdf`/`closures`: the 1.1.0 layout (`Bxdf_Layout_*` gains the trailing members' offsets), `Closure_DocPaths` reads 1.1.0.
- Parity (`Parity_network-*`, reyes/zbuffer/raytrace, existing thresholds, `ShadingRate` finer than the pattern: spec 054).
- Determinism sweep: 5 probe scenes x 3 camera hiders x 2 formats = 30 entries, plus 3 mixed-format entries (one per hider): 33, generated by
  `specs/034-pattern-bxdf-networks/tools/gen_scenes.py`.

### R19. No services, closure-ABI, `.rslo`/`.slo` format or compiler step

`kRendererServicesVersion` stays 2.8.0 (no member changes: the group is behind `shaderInstanceOf()` and the network run is inside Shading). The closure ABI stays
1.0.0 (trees unchanged, D17). No compiler change, no new builtin (FR-020 withdrawn), so `.rslo` 2.0 and `.slo` 2.1 and the 137 shaders' bytes are unchanged.
The only versioned interface that steps is the Bxdf table, 1.0.0 to 1.1.0 (R11). The public C API gains `RiPattern`/`RiPatternV` (an addition to `ri.h`, as spec 035
added `RiBxdf`).

### R20. Principle VIII

Domains touched: Scene Interface (`rib.l`, `rib.y`, `ri.cpp`, `ri.h`, `riInterface.*`, `ribOut.*`), Infra (`libRIBCommon`: `variable.l`, `variable.y`,
`variable.h`, `rendererc.h`), Graphics State (`patternTable.h`: comments only), Shading (`shaderGroup.*`, new
`shaderNetwork.*`, `shading.cpp`, `shading.h`, `shaderParameters.cpp`, `closures/*`), the renderer core (`rendererContext.cpp`), the bindings. Edges used:
Shading -> Graphics State (`CAttributes::patterns`, already included), core -> Shading and State (existing). No new include or link edge, no allowlist line added or
removed (DB-018 has none), no hider, geometry or texture file changes. DB-018 is narrowed in the registry with spec 034 and the date (the group part is done; the
cross-layer `getmessage`/`setmessage` part stays open).

### R21. Merge-order overlaps

- Spec 058 (camera ray type) and spec 060 (`shadow()`) touch `shading.cpp` near `shade()`; this spec adds `runShaderNetwork` and a branch in `runBxdfStep`. Whichever merges
  second rebases; no behaviour depends on the other.
- Spec 054's cells and strata call `shade()` through `shadeGridStratum`; a network runs inside it once per (cell, time stratum). No change there.
- The bug-fix session: an open JIT defect (GitHub #8, uniform dispatch under `if`) can surface as a format-mix failure in a probe; such a failure is reported as
  the existing issue, never absorbed or worked around by a threshold.
