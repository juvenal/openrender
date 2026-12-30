# Implementation Plan: RSL 2.0 Layer 2, Class Shaders and the Shading Pipeline

**Branch**: `045-rsl2-class-shaders` | **Date**: 2026-12-29 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/045-rsl2-class-shaders/spec.md` (GitHub #84), with the maintainer's answers Q1 to Q16 (Q16 on 2026-12-29: option C, a minor step plus
records) and a static reading of the source (below). No build, test or render was run at this stage.

**Where the facts come from.** The worktree is at master `fb1dc405`, which does not hold #497 (#405 and #408), #495 (#444), #439, #326, #407, #489, #490 or #289. This plan reads the
compiler and the loaders from the main checkout at master `8c0b9a0e`, which does; every line number below is "master `8c0b9a0e`" and is **re-measured in phase 1**. The plan does not
depend on the coordinator's later merge of master into the branch, and no task waits for or performs a merge. Phase 1 has one task that checks the starting facts and stops when one
is missing: `#!format 1.0|2.0` is written, every new object is `.rslo` 2.1.0 / `.slo` 2.3.0, the compiler API is 1.2.0, and the #444 and #439 behaviour of `break` and `continue`
is in place.

**Update, 2026-12-30.** The maintainer approved the plan and answered Q17 to Q21 (the plan records them in `research.md` and in spec Clarifications). Master has moved since the plan was
read: #499 (PR #514, a whole array is never a single value, at both levels; it changes 044's `contracts/language.md` section 6) and #121 are merged, #503 (PR #519) is open. Nothing in the
plan depends on them; phase 1 re-measures the starting facts on the tree the maintainer merges into the branch, and `contracts/language.md` carries the #499 rules.

## Summary

A class shader is one object with one variable table and several named code entries. Everything else follows from that.

- **One object, many entries.** The IR gets a list of named entries beside the init section (research R1). A classic shader has the init and one code entry and is emitted exactly as
  today (SC-001). A class has the init (parameter defaults, member initialisers and `construct()`) and one entry per pipeline method it defines.
- **Members are hidden parameters.** A member is a `CVariable` of the instance's variable list with a flag that keeps it out of `setParameters`, `usedParameters`, `sloinfo`'s
  parameter list and the RIB. It rides the machinery that already copies a parameter's default into each call's locals, so "a call starts from the state after `construct()` and its
  writes are private" is the existing per-call `prepare()` (R3). `public` members are found by `getParameter` after the parameters, so message passing needs no services step (R7).
- **Methods are inlined into entries.** Each pipeline method becomes one entry by the front end calling it as a synthetic statement with the call's own globals as the output actuals
  (R2). `this->m` and `this->f()` are the bare name. No call instruction, no frame, no new opcode.
- **The engine drives the stages.** `shade()` runs `begin`, then the displacement stage, then the opacity and surface stages, each an entry of the instance's table, in one locals
  buffer, with the point set and tags of the classic shader in the same place (R5). Nothing is skipped, cached or run early (Q2, Q10).
- **Formats by option C.** A class object is `.rslo` 2.2.0 / `.slo` 2.4.0, marker "2.0", with a `#!class` record (`.rslo`) or a class node and no plain `<name>` function (`.slo`).
  Every other object, struct member functions, `private`, inheritance and `::` included, stays 2.1.0 / 2.3.0 (R9, R10). The refusal on older loaders rests on two measured side effects,
  which tests pin (R11, and a question about their lifetime).
- **Break and continue first.** User Story 9 is an RSL 1 fix with its own phase, before any phase that adds a lighting method (R12).
- **Struct member functions, `private`, inheritance and `::` are front-end work** in `structs.cpp` and `rslo.y`: they lower to ordinary code, add no opcode and no entry, and change
  no format (R13). They are tiers P2 and P3, behind the class phases.

## Technical Context

