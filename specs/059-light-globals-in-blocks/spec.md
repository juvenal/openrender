# Feature Specification: L, Cl and Ol in Light Blocks

**Feature Branch**: `059-light-globals-in-blocks`

**Created**: 2026-11-26

**Status**: Draft

**Input**: GitHub issue #272, "Spec 059: L, Cl and Ol inside illuminance, illuminate and solar, consistent in .rslo and .slo"; the approved research and plan of 2026-11-26 (measured on master `36988670`; the branch has since merged master `1e4c5b47`, with spec 035 and the #234 fix in, as `eab9a00b`); the maintainer's five decisions of the same day, the five plan-stage rulings (Q1 to Q5) and the tasks-stage ruling (Q6), encoded under Clarifications. Base: the branch tip `eab9a00b`, master `1e4c5b47` merged in (the plan stage measured on `master` at `36988670`, the #236, #268 and #269 merges; spec 035 and the #234 fix came with the later master). Follows GitHub #236 (gotcha 48), which made `L`, `Cl` and `Ol` defined outside their blocks; this spec makes the compiler checks and the rest of the runtime agree with RISpec 3.2 in both shader formats.

## Clarifications

### Session 2026-11-26

The maintainer took these decisions before the specify stage. They are requirements, not open questions.

- Q: Is a use of `L`, `Cl` or `Ol` outside its block a compile error? -> A: No. It stays legal, as today. #236 makes such a read answer 0. The `loc_illum_*.slh` headers read `L` and `Cl` through `extern` from inside `illuminance` and must keep compiling. (A diagnostic is GitHub #271, out of scope.)
- Q: Where may each light construct appear? -> A: `illuminance` in surface and volume shaders (volume is an extension beyond RISpec 3.2, which places `illuminance` in surface shaders, and is documented as an extension); `illuminate` and `solar` in light shaders only. The construct check must stop being dead, and it applies at code generation, so an unused header function never trips it.
- Q: Which runtime behaviours change, in both backends? -> A: A light's `Ol` is opaque (1) before each light runs; `Ol` is kept per light and visible inside `illuminance`; the atmosphere shader starts with `L`, `Cl` and `Ol` at 0; the interpreter's `illuminance(category, P, axis, angle)` honours its category.
- Q: Which emitter and IR-pass defects are in scope? -> A: An `illuminance` the JIT emitter cannot resolve is a hard error; ConstFold respects light-loop boundaries; common-subexpression elimination and loop-invariant hoisting count the outputs an operand receives (the destination of `lightsource()`) inside light loops.
- Q: What is out of scope, to be filed separately? -> A: the light cache's `costheta` pointer comparison (filed as #273), `solar(axis, angle)` ignoring its angle (filed as #274) and the dead `rsl_illuminance_*` functions (filed as #275).

### Session 2026-11-26 (plan stage: rulings on the plan's questions Q1 to Q5)

The plan stage measured four things the spec had not covered (Q1 to Q4), and its Q5 settled the builtin masks; the maintainer ruled on each. They are requirements.

- Q1: ConstFold also ignores the value a builtin writes through an operand: on master `brushedmetal` and `cel` fold `nonspec < 1`, `nondiff < 1` and `1 - nonspec` to constants after `lightsource()`, so both ignore a light's `__nonspecular`/`__nondiffuse` in both formats. In scope? -> A: Yes. ConstFold applies the operand-output rule through the same single list (`irOperandOutputs()`) that LICM, CSE and uniform lifting use (FR-022). The bytes of `brushedmetal` and `cel` move, each justified, and their references are re-captured with that reason (SC-011). A contract check that then fails is a runtime finding to report, never a reason to re-capture.
- Q2: What does a cone form of `illuminance` select in a volume shader? -> A: The measured behaviour, documented as it is: in an Interior or Exterior step `N` is 0, so `illuminance(P, N, PI/4)` selects no light and `illuminance(P, N, PI/2)` selects every light (the single-precision `PI/2` is slightly above pi/2); an Atmosphere has the surface's `N` and the cone forms work as in the surface. `illuminance(P)` is the recommended form in Interior and Exterior shaders (FR-011).
- Q3: What do `L`, `Cl` and `Ol` read after a light loop? -> A: Documented as it is, no restore at the loop exit: they read 0 until the first light runs in the shading call, and afterwards hold the last light's values (`Ol` defaults to 1) (FR-017).
- Q4: Two further findings: the builtins' own shader-type masks are stored and never checked (a second dead check), and ConstFold does not treat `gather` as control flow. In scope? -> A: Both, not filed separately. The builtin masks become a real check at code generation, like the construct check, after an inventory and a review of each mask against RISpec 3.2 (FR-023); ConstFold treats `gather`, `gatherElse` and `gatherEnd` as boundaries in the same change as the light constructs (FR-024).
- Q5: Which shader-type masks does the builtin check use (research R13)? -> A: The proposed table, as written. `Du`, `Dv`, `Deriv`: surface, displacement, volume and light (imager, transformation and generic stay excluded unless the Phase 2 runtime check shows a derivative is defined there). `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`: surface and volume. `lightsource`: surface and volume, and a call outside an `illuminance` block stays legal and silent. `specularbrdf`: no restriction. A mask of 0 keeps meaning no restriction; every other builtin is unchanged.

### Session 2026-11-26 (tasks stage: ruling Q6)

