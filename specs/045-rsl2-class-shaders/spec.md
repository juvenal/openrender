# Feature Specification: RSL 2.0 Layer 2: Class Shaders and the Shading Pipeline

**Feature Branch**: `045-rsl2-class-shaders`
**Created**: 2026-12-28
**Status**: Draft (specify stage; all of Q1 to Q16 answered by the maintainer, Q16 on 2026-12-29 after the loader measurements; no open question remains)
**Input**: Spec 045 of the PBR/OSL plan (layer L9), GitHub #84 ("Spec 045: RSL 2.0 layer 2 — class shaders and the shading pipeline"), decisions D11 and D12 (`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md`). Issue #84 says: "Class shaders: public members and methods, `this`, the pipeline methods (`construct`/`begin`/`displacement`/`opacity`/`prelighting`/`lighting`/`postlighting`/`surface`). Interpreter first, then JIT, with JIT/interpreter parity tests. Existing RSL compiles unchanged; parity tests pass on both backends. It must hold the 022 architecture allowlist: no new allowlist lines." The maintainer's comment of 2026-12-21 on #84 adds the struct features that spec 044 refused: member functions and `this`, inheritance, scope resolution, `private` members and struct definitions inside a class.

## Clarifications

### Session 2026-12-28 (coordinator briefing, before specify)

