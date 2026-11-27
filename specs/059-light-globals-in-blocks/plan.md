# Implementation Plan: L, Cl and Ol in Light Blocks

**Branch**: `059-light-globals-in-blocks` | **Date**: 2026-11-26 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/059-light-globals-in-blocks/spec.md` (GitHub #272), the maintainer's rulings of 2026-11-26
on the spec's open assumptions and on this plan's questions Q1 to Q5 (recorded in the spec's Clarifications), the tasks-stage ruling Q6 (the ConstFold
`else` depth, FR-025), and the research of the same day (measured on master `36988670`; the branch has since merged master `1e4c5b47`, with spec 035 and the #234 fix, as `eab9a00b`: the starting tree of every comparison below).

## Summary

Make the compiler and the runtime agree with RISpec 3.2 (§12.1 to §12.3, §13.3) about `L`, `Cl` and `Ol` and the three light
constructs, in `.rslo` and `.slo` alike:

- **Compiler**: the dead construct check (`requiredShaderContext`) is replaced by a check on the AST node at code generation
  (`illuminance` in surface and volume shaders, `illuminate`/`solar` in light shaders), so an uncalled header function never trips it.
  The scope of a global read inside a function defined before the shader body is checked when the function is inlined. `L`, `Cl`, `Ol`
  become visible in volume shaders. The builtins' own shader-type masks, dead today, become a real check at code generation too, with
  four masks corrected against RISpec 3.2 (FR-023).
- **Runtime**: a light starts with `Ol = 1` at all five run sites (the interpreter's own ambient runner, missed by #236, included).
  Each light's `Ol` is kept in a new `CShadedLight` field (the parameter layout `savedState[2 + i]` does not move) and copied in on that
  light's `illuminance` pass. The atmosphere starts with the three globals at 0. The interpreter's category-with-cone `illuminance`
  honours its category.
- **Emitter and passes**: an unresolvable `illuminance` is a hard JIT error. ConstFold treats the light constructs and `gather` as
  control-flow boundaries (FR-015, FR-024) and its nesting depth is balanced across `if`/`else`/`endif`: `else` stops adding to it (FR-025, ruling Q6). ConstFold, LICM and CSE count the outputs a builtin writes through an operand, through one
  shared list (FR-016, FR-022), which makes the shipped `brushedmetal` and `cel` honour `__nonspecular`/`__nondiffuse`.

Measured at plan time (research M1 to M6):

- GitHub #126 no longer reproduces.
- A volume `illuminance` runs the spawning surface's lights.
- No shipped or test shader reads `Ol` or uses the category-with-cone form.
- No compiled shader has a reader hoisted above a light loop.
- ConstFold folds away `lightsource()` destinations in `brushedmetal` and `cel`, and in no other shader (now FR-022).
- The cone forms of a volume `illuminance` follow the state's `N` (now stated in FR-011).
- The builtin-mask check refuses none of the 319 compiling shipped and test shaders, with the starting or the corrected masks (R13; 332 of 337 on the merged tree, re-read at the tasks revision).

## Technical Context

**Language/Version**: C++20 (`-Werror`), the flex/bison grammar of the RSL compiler (`rslo.y`), CMake ≥ 3.19.

**Primary Dependencies**: no new dependency. LLVM (the existing JIT emitter) is unchanged.

**Storage**: N/A, memory only. The new test scenes are generated files (`examples/rib/tests/lightglobals-*.rib`, by
`specs/059-light-globals-in-blocks/tools/gen_scenes.py`).

**Testing**: ctest, in existing labels where they fit:
- `libshader` (compiler unit tests, IR-pass tests on hand-built modules, the emitter test);
- `visual;regression;shading_parity` plus a selection label `light_globals` (the runtime probes, `test_pixel_probe` with hand-computed
  values), and `volume`/`arealight` on the probes of those areas;
- `determinism-sweep` (new entries);
- `Shaders_BytesUnchanged`, `ShaderCompilerImmutability` and `-L architecture` as guards.

**Target Platform**: macOS (Apple Silicon, vcpkg), Linux (Ubuntu 24.04, GCC 13 `-Werror`).

**Project Type**: renderer and its shader compiler (library plus CLIs).

**Performance Goals**: no measurable change. Per light, one extra copy of 3 floats per vertex at save and at copy-in, and setting `Ol`
in place of a memset. Per function inlining, one walk of its recorded global reads.

**Constraints**:
- Every image and data file of the everyday run byte-identical to the starting tree `eab9a00b` (FR-018).
- `.rslo`/`.slo` parity for each new behaviour (FR-019).
- No threshold widened, no test disabled, no reference re-captured without a per-shader reason (FR-020).
- No services, format or `op_*` step (FR-021).
- Principle VIII.

**Scale/Scope**:
- About 12 production files (compiler 7, Shading 5, Hiders 1 line), roughly 300 to 400 lines.
- 2 new test sources (`test_light_globals_scope.cpp`, `test_light_loop_passes.cpp`) and one extended (`test_illumination_emitter.cpp`), about 15 probe shaders and a scene generator; documentation in 5 files (`CLAUDE.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/OSHADER_UPDATES.md`, `NEWS.md`, `DEVNOTES_DETAILS/RISPEC_GAPS.md`) plus this spec's `validation.md`.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

**Principle VIII — Domain Separation and Modular Boundaries** (every plan):

- [x] Domains touched are named:
  - **Shading** (`src/libshader/compiler` and its passes, `src/libshader/shading`);
  - **Hiders** (one line in `src/ri/hiders/photon.cpp`, which already builds `CShadedLight` entries);
  - test and documentation files.
- [x] No new cross-domain dependency. The photon hider's use of Shading's `CShadedLight` is an existing Hiders → Shading edge (allowed).
  The compiler gains no include (`Compiler_IncludeBoundary`).
- [x] No cross-domain interface changes. `CShadedLight` and `clearLightGlobals` are Shading-internal; `kRendererServicesVersion`, the
  `op_*` ABI and the shader formats are unchanged (research R11).
- [x] No hider-specific special case. The runtime rules live in Shading and are shared by every hider. The photon hider's one line only
  initializes the new field of the entries it already allocates.
- [x] No plug-in interface changes (shadeop, procedural, display untouched).
- [x] No registered violation touched or extended (`DOMAIN_BOUNDARIES.md`). The allowlist and metrics are unchanged (`-L architecture`).

**Principle III (TDD)**: each phase writes its tests first and sees them fail on the starting code. Exceptions, stated:
- the IR-pass refactor of UniformLifting (guarded by unchanged bytes);
- the FR-006 inventory (a run, not a test).

**Principle VII**: no Hugo site page describes `illuminance`, `Ol` or the light constructs' placement (checked: `docs/site` mentions `illuminate` only in `content/manual/reference/area-lights.md` and
`content/manual/tutorials/raytraced-shadows.md`, as light-shader examples, and `docs/` otherwise holds the RISpec reference), so the site is untouched; the developer documents are listed in Phase 6.

**RISpec 3.2 conformance** (standing rule):
- the construct placement follows §13.3;
- `Ol`'s opaque default and its visibility inside `illuminance` follow §12.2 and Table 12.1;
- the category rule follows §13.3;
- volume `illuminance` is a documented extension beyond §12.3 (maintainer decision).

Post-design re-check: still passes. The design adds no edge and no interface; the only cross-file structure is the
`irOperandOutputs()` helper inside the compiler's own passes directory.

## Project Structure

### Documentation (this feature)

```text
specs/059-light-globals-in-blocks/
├── spec.md
├── plan.md              # this file
├── research.md          # measured facts M1-M6, decisions R1-R12, overlap with 043/035
├── data-model.md        # light globals, CShadedLight, construct masks, deferred global reads, pass entities
├── quickstart.md        # the validation run
├── contracts/
│   ├── compiler-light-constructs.md
│   ├── runtime-light-globals.md
│   └── ir-pass-light-constructs.md
├── checklists/          # (from the specify stage)
├── tools/gen_scenes.py  # (implement) generator of the probe scenes
├── validation.md        # (implement) results, moved-shader justifications
└── tasks.md             # /speckit-tasks
```

### Source Code (repository root)

```text
src/libshader/compiler/
├── rslo.y                  # drop the nine requiredShaderContext lines; start rules for illuminate/solar (keyword location)
├── rslo.h, rslo.cpp        # drop requiredShaderContext; SLC_VOLUME for L/Cl/Ol; getVariable records reads at shaderType 0; errorAt()
├── expression.h/.cpp       # CIlluminationLoop/CIlluminateSolar: mask, location, check in getCode; CFuncallExpression: checks at inlining;
│                           #   CBuiltinExpression: location and the builtin-mask check in getCode
├── rslo.cpp (builtin table) # the four mask corrections of research R13 (Du/Dv/Deriv, the lighting builtins, specularbrdf, lightsource)
├── llvmEmitter.cpp         # illuminance: hard error instead of the skip; operand counts 3-6 only
└── passes/
    ├── irOutputs.h/.cpp    # NEW: irOperandOutputs(), the one list of operand-written outputs
    ├── passConstFold.cpp   # else depth; light constructs and gather as boundaries; operand outputs end a known value
    ├── passCSE.cpp         # loopDefs and CSE invalidation take operand outputs
    └── passUniformLifting.cpp  # uses irOperandOutputs() (no output change)