**Language/Version**: C++20 (`-Werror`), C17 for `RSLCompile.h`, the flex and bison grammars of the compiler and of the two `.rslo` readers, CMake 3.19 or newer.

**Primary Dependencies**: none new. LLVM as today; the `.slo` half is absent in a build without the JIT (the class `.slo` tests then do not register, like 044's).

**Storage**: memory only. `.rslo` 2.2.0 and `.slo` 2.4.0 are new minors of the existing formats; no data file changes.

**Testing**: ctest. New label `rsl2_layer2` (suite `tests/rsl2class/`, probes `tests/rsl2class/shaders/*.sl2`, never `.sl`, so `Compiler_NoNewShadowWarnings` and the 138-shader counts do not move,
as in 044), plus the existing `rsl2`, `rslcompile`, `libshader`, `rslshade`, `shading_parity`, `shading_system`, `light_globals`, `determinism-sweep`, `architecture`.

**Target Platform**: macOS (Apple Silicon, vcpkg) and Linux (Ubuntu 24.04, GCC 13 `-Werror`) on the Linux validation host, in a tree of its own.

**Project Type**: renderer with its shader compiler (libraries and CLIs).

**Performance Goals**: none lost on a classic shader (SC-001 by bytes; the shading loop gains one table lookup per instance per call, measured in phase 5). A class method costs what
the inlined code costs.

**Constraints**: 0 changed bytes in the 138 shaders in both formats; `kRendererServicesVersion` stays 2.10.0; no allowlist, residual or metrics line; no new process-wide parser state;
no threshold widened, no test disabled, no reference re-captured without the maintainer's approval.

**Scale/Scope**: compiler about 14 files, engine and loaders about 14, tools and `libRSLShade` about 8, State 3. About 120 probe and malformed shaders, 12 twins of shipped shaders,
12 test programs.

**Shipped shaders that use `break` or `continue` in a light construct**: none (grep of `shaders/`, `tests/shaders/probes/` and every suite's shader directory, 2026-12-29: no shipped or
probe shader has a `break` or `continue` statement inside `illuminance`, `illuminate` or `solar`; the one file that matches the words has them in a comment). Phase 2 therefore moves no
byte of an existing object. If phase 1's re-measure finds one, the phase stops and shows the maintainer the reference that would move (FR-034).

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

**Principle VII — Documentation and Site Management** (every plan):

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site. Pixar's texts are cited by title only and
      rewritten. The document check reads `DEVNOTES_DETAILS/` (`Rsl2Class_DocPaths`).

**Principle VIII — Domain Separation and Modular Boundaries** (every plan):

- [x] Domains touched: **Shading** (`src/libshader/compiler`, `shading`, `runtime`, `metadata`, `shade`), **Infra** (`src/common`: the format headers), and **Graphics State**
      (`src/ri/state`: one hook member and one derived flag, the "has a displacement stage" answer, R6). Geometry reads that flag through State's accessor in two places. No hider, Transport,
      Scene Interface, Texturing or renderer-core file changes.
- [x] No new cross-domain dependency. State already calls Shading through `SShaderParameterHooks`; Geometry already includes State; the compiler includes the format headers of `common/`.
- [x] The one interface change, `SShaderParameterHooks` gaining a member, and the one derived field of `CAttributes`, are specified in
      [contracts/runtime-pipeline.md](contracts/runtime-pipeline.md) with their consumers listed. `kRendererServicesVersion` is unchanged (message passing uses `getParameter`).
- [x] No hider-specific case: the stage driver is in `CShadingContext::shade()` for every hider.
- [x] No plug-in interface changes. The formats and the compiler API take MINOR steps with their history rows ([contracts/formats-and-api.md](contracts/formats-and-api.md)).
- [x] No registered violation is touched; the allowlist, the residual list and the metrics baseline do not move (FR-033). The architecture check runs at the end of every phase.

**Principle III (TDD)**: every phase writes its tests first and shows them red. The rework phase that must change nothing observable (phase 3) is guarded by the byte tests and by
white-box tests of the new types, which are red because the code does not exist.

**RISpec 3.2** governs wherever it defines behaviour: unchanged at the RSL 1 level except `break` and `continue` in light constructs (US9, which makes the code obey section 13.2). The
class layer is an extension and says so in the guide. Pixar's RSL 2.0 notes are followed where they define behaviour and the spec decides where they leave it open (the spec's
"What the sources say" section). Never copied.

