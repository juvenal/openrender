# Contract: parameter hooks, the frame's time decision and messages

Implements FR-016 to FR-018 and US5.4. Research R1, R6, R12. Replaces the precondition of spec 025's `contracts/shader-parameter-hooks.md`
("Spec 034 must revisit this when non-instance group targets reach the slots").

## `libshader::usedShaderParameters(const CAttributes &)`

Unchanged code for the shader slots: `shaderInstanceOf(slot)->requiredParameters()`, which a `CShaderGroup` answers as the union over its terminal and every node.
One addition for the Bxdf slot (contracts/bxdf-1.1.md "Hooks"): the Bxdf's network bits are added **only while a closure consumer is installed** (FR-017 as narrowed
at plan); with none the answer equals that of the same Bxdf without references. Consequences:

- the globals a batch computes include every global any layer reads (US2.7);
- `rendererFrame.cpp:48`'s "static for shading" test sees a node reading `time`, `dtime` or `dPdtime` (FR-017), so the frame is shaded at 17 strata (spec 054)
  and the node runs at each stratum like its consumer; a Bxdf's node does so only with a consumer installed;
- `displaceOnly` passes take `displacement->requiredParameters()`, the union, unchanged code.

## `libshader::findShaderParameter(const CAttributes &, const char *)`

**Unchanged**: the displacement, surface and atmosphere slots' parameter lists, which for a group are the terminal's (`CShaderGroup::parameters` aliases the
terminal's). Node parameters are not searched (R6). Primitive variables therefore bind to the terminal layer only; a primitive variable named like a node
parameter changes nothing in the node. **O-1, approved 2026-12-03; spec.md FR-016 was corrected to say so.** A terminal parameter that a primitive variable names and a connection feeds takes the
connection (the connection copy runs after the primitive-variable dispatch; no error; `Network_PrimvarsBindTerminal`).

## Messages and shader names (FR-018)

`selectMessageInstance()` (`rendererShadingServices.cpp`) gets the slot's group; `getParameter`/`getParameterShape` delegate to the terminal, and the value read
per point comes from `ss->locals[ACCESSOR_*]`, which is the terminal's locals (R1). `shadername("surface")` asks `getShaderName`, which reads `getName()`: the
terminal's name. Nothing in `CRendererServices` changes; `kRendererServicesVersion` stays 2.7.0.

## Tests

`Network_UsedParameters_Union`, `Network_StaticForShading_Time` (a node reading `time` makes the frame non-static; the same scene without it is static),
`Network_PrimvarsBindTerminal` (a primvar named like a node parameter and like a terminal parameter: the terminal's takes it, the node's keeps its value),
`Network_MessagesReadTerminal` (`surface()`, `displacement()`, `incident()`/`opposite()` and `shadername("surface")` from a displacement and an atmosphere
read the terminal, rslo and slo).
