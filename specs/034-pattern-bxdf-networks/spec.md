# Feature Specification: RIS-style Pattern and Bxdf shader networks for RSL

**Feature Branch**: `034-pattern-bxdf-networks`

**Created**: 2026-12-01

**Status**: Draft (plan approved 2026-12-03 with maintainer decisions O-1 to O-6; tasks.md written and committed; analyze done 2026-12-04 and its findings applied to the artifacts; implement done 2026-12-05; converge 2026-12-06 added Phase 8)

**Input**: GitHub issue #40, "Spec 034: RIS-style Pattern/Bxdf shader networks for RSL (both backends)" (layer L3, Principle VIII remediation; resolves DB-018's shader-group messages). Worktree `034-pattern-bxdf-networks`, created on master `80f69ded`; current base master `13f58c75` (merged into the branch), which includes #284, #288 (`Option "trace" "maxdepth"` limits the single-ray probes: `CHider::traceRay`'s depth gate) and #291 (`shade()`'s `N` fallback is the geometric normal, line-for-line edits in `shading.cpp`, `areaLights.cpp` and `algebra.h`, and ten `SmallScale_*` tests, label `smallscale`). The "Measured starting point" below was read on `80f69ded`.

## Sources and decision IDs

Decisions are those of `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` section 0. None is changed by this spec as written; the one choice that could touch D11/D12 (Q1 in Clarifications) was answered in the option that does not.

| ID | How it applies |
|---|---|
| D5 | Within a scope the last of `Surface`/`Bxdf` wins; ribOut keeps statement order. `Pattern` joins the same order rule. |
| D7, D8 | Patterns are a semver-versioned plug-in type, but built-in registries come first and run-time loading arrives with spec 051. This spec adds no C++ pattern plug-in; a pattern node is an RSL shader. |
| D9 | `Bxdf "name"` resolution is unchanged (plug-in registry, then `.slo`/`.rslo`, then `.oso`; `"sl:"`/`"osl:"` reserved and refused until specs 036 and 049). `Surface` stays RSL-only. |
| D11, D12 | RSL 2.0 (structs, class shaders, co-shaders as layer 3) is out of scope; RSL 1 shaders are not given a new language level or a new keyword by this spec. |
| D15 | A Bxdf is declarative; its parameters may come from patterns, but the Bxdf itself spawns no ray and calls no light. |
| D17 | Closure trees keep OSL's layout; this spec changes where a tree's parameters come from, not the tree. |
| D20 | Material (patterns) is evaluated per shading-rate cell on every hider (spec 054), so a network runs once per cell. |
| D28 | Every hider x integrator x {`Surface`, `Bxdf`} cell renders or reports; a network adds no silent cell. |
| D30 | Domain placement: no amendment; see Principle VIII below. |
| Reference doc 11.1, step 2 | The group and connect model is shaped so an OSL `ShadingSystem` group (spec 049) fits behind it. |

**Where each new statement and syntax comes from.** RISpec 3.2 defines none of `Pattern`, `reference` parameters, shader networks or cross-layer messages. The statements follow **Pixar's RenderMan RIS RIB documentation** (`Pattern "<name>" "<handle>" ...`, with a mandatory handle; `Bxdf` as in spec 035; a parameter declared `"reference <type> <name>"` whose value is the string `"<handle>:<output>"`). The spellings were confirmed at clarify (2026-12-02) against Pixar's RenderMan 24 and 25 "Writing Patterns" pages (URLs in Clarifications); the points those pages do not cover are listed there. The semantics of connecting layers follow the **OSL language specification** (shader groups and connections; message passing is split out, Clarifications Q3). Where this spec rules on something RISpec 3.2 does define, it obeys RISpec 3.2: section 5.10 (no shader or attribute assignment inside an object definition), section 4.1.3 (colour conversion by `ColorSamples`), section 15.8 (the existing message-passing builtins, unchanged).

## Measured starting point (2026-12-01, master `80f69ded`, by reading the source; nothing was built or rendered for this stage)