- Q6: ConstFold's own `else` handling leaves its nesting depth one too high after every `if`/`else`/`endif` (`else` counts +1, `endif` -1; found at the tasks stage), which makes it more conservative than it must be: a variable assigned before the construct and written nowhere inside it is still treated as control-flow assigned after the `endif`. In scope? -> A: Yes, in this spec. `else` stops adding to the depth: it is a boundary inside the same nesting level, still flushing the variables assigned inside the construct. `gatherElse` and the light constructs follow the corrected rule (FR-025, SC-014). Shipped bytes may move further than research M5 bounded: every moved shader is justified one by one and its image stays byte-identical (it is only constant folding); the byte bound for this rule is measured at implement, from the inventory comparison and `Shaders_BytesUnchanged`, not assumed.
  *Measured at task revision (2026-11-26; the ruling is unchanged):* the symptom is narrower than the text above says. A variable assigned **before** the construct and written nowhere inside it is not flagged and already folds after the `endif` (the pre-scan flags only what is assigned at depth above 0). The unbalanced depth flags a variable assigned **after** an `if`/`else`/`endif`: it is flushed at every later boundary, so `if (c) {..} else {..}  x = 1;  if (d) {..}  w = x + 1` computes `w` at run time on the starting compiler (research R9).

### Session 2026-11-27 (implement stage: ruling Q7)