- The starting tree is master `fb1dc405` (spec 044 merged, marker `dev.3.0`; the #405/#408 fix and #444's fix, PR #495, are in flight on the bug-fix session). "Existing RSL compiles unchanged" is measured against the master this spec merges with.
- Spec 044 refuses seven constructs by name with "planned for spec 045" (class shader, shader method, private struct member, struct member function, struct inheritance, `this`, scope resolution). The maintainer decided on 2026-12-21 (comment on #84) that all the struct ones move here. This spec builds all seven refusals as features and retires the seven records.
- The bug-fix session fixes RSL bugs that touch the same code before 045 implements, among them #405 (RSL 1 whole-array copy and compare) and #490 (`ambient()` after a `Pattern` node). The spec does not design around their present wrong behaviour.
- Specs 064 (hider host interface) and 073 (binary RIB) run in parallel; 045 needs neither area (see "Likely overlap").
- Pixar's documents for this layer are in the repository, as unpublished drafts under `docs/site/content/references/pixars-renderman/`: *Shader Objects and Co-shaders* (`rsl-2-pixar/shader-objects-and-co-shaders`), *About Shaders and Functions*, the *RSL 2.0 Shading Guidelines*, the *RSL Update Guide*, the PRMan 14 and 15 release notes, *Using RenderMan Shading Language Pipeline Methods: What, Why, and When* (`rispec-33/appnotes/prman-20/shader-pipeline-what-why-when`) and the RISpec 3.3 draft section 14. Their text is rewritten here, never copied. RISpec 3.2 governs wherever it defines behaviour, and it defines no class shader.

### Session 2026-12-29 (maintainer answers, and two additions from the bug-fix session)

The maintainer accepted every recommendation of the specify stage:

- Q1 -> one spec, in tiers: class shaders P1, member functions and `private` P2, inheritance and `::` P3, each its own implement phase; inheritance can be cut late if the plan runs long.
- Q3 -> every method the shader defines runs, in order, at every shading: no skipping, caching or early `opacity`; `__computesOpacity` is an ordinary parameter; `diffuselighting` and `specularlighting` are refused by name, "planned for spec 047" (FR-013a).
- Q6 -> (a) a class with only user methods is refused with a record naming spec 046; (b) optional method parameters and (c) `this` as a value, `caller`, the `surface` and `light` objects, `shader` values and `->` on them are refused by name, spec 046; `this->m` and `this->f()` inside a class compile.
- Q2, Q4, Q5 and Q7 to Q14 -> accepted as written: order `begin, displacement, opacity, ...`; per-call member state; kind from methods; public members through the existing message-passing builtins; the inheritance and privacy rules of Q8; `attribute()` refused in `construct()`; a class `Surface` `displacement` method runs after a bound `Displacement`; `Ci` and `Oi` are not class globals; all five kinds, with `constant` a storage word inside a class body only; no `reference` parameters and no `Pattern` nodes for class shaders; the small defaults of Q14.

Two additions to the scope, decided by the maintainer on the bug-fix session's request:

1. **`break` and `continue` in light loops (GitHub #444).** #444's fix makes the compiler refuse `break N` and `continue N` that reach past an `illuminance`. Full RISpec 3.2 section 13.2 conformance for `break` and `continue` in `illuminance`, `illuminate` and `solar` comes to this spec, because the `lighting` methods sit on these loops. The bug-fix session's measurements on master `b534bf37` are in "Measured starting point"; its full case list is still to come and replaces the proposals of Q15 where it differs. User Story 9 and FR-036 to FR-040 carry it.
2. **The format and marker rule of the #405 PR.** Every newly compiled object is `.rslo` 2.1.0 / `.slo` 2.3.0 and carries a language marker, `1.0` for what RISpec 3.2 allows and `2.0` for anything beyond (spec 044's layer 1, and RSL 1 whole-array `=`, `==`, `!=` and initialisers); loaders treat `1.0` and a missing marker alike. Spec 044's rule ("only a layer-1 object changes its minor") is replaced. This spec's layer-2 format and marker are built on the new rule (merged as PR #497); the maintainer settled that layer 2 needs no marker value of its own (class objects are `2.0`), and Q16 now asks only how an older renderer refuses a class object.

Later the same day the maintainer answered the two questions the clarify scan raised:

- Q15 (a) and (b) as recommended: inside `illuminance`, a plain `continue` goes to the next light and a plain `break` ends the loop over the lights, never touching an enclosing `for`; inside `illuminate` and `solar` either ends the block at that statement and keeps the sample made so far.
- Q15 (c): follow RISpec 3.2 or the 3.3 drafts if either clearly defines a `break n` or `continue n` that has to leave a light construct; only if neither does, a compile error that names section 13.2 and counts `for` and `while` only. The check was made (see "What RISpec 3.2 and the 3.3 drafts say about `break` and `continue`"): neither defines it, so the compile error stands.
- Q16, the marker: not `2.1`. The language marker (`#!format` in a `.rslo`, the `.slo` named metadata) is `1.0` or `2.0` and is not a semver version: `1.0` means the shader stays within RISpec 3.2, `2.0` means RISpec 3.3 or any RSL 2 extension, so class shaders are `2.0`; loaders treat both as one language, because RSL 2 is RSL 1 with extended capabilities. The class entry points are designed without a new marker value. The definitions came from the bug-fix session's #405/#408 fix (merged as PR #497, master `79012a05`; see the next bullet). How a renderer that predates this spec avoids running a class object as a classic shader was settled on 2026-12-29 (option C): an object with class entry points is `.rslo` 2.2.0 / `.slo` 2.4.0 with a `#!class` record or a class node and no plain `<name>` entry function, so an older loader warns about the newer minor and then fails through the record; the measurements are in the next section, the rule in FR-025 and FR-026.
- **Q16 answered (2026-12-29): option C, a minor step plus records, not a major step.** An object that has class entry points (`construct`, `begin`, the pipeline methods) is `.rslo` 2.2.0 / `.slo` 2.4.0, with marker "2.0", carries a `#!class` record in the `.rslo` and a class node in the `.slo`, and the class `.slo` has no plain `<name>` entry function. A loader that predates the spec warns about the newer minor and then fails through the records (the `.rslo` grammar on `#!class`, the `.slo` bind on the missing entry function). Every other object, the compile-time class features included, stays 2.1.0 / 2.3.0 with marker "2.0" when it uses RSL 2 and "1.0" otherwise. The loaders of this spec read 2.1/2.3 and 2.2/2.4. Because the refusal rests on those two side effects, this spec pins them with tests on the loaders as they stand (FR-026). The bug-fix session's reading (a feature an older loader cannot ignore steps the major) is not applied here: the maintainer chose to keep the major and rely on the records.
- The #405/#408 definitions, as merged (PR #497): the `.rslo` marker is the line `#!format 1.0` or `#!format 2.0` right after `#!version 2.1.0`; the `.slo` marker is the named node `openrender.shader.format` (the maintainer kept 044's node name, not `openrender.shader.language`) holding "1.0" or "2.0"; every new object is `.rslo` 2.1.0 or `.slo` 2.3.0 (`openrender.slo.format` {2,3,0}, `openrender.shader.version` "2.3.0"), with the DSO and time-globals features carried by their nodes only; the marker is "2.0" when the compiler's `layer1Used` says the source uses something beyond RISpec 3.2 (every layer-1 construct, whole-array `=`, `==`, `!=` and initialisers), never from `-std`, and #408's uniform-to-varying array formal stays "1.0"; the four loaders (`.rslo` loader, inspection parser, `.slo` loader, `libRSLShade` through the same parsers) load "1.0", "2.0" and a missing marker (read as "1.0") without a warning and refuse any other value with the text "this renderer runs RSL format 1.0 and 2.0 and the object says format <X>"; `ShaderMetadata::languageVersion`, the compiler API 1.2.0 metadata and `sloinfo` report "1.0" for a missing marker, and the `sloinfo --json` schema is 1.1.0; `formatVersionVerdict` is unchanged (a newer minor of the same major loads with one warning, another major is refused). The bug-fix session's reading, not a decision: a future file feature that an older loader of the same major can safely ignore steps the minor, and one it cannot ignore steps the major.

### Session 2026-12-30 (maintainer answers to the plan stage: Q17 to Q21, F1 to F5)

- The plan was approved, including the five corrections the source made to this spec (research F1 to F5).
- Q19, accepted: `construct()` runs after the binding statement's parameters are set, as a step of its own after `setParameters`, not inside the bind-time init; `libRSLShade` runs it at the first
  evaluation after the last `setParameters`. Q20, accepted: Graphics State gets one hook member and a derived flag that says a class surface has a displacement stage.
- Q18, answered as recommended: `construct()` runs once, at shutter open, and the #285 refresh never re-runs it. When one of its own lookups answers a moving coordinate system
  (`BindTimeScope::sawMovingSystem`), one `CODE_CONSISTENCY` warning per shader says so and tells the writer to compute the value in `begin()` or in a method, in a `varying` member where
  it must be exact (FR-011, FR-041, diagnostics row D34; `libRSLShade` reports it as a record). The guide carries the table of research R21.
- Q17, answered: both parts. The loader fixtures run first against the unchanged loaders (phase 1) as the evidence for option C, and stay after the loaders learn `#!class` as the standing
  rule that protects the next minor step (phase 5; FR-026).
- Q21, answered: `begin()` runs immediately before the class's own first stage that runs in the call, so after a bound `Displacement` and seeing its displaced `P` (FR-013).

### Session 2026-12-30 (maintainer answers to the analyze stage: Q23 to Q27)

- Q23, answered: a `uniform` or `varying` member that has an initialiser starts every call at that initialiser, whatever `construct()` wrote to it (`uniform float k = 1;` set to 5 in `construct()` reads 1 in the call). The reset is a prologue of the class's first entry of the call (the head of `begin()`, which the compiler synthesises when a class has initialised members and defines none). `construct()` therefore matters for members with no initialiser and for `constant` members (FR-009).
- Q24, answered: a resizable member cannot keep data from `construct()`: it is emptied with one warning (D33), because per-call memory cannot outlive the call and keeping data would need per-instance memory and a copy of up to 4,096 elements at every call. The edge case that said otherwise is corrected.
- Q25, answered: `libRSLShade` evaluates class surface, displacement and light objects. A class volume or imager gets one record that names the reserved volume feature (`OR_RSLS_FEATURE_VOLUME`); `RSLShade.h` does not change (FR-030).
- Q26, answered: an object that uses a plain `break` or `continue` inside `illuminance`, `illuminate` or `solar` (openRender's extension of RISpec 3.2 section 13.2) carries the language marker "2.0"; an object without one stays "1.0" with unchanged bytes (FR-025, FR-037, FR-038).
- Q27, answered: phase 5 is two CI steps cut as 5a, the engine complete (loader, members, construct, `getParameter` over members, the stage driver, the State hook and Geometry reads, the rewritten loader pin, the memory test), and 5b, the evidence (twins, `-t:4` and `-P:2` identity, timing, mutations, the determinism subset). The analyze fixes (data-model citations, the `.slo` interim wording and its own test, the memory measurement, one red switch, `STORAGE_MEMBER` in `rendererc.h` and `rslo.h`) are in tasks.md.

## Measured starting point (2026-12-28, master `fb1dc405`)

Method: static reading of the source and of Pixar's texts in the repository; no build, test or render was run. The plan stage re-measures.

- **Today a class shader is detected and refused.** `src/libshader/compiler/api/detect.cpp` keys on `class IDENT (` at file scope, on `public`/`private` before a type or `void` outside a struct body, on `private` inside a struct body, and on the construct phrases of spec 044's refusal list (`api/detect.h`). A compile gives `OR_STATUS_UNSUPPORTED`, category `language`, no object, and the text `not supported by this library version yet: <phrase> (planned for spec 045)`. `Rsl2_NoInterimRefusals` (`tests/rsl2/test_no_interim.cmake`) scans `src/libshader` for the marks of spec 044's interim refusals (`planned for spec 044`, `not available in .slo yet`, `layer1Compiled`, `reportInterimRefusal`) and treats refusals of later specs as a permanent kind; this spec adds the marks of its own interim states to the scan and removes none.
- **An object has one shader function.** `rslo.y` accepts exactly one `surface|displacement|light|volume|transformation|imager NAME (params) { body }` per file (`rsloMain`, "Shader file contains multiple shaders") and gives the object one init expression (the parameter defaults) and one main code. A `.rslo` and a `.slo` therefore have one entry point each (`CShader::jitEntry` and `jitInitEntry` in the JIT). Functions are inlined at the call, must be defined before use, and cannot recurse. Spec 044's struct lowering gives a struct variable one variable per leaf member.
- **The engine runs a shader per shading call.** `CShadingContext::shade()` (`libshader/shading/shading.cpp`) prepares a locals buffer for each of the surface, displacement and atmosphere instances (`groupPrepare`), runs the displacement, then the surface (or the closure step of spec 035), then the atmosphere, all inside one call for a full pass; a displacement-only pass (the dicer's bound estimate and probe) runs the displacement alone. A light is prepared and run per light run (`runClassicLight`, `iterateBoundAreaLight`, the three ambient runners, photon emission, the light service adapter of spec 041). The instance (`CShaderInstance`) is shared by every thread; what a call writes lives in its own locals. The bind-time init (`ShadingSystem::bind`, step 7) is the only code that runs once per instance.
- **No place holds state between two stages of a shader.** A classic shader keeps its values in locals that live for one `execute()`. A shader that wants a value in the displacement and in the surface must use two shaders and message passing, or recompute it.
- **Message passing reads parameters only.** `surface()`, `displacement()`, `atmosphere()`, `lightsource()` and the services' `getMessage` search the instance's parameter list (`getParameter`); no member variable exists to find.
- **`break` and `continue` in light loops (GitHub #444, #433).** The compiler pushes a loop frame for `illuminance` (`rslo.y`, near `rsloIlluminanceStartStatement`, `newFunction(constantLoopName)`) and `leavesLoopUnderVarying` (`expression.cpp`) counts an `illuminance` as a loop level; `illuminate`, `solar` and `gather` push none (the function's comment says an `illuminate` is "not a loop: a break in it leaves the loop around it"). `break N` with N > 1 did not compile before #433, so no existing shader uses it. RISpec 3.2 section 13.2 says `break [n]` and `continue [n]` leave or continue "the **for** or the **while** loop at level n" and defines no other level. The bug-fix session's full case list, observed on master `b534bf37` as `Ci = (a,b)` on a 16x16 grid with one classic light (`hi` and `lo` are the halves `s >= 0.5` and `s < 0.5`): (1) `break N` and `continue N` through an `illuminance` (`for(i<4){illuminance(P){a+=1; break 2;} b+=1;}`, the same with `continue 2`, with an outer `while`, with a varying condition, with a `for` inside the `illuminance` and `break 2`, and `break 3` through `for`/`illuminance`/`for`) is refused by the #444 fix (PR #495); before it the `.rslo` was nullified at run time and the `.slo` was refused by the emitter. (2) A plain `break` or `continue` directly in an `illuminance`: `illuminance{a+=1; break; a+=100;} b=1;` should give (1,1) and gives (1,1) in `.rslo` and (101,1) in `.slo`, and the `continue` form gives (101,1) in both; the same body in `for(4){...; b+=1;}` should give (4,4) and gives (4,0) in `.rslo` and (1,0) in `.slo`, the `continue` form (404,4) in both; `for(4){illuminance{if(s<0.5) break; a+=1;} b+=1;}` should give `hi` (4,4) and `lo` (0,4) and gives `hi` (4,4) and `lo` (4,4) in `.rslo`, `hi` (4,4) and `lo` (1,1) in `.slo`; a `for` inside an `illuminance` with a `break` works in both formats, (1,11). (3) In a light that has `illuminate` or `solar` inside a `for`, the control gives 3 samples and any `break` or `continue` in the body (level 1 or 2, `continue` included) gives 0 samples in both formats; with no enclosing loop it is the runtime error "Break target not found". (4) `gather` is not a level: in both formats `break` leaves the enclosing `for` (a = 1) and `continue` goes to its next iteration (a = 3, the control gives 12), and `break 2` or `continue 2` with one `for` is "target not found"; only rays that miss were tested. (5) The compiler pushes its loop frame (`constantLoopName`) for `while`, `for` and `illuminance` only (`rslo.y`, near lines 1685, 2089 and 2326; code inherited from Pixie), never for `illuminate`, `solar` or `gather`, and `leavesLoopUnderVarying` (`expression.cpp`) counts an `illuminance` as one more level. No shipped shader and no shader of `tests/shaders/probes/` uses `break` or `continue` (searched 2026-12-29), so no byte of the 138 moves for this fix; `tests/rsl2/malformed/varying_break.sl2` is the one corpus file that does.
- **The language marker and the formats are the merged #405/#408 rule (PR #497, master `79012a05`).** Every new object is `.rslo` format 2.1.0 / `.slo` format 2.3.0 with a marker, `#!format 1.0` or `#!format 2.0` in the `.rslo` and the node `openrender.shader.format` in the `.slo`; the marker follows what the source uses (`layer1Used`), not `-std`; all 138 shaders are "1.0". Compiler API is 1.2.0 (`languageVersion` is "1.0" or "2.0", never empty) with `OrRslcCapabilities::rsl2Layers` (bit 0: layer 1). The loaders read both values as one language and a missing marker as "1.0"; a class object is "2.0" (settled). The measured behaviour of the four loaders is in the next section.
- **Closures.** Every shipped surface is closure-incapable (`IShaderBackend::emitsClosures` answers false for both back ends); a `Surface` under `Integrator "direct"` takes the `surfacefallback` token (spec 042). Closure-capable class shaders are spec 036, not this one.
- **Byte guards.** `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137` and `ShaderMetadata_Shipped` pin the 138 shaders in both formats; the byte oracle (`tools/oracle.py`) pins every image. A new `.sl` in `shaders/` or `tests/shaders/probes/` moves the count 138 in five checks, so this spec's test shaders live in its own suite directory (`tests/rsl2/`, as 044's and 034's do).

## Measured loader behaviour (2026-12-29, for Q16)

Measured with the `orender`, `oshader` and `sloinfo` binaries of an existing Release build whose tree is at master `79012a05` (PR #497); that tree has uncommitted edits, but only in the compiler's `expression.cpp` and in tests, never in a loader. No build or test was run for this section: the binaries were used as they stood, on 8 x 8 renders and `sloinfo` runs, with object files edited by hand. "Read" means read from the code on master `79012a05`, not run.

| Case | `.rslo` engine loader (`rslo.y`) | Inspection parser (`runtime/rslo.y`, `sloinfo`) | `.slo` loader (`llvmJit.cpp`) | `libRSLShade` |
|---|---|---|---|---|
| (a) an unknown `#!word` line before the type or between two sections (`#!classinfo 1`, `#!entrypoints`) | Refused: `syntax error`, then `Failed to find shader` (measured) | Refused: `syntax error` (measured) | not applicable | Read: the same grammar through `parseShaderBuffer` |
| (a2) an unknown `#!word:` label in the code section, after the code | Read as a code label; the next line then fails as `Unknown opcode` (measured; a record that is a label alone is not measured) | Accepted, reports language 1.0 (measured: the parser does not check opcodes) | not applicable | Read: as the engine loader |
| (b) an unknown named node (`openrender.shader.version` renamed to an unknown name in a compiled module) | not applicable | Accepted (measured with `sloinfo`) | Ignored; the image equals the original (measured). Read: nodes are looked up by name, never listed | Read: the same loader code on a buffer (`llvmJit.cpp` lines 397 to 413) |
| (c) an unknown function in the module (`ti_init` renamed to an unused name, with the `hasinit` node renamed so nothing asks for it) | not applicable | not applicable | Ignored; the image equals the original (measured). Read: only `<name>`, `<name>_init` and `<name>.shadeops` are looked up | Read: as the `.slo` loader |
| (c2) the entry function `<name>` missing | not applicable | not applicable | Refused: `Cannot bind JIT shader ... stale or incompatible ... Symbols not found` (measured by accident, with a module whose file name differed from its shader name) | Read: the same |
| a missing `<name>_init` while `hasinit` says there is one | not applicable | not applicable | The init is skipped with no message (measured; read at lines 320 and 496) | Read: the same |
| format minor newer than the loader's (`.rslo` 2.2.0) | One warning (`newer than the .rslo format 2.1.0 this renderer reads ... may not run`), then loads and renders (measured) | One warning, loads (measured) | Read: one warning, loads (`formatVersionVerdict`, `llvmJit.cpp` 228) | Read: as the loaders |
| a newer minor plus an unknown `#!class` line (`.rslo` 2.2.0, the combination Q16's option C relies on) | One warning, then refused: `syntax error`, `Failed to find shader` (measured; the render with the default shaders absent only shows that nothing ran) | The same warning and `syntax error` (measured) | Read: warning, then the bind fails on the missing entry function | Read: as the loaders |
| format major other than the loader's (`.rslo` 3.0.0) | Refused: `Version mismatch ...`, then a second message `a #!format line needs .rslo format 2.1.0 or newer`, `Failed to find shader` (measured) | Refused, same texts (measured) | Read: refused with `its .slo format is ..., this renderer reads ...` (`llvmJit.cpp` 219) | Read: as the loaders |
| marker other than "1.0" and "2.0" (`#!format 3.0`, `2.1`) | Refused with the #497 text (measured) | Refused (measured through the inspection run of the same file) | Read: `sloMarkerAccepted` refuses it | Read: as the loaders |

What this means for a class object:

1. A marker cannot refuse it: "2.0" is a value every loader since #497 accepts, and the maintainer settled that class objects are "2.0".
2. A format MINOR step cannot refuse it: a newer minor loads with one warning on every loader (measured, `.rslo`; read, `.slo`).
3. In a `.slo`, a new named node or a new function can never refuse it: an unknown node and an unknown function are ignored by design (measured). Only an absent `<name>` entry function stops an old `.slo` loader, and that is a side effect of its lookup, with a message that says "stale or incompatible".
4. In a `.rslo`, an unknown `#!` line between sections is refused today by every `.rslo` parser, but only as `syntax error`, which is a side effect of a closed grammar and not a rule anyone wrote down; a record placed in the code section is not reliably refused.
5. A format MAJOR step is the one explicit refusal on every loader and both formats: a major other than the loader's is refused before any record is read (measured for `.rslo`, read for `.slo`).

## What the sources say, and where this spec goes past them

Pixar's class-shader documents describe PRMan's behaviour. They disagree with each other in two places and leave several rules open. The table says what this spec does.

| Source | 045 |
|---|---|
| A shader may be written as a class: parameters, member variables, functions, methods (RISpec 3.3 section 14; *Shader Objects*) | accepted; the kind of the shader follows from the pipeline methods it defines (FR-002) |
| Pipeline methods `displacement`, `opacity`, `surface` (surface kinds), `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager` | accepted with the signatures of FR-003; `construct()` and `begin()` too |
| The pipeline order: *Shading Guidelines* (2009) lists `begin, displacement, opacity, prelighting, lighting, postlighting`; the *Pipeline Methods* note (2012) lists `begin, opacity, displacement, prelighting, ...` | the order of issue #84 and the guidelines: displacement, then opacity (Q2) |
| The renderer may run `opacity` early, skip `diffuselighting`, cache results, stop the pipeline once it has what it needs | not in 045: every method that the shader defines runs, in order, at every shading (Q3) |
| `diffuselighting()` and `specularlighting()` (PRMan 16) | refused by name, "planned for spec 047" (Q3) |
| Member variables: `constant` (set in the initialiser or `construct()`, read-only after), `uniform` (writable anywhere; a value kept between calls "is not to be relied on"), `varying` (valid for one shading call; not accessible in `construct()`) | accepted; one rule for the lifetime of the writable ones: each call starts from the instance's state after `construct()` and what it writes is private to the call (FR-009, Q4) |
| Members are private by default, `public` shows them to other shaders and to message passing | accepted; existing message-passing builtins read public members of basic types (FR-014, Q7) |
| Shader parameters and members are in scope without `extern` | accepted inside the class |
| `Ci` and `Oi` "may not be used as global variables in a shader class definition"; `L` and `Cl` are the outputs of a `light` method | accepted: `Ci`, `Oi` (and in a light method `L`, `Cl`) are the methods' output parameters (FR-005) |
| `this`; `caller`; the predefined `surface` and `light`; `shader` values; `getshader(s)`, `getlight(s)`, `getvar`, `hasmethod`; `->` on a shader; method calls across shaders; shaders as parameters; the `Shader` RIB statement; optional method parameters | not in 045: spec 046 (Q6). `this` as the receiver of the class's own member or method is accepted |
| User-defined public methods with any parameters and return value | accepted, callable from the class itself; calls from other shaders are 046 |
| `construct()` may call `attribute()`; the instance is then specialised to the primitive | not in 045: `attribute()` is refused in `construct()` (read it in `begin()`) (Q9) |
| Struct member functions, `this`, inheritance from several structs, `B::m`, `::f()`, `d->B`, `private` data and functions (PRMan 15); a struct definition inside a class | accepted (FR-018 to FR-024); the points Pixar leaves open are settled in Q8 |
| `private` applies to which members and where it can be seen | openRender's rule in FR-020 (Q8) |
| Several Pixar-stated limits: a struct is not a shader parameter, a nested struct member's default is not overridden where it is declared, a struct is not an optional method output | kept (optional parameters are 046) |

### What RISpec 3.2 and the 3.3 drafts say about `break` and `continue` (checked 2026-12-29)

Read under `docs/site/content/references/pixars-renderman/`: `rispec-31`, `rispec-32` and `rispec-33` section 13 (flow control and the block statements), `rispec-33` appendix G (the keyword list), the PRMan 14 release notes and the 3.3 text on `gather`. In my own words:

- All three editions define `break [n]` and `continue [n]` the same way: they leave, or start the next pass of, the `for` or `while` loop at level `n`, and a bare statement means the immediately enclosing loop. The keyword list of the 3.3 draft repeats it ("for and while loops"). No edition numbers an `illuminance`, `illuminate`, `solar` or `gather` as a level, and none says what a `break` or `continue` does inside one of them, with or without a number.
- The 3.3 text on `gather` calls its body a block repeated "similar to while, for or illuminance loops", and its text on `illuminance` says "loop". That is prose, not a rule for the statements: it hints that these blocks iterate and does not change the definition of a level.
- The PRMan 14 notes say only that multi-level `break` and `continue` now work when the loop condition is uniform. They give no counting rule.
- So neither edition defines a `break n` or `continue n` that has to leave a light construct, and the maintainer's rule for that case applies (a compile error naming section 13.2). The plain forms inside `illuminance`, `illuminate` and `solar` are equally undefined, and Q15 (a) and (b) are openRender's extension, written as such.

## What is accepted and what is still refused

After this spec, at the RSL 2.0 level:

| Construct | Result |
|---|---|
| `class NAME (params) { members; functions; methods }` with pipeline methods of one shader kind | compiled, both formats |
| `construct()`, `begin()`, `displacement`, `opacity`, `surface`, `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager` | compiled; run as FR-010 to FR-013 say |
| Member variables (`constant`, `uniform`, `varying`, `public`, `private`) of basic types, arrays, structs and resizable arrays | compiled |
| Public methods and private functions of the class, `this->name(...)` and `this->member` | compiled |
| Struct member functions, `this`, `private`, inheritance, `B::m`, `d->B`, `d->B::f()`, `::f()`, a struct definition inside a class | compiled |
| A class that defines no pipeline method | refused: `a class shader with no pipeline method (planned for spec 046)` (Q6) |
| `diffuselighting`, `specularlighting` | refused: `... (planned for spec 047)` (Q3) |
| Optional method parameters, `this` as a value, `caller`, `shader` values, `getshader` and the other co-shader builtins | refused by name, `planned for spec 046` (Q6) |
| `attribute()` in `construct()`, a varying member or a varying global in `construct()` | compile error |

Compile errors (status `OR_STATUS_ERROR`, every one reported, no object) cover the rest; the list with its texts is written by the plan in a diagnostics contract, as 044's was. The records that name spec 045 are gone: the scan of FR-027 must find none.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A shader author writes a surface as a class whose methods share state (Priority: P1)

A shader author writes `class` instead of `surface`. Something expensive (a texture lookup, a pattern, a normal) is computed once in `displacement()` or `prelighting()` and read in `lighting()` through a member, without a second shader or message passing. A value that depends only on the parameters is computed once, in `construct()`, into a `constant` member.

**Why this priority**: it is the point of the layer and what issue #84 asks for. Every other story needs it.

**Independent Test**: compile a class surface with `construct()`, `begin()`, `displacement()`, `opacity()`, `prelighting()`, `lighting()` and `postlighting()` that each add a known number to a member, and render it on three hiders and both formats. The image holds the hand-computed sum, which proves each method ran, once, in order, and saw the earlier ones' writes.

**Acceptance Scenarios**:

1. **Given** a class with a `varying` member written by `displacement()` and read by `surface()`, **When** it is bound as a `Surface` and rendered, **Then** the surface sees the value the displacement wrote for the same point.
2. **Given** a class with a `constant` member computed in `construct()` from a parameter, **When** the frame is rendered at `-t:1` and `-t:4`, **Then** `construct()` ran once for the instance (a counter the test reads proves it) and the images are identical.
3. **Given** a class that defines `prelighting`, `lighting` and `postlighting` and no `surface`, **When** it is rendered, **Then** the three run in that order for every shading, and a class that omits one of them renders as if the omitted method were empty.
4. **Given** a class that defines both `surface` and `lighting`, **When** it is compiled, **Then** the compile fails with one record naming both.
5. **Given** a class with a `uniform` member written in `begin()`, **When** two grids of the same primitive are shaded on two threads, **Then** neither sees the other's write (FR-009).

---

### User Story 2 - Every existing shader compiles to the same bytes and renders the same image (Priority: P1)

A maintainer upgrades to this build. Not one of the 138 shaders changes by a byte, in either format, and not one image, file or hash of a scene that uses no class shader changes. A classic shader rewritten as a class renders the same pixels as the original.

**Why this priority**: the acceptance criterion of #84, and the rule of every spec of this plan.

**Independent Test**: the byte checks (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`), the byte oracle on macOS and Linux, and a set of class twins of shipped shaders compared by image hash with the originals.

**Acceptance Scenarios**:

1. **Given** the 138 shaders, **When** they are compiled with this build in both formats, **Then** every object equals the reference byte for byte.
2. **Given** a class-form twin of a shipped matte surface, a plastic surface, a spotlight, a displacement shader, a fog volume shader and an imager, written with the same arithmetic, **When** each is rendered under `.rslo` and `.slo`, **Then** its image equals the classic shader's image under the same format (byte for byte where the arithmetic is the same; a difference of a bit from an optimisation or a contracted multiply-add is reported with its cause, and a shader that draws with `random()` is compared by the parity metric instead, because its call-site ordinals differ).
3. **Given** an RSL 1 source compiled with `-std=rsl2` that uses no RSL 2.0 construct, **When** it is compiled, **Then** the object equals the `auto` object (the markers follow the #405 PR's rule: the same value in both).

---

### User Story 3 - The interpreter and the JIT agree on every class shader (Priority: P1)

The same class compiled to `.rslo` and to `.slo` gives the same pixels, the same member values and the same messages, on every hider and at any thread count.

**Why this priority**: issue #84's parity requirement; the interpreter is built first and the JIT second, and the JIT is not done until the probes agree.

**Independent Test**: probe shaders that write member values and per-method counters into the image by value (as 044's probes do), rendered on reyes, zbuffer and raytrace in both formats, with a hand-computed expectation and a parity run each, plus a thread-identity run at `-t:1`, `-t:4` and under `-P:2`.

**Acceptance Scenarios**:

1. **Given** a probe of each pipeline method and of each member storage, **When** it is rendered in both formats, **Then** the values equal the hand-computed ones and each other.
2. **Given** a class light, **When** it lights a scene through `illuminance`, through `ambient()`, through photon emission and through the light service's classic adapter, **Then** the result equals the classic light with the same body.
3. **Given** the `-L '^determinism$'` set extended by this spec's sweep entries, **When** it runs, **Then** every entry is identical across runs and thread counts.

---

### User Story 4 - Every kind of shader can be a class (Priority: P1)

A shader author writes a light, a displacement shader, an `Atmosphere`, `Interior` or `Exterior` volume shader and an imager as a class, each with the one method its kind requires, and they behave as the classic forms do: the same lights, the same step per ray segment, the same imager pass.

**Why this priority**: a class shader that works for surfaces only is half a layer, and the engine reaches each kind through its own path.

**Independent Test**: one class per kind and its classic twin, rendered and compared, with the class given a member that persists between its own methods where the kind has more than one.

**Acceptance Scenarios**:

1. **Given** `class spot(...) { public void light(output vector L; output color Cl) { illuminate(...) {...} } }`, **When** it is bound with `LightSource`, **Then** it lights as the classic spot does, and `AreaLightSource` binds it as it binds a classic light (spec 057).
2. **Given** a class with a `volume` method bound as `Atmosphere`, `Interior` and `Exterior`, **When** a ray crosses it, **Then** the segment step of spec 056 runs the method.
3. **Given** a class with an `imager` method, **When** it is bound with `Imager`, **Then** it runs once per pixel batch as the classic imager does.
4. **Given** a class whose kind does not fit the statement (a surface class given to `LightSource`), **When** the statement runs, **Then** it fails with the existing wrong-type error and binds nothing, takes no key.

---

### User Story 5 - A struct has member functions, `this` and private data (Priority: P2)

A shader author puts the operations next to the data: `struct Lobe { ... color eval(vector wi) { ... } }` with the members in scope without a prefix, `this` for the whole struct, and `private` for what callers must not touch.

**Why this priority**: moved here from spec 044 by the maintainer (2026-12-21). It does not need classes, but the guidelines' own idiom puts a struct with methods inside a class.

**Independent Test**: probes with hand-computed values for a member function that reads and writes members, one that returns a struct, one that takes `this` as an argument of another function, a private function called from a public one, and the same struct used inside a class; refusals for each misuse.

**Acceptance Scenarios**:

1. **Given** `struct S { float a = 1; float twice() { return a * 2; } }`, **When** `S s = S("a", 4); x = s->twice();`, **Then** `x` is 8.
2. **Given** a member function that assigns a member, **When** it is called on a variable, **Then** the variable changes (`this` is `output`), and on a value that is not a variable (a function result) the call is a compile error.
3. **Given** a private data member or function, **When** a function that is not a member function of that struct names it, **Then** the compile fails with one record naming the member and the struct.
4. **Given** a struct with a public and a private function of one name and different parameter lists, **When** a call matches the private one from outside, **Then** the error is raised for that call only; a call that matches the public one compiles.
5. **Given** a struct defined inside a class, **When** a method of the class uses it, **Then** it compiles, and outside the class the name is unknown.

---

### User Story 6 - A struct inherits from other structs (Priority: P3)

A shader author writes `struct Glossy : Base, Tint { ... }`, reads inherited members by their names, reaches a hidden base member with `B::m` or `d->B::f()`, takes the base part with `d->B` and builds a derived value with a constructor that names base members.

**Why this priority**: moved from spec 044. It is the largest part of the layer that nothing else needs, and Pixar leaves the most open here; it is last.

**Independent Test**: probes for each Pixar-stated form with hand-computed values, and a refusal or error row for each rule of Q8.

**Acceptance Scenarios**:

1. **Given** `struct B { float m = 1; } struct D : B { float n = 2; }`, **When** `D d = D("m", 5, "n", 6); d->m + d->n`, **Then** the sum is 11, and `D("B", B("m", 7))` gives `d->m` 7.
2. **Given** a derived member that hides a base member of the same name, **When** the code writes `d->m`, `d->B::m`, `d->B->m`, **Then** the first is the derived one and the other two the base one.
3. **Given** two bases that both define `x`, **When** an unqualified `x` is used in the derived struct or on a derived value, **Then** it is a compile error that names both bases; `B1::x` compiles.
4. **Given** a function of the same name as a member function, **When** the member function calls `::name(...)`, **Then** the global function is called.
5. **Given** a base listed twice, directly or through two paths (a diamond), **When** compiled, **Then** the compile fails with one record (Q8).

---

### User Story 7 - The tools say what is accepted and what moves on (Priority: P2)

A tool author asks the compiler what it supports and what a compiled shader is, and a shader author who uses a construct of a later layer is told which one and where.

**Why this priority**: the library's contract (compiler API) and the CLI's output are public, and the refusals that name a later spec are the way a spec-by-spec language stays honest.

**Independent Test**: the capability report, `sloinfo` on a class object, the refusal and malformed corpus.

**Acceptance Scenarios**:

1. **Given** the library, **When** `orRslcCapabilities` is read, **Then** `rsl2Layers` has bits 0 and 1, and the API version is the next MINOR step with a row in its table.
2. **Given** a compiled class object, **When** `sloinfo` and `sloinfo --json` describe it, **Then** they show its kind, its methods (required ones named, user ones listed) and its public members, and nothing for a classic shader changes.
3. **Given** a source with an item that waits for 046 or 047, **When** it is compiled, **Then** the record names the construct, the spec and the file and line.
4. **Given** a malformed class (a method with the wrong signature, a duplicate method, a member written in a read-only context), **When** it is compiled, **Then** every error is reported with its line, no object is written and the process does not end.

---

### User Story 8 - The shading runtime library runs class shaders (Priority: P3)

A host that embeds `libRSLShade` loads a class surface shader and evaluates a batch over host lights with the engine's own pipeline.

**Why this priority**: spec 044 did the same for structs and arrays; a host should not meet a second set of limits.

**Independent Test**: `libRSLShade`'s parity test over the class probes of US3 (relative to the engine's own result), plus the failure records for a refused object.

**Acceptance Scenarios**:

1. **Given** a class surface object in a buffer, **When** the host loads it, sets parameters and evaluates a batch, **Then** the outputs equal the renderer's for the same batch, in both formats.
2. **Given** a class shader of a kind the library does not offer (a light bound by a host scene is the host's, not a shader), **When** it is loaded, **Then** it is refused with a record, as a classic shader of that kind is.

---

### User Story 9 - `break` and `continue` mean what RISpec 3.2 says, in every loop and light construct (Priority: P1)

A shader author, or the author of a `lighting()` method, writes `break` and `continue` inside `for`, `while`, `illuminance`, `illuminate` and `solar` and gets the same result in `.rslo` and in `.slo`, and the result RISpec 3.2 section 13.2 defines: only `for` and `while` are loop levels; the light constructs are not.

**Why this priority**: it is wrong output today (GitHub #444 and the bug-fix session's measurements, "Measured starting point"), the `lighting` method of a class is an `illuminance` loop, and a method that cannot use `continue` to skip a light or `break` to stop early is a trap that Pixar's examples fall into. It is a fix to RSL 1 code paths, so it is its own implement phase, placed before the pipeline's lighting methods.

**Independent Test**: the probe shaders of the case list, each rendered under `.rslo` and `.slo` and compared with a hand-computed pair (the numbers below are the bug-fix session's, measured on master `b534bf37`).

**Acceptance Scenarios**:

1. **Given** `illuminance { a += 1; break; a += 100; } b = 1;` with one light, **When** it runs in `.rslo` and in `.slo`, **Then** both give (1,1); today `.slo` gives (101,1). The same body with `continue` in place of `break` gives (1,1) in both (today (101,1) in both).
2. **Given** the same body inside `for (4) { ...; b += 1; }`, **When** it runs, **Then** both formats give (4,4) for `break` and for `continue`: the statement ends that light's pass (or the loop over the lights) and never leaves the `for`; today `.rslo` gives (4,0) for `break` and `.slo` (1,0), and both give (404,4) for `continue`.
3. **Given** `for (4) { illuminance { if (s < 0.5) break; a += 1; } b += 1; }`, **When** it runs, **Then** both formats give (4,4) for the lanes with `s >= 0.5` and (0,4) for the others; today `.rslo` gives (4,4) for both halves and `.slo` gives (1,1) for the low half. A `for` written inside an `illuminance` with a `break` in it keeps working: (1,11) in both formats.
4. **Given** a light shader with `illuminate` or `solar` inside a `for` that yields 3 samples when its body has no `break` or `continue`, **When** a `break` or a `continue` (level 1 or 2 where a `for` encloses the construct) is added to the body, **Then** the block ends at that statement, the sample made so far is kept and the count is still 3, in both formats; today it is 0 in both. With no enclosing loop the statement ends the block too (today the runtime error "Break target not found").
5. **Given** `break` or `continue` in a `gather` body inside a `for`, **When** it runs in both formats with rays that miss and with rays that hit, **Then** `gather` is not a level and not a loop for these statements: `break` leaves the enclosing `for` (a = 1) and `continue` goes to its next iteration (a = 3, the control 12), as today for rays that miss; the rays-that-hit case is a new test.
6. **Given** `break N` or `continue N` through an `illuminance`, `illuminate` or `solar` (every case of the bug-fix session's item 1: `for` and `while` outside, a varying condition, a `for` inside the construct, `break 3` through `for`/`illuminance`/`for`), or `break 2` with a single `for` around a `gather`, **When** it is compiled, **Then** it is the compile error of FR-039, one per statement, naming the construct, section 13.2 and the line, in `.rslo` and `.slo` alike (never a runtime nullification or an emit-time refusal).
7. **Given** a `break N` or `continue N` with N above 1 that crosses no light construct, **When** it is compiled, **Then** `N` counts `for` and `while` only (RISpec 3.2 section 13.2) and the statement works in both formats, with a uniform or a varying condition.
8. **Given** a `lighting()` method of a class shader whose `illuminance` uses `continue` to skip a light, **When** the class renders, **Then** it equals the same body written as a classic shader's `surface`, in both formats.

---

### Edge Cases

- A class with a method of the right name and the wrong parameters: a compile error that names the expected signature of that kind.
- Two methods of one name and parameter list; a pipeline method declared without `public`: errors (a pipeline method must be `public`).
- A `constant` member written outside its initialiser or `construct()`; a member of a struct type given an initialiser where it is declared; a `varying` member, a varying global (`P`, `N`, `s`, `t`, ...) or `attribute()` named in `construct()`: errors.
- A resizable-array member filled or resized in `construct()`: it cannot keep the data (Q24): it is emptied at the end of `construct()` with one warning per shader (D33), because the data of a resizable array is per-call memory that cannot outlive the call. A call starts with the array as its initialiser says (`T a[] = {}` is empty, `T a[] = {1, 2}` has those two items: the prologue of FR-009 sets it) or empty when it has none; a call that pushes sees its own copy and discards it at the end (US1, FR-009).
- A `uniform` or `varying` member that has an initialiser and that `construct()` assigns: the call reads the initialiser (Q23); no diagnostic is raised (the guide says it and `constant` is the form for a value `construct()` computes).
- A member of a struct type, an array of structs or a resizable array of structs: allowed. The guidelines' idiom (`private S m[] = {}` filled in `prelighting()`, read in `lighting()`) is a test.
- `displacement()` in a class that is bound as a `Surface` while a `Displacement` shader is also bound: both run in the displacement phase, the `Displacement` first (Q10).
- A displacement-only pass (the dicer's bound estimate and probe) runs `begin()` and `displacement()` and nothing else; whatever it wrote is discarded with the call. A `displacement()` that reads a member written by `prelighting()` reads that member's start-of-call value.
- A light class whose `light()` has no `illuminate`/`solar` block: `Cl` stays at its start value, as in a classic light (spec 059).
- `Ci` or `Oi` read or written as a global inside a class: an error that names the output parameter; `L`, `Cl` and `Ol` inside an `illuminance` loop of a surface method: unchanged, the loop's own.
- A class that is bound by a `Surface` statement but whose methods call `illuminance` in `begin()` or `construct()`: `illuminance` is valid in the surface-kind methods that run per point (`displacement`, `opacity`, `prelighting`, `lighting`, `postlighting`, `surface`) and refused elsewhere, as spec 059 refuses it outside surface and volume shaders.
- A class `Surface`, `Displacement` or `Bxdf`-slot shader given a `reference` parameter, or a class used as a `Pattern` node (spec 034): refused with `CODE_INCAPABLE` and nothing bound, as a light with a reference is today; networks of class shaders come with 046's shader values (Q13).
- A shader with 300 members or a large resizable member: the per-call copy costs time and memory; the plan measures it (SC-007).
- `-std=rsl1` on a class source: an ordinary parse error, as for a struct.
- An object compiled by this build and read by a build that predates it: an object with class entry points is `.rslo` 2.2.0 / `.slo` 2.4.0 with a `#!class` record (`.rslo`) and no plain `<name>` entry function (`.slo`); the older loader prints its newer-minor warning and then refuses it (measured: `.rslo` engine loader and inspection parser, "newer than the .rslo format 2.1.0 ..." then `syntax error`; `.slo` read from code: "Symbols not found"), so it never runs as a classic shader. An object with only compile-time constructs of this layer (member functions, `private`, inheritance, `::`, lowered to ordinary code) is 2.1.0 / 2.3.0 and runs there.
- A `.slo` and a `.rslo` of one class bound by name with `shaderformat` in either order: both load; a mixed scene of classic and class shaders works.
- A struct member function that calls itself, directly or through another: an error naming the cycle (functions cannot recurse in this compiler).
- `break` or `continue` with no enclosing `for`, `while` or light construct (`illuminance`, `illuminate`, `solar`): a compile error. Inside `illuminate` or `solar` with no loop around it, the statement is accepted and ends the block (FR-038); a `gather` body is not a construct for this purpose, so a `break` there with no `for` around it is the error. A `break` in a function body that has no loop of its own never leaves the caller's loop (functions are inlined: the existing rule is kept and tested, see the unverified points). A method body follows the same rules as a function body.
- `break` and `continue` under a varying condition in a `for`, `while`, `illuminance`: lanes that take it stop (or skip) and the others go on, in `.rslo` and `.slo` alike (the lane mask is the engine's own).
- A shader that uses no `break` or `continue` in a light construct is unaffected: none of the 138 shaders does (searched 2026-12-29), so no shipped byte moves for this fix.
- A derived struct in a struct array, in a resizable array, as a function formal, as a return value, as a class member: every form 044 allows for a struct works for a derived one.
- Comparing two derived values with `==`: member by member over base and derived parts, uniform when every member is, varying otherwise (044's S6).

## Requirements *(mandatory)*

### Functional Requirements

**Class definition**

- **FR-001**: The compiler MUST accept a shader written as `class NAME ( parameters ) { ... }` whose body holds member variable declarations, function definitions, method definitions (`public` before the return type), struct definitions and empty member statements. The parameters have the types and defaults of a classic shader's; a struct is not a parameter.
- **FR-002**: The kind of a class (surface, displacement, light, volume, imager) MUST follow from the pipeline methods it defines: any of `opacity`, `surface`, `prelighting`, `lighting`, `postlighting` makes it a surface; `light` a light; `volume` a volume shader; `imager` an imager; `displacement` alone a displacement shader (a class with `displacement` and a surface method is a surface). A class that mixes kinds MUST fail with one record naming both methods. `construct` and `begin` do not decide the kind. A class that defines no pipeline method is refused by name with a record that names spec 046 (Q6, settled).
- **FR-003**: Each pipeline method MUST have exactly the signature of its kind: `displacement(output point P; output normal N)`, with an optional third `output vector dPdtime`; `opacity(output color Oi)`; `surface(output color Ci, Oi)`; `prelighting`, `lighting` and `postlighting(output color Ci, Oi)`; `light(output vector L; output color Cl)`; `volume(output color Ci, Oi)`; `imager(output varying color Ci; output varying color Oi)`; `construct()` and `begin()` with no parameters and no value. Another signature is a compile error that names the expected one. A pipeline method MUST be `public`, appear once, and a class MUST NOT define `surface` together with any of `prelighting`, `lighting`, `postlighting`.
- **FR-004**: A member variable and a function without a keyword are private to the class; `private` says the same; `public` makes a member visible to other shaders (FR-014) and a method callable by them (spec 046). A class MAY define any number of private functions and user-defined public methods with any parameters and return type, including structs; a method or function of the class MAY call the others and read and write members and parameters by their bare names, with no `extern`. Optional (defaulted) method parameters are refused by name, planned for spec 046.
- **FR-005**: Inside a class, `Ci` and `Oi` are not globals: naming either outside the output parameters of the method that declares it MUST be a compile error that says so; the same holds for `L` and `Cl` in a `light` method. `L`, `Cl` and `Ol` inside an `illuminance`, `illuminate` or `solar` block are the block's, unchanged (spec 059). Every other global of the shader kind is readable as in a classic shader.
- **FR-006**: The compiler MUST check each construct against the kind at code generation, as spec 059 does: `illuminance` only in the per-point surface-kind and volume methods, `illuminate` and `solar` only in `light`, builtins by their shader-type masks.
- **FR-007**: `this->m` and `this->f(...)` inside a class MUST mean the bare member `m` and the bare call `f(...)`, with no indirection. `this` as a value (assigned, passed, compared) MUST be refused by name, planned for spec 046.

**Members**

- **FR-008**: A member variable MUST be declared with the usual variable syntax and one of the storage words `constant`, `uniform` or `varying` (an unqualified one follows the local-variable default of its type). Its type MAY be a basic type, a fixed array, a struct, an array of structs, a resizable array or a resizable array of structs (spec 044), with 044's limits (a resizable length is uniform, at most 4,096).
- **FR-009**: The state of a member MUST follow one rule. `constant` members are written once for an instance, by their initialisers and `construct()`, and are read-only afterwards (a later write is a compile error). Every shading call (a grid, a batch of ray hits, a light run, a volume step, an imager batch) starts from the instance's state at the end of `construct()`, except that every `uniform` and `varying` member that has an initialiser starts at that initialiser (Q23: a value `construct()` wrote to such a member is not seen by a call; the reset is the prologue of the class's first entry, the head of `begin()`), then runs `begin()` and the methods in order, and everything the call writes to a `uniform` or `varying` member is private to the call and gone at its end: a call never sees another call's writes, at any thread count. A `varying` member with no initialiser starts at zero, a string at `""`, a struct at its defaults, a resizable array empty. A member of a shared instance is therefore never a data race (Q4).
- **FR-010**: A member's initialiser MUST be a constant or a constant expression, as for a struct member (044 S3; a non-constant one is the error of diagnostics row D36); a member of a struct type takes its struct's defaults and giving it an initialiser where it is declared is an error (the limit Pixar states; assign it in `construct()` or `begin()`).
- **FR-011**: `construct()` MUST run exactly once per shader instance, after the binding statement's parameter values are set (not inside the bind-time init, which sees defaults only; a refused statement runs nothing) and before any batch exists; it MUST NOT read a `varying` member or a varying global and MUST NOT call `attribute()` (Q9); it MAY read parameters (at the statement's values or defaults: primitive variables are not bound yet), `option()`, `rendererinfo()` and the services a bind-time init may use today, and write `constant` and `uniform` members. It MUST run at shutter open and MUST NOT be re-run by the GitHub #285 refresh: a value it computes from a moving coordinate system is the shutter-open value, and FR-041 says what the engine tells the writer. `libRSLShade` MUST run it once at the first evaluation after the last `setParameters` of an instance, and again after a later `setParameters`. `begin()` MUST run once per shading call, before the first method of the call, with the globals of the call available (FR-013 says where).
- **FR-012**: A member MUST NOT be set by a RIB statement, by a primitive variable or by the `libRSLShade` host: only the parameters are. A name that a statement gives a value for and that is a member and not a parameter is the existing "unknown parameter" error, and a public member is read, never written, by another shader (FR-014).

**Pipeline**

- **FR-013**: In a shading call of a surface kind the engine MUST run `begin()`, then `displacement()`, then `opacity()`, then either `surface()` or `prelighting()`, `lighting()`, `postlighting()` (each only if defined), in that order, once each, with the point set, tags and derivatives the classic shader would have in the same place; the output parameters are the call's own `P`, `N`, `Oi` and `Ci` buffers with the initial values a classic shader has (`Ci` = `Cs`, `Oi` = `Os`, spec 054's cell shading, spec 058's ray types and spec 060's shadow rules unchanged). `begin()` runs immediately before the first entry of this class that runs in the call, so after a bound `Displacement` shader (Q10) and seeing its displaced `P` (Q21). A displacement-only pass runs `begin()` and `displacement()` only. A call that no method of the shader serves (a `displacement`-less class in the displacement phase, an `opacity`-less class) skips the stage with no effect. The order of `displacement` and `opacity` is Q2; whether the engine may skip, cache or run a method early is Q3 (this spec: it may not).
- **FR-013a**: A class that defines `diffuselighting` or `specularlighting` MUST be refused with one record that names the method and says `planned for spec 047`; the methods are never compiled as user methods (Q3, settled).
- **FR-014**: A `public` member of a basic type or a fixed array of one MUST be found by the existing message-passing builtins (`surface()`, `displacement()`, `atmosphere()`, `lightsource()`, and the services' `getMessage`) exactly as a parameter is, with the same type rules and the same refusals, and a name that no parameter or public member has is not found as today. A `public` struct, resizable or array-of-struct member MUST be a compile error (they have no message-passing form until 046). The value read is the member's value in the call that is running at the time of the read (Q7).
- **FR-015**: A class light MUST be run wherever the engine runs a classic light: the illuminance loops, `ambient()`, `diffuse()`, `specular()`, `phong()`, photon emission, the light service's classic adapter (spec 041), `AreaLightSource` (spec 057) and `libRSLShade`'s scenes where the host offers one; `construct()` runs at the binding, `begin()` and `light()` once per light run, a member is private to the run, and `__nondiffuse`, `__nonspecular` and `__category` (as parameters) behave as in a classic light.
- **FR-016**: A class volume shader MUST run in the three volume roles (`Atmosphere`, `Interior`, `Exterior`) at the places a classic volume shader runs (spec 056's segment step, spec 059's `illuminance` in volume shaders); a class imager MUST run where a classic imager runs.
- **FR-017**: A class surface MUST stay closure-incapable: under `closuremode` (spec 035), `Integrator "direct"` and its `surfacefallback` token (spec 042) it takes the cell a classic `Surface` takes, with no change of any rule, and the byte oracle's closure scenes do not move. Every shipped RSL 1 surface behaves as before.

- **FR-017a**: A class shader MUST NOT take a `reference` parameter and MUST NOT be bound by `Pattern` (a `CODE_INCAPABLE` refusal that binds, defines and keys nothing, spec 034's rules for a statement that cannot take a reference); networks of class shaders wait for spec 046 (Q13).

**Structs: member functions, privacy, inheritance, scope (moved from spec 044)**

- **FR-018**: A struct definition MAY declare member functions after its data members. Inside one, the members are in scope by their bare names and `this` is the struct (type `output T`), so a member function can change the struct it is called on. A call is `v->f(args)`, resolved at compile time (never virtual) and inlinable; the call target MUST be a variable or a variable's member or element; on a function result or a constructor value it is an error. A member function MAY return a struct, take structs, take a struct array and return a value; it MUST NOT call itself, directly or through another (an error naming the cycle).
- **FR-019**: `this` MUST be accepted inside a struct member function as a value (passed to another function, returned, assigned, compared with `==`); the refusal record that names `this` is retired for it.
- **FR-020**: `private` before a struct data member or member function MUST make it visible only to the member functions of the struct that declares it (not to a derived struct, not to the class that contains the struct, not to a free function). A use from outside is a compile error that names the member and the struct (Q8). A private and a public member function MAY share a name when their parameter lists differ; an error arises only when the call resolves to the private one.
- **FR-021**: A struct definition MAY stand inside a class body; its name is then visible to the class's members, functions and methods and not outside; the 044 rules for definitions in a function body (scope, identical repeats, the optional semicolon) apply. A struct is still not a shader parameter, a `public` member, or an optional method parameter.
- **FR-022**: A struct definition MAY name one or more base structs, `struct D : B1, B2 { ... }`. A derived struct has the members of its bases first, in the order listed, then its own; a derived member hides a base member of one name; an unqualified name that two bases both define and the derived struct does not hide is an error that names both (Q8); a base MUST be defined before it is used and appear once in the whole ancestry of a struct (a diamond is an error, Q8).
- **FR-023**: `B::m` and `v->B::m` MUST reach the member `m` of base `B`; `v->B::f(args)` its member function; `v->B` the base part of `v` as a value of type `B` (assignable, comparable, passable); `::f(args)` calls the global function `f` and not a member function of the same name. A derived value is NOT converted to a base type implicitly in an assignment, an argument or a return: only `v->B` gives the base part (Q8). `::` anywhere else is an error.
- **FR-024**: A derived struct's constructor `D("m", v, ...)` MUST accept the names of base members as bare names (`"m"`), as qualified names (`"B::m"`) and the whole base as one value (`"B", B(...)`); a bare name that two bases define is the same error as FR-022. Assignment, `==` and `!=` of derived values act on every member of every base, as 044's rules do for a struct; layers of 044 (arrays, resizable arrays, formals, returns, `output` write-back through a member) accept derived and member-function structs unchanged.

**Compiler, formats and tools**

- **FR-025**: The compiler MUST accept every construct of this spec in `.rslo` and in `.slo` (`oshader --jit`), at the RSL 2.0 level, detected by `auto` and forced by `-std=rsl2`; `-std=rsl1` leaves them ordinary parse errors. An object with several entry points (the init, `construct`, `begin` and each method) MUST be a format that records them. The language marker is `1.0` (the object stays within RISpec 3.2) or `2.0` (RISpec 3.3 or any RSL 2 extension) and nothing else: a class object is `2.0`, as is any object that uses a construct of layer 1 or 2, and as is an object that uses a plain `break` or `continue` inside `illuminance`, `illuminate` or `solar` (FR-037, FR-038: an extension of RISpec 3.2, so an older renderer must not take it for plain RSL; Q26); an object that uses none of these stays `1.0`; loaders read both values as one language, and `1.0` and a missing marker alike. The node that carries the marker in a `.slo` is `openrender.shader.format`. An object that uses only the compile-time constructs of this layer is `.rslo` 2.1.0 / `.slo` 2.3.0, like every other new object. An object with class entry points is `.rslo` 2.2.0 / `.slo` 2.4.0 (Q16, answered): the `.rslo` carries a `#!class` record, the `.slo` a class node and no plain `<name>` entry function, so an older loader warns and then fails through the records (FR-026). The loaders of this spec read 2.1/2.3 and 2.2/2.4; a class record in an object of a minor below 2.2 / 2.4, and a minor 2.2 / 2.4 object that has no class record where one is required, are refused with one text each.
- **FR-026**: The `.rslo` and `.slo` loaders, the inspection parser, `libRSLInfo`'s metadata readers and `libRSLShade` MUST read an object of this layer and refuse one that is malformed, with one text each (as 044's five refusals and #497's rewording). A loader that predates the layer MUST NOT run a class object as a classic shader. A marker cannot do it (a class object is "2.0") and a newer minor only warns (measured), so the refusal rests on two side effects of the loaders as they stand, which the maintainer accepted (Q16, option C): the `.rslo` grammar does not accept a `#!class` line, and a `.slo` loader's bind fails on a module with no plain `<name>` function. Because nothing writes those down as a rule, a test MUST pin each on the loaders as they stand, by a fixture object with the class record and the newer minor (not by an older binary): the `.rslo` engine loader, the inspection parser (`sloinfo`) and, with the JIT, the `.slo` loader each refuse it, the shader is not found, and a render with a classic shader of the same name in another format never runs the class object. The pin includes the warning that precedes the refusal. The fixtures live in two parts (Q17, answered): before any loader change they run against the unchanged loaders and their output is recorded as the evidence for option C; once the loaders learn `#!class` they stay as the standing rule that protects the next minor step: an unknown `#!` word is still a syntax error, a class record or node in an object below 2.2 / 2.4 is refused, a non-class `.slo` with no plain `<name>` function still fails to bind, and a class object never replaces a classic shader of the same name. A change to the `.rslo` grammar or the `.slo` lookup that would accept those fixtures MUST fail that test.
- **FR-027**: The compiler API MUST step to the next MINOR version after 1.2.0 (the capabilities row names format 2.2 / 2.4 for class objects) with a row in its table; `OrRslcCapabilities::rsl2Layers` MUST report layer 2 (bit 1) beside layer 1. The seven refusals that name spec 045 MUST be removed from the detector, the compile and the library, and a scan for the phrase `planned for spec 045` (added to `Rsl2_NoInterimRefusals`' marks, with the marks of any interim refusal an implement phase of this spec uses) MUST find none in `src/libshader`, while the refusals that name 046 and 047 stay as a permanent kind.
- **FR-028**: `ShaderMetadata` and the readers (`sloinfo`, `sloinfo --json`, `rsloinfo`) MUST report a class object's kind, its pipeline and user methods and its public members (name, type, storage); for a classic shader every output is unchanged (`Sloinfo_Output137`, `ShaderMetadata_Shipped`); the sloinfo schema (spec 067) steps its version if its shape does.
- **FR-029**: Every error and refusal of the layer MUST be a record with its category, file and line, in the compile result and on `oshader`'s stderr, and no malformed source may end the process (`Compiler_NoExitCorpus`).
- **FR-030**: `libRSLShade` MUST load and evaluate a class surface, displacement and light object through the same engine pipeline (FR-013, FR-015) and report a class shader of a kind it does not run (a volume or an imager: the library offers neither, `OR_RSLS_FEATURE_VOLUME` is a reserved feature) with one record that names the reserved feature (Q25); `RSLShade.h` gains no function and no type; the engine changes the library needs (spec 052's rules) are named by the plan.

**Constraints that hold for the whole layer**

- **FR-031**: Every image, file, key and hash of a scene that uses no class shader, no struct member function and no plain `break` or `continue` in a light construct MUST equal the starting tree's, on macOS and Linux (the byte oracle), and the 138 shaders' objects MUST be byte-identical in both formats. "The starting tree" is master with the #405 PR merged, which stamps every new object `1.0` or `2.0`; this spec adds no stamp of its own to an object that uses no construct of its layer.
- **FR-032**: A render of a scene that uses class shaders MUST be identical at any thread count and under `-P:N`: the draws of `random()` and the other stochastic builtins are keyed as for a classic shader (the call-site ordinals of spec 039 are assigned per method in a fixed order), and no call reads another call's state.
- **FR-033**: The layer MUST add no allowlist line to `tests/architecture/allowlist.txt`, no domain-edge, and no `CRenderer::` reference to Shading; Shading reaches the renderer only through the services, with no step of `kRendererServicesVersion` unless the plan finds a member that needs one (then a MINOR step with its history entry).
- **FR-034**: No test threshold may be widened, no test disabled and no reference re-captured to make a result green; a reference that must move is shown to the maintainer first, with the reason.
- **FR-035**: The docs MUST carry a guide of the layer in `DEVNOTES_DETAILS/` (the rules, the formats, the limits, the follow-ups) read by a `*_DocPaths` check against the code and a constraints file in `docs/constraints/`, with a mutation run that must fail; the entry in `DEVNOTES.md`, the gotchas of `CLAUDE.md` that 044 wrote (51 and 60 name the refusals and the marker) and `RSL2_LAYER1.md`'s follow-up section are updated by the spec's own commits.

**Break and continue in the light constructs, and the construct warning (User Story 9, Q15, Q18)**

- **FR-036** (Q15, answered): In `break [n]` and `continue [n]`, the level `n` MUST count `for` and `while` loops only (RISpec 3.2 section 13.2, the 3.3 drafts the same); `illuminance`, `illuminate`, `solar` and `gather` MUST NOT be a level for the number `n`. The compiler's loop frame for `illuminance` and `leavesLoopUnderVarying`'s count of it are the places that change.
- **FR-037** (Q15 (a), answered): A `break` or `continue` with no number whose innermost enclosing loop or light construct is an `illuminance` MUST act on that construct for the current light: `continue` skips the rest of the body for this light and goes on to the next light, `break` ends the loop over the lights, and neither touches an enclosing `for` or `while`. A lane that takes it is masked off for the rest of the body and no other lane is, with a varying or a uniform condition. The result MUST be the same in `.rslo` and in `.slo` and equal to the hand-computed pairs of User Story 9. This is openRender's extension: neither RISpec edition says what these statements do in an `illuminance`, so an object that uses one carries the language marker "2.0" (FR-025, Q26).
- **FR-038** (Q15 (b), answered): A `break` or `continue` inside `illuminate` or `solar` (with or without an enclosing `for`) MUST end the block at that statement and keep the light sample made so far (`L` and `Cl` as they are then); it MUST NOT drop the sample and MUST NOT leave an enclosing loop. In `.rslo` and `.slo` alike. An object that uses one carries the language marker "2.0" (FR-025, Q26).
- **FR-039** (Q15 (c), answered): A `break n` or `continue n` whose level would leave an `illuminance`, `illuminate` or `solar` (the `for` or `while` it names lies outside the construct) MUST be a compile error that names the construct, RISpec 3.2 section 13.2 (which counts `for` and `while` only and defines nothing for the light constructs; the 3.3 drafts do not either) and the line, one per statement, in both formats; it MUST NOT compile to a shader that is nullified at run time (the `.rslo` behaviour #444 reported) or refused by the emitter (the `.slo` one). A level beyond the enclosing `for` and `while` loops stays the error it is. If a later edition of the specification defines the case, this requirement is replaced by that definition.
- **FR-040**: `gather` MUST stay a non-loop for `break` and `continue`: no loop frame, the level not counted, a plain `break` or `continue` in its body acting on the enclosing `for` or `while` as today (a = 1 and a = 3 of the measured case), and tests with rays that hit MUST pin the runtime behaviour in both formats beside the existing ones with rays that miss. A shader that uses no `break` and no `continue` inside a light construct MUST compile to the same bytes as before the fix (FR-031).
- **FR-041** (Q18, answered): When any lookup made while `construct()` runs answers a moving coordinate system (the detection that marks a parameter default as moving, `BindTimeScope::sawMovingSystem`), the engine MUST issue exactly one warning per shader instance's shader, category `CODE_CONSISTENCY`, with the text of diagnostics row D34, in the renderer and as a record in `libRSLShade`; it MUST NOT re-run `construct()` and MUST NOT change any value. No warning is issued for a scene whose spaces do not move, and none for `begin()` or a method.

### Key Entities

- **Class shader**: a shader written as `class`; has parameters, members, functions, methods and exactly one kind. One instance per binding statement.
- **Pipeline method**: a method the renderer calls, named by the kind (`displacement`, `opacity`, `surface`, `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager`) plus `construct()` and `begin()`.
- **User method / private function**: other code of the class, callable by the class's own code.
- **Member variable**: persistent state of a class, `constant`, `uniform` or `varying`, `public` or private.
- **Shading call**: one grid, ray-hit batch, light run, volume step or imager batch; the unit that owns a call's member state.
- **Instance state**: a class instance's members as `construct()` left them; read-only to every call.
- **Struct member function**: a function defined inside a struct, with `this`.
- **Base struct and derived struct**: structs related by `struct D : B`; the members of a derived struct are its bases' then its own.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: All 138 shaders compile to byte-identical `.rslo` and `.slo` objects, and the byte oracle (every scene, macOS and Linux) shows zero differing image, file or hash against the starting tree.
- **SC-010**: Every case of User Story 9 and of the bug-fix session's full #444 case list (when it arrives, each as one probe) gives its hand-computed pair under `.rslo` and under `.slo`, at one thread and at four, with no threshold and no test changed, and a mutation that makes the compiler count `illuminance` as a loop level again turns the level probes red.
- **SC-002**: At least eight class twins of shipped shaders, covering a surface, a light, a displacement, a volume and an imager, render images equal to their classic originals under `.rslo` and under `.slo`: byte-identical where the twin compiles to the same arithmetic, and where an optimisation or the JIT's contraction of a multiply-add moves a bit, the difference is shown to the maintainer with its cause before the twin is accepted (a twin that draws with `random()` is compared by the existing parity metric at its existing threshold, none widened).
- **SC-003**: Every class probe (one per pipeline method, one per member storage, one per kind, and the layer-1 types as members) agrees with its hand-computed value on reyes, zbuffer and raytrace, and the `.rslo` and `.slo` renders agree with each other, on both platforms; zero parity failures.
- **SC-004**: Every class scene of the spec's sweep entries (at least 24, in the style of 044's) renders identically at `-t:1`, `-t:4` and under `-P:2`, and joins `-L '^determinism-sweep$'`.
- **SC-005**: The examples of Pixar's class-shader notes that do not need co-shaders (a class with `displacement` and `surface` sharing a member, constant and uniform members with `construct()` and `begin()` as in the member-lifetime note, a caching spot light, a struct with member functions inside a class) are rewritten by hand, compile in both formats and render as their hand-derived expectation says.
- **SC-006**: Every rule of FR-018 to FR-024 has a probe with a hand-computed value, and every error and refusal row of the plan's diagnostics contract has a malformed source that gives its record and its line; zero malformed sources end the process.
- **SC-007**: Memory is bounded: the peak zone memory after six frames of a shader that grows a resizable member in every call equals the one after the first, and a class with a 4,096-element resizable member, and a class with 300 members, stay within the figures that the memory and cost measurements of phase 5 record in `validation.md` (as 044's limit table does; the test fails when a later change exceeds the recorded figure, none is invented before the measurement).
- **SC-008**: `ctest --test-dir build -L architecture` passes with the allowlist, residual and metrics files unchanged; no test is disabled and no threshold widened (checked by the diff).
- **SC-009**: A shader author can find the rules of every construct of this layer, each refusal that names a later spec, and the follow-up issues in one guide, and the doc-path check fails on a mutated copy of every fact it compares.

## Assumptions

- The interpreter is built first and the JIT second (issue #84); the plan phases it so the interpreter's probes pass before the JIT starts, and the whole layer is one spec.
- A class's kind comes from its methods; no new keyword names the kind. `class`, `public`, `private` and `this` are keywords at the RSL 2.0 level only, as `struct` is, and the RSL 1 level is unchanged. `constant` is a storage word only inside a class body (Q12): the shipped `shaders/constant.sl` is `surface constant()`, so a global keyword would break `-std=rsl2` on a shipped shader and the promise of User Story 2. A search of `shaders/` and `tests/shaders/probes/` (2026-12-28) found no other use of these five words as an identifier, only in comments.
- The object format records several entry points; whether that is one file or a section list is the plan's. The decision follows the #405 PR's rule (every new object `.rslo` 2.1.0 / `.slo` 2.3.0, marker `1.0` or `2.0`, a class object `2.0`); how an older loader refuses a class object is Q16 (answered: a minor step, `.rslo` 2.2.0 / `.slo` 2.4.0, with a `#!class` record and no plain `<name>` entry function), and the plan fixes the records. The bytes of the 138 shaders do not move.
- The state a call starts from (FR-009) is made at the call, not shared; the plan measures its cost, and a class with many or large members pays for them at each call. Pixar's warning that a value kept in a `uniform` member between calls is not to be relied on is what makes this a permitted choice.
- A class's instance is made, and `construct()` run, when the binding statement is processed, on the thread that reads the RIB, before the frame; an `Option` set later is not seen by it (as a bind-time parameter default is not).
- Class shaders run unchanged in the photon pass, the direct integrator's light sampling, the light service and `libRSLShade`, because they reach a light or a surface through the same instance interface; the plan checks each path by test and reports one that needs an engine change.
- Struct features keep spec 044's decisions (S1 to S13): `->` selection, uniform unless `varying`, constant defaults, define-before-use, no struct parameter. Where Pixar is silent, FR-018 to FR-024 and Q8 are openRender's choices.
- The test shaders live in this spec's suite (`tests/rsl2/`), never in `shaders/` or `tests/shaders/probes/`, so the 138-shader checks do not move; any change to the shipped library is out of scope.
- A struct passed to `libRSLShade`, to message passing or in a shadeop prototype stays refused (044's S10); the same limit holds for a class member.
- Spec 046 depends on this spec (#85): everything it needs from the compiler (a `shader`-typed value, `->` on one, the call machinery, the handle table of spec 034) is designed there, and 045 leaves room by refusing, not by approximating.

## Open questions

Q1 to Q15 were answered on 2026-12-29 (see Clarifications); their rows stay as the record. Q16 was answered on 2026-12-29 (option C). The plan stage raised five design questions, Q17 to Q21 (the lifetime of FR-026's pin, `construct()` and the #285 refresh, when `construct()` runs, the displacement-stage flag, where `begin()` runs); the maintainer answered all five on 2026-12-30 (Clarifications) and their text is in `research.md`. The analyze stage raised Q23 to Q27 (answered 2026-12-30) and Q28 (the wording of D36, answered 2026-12-30: approved as recommended).

| Id | Question | Recommended answer | Where |
|---|---|---|---|
| Q1 (answered) | The five struct features (member functions and `this`, inheritance, scope resolution, `private`, struct definitions inside a class) are as large as the class layer. Keep them in 045 as one spec, or split inheritance and scope resolution into a spec of their own? The maintainer put them here on 2026-12-21. | Keep one spec, in priority tiers (class shaders P1, member functions and privacy P2, inheritance P3), with the tiers as separate implement phases; split only if the plan estimates more than the 044 phase count. | US5, US6, FR-018 to FR-024 |
| Q6 (answered) | What moves to 046? (a) a class with only user methods (a co-shader); (b) optional method parameters; (c) `this` as a value, `caller`, `surface` and `light` as shader objects, `shader` values and `->` on them. | (a) refused with a record naming 046 (nothing can call it before 046, so a compiled one cannot be tested); (b) and (c) refused by name, 046. `this->m` and `this->f()` inside the class compile. | FR-002, FR-004, FR-007 |
| Q3 (answered) | The pipeline: may the engine skip, cache or reorder methods the way PRMan does (early `opacity`, cached `diffuselighting`, `__computesOpacity`)? What about `diffuselighting` and `specularlighting` (PRMan 16; the issue does not list them; spec 047 is the physically plausible layer)? | Every method the shader defines runs, in order, at every shading; no skipping, caching or early run (a later performance spec may add them); `__computesOpacity` is an ordinary parameter. `diffuselighting` and `specularlighting` are refused by name, planned for spec 047. | FR-013, "What the sources say" |
| Q2 | Pixar's own notes order `displacement` and `opacity` differently. | `begin, displacement, opacity, prelighting/lighting/postlighting` (issue #84's order and the *Shading Guidelines*): the opacity then sees the displaced point. | FR-013 |
| Q4 | Member lifetime: Pixar lets a `uniform` member keep its value between calls and warns not to rely on it. | Each call starts from the post-`construct()` state and its writes are private to it (FR-009): deterministic, thread-safe, and compatible with Pixar's examples. | FR-009 |
| Q5 | Kind from methods; a surface class with `displacement` and a surface method is a `Surface`; bound by `Displacement` it is a wrong-type error. | As written. | FR-002 |
| Q7 | Public members and message passing: existing builtins read a public member of a basic type like a parameter; `getvar`, `->`, `hasmethod` wait for 046. | As written; a public struct or resizable member is an error. | FR-014 |
| Q8 | Inheritance and privacy points Pixar leaves open: diamond (a base twice); an unqualified name two bases define; derived to base conversion; where `private` is visible. | Diamond is an error; an ambiguous name is an error that names both; no implicit conversion (only `v->B`); `private` is visible to the declaring struct's member functions only (not derived structs, not the enclosing class). | FR-020, FR-022, FR-023 |
| Q9 | `attribute()` in `construct()` (Pixar specialises the instance per primitive's attributes). | Refused with a record that names `begin()`; an instance is made per statement and cannot be specialised per primitive. `option()` and `rendererinfo()` are allowed. | FR-011 |
| Q10 | A class `Surface` with a `displacement` method, and a `Displacement` shader also bound. | Both run in the displacement phase, the `Displacement` shader first, the class method second on its `P` and `N`. | Edge cases |
| Q11 | `Ci` and `Oi` are not globals in a class (the 3.3 draft) while `L`/`Cl`/`Ol` inside blocks stay the block's; a class `transformation` shader is not offered. | As written. | FR-003, FR-005 |
| Q12 | Issue #84 lists only the surface pipeline. This spec also makes the `light`, `volume` and `imager` methods (and the displacement-only class) part of the layer, which reaches the light service, photon emission, `AreaLightSource`, the ambient runners, the volume step and `libRSLShade` (US4, FR-015, FR-016, FR-030). And `constant` as a storage word. | Keep all five kinds: each is one method on the instance interface the engine already calls, a light class is what spec 046's `getlights` needs, and splitting would leave 046 to reopen the compiler. If the plan finds a path that needs an engine change (the photon pass, the light service), that path becomes its own phase and may be cut to a follow-up. `constant` is a storage word inside a class body only. | US4, FR-015, FR-016, FR-030 |
| Q13 | Class shaders and spec 034's `Pattern` networks (a class with `reference` parameters, or a class as a node): when would the nodes run relative to `begin()` and the displacement phase? | Refuse both in 045 (FR-017a); 046 designs them with shader values. | FR-017a |
| Q14 | Small defaults written into requirements: an unqualified member takes the local-variable default of its type (FR-008); no member is set by a RIB statement (FR-012); `construct()` runs at the binding statement and does not see an `Option` set later; `begin()` and `light()` run once per light run, which for a bound area light (spec 057) is once per sample, each from the post-`construct()` state (FR-015). | Accept as written. | FR-008, FR-012, FR-015 |
| Q15 (answered) | `break` and `continue` in the light constructs (User Story 9): (a) a plain `break` or `continue` in `illuminance`; (b) in `illuminate` and `solar`; (c) a `break n` or `continue n` that has to leave a light construct. | (a) acts on the construct: `continue` goes to the next light, `break` ends the loop over the lights, never an enclosing `for`; (b) either ends the block and keeps the sample; (c) RISpec 3.2 and the 3.3 drafts do not define it (see "What RISpec 3.2 and the 3.3 drafts say about `break` and `continue`"), so a compile error that names section 13.2 and counts `for` and `while` only. All three accepted by the maintainer on 2026-12-29; the bug-fix session's full case list is in "Measured starting point" and User Story 9. | US9, FR-036 to FR-040 |
| Q16 (answered) | How does a renderer that predates this spec avoid running a class object as a classic shader? | **Answered 2026-12-29: option C.** A minor step plus the records: class entry points make the object `.rslo` 2.2.0 / `.slo` 2.4.0, marker "2.0", a `#!class` record in the `.rslo`, a class node in the `.slo` and no plain `<name>` entry function. An old loader warns, then fails (measured combined case on the `.rslo` loaders: warning, then `syntax error`). Everything else stays 2.1.0 / 2.3.0. Options A (a major step) and B (no step) were not chosen. The two side effects are pinned by FR-026's tests. | FR-025 to FR-027 |
| Q17 (answered) | How long do FR-026's loader fixtures last? | **Answered 2026-12-30: both parts.** Phase 1 against the unchanged loaders (evidence for option C), phase 5 onward as the standing rule. | FR-026 |
| Q18 (answered) | Does `construct()` re-run with the #285 refresh? | **Answered 2026-12-30: no.** Once, at shutter open, plus one `CODE_CONSISTENCY` warning per shader when its lookups answer a moving system (research R21). | FR-011, FR-041 |
| Q19 (answered) | When does `construct()` run? | **Answered 2026-12-30: after the statement's parameters are set**; in `libRSLShade` at the first evaluation after the last `setParameters`. | FR-011 |
| Q20 (answered) | How does Graphics State learn that a class surface displaces? | **Answered 2026-12-30:** one hook member and a derived flag (research R6). | plan |
| Q21 (answered) | Where does `begin()` run relative to a bound `Displacement`? | **Answered 2026-12-30:** just before the class's own first stage, after the `Displacement`. | FR-013 |
| Q23 (answered) | What does a member with an initialiser hold when a call starts, if `construct()` assigned it? | **Answered 2026-12-30:** the initialiser; `construct()` matters for members with no initialiser and for `constant` ones. | FR-009 |
| Q24 (answered) | May a resizable member keep data from `construct()`? | **Answered 2026-12-30:** no: emptied with one warning (D33). | edge cases, D33 |
| Q25 (answered) | Does `libRSLShade` evaluate a class volume? | **Answered 2026-12-30:** no; surface, displacement and light; a volume or imager gets one record naming the reserved feature. | FR-030 |
| Q26 (answered) | Marker of an object with a plain `break` or `continue` in a light construct? | **Answered 2026-12-30:** "2.0" (an extension); an object without one stays "1.0". | FR-025 |
| Q27 (answered) | The 5a/5b cut. | **Answered 2026-12-30:** 5a is the engine complete, 5b the evidence. | tasks.md |
| Q28 (answered) | The wording of D36 (a class member initialiser that is not a constant). | **Answered 2026-12-30: approved** as recommended, the member form of 044's struct text: `the initialiser of member "%s" must be a constant`. | FR-010, diagnostics D36 |

## Dependencies and related issues

- **#83 / spec 044** (merged): the struct type object, the lowering, `->`, resizable arrays, the format minor and marker, compiler API 1.1.0, the `env.memory` seam for array storage (a class member that outlives one execution needs another source of memory; the plan decides), `RSL2_LAYER1.md`, gotchas 51 and 60.
- **#85 / spec 046** (co-shaders) depends on this spec. **#42 / spec 036** (closures) depends on this and spec 046 for the class form of closure shaders. **Spec 047** (physically plausible shading) takes `diffuselighting`, `specularlighting` and the integrator methods.
- **Merged on master before this spec's plan, read as the starting point:** **#405 and #408** (PR #497, `79012a05`: whole-array copy and compare at RSL 1, the marker "1.0" or "2.0", every new object `.rslo` 2.1.0 / `.slo` 2.3.0, compiler API 1.2.0, `sloinfo --json` 1.1.0); **#444** (PR #495: `break N` and `continue N` past an `illuminance` are a compile error; this spec's User Story 9 builds on it and adds the plain `break` and `continue` rules); **#407** (`CElementActual::begin`'s RSL 2.0 gate dropped for user-function calls, which FR-004's member calls and parameters rely on); **#121** (an `op_<name>_param_v2` for array destinations, which FR-014's public array members read through).
- **Merged on master after the plan (2026-12-30), read as the starting point:** **#499** (PR #514: a whole array used where one value is expected is a compile error at both levels, so a class member or a struct member function that passes, returns or combines a whole array follows those rules: `b = a`, `a == b`, `a != b` and an array to an array formal only; 044's `contracts/language.md` section 6 says so since that PR) and **#121** (PR #507). **#503** (PR #519) is open.
- **Open, fixed by the bug-fix session before implement; 045 reads master as it is then:** **#490** (`ambient()` after a `Pattern` node); **#503** (an array element as a builtin's output operand is refused at RSL 1: `fresnel`, `setcomp`); **#504** (`attribute()`, `option()` and the message builtins accept a stored value smaller than the destination and return 1) and **#505** (`surface()` and `displacement()` copy only element 0 of a `float[n]` parameter into a `float[n]` destination). #504 and #505 overlap FR-014: a public array member is read through the same message builtins, so a class probe that reads a member array depends on their fixes; until they land the plan keeps such a probe on the path the fix leaves correct.
- Filed and open from 044, untouched here: #406 to #411 and #415. Short-circuit `&&` and `||`, nested returns and parameters without `extern` have no issue; the second and third of those are partly settled for a class's own members and parameters by FR-004.
- `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`: FR-014 reads public members through the services' existing `getMessage` path (the eight builtins of DB-018 already ask the services), so it adds no `CAttributes` read and no services member; DB-018's open part (group-layer messages, `setmessage`) is not touched. The plan rechecks that no new include or link edge appears (FR-033).
- Specs 034 (`Pattern` and `reference`: a class shader is not a node in 045; node classes are 046 with shader values), 035 and 042 (closures and the direct integrator: FR-017), 041 and 057 (lights: FR-015), 056 and 059 (volumes and light globals: FR-016), 052 (`libRSLShade`: FR-030).

## Out of scope

- Co-shaders: the `Shader` statement, `getshader`, `getshaders`, `getlight`, `getlights`, `getvar`, `hasmethod`, `->` on shader values, `shader` as a type or parameter, `caller`, calls across shaders, optional method parameters (spec 046).
- `diffuselighting`, `specularlighting`, the plausible integrator methods and stdrsl-style libraries (spec 047); closure-capable shaders and `closure color` (spec 036).
- Partial or early pipelines: running `opacity` before shading, caching `diffuselighting`, `__computesOpacity` and the pipeline-skipping rules.
- A `transformation` class, structs in plug-ins (#415), struct-typed shader parameters or message passing of structs, layout checks between separately compiled shaders (spec 046, #85).
- Removing the compile lock, a parser rewrite, short-circuit operators, nested returns.
- Any change to the shipped `shaders/` library; new RIB statements; any change to a classic shader's behaviour.

## Likely overlap with specs 064 and 073 and with the bug-fix session

- **Spec 064 (hider host interface)** works in `src/ri/hiders/` and the transport domain; 045 reads the hider interfaces and changes none. Shared files: `DEVNOTES.md`, `CLAUDE.md`, `NEWS.md`, the sweep and test CMake lists.
- **Spec 073 (binary RIB)** works in the RIB reader and writer (`src/ri/parse`, `ribOut`); 045 adds no RIB statement. The same shared documents.
- **The bug-fix session** edits `rslo.y`, `expression.cpp`, the IR passes and `shading.cpp` for RSL bugs (#405, #490 and others); 045 changes the same files. Merge master into the branch when a fix lands, and re-measure the starting point.

## Sources and unverified points

- Read for this spec: issue #84 and its comment; #85 and #42 (scope boundaries); `DEVNOTES_DETAILS/RSL2_LAYER1.md` and `RSL2_STRUCTS.md`; `specs/044-rsl2-structs-arrays/spec.md`; CLAUDE.md; the pipeline code listed in "Measured starting point"; Pixar's *Shader Objects and Co-shaders*, *About Shaders and Functions* (class section), the *RSL 2.0 Shading Guidelines* (pipeline and member sections), the *Pipeline Methods* note, the *Imager Shaders* note (the `imager` method), the RSL Update Guide and release notes (class entries), and RISpec 3.3 draft section 14.
- Not read: the rest of the PRMan 20 application notes that show class shaders (the physically plausible and re-rendering notes), which are spec 047's sources.
- Unverified: how `Interior` and `Exterior` volume statements bind a shader's `volume` method in PRMan (the draft says only that those three statements may define it); whether PRMan runs both a `Displacement` shader and a surface class's `displacement` method (Q10 is openRender's choice); the exact PRMan rule for the initial value of an unqualified member's storage (FR-008 takes the local-variable default); whether function overloading in this compiler covers member functions (the plan checks `rslo.y`'s function lookup).
- Pixar's text is not in this repository outside the unpublished documentation drafts; nothing in this spec is copied from it.