- **Pattern storage exists and nothing fills it.** Spec 025 gave each attribute block a scoped `CPatternTable` (`src/ri/state/patternTable.h`): define by handle (a same-scope redefinition replaces in place), lookup answering "not found" with no diagnostic, iteration in definition order, copy-on-write sharing on clone and restore, reference-counted nodes. No statement writes to it. Spec 025 FR-015 left the unresolved-handle diagnostic to this spec, and its clarification (2026-10-25) left the redefinition and shadowing rules open for this spec to revisit.
- **`Bxdf` exists.** Spec 035 added `Bxdf "<name>" ["<handle>"] [parameters]` (RIB grammar `RIB_BXDF`, `RiBxdfV` in `rendererContext.cpp`, `VALID_BXDF_BLOCKS` = attribute blocks without `ObjectBegin`), four built-in Bxdfs with uniform, range-checked parameters, the `CBxdfInstance` in the `bxdf` slot, and the interim rules IR-017, IR-018 and IR-026. Its contract names this spec as the one that extends the parameter grammar with `reference` parameters.
- **A Bxdf with no consumer renders the substitute surface (IR-026).** No closure consumer is installed in production until spec 042, so today a Bxdf's parameters change no image. A network feeding a Bxdf can be observed only through the trees handed to a consumer (the test consumer of spec 035) until 042.
- **A group of one layer is its layer's instance.** `ShaderGroupBuilder` (`shaderGroup.h`) has `begin`, `shader`, `connect`, `end`; `connect()` and a second layer are refused with `CODE_INCAPABLE` "not supported before spec 034". `groupPrepare`/`groupExecute` run a group for `shade()`, the volume step and the imager; light execution still calls the instance directly. Spec 033's contract names the seam: a group object of several layers behind these same entry points, with no caller changed.
- **The parameter hooks assume every slot target is one instance.** `usedShaderParameters` and `findShaderParameter` (spec 025, `shaderParameters.cpp`) take the union and the first match over the slots as single instances, with the stated precondition that spec 034 must revisit this when a multi-layer group reaches a slot. `usedParameters` also feeds the frame's "static for shading" decision (a shader reading `time`, spec 054) and which globals a batch computes.
- **There is no pattern shader type.** The shader types are surface, light, displacement, atmosphere and imager (`SL_*`). An RSL `output` parameter is already tracked by the compiler and both loaders as a writable parameter; no mechanism reads one layer's output into another's parameter.
- **There is no `getmessage` or `setmessage`.** The tree has only RISpec 3.2 section 15.8's `surface()`, `displacement()`, `atmosphere()`, `incident()`, `opposite()` and `lightsource()`, which ask the renderer services for the parameter of the shader bound to the same object. DB-018 records "group-layer messages and `setmessage` (spec 034)" as the part still open.
- **DB-018 has no allowlist line.** Its registry entry says "not a dependency edge" and `tests/architecture/allowlist.txt` holds no DB-018 key, so the issue's "allowlist lines deleted" acceptance is satisfied by review and a registry move, not by deletions.
- **Shipped shader parameters are mostly `uniform`.** A connected parameter takes a value per shading point, so a shader that wants one must declare it `varying`. No shipped shader is changed by this spec (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`).

## What the spec requires (the target)

A scene author writes pattern nodes (RSL shaders that compute named outputs), connects one node's output to another node's input and to the inputs of a `Surface`, `Displacement` or `Bxdf`, and the renderer runs the nodes in dependency order for every shading batch, on the interpreter and the JIT alike, handing each consumer the per-point values. The authoring model is RenderMan RIS's; the execution model is OSL's (a group of layers with connections).

## Clarifications

### Session 2026-12-02

- Q1: What is a pattern node? -> A: An ordinary RSL shader whose `output` parameters are its results. No compiler change, no new shader type, no new keyword; the 137 checked shaders' (59 shipped and 78 test shaders) `.rslo` and `.slo` stay byte-identical. A dedicated `pattern` shader type is RSL 2.0's work (specs 044 to 047).
- Q2: Which statements accept `reference` parameters? -> A: `Bxdf`, `Surface` and `Displacement`. `Surface` is included so that a network changes a visible image before spec 042 (with a governing Bxdf and no consumer, IR-026 renders the substitute surface, so a Bxdf-only network would show nothing testable). Lights, `Atmosphere`, `Interior`, `Exterior` and `Imager` take none.
- Q3: Do `getmessage` and `setmessage` across layers belong in this spec? -> A: No. They are out of scope and split to a later spec (the Out of scope list names them). This spec narrows DB-018 and keeps its remaining text. Per-lane lazy evaluation stays excluded (A8).
- Q4: Which implicit type conversions does a connection allow? -> A: One pair, in both directions: `color` and a point-like type (`point`, `vector`, `normal`). The three floats are copied as they are, and the statement gets one warning per connection ("implicit conversion between color and point-like type, may not give the desired result"), as PRMan's R10050 does. Every other pair of types must match exactly and is refused at its statement, as PRMan's R10041 (invalid or mismatched reference) does; so `float` into `color` or `point`, and `point` into `vector`, are refused. Later extensions, out of scope: any other conversion (`float` to `color`/`point`, `float` to `int` and the like), struct connections with member-subset matching, and `reference bxdf` (Bxdf composition).
- Q5: What happens when a connected `ior` is out of range at some points? -> A: Each such point is clamped and one warning is given per (Bxdf, parameter) per frame, as US3.3 says. The frame is never refused for it.
- Q6: Where may `Pattern` and `reference` parameters appear relative to `WorldBegin`? -> A: One rule for `Pattern`, `Bxdf`, `Surface` and `Displacement`. `Pattern` is valid wherever `Bxdf` is (the attribute blocks, before `WorldBegin` included; never inside `ObjectBegin`: `VALID_BXDF_BLOCKS`, RISpec 3.2 section 5.10, GitHub #207). A `reference` parameter is accepted wherever its own statement is accepted, with no special refusal before `WorldBegin`. Today a pre-world `Surface` is accepted and kept through `WorldBegin` (`RiWorldBegin` binds the default surface only when no `Surface` is bound, `rendererContext.cpp`), as a pre-world `Displacement` and `Bxdf` are; a pre-world `Surface` with references is therefore kept like any pre-world `Surface` (corrected 2026-12-05 at implement: measured, a pre-world Surface is kept). Modern PRMan allows shading statements inside `ObjectBegin`; openRender keeps RISpec 3.2's refusal.
- Q7: Is `string` an accepted `reference` type? -> A: No. `string` is dropped from the accepted types and a `reference string` is refused with a diagnostic (an RSL `string` cannot be `varying`, A4). Accepted: `float`, `color`, `point`, `vector`, `normal`, `matrix`. The plan checks that `varying matrix` is legal in RSL and drops `matrix` from the list if it is not.
- openRender's rule for the handle: the handle is a mandatory positional argument (`Pattern "<shader>" "<handle>" <parameterlist>`). An empty handle `""` is refused with a diagnostic, because a reference could never resolve to it; Pixar leaves whether `""` is accepted undocumented, so this is openRender's own rule.
- Maintainer's research on the points the two Writing Patterns pages did not settle: every Pixar example gives two strings after `Pattern`; Pixar's `RixPattern`/`RixShadingPlugin::CreateInstanceData` receives the Ri instance handle; PRMan's R10042 reports an upstream node not found "with handle". Documented `reference` spellings: `reference float` and `reference color` (RenderMan 20: `Bxdf "PxrDisney" "dis1" "reference color baseColor" ["mixer:result"] "reference float roughness" ["tex1:result"]`), `reference struct` (the PxrTee and PxrManifold examples, RenderMan 24 to 28) and `reference bxdf` (a community LamaSurface RIB). The RIS type system (`RixSCType`, RenderMan 26) also has integer, float2, float3, point, vector, normal, matrix, string, bxdf, lightFilter, struct, sampleFilter and displayFilter; not every one has a legal RIB `reference` spelling. PxrTee's colour input accepts a colour, vector, normal or point connection (the basis of Q4's pair). Struct connections in PRMan match the member subset and nested structs are unsupported (a later extension, out of scope). Sources: https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/risProcedures.html ; https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/patternRef.html ; https://renderman.pixar.com/resources/rman26/classRixPattern.html ; https://renderman.pixar.com/resources/rman26/RixShading_8h.html ; https://renderman.atlassian.net/wiki/spaces/REN28/pages/1390240426/XCPT+Messages (R10041, R10042, R10050) ; https://renderman.jp/objectInstancing.html ; https://paulbourke.net/dataformats/rib/RISpec3_2.pdf (section 5.10).
- RIS spellings, checked against Pixar's documentation on 2026-12-02. Confirmed, with the examples quoted by those pages: `Pattern "PxrFractal" "pattern"` (shader name, then the handle as the second string); `Pattern "PxrBakeTexture" "baked" "reference color inputRGB" ["pattern:resultRGB"]` (a parameter declared `"reference <type> <name>"` whose value is a string `"<handle>:<output>"`, written as a one-string array or as a bare string); `Bxdf "PxrDiffuse" "default" "reference color diffuseColor" ["baked:resultRGB"]` (a Bxdf takes a handle in the same position). Sources: https://rmanwiki-25.pixar.com/space/REN25/20415250.md (RenderMan 25, Writing Patterns) and https://renderman.atlassian.net/wiki/spaces/REN24/pages/21759862/Writing+Patterns (RenderMan 24, Writing Patterns). **Points these two pages do not settle, settled by Q4, Q6, Q7 and the research bullets above:** that the handle is mandatory, the accepted `reference` types, the conversions across a connection (the list of types and the conversion rule are this spec's decisions, informed by PRMan's messages, not claims about every RIS version) and `Pattern` inside an object block (RISpec 3.2 section 5.10). The Pixar wiki's RenderMan 27 pages (`rmanwiki-27.pixar.com`), the RenderMan 20 pages (`renderman.pixar.com/resources/RenderMan_20/*`, redirected to `rmanwiki-27`) and the RenderMan 26 Ri overview returned an empty body, HTTP 403 or no Pattern/Bxdf signature, so no page there could be used; Pixar's RIB statement reference itself (the `Pattern` and `Bxdf` entries with their formal grammar) was not reached, which is why the research bullets above carry the rest.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - `Pattern` defines a node in the current scope, and `reference` parameters name it (Priority: P1)

A scene author writes `Pattern "checker" "chk" "float frequency" [8]` inside an attribute block, then `Surface "plastic2" "reference color Kd" ["chk:Cout"]`. The renderer loads the node, stores it under the handle in the scope's table, and when the consumer statement is read resolves `"chk:Cout"` against the table as it stands at that statement. A node may itself take `reference` parameters naming earlier nodes. A statement that cannot be honoured is refused with a diagnostic and changes nothing.

**Why this priority**: every other story needs the statements, the scoping and the refusal rules; with this alone (no evaluation) the grammar, round trip and scoping are testable at the Scene Interface and Graphics State level, as spec 035's US1 was.

**Independent Test**: parse scenes; query the table and the bindings. No shading is needed for the grammar, scoping and diagnostics.

**Acceptance Scenarios**:

1. **Given** `Pattern` inside `AttributeBegin`, **When** `AttributeEnd` runs, **Then** the handle is no longer found, and a node of the same handle defined outside is again the one found.
2. **Given** a `Surface` bound to a node, **When** the node's defining scope ends, **Then** the surface keeps working, because the slot's group holds the node.
3. **Given** a handle redefined in the same scope after a consumer was bound, **When** the frame renders, **Then** the earlier consumer still uses the node it resolved, and a later consumer uses the new one.
4. **Given** a `reference` to a handle that was never defined, defined only in a closed scope, or defined **later** in the file, **When** the statement is read, **Then** it is refused with a diagnostic naming the statement, the parameter and the handle, the previous binding is unchanged, and no instance key is left pending.
5. **Given** `"chk:nosuchoutput"`, **When** the statement is read, **Then** it is refused naming the handle and the output, and the node's real output names.
6. **Given** a `Pattern` inside `ObjectBegin`, **When** read, **Then** it is refused as `Bxdf` is (RISpec 5.10).
7. **Given** a RIB with `Pattern`, `Bxdf` and `reference` parameters read and written back by ribOut, **When** the output is parsed again, **Then** the statements, handles, parameter declarations and their order are identical (D5).
8. **Given** the Python and Lua `prman` helpers and the preview, **When** a scene with `Pattern` is produced or read, **Then** the helpers carry the statement and the preview ignores it, as for `Bxdf`.
9. **Given** a `-P:N` client, **When** `Pattern` is read, **Then** the client returns without shading and the servers parse the RIB themselves, as `RiBxdfV` does.

---

### User Story 2 - A network of RSL shaders renders the same on both backends and every camera hider (Priority: P1)

A shader author writes small RSL shaders whose `output` parameters are patterns (a checker, a noise, a ramp, a colour mix), connects two or three of them in a chain into a `Surface`'s `varying` parameters, and renders. The picture is the one hand arithmetic predicts from the chain. The same scene with every shader as `.rslo` and with every shader as `.slo` (and with a mix of the two) renders identically, and the three camera hiders agree under the existing parity metric.

**Why this priority**: it is the issue's first acceptance line and the only story that makes an image change.

**Independent Test**: a probe scene whose chain has a closed-form result per pixel (for example node A writes `u`, node B writes `2 * A`, the surface's `Kd` takes B): compare the pixel values with the arithmetic, then compare formats and hiders.

**Acceptance Scenarios**:

1. **Given** a chain A to B to `Surface`, **When** rendered with `shaderformat` rslo, then slo, then each layer in a different format, **Then** all three images are identical, within no tolerance beyond the project's existing interpreter/JIT parity bound for shared builtins.
2. **Given** one node whose output feeds two parameters of one consumer and a second consumer in another object, **When** rendered, **Then** both read the same values and the node has one identity (one instance key, one random stream).
3. **Given** a node with two outputs, **When** two consumers each read a different one, **Then** each gets its own output and neither is disturbed by the other.
4. **Given** an `output` of a node that is `uniform` and a consumer parameter declared `varying`, **When** connected, **Then** the value is broadcast to every point.
5. **Given** a consumer that calls `Du()`, `Dv()` or `Deriv()` of a connected parameter, **When** the batch is a REYES grid, a z-buffer grid, a raytrace cell or the derivative vertices of a ray hit, **Then** the result is that of the same expression over a locally computed varying, because every node runs over every vertex of the batch.
6. **Given** the scene at 1, 2 and 4 render threads and under reyes, zbuffer and raytrace, **When** rendered, **Then** the images are byte-identical across thread counts for one hider and agree across hiders under the existing 8 x 8 block metric, with `ShadingRate` finer than the pattern's feature (spec 054).
7. **Given** a node that reads a global (`P`, `N`, `s`, `t`, `u`, `v`, `time`, `du`), **When** the consumer's own code never reads it, **Then** the global is still computed for the batch and a node reading `time` makes the frame non-static for shading.
8. **Given** a node of the surface type that contains `illuminance`, `ambient` or `diffuse`, **When** it runs as a node, **Then** the light loops behave as if no light were active, its `Ci` and `Oi` are discarded and only its `output` parameters are its result.

---

### User Story 3 - A Bxdf's parameters come from patterns (Priority: P1)

A scene author writes `Pattern` nodes and `Bxdf "plastic" "mat" "reference color specularcolor" ["tint:Cout"] "reference float roughness" ["rough:Fout"]`. For each shading point the Bxdf builds its closure tree from that point's parameter values. With a closure consumer installed (a test consumer today, the integrator of spec 042 later) the trees show the per-point values. With none installed, the object renders as IR-026 says, unchanged, and the nodes do no work.

**Why this priority**: it is the RIS use of the feature and the reason `Bxdf` has a handle and the `reference` grammar.

**Independent Test**: a test consumer reads the per-point trees of a probe object whose Bxdf parameters are known closed forms; the same scene under `.rslo` and `.slo` nodes gives identical trees (byte for byte, the trees are hashed).

**Acceptance Scenarios**:

1. **Given** a connected float or colour parameter of a built-in Bxdf, **When** a consumer receives a tree, **Then** the matching weight or parameter block holds the node's value at that point. Literal parameter values are converted as today (clamping, and `ColorSamples` for a colour); a connected value is clamped where the parameter requires it (for `ior`, maintainer decision O-2), and a connected colour is used exactly as the shader computed it, with no `ColorSamples` conversion (RISpec 3.2 section 4.1.3 governs RIB colour values; a shader colour is already three channels) (corrected at plan, 2026-12-03, maintainer decision O-3).
2. **Given** a Bxdf with no `reference` parameter, **When** rendered, **Then** its trees are those of the starting tree, byte for byte.
3. **Given** a connected value outside the parameter's legal range at some points, **When** the tree is built, **Then** each such point is clamped to the nearest legal value as a literal is, with one `CODE_RANGE` warning per (Bxdf, parameter) per frame; a parameter whose literal out-of-range rule is "refuse" (`ior`) clamps per point for a connected value, never refuses the frame. Where the legal range is open at its minimum (`dielectric`'s `ior`, which must be above 0), a value at or below the minimum is clamped to `nextafterf(0, 1)` (corrected at plan, 2026-12-03, maintainer decision O-2).
4. **Given** no consumer installed, **When** the scene renders, **Then** the image is the substitute surface's, identical to the same scene without the `reference` parameters, and the nodes are not run.
5. **Given** `closuremode` `both` or `closures` with a consumer, **When** a network feeds the Bxdf, **Then** the nodes run in the non-lighting part of the shading step and are not gated, while their own light loops, if any, see no light (US2.8).

---

### User Story 4 - Failures are clear, complete and leave nothing behind (Priority: P2)

A scene author makes the mistakes people make with networks. Each is refused at the statement that causes it, naming the statement, the node, the parameter and the reason, and a refused statement changes no binding, takes no instance key and leaves no pending state.

**Why this priority**: networks fail in more ways than single shaders, and the "no drop-offs" rule (D28) applies.

**Independent Test**: a table of bad scenes, each asserting the diagnostic, the unchanged binding and the unchanged key sequence.

**Acceptance Scenarios**:

1. **Given** a type mismatch other than `color` with a point-like type (a `float` output into a `color` or `point` parameter, a `point` into a `vector`, a `matrix` into a `color`), **When** read, **Then** it is refused with a diagnostic naming both types (A3).
1a. **Given** a `color` output into a `point`, `vector` or `normal` parameter, or a point-like output into a `color` parameter, **When** read, **Then** it is accepted, the three floats are copied as they are, and one warning per connection is given at the statement that the conversion is implicit and may not give the desired result.
2. **Given** a `varying` output connected to a parameter the consumer declares `uniform` (the default for RSL parameters), **When** read, **Then** it is refused, naming the parameter and saying it must be declared `varying`. A varying value is never silently reduced or promoted.
3. **Given** a `reference` parameter given to a light source, `Atmosphere`, `Interior`, `Exterior` or `Imager`, **When** read, **Then** it is refused with `CODE_INCAPABLE` naming the shader type (Clarifications, Q2).
4. **Given** a node whose shader is a light, displacement, atmosphere or imager type, **When** a `Pattern` names it, **Then** it is refused naming the type.
5. **Given** a `reference` in a parameter whose own value is not a string of the form `handle:output`, whose declared type is an array or `string`, or whose handle part is empty, or a parameter given twice in one statement (two references, or a reference and a literal), **When** read, **Then** it is refused (the second case corrected at plan, 2026-12-03, maintainer decision O-5).
6. **Given** a failed `Pattern` followed by a good `LightSource` with a handle, **When** the light is created, **Then** it takes its own key, not a stale one (the `LightKey_NoLeakAcrossFailedLight` rule extended).
7. **Given** a cycle, **When** attempted, **Then** it cannot be expressed: a reference resolves at its own statement to a node that already exists, so a node cannot reach itself; the case is documented and tested as "unresolved", not as a separate error.

---

### User Story 5 - A network does not change anything it was not asked to (Priority: P2)

A maintainer upgrading a scene library needs the guarantee that nothing changes for scenes without `Pattern` or `reference`, and that a scene with them is as deterministic as any other.

**Why this priority**: the project's standing byte-identity rule, and the determinism rule of specs 039 and 040.

**Independent Test**: the byte-identity oracle over the scene corpus and the 137 checked shaders (59 shipped and 78 test shaders, since GitHub #290); the determinism sweep entries added for network scenes.

**Acceptance Scenarios**:

1. **Given** any scene with no `Pattern` and no `reference` parameter, **When** rendered, **Then** every image, cache and photon file, instance key, sample stream and shader byte is identical to the starting tree.
2. **Given** a scene with a network, **When** rendered at any thread count, in any of the three formats mixes, under each camera hider, **Then** repeated runs are byte-identical per hider and format.
3. **Given** a node that calls `random()` or a noise function, **When** two objects share it, **Then** both see the same values, and a node's draws are keyed by its own identity (spec 039), unaffected by the draws of the other shaders in the scene. The identity is the node's statement ordinal (`takeInstanceKey()`): a shader added after the node (later in the statement order) leaves the node's values unchanged, a shader added before it moves the ordinal, and with it the node's stream, by design.
4. **Given** the existing message-passing builtins (`surface()`, `displacement()`, `incident()`, `opposite()`, `lightsource()`) and `shadername("surface")`, **When** a `Surface` has upstream nodes, **Then** they read the **terminal** layer (the statement's own shader), unchanged.

---

### User Story 6 - Layers run only when something reads them (Priority: P3)

A shader author builds a library of patterns and binds a node nobody connects. The unreferenced node costs nothing at render time.

**Why this priority**: the issue lists lazy layers as a scope item that "may trail"; the group-level form is cheap and the per-point form is not (A8).

**Independent Test**: instrument a node's execution count per batch.

**Acceptance Scenarios**:

1. **Given** a node that no consumer in the group reads, directly or through other nodes, **When** the batch runs, **Then** it is not executed.
2. **Given** a node read only by a layer that is itself unread, **When** the batch runs, **Then** neither runs.
3. **Given** a node read by any consumer, **When** the batch runs, **Then** it runs exactly once per batch per group, and its outputs are identical to those of an eager run.

---

> User Story 7 (cross-layer `setmessage`/`getmessage`) was split to a later spec by Clarifications Q3 and is not part of this spec; see Out of scope.

---

### Edge Cases

- **Redefinition and shadowing (spec 025 left these open).** Kept as 025 decided: a same-scope redefinition replaces the entry, a nested definition shadows the outer until its scope ends. New, because references resolve at the referencing statement: an already-bound consumer keeps the node it resolved (US1.3).
- **A reference resolves at the statement that carries it**, in the scope current at that statement. Forward references are unresolved. A `Surface` inside `ObjectBegin` is refused, like every attribute call there (`checkAttribute()`, RISpec 3.2 section 5.10, GitHub #207), and so is a `Pattern` inside it (corrected 2026-12-06 at converge: an earlier draft said such a `Surface` was still allowed by `VALID_ATTRIBUTE_BLOCKS` and resolved its references there; validation F8).
- **Sharing.** One node may be read by several consumers across attribute blocks and object instances; it is one shared, reference-counted node with one identity. Every group that contains it runs its own copy of the node's per-batch execution; nothing is cached across groups or batches.
- **`ObjectInstance`, archives and `ReadArchive`** carry statements and bindings as for any shader: a bound group keeps its nodes alive until the last holder lets go.
- **A pattern node that is also bound as a `Surface`** elsewhere is two separate bindings of the same shader name (two instances, two keys); a handle never aliases a surface.
- **Derivative-only vertices.** A raytrace hit shades three vertices where one is real; every node runs over all of them (US2.5).
- **`closuremode` and IR-017/018/026.** The interim rules stand unchanged. A `Surface` with `reference` parameters that cannot emit closures renders as colour under `both`/`closures`, running its nodes; a governing `Bxdf` with no consumer renders the substitute surface and runs no node.
- **Volume segments (spec 056).** `Interior`/`Exterior` shaders take no `reference` parameters (Clarifications, Q2); a node's `trace()` calls behave as in any surface shader.
- **Spec 054 cells and `camerahits "hits"`.** A network runs once per shaded grid, whether a REYES grid, a z-buffer grid, a raytrace cell or a per-hit fallback.
- **Spec 058 (camera-hit ray type) and spec 060 (`shadow()`), in parallel.** If 058 changes the ray type a camera hit carries, a node reads the same `ShaderGlobals` as its consumer; this spec adds no ray-type rule. If 060 changes `shadow()`, a node that calls it follows. Recorded, not resolved.
- **A pre-world `Pattern` and the instance ordinal (inherited behaviour, recorded at analyze, 2026-12-04; not a requirement and not changed here).** With no `FrameBegin`, `RiWorldBegin` resets `shaderOrdinal` to 0 (`rendererContext.cpp`), so a `Pattern` node defined before `WorldBegin` takes ordinal 0, and so does the world's default surface, which `RiWorldBegin` binds next (the default light takes 1 and the first user shader 2): the node and the default surface carry the same instance key, hence the same `random()` and noise streams. A pre-world `Displacement` and the default surface do the same today (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader). With a `FrameBegin` the ordinals continue and the keys differ. Changing the rule would move the keys, and so the images, of existing scenes (FR-021), so this spec pins it with a characterisation test (`Network_Keys_PreWorldSharesOrdinal`) and drafts an issue (T113) for the maintainer to file.
- **A primitive variable and a connection on one terminal parameter.** The connection wins: it is copied into the terminal's parameter after the primitive-variable dispatch has written it, and the primitive variable is not an error (FR-016).
- **`PARAMETER_*` flags.** The union over every layer decides which globals a batch computes and whether the frame is static for shading (FR-017); a Bxdf's nodes count only while a closure consumer is installed.

## Requirements *(mandatory)*

### Functional Requirements

**Statements and grammar (Scene Interface)**

- **FR-001**: The Scene Interface MUST carry `Pattern "<shader>" "<handle>" [parameters]` through `RiPattern`/`RiPatternV`, the RIB grammar, `ribOut`, the C, Python and Lua entry points and the preview's ignore path, exactly as `Bxdf` is carried. The handle is a mandatory positional string; a missing handle is a grammar error and an empty handle `""` is refused with a diagnostic (openRender's rule: a reference could never resolve to it).
- **FR-002**: A parameter list MUST accept `"reference <type> <name>" ["<handle>:<output>"]` on `Pattern`, `Bxdf`, `Surface` and `Displacement` (Clarifications, Q2). The value is one string naming a node and one of its outputs; it is a connection, not a value of `<type>`. The accepted types are `float`, `color`, `point`, `vector`, `normal` and `matrix` (the plan checks that `varying matrix` is legal in RSL and drops `matrix` if not); `string`, arrays and structs are refused. A `reference` is accepted wherever its own statement is accepted. The declaration and its handling live where the other inline-declaration classes are, and `libRIBCommon`'s vocabulary check, the RI token list and `riTokens.cpp` MUST agree (gotcha 22, `Common_VocabularyConsistency`).
- **FR-003**: `Pattern` MUST be valid wherever `Bxdf` is (`VALID_BXDF_BLOCKS`: the attribute blocks, before `WorldBegin` included) and MUST be refused inside `ObjectBegin` (RISpec 3.2 section 5.10, GitHub #207). `Surface` and `Displacement` keep their current block rule, and a `reference` parameter has no rule of its own: it is accepted wherever its statement is accepted. A pre-world `Surface`, with or without references, is kept through `WorldBegin` as today, as a pre-world `Displacement` and `Bxdf` are (corrected 2026-12-05 at implement: measured, a pre-world Surface is kept).
- **FR-004**: On a `-P:N` client `RiPatternV` MUST return without effect, as `RiBxdfV` and `RiSurfaceV` do; the servers parse the RIB.
- **FR-005**: ribOut MUST write `Pattern`, `Bxdf` and every `reference` declaration back in the order read and with the parameters as read, so that a written scene parsed again is the same scene (D5). The RIB guide MUST document the statements, the handle rule and the connection string.

**Nodes and scope (Graphics State and Shading)**

- **FR-006**: A `Pattern` statement MUST load its shader through the shading system by the ordinary format precedence, set its parameters, resolve its own `reference` parameters (FR-009) and, on success, define the node in the current scope's table under the handle. Graphics State MUST NOT interpret the node (spec 025 FR-015); the resolving domain turns the opaque handle back into its own type.
- **FR-007**: A node's shader MUST be an ordinary surface-type RSL shader whose `output` parameters are its results (Clarifications, Q1; no new shader type or keyword); any other type MUST be refused. A node's results are its `output` parameters; its `Ci`, `Oi` and every light, `illuminance` and GI call are not results. While a node runs, the lighting work behaves as if no light were active (the gate of spec 035, FR-019).
- **FR-008**: Each successful `Pattern` MUST take one instance key at its statement, as any bound shader does, and a refused statement MUST take none and leave no pending key. The checks that can refuse a `Pattern` (the node rules of FR-007 and the reference checks of FR-009) MUST all run before the shader is bound, so no key is taken for a refused statement. A scene with no `Pattern` MUST take exactly the keys it takes today (FR-021). The key is the statement's ordinal as for any shader: with no `FrameBegin` a pre-world node shares ordinal 0, and so its key, with the world's default surface (inherited, Edge Cases; not changed here) (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader).

**Connections and group assembly (Shading)**

- **FR-009**: A `reference` MUST resolve, at the statement that carries it, to a node found in the table at that moment and to an output that node declares. An unresolved handle, an unknown output, a type pair that is neither an exact match nor the `color`/point-like pair of A3, a `varying` output into a `uniform` parameter, a malformed value, a reference in a shader type that takes none (Clarifications, Q2) and a parameter given twice in one statement (two references, or a reference and a literal; corrected at plan, 2026-12-03, maintainer decision O-5) MUST each be refused with one diagnostic naming the statement, the parameter, the handle and the reason; the statement then changes no binding, takes no key and leaves nothing pending.
- **FR-010**: A binding whose parameters include resolved references MUST become a group: the terminal layer (the statement's own shader) and the nodes it reads, directly or through other nodes, each exactly once however many paths reach them. `ShaderGroupBuilder::connect()` and groups of several layers MUST be accepted; their `CODE_INCAPABLE` refusals and the "before spec 034" text are removed. A group's layers other than its terminal are pattern nodes named through `connect()`: a second `shader()` call in one builder group is a caller error (`CODE_BUG`), not a second layer (corrected at plan, 2026-12-03, maintainer decision O-6). A binding with no reference MUST remain a group of one layer that **is** its instance (no behaviour or allocation change).
- **FR-011**: Running a group MUST run its nodes in dependency order over every vertex of the batch before the terminal layer, and MUST make each connected parameter of a consumer hold its source output's per-point value for the whole batch. Both backends MUST do this through the same group entry points, with values handed layer to layer by value in backend-neutral storage, so any mix of `.rslo` and `.slo` layers is valid and gives the same result (US2.1).
- **FR-012**: A node's execution MUST be independent of its consumers and of how many there are: the same node and the same batch give the same outputs. A node used by two groups MUST be one node (one identity) in both.
- **FR-013**: The group entry points MUST serve `shade()`, displacement and the Bxdf path; the volume step, the imager and light execution MUST be unchanged and take no group of more than one layer.

**The Bxdf path**

- **FR-014**: A Bxdf with connected parameters MUST build each point's tree from that point's parameter values, converted, range-checked and clamped exactly as a literal is (US3.1, US3.3). The Bxdf interface MUST gain the ability to take a per-point value for a declared parameter as an additive, backward-compatible step of its MINOR version (the interface stays MAJOR 1); a table that does not declare it is refused a `reference`.
- **FR-015**: With no closure consumer installed, a governing Bxdf MUST render as IR-026 says and its nodes MUST NOT run. With one installed, the nodes run in the batch's non-lighting step, once per batch, before the trees are built.

**Parameter hooks, messages and identity**

- **FR-016**: `usedShaderParameters` MUST take the union of `usedParameters` over every layer of every slot's group (the precondition of spec 025's hook contract is replaced). `findShaderParameter` MUST find a parameter by name in the terminal layer only, so primitive variables bind to the terminal layer and never to a node: a node parameter's entry belongs to the node's own frame, and the primitive-variable dispatch writes into the terminal's (corrected at plan, 2026-12-03, maintainer decision O-1; RIS reaches primvars from patterns through a primvar node). A terminal parameter that is also fed by a connection takes the connection: the connection copy runs after the primitive-variable dispatch (analyze L6, 2026-12-04).
- **FR-017**: The frame's "static for shading" decision (spec 054) and the set of globals a batch computes MUST use the union of FR-016. A node that reads `time`, `dtime` or `dPdtime` MUST make the frame non-static and be shaded at the time strata like its consumer. The nodes of a `Bxdf` count in that union only while a closure consumer is installed: with none they never run (FR-015), and the union MUST equal that of the same `Bxdf` without references, so IR-026's substitute renders byte for byte as before and the frame's decision is unchanged (narrowed at plan, 2026-12-03).
- **FR-018**: The existing message-passing builtins and `shadername(type)` MUST read the terminal layer only and be unchanged for a group of one layer and for any group (US5.4). `kRendererServicesVersion` MUST NOT change unless the plan finds a services change, which would be a recorded MINOR step.

**Lazy layers (trailing, P3)**

- **FR-019**: A node that nothing reads MUST NOT run (US6). Evaluating a node on demand per lane inside a consumer's control flow is not required (A8).
- **FR-020**: (Withdrawn by Clarifications Q3: `setmessage` and `getmessage` are split to a later spec; the number is kept so that later references stay valid.) This spec adds no RSL builtin and no compiler change.

**Identity, determinism and tests**

- **FR-021**: With no `Pattern` statement and no `reference` parameter in a scene, every image, cache and photon file, instance key and sample stream, and the bytes of all 137 checked shaders (59 shipped and 78 test shaders, GitHub #290) in both formats, MUST equal the starting tree's. No threshold is widened and no test disabled.
- **FR-022**: A node's own random and noise draws MUST come from its own instance identity (spec 039), so a render is byte-identical at any thread count, under `-P:N`, and independent of the other shaders in the scene.
- **FR-023**: Network scenes MUST be added to the parity set (reyes, zbuffer, raytrace) and the determinism sweep, each under `.rslo` and `.slo`, with probe scenes whose result is hand-computed from the chain.
- **FR-024**: Test shaders (patterns with `output` parameters and consumers with `varying` parameters) MUST live in the suite-local directory `tests/networks/shaders/`, as the area-light and closure tests' do, and not in `tests/shaders/probes/`, which the 137-shader checks read (corrected at plan, 2026-12-03, maintainer decision O-4); no shipped shader is added or changed by this spec.

**Documentation and registry**

- **FR-025**: `CLAUDE.md` (gotchas 40 and 41 and the new gotcha for networks), `DEVNOTES.md`, `DEVNOTES_DETAILS/RIB_GUIDE.md` and `DEVNOTES_DETAILS/CLOSURES.md` MUST be updated; DB-018 MUST be narrowed with this spec's number and the date (the shader-group part is done; the cross-layer message part, `getmessage`/`setmessage`, stays open and keeps its remaining text for the later spec, Clarifications Q3). No allowlist line exists for DB-018, so no allowlist deletion is promised and `Architecture_DomainBoundaries` MUST pass unchanged. Gotcha 24's note on the pattern table, spec 025's `forEach`-based contract and the "Spec 034 must revisit" notes MUST be closed or updated.

### Key Entities

- **Pattern node**: a loaded RSL shader with parameters and named outputs, a handle in a scope, one instance identity and one key; held by reference counting by the table and by every group that reads it.
- **Connection**: a reference from a consumer's parameter to one output of one node, fixed at the referencing statement; typed, with a uniform/varying class.
- **Shader group**: a terminal layer plus its nodes in dependency order; with no reference, one layer that is its own instance.
- **Terminal layer**: the shader of the `Surface`, `Displacement` or `Bxdf` statement whose parameters hold the references.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With no `Pattern` or `reference` in a scene, the byte-identity oracle (every scene of the corpus, the cache and photon files, the instance keys and the 137 checked shaders in both formats) matches the starting tree on macOS and Linux with no reference re-captured and no threshold widened.
- **SC-002**: For each probe network (a chain of two, a chain of three, a node feeding two parameters, a node feeding two objects, a two-output node), the rendered pixel values equal the hand-computed values, and the `.rslo`, `.slo` and mixed-format images are identical to one another.
- **SC-003**: Every network probe is byte-identical at 1, 2 and 4 threads for each hider and agrees across reyes, zbuffer and raytrace under the existing 8 x 8 block metric at the parity set's thresholds, none of them widened for these scenes.
- **SC-004**: Every refusal in User Story 4 and in FR-009 is diagnosed with the statement, parameter, handle and reason, leaves the binding as it was and leaves the instance-key sequence of the rest of the scene unchanged, in 100 percent of the table of bad scenes.
- **SC-005**: A RIB with `Pattern`, `Bxdf` and `reference` parameters written by ribOut and read again yields the same statements and the same render; the Python and Lua helpers produce the same RIB text.
- **SC-006**: For the Bxdf probe objects, the trees a test consumer receives hold the closed-form parameter values at every sampled point on both formats, and the trees are hash-identical across formats and thread counts.
- **SC-007**: A group of one layer costs no more than today: the existing visual and determinism sets show no timing regression beyond their noise, and a node nothing reads executes zero times.
- **SC-008**: `ctest -L architecture` passes with no allowlist line added or removed, the Principle VIII dependency table is unchanged, and DB-018 is narrowed in the registry in the same spec.

## Assumptions

- **A1 (Q1, answered)**: A pattern node is an ordinary RSL surface-type shader whose `output` parameters are its results. No new shader type, keyword or compiler change is made for nodes; no `.rslo` or `.slo` byte changes. A dedicated `pattern` type would be a compiler change checked against D11 and D12 and is not taken here.
- **A2 (Q2, answered)**: The consumers that accept `reference` parameters are `Bxdf`, `Surface` and `Displacement`. `Surface` and `Displacement` are an extension beyond RIS (which uses patterns for Bxdfs, displacement and lights); they are what makes a network visible in an image before spec 042, because under IR-026 a Bxdf network changes no image until a consumer exists. Lights, `Atmosphere`, `Interior`, `Exterior` and `Imager` take none.
- **A3** (Q4, answered): Types must match exactly across a connection, with one exception: `color` and a point-like type (`point`, `vector`, `normal`), in either direction, convert implicitly (the three floats copied as they are) with one warning per connection at the statement (PRMan's R10050). Every other pair is refused at its statement (PRMan's R10041). `float` into `color` or `point`, and `point` into `vector`, are therefore refused.
- **A4**: A parameter that a connection feeds must be declared `varying` by its shader. A `uniform` output feeds a `varying` parameter by broadcast; a `varying` output into a `uniform` parameter is refused, never reduced.
- **A5**: A reference resolves where it is written; cycles and forward references are therefore impossible and appear as "unresolved handle".
- **A6**: Handles of `Pattern` nodes are their own namespace. They are not the handle of a `Bxdf` (spec 035), a `LightSource` or an `Attribute` name; a `Bxdf` or a `Surface` is not referenceable.
- **A7**: The Bxdf and closure ABIs stay MAJOR 1 (spec 035 A8); the per-point parameter step is a MINOR step. Renderer services stay 2.8.0 unless the plan proves otherwise.
- **A8** (Q3, answered: messages split out): "Lazy layers" means group-level: an unread node does not run, a read node runs once per batch. Per-lane deferred evaluation inside a consumer's `if` is not part of this spec (a batch runs masked; a node cannot be skipped for some lanes without changing the execution model).
- **A9**: C++ pattern plug-ins, run-time loadable patterns and `.oso` patterns are specs 051 and 049; closure-emitting RSL and `"sl:"` Bxdfs are spec 036; the integrator that consumes trees is spec 042. None is built here.
- **A10**: A node's `Ci` and `Oi` are discarded, so a pattern shader may share a `.sl` with a surface use; a node never lights.
- **A11**: No shipped shader and no existing test shader is edited; new test shaders live under `tests/`.
- **A12**: The Principle VIII placement needs no amendment: Scene Interface carries the statements and the grammar; Graphics State stores opaque node handles; Shading owns group assembly, connection checking, execution and the backends; the renderer core, the composition root, resolves a handle by asking Graphics State's table and gives the result to Shading. No new include or link edge between domains is needed, and none may be added.
- **A13**: Network rendering over `-P:N` is not extended: each server parses the RIB and renders as a local run does.

## Questions for clarify

None open. Q1 to Q7 are answered (see Clarifications). Not done in this spec and not asked: caching shared nodes across groups.

## Out of scope

- Any integrator, light sampling or light service; the closure consumer (specs 041, 042).
- Closure-emitting RSL, `"sl:"` and `"osl:"` Bxdfs, RSL 2.0 structs, class shaders and co-shaders (specs 036, 044 to 047, 049).
- C++ pattern plug-ins and run-time loading (spec 051); `.oso` patterns and the OSL group execution (spec 049).
- Networks for light, volume (`Atmosphere`, `Interior`, `Exterior`) and imager shaders; layer-wise `Imager` and light messages.
- A library of shipped pattern shaders and any change to a shipped shader.
- `getmessage` and `setmessage` across layers (OSL's message passing between the layers of a group) and any new RSL builtin or compiler change for them: split to a later spec by Clarifications Q3. The existing RISpec 3.2 message-passing builtins stay as they are and read the terminal layer.
- A dedicated `pattern` shader type or any other RSL language change (RSL 2.0, specs 044 to 047).
- Per-lane lazy evaluation and array-valued connections.
- Implicit conversions other than `color` with a point-like type (A3): `float` to `color`/`point`, `float` to `int` and the like; struct connections with member-subset matching (nested structs unsupported in PRMan too); `reference bxdf` (Bxdf composition); `reference string` and `reference` of any type not listed in FR-002.
- Sharing one tree per cell and corner interpolation (spec 042, spec 054).
- The renderer-services and the closure-ABI MAJOR versions.

## Overlaps and merge-order risks (checked 2026-12-01)

- **Spec 058 (camera ray type) and spec 060 (`shadow()`), specified in parallel.** Both touch `shading.cpp` and the `ShaderGlobals` path; this spec adds group entry points beside them. Whichever merges second rebases. Assumptions only; nothing is resolved here.
- **Spec 054 (merged).** Cells and strata run through `shadeGridStratum`; a network runs inside it, once per (cell, time stratum).
- **Spec 035 (merged).** The Bxdf statement grammar and interface are extended, not replaced; the interim rules stand.
- **Specs 036, 041, 042, 049, 051 (downstream).** 036 and 049 emit into the same group model; 042 makes Bxdf networks visible; 051 adds pattern plug-ins.
- **The bug-fix session.** Open JIT defects (for example GitHub #8, uniform dispatch under `if`) can show up as a parity failure in a network probe; they are baseline, not absorbed here.

## Discrepancies with the issue and the plan (found at the specify stage)

1. The issue lists "`Pattern` and `Bxdf` RIB statements"; `Bxdf` already merged in spec 035. This spec adds `Pattern` and extends `Bxdf`'s parameter grammar with `reference`.
2. The issue's acceptance says "the allowlist lines of every resolved entry are deleted". DB-018 has no allowlist line; the line is met by the registry move.
3. The issue says "multi-node pattern networks render identically on both backends". Under IR-026 a Bxdf network renders no differently until spec 042, so the acceptance can only be an image for `Surface`/`Displacement` networks (Q2) and a tree comparison for Bxdf networks.
4. Spec 025's hook contract and pattern-table contract left three items to this spec: the unresolved-handle diagnostic (FR-009), redefinition and shadowing (Edge Cases, kept) and a possible distinct node reference type (not needed: nodes stay `ShaderGroupRef`s), plus the hooks' single-instance precondition (FR-016).
5. `getmessage` and `setmessage` are OSL names; RISpec 3.2's message-passing builtins are unchanged and read the terminal layer.
