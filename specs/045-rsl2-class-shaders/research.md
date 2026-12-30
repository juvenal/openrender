# Research: RSL 2.0 Layer 2, Class Shaders and the Shading Pipeline

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Date**: 2026-12-29

Static reading of master `8c0b9a0e` (the main checkout; the worktree's own base is `fb1dc405`, without #497, #495, #439 and the other merged fixes). Every `file:line` here is re-measured
in phase 1. No build, test or render was run for this stage. Where a decision needs the maintainer, it is a numbered question (Q17 to Q21, continuing the spec's list) with a recommendation;
none is settled by this plan.

## Where the source says something the spec does not

| # | Spec text | What the source says | Consequence |
|---|---|---|---|
| F1 | FR-011: `construct()` runs "when the statement that binds the shader runs" | `ShadingSystem::bind` runs the init at its step 7, **before** `ShaderGroupBuilder::bindLayer` calls `setParameters` with the statement's values (`shaderGroup.cpp:321`, `:356`). An init run at bind sees parameter **defaults** only | `construct()` must run after `setParameters`, as a new step (R8, Q19) |
| F2 | FR-011: `construct()` "exactly once" | The #285 refresh (`refreshMovingDefaults`, `initialiseAt`) runs the init again per shutter fraction for a shader whose defaults read a moving space | The refresh covers the parameter-default init only; a member that `construct()` computes from a moving-space default keeps its shutter-open value (R8, Q18) |
| F3 | FR-026: a test pins that the loaders as they stand refuse the class fixture, and "a grammar or lookup change that would accept the fixture must fail the test" | Phase 5 of this very spec adds the `#!class` token to those grammars, so the in-tree loaders accept the fixture from then on | The pin has two lives: evidence on the unchanged tree, then the general rule (R11, Q17) |
| F4 | FR-014: the value read is the member's value in the running call | Message passing asks `getMessage` with `wantVariable` true; the caller reads the value from the **call's locals** through the returned `CVariable` (`shading.cpp:2122`, the `jitParameterFinish` path at `:5269`). Only the no-variable path copies `defaultValue` | Holds as written, once a public member is a `CVariable` in the instance's list (R7) |
| F5 | The spec lists `capabilityReport.cpp` as a possible shared file | `orender --capabilities` prints the names of the shader formats only, no format or compiler-API version (`capabilityReport.cpp:277`) | FR-027's step shows nowhere in that report: nothing is shared with 073's `capabilities.schema.json` |
| F6 | The spec's "likely overlap" with 064 | 064's `tasks.md` states that no task edits `src/libshader/`, `shading.{h,cpp}`, `rendererServices.h`, any compiler file or `capabilities.cpp` | Confirmed from 064's plan, not only its spec |

## R1. The IR holds a list of entries

`IRModule` has two fixed functions, `initFn` and `codeFn` (`ir.h:130-147`), and every pass names them. A class needs one code function per method. Decision: `IRModule::entries`, a
`std::vector<IREntry>` where `IREntry` is `{name, IRFunction fn}`; `initFn` stays. The classic path builds one entry named `Code` and the emitters write it exactly as they write `codeFn`
today, so a classic object keeps its bytes (SC-001; `Compiler_Bytes137`). `codeFn` becomes an accessor of `entries.front()` during phase 3 so the six passes are edited in one place
and the diff of each is mechanical.

Alternatives: one fused code function with a dispatch word (rejected: R5); one `IRModule` per method (rejected: the variable table is shared, and a member would be duplicated).

## R2. A method is inlined into its entry as a synthetic call

The compiler already inlines every function at its call (`CFuncallExpression::getCode`, 044's binding of formals with copy-back for an `output`). Decision: for each pipeline method the
front end builds the entry's code by compiling the statement `method(<globals>);` in the class scope, where the actuals are the call's own globals (`Ci`, `Oi`, `P`, `N`, `L`, `Cl`,
`dPdtime`) named by the signature. The output formals therefore alias the call's buffers (FR-013: "the output parameters are the call's own buffers with the initial values a classic shader
has"). `this->m` and `this->f(...)` are the bare name (FR-007) and need no code. A user method or private function is an ordinary function of the class. Nothing is a runtime call: no
frame, no new opcode, no `.slo` call-through.

The class body is a new sibling of `rsloMain` in the grammar (`rsloMainOrFunction: rsloMain | rsloFunction | rsloStructDefinition | rsloClass`). `class` is a keyword at the RSL 2.0 level
only; at the RSL 1 level it stays an identifier, so an RSL 1 shader is unaffected (the 044 rule). A new file `classes.{h,cpp}` holds the class scope, the kind from the methods (FR-002),
the signature table (FR-003) and the entry synthesis, so `rslo.y` carries only the rules.

Hiding `Ci`, `Oi` (and `L`, `Cl` in a light) as globals inside a class (FR-005) is a scope rule: the class scope shadows them with an error entry, and the output formal of the method that
declares them shadows that again.

## R3. A member is a hidden parameter

The instance clones the shader's parameter list (`CProgrammableShaderInstance` constructor, `shader.cpp:244`) and `prepare()` copies each parameter's `defaultValue` into the call's locals
(`rsloBackend`/`sloBackend` `prepare`). That is exactly the rule FR-009 wants for a member: every call starts from the instance's state after `construct()`, and writes are private to the call.
Decision: a member is a `CVariable` of that list with `storage` `STORAGE_MEMBER` (a new value; `STORAGE_PARAMETER` is the existing one for a parameter), `public` kept in a flag. Consequences, each
a test:

- `setParameters` and the RIB reject a member name as an unknown parameter (FR-012); `usedParameters` and the `"parameters"` of `sloinfo` do not list members (they get their own list, FR-028).
- The instance owns its members' storage: unlike a parameter, whose `defaultValue` the instance replaces when a statement gives a value, a member's `defaultValue` is allocated per instance at
  instantiation (the parent's is a template). `construct()` writes into it. This is the snapshot: `initialiseRsloInstance` allocates every variable slot from `globalArena`
  and the bind runs inside `arenaBegin`/`arenaEnd`, so a value written by `construct()` must be copied into instance storage before the region ends (`persistString` for strings, as #192
  does for a string default). The `.slo` init function does the same through the same list.
- A `varying` member's slot is one lane in the snapshot and is broadcast to the lanes by `prepare()`, as a varying parameter's default is.
- A resizable member (spec 044's header, at most 32 bytes) cannot take its data from the execution arena, because a member now outlives one method: the header is in the locals, the data is
  from the call's `threadMemory` and released at the end of the call, not of the method; `construct()` may not leave data in a resizable member (the snapshot of one is the empty array),
  and the guide says so. 044's note that the array functions "take the arena from one place" is where this changes.

Alternatives: a separate member buffer and a copy step (rejected: a second path through `prepare()`, the JIT's slot table and `sloinfo`); making each call copy the whole instance state by
value (the same thing, with new code).

## R4. The passes and cross-entry facts

`CDCEPass::run` collects the live set from `initFn` and `codeFn` only and treats `isGlobal() || isOutput()` as live (`passDCE.cpp:129-139`). With several entries, a member written in
`begin` and read only in `surface` would be removed. Decision: every pass takes the list of entries; a variable is live when any entry reads it; a **member is live always** (its value is
also read by message passing and by the next call's snapshot). `CUniformLiftingPass` decides a variable's uniformity from all entries together: a member written as varying by any entry is
varying in every entry. ConstFold, CSE and LICM treat the boundary between entries as a call boundary: nothing is carried across it except the init's constants. `passCallSites` (spec 039)
numbers the stochastic calls across the object in this fixed order: the init (`construct`), `begin`, `displacement`, `opacity`, then `surface` or `prelighting`, `lighting`, `postlighting`,
then `light`, `volume`, `imager`, each in source order. The order is a rule of [contracts/runtime-pipeline.md](contracts/runtime-pipeline.md): a keyed draw is a function of the ordinal, so
FR-032 holds at any thread count.

White-box tests with a hand-built two-entry module are red without the change (DCE removes the member; UniformLifting makes it uniform in one entry and varying in the other).

## R5. The engine drives the stages; entries are per method

`shade()` prepares the locals of the surface, the displacement and the atmosphere before it runs anything (`shading.cpp:~1414-1422`), runs the bound displacement (`:~1695`), then the
surface through `runSurfaceStep` or `groupExecute` (`:~1713-1717`) and the atmosphere. A displacement-only pass runs the displacement alone; a shadow ray with `specularhitmode` primitive runs
neither (`:~1347`). Decision: `CShaderInstance` gets one virtual, `executeStage(context, stage, locals)`, whose default calls `execute` for stage 0 (a classic shader has one stage). A class
instance maps a stage to an entry (`Begin`, `Displacement`, `Opacity`, `Surface`, `Prelighting`, `Lighting`, `Postlighting`, `Light`, `Volume`, `Imager`). `shade()` runs, in one locals buffer:

1. the bound `Displacement`, if any (unchanged);
2. the class surface's `begin`, then its `displacement` entry (stage A), when it defines one;
3. `opacity`, then `surface` or `prelighting`, `lighting`, `postlighting` (stage B), each only when defined.

`begin` runs once per call before the first entry that runs for this instance, which is `displacement` normally and `opacity` or the surface when the displacement stage is not run (a shadow
ray, a call with no class displacement). A displacement-only pass runs `begin` and `displacement` only (FR-013). Between entries no conditional or tag state survives: an entry starts at the top
level with every point active, as a classic shader's `Code:` section does, so entries share only the locals.

Why per-method entries and not one fused section: the displacement stage has to be skippable (shadow rays, probes that do not displace) and runnable alone (the dicer's displacement-only
passes) without losing `begin`. A fused entry cannot.

The light kinds need no stage list: a class light's `light` entry holds `illuminate` or `solar` in its body and runs wherever a classic light runs (`CProgrammableShaderInstance::illuminate`
runs `begin`, then `light`). A volume or imager class runs `begin`, then its one entry.

## R6. A class surface with a `displacement` method needs a "has a displacement stage" answer

Geometry and `shade()` decide whether a surface displaces from `attributes->displacement()` (`shading.cpp:~1297-1302`, `:~1331-1335`; `ri/geometry/surface.cpp:549`, `:2448`;
`shaderParameters.cpp:46,82,105`), and Geometry cannot name a shader. A class `Surface` with a `displacement` method and no bound `Displacement` must displace (Q10). Decision, to confirm
(Q20): State computes one more derived field in `checkParameters()` through one new member of `SShaderParameterHooks` (the structure already carries `usedParameters`, `findParameter` and, since
spec 060, `timeGlobals`, so the call direction State to Shading exists). `CAttributes::hasDisplacementStage()` is `displacement() || surfaceDisplaces`. The five consumers read it: `shade()`'s two
decisions, `buildLayout` and the displacement estimate in `surface.cpp`, and the three reads of `shaderParameters.cpp` (which already see the instance). No allowlist line (State to Shading
through a hook table is the existing shape; Geometry to State is allowed) and no change of any classic scene, because `surfaceDisplaces` is false for every classic shader.

Rejected: binding the class instance in the displacement slot as well (a later `Displacement` statement replaces it and the "both run, the Displacement first" rule of Q10 is lost); a Geometry
query to the instance (Geometry may not know a shader).

## R7. Public members and message passing

`getParameter(name, dest, var, globalIndex)` searches the instance's parameter list; with `var` and `globalIndex` requested it returns the `CVariable` and the caller reads the value from
the call's locals (F4). A public member is found by the same search after the parameters (a private one is skipped), through the same function, so `surface()`, `displacement()`,
`atmosphere()` and `lightsource()` and `getMessage` need no change (`kRendererServicesVersion` stays 2.10.0). The type rules and refusals of `getMessage` (the size check, `copyIsUnsafe`)
read `getParameterShape`, which gets the same extension. Open issues #504 and #505 touch this function and its callers; the tests of this spec pin the member path, not the shared
behaviour those issues fix, and the tasks stage re-reads both issues before phase 5 starts (the plan does not wait for them). A `public` struct, resizable or array-of-struct member is a
compile error (FR-014), so the shape function never meets one.

For a class light, `lightsource()` reads the light's saved state (`savedState`, spec 059), which holds the mutable parameters and not members: a `public` member of a light is readable by
`lightsource()` only if the light saves it. Decision: `iterate` saves the public members of a class light with its mutable parameters (the same save site, `jitIlluminateEnd`/`jitSolarEnd` and
the interpreter's counterpart, writes them after the parameters), so `savedState[2 + i]` stays the layout of the parameters and members follow them. No existing reader changes.

## R8. `construct()` runs after `setParameters`, once

Two facts decide it (F1, F2). Decision: `construct()` is part of the init section of the object (the parameter defaults, the member initialisers in declaration order, then the body of
`construct()`), but it is **run** by a new step, `ShadingSystem::construct(instance)` (virtual `CShaderInstance::construct()`, a no-op for a classic shader), called by
`ShaderGroupBuilder::bindLayer` after `setParameters` (both paths, `shaderGroup.cpp:321` and `:356`) and before the light's `createCategories()`. The bind-time step 7 runs the
parameter-default init only, as today. `construct()` runs inside `arenaBegin`/`arenaEnd` under the arena lock (as step 7 does) and snapshots the members (R3). A refused statement runs
nothing (it binds nothing). FR-011's "when the statement that binds the shader runs" is kept; "when" now reads "after its parameter values are set".

The #285 refresh re-runs the parameter-default init for each shutter fraction when a default read a moving space. It does not re-run `construct()`. Consequence (Q18): a member that
`construct()` computes from such a default keeps its shutter-open value; a member that a method computes from the same default is correct, because the method reads the refreshed parameter.
`libRSLShade` (`shade/api/instance.cpp:108,112`) sets parameters one at a time after creating the instance, so it runs `construct()` lazily: at the first evaluation after the last
`setParameters`, under the instance's lock, once; a later `setParameters` marks it to run again. The library's lifetime and concurrency tests (`Shade_Sessions`, `Shade_Concurrency`) get one case
each.

`construct()` may not call `attribute()` (Q9): the compiler refuses it by name in the method, pointing to `begin()`, and the engine need not check at run time.

## R9. The formats: a minor step, and what a class object is

Option C (Q16). `src/common/rsloFormat.h` and `formatVersion.h` get one more minor each: `.rslo` 2.2.0 and `.slo` 2.4.0 (`openrender.slo.format` {2,4,0}, `openrender.shader.version` "2.4.0").
A **class object** is one with entry points (`construct`, `begin`, a pipeline method). It carries marker "2.0". Anything else the layer adds that is compile-time only (struct member
functions, `private`, inheritance, `::`, and a struct definition in a function) lowers to ordinary code and keeps 2.1.0 / 2.3.0 and the marker rule of #497 (a test asserts it, phase 9).

- `.rslo`: `#!version 2.2.0`, `#!format 2.0`, `#!name`, the shader type, then `#!class <kind>` followed by one `#!entry <name>` line per entry in pipeline order, then the usual `#!parameters:`, `#!variables:`, `#!Init:`
  sections, then one `#!Code <name>:` section per entry instead of the single `#!Code:` (exact text in the contract). The member variables are in `#!parameters:` with the storage word `member` or `public member`.
- `.slo`: the module has `<name>_init` (parameters, member initialisers, `construct()`), one function `<name>.<entry>` per entry, **no** plain `<name>`, and the node `openrender.shader.class`
  (kind, entry names in order, members with `public`). The marker node stays `openrender.shader.format`.

An object with no entry point is written as today. A new loader reads 2.1/2.3 and 2.2/2.4; a `#!class` or a class node in an object of a lower minor is refused with its own text, and a classic shader
with a class marker value is not a thing (the marker is only "1.0" or "2.0"). A class object at the minor step is never a classic shader to a new loader, which keys on the record and not on the minor.

## R10. The compile-time features stay at 2.1.0 / 2.3.0

A struct member function, `private`, inheritance and `::` compile to the same IR a free function would. They add no record and no node, so they take no format step; their only marker effect is
that they make the object "2.0" (RSL 2 extension), as layer 1's constructs do. Rationale: the maintainer's rule that the marker says whether an object stays within RISpec 3.2, and that a
renderer which runs an RSL 2.0 layer-1 object runs these too. A test compiles one object of each and reads its record (phase 9, 10).

## R11. Pinning the two side effects (Q16 consequence, and Q17)

Option C rests on two behaviours of today's loaders, neither written as a rule: the `.rslo` grammar rejects an unknown `#!word` (`start: rsloType rsloParameterDefinitions rsloVariableDefinitions
rsloInit rsloCode rsloEmptySpace`, with a generic `#!word` rule that yields `SCRL_LABEL_VALUE` in the wrong place), and `.slo` bind looks up only `<name>`, `<name>_init` and `<name>.shadeops`, failing
when `<name>` is missing. Measured 2026-12-29 (spec's "Measured loader behaviour"): a `.rslo` 2.2.0 with an unknown `#!class` line gives one newer-minor warning, then `syntax error`, in the engine
loader and in `sloinfo`; the `.slo` JIT-bind half was read from the code.

The test that pins this cannot stay a test of "the loaders as they stand" once this spec changes them. Decision (to confirm, Q17), two lives:

- **Part a, phase 1, before any loader change.** Fixture objects (a hand-written `.rslo` with `#!version 2.2.0`, `#!format 2.0` and a `#!class surface` line; a `.slo` built from a classic module
  with its `<name>` function renamed and a class node added) are fed to the engine loader, the inspection parser and, with the JIT, the `.slo` loader. Their output is recorded in `validation.md`
  as the evidence for option C. The tests exist and are green on the unchanged tree.
- **Part b, phase 5, after the loaders learn `#!class`.** The same fixtures become the rule that protects the next minor step (spec 046): an unknown `#!<word>` record is still a syntax error; a
  `#!class` record in an object below 2.2 / 2.4 is refused with the class text; a non-class `.slo` module with no `<name>` function still fails to bind; a render with a classic shader of the same name
  in the other format never runs the class object. The mutation run adds a plain `<name>` to the class `.slo`, and the part-a fixture of that case must then fail.

If the maintainer prefers one life only, part a alone is the evidence the answer rested on and part b is dropped; the plan then states that nothing but the new minor guards the next step.

## R12. User Story 9 first, as an RSL 1 fix

FR-036 to FR-040 change `break` and `continue` for RSL 1 and RSL 2 alike, with no marker. The pieces: the compiler's loop frame for `illuminance` and `leavesLoopUnderVarying`'s count of it
(`rslo.y` 1685, 2089, 2326; `expression.cpp`) become a "light construct" frame that counts as no level; a plain statement in `illuminance` acts on the light loop; in `illuminate` and `solar`
it ends the block and keeps the sample; `break N` and `continue N` that would leave a light construct is one compile error per statement (FR-039); `gather` stays a non-loop (FR-040). The emitter
and runtime need work only where the two formats differ today (the `.rslo` nullification and the `.slo` emitter refusal #444 reported). A shader with no `break` or `continue` inside a light
construct is unchanged byte for byte. No shipped or probe shader has one (the grep in the plan), so no reference moves. It is placed in phase 2, before any phase that adds a lighting method,
so that the lighting methods of phase 6 inherit one meaning of the statements. The #444 case list the bug-fix session sends is one probe per case; the plan does not wait for it (the
phase's first task takes it when it arrives and adds the rows).

## R13. Struct member functions, `private`, inheritance and `::` (P2, P3)

All four are front-end work in `structs.{h,cpp}` and `rslo.y`, on 044's leaf lowering (a struct value is one variable per leaf member).

- **Member functions**: `v->f(args)` resolves at compile time to a function whose first formal is `this`, an `output` struct formal bound leaf by leaf with the copy-back 044 already has, so a
  member function can change the struct it is called on (FR-018). The call target must be an lvalue-like path (a variable, a member or an element); a function result or constructor value is an
  error. Recursion is an error naming the cycle (the compiler inlines, so a cycle cannot terminate).
- **`private`**: a flag on a member and a function of the struct type, checked at name resolution against the "current struct" of the function being compiled (FR-020).
- **Inheritance**: `struct D : B1, B2` flattens the bases' leaves first, in order, then D's own; a derived member hides a base member; an ambiguous bare name is an error naming both; a base
  appearing twice in the ancestry is an error (no diamonds). A derived value is not converted to a base implicitly; `v->B` is the base part as a value.
- **`::`**: `B::m`, `v->B::m`, `v->B::f(...)`, `::f(...)`. A qualified name is a lookup in the named struct's member table or the global function table, never a dynamic dispatch.
- **A struct definition inside a class** (FR-021) is scoping only and is done with the class front end in phase 4.

The tier boundary is the front end's: P1 stands alone with bare-name member access, `this->m`, `this->f()` and calls to private class functions, none of which needs a struct member function.

## R14. Closures, lights and volumes: no interface step

A class surface is closure-incapable (FR-017): `planSurfaceStep`'s rows read the shader's capability flag, which a class object never sets. A class light runs through
`CProgrammableShaderInstance::illuminate` (the interpreter's `illuminate` macros and the JIT's `jitIlluminateBegin/End`) with its `light` entry; the light service's classic adapter (spec 041)
and `iterateBoundAreaLight` (spec 057) call the instance, so they reach the entry with no change. A class volume shader runs at `shadeVolumeSegments()` and `runAtmosphereShader` through
`executeStage`. `Pattern` and `reference` refusals (FR-017a) are in `ShaderGroupBuilder::checkNodeRules` and the reference check, by the description's class flag.

## R15. The compile lock and process-wide parser state stay

044 and 043 keep one lock over preprocessing through emission. A class adds compile-time scope tables to the per-compile context (`CScriptContext`), not statics. No new process-wide parser
state (FR-033's neighbour in spec 044, FR-027). The grammar change adds no conflict beyond the existing one; `bison -Wcounterexamples` is checked in phase 4.

## R16. Metadata, tools, compiler API and schema

- `ShaderMetadata` gets `shaderClass` (kind, entry names, members with type, storage and `public`), empty for a classic shader. The three readers fill it; `Compiler_MetadataEqualsReader` compares
  the compile-time copy with the reader's, bit for bit, for the class twins as it does for the 138 shaders.
- Compiler API **1.3.0** (history row): `rsl2Layers` bit 1 (layer 2) set beside bit 0, the capabilities row names formats 2.2 / 2.4 for class objects, the seven refusals that name spec 045 removed.
  Compiler API 1.2.0 stays what #497 made it for everything else.
- `sloinfo --json` schema **1.2.0** (additive: `class` object with `kind`, `entries`, `members`; absent for a classic shader), so the 138 shaders' JSON is unchanged except the schema string; the
  title of `sloinfo.schema.json` and `schema` in every object move together (spec 067's rule, one number per tool). `orender`'s `--events` and `--capabilities` stay 1.0.0.
- `oshader` help text gains the class records' lines only if an option changes; none is planned (`-std=auto` already detects a class, `-std=rsl1` leaves `class` an identifier).

## R17. Detection and the interim refusals

The seven refusals that name spec 045 (class shader, method, struct member function, inheritance, `this`, `::`, `private`) are rows of `api/detect.cpp`. Phase 4 removes each as the construct
compiles; a phase that has only part of a construct keeps its row. `Rsl2_NoInterimRefusals` scans `src/libshader` for `planned for spec 045` and must find none at the end; the 046 and 047 rows
(a class with only user methods, optional method parameters, `this` as a value, `caller`, shader values, `diffuselighting`, `specularlighting`) are permanent kinds and stay, with their text.
`this` is accepted only as `this->name` inside a class (FR-007) and as a value inside a struct member function (FR-019); elsewhere it is refused by name with 046.

## R18. Architecture, `libRSLShade` and the engine changes

No `libshader` file gains a `CRenderer::` reference (FR-033); the State hook is the only edge change and it is the existing one. `libRSLShade` loads buffers through `parseShaderBuffer` and
`parseSloShaderBuffer`, which are the grammars that learn `#!class` (a class buffer is read by the library with no further change) and evaluates through `shade()`. It needs the construct step
(R8) and a case in its metadata report; it offers no co-shader, no area light and no ray, so a class that uses them is refused by the compiler's detection for 046 before it reaches the library.
The engine changes the library needs are listed in [contracts/tools.md](contracts/tools.md); each is unreachable from the renderer's classic path or only adds a lock (spec 052's rule).

## R19. Tests

- Suite `tests/rsl2class/`, label `rsl2_layer2`. Probes are `*.sl2`. One probe per pipeline method, per member storage, per kind, per layer-1 type as a member; the malformed corpus has one file
  per diagnostics row; the class twins are written from shipped shaders (a matte, a plastic, a bumpy displacement, a spotlight, a fog volume, an imager and more) and compared with the classic
  image at the 8x8 block metric with the classic's own threshold, never wider.
- Parity: interpreter against JIT, three camera hiders, `-t:1`, `-t:4`, `-P:2`. Sweep entries `DeterminismSweep_rsl2class-*` (at least 24).
- Mutation evidence per phase: the one that makes the phase's key test fail is named in tasks.md.
- Byte tests: `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `Sloinfo_Output137`, `ShaderMetadata_Shipped` unchanged; the oracle baseline of phase 1 against the final tree.

## R20. What stays out

Co-shaders, `this` as a value in a class, `caller`, shader values, optional method parameters (046); `diffuselighting` and `specularlighting` (047); references and `Pattern` for classes (046 or
later); a struct as a shader parameter (#415). A resizable member in a snapshot is empty.

## New questions for the maintainer (each with a recommendation)

- **Q17. The lifetime of FR-026's loader pin.** Part a (phase 1) on the unchanged loaders, then part b (phase 5) as the general rule that protects the next minor step. Recommended: both parts (R11).
- **Q18. `construct()` and the #285 refresh.** The refresh runs the parameter-default init only; a member computed in `construct()` from a moving-space default keeps its shutter-open value.
  Recommended: accept, state it in the guide (R8).
- **Q19. When `construct()` runs.** After the statement's parameters are set, as a new step of `ShaderGroupBuilder`, not inside bind step 7; in `libRSLShade` at the first evaluation after the last
  `setParameters`. Recommended: accept (R8, F1).
- **Q20. The "has a displacement stage" answer.** One new member of `SShaderParameterHooks` and a derived `CAttributes` flag read by `shade()`, the dicer and the displacement estimate, not a
  rebinding of the instance. A Graphics State interface addition, no allowlist line. Recommended: accept (R6).
- **Q21. Where `begin()` runs relative to a bound `Displacement`.** Immediately before the class's own first stage, so after the bound `Displacement` and seeing its displaced `P`. Recommended: accept (R5).
