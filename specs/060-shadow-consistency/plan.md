# Implementation Plan: shadow() Consistent with the RISpec, Pixar's Ray-Tracing Note and Pixie

**Branch**: `060-shadow-consistency` | **Date**: 2026-12-03 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/060-shadow-consistency/spec.md` (GitHub #286), clarified 2026-12-01 (the maintainer's seven
decisions) and 2026-12-02 (clarify answers). Tree: the worktree with master `13f58c75` merged (#291's scale-free `Ng` fallback; before it #288's probe-depth gate, #290's test-shader split, #283, the Os
fold of eight surface shaders). Folds in #276, #274, #271 (its `shadow()` half only), #148, #104, #256, #265; #279 is an overlap.

## Summary

One `shadow()` for every shader type, in `.rslo` and `.slo`, on every camera hider:

- **The traced form's far end is the light's position** (decision 1, #276). One Shading helper decides the side from the *executing shader's
  type first* and the light loop second: `Ps - L` in a light, `Ps + L` on a receiver's `illuminance` pass, `Ps + L * D_w` for a distant light
  (a new `CShadedLight::distant` flag; the saved unit `L` is untouched), none outside every light state (#236's answer 0). The origin stays the
  argument point; the footprint and the volume side come from the corrected far end. A bound area light's far end is its sampled point with no
  extra code (`Ps + L`). Research R1, R2.
- **`solar`** (decision 3, #274): `L` inside the block is at least the world-bound diagonal long, bit-identical to today wherever today's vector
  already reached (power-of-two scaling); `solar(axis, angle)` takes the direction in its cone closest to the receiver's head-on direction;
  `solar()` is a cone of PI. R3, R4 (Q1, approved).
- **Parameters and forms** (decisions 2 and 4): a `shadow()`-only lookup class; every Table 15.2 parameter and `transmission()`'s set
  accepted, none refused; `"bias"` reaches the map's depth comparison only, the traced rays take `Attribute "trace" "bias"`; `sblur`/`tblur`
  honoured by the map lookups; the four-point form for maps (four corners) and traced calls (centroid, extent footprint), with two new JIT entries.
  R6, R7, R8.
- **Deprecations and the compiler warning** (decision 5, #271's shadow half): `shadow("shadow", ...)` and `"sampleBase"` warn once per shader;
  `oshader` warns once per call site for a literal traced call outside every `illuminance` of a non-light shader, following inlining; no byte
  changes; the two #236 shaders that make the misplaced call on purpose are named exceptions. R7, R9 (Q2, approved).
- **The frame-static decision** (decision 6): a load-time per-shader fact, "the time globals the shader names", reaches the core through the
  existing State hook; calling `shadow()`, `environment()`, `transmission()` or `visibility()` no longer makes a still frame non-static. No
  `usedParameters` bit and no pinned byte changes; the `.slo` carries an optional metadata node for shaders that name `time` (none pinned), and only
  such a module records format 2.2.0. R5 (Q3, approved).
- **Maps** (#104, #256, #265): one texture family per kind; tiled TIFF reads; a TIFF recognised by content under an unknown suffix; a failed
  read writes no map; #256's map is compared with one made from the same data read as strips. R10, R11 (Q4, approved).
- **Tests that test something** (decision 7, #148): the two probes trace inside `illuminance` with a light and an occluder; #148 is verified on
  the starting tree in a Debug build and recorded as fixed by `ba7a51ca` (spec 056) if it passes there. R12, R13.
- **Documents**: the site's `shadow()` pages, the volume statements, `CLAUDE.md` gotchas 25, 36, 48, 50, `DEVNOTES.md`, spec 059's text;
  the interior-and-exterior page's wording handed to the docs session. R16.

- **Every ray 060 adds is depth-limited (design rule, after #288).** A traced `shadow()` (one-point and four-point, light side and receiver
  side) builds `CTraceLocation`s and hands them to `traceTransmission`, which shoots them as bundles through `libshader::traceBundle`; the
  bundle path is gated by `enterRayLevel()` at `Option "trace" "maxdepth"`, and a refused bundle answers every ray as a miss, so the call
  answers 0 (unshadowed), unchanged. `shadowEndpoints` computes points and traces nothing. Any ray code 060 adds that does not go through a
  bundle (none is planned) must call the gated `libshader::traceRay`/`ITracer::traceRay` (or `occluded`), never `CHider::traceRayImpl`, the
  ungated body that only the bundle's continuation rays, the camera depth probe and the photon bounce use (it is a protected Hiders member,
  out of Shading's reach in any case). R17.

No services-version step, no edit of `situation.cpp` or `shadingProducer.cpp`: no shared file with spec 058 (R15).

## Technical Context

**Language/Version**: C++20 (`-Werror`), C17 headers untouched; the RSL compiler's grammar and code generation (`src/libshader/compiler`);
CMake >= 3.19.

**Primary Dependencies**: no new dependency. libtiff (existing, mandatory) gains a tiled read path; LLVM (existing) gains two declared entries.

**Storage**: N/A, memory only. Recorded files touched: the spec 026 trace replay recording (after approval), `jit_pl_envshadow_probe`'s
references, the oracle records under `specs/060-shadow-consistency/oracle/`. The new test shaders are suite-local (`tests/shadow/shaders/`, Q5): the
137-shader set and its references do not change.

**Testing**: ctest, in existing labels where they fit:
- `shadow276` (the ported 40 probes, rewritten; they are raytrace and reyes x two formats and do not include `hits` variants, which 060 adds on the raytrace cases, and no zbuffer variants, which 060 adds on the `surface_*` and `solarcone` cases) and a new selection label `shadow060` (offset, volume, solar cone,
  parameter matrix, four-point, deprecations, maps, same-name), all `test_pixel_probe` exact pixels against hand-computed values;
- `libshader`/`rslcompile` (the compiler warning, the no-new-warning sweep, table drift, the emitter shape checks);
- `cellshading` (`ShadingTime_*` stratum counts, both formats), `shading_parity` (the `envshadow` probe), `closures`/`closuremode` (the gate
  probe), `shading_contract` (#148's nested test, the trace replay), `imageio`/`texture_tile` (tiled read, content test, refusal fixtures);
- `volume`, `determinism-sweep` (new entries: the surface-side and solar-length scenes, 3 hiders x 2 formats; 915 entries on the merged tree,
  #288 added none), `architecture`, `probe_depth` (#288's 8 `ProbeDepth_*` tests: `visibility()`, the float `trace()` and the occlusion
  probes at maxdepth 0, 1, 2 in both formats; 060 changes none of those calls, so they must stay green unchanged), and the pinned-byte checks as guards.

**Target Platform**: macOS (Apple Silicon, vcpkg), Linux (Ubuntu 24.04, GCC 13, `-Werror`).

**Project Type**: renderer and its shader compiler (libraries plus CLIs).

**Performance Goals**: no measurable change for scenes that do not use the changed constructs. Per traced `shadow()` call: one side test and one
far-end computation per point (in place of today's `D - L`). A still, open-shutter frame whose shaders call one of the four builtins becomes up to
17 times cheaper to shade (decision 6). A receiver-side traced `shadow()` adds one ray set per receiver point per light (and, with `cells`, per
hidden cell vertex: #279, measured in M8, not fixed).

**Constraints**: constitution Principle VIII (no new edge, allowlist unchanged); RISpec 3.2 first, the PRMan 13.5 section 15 and rayintro where
the spec says so; no threshold widened, no test disabled; every moved reference approved one by one; no task depends on a merge; every pinned
compiled byte unchanged except `jit_pl_envshadow_probe` (FR-030); the `L`/`Cl`/`Ol` half of #271 out of scope.

**Scale/Scope**: about 25 source files across Shading, the compiler, Texturing, Graphics State and the core; 10 test shaders (5 ported from fix/276, 5 new); about 60 new
tests; 10 documentation files.

## Constitution Check

*GATE: passed before Phase 0; re-checked after Phase 1 (below).*

- **I. Clean code**: the end-point rule and the solar rule are one helper each, shared by both backends (the precedent of `specularTerm.h`); the
  shadow-only parameters live in their own lookup class instead of conditionals in the shared one.
- **II. Language**: C++20 only; no extension.
- **III. TDD**: every user story starts from failing probes: the ported `Shadow276_*` set is red on the starting tree (M1); the static-frame
  stratum counts, the parameter matrix, the four-point form, the compiler warning, the map tests and the same-name test are written red first.
  #148's test is expected green on the starting tree and is recorded as a verification, not a fix (spec US7-4). "User approved" is met by the maintainer's approval of tasks.md, which lists every test, and by the pause at the end of each phase, as in specs 035, 040, 054 and 057 (decision at the analyze stage, 2026-12-04); no extra pause sits between a phase's red evidence and its implementation.
- **IV. CLI**: `oshader` keeps its exit codes (a warning is exit 0) and prints the new warning in its text and JSON diagnostics.
- **V. Dependencies**: none added.
- **VI. Platforms**: macOS and Linux validation (SC-009).
- **VII. Site**: the `shadow()` pages are rewritten in `docs/site` (FR-031).

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] Domains touched are named: **Shading** (the traced `shadow()`, `solar`, the lookups, the deprecations, the `CShader` facts, the JIT
      entries, and the shader compiler under `src/libshader/compiler`); **Texturing** (`TextureOpt` blur fields, the shadow lookups, the families,
      the TIFF reader, the content test, `texmake`); **Graphics State** (`SShaderParameterHooks::timeGlobals`, `CAttributes::timeGlobals`); the
      **renderer core** (`rendererFrame.cpp`'s `noteObject`); **Hiders** by one line (`photon.cpp` initialises the new `CShadedLight` field it
      already allocates). Geometry, Transport, Scene Interface, Display Outputs, Shader DSO Operands and Geometric Procedures are not edited.
- [x] No new cross-domain dependency: Shading to Texturing through `textureSystem()` (existing), Shading implementing a State hook (existing
      pattern, gotcha 24), the core reading `CAttributes` (existing), Hiders using a Shading type they already use. The allowlist gains nothing
      (FR-033).
- [x] Every altered cross-domain interface is specified: `contracts/internal-interfaces.md` (`SShaderParameterHooks`, `TextureOpt`,
      `CShadedLight`).
- [x] No hider-specific special case: the far end, the `solar` rule and the frame decision are decided in Shading and the core, the same on every
      hider.
- [x] No plug-in interface changes (display, shadeop, dlo, implicit). The `.slo` format's optional MINOR addition (2.2.0, only for a module carrying the node) follows semver (Q3);
      `kRendererServicesVersion` is unchanged (R15).
- [x] Registered violations: none touched (`DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`).

**Gate result**: PASS. Re-check after Phase 1 design: PASS (the design adds no edge).

## Project Structure

### Documentation (this feature)

```text
specs/060-shadow-consistency/
├── spec.md
├── plan.md                         # this file
├── research.md                     # Phase 0: decisions R1-R16, measurements M1-M10
├── data-model.md                   # Phase 1
├── quickstart.md                   # Phase 1: validation scenarios
├── contracts/
│   ├── shadow-builtin.md           # the RSL contract (forms, far end, parameters, diagnostics)
│   ├── solar.md                    # L inside solar, the cone
│   ├── compiler-diagnostics.md     # the oshader warning
│   └── internal-interfaces.md      # Principle VIII rule 6: every changed interface
├── checklists/requirements.md      # from specify
├── tasks.md                        # Phase 2 (speckit-tasks, not this stage)
├── validation.md                   # implement: the measured lists, the approvals
├── docs-handoff.md                 # implement: the interior-and-exterior wording for the docs session
├── claude-md-draft.md              # implement: the CLAUDE.md, DEVNOTES and spec 059 text
├── oracle/                         # implement: the oracle records (before, per phase, final)
└── tools/                          # implement: the oracle copy, the FR-006/FR-010 inventory script, gen_scenes.py, the page-image hashes
```

### Source code (repository root)

```text
src/libshader/shading/
├── shadowRay.h, shadowRay.cpp      # new: shadowEndpoints() (R1); takes over shadowLightState()'s #236 answer, warning and once-flag (the member is removed)
├── solarCone.h                     # new: solarDirection() (R3, R4)
├── shaderFunctions.h               # SHADOWEXPR*: the helper, CShadowLookup, traced bias, deprecation; Shadow{Float,Color}4 rows (R8)
├── shaderOpcodes.h                 # SOLAR1/SOLAR2 begin through solarDirection; ILLUMINATEEND/SOLAREND write `distant`
├── execute.cpp                     # saveLighting and the ambient entry write `distant`
├── shading.h, shading.cpp          # CShadedLight::distant; jitEnvironment (helper, CShadowLookup, bias); jitSolar{,0}Begin; jit{Illuminate,Solar}End;
│                                   #   the ambient entries; the four-point JIT path; textureOptions() fills bias/sblur/tblur
├── shaderPl.h, shaderPl.cpp        # CShadowLookup; CTraceLookup's new names and the sampleBase warning; libshader::traceBias
├── shader.h, shader.cpp            # CShader::timeGlobals, deprecationWarned; CShaderInstance::timeGlobals()
├── rslo.y                          # the .rslo loader fills timeGlobals from global operands
├── sloLoader.cpp                   # reads openrender.shader.timeglobals; the compatibility rule
├── shaderParameters.cpp            # the timeGlobals hook member
└── rslOps.h, rslOps.cpp            # op_shadow4_f, op_shadow4_c
src/libshader/compiler/
├── rslo.cpp, rslo.h                # shadow f=SFpppp!, c=SFpppp!; CScriptContext::illuminanceDepth; a warning-at-location helper
├── expression.cpp                  # CIlluminationLoop::getCode depth; CBuiltinExpression::getCode warning (R9)
├── llvmEmitter.cpp                 # shadow branch: one/four-point dispatch, op_shadow4_*; the timeglobals node
└── builtinTables.cpp               # regenerated (--emit), never hand-edited
src/common/sloFormat.h              # SLO_FORMAT_MINOR 2 and its history line (2.2.0, only for a module with the timeglobals node; Q3)
src/ri/state/shaderParameterHooks.h # timeGlobals member
src/ri/state/attributes.h, .cpp     # CAttributes::timeGlobals, recomputed with usedParameters
src/ri/render/rendererFrame.cpp     # noteObject reads timeGlobals
src/ri/hiders/photon.cpp            # the photon-hook CShadedLight writes distant = false (one line)
src/ri/texture/
├── textureSystem.h                 # TextureOpt::sblur, tblur
├── texture.cpp                     # shadow and deep-shadow lookups use sblur/tblur
├── textureSystem.cpp               # two families (#104)
├── imageInputTiff.cpp              # tiled read (#256)
├── imageInput.cpp                  # TIFF content test for an unknown suffix (#265)
└── texmake.cpp                     # a failed readImage writes nothing
tests/
├── shadow/CMakeLists.txt, shadow/shaders/   # new suite (Q5, as spec 034's tests/networks/): the 10 test shaders (5 ported from fix/276, 5 new), compiled into the build tree,
│                                   #   one directory per format and the mix-slolight/mix-rslolight directories; never in the 137-shader set
├── shaders/probes/jit_pl_envshadow_probe.sl and its references (shaders/references/, src/libshader/tests/reference/{macos,linux}/shaders.sha256)
├── shadow/ (scenes)                # the fix-276 material ported and rewritten (Shadow276_*), plus the Shadow060_* scenes
├── visual/CMakeLists.txt           # includes; the envshadow cases (light, occluder, engaged lists, raytrace_tracebias)
├── closures/shaders/cl_gate_probe.sl and its scene
├── cellshading/                    # ShadingTime_* stratum tests (both formats)
├── shading_contract/               # the nested #148 tests ShadingContract_NestedTransmission and ShadingContract_NestedShadow (a traced-shadow twin of sit_transmit); the replay re-records (twice) after approval
├── rslcompile/ (or libshader/)     # Compiler_ShadowOutsideIlluminance, Compiler_NoNewShadowWarnings, the emitter shape test
└── unit/image_input/, unit/imageio/ # tiled TIFF read, a TIFF under ".z", the refusal fixtures unchanged
docs/site/content/manual/reference/{sl-functions,attributes,raytraced-shadows-and-reflections,raytracing-in-sl,solid-csg-operations}.md
docs/site/content/manual/tutorials/{raytraced-shadows,soft-raytraced-shadows}.md
docs/site/content/references/renderman-rispec.md
CLAUDE.md, DEVNOTES.md, specs/059-light-globals-in-blocks/ (text only, in the documents phase)
```

**Structure Decision**: the existing layout; two new Shading files (`shadowRay.{h,cpp}`, `solarCone.h`), everything else edits in place.

## Implementation outline (for the tasks stage)

Each phase ends with `ctest -L architecture`, the pinned-byte checks and the oracle diff, and stops for the maintainer's review (project rule).

1. **Baselines (no source or test change)**: the oracle on the starting tree (M3); the Debug JIT-off tree built; the page-image hashes; the FR-006/FR-010 inventory script (`tools/`), whose output goes into `validation.md`;
   `oshader` stderr over every shader (M9 "before").
1b. **Foundational (tests only)**: the suite `tests/shadow/` (Q5) and the red-tests option `OPENRENDER_060_RED_TESTS`; the `Shadow276_*` material ported and run red (M1); #148's nested tests
   (`ShadingContract_NestedTransmission`, `ShadingContract_NestedShadow`) run on the starting production code in the Debug JIT-off tree (M7).
2. **US1 the far end** (R1, R2): `shadowRay`, `CShadedLight::distant`, both backends; `Shadow276_*` green; the offset and volume probes; the
   area-light and distant-light receiver cases; the mixed-format cases (`Shadow060_mix_*`, R13b). Trace replay measured (M5). `cl_gate_probe` is redefined at the end of this step (R13), so the compiler warning of step 5 meets no unnamed shader (analyze finding H1).
3. **US2 solar** (R3, R4): `solarCone.h` in the four entries; `Solar_PowerOfTwoBitIdentity` written first; the `solarlen_*` cases, the cone
   parity scene; `-L volume`.
4. **US3 parameters and forms** (R6, R7, R8): `CShadowLookup`, `CTraceLookup`'s names, the `TextureOpt` blur fields, the traced bias, the
   four-point form (compiler, engine rows, regenerated tables, JIT entries, emitter dispatch); the parameter matrix in both formats.
5. **US4 deprecations and the warning** (R7, R9): runtime warnings, the compiler warning and its tests; M9 "after".
6. **US5 static frames** (R5): `CShader::timeGlobals` (both loaders), the emitter node, the hook member, `CAttributes`, `noteObject`; the stratum
   tests; the oracle diff names any scene that became static.
7. **US6 maps** (R10, R11): families, tiled read, content test, failed-read handling; M6.
8. **US7 probes** (R12, R13): `jit_pl_envshadow_probe` (re-captured on each platform after approval), the mutation runs of both probes; the #148
   record.
9. **US8 documents** (R16): the site pages, the page images measured before and after (the docs session re-renders a moved one), `docs-handoff.md`, `claude-md-draft.md` drafted, authorized by the maintainer, then applied.
10. **Validation**: the determinism sweep (`-j2`), `-L volume`, the everyday run, `-L architecture`, then Linux (ssh, remote `cpujob -j2`, a
    per-spec tree), the oracle's final list, M8's #279 share; `validation.md` complete.

## Expected image and byte changes (to be confirmed by measurement)

| Change | Cause | Expected | How it is measured |
|---|---|---|---|
| `jit_pl_envshadow_probe` `.rslo`/`.slo` bytes and its `shaders.sha256` lines, both platforms | decision 7 (FR-030) | moves | `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`; re-captured after approval |
| The 10 test shaders (5 ported, 5 new) | suite-local (Q5) | no reference in the 137-shader set; compiled per test | none of the pinned checks sees them |
| `.slo` of unpinned test shaders that name `time` (`cell_time_*`, `cell_space_surface`, `cv_globals`, `cm_bind_*`, `sit_marker`, `implicit_hit_time`, `probe_init`) | the `timeglobals` node (R5) | moves; not pinned | listed in `validation.md` |
| `builtinTables.cpp` | four-point rows | regenerated | `LibShader_CompilerTableDrift` |
| Spec 026 trace replay, `replay_shadow` shape 2 | FR-006 (the far end is `Ps - L`, not `D - L`; the origin is the argument point, as before) and decision 2 (`"bias", 0.03`) | moves | `ShadingContract_TraceReplay_*`; re-recorded after approval |
| `ShadingParity_JitPL_envshadow_raytrace_*` | decision 7 (the scene gains a light and an occluder; `raytrace_bias`'s engaged list) | redefined | the cases' own parity checks |
| `ClosureMode_Gate_*` | decision 7 | redefined | its own checks |
| `Shadow276_*` | decision 1 (surface cases inverted) | redefined | hand-computed pixels |
| Images of still, open-shutter scenes whose shaders call one of the four builtins | decision 6 | none found by the spec's scan of every RIB; scenes built in C++ or by generators unknown | grid-shade observer (`ShadingTime_*`), oracle, sweep |
| Images lit by `solar(axis, 0)` where the old `L` fell short, with a traced light-side `shadow()` | decision 3 | none known (no RIB passes `"raytrace"` to `shadowdistant`) | oracle, `-L volume`, sweep |
| Images lit by `solar(axis, angle > 0)` or `solar()` on the camera path | #274 | none (inventory: all angle 0; `solar()` only in the photon tests, under the hook) | oracle |
| Scenes with an `Interior`/`Exterior` shader and a receiver calling a traced `shadow()` | decision 1 (the side follows the corrected direction) | none known (no shipped surface calls it) | oracle, `-L volume`, sweep |
| `MakeShadow` output of the #256 reproduction | R11 | equal to the map made from the same depth data read as strips (Q4) | `cmp` against that map |
| The four site page images (`raytraced-shadow-opaque`, `raytraced-shadow-opacity`, `soft-shadow-1-sample`, `soft-shadow-64-samples`) | FR-006 (they pass `Ps`, so probably unchanged) | measured before and after; a moved one is reported to the docs session, which re-renders it | SHA-256 of a render of each page's scene (tasks T015, T146) |
| Everything else | | byte-identical | oracle (925 scenes), pinned-byte checks |

**FR-006 inventory (lights passing a point other than `Ps`)**, from a grep of every `.sl`/`.slh` under `shaders/`, `tests/`, `examples/`,
`docs/`: only `tests/shading_contract/replay/shaders/replay_shadow.sl` shape 2 (`Ps + vector(0.1, 0.2, -0.3)`, with `"bias", 0.03`). Every shipped
light passes `Ps` (`shadowpoint`, `shadowspot`, `shadowdistant`, `uberlight`, `mtorDirectionalLight`), and so do the test lights (`cm_shadow`,
`volume_shadow_light`, `shadow_maxdist_light`, `shadow_prelight_light`). Surface callers pass `P`, which equals `Ps` under `illuminance(P)`. The
script in `tools/` re-runs this inventory at implement time, generated scenes included, and its output goes into `validation.md`.

**Runtime warnings that will appear in existing tests**: `"sampleBase"` in `jit_pl_trace_probe` and `convergence_arealight` (pinned probes, not
edited: they now cover the deprecated spelling). Any test that asserts an empty stderr for them is found in phase 5 and listed for approval.

## Spec 058 (#267), running in parallel

No file is shared by design: 060 does not edit `situation.cpp` or `shadingProducer.cpp`, and does not step `kRendererServicesVersion` (R15). A
receiver-side traced `shadow()` is an ordinary transmission ray under today's `Shadow` row (gotcha 35), which 058 does not change. If 058's
implementation edits `shading.cpp` or `executeMisc.cpp`, 060's edits there are confined to `jitEnvironment`, `jitSolar*`, `jit*End`, the ambient
entries and `textureOptions()`; whichever spec merges second re-runs its own probes on the merged tree.

## Risks

- **R5's `.slo` rule for old modules**: a `.slo` compiled before 060 that both names `time` and calls one of the four builtins is judged as not
  naming it, so its frame may be decided static. Documented ("recompile"); the build recompiles every shader it ships.
- **The four-point emitter dispatch**: the IR keeps no prototype, so the emitter tells the forms apart by their point operands; a wrong guess is a
  compile failure (loud), never a silent misread. Covered by an emitter test of both shapes and a malformed one.
- **#256's map** is compared with a map made from the same depth data read as strips (Q4, approved), not with the old output, which may have
  come from an unread buffer.
- **Volume side flip**: a receiver-side traced ray now leaves toward the light, so a scene with `Interior`/`Exterior` and such a call changes; none
  is known; the sweep and `-L volume` measure it.
- **#279 cost**: a receiver-side traced `shadow()` with `cells` traces from hidden cell vertices too; measured (M8), workaround documented, not fixed.
- **The light cache and #273**: the `solar` direction now depends on the receiver's `Ns` and `costheta`, and GitHub #273 (the light cache compares `costheta` through an old pointer) is open, so a stale cached light would give a wrong `L` silently. 060 does not fix #273. `Shadow060_mix_solarcone_*` carries a two-loop case with different cone angles (T056); a red result there is reported, never worked around by a tolerance.
- **#288 (merged, settled)**: `CHider::traceRay` (the `ITracer` probe entry: `visibility()`, the float `trace()`, the `occlusion()`/
  `indirectdiffuse()` probes, `occluded()`) now refuses a probe at `maxdepth` like a bundle, with the ungated body in the protected
  `CHider::traceRayImpl` and the question in `CHider::probeRefused()`; `tracer.h` changed a comment only and `kRendererServicesVersion` is
  still 2.7.0. A traced `shadow()` and `transmission()` never used that path (they go through `traceTransmission`'s bundles, gated by
  `enterRayLevel()` before and after #288), so no step of this plan changes; the design rule above keeps it so. A bound area light's
  visibility probe (`occluded()`, spec 057) is now refused at `maxdepth`, which 060 does not touch. Guard: `-L probe_depth`.
- **Cross-backend light state**: `distant` and the `solar` direction are written by the light's backend and read by the receiver's; the mixed-format
  cases (R13b) are the guard, since single-format probes cannot see a drift.
- **The whole-sphere test in R4** reads the receiver's `costheta`, which the two backends produce differently for the axis-less `illuminance(P)`
  (exactly -1 against `cosf((float)PI)`); it uses a tolerance (`<= -1 + 1e-6`), never an exact comparison, and the mixed cases cover it.
- **New scratch slots**: `textureOptions()` reads `textureParams.bias`, `sblur`, `tblur` for every texture-family lookup, so every texture-family
  `init` sets them (data-model section 4), or a non-shadow lookup would read indeterminate floats.
- **The power-of-two claim behind Q1** is proved by a unit test before the rule lands (R3); if it fails, the work stops and the maintainer is
  asked again (the alternative is recorded in R3).

## Maintainer decisions on the plan's questions (2026-12-03, all as recommended)

- **Q1 (R3, R4)**: `L` inside `solar(axis, 0)` is today's vector lengthened by powers of two until it is at least the world-bound diagonal (bit-identical
  where it already reached); a cone takes the direction closest to the receiver's head-on direction; `solar()` with no arguments is a cone of PI.
- **Q2 (R9)**: `shadow_nolight_surface.sl` and `shadow_afterloop_surface.sl` (#236) are named exceptions to the new compiler warning, and a test
  asserts that each prints it once per call site (two warnings each: lines 7 and 8, lines 8 and 9). `cl_gate_probe.sl` is not an exception: it is moved inside `illuminance` at the end of Phase 3 (analyze finding H1).
- **Q3 (R5)**: the `.slo` format records 2.2.0 only for a module that carries the `openrender.shader.timeglobals` node; every other module keeps its
  bytes and its recorded version.
- **Q4 (R11)**: #256's `MakeShadow` output is compared with the map made from the same depth data read as strips.
- **Q5 (R14, R13b)**: the new test shaders go in a suite-local directory (`tests/shadow/shaders/`, as spec 034's `tests/networks/shaders/`), not in
  `tests/shaders/probes/`, so the 137-shader set stays as it is; the mixed-format cases keep their own build directories.
- **Q6 (R15)**: 060 does not step `kRendererServicesVersion`; spec 058 takes 2.8.0.

No question is open.

## Maintainer decisions at the tasks stage (2026-12-04, all as recommended)

- D1 to D3: red tests behind `OPENRENDER_060_RED_TESTS` until their phase's green run; the trace replay re-recorded twice (after the far end, after the ignored `"bias"`); the Linux baseline and then the final tree in the one tree `openrender-060`.
- D4: `test_libshader_compiler_table_drift --emit` runs through `cpujob` after the maintainer confirms (a named exception to "never run a test binary directly").
- D5 to D7, D9, D10: no OIIO-on tree; `otexmake`'s exit status unchanged (#172 and #174 named only); the fix/276 shaders copied read-only with SHA-256s; helper extraction into `solarCone.h` allowed; the `.slo` compatibility rule a pure function.
- D8, document fixes: SC-004 limited to the 59 shipped shaders and the 78 probes (test shaders naming `time` move to `.slo` 2.2.0); `"sampleBase"` per research F5; the spec's base is master `13f58c75`; the shader count is 5 ported plus 5 new; the 40 `Shadow276_*` probes exclude the `hits` variants; the oracle records live in `oracle/`; the page-image step; the nested test names.

## Maintainer decisions at the analyze stage (2026-12-04, all as recommended)

- **A1**: the base is master `13f58c75`; T001 checks ancestry and an empty source diff against it and records the baseline hash that T162 and T164 read; `-L smallscale` joins the guard lists.
- **H1**: `cl_gate_probe`'s redefinition moves to the end of Phase 3, so the compiler warning of Phase 6 meets no unnamed shader; **H2**: the two #236 exceptions print one warning per call site, two each.
- **H3**: the Linux baseline export keeps `specs/` except `specs/060-shadow-consistency`; `.specify/` stays out.
- **H4**: approving tasks.md satisfies Constitution III's "User approved" (Constitution Check above); no extra pauses.
- **M1**: one precedence for the `solar` direction (research R4); a zero `Ns` (a volume step) takes `axis`.
- **M2 to M6**: the R17 grep repeats at the Phase 5 gate and the final audit (it bans only `traceRayImpl`); a four-point `maxdepth` case; a confirmation pause before the `--emit` run; a test that cannot compile yet lives in its own guarded executable; #273 recorded with a two-loop case; zbuffer joins the `surface_*` and `solarcone` pixel cases. **L1 to L3**: D8 named, three wording fixes, `shadowLightState()` removed, `oshader_all.py` a light job.

## Complexity Tracking

No constitution violation to justify.