**Post-design re-check**: passes. The design adds no domain edge and no services member; the State hook member is the only interface change and is named.

## Front-end Review

| Area | Layer-2 need | Decision | Why |
|---|---|---|---|
| Grammar entry | `rsloShaderType IDENT (...) {...}` is the only shader form | Add `class IDENT ( parameters ) { class body }` as a sibling of `rsloMain`; `class` is a keyword at the RSL 2.0 level only | A classic shader's rules stay as they are (R2) |
| Class body | Member declarations, function and method definitions, struct definitions | New body rules reusing the local-declaration, function and struct-definition rules of 044 | Members are locals with a class-wide scope |
| Types and scopes | Class scope between the shader and the functions | One more scope level holding the members; `Ci`, `Oi`, `L`, `Cl` hidden as globals inside a class (FR-005) | Reuses the variable table |
| Functions and inlining | Methods called as synthetic statements; `this->f()` as `f()`; struct member functions with `this` | The 044 binding of formals; `this` is an `output` struct formal | 044 left this door open (its review table, "Blocks 045: No") |
| Statements | `break`/`continue` loop frame for `illuminance` | Remove the frame; add a "light construct" frame kind with the plain-statement meaning of FR-037, FR-038 and the `break N` error of FR-039 | US9 |
| IR and its builder | Several code functions | `IRModule::entries` (R1); the classic path builds one entry named `Code` | Emission of a classic shader unchanged |
| Passes | Liveness and uniformity across entries | DCE, ConstFold, CSE, LICM, UniformLifting and CallSites walk every entry; members are live and cross-entry (R4) | Today they name `initFn` and `codeFn` |
| `.rslo` emitter | `#!class` record, per-entry sections, minor 2.2.0 | Additions after the existing sections; a classic shader's bytes unchanged | Option C |
| JIT emitter | Per-entry functions, class node, no plain `<name>` | Additions; `<name>_init` kept | Option C |
| Detection | Seven refusals that name 045 are removed; 046 and 047 refusals stay | Rework of the table rows (FR-027) | |
| Metadata | Kind, methods, public members | Additions to `ShaderMetadata`, both readers, the compile-time metadata (`Compiler_MetadataEqualsReader`) | FR-028 |

## Project Structure

### Documentation (this feature)