src/libshader/shading/
├── shading.h               # CShadedLight::savedOl; CShadingContext::clearLightGlobals (private static)
├── shading.cpp             # clearLightGlobals sets Ol = 1; jitIlluminateEnd/jitSolarEnd save Ol; enterLight copies it; ambient
│                           #   entries savedOl = NULL; atmosphere zeroing (zeroLightGlobals, shared with shade())
├── execute.cpp             # saveLighting saves Ol; runAmbientLights clears each light and sets savedOl = NULL
└── shaderOpcodes.h         # one copy-in macro (L, Cl, Ol) for the three illuminance sites; IlluminationCat2 runs category lights
src/ri/hiders/photon.cpp    # the ambient entry it allocates gets savedOl = NULL
src/libshader/tests/
├── test_light_globals_scope.cpp    # NEW: construct and scope fixtures (fixtures/light_globals/*.sl, *.slh)
├── test_light_loop_passes.cpp      # NEW: ConstFold, LICM, CSE on hand-built IRModules
└── test_illumination_emitter.cpp   # extended: unresolvable illuminance, bad operand counts
tests/visual/
├── light-globals-scenes.cmake      # NEW: compiles tests/visual/shaders/lg_*.sl into the build tree, registers the probes
├── shaders/lg_*.sl                 # NEW: probe lights, surfaces and volumes (test-only, not shipped)
└── determinism-scenes.cmake        # BEGIN/END spec 059 block of sweep entries
examples/rib/tests/lightglobals-*.rib   # NEW, generated
```

**Structure Decision**:
- The existing layout. No new library or directory beyond `passes/irOutputs.*`.
- Probe shaders stay test-only, the spec 057 pattern: they are not added to `shaders/`, so `Shaders_BytesUnchanged` and the reference
  lists gain no line.

## Phases (for the tasks stage)

Each phase ends with `ctest -L architecture` and a pause for the maintainer's review (no commit by the agents).

1. **Setup and baseline.**
   - Keep the starting tree's compiled shaders and the everyday run's outputs (quickstart step 0).
   - Record the starting failing set.
   - Write the FR-006 inventory script (compile every shipped and test `.sl` in both formats).
2. **Compiler checks (US2; FR-001 to FR-006, FR-023).** Tests first: the `test_light_globals_scope` fixtures fail on the starting code.
   - R1: node masks, keyword locations, the check at code generation, delete `requiredShaderContext`.
   - R2: deferred global reads and `extern` checks at inlining, `SLC_VOLUME`.
   - R13: the builtin-mask check in `CBuiltinExpression::getCode`, 0 kept as "no restriction"; the Q5 masks. A runtime check of
     `Du`/`Dv`/`Deriv` in imager, transformation and generic shaders decides whether those types join their mask (default: excluded).
   - Run the inventory with all three checks; stop and report any refusal.
3. **Emitter and IR passes (US6; FR-014 to FR-016, FR-022, FR-024, FR-025).** Tests first on hand-built modules.
   - R8: emitter error.
   - R10: `irOperandOutputs()`, then UniformLifting on it (bytes unchanged).
   - LICM and CSE; **and (ruling Q7, FR-026, R14) LICM itself, which hoists nothing today: fix `licmFn` to hoist a loop-invariant pure instruction out of the light constructs and `for`/`while` under the five soundness conditions of R14, tests first (the restored scaffold control and one positive and one negative case per condition), mutation runs, and an inventory that lists every shader that moves.**
   - R9: first the corrected `else` depth (FR-025, ruling Q6, with its IR test), then ConstFold boundaries for the light constructs and `gather`
     (FR-015, FR-024) under the corrected rule, and the operand rule through `irOperandOutputs()` (FR-022); an inventory after each step
     attributes every moved shader to one rule.
   - `Shaders_BytesUnchanged`/`ShaderCompilerImmutability`: list and justify every moved shader before any re-capture. Expected:
     `brushedmetal` and `cel` (SC-011) and whatever the `else` rule moves (SC-014; no bound assumed, measured by the inventory and by
     `Shaders_BytesUnchanged`), each justified one by one with its image byte-identical and re-captured with its reason; anything outside
     the bounds of research M5 for the rules that have a bound stops the work.
   - `-L shading_contract`: a contract check that fails is a runtime finding, reported, never re-captured.
4. **Runtime (US1, US4, US5; FR-007 to FR-010, FR-012, FR-013).** Probe shaders and scenes first, red on the starting code where the
   behaviour changes:
   - R4: `clearLightGlobals` as a member with `Ol = 1`, at five sites (including `runAmbientLights`).
   - R3: `savedOl`, saved at three sites, copied in at four, `NULL` at four ambient sites.
   - R5: the atmosphere zeroing.
   - R7: `IlluminationCat2`.
   - Parity on three hiders and the mixed-format pair.
5. **Volume `illuminance` (US3; FR-011)** and **thread identity (SC-004)**.
   - Interior/Exterior and Atmosphere probes with closed-form values, the cone forms at `PI/4` and at `PI/2` included (the measured behaviour, pinned).
   - The sweep entries (spec 057 pattern, own `SHADERS` path).
   - The old-`.slo` validation (SC-009).
6. **Validation and documentation (FR-017, FR-018, SC-005, SC-010).**
   - The everyday run and the sweep, byte-identical to the starting tree; the architecture check.
   - Linux GCC 13 `-Werror`.
   - Gotcha 48 extended per FR-017: per-light `Ol`, the atmosphere zeroing, volume `illuminance` with the measured cone behaviour,
     the state after a light loop as it is (ruling Q3), the construct and builtin-mask checks, the ConstFold rules. Gotcha 46 and
     DEVNOTES.md corrected about #126 (closed on GitHub, M1).
   - DEVNOTES.md's open `IlluminationCat2` item marked done.
   - `OSHADER_UPDATES.md`, `NEWS.md`, `RISPEC_GAPS.md` (volume `illuminance` as an extension).
   - No closing keyword next to an issue number anywhere.

Phases 2 and 3 touch only the compiler and phase 4 only Shading, so 2-3 and 4 could run in either order. Phase 3 comes first because
the spec says the passes keep story 1 and 3 results trustworthy.

## Rulings recorded (2026-11-26) and remaining questions

The maintainer ruled on the plan's Q1 to Q5 and, at the tasks stage, on Q6; the spec's Clarifications record them:
- Q1: ConstFold's operand-output rule is in scope, through the shared list (FR-022, SC-011).
- Q2: FR-011 states the measured cone behaviour and recommends `illuminance(P)` in Interior and Exterior shaders.
- Q3: the state after a light loop is documented as it is (FR-017).
- Q4: the builtin masks become a real check (FR-023, SC-012), and ConstFold treats `gather` as control flow (FR-024, SC-013).

Correction to the first report: the `cm_mm_real_msg_*` contract checks are not folded today. Their comparison compiles to `feql`,
which ConstFold does not evaluate, so they already observe a write (research M4).

Q5 (the builtin masks, research R13) is closed: the proposed table was accepted as written and is recorded in the spec's
Clarifications and FR-023. `Du`, `Dv`, `Deriv`: surface, displacement, volume, light (imager, transformation and generic only if
the Phase 2 runtime check shows a derivative is defined there). `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`,
`lightsource`: surface and volume (`lightsource()` outside an `illuminance` block stays legal and silent). `specularbrdf`:
unrestricted. A mask of 0 means no restriction.

Q6 (tasks stage, ConstFold): `else` no longer adds to the depth; `gatherElse` and the light constructs follow the corrected rule (FR-025, SC-014). Shipped
bytes may move further than research M5 bounded: each moved shader is justified one by one with its image byte-identical.

No question remains open.

## Complexity Tracking

No constitution violation to justify.