- Q7: Loop-invariant hoisting never hoists anything: `licmFn` (`passCSE.cpp`) builds `loopDefs` from the result of every instruction of the loop body, the candidate's own included, and then skips a candidate whose result is in `loopDefs`, so every candidate is skipped (found at the Phase 3 red run; the plan-stage scan of research M5 had read "no candidate" as "nothing to mis-hoist"). FR-016's hoisting half therefore has nothing to act on. In scope? -> A: Yes, in this spec: LICM is fixed to hoist a loop-invariant pure instruction, soundly (FR-026, SC-015, research R14). The soundness rules (what counts as defined in the loop, the candidate's result defined once, only pure opcodes, every loop kind, masks) are part of the ruling; the bytes that move are measured at implement and justified one by one like every other pass change. *Scope decision (2026-11-27, maintainer):* LICM hoists from the light constructs and from `for`/`while` (`forbegin` stays in `isLoopBegin`); the prototype measured 44 moved shaders, 24 of them shipped; `gather` is a loop for what it defines and nothing is hoisted out of it.

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-11-26, master `36988670`, from reading the source and from the research session's probes; nothing was built for this stage. Re-checked at the tasks revision on the merged tree `eab9a00b`: the compiler, the IR passes and `shaderOpcodes.h` are byte-identical, and spec 035 only adds its lighting gate around the light loops)

- **Construct check is dead.** The compiler seeds the set of shader types a shader may be (`requiredShaderContext`) with every type, and the grammar only adds to it, so the final comparison (`rslo.cpp:~1512`) never fails. Measured: a surface containing `illuminate`, a displacement containing `illuminance` and a light containing `illuminance` all compile in both formats.
- **Globals are scoped per shader type only**, and only while the shader body is being compiled: `L`, `Cl` and `Ol` are visible in surface and light shaders (`rslo.cpp:~1150-1159`), not in volume shaders, so `illuminance` in a volume shader is refused today only because its `Cl` is "not valid"; a function defined before the shader body is never checked (`shaderType == 0`).
- **`Ol` is not a per-light value.** Per light the runtime saves `L` and `Cl` and the light's parameters (`execute.cpp:58-115`, the illumination macros in `shaderOpcodes.h`, the JIT's `enterLight`, `jitIlluminateEnd` and `jitSolarEnd`); `Ol` is not saved. Inside `illuminance` a surface reads the `Ol` that `shade()` zeroed. `clearLightGlobals()` (#236) zeroes `L` and `Cl` before every light and leaves `Ol` alone, so a light that never sets `Ol` does not get RISpec's opaque default.
- **The atmosphere shader inherits the last light's state.** It runs in the surface's state after the surface, so it reads the last light's `L` and `Cl`, not gotcha 48's "zero outside the block".
- **Category is ignored by the interpreter in one form.** `illuminance(category, P, axis, angle)` in the interpreter runs every light (the run-all mode, `shaderOpcodes.h:~148`); the JIT honours the category since #200.
- **The JIT emitter silently skips an `illuminance` it cannot resolve** (`llvmEmitter.cpp:~1519-1522`) and runs the body once, unmasked; `illuminate` and `solar` in the same situation are hard errors. (Related and broader: GitHub #237, a builtin whose operand does not resolve is skipped without a diagnostic. This spec covers `illuminance` only.)
- **IR passes mishandle light loops.** ConstFold keeps its table of known values across `illuminance` (`passConstFold.cpp:~303-326`), so `x = 1; illuminance(P) { y = x * 2; x = 5; }` can fold `x` to 1 inside the second pass of the loop body. The loop-definition count of CSE and loop-invariant hoisting reads only an instruction's result (`passCSE.cpp:~289-295`), so a reader of the destination of a per-light `lightsource(name, dest)` can be hoisted out of the light loop.
- **ConstFold ignores values written through an operand** (plan stage, research M4): it erases only an instruction's result, so after `float nonspec = 0; lightsource("__nonspecular", nonspec);` it still knows `nonspec` as 0. In the compiled `brushedmetal` and `cel`, `nonspec < 1`, `nondiff < 1` and `1 - nonspec` are literal 1: both shaders ignore a light's `__nonspecular`/`__nondiffuse`, in both formats. ConstFold does not know the `gather` constructs either. **Its depth counter is unbalanced** (tasks stage, ruling Q6): `else` counts +1 and `endif` -1, so every `if`/`else`/`endif` leaves the depth one too high and everything assigned afterwards is treated as control-flow assigned (measured at task revision: such a variable is flushed at the next boundary and its later reads are not folded; a variable assigned before the construct is not affected).
- **The builtins' shader-type masks are dead** (plan stage, research R13): `addBuiltInFunction` stores a mask per builtin (`Du`/`Dv`/`Deriv` for surface, displacement and volume; `ambient`, `clearlighting`, `diffuse`, `specular`, `specularbrdf`, `phong` for surface), and nothing reads it.
- **What #236 already did** (gotcha 48, not repeated here): `shade()` zeroes `L`, `Cl` and `Ol` of the state before a surface runs; `L` and `Cl` are zeroed before each light in `iterateLights`, `iterateBoundAreaLight` and both ambient loops; a traced `shadow()` with no light answers 0.

### What RISpec 3.2 requires (the target)

- **§12.1, Table 12.1** (surface shader variables): `L`, `Cl` and `Ol` are the incoming light ray's direction, colour and opacity, "available only inside illuminance statements".
- **§12.2, Table 12.2** (light source shader variables): `L` is "available only inside solar or illuminate statements"; `Cl` and `Ol` are the outgoing light ray's colour and opacity; "If either Cl or Ol are not set, they default to black and opaque, respectively."
- **§12.3, Table 12.3** (volume shader variables): a volume shader has `P`, `I`, `E`, `Ci`, `Oi` and the time variables; `L`, `Cl` and `Ol` are not among them. A volume shader's `illuminance` is therefore an extension beyond the RISpec, to be marked as one in the documentation.
- **§13.3**: `illuminance` belongs to surface shaders, `illuminate` and `solar` to light shaders; none nests; inside `illuminance` the variables `Cl` and `L` are defined, inside `illuminate`/`solar` the variable `L` is defined and `Cl` "should be set"; the optional `category` string restricts the loop to the lights that list it (a leading `-` excludes), and the form with `axis` and `angle` integrates over a cone.

### User Story 1 - A surface sees each light's opacity, and a light that sets none is opaque (Priority: P1)

A shader author writes a light that sets `Ol` (a coloured, partly transparent source) and a surface that reads `Ol` inside `illuminance`. The surface sees that light's `Ol` for that light, not a stale or zero value, and two lights with different opacities show different values on successive passes of the loop. A light that never sets `Ol` shows 1 (opaque).

**Why this priority**: it is the one behaviour of the spec that a shader author can observe as a wrong number today, and the rest of the spec leaves renderer output unchanged without it. It is independently testable with one surface, two lights and one probe pixel.

**Independent Test**: a probe surface writes `Ol` inside `illuminance` into its colour; one light sets `Ol = (0.25, 0.5, 0.75)`, another sets nothing, a third sets a different value; read the pixel in both formats.

**Acceptance Scenarios**:

1. **Given** a light that sets `Ol` to a known colour inside `illuminate`, **When** a surface reads `Ol` inside `illuminance`, **Then** it reads exactly that colour on that light's pass of the loop (RISpec Table 12.1, §12.2).
2. **Given** a light that does not set `Ol`, **When** a surface reads `Ol` inside `illuminance`, **Then** it reads 1 in every component (RISpec §12.2).
3. **Given** two lights, the first setting `Ol` and the second not, **When** the surface loop runs, **Then** the second light's pass reads 1, not the first light's value.
4. **Given** the same scenes, **When** rendered from `.rslo` and from `.slo`, **Then** the probe pixels are identical.
5. **Given** an ambient light (no `illuminate` or `solar`) or an area-light-bound light, **When** it runs, **Then** its `Ol` starts at 1 as well.

---

### User Story 2 - A construct in the wrong kind of shader is refused, and a function never called is not (Priority: P1)

A shader author who writes `illuminate` in a surface shader, or `illuminance` in a displacement or light shader, gets a compile error naming the construct and the shader type instead of a shader that compiles and silently misbehaves. A header that defines a function using `illuminate` but is never called from a surface does not break that surface.

**Why this priority**: it turns today's silent acceptance into a diagnostic, which is the part of the issue visible at compile time, and it is independent of the runtime changes.

**Independent Test**: five small shaders (surface with `illuminate`, displacement with `illuminance`, light with `illuminance`, volume with `illuminate`, surface that includes a header with an unused function containing `illuminate`) through the compiler.

**Acceptance Scenarios**:

1. **Given** a surface shader containing `illuminate` or `solar`, **When** it is compiled, **Then** compilation fails with one error naming the construct and saying it is valid only in light shaders (RISpec §13.3).
2. **Given** a displacement, light, imager or other non-surface, non-volume shader containing `illuminance`, **When** it is compiled, **Then** compilation fails with one error saying `illuminance` is valid only in surface and volume shaders.
3. **Given** a volume shader containing `illuminate` or `solar`, **When** it is compiled, **Then** it is refused.
4. **Given** a surface that includes a header defining a function containing `illuminate` which the surface never calls, **When** it is compiled, **Then** it compiles, and the compiled bytes equal those of the surface without the header function.
5. **Given** a displacement that calls a header function reading `L`, **When** it is compiled, **Then** it is refused for reading a global that does not exist in that shader type; a surface that calls the same function compiles.
6. **Given** the shipped `loc_illum_*.slh` headers, **When** a surface that uses them is compiled, **Then** it still compiles.
7. **Given** a surface that reads `L`, `Cl` or `Ol` outside any block, **When** it is compiled, **Then** it compiles, as today, and the read yields 0 at run time (#236).
8. **Given** a displacement shader that calls `diffuse(N)` (a builtin whose mask excludes displacement shaders), **When** it is compiled, **Then** it is refused with one error per call site, at the call's file and line, naming the builtin and the shader type.
9. **Given** a header function that calls such a builtin and that the shader never calls, **When** the shader is compiled, **Then** it compiles and its bytes are unchanged.
10. **Given** a builtin registered with no restriction (mask 0: `bake3d`, `texture3d`, a DSO operand, the message-passing builtins), **When** it is called from any shader type, **Then** it compiles.

---

### User Story 3 - A volume shader can gather light with `illuminance` (Priority: P2)

A shader author writes an `Interior`, `Exterior` or `Atmosphere` shader that integrates the light reaching a point (single scattering) with `illuminance(P) { Ci += Cl * length(L); }`. It compiles in both formats and gives the same result from `.rslo` and `.slo`, at any thread count. The documentation states that this is an extension beyond RISpec 3.2, §12.3.

**Why this priority**: it is the maintainer's decision to allow volume `illuminance`; it builds on spec 056's volume segments. It is P2 because nothing ships that needs it yet.

**Independent Test**: a volume probe shader as Interior (reached by a traced ray) and as Atmosphere, one light, a hand-computed pixel.

**Acceptance Scenarios**:

1. **Given** a volume shader with `illuminance(P) { ... Cl ... L ... }`, **When** compiled, **Then** it compiles in both formats (the globals `L`, `Cl` and `Ol` are visible in volume shaders).
2. **Given** that shader as Interior reached by a traced ray, and as Atmosphere, **When** rendered, **Then** the one-argument form runs the lights in effect for the surface the volume belongs to, and the pixel equals the hand-computed value, identical from `.rslo` and `.slo` and at one and four threads.
3. **Given** a volume state, which has `N` equal to 0, **When** a cone form (`illuminance(P, N, angle)`) is used, **Then** the documentation states the measured behaviour (FR-011, research M3): `illuminance(P, N, PI/4)` selects no light, and `illuminance(P, N, PI/2)` selects every light (the single-precision `PI/2` is slightly above pi/2); the full-sphere forms are the useful ones.

---

### User Story 4 - The atmosphere starts clean (Priority: P2)

An author's atmosphere shader reads `L`, `Cl` or `Ol` outside any `illuminance` block, or starts its own `illuminance` loop. It sees 0 outside the block and nothing from the last light of the surface that ran before it.

**Why this priority**: it removes the one remaining place where gotcha 48's "defined as 0 outside the block" is untrue, and it makes volume `illuminance` (story 3) start from a known state.

**Independent Test**: a surface with one light, then an atmosphere shader that writes `L`, `Cl` and `Ol` read outside `illuminance` into its colour.

**Acceptance Scenarios**:

1. **Given** a lit surface and an atmosphere shader, **When** the atmosphere reads `L`, `Cl` and `Ol` outside `illuminance`, **Then** each reads 0, in both formats.
2. **Given** the same scene without the surface's lights, **When** rendered, **Then** the atmosphere result is identical.

---

### User Story 5 - The interpreter honours the category of `illuminance(category, P, axis, angle)` (Priority: P2)

A shader author selects lights by category with the cone form of `illuminance`. The `.rslo` render uses only the lights that belong to the category, as the `.slo` render already does since #200 (RISpec §13.3).

**Why this priority**: it is a visible wrong image in the interpreter (every light contributes), with a one-form scope.

**Independent Test**: two lights in different categories, a surface that loops over one category with the cone form; the pixel equals the one-light value in both formats.

**Acceptance Scenarios**:

1. **Given** lights in categories `a` and `b`, **When** a surface runs `illuminance("a", P, N, PI/2)`, **Then** only the `a` light contributes, in `.rslo` and `.slo` alike.
2. **Given** the category `-a`, **When** the surface loops, **Then** every light not in `a` contributes (RISpec §13.3).
3. **Given** the other category forms (`illuminance(category, P)` and the two forms without a category), **When** run, **Then** their results are unchanged.

---

### User Story 6 - The JIT and the optimizer do not change what a light loop computes (Priority: P3)

A shader author's `illuminance` loop gives the same answer under optimization as without it. An `illuminance` that the JIT emitter cannot compile stops the build of that shader with a diagnostic instead of producing a shader whose loop body runs once for no light.

**Why this priority**: these are latent correctness defects in the compile path of every shader; none shows in the shipped image set today (to be measured), so it is P3, but the plan needs them to keep story 1 and 3 results trustworthy: an optimizer that folds across the loop could corrupt the per-light values those stories read.

**Independent Test**: IR-level checks on emitted code for two small shaders, plus a compile of an unresolvable `illuminance` through the emitter.

**Acceptance Scenarios**:

1. **Given** `x = 1; illuminance(P) { y = x * 2; x = 5; }` followed by a use of `x` and `y`, **When** compiled with the constant-folding pass on, **Then** the folded value of `x` is not carried into the loop body, nor out of it, as a constant.
2. **Given** a loop that reads the destination of `lightsource(name, dest)`, **When** compiled with common-subexpression elimination and hoisting on, **Then** the read stays in the loop.
3. **Given** an `illuminance` whose operands the emitter cannot resolve, or one with more operands than the construct allows, **When** it is compiled to `.slo`, **Then** compilation fails with an error naming the construct, as it does for `illuminate` and `solar`.
4. **Given** the shipped shaders, **When** compiled, **Then** every compiled byte is unchanged, or each difference is explained as a pass that stopped mis-folding.
5. **Given** `float d = 0; lightsource("x", d); if (d < 1) ...`, **When** compiled with constant folding on, **Then** the comparison is computed at run time from the value `lightsource()` wrote (the shipped `brushedmetal` and `cel` honour a light's `__nonspecular` and `__nondiffuse`).
6. **Given** a value assigned inside a `gather` body (or its `else` part) and read after it, or known before it and reassigned inside, **When** compiled with constant folding on, **Then** it is not folded across `gather`, `gatherElse` or `gatherEnd`.
7. **Given** `if (c) { y = 2; } else { z = 3; } x = 1; if (d) { v = 4; } w = x + 1;` (`x` assigned after an `if`/`else`/`endif`, then a later boundary, then the read), **When** compiled with constant folding on, **Then** `w` is folded (nothing inside either construct writes `x`; on the starting compiler `w = x + 1` is computed at run time); the shapes that already fold (`x` assigned before the construct and read after it, or read with no later boundary) keep folding; **and given** a write of `x` in the `if` branch or in the `else` branch, **Then** `w = x + 1` is computed at run time, and a read of `x` in the `else` branch does not see the `if` branch's value.
8. **Given** a loop (an `illuminance`, `illuminate` or `solar` block, or a `for`/`while`) holding a pure instruction whose operands are not defined in the loop and whose result is used only in the loop, **When** compiled with loop-invariant hoisting on, **Then** the instruction is computed before the loop; **and given** an instruction that reads `Cl`, `L` or `Ol`, a value a builtin wrote through an operand or a `gather` wrote, a result the loop defines twice, reads before defining or that is used after the loop, a call such as `diffuse(N)`, or an instruction nested in an `if` of the body, **Then** it stays in the loop.

### Edge Cases

- A light sets `Ol` and `Cl` only inside `illuminate`, and a surface reads `Ol` at several places in the same loop pass: the value is the same all pass long.
- A light that never reaches its `illuminate` for a given point (the cone excludes it): the surface's loop body does not run for it, so there is no `Ol` to read.
- A bound area light (spec 057) runs the light shader once per sample and scales `Cl` by `V / (n p_A)`: `Ol` starts at 1 for each run and is not scaled (an opacity is not energy). See Assumptions.
- A light of `.slo` format and a surface of `.rslo` format in one scene (and the reverse): the per-light values pass across the format boundary correctly.
- Light parameters a shader writes (`__nondiffuse`, `__nonspecular`) and `lightsource()` read the light's saved parameters: keeping `Ol` per light must not move them.
- The photon hider runs lights outside `iterateLights`, and its runs are not cleared (gotcha 48, "Not done"): no photon path reads `Ol`, so this spec leaves it as is.
- A function defined before the shader body reads `L` and is called only from a displacement: refused; called from a surface: accepted. A function never called: never checked.
- A shader that nests `illuminance` inside `illuminance`: RISpec §13.3 forbids it; behaviour is unchanged by this spec (no new diagnostic).
- Constructs used in a header that a shader of the wrong type includes but never inlines: not an error.
- The photon pass and a volume `illuminance` with no lights bound to the spawning surface: the loop body does not run; the colour passes through.
- Spec 035's `closuremode` `closures` closes the lighting gate of the surface step. What a volume `illuminance` runs under that mode is not specified by this spec (the gate is per shading state, and a volume step and the atmosphere do not run inside the surface step's guard, so lights may run there); the implement stage measures it and reports it (task T076).

## Requirements *(mandatory)*

### Functional Requirements

**Compiler checks (RISpec §12.1–12.3, §13.3)**

- **FR-001**: `illuminance` MUST be accepted in surface and volume shaders and refused in every other shader type, with one error that names the construct and the shader type. Its use in a volume shader MUST be documented as an extension beyond RISpec 3.2 (§12.3, §13.3).
- **FR-002**: `illuminate` and `solar` MUST be accepted in light shaders only and refused in every other shader type, with one error naming the construct (RISpec §13.3).
- **FR-003**: These construct checks MUST run when the construct's code is generated into the shader, so a function that contains one but is never called from the shader does not trip the check, and the shader's compiled bytes are unchanged by such a function. The present check, which can never fail, MUST be replaced, not kept beside the new one.
- **FR-004**: `L`, `Cl` and `Ol` MUST be visible in surface, light and volume shaders (RISpec Tables 12.1 and 12.2; the volume extension of FR-001). The shader-type scope of every global read MUST apply to a read inside a function defined before the shader body, evaluated when the function is inlined into the shader, so a displacement calling a header function that reads `L` is refused.
- **FR-005**: A use of `L`, `Cl` or `Ol` outside an `illuminance`, `illuminate` or `solar` block MUST remain accepted by the compiler, with no new diagnostic. The `loc_illum_*.slh` headers MUST keep compiling (decision 1; GitHub #271 holds a future diagnostic).
- **FR-006**: Before the checks are made final, every shipped shader (137) and every test shader under `tests/` MUST be compiled with them, and any refusal MUST be reported to the maintainer and justified or fixed before the work continues (expected: none).

**Runtime, identical in `.rslo` and `.slo`**

- **FR-007**: Before each light runs, in every place a light runs for a shaded point (five sites: the surface light loop `iterateLights`, the area-light-bound loop `iterateBoundAreaLight`, and the three ambient runners, the interpreter's `runAmbientLights` and the JIT's `callAmbient` and `prepareAmbient`), the light's `Ol` MUST be 1 in every colour component, next to the zeroing of `L` and `Cl` that #236 added (RISpec §12.2: "default ... opaque").
- **FR-008**: A light's `Ol` at the end of its run MUST be kept with that light's other per-light values and MUST be the `Ol` an enclosing `illuminance` reads on that light's pass, so each light's value is visible and one light's `Ol` never leaks into the next light's pass (RISpec Table 12.1: `Ol` is available inside `illuminance`).
- **FR-009**: The per-light parameter layout that `lightsource()` and the `__nondiffuse` and `__nonspecular` readers use MUST NOT change: keeping `Ol` MUST NOT shift any light parameter, and existing `.slo` shaders MUST run without being recompiled.
- **FR-010**: Before an atmosphere shader runs, `L`, `Cl` and `Ol` of its state MUST be 0, as for a surface (gotcha 48), so a read outside a block gives 0 and an `illuminance` inside the atmosphere starts clean.
- **FR-011**: In a volume shader, the full-sphere forms of `illuminance` (with and without a category) MUST run the lights in effect for the surface the volume belongs to, from a traced Interior or Exterior step (spec 056) and from the Atmosphere (measured in the plan stage, research M2). The documentation MUST state the cone forms' behaviour as measured (research M3): in an Interior or Exterior step `N` is 0, so `illuminance(P, N, PI/4)` selects no light and `illuminance(P, N, PI/2)` selects every light (the single-precision `PI/2` is slightly above pi/2); in an Atmosphere `N` is the surface's and the cone forms work as in the surface; `illuminance(P)` is the recommended form in Interior and Exterior shaders. Probes pin both measured results in an Interior or Exterior step, `PI/4` (no light) and `PI/2` (every light), as the behaviour the documentation states (the `PI/2` one is a single-precision rounding artefact, pinned as measured).
- **FR-012**: The interpreter's `illuminance(category, P, axis, angle)` MUST run only the lights that match its category, with the same rule as the `.slo` form and as the interpreter's other category forms (RISpec §13.3: a category selects, a leading `-` excludes).
- **FR-013**: A bound area light's `Ol` MUST start at 1 for each of its runs and MUST NOT be scaled by the area-light weight (spec 057).

**Emitter and IR passes (they run before both backends)**

- **FR-014**: The JIT emitter MUST report a hard error, naming the construct, for an `illuminance` whose operands it cannot resolve, and for one with an operand count the construct does not allow, as it already does for `illuminate` and `solar`; it MUST NOT skip the instruction and run the body once, unmasked.
- **FR-015**: Constant folding MUST NOT carry a value known before a light loop into the loop body for a variable the body assigns, nor a value assigned inside the body out of the loop, as a constant (a variable the body does not assign keeps its known value inside it); `illuminance`, `illuminate` and `solar` and their latches and ends are control-flow boundaries.
- **FR-016**: Common-subexpression elimination and loop-invariant hoisting MUST treat a value written by a builtin into an operand (the destination of `lightsource()`, and the other operand-written outputs the uniform-lifting pass already lists) as defined inside the light loop, so a reader of it is never hoisted out or merged across passes.
- **FR-022**: Constant folding MUST treat a value written by a builtin into an operand as unknown from that instruction on (and as assigned inside a construct when the instruction is inside one), so a read of the destination of `lightsource()` or of any other operand-written output after the call is never replaced by the value the variable held before it. The operand-written outputs MUST come from one list shared by constant folding, common-subexpression elimination, loop-invariant hoisting and uniform lifting (clarification Q1).
- **FR-024**: Constant folding MUST treat `gather`, `gatherElse` and `gatherEnd` as control-flow boundaries, as it treats `if`, `else` and `endif` and (FR-015) the light constructs, in the same change (clarification Q4).
- **FR-025**: Constant folding's nesting depth MUST be balanced across `if`/`else`/`endif`: `else` is a boundary inside the same nesting level, it MUST NOT add to the depth, and it still flushes the variables assigned inside the construct. A variable known at a boundary (assigned before the construct, or after an earlier construct that ended) and written nowhere inside an `if`/`else`/`endif` (or `gather`/`gatherElse`/`gatherEnd`, or a light construct) MUST be foldable after its end and across the boundaries that follow it; a variable written in the `if` branch or in the `else` branch MUST NOT be folded after the `endif` nor read as a constant in the other branch. `gatherElse` and the light constructs follow the same rule (clarification Q6).
- **FR-026**: Loop-invariant hoisting MUST hoist a loop-invariant pure instruction out of a loop, and MUST NOT hoist anything else (clarification Q7). The loops are the light constructs (`illuminance`, `illuminate`, `solar`) and `for`/`while`; a `gather` is a loop for what it defines but nothing is hoisted out of it (research R14). An instruction is hoisted only if all of these hold: (1) its opcode is pure (no texture, trace, message-passing, random, stochastic call-site or read-modify-write instruction); (2) it is not nested inside an `if`/`else`, an inner loop or a `gather` within the loop body; (3) none of its operands is defined in the loop, where defined means the result of any instruction of the loop, a value written through an operand (FR-016, the one list of FR-022), the implicit per-iteration globals `L`, `Cl` and `Ol` of a light construct (a loop that contains one defines them too), and the outputs of a `gather` inside the loop; a call that reads the light globals implicitly (`diffuse()`, `specular()`, ...) is not pure and is never hoisted, and what it defines keeps its dependents in the loop; (4) its result is a local or temporary (not a global, parameter, output or array), is defined exactly once in the loop, is not read in the loop before that definition (nor by the instruction itself), and is not referenced anywhere outside the loop body. Hoisting evaluates the instruction under the mask of the loop's entry instead of the body's mask: every lane that reads the result in the loop computes the same value, and no other lane observes it (research R14, point v). The pass iterates, so an instruction invariant with respect to an inner and an outer loop leaves both, and one invariant only with respect to the inner loop leaves only that one.

**Builtin functions (RISpec §15)**

- **FR-023**: A call of a builtin function whose shader-type mask excludes the shader's type MUST be refused, at code generation (so a function that is never called from the shader does not trip it, as in FR-003), with one error per call site that names the builtin and the shader type, at the call's file and line. A mask of 0 MUST keep meaning "no restriction" (`bake3d`, `texture3d`, DSO operands, the message-passing builtins). The masks are those of clarification Q5: `Du`, `Dv`, `Deriv` in surface, displacement, volume and light shaders (imager, transformation and generic only if the Phase 2 runtime check shows a derivative is defined there); `ambient`, `diffuse`, `specular`, `phong`, `clearlighting` and `lightsource` in surface and volume shaders (`lightsource()` outside an `illuminance` block stays legal and silent); `specularbrdf` and every other builtin unrestricted. Two of these are extensions beyond RISpec 3.2 and are documented as such: the volume half of the lighting builtins' mask (§15.6 ties them to surface `illuminance`, like FR-001's volume `illuminance`), and `Du`, `Dv`, `Deriv` in light shaders (§15.1 states no restriction; it relaxes master's mask). Before it is made final, every shipped and test shader MUST be compiled with it and any refusal reported (as FR-006).

**Documentation**

- **FR-017**: Gotcha 48 MUST be extended (not a new gotcha added) to record: `Ol` = 1 before each light; `Ol` kept per light and seen inside `illuminance`; the atmosphere zeroing; volume `illuminance` as an extension beyond RISpec 3.2, with the cone-form behaviour of FR-011; the state after a light loop as it is (clarification Q3: `L`, `Cl` and `Ol` read 0 until the first light runs in the shading call, then hold the last light's values, `Ol` defaulting to 1; nothing restores them at the loop exit); the construct check and the builtin-mask check at code generation; and the operand-output and `gather` rules of constant folding. Gotcha 46 and DEVNOTES.md MUST stop describing GitHub #126 as open (it does not reproduce on master, research M1). `DEVNOTES.md`, `DEVNOTES_DETAILS/OSHADER_UPDATES.md` and the NEWS file MUST record the change, and `RISPEC_GAPS.md` any entry it affects. (Documentation is part of the plan stage's task list, not a spec-time edit.)

**Constraints**

- **FR-018**: With every existing scene and shader, renderer output MUST NOT change: every image and data file the everyday test run writes is byte-identical to the starting tree (the branch tip `eab9a00b`: master `1e4c5b47` merged, i.e. master plus the spec 059 artifacts), unless a difference is one the plan justifies one by one (an image that moves only because a previously mis-folded or mis-hoisted shader now computes what its source says). A shader that moves only because FR-025 lets constant folding fold more keeps every image byte-identical.
- **FR-019**: Results MUST be identical at any thread count, and `.rslo` and `.slo` MUST agree for each new behaviour (FR-007 to FR-013 and the story 3 to 5 probes).
- **FR-020**: No test threshold MAY be widened, no test disabled, and no reference re-captured to reach a green result; a compiled-shader reference (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`) that must move because a pass stopped mis-folding is re-captured only with that difference explained shader by shader.
- **FR-021**: The spec adds no plug-in, services or file-format interface. The expectation, to be verified in the plan, is: no step of the renderer-services version, no step of the `.rslo` or `.slo` format version, and no new `op_*` entry. If verification shows one is needed, that is a plan-stage finding for the maintainer, not a silent change.

### Key Entities

- **Light-block globals** (`L`, `Cl`, `Ol`): the per-point direction, colour and opacity of the light being processed. Defined inside `illuminance` (surface and, as an extension, volume shaders) and inside `illuminate`/`solar` (light shaders); 0 or, for a light's `Cl`/`Ol`, black and opaque as the RISpec defaults, elsewhere.
- **Per-light saved values**: what the runtime keeps for each active light after it ran: its `L` and `Cl`, its parameters, and (new) its `Ol`.
- **Construct and shader type**: the pair a code-generation check tests: `illuminance` with surface and volume; `illuminate` and `solar` with light.
- **Light loop**: the region an `illuminance`, `illuminate` or `solar` statement opens, with its latch and end, as a boundary for the IR passes (and, for constant folding, the `gather` construct likewise).
- **Builtin and its shader-type mask**: the set of shader types a builtin function may be called from (0: no restriction), tested at code generation per call site.
- **Operand-written output**: a variable a builtin writes as an argument rather than as its result (the destination of `lightsource()` and the other message builtins, the outputs of `gather`, `occlusion` and `indirectdiffuse`); one list, shared by every IR pass.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A surface reads the opacity each light sets, in both formats: the probe pixels of story 1 equal hand-computed values for lights that set `Ol`, for one that does not (1 in all components) and for a mixed pair, with no leak between lights.
- **SC-002**: Each of the five refusal fixtures of story 2 compiles to exactly one error naming the construct (and, for the construct checks, the shader type); the unused-header-function and the `loc_illum_*.slh` fixtures compile, and the former's bytes equal the control's.
- **SC-003**: For each new runtime behaviour (stories 1, 3, 4, 5), the `.rslo` and `.slo` renders agree: identical probe pixels, from one hand-computed expected value each.
- **SC-004**: Every new probe is identical at one thread and at four threads, and the new scenes that join the determinism sweep pass it.
- **SC-005**: Every image and data file the everyday run (`ctest -LE 'determinism-sweep|gi_determinism_long'`) writes is byte-identical to the starting tree (the branch tip `eab9a00b`); the opt-in determinism sweep matches the starting tree entry by entry. Any difference is listed with its cause; it is accepted only if FR-018 allows it (a difference the plan justifies one by one) and the maintainer approves the list.
- **SC-006**: All 137 shipped shaders and every shader under `tests/` compile with the new checks (or each refusal is reported before the checks are final), and `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` pass on both platforms, or each moved shader is justified individually.
- **SC-007**: The two IR cases of story 6 (the folded loop and the hoisted `lightsource` reader) are pinned by tests on the emitted code, and an unresolvable `illuminance` fails the JIT compile with a message.
- **SC-008**: No threshold widened, no test disabled, no reference re-captured without a stated reason; the architecture check (`-L architecture`) passes unchanged.
- **SC-009**: The expectation of FR-021 is verified and the result recorded: no services-version step, no shader-format step, no new `op_*` entry, and a `.slo` compiled before this spec runs correctly without recompiling.
- **SC-010**: The change builds and passes the same tests under GCC 13 with `-Werror` on Linux (Ubuntu 24.04), with the starting tree's failing set unchanged.
- **SC-011**: An IR test pins that a read of a `lightsource()` destination after the call is not folded (FR-022). The compiled bytes of `brushedmetal` and `cel` (`.rslo` and `.slo`) move, each justified in `validation.md` by the folds it no longer makes, and their `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` references are re-captured with that reason, on both platforms; no other compiled shader moves for this rule (measured bound, research M4), and no image of the everyday run changes. The contract checks that read a refused destination (`cm_mm_real_msg_*`, `cm_nullobject*`, `cv_incident_probe`) keep their compiled reads (measured: not folded today) and stay green; if one fails, that is a runtime finding reported to the maintainer, never a reason to re-capture.
- **SC-012**: The builtin-mask check (FR-023) refuses each fixture of story 2 scenarios 8 to 10 as specified (one error per call site, at its location) and refuses none of the shipped and test shaders (measured in the plan with the starting masks and with the masks of clarification Q5: none of 319 compiled shaders, and re-read at the tasks revision on the merged tree's 332: every use of a masked builtin is in a surface shader; re-run at implement before the check is final). It changes no compiled byte.
- **SC-013**: An IR test pins that constant folding does not cross `gather`, `gatherElse` or `gatherEnd` (FR-024). Any compiled shader that moves for it is among the ten that contain `gather` (five shipped, five test: research M5) and is justified one by one, as in SC-011.
- **SC-014**: IR tests pin both halves of FR-025: a variable assigned after an `if`/`else`/`endif` and read after a later boundary folds (red on the starting code), the shapes that already fold keep folding (green controls), and a variable written in either branch never folds (guarded by a mutation run, since the starting rule is strictly more conservative and the test cannot be red first). Every compiled shader that moves for it is measured at implement (the inventory comparison and `Shaders_BytesUnchanged`; no bound is assumed), justified one by one, and its images and data files are byte-identical to the starting tree's (only constant folding changed); its references are re-captured with that reason on both platforms. SC-014 closes when the implement stage has recorded the measured list and every shader's justification in `validation.md` (tasks T045 and T051).
- **SC-015**: IR tests pin the hoisting rule of FR-026: a loop-invariant pure instruction is hoisted out of each loop kind (red on the starting code, where LICM hoists nothing), and each soundness condition has a negative case that stays in the loop (guarded by the mutation runs of the fix, since the starting pass hoists nothing and the negatives cannot be red first). Every compiled shader that moves for it is measured at implement (the inventory comparison and `Shaders_BytesUnchanged`), justified one by one, and its images and data files are byte-identical to the starting tree's; its references are re-captured with that reason on both platforms (tasks T042a to T042d, T051).

## Assumptions

- The maintainer's five decisions, the five plan-stage rulings (Q1 to Q5), the tasks-stage ruling (Q6) and the implement-stage ruling (Q7) (Clarifications) are fixed; none is reopened here.
- **A volume `illuminance(P)` runs the lights bound to the surface the volume belongs to** (the spawning surface of spec 056's segment, or the surface the atmosphere follows). Measured in the plan stage on both hiders and both formats: it holds (research M2).
- **A bound area light's `Ol` is not weighted**: the renderer scales `Cl` by `V / (n p_A)` because `Cl` is radiance; `Ol` is an opacity. No camera-hider code reads a light's `Ol`, so this has no image effect today.
- **No renderer path other than a shader's own read consumes a light's `Ol`** (image impact: none). Measured in the plan stage: no shader names `Ol`, and no display channel or `gather` output in the repository names `Ol`, `Cl` or `L` (research M6).
- **The photon hider's own light runs** (not cleared today, gotcha 48) stay as they are: no photon path reads `Ol`.
- **The nesting rule** of §13.3 (no nested `illuminance`, `illuminate` or `solar`) is not enforced by this spec.
- **Diagnostics for a use outside a block** are GitHub #271, not this spec. The light cache's `costheta` comparison is GitHub #273, and `solar(axis, angle)` ignoring its angle is GitHub #274; neither is touched here. The dead `rsl_illuminance_*` functions in `rslBuiltins.cpp` are GitHub #275, also untouched.
- **Relationship to other work**: GitHub #237 (a builtin whose operand does not resolve is skipped silently, in general) overlaps FR-014 for `illuminance` only; the plan keeps FR-014 to `illuminance` and leaves #237 as it is. Specs 043 (compiler library rename) and 035, which are in flight in other worktrees, edit nearby compiler and shading files; the plan checks for textual overlap before it relies on a line number.
- GitHub #126 (a `.slo` surface whose only lighting call is `illuminance(P)` gathers no light) is closed on GitHub, and it does not reproduce on master (measured in the plan stage on `36988670`; spec 035 and the #234 fix came later and change no compiler or light-loop code it depends on: such a surface gathers every light under `.rslo` and `.slo`, research M1); gotcha 46 and DEVNOTES.md still describe it as open and are corrected (FR-017). The probes use the one-argument form in both formats.
- The determinism sweep count (785 entries), the number of shipped shaders (137) and of test shaders (200; 332 of the 337 `.sl` compile) are those of the merged tree `eab9a00b`, re-measured at the tasks revision.