```text
specs/045-rsl2-class-shaders/
├── spec.md
├── plan.md              # This file
├── research.md          # Phase 0: decisions R1 to R20, the corrections to the spec, the new questions
├── data-model.md        # Phase 1: the entities (class object, entry table, member variable, stage, snapshot)
├── quickstart.md        # Phase 1: how to see the layer work
├── contracts/
│   ├── language.md           # grammar, scopes, kinds, signatures, members, `this`, struct member functions, inheritance, `::`
│   ├── diagnostics.md        # every error and refusal, text, category, owner
│   ├── break-continue.md     # US9: the table of meanings, the compile errors, both formats
│   ├── formats-and-api.md    # `.rslo` 2.2.0 `#!class`, `.slo` 2.4.0 class node, loader rules, compiler API 1.3.0, sloinfo schema 1.2.0
│   ├── runtime-pipeline.md   # stage driver, locals, construct, members, message passing, the State hook, call-site order
│   └── tools.md              # oshader, sloinfo, rsloinfo, libRSLShade
├── checklists/requirements.md
└── tasks.md             # NOT created by the plan stage
```

### Source code (repository root)

```text
src/libshader/compiler/
├── rslo.y                         # class rule, class body, `this`, `::`, `->` calls, break/continue frames
├── structs.{h,cpp}                # member functions, `private`, bases, qualified names, constructors with bases
├── classes.{h,cpp}                # NEW: class scope, kind from methods, signature checks, entry synthesis (R2)
├── expression.cpp                 # leavesLoopUnderVarying, `this`, `::`
├── ir.h, irBuilder.cpp            # IRModule::entries
├── passes/*.cpp                   # six passes walk every entry (R4)
├── rsloEmitter.cpp, llvmEmitter.cpp   # `#!class`, entry sections, class node, per-entry functions
├── api/{detect,compile,metadata,capabilities}.cpp   # 045 refusals removed, layer 2 bit, API 1.3.0
└── public/RSLCompile.{h,hpp}      # API 1.3.0 (history row)
src/libshader/shading/
├── rslo.y, rslo.l                 # `#!class` token and record (engine loader)
├── rsloBackend.cpp, rsloInit.cpp, sloBackend.cpp, sloLoader.cpp, llvmJit*.cpp   # entries, class node, member storage, construct
├── shader.{h,cpp}, shaderPayload.h  # class description, entry table, member flag, getParameter over members
├── shaderGroup.cpp, shadingSystem.cpp # construct after setParameters (R8)
└── shading.cpp, shading.h         # the stage driver; the displacement-stage decision
src/libshader/runtime/rslo.{y,l}   # `#!class` in the inspection parser
src/libshader/metadata/            # ShaderMetadata kind, methods, public members
src/libshader/shade/api/           # libRSLShade: construct timing, class kinds
src/ri/state/                      # shaderParameterHooks.h (one member), attributes.{h,cpp} (one derived flag)
src/ri/geometry/surface.cpp        # two reads of the flag
src/common/                        # rsloFormat.h, formatVersion.h (new minors)
src/{oshader,sloinfo,rsloinfo}/    # help, output, JSON 1.2.0
tests/rsl2class/                   # NEW suite; shaders/*.sl2; fixtures; probes; twins
tests/architecture/, docs/constraints/045-*.txt, DEVNOTES_DETAILS/RSL2_CLASSES.md (the guide)
```

**Structure Decision**: a new compiler file `classes.{h,cpp}` (class scope, kind, signature checks, entry synthesis) so `rslo.y` stays a grammar; the struct work stays in `structs.cpp`.

## Implement Phases

One tasks.md phase at a time; every phase ends with the local macOS build, the phase's own labels (red then green, with a mutation run), `ctest -L architecture`, and the byte test of
the 138 shaders; CI's `master-gate` validates the pushed phase before the next starts. The maintainer's tiers: break and continue before the lighting methods, class shaders P1, member
functions and `private` P2, inheritance and `::` P3 (cuttable late).

| # | Phase | Tier | What it delivers | Evidence |
|---|---|---|---|---|
| 1 | Starting facts, baselines and the loader fixtures | setup | The check of the starting facts (stops on a missing one); the suite skeleton; the byte oracle and the sweep baselines on the starting tree; the FR-026 fixtures run against the **unchanged** loaders and their output recorded in `validation.md` | The recorded refusals of the three loaders (R11, part a) |
| 2 | US9: `break` and `continue` | P1 (before lighting methods) | FR-036 to FR-040 in the compiler and, where needed, the runtime of both formats; the full #444 case list as probes; `contracts/break-continue.md` | Red then green on the hand-computed pairs; mutation: restore the `illuminance` loop frame, a probe must fail; the 138 shaders unchanged |
| 3 | IR entries | P1 | `IRModule::entries`; the six passes walk every entry; cross-entry liveness and uniformity; the classic path emits what it emits now | Byte tests (SC-001); white-box tests with a synthetic two-entry module that DCE and UniformLifting get wrong without the change |
| 4 | Class front end | P1 | `class`, members, methods, kinds and signatures, `this->`, struct definitions in a class (FR-021), the diagnostics, detection, `.rslo` 2.2.0 with `#!class`, compiler API 1.3.0, the 045 refusals removed | Compile probes and the malformed corpus; `Rsl2_NoInterimRefusals` extended; the class objects are not loadable yet (a refusal test says so) |
| 5 | Interpreter, surface kinds | P1 | The `#!class` token and record in the engine loader and the inspection parser; members as hidden parameters; construct after setParameters; the stage driver for `begin`, `displacement`, `opacity`, `surface`; the displacement-stage hook; `getParameter` over public members; the FR-026 tests become the general rule (R11, part b) | Class probes per method and per member storage; the class twins of five shipped surfaces and a displacement; `-t:4` and `-P:2` identity |
| 6 | Interpreter, lighting methods and the other kinds | P1 | `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager`; the classic-light run sites (FR-015); the volume roles (FR-016); closure rules (FR-017); `Pattern` and `reference` refusals (FR-017a) | Twins of a light, a volume shader and an imager; `light_globals`-style probes on class lights; the closure and area-light cells |
| 7 | JIT | P1 | `.slo` 2.4.0: class node, per-entry functions, no plain `<name>`; the loader binds the entries; interpreter and JIT parity of every probe | `-slo` parity on three hiders; the FR-026 `.slo` fixture; mutation: add a plain `<name>` and the fixture must fail |
| 8 | Tools and `libRSLShade` | P1/P3 | `ShaderMetadata`, `sloinfo`, `sloinfo --json` 1.2.0, `rsloinfo`, `oshader` help, `libRSLShade` surface, displacement and light class objects (FR-030; a volume or imager gets one record naming the reserved feature) | The tool-output tests; `-L rslshade`; the reference outputs of the 138 shaders unchanged |
| 9 | Struct member functions, `this`, `private` | P2 | FR-018 to FR-020 (the in-class struct definition, FR-021, was done in phase 4) | Probes with hand-computed values; formats stay 2.1.0 / 2.3.0 (a test asserts it) |
| 10 | Inheritance and `::` | P3, cuttable | FR-022 to FR-024 | Probes; the diagnostics rows; the sweep entries of the tier |
| 11 | Guide, sweep, closing | | `DEVNOTES_DETAILS/RSL2_CLASSES.md` and its `*_DocPaths` check, `docs/constraints/045-rsl2-class-shaders.txt`, the CLAUDE.md draft, the sweep entries (at least 24), the twins' parity scenes | Run once at the end of converge, on macOS and Linux: the tests of `tests/ci/nightly-only.txt`, the determinism sweep (`-j2`) and `tools/oracle.py --spec specs/045-rsl2-class-shaders` |

If phase 10 is cut, FR-022 to FR-024 and their user story move to a later spec and the guide says so; nothing earlier depends on it (R13). Phase 5 is two CI steps (Q22, Q27): 5a is the engine complete (loader, members, construct, `getParameter` over members, the stage driver, the State hook and Geometry reads, the rewritten loader pin, the memory test), 5b the evidence (twins, `-t:4` and `-P:2` identity, timing, mutations, the determinism subset).

## Complexity Tracking

| Item | Why | Simpler alternative rejected |
|---|---|---|
| A State hook member and a derived flag | A class surface with a `displacement` method and no bound `Displacement` must displace; Geometry and `shade()` decide that from the attributes (R6) | Binding the surface instance as the displacement: it breaks "both run, the Displacement first" (Q10) |
| Per-method entries rather than one fused code section | Stages are driven by the engine around the bound `Displacement`, the shadow shortcut and displacement-only passes (R5) | One fused entry: it cannot skip the displacement stage without losing `begin()` |
| A class node and records rather than a major step | The maintainer chose option C (Q16) | The major step (option A) |
