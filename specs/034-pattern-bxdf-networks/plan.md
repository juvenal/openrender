# Implementation Plan: RIS-style Pattern and Bxdf shader networks for RSL

**Branch**: `034-pattern-bxdf-networks` | **Date**: 2026-12-03 | **Spec**: [spec.md](spec.md)

**Input**: the feature specification `specs/034-pattern-bxdf-networks/spec.md`, clarified on 2026-12-02 (Q1 to Q7).

**Project rules followed**: the `## Spec-kit agent rules` section of `CLAUDE.md`. The worktree's copy and the main checkout's copy are identical (same text, same
last commit time, no uncommitted change in either).

**Hooks**: the optional `before_plan` and `after_plan` auto-commit hooks were declined. The agent never commits.

**Measurement**: one (research M1): `varying matrix` parameters compile in both formats and stay varying, so `matrix` stays an accepted `reference` type.

## Summary

A scene author defines **pattern nodes** with `Pattern "<shader>" "<handle>" <parameters>` (an ordinary RSL surface shader whose `output` parameters are its
results) and connects a node's output to a parameter of a `Surface`, `Displacement`, `Bxdf` or another `Pattern` with `"reference <type> <name>"
["<handle>:<output>"]`. A reference resolves at its own statement in the current scope. The renderer runs the nodes a binding reads, in dependency order, over every
vertex of each shading batch, before the binding's own shader, on the interpreter and the JIT alike and in any mix of the two.

The pieces:

- **Scene Interface**: the `Pattern` statement (RIB, `RiPattern`/`RiPatternV`, ribOut, the preview's ignore path, the Python and Lua helpers), valid where `Bxdf` is.
- **Infra**: `reference` becomes an inline-declaration class (`CONTAINER_REFERENCE`) in `libRIBCommon`'s variable grammar, reached through a new
  `parseReference()` entry point, so only the code that asks for it (the core's split, ribOut's writer) ever sees it and the 67 existing `parseVariable()` call
  sites behave as today.
- **Shading**: spec 033's `ShaderGroupBuilder` gets its body. A binding with references becomes a `CShaderGroup`, a `CShaderInstance` facade over its terminal
  layer with an immutable network of node layers and connections. `prepare()` is the terminal's, `execute()` runs the nodes then the terminal, `requiredParameters()`
  is the union. Every site that reads a slot keeps calling `shaderInstanceOf()` and is unchanged.
- **Isolation**: a node runs over a private copy of the globals it references and with spec 035's lighting gate closed, so its `Ci`, `Oi`, `N`, lights and GI are
  never results.
- **Bxdf**: the Bxdf interface steps to **1.1.0** (two `structSize`-guarded trailing table members: `connectable`, `buildPoint`); connected values are clamped
  per point with one warning per (Bxdf, parameter) per frame; with no consumer the nodes do not run and IR-026 renders exactly as today.

**Version numbers**: Bxdf interface 1.0.0 -> **1.1.0** (MINOR, additive). Unchanged: `kRendererServicesVersion` 2.8.0, the closure ABI 1.0.0, `.rslo` 2.0, `.slo`
2.1, every shader byte. The public C API gains `RiPattern`/`RiPatternV`.

**Byte identity**: with no `Pattern` and no `reference` in a scene, no group exists and every call is today's; proven by spec 054's byte oracle, the 137-shader
checks, the key tests, the everyday set and the full sweep (research R16).

## Technical Context

**Language/Version**: C++20, with C17 for `bxdfAbi.h`; CMake >= 3.19; `-Werror`.

**Primary Dependencies**: none new. Spec 025's `CPatternTable`; spec 033's `ShadingSystem`, `ShaderGroupBuilder`, `groupPrepare`/`groupExecute`; spec 035's
Bxdf table, `ClosureFrame::firstInFrame`, the lighting gate and the test consumer; spec 039's instance keys; spec 054's frame time decision.

**Storage**: N/A, memory only. Node locals live in the batch's `shaderStateMemory`. The sweep and probe scenes are generated files
(`specs/034-pattern-bxdf-networks/tools/gen_scenes.py`).

**Testing**: a new ctest label `networks`; `bxdf`, `closures`, `shading_system` (one changed expectation, FR-010), `architecture`, parity, the determinism sweep (+33
entries) and the everyday set. Test shaders in a suite-local `tests/networks/shaders/` (research R15).

**Target Platform**: macOS 13.3+ (Apple Clang, vcpkg) and Ubuntu 24.04 (GCC 13 `-Werror`), validated on both.

**Project Type**: a renderer library, plus the `orender` CLI.

**Performance Goals**: no added work per point for a scene without references (no group exists). With a network: one `prepare()` per node per batch, one
composite of the referenced globals per node per batch, one copy per connection per batch.

**Constraints**: byte identity (FR-021); determinism at any thread count, under `-P:N`, across hiders (FR-022); no new allowlist line and no new include or link
edge (SC-008); no threshold widened, no test disabled, no reference re-captured; no git in tests or builds; RISpec 3.2 where it defines behaviour (the table below).

**Scale/Scope**: about 4 new source files (`shaderNetwork.{h,cpp}`, `tests/networks/*`), about 25 modified files (Project Structure), about 95 new tests (tasks.md's inventory), 33 sweep
entries, about 20 test shaders.

All NEEDS CLARIFICATION items are resolved in [research.md](research.md). The six questions the plan put to the maintainer (O-1 to O-6) were approved as
recommended on 2026-12-03 and are recorded under Maintainer decisions.

## Constitution Check

*GATE: passed before Phase 0; re-checked after Phase 1 (no change).*

- **I. Clean code**: one class per concern (`CShaderNetwork` data, `CShaderGroup` facade, the builder's checks, `runShaderNetwork`'s execution); the checks are a
  table, not nested conditions. PASS.
- **II. Language standards**: C++20; `bxdfAbi.h` stays strict C17 (`Bxdf_Layout_C17` compiles it as C). PASS.
- **III. TDD**: every task pair writes the failing test first (refusals, probes, hooks, Bxdf trees) and records the red run. PASS (tasks.md).
- **IV. CLI**: `orender` renders the RIB; diagnostics go to the existing sink. No new CLI. PASS.
- **V. Minimal dependencies**: none added. PASS.
- **VI. Platforms**: macOS and Linux; no platform code. PASS.
- **VII. Documentation**: `RIB_GUIDE.md`, `BINDINGS_GUIDE.md`, `CLOSURES.md`, `DEVNOTES.md`, `CLAUDE.md` and the Hugo site (`docs/site/content/manual/reference/patterns.md`,
  `closures.md` for 1.1.0). PASS.

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] Domains touched are named: Scene Interface (`src/ri/parse/rib.l`, `rib.y`, `ri.cpp`, `ri.h`, `riInterface.{h,cpp}`, `src/ri/output/ribOut.{h,cpp}`),
      Infra (`libRIBCommon`: `variable.l`, `variable.y`, `variable.h`, `rendererc.h`), Graphics State (comments in `patternTable.h` only), Shading (`src/libshader/shading/`, `src/libshader/closures/`), the renderer core (`rendererContext.cpp`), the bindings.
- [x] No new cross-domain dependency: Shading reads Graphics State's `CAttributes::patterns` (Shading -> Graphics State is allowed and `attributes.h` is already
      included by `shaderParameters.cpp`); the core reaches Shading and State as today. No hider, geometry, texture or display file changes.
- [x] Every altered interface is specified: the builder and the group (contracts/shader-group.md), the Bxdf table (contracts/bxdf-1.1.md), the hooks
      (contracts/hooks-and-messages.md), the statement and the parameter class (contracts/pattern-statement.md, contracts/reference-parameters.md).
- [x] No hider-specific special case: the network runs inside `shade()`, which every hider and spec 054's cells reach the same way.
- [x] Changed plug-in-style interface versioned: the Bxdf interface 1.0.0 -> 1.1.0 (MINOR, additive, history row in `bxdfAbi.h`). Shadeop, procedural and display
      interfaces untouched.
- [x] Registered violations: DB-018 is **narrowed** (the shader-group part done; cross-layer `getmessage`/`setmessage` stays open, Q3). It has no allowlist line,
      so none is deleted; `Architecture_DomainBoundaries` passes unchanged (SC-008). No entry is extended.

## RISpec 3.2 conformance

| # | Behaviour | RISpec 3.2 | Status |
|---|---|---|---|
| 1 | `Pattern` and `reference` parameters | not defined (Pixar RIS RIB, spec Sources) | Extension; RIS spelling |
| 2 | `Pattern` refused inside `ObjectBegin` | section 5.10: no shader or attribute statement in an object definition | Conforms (as `Bxdf`, #207) |
| 3 | A pre-world `Surface` with references is kept through `WorldBegin`, as a pre-world `Surface` without them is (corrected 2026-12-05 at implement: measured, a pre-world Surface is kept) | section 4.2.4 (the default surface is bound only when no `Surface` is, as today) | Conforms, unchanged rule |
| 4 | Literal colours converted by `ColorSamples`; connected colours used as computed | section 4.1.3 governs RIB colour values | Conforms (O-3, approved) |
| 5 | Message-passing builtins read the bound shader (the terminal) | section 15.8 | Conforms, unchanged |
| 6 | A node's lights, `illuminance`, `ambient`, `diffuse` see no light | sections 12.3, 15.6 (defined for the surface being shaded) | Extension rule for nodes (FR-007) |
| 7 | `varying matrix` connections | section 11 (matrix is a shading-language type with uniform/varying classes) | Conforms, measured (M1) |
| 8 | `Du`/`Dv`/`Deriv` of a connected parameter equal those of a local varying | section 15.1 (the derivative functions: the section the project's own notes cite for `Du`, `Dv`, `Deriv`, CLAUDE.md gotcha 48; this row said 15.3 until analyze, and the PDF should be rechecked once) | Conforms (nodes run over every vertex) |
| 9 | ribOut writes `Pattern` in statement order | section 2.2 (bytestream: one request per keyword) | Conforms; `Pattern` is an extension keyword |

## Project Structure

### Documentation (this feature)

```text
specs/034-pattern-bxdf-networks/
├── spec.md
├── plan.md                         # this file
├── research.md                     # Phase 0 (R1 to R21, M1)
├── data-model.md                   # Phase 1
├── quickstart.md                   # Phase 1
├── contracts/
│   ├── pattern-statement.md        # RIB, C API, back-ends, RiPatternV steps, bindings
│   ├── reference-parameters.md     # the declaration class, the split, the checks and their diagnostics
│   ├── shader-group.md             # builder, assembly, CShaderGroup, runShaderNetwork, isolation, sites
│   ├── bxdf-1.1.md                 # the 1.1.0 table, the statement, per-point build and clamp, hooks
│   ├── hooks-and-messages.md       # usedShaderParameters, findShaderParameter, messages
│   └── checks-and-tests.md         # test shaders, labels, probes, the identity proof
├── checklists/                     # (exists)
├── tools/gen_scenes.py             # Phase 2 (tasks): probe, parity and sweep scenes
└── tasks.md                        # /speckit-tasks
```

### Source code

New:

```text
src/libshader/shading/shaderNetwork.h, shaderNetwork.cpp    CShaderNetwork, SConnection, the global-copy table, assembly helpers
tests/networks/CMakeLists.txt                                label `networks`, networks_shaders, the tests, the sweep environment block
tests/networks/shaders/*.sl                                  the test shaders (contracts/checks-and-tests.md)
tests/networks/*.cpp                                         in-process tests (refusals, scope, hooks, Bxdf trees with the test consumer, lazy observer)
tests/python/test_prman_pattern.py, tests/lua/test_prman_pattern.lua
examples/rib/tests/network-*.rib                             generated probe, parity and sweep scenes
docs/site/content/manual/reference/patterns.md
```

Modified:

| File | Change |
|---|---|
| `src/common/rendererc.h` | `CONTAINER_REFERENCE` appended |
| `src/common/variable.l`, `variable.y`, `variable.h` | `reference` keyword and rule, reachable only through the new `parseReference()` |
| `src/ri/parse/rib.l`, `rib.y` | `RIB_PATTERN`; the rule; `parameterListCheck` words the error for a reference |
| `src/ri/parse/ri.h`, `ri.cpp` | `RiPattern`/`RiPatternV`, `VALID_BXDF_BLOCKS` |
| `src/ri/parse/riInterface.{h,cpp}` | virtual `RiPatternV`, ignores |
| `src/ri/output/ribOut.{h,cpp}` | `RiPatternV`; both `writePL` overloads write a reference as a string |
| `src/ri/state/patternTable.h` | comments: 034 consumes the table; redefinition and shadowing rules confirmed |
| `src/ri/render/rendererContext.{h,cpp}` | `RiPatternV`; the reference split; `RiSurfaceV`, `RiDisplacementV`, `RiBxdfV` with references; the six refusing statements |
| `src/libshader/shading/shaderGroup.{h,cpp}` | the builder's `connect`/`node`/assembly; `CShaderGroup`; `terminalOf`; the observer seam |
| `src/libshader/shading/shaderRefs.h` | `patternNodeOf()` |
| `src/libshader/shading/shading.{h,cpp}` | `runShaderNetwork`; `LightingGate` moved here, nesting-safe |
| `src/libshader/shading/shaderParameters.cpp` | the Bxdf network's bits with a consumer; comments for the group union and the terminal-only lookup |
| `src/libshader/closures/bxdfAbi.h` | 1.1.0, the two members, the history row |
| `src/libshader/closures/builtinBxdfs.cpp` | `connectable`, `buildPoint` for the four built-ins |
| `src/libshader/closures/bxdfInstance.h` | `network`, `connections` |
| `src/libshader/closures/closureStep.cpp` | `runBxdfStep` per-point values and clamp; `terminalOf` at the two backend calls; `LightingGate` from `shading.h` |
| `src/libshader/shading/CMakeLists.txt` | `shaderNetwork.cpp` |
| `src/python/prman.py`, `src/lua/prman.lua` | `Pattern` |
| `tests/shading_system/test_group_one_layer.cpp` | new expectation for `connect()` and a second layer (FR-010) |
| `tests/closures/bxdf_layout_c17.c`, `test_bxdf_layout.cpp` | 1.1.0 offsets |
| `tests/visual/determinism-scenes.cmake`, parity lists | the 33 entries and the 3 parity scenes |
| `tests/CMakeLists.txt` | `add_subdirectory(networks)` |
| docs | `CLAUDE.md` (gotchas 24, 40, 41, new gotcha 52, Testing line for `-L networks`), `DEVNOTES.md`, `RIB_GUIDE.md`, `BINDINGS_GUIDE.md`, `CLOSURES.md` (Bxdf 1.1.0, connected parameters), `DOMAIN_BOUNDARIES.md` (DB-018 narrowed, spec 034, date), `docs/site/content/manual/reference/closures.md`, `_index.md`, spec 025's and 033's "Spec 034 must revisit" notes closed |

**Structure Decision**: the single-project layout of the repository. Shading owns groups and their execution (`src/libshader/shading/`), the Bxdf step stays in
`src/libshader/closures/`, the statements stay in the Scene Interface and the renderer core, and the tests get their own suite directory like `tests/closures/`.

## Phases for tasks.md (each ends with `ctest -L architecture` and a pause for the maintainer)

1. **Setup**: `tests/networks/` skeleton, label, shaders target; `gen_scenes.py`; the starting tree's oracle record (background, `-j2`).
2. **Foundational (Infra and Scene Interface, US1 grammar)**: `CONTAINER_REFERENCE`, the grammar and `parseReference()`; ribOut's writer and the primitive
   message; `Pattern` through RIB, C API, back-ends, bindings, preview. Tests first: grammar, `parseVariable()` still refusing `reference` at the existing sites,
   round trip, bindings.
3. **US1 scope and refusals**: `RiPatternV`, the split, the builder's checks, the six refusing statements, the key rule. Tests: scope (US1.1 to US1.6, US1.9),
   the refusal table (US4), keys (US4.6).
4. **US2 groups**: `CShaderNetwork`, `CShaderGroup`, assembly, `runShaderNetwork`, isolation, the moved gate; `RiSurfaceV`/`RiDisplacementV`. Tests: probes,
   formats, isolation, derivatives, time, identity, messages, hooks, lazy (US6).
5. **US3 Bxdf**: 1.1.0, built-ins, `buildBxdfNetwork`, `runBxdfStep`, clamp, hooks. Tests: trees, clamp, IR-026 identity, modes.
6. **US5 identity and determinism**: parity scenes, 33 sweep entries, the oracle check, the everyday set and the full sweep on macOS, then Linux.
7. **Documentation and registry**: the docs listed above, `Network_DocPaths`, DB-018 narrowed, the CLAUDE.md gotcha.

## Risks

| # | Risk | Mitigation |
|---|---|---|
| K-1 | A site hands the `CShaderGroup` to a backend (`static_cast` to `CProgrammableShaderInstance`: undefined behaviour) | the three backend-reaching sites are listed (R1) and take `terminalOf()`; a debug assert in the group's `illuminate`/a test that runs every site with a group (`Network_SitesTakeGroup`) |
| K-2 | A node's global write leaks (a global with no usage bit) | the global-copy table is derived from the compiler's global list (`rslo.cpp:1169-1196`), `Network_Isolation_*` writes every one of them |
| K-3 | The gate is reopened by a nested node run under `closures` | `LightingGate` saves and restores; `NetworkBxdf_ModesNotGated` and a nested-gate unit test |
| K-4 | IR-026 identity breaks through `usedParameters` (derivative bits change `du`/`dv`) | the Bxdf network's bits only with a consumer (R12); `NetworkBxdf_NoConsumerIR026Identity` on three hiders and both formats |
| K-5 | A JIT defect (GitHub #8 and kin) shows as a format-mix failure | reported against the existing issue; the probe is not bent around it, no tolerance |
| K-6 | `CONTAINER_REFERENCE` reaches a `switch (container)` with a `CODE_BUG` default | only `parseReference()` produces it and only the split and ribOut's writer call it; `Network_Refusal_Primitive`, `_Declare`, `_Attribute`, `_Option` pin today's "not declared" at the other sites |
| K-7 | Spec 058 or 060 merges first and touches `shade()` | rebase; `runShaderNetwork` is a separate member, the `shade()` sites are not edited |
| K-8 | The sweep grows by 33 entries (time) | probe scenes are small (64 x 64, one sample per pixel); the added time is measured in phase 6 and recorded in `perf.md` (not estimated here) |
| K-9 | With no `FrameBegin`, a pre-world `Pattern` node and the world's default surface share instance ordinal 0 and so an instance key (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader) (`RiWorldBegin` resets `shaderOrdinal`; a pre-world `Displacement` does the same today) | inherited, not changed (FR-021): pinned by `Network_Keys_PreWorldSharesOrdinal` (T044); T113 drafts an issue for the maintainer |
| K-10 | A newer-minor registry test case no longer tests a newer minor once the host is 1.1.0 | `Bxdf_Registry_*`'s case uses 1.2.0, the third named expectation change (T074) |
| K-11 | `reference` becomes a keyword of the variable grammar and breaks a parameter named `reference` | the scanner recognises it only in `parseReference()` mode (T029); `Reference_ParseVariableRefuses` includes `"float reference"` |

## Maintainer decisions (2026-12-03: O-1 to O-6 approved as recommended)

No question is open. Each decision is encoded in research.md and in the artifacts named.

| # | Decision | Encoded in |
|---|---|---|
| O-1 | Primitive variables bind to the terminal layer only; `findShaderParameter` does not search the nodes (a node parameter's `entry` belongs to the node's frame, and `pl.cpp` would write it into the terminal's). spec.md FR-016 corrected to match. | R6; contracts/hooks-and-messages.md; spec.md FR-016 |
| O-2 | A connected `ior` at or below 0 (`dielectric`, the exclusive minimum marked by `connectable` = 2) is clamped to `nextafterf(0, 1)`. | R11; contracts/bxdf-1.1.md; data-model.md `SBxdfConnection` |
| O-3 | `ColorSamples` converts RIB literals only; a connected colour is used as the shader computed it. | R11; contracts/bxdf-1.1.md; RISpec table row 4 |
| O-4 | Test shaders live in `tests/networks/shaders/` (suite-local, outside the 137-shader checks), not `tests/shaders/probes/`. | R15; contracts/checks-and-tests.md |
| O-5 | A parameter given twice in one statement (two references, or a reference and a literal) refuses the statement. | R9; contracts/reference-parameters.md row 5 |
| O-6 | A second `shader()`/`node()` call in one builder group is a caller error (`CODE_BUG`); a group's other layers are pattern nodes named through `connect()`. | R13; contracts/shader-group.md |

## Complexity Tracking

No constitution violation to justify.
