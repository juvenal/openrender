# Research: shadow() Consistent with the RISpec, Pixar's Ray-Tracing Note and Pixie (spec 060)

**Date**: 2026-12-03. **Tree read**: worktree `060-shadow-consistency` at `0f4692e4` (master `030623ab` merged: #290, #283, the Os fold), re-read the same day after
master `12e96f07` (#288, the probe-depth gate) was merged in: R17 and F1 record what that changed. Re-read on 2026-12-04 after master `13f58c75` (#291, the scale-free `Ng` fallback) was merged in: it changes nothing this research relies on (its edits to `shading.cpp` are line-for-line in `complete()` and `shade()`, and none is in a function 060 edits).
Everything below comes from reading that tree and the sources named in the spec. Nothing was built or run for this stage; every item marked
**measure** is a task of the implement stage, run through `~/.claude/bin/cpujob`.

The maintainer's seven decisions (#286) and the clarify answers (spec, Clarifications) are settled and are not reopened here. Each decision
below records what was chosen, why, and what else was weighed.

## Sources re-read for this plan

- **RISpec, PRMan 13.5 edition, section 13** (fetched 2026-12-03): `solar()` "specifies that light is being cast from all points at infinity
  (e.g., an illumination map)"; `solar(axis, angle)` "from only directions inside a cone"; the only angle text is the angle-0 example ("all
  rays from this light are parallel"). No length of `L` is given for `solar`. Inside `illuminate`, `L`'s length "is equal to the distance
  between the light source and the surface". Inside `illuminance`, `L` "points towards the light source, but may not be normalized".
- **The same edition, section 15**: `shadow()` has the one-point and four-point forms, float and colour; Table 15.2 lists `blur`, `sblur`,
  `tblur`, `width`, `swidth`, `twidth`, `samples`, `bias` (uniform float), `filter`; the `shadow()` entry does not mention ray tracing.
  `transmission(Psrc, Pdst, ...)` takes `samples`, `minsamples`, `samplecone`, `samplebase`, `bias`, `label`, `subset`, `hitmode`, `hitsides`.
- **rayintro** (as quoted in #286): `"raytrace"` uses `transmission()`'s mechanism, the ray's far end "is always the lightsource location",
  `"bias"` "is ignored for ray tracing" and `Attribute "trace" "bias"` applies.

## Code facts the design rests on (read, not measured)

- **F1. Where the traced ray is built.** Interpreter: `SHADOWEXPR_PRE`/`SHADOWEXPR`/`SHADOWEXPR_POST` (`src/libshader/shading/shaderFunctions.h`
  1984-2096) on top of `ENVIRONMENTEXPR_PRE`; JIT: `CShadingContext::jitEnvironment` (`shading.cpp` ~3632), reached from `op_shadow_{f,c}_v3`.
  Both set the origin `rays->P` to the argument point `D` and the far end `rays->D` to `D - L`, and both feed `traceTransmission`
  (`executeMisc.cpp` ~696) with `probeOnly` false, which samples between the two points, applies `rays->bias` at both ends and splits the rays
  into the Exterior and Interior bundles by `dot(dir, rays->sideN)`, shot with `libshader::traceBundle`. A traced `shadow()` and
  `transmission()` are therefore bundle traces, gated at `Option "trace" "maxdepth"` by `enterRayLevel()`; a refused bundle's rays are all
  misses (`CTransmissionBundle::postShade` adds the full multiplier), so the call answers 0. Only `visibility()` (`traceTransmission` with
  `probeOnly` true) and the float `trace()` are single-ray probes (`libshader::traceRay`), gated since #288 by `CHider::traceRay`.
- **F2. `Ps` inside a surface's `illuminance` is the light's position minus `L`.** `iterateLights` (`shading.cpp` ~2126) copies the
  `illuminance` position into the state's `varying[VARIABLE_PS]` before it runs any light (the lighting cache compares against it), and the
  light saves `-L` at the end of its block. So, in the surface, `Ps + L` is the light's position for a point light, the sampled emitter point
  for a bound area light (`iterateBoundAreaLight` keeps the receiver's `Ps`), and `Ps + unit` for a solar light (its end saves
  `normalize(-L)`). In a light, `Ps - L` is the light's position for `illuminate(from)`. Both backends share the varying table.
- **F3. Lights rerun with `currentLight` set.** A `diffuse()`/`specular()` inside an `illuminance` body calls `iterateLights`; on a cache miss
  the lights run while `ss->currentLight` still points at the loop's light. `shadowLightState()` tests `currentLight` first, which is right for
  "is there a light state" and wrong for "which side am I on". The executing shader's type (`currentShaderInstance->shaderDescription()->type`,
  set to the light while it runs and restored after) is the reliable side test.
- **F4. `solar` today.** `SOLAR2EXPR_PRE` and `jitSolarBegin` set `L = axis * dot(R, R)` (`R` the world bound's diagonal) and test only the
  receiver's `illuminance` cone (`ss->Ns`, `ss->costheta`); `thetaf` goes only to the illumination hook (#274). `SOLAR1EXPR_PRE` and
  `jitSolar0Begin` set `L = Ps`. `SOLAREND_PRE` and `jitSolarEnd` save `normalize(-L)`.
- **F5. Parameter binding.** `CEnvironmentLookup` (shared by `environment()` and `shadow()`, `shaderPl.cpp`) binds `filter`, `blur`, `width`,
  `swidth`, `twidth`, `fill`, then falls through to `CTraceLookup`: `samples`, `bias`, `samplecone`, `sampleBase` (capital B only), `maxdist`,
  `label`; anything else is `Unknown parameter`. `trace()` and `transmission()` use `CTraceLookup` directly; `occlusion()`, `indirectdiffuse()`
  (`COcclusionLookup`) and `gather()` (`CGatherLookup`) spell it `samplebase`. `textureOptions()` gives the map lookup `opt.bias =
  traceParams.bias`, whose default is the trace-bias attribute (`traceBias(attributes)`), so the map and the traced form share one slot today.
- **F6. The map lookup takes four corners.** `texSys->environment(tex, opt, pt, D0, D1, D2, D3, ...)` already filters over four points
  (`texture.cpp` ~1685 for the shadow map: bilinear over the corners, `opt.blur` jitter, `opt.bias` on the depth); the one-point form builds
  them with `environmentCorners`. The four-point form passes its points as the corners.
- **F7. `usedParameters`.** The `.rslo` loader computes it at load from the global operands (`var->usageMarker`, `rslo.y` ~549) and the
  opcode and function rows (`shaderFunctions.h` `DEFSHORTFUNC` flags); the `.slo` stores it as metadata (`openrender.shader.usedparameters`,
  `computeUsedParameters` over the IR's operand names and `kOpcodeParamTable` in `builtinTables.cpp`). All 32 bits are taken (`rendererc.h`).
  `complete()` fills `time` only when `PARAMETER_TIME|PARAMETER_DTIME` is set, and the four builtins read it for their rays.
- **F8. The frame decision.** `rendererFrame.cpp` `noteObject` sets `timeShader` from `attributes->usedParameters & (TIME|DTIME|DPDTIME)`;
  `CAttributes::usedParameters` is filled by Shading through `SShaderParameterHooks::usedParameters` (`src/ri/state/shaderParameterHooks.h`).
- **F9. `inShadow` (#148).** `traceTransmission` saves `inShadow` on entry and restores it (`executeMisc.cpp` 728, 860), and so does `shade()`
  (`shading.cpp` 688, 786); both came with commit `ba7a51ca` (spec 056). No `assert(inShadow == FALSE)` remains.
- **F10. The texture families (#104).** `CTextureSystem::handle` (`textureSystem.cpp`) looks a name up in one family, then loads a texture,
  an environment or (for `Info`) either, and inserts it under the name: one name, one object, whatever kind asked first.
- **F11. The depth-file path (#256, #265).** A `"shadow"` display converts its own file in place at frame end
  (`rendererDisplay.cpp` ~243, `RiMakeShadowV(name, name)`), so a later `MakeShadow` reads a tiled shadow map. `CTiffImageInput::readImage`
  reads scanlines only (`imageInputTiff.cpp` ~136), and `makeTexture`/`makeShadow` ignore `readImage`'s return value. `createImageInput`
  picks the reader by suffix with no fallback (`imageInput.cpp` 66-110), one table for both backends (spec 048, FR-023).
- **F12. The compiler's context.** Code generation runs `CIlluminationLoop::getCode` around an `illuminance` body and inlines user functions
  at `CFuncallExpression::getCode`; spec 059's checks run in the `collectingVariables` traversal with a per-node "reported" flag
  (`CBuiltinExpression::getCode`, `expression.cpp` ~1378).

## Decisions

### R1. The far end of a traced `shadow()`: one helper, the side from the executing shader (FR-001 to FR-007)

**Decision.** A Shading helper `libshader::shadowEndpoints` (new, `shadowRay.{h,cpp}` in `src/libshader/shading/`) decides the side once per
call and gives each point its far end, used by `SHADOWEXPR*` and `jitEnvironment` alike:

| Side | Test (in this order) | Far end |
|---|---|---|
| Light | the executing shader is a light (`SL_LIGHTSOURCE`) | `Ps - L` |
| Receiver | otherwise, `currentLight != nullptr` (a surface's or volume's `illuminance` pass) | `Ps + L`; `Ps + L * D_w` when the current light is distant (R3) |
| None | neither | the call answers 0, builds no ray, reads no `L`, warns once (#236, unchanged) |

`Ps` is the state's `varying[VARIABLE_PS]`; `D_w` is the length of the world bound's diagonal (R3). The origin stays the argument point
(`rays->P = D`, no origin guard), so the ray runs from the argument point to the light's position, also when the argument is not `Ps` (FR-006).
The far end's grid derivatives (`duVector`/`dvVector` of the end points) replace those of `D - L`, scaled by `swidth`/`twidth` as today, so a
surface-side ray and a light-side ray over the same geometry get the same footprint (FR-005). `sideN` keeps today's rule: `lightSideN` inside a
light loop, else the state's `N` (spec 056, gotcha 36); for a receiver-side ray it is therefore the surface's `N` and the volume of the side
the corrected ray leaves into attenuates it.

`shadowEndpoints` replaces `CShadingContext::shadowLightState()` (callers: `SHADOWEXPR_PRE` and `jitEnvironment`). The side `None` is #236's answer unchanged: 0, no ray, no read of `L`, and the warning with its present text and its once-per-process flag, which move into `shadowRay.cpp`; the member is removed.

**Why.** F2 makes `Ps ± L` the light's position on both sides with no new state for point and area lights; F3 forces the shader-type test
first; one helper keeps the backends from drifting (the pattern of `specularTerm.h`). A light passing its own `Ps` sees the same ray as today,
to the bit (`Ps - L` equals `D - L` when `D` is `Ps`).

**Alternatives.** (a) Keep `D - L` and add `2L` on the receiver side: wrong for an argument offset (FR-006) and for solar. (b) Store the light's
position on `CShadedLight`: needs per-vertex storage at every save site for what `Ps + L` already gives.

### R2. A light flag, not a longer saved `L`, for a distant light seen from a receiver (FR-004)

**Decision.** `CShadedLight` gains `bool distant` (next to `savedOl`), set to `true` by the end of a `solar` block and `false` by the end of an
`illuminate` block, in both backends, on fresh and on recycled entries; ambient and photon-hook entries (which are never a `currentLight`)
set it `false` because `ralloc` does not zero. A receiver-side traced call on a distant light ends at `Ps + L * D_w`.

**Why.** The saved `L` stays `normalize(-L)`: every surface and volume that reads `L` for a non-shadow purpose (spec 059's `lg_light_solar_cl`
volume probes sum `Cl * length(L)` and rely on a unit `L`) is unchanged, as FR-004 requires. `lightsource()`, `__nondiffuse` and `__nonspecular`
read `savedState[2 + i]`, which does not move.

**Alternative.** Stop normalising the saved `L`: changes every receiver that reads `length(L)` or an unnormalised `L` (the 059 probes first);
rejected.

**Save sites to edit** (all of them write the flag): `execute.cpp` `saveLighting` (interpreter) and its ambient entry (~415);
`ILLUMINATEEND_PRE`, `SOLAREND_PRE` (`shaderOpcodes.h`); `jitIlluminateEnd`, `jitSolarEnd`; the ambient entries in `callAmbient` (~2362) and the
second ambient site (~2583); `photon.cpp` (~191).

### R3. The length of `L` inside `solar` (FR-008, decision 3)

**Decision (approved by the maintainer, Q1, 2026-12-03).** Inside a `solar` block `L` points along the light's direction and is **at least
as long as the world bound's diagonal `D_w`**; its exact length is not part of the contract (RISpec defines none). Implementation:

- `solar(axis, 0)`: `L = axis * (d2 * 2^k)`, `d2 = dot(R, R)` as today and `k >= 0` the smallest integer with `|axis| * d2 * 2^k >= D_w`.
  Where today's vector already reached (`k = 0`) it is bit-identical to today; where it fell short (a scene under about one unit across, or a
  short `axis`) it is doubled until it reaches. Scaling by a power of two commutes with IEEE rounding, so the receiver's saved
  `normalize(-L)` is bit-identical to today's in every scene: no receiver image moves through `L`.
- `solar(axis, angle > 0)` and `solar()`: `L = u * D_w` with `u` the unit direction of R4 (no earlier behaviour to keep: #274 and the
  degenerate `L = Ps`).
- A zero-length `axis` is treated as `solar()`; a world bound of zero size uses `D_w = 1`.
- A traced `shadow()` inside the block ends at `Ps - L`, which is past the world bound from any point inside it.

**Why.** It satisfies FR-008 (always reaches, any scale, any axis) with the smallest image footprint: only light-side traced shadows in scenes
where the old vector fell short change (the defect itself), and the volume segments of a solar shadow ray change only there.

**The claim is tested, not assumed.** A phase-4 unit test (`Solar_PowerOfTwoBitIdentity`) runs both save paths (`normalizev` of the interpreter's
`SOLAREND_PRE` and `jitSolarEnd`'s `1/sqrtf` loop) over oblique axes (random directions, short and long), world bounds from 1e-3 to 1e4 and every
`k` the rule produces, and compares the saved vector bit for bit with the one the old `axis * dot(R, R)` gives. A failure there stops the work
and goes back to the maintainer with the alternative below.

**Alternative (the issue's candidate).** `L = normalize(axis) * D_w` everywhere: one rule, a shorter `L` in large scenes, but the receiver's
`normalize(-L)` can differ from today's in the last bit for an axis that is not axis-aligned, which can move float images and the oracle's byte
comparison in scenes with an oblique distant light; also moves the volume miss segments of every solar shadow ray. Rejected (Q1); kept as the fallback should `Solar_PowerOfTwoBitIdentity` fail.

### R4. The `solar` cone (FR-009, #274)

**Decision (approved, Q1).** RISpec says light comes "from only directions inside a cone" and does not say which direction `L` takes. The rule chosen: `L`
takes **the direction inside the light's cone closest to the receiver's preferred direction** `t = -normalize(Ns)` (the direction that lights
the receiver head-on; `Ns`, `costheta` are the receiver's `illuminance` axis and cone, already in the state):

Let `a = normalize(axis)` (the placeholder axis `(0, 0, 1)` for `solar()` and for a zero-length axis, both with `angle := PI`) and `t = -normalize(Ns)` when `Ns` is not exactly `(0, 0, 0)`. One precedence, the same in contracts/solar.md and data-model.md section 3:

1. `angle <= 0`: `u = a` (the angle-0 path keeps today's vector, R3).
2. `Ns` is exactly `(0, 0, 0)` (a volume step, spec 059: `N` is 0 there): `u = a`, for every angle.
3. The receiver's cone is the whole sphere and `angle < PI`: `u = a`. "Whole sphere" is `costheta <= -1 + 1e-6`, never an exact comparison: the interpreter's axis-less `illuminance(P)` passes `N = (0, 0, 1)` and `costheta = -1` exactly, the JIT the same `N` and the angle `(float)PI` (`llvmEmitter.cpp`, the short form) whose `cosf` must not decide the branch by its last bit.
4. `angle >= PI` (and so `solar()`): `u = t`; with the axis-less `illuminance(P)` placeholder `Ns = (0, 0, 1)` that is `(0, 0, -1)`.
5. `0 < angle < PI`: if `acos(dot(a, t)) <= angle`, `u = t`; else `u` is `a` turned toward `t` by `angle` on their great circle (`u = cos(angle) a + sin(angle) p`, `p = normalize(t - dot(t, a) a)`); if `t = -a` (no great circle), `u = a`.

The receiver's `illuminance` cone test then runs on the chosen `L` as today. One helper (`libshader::solarDirection`, `solarCone.h`) serves
`SOLAR1EXPR_PRE`, `SOLAR2EXPR_PRE`, `jitSolar0Begin`, `jitSolarBegin`. `solar(D, 0)` and `solar(D, PI)` then differ on a receiver whose normal is
perpendicular to `D`: 0 and full head-on light (SC-002). The hook path (photon emission) is untouched.

**Why.** It is the only single-direction reading under which a wider cone lights strictly more receivers, it reduces to today's light for angle
0 (every shipped and test `solar` on the camera path, inventory below), and it gives `solar()` a defined direction.

**Alternatives.** (a) Always `u = a` with the cone only as a gate (light the point only if `t` is inside the cone): a wide cone would add no
light, contradicting SC-002. (b) Sample the cone per point: a stochastic light where RISpec has none, and a new key site; rejected.

**The light cache (GitHub #273).** The direction now depends on the receiver's `Ns` and `costheta`, and the lighting cache in `iterateLights` compares `costheta` through the pointer it stored (#273, open, not fixed here). A stale cached light would give a wrong `L` silently, so the mixed cases carry a two-loop case with different cone angles (T056); a red result is reported to the maintainer.

**Inventory (FR-010).** Shipped `solar` users: `distantlight`, `shadowdistant`, `raydistant`, `windowlight`, `mtorDirectionalLight` (two
blocks): all angle 0, none reads `L` inside the block (`windowlight` reads `Ps`, `raydistant` passes `Ps - dir` to `transmission()`). Test lights:
`cell_time_light`, `lg_light_ol_unset`, `lg_light_ol_a`, `lg_light_ol_b`, `lg_light_start` (reads `L` before its block, unchanged),
`lg_light_solar_cl`, `lightsource_light`, `lightcategory_light{,_a}`, `msgout_surf_light`, `ca_light_solar_non{diffuse,specular}`,
`jit_nonspecular{,_uniform}_light`: all angle 0. `cm_hook_solar2` (angle operand) and `cm_hook_solar0` run under the illumination hook only.
`solar0_light` (no arguments) is used by the photon tests only (`test_photon_solar0.cpp`), hook path. **Expected image impact: none**; the
oracle measures it (M3).

### R5. The frame-static decision (FR-023, FR-024, decision 6)

**Decision.** Keep every `usedParameters` bit as it is and add a separate, load-time fact per shader description: **the time globals the shader
names itself** (`CShader::timeGlobals`, the subset of `PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME` that comes from a global operand,
never from a builtin row). Graphics State keeps its union on the attributes next to `usedParameters`
(`CAttributes::timeGlobals`), filled through a third member of `SShaderParameterHooks` (`timeGlobals`), recomputed wherever `usedParameters`
is; `noteObject` reads `attributes->timeGlobals` instead of the three bits of `usedParameters`. Everything else in the decision is unchanged.

- **`.rslo`**: exact and byte-neutral: the loader ORs `var->usageMarker & (TIME|DTIME|DPDTIME)` of every global operand (`rslo.y` ~549), which
  the code names only when the shader reads the global.
- **`.slo`**: the emitter adds an optional named metadata node `openrender.shader.timeglobals` (decimal bitmask) **only when** the IR names
  `time`, `dtime` or `dPdtime` as an operand or result (the same name scan as `computeUsedParameters`' global half, so the emitter's own
  resolution of `time` for `transmission()`/`visibility()` lowering, which is not an IR operand, never sets it). The loader reads the node;
  a module without it has no explicit time read, except that a module whose stored mask has a time bit and that declares none of
  `op_shadow_*`, `op_environment_*`, `op_transmission*`, `op_visibility*` is taken as an explicit reader (exact for a module compiled before
  060 that reads `time` without those builtins). A module compiled before 060 that reads `time` **and** calls one of the four builtins is taken
  as not reading it: recompile it (documented with the other "recompile a pre-0NN `.slo`" notes).
- **Bytes**: no pinned shader (the 59 shipped and 78 probes) names `time`, `dtime` or `dPdtime` (grep: only comments in `uberlight.sl`,
  `uvgradient.sl`, `array_ops_probe.sl`), so no pinned `.slo` gains the node; `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` stay
  as they are. Unpinned test shaders that read `time` (`cell_time_*`, `cell_space_surface`, `cv_globals`, `cm_bind_*`, `sit_marker`,
  `implicit_hit_time`, `probe_init`) gain the node in their `.slo`.
- **Format**: the node is an optional addition, a MINOR step of the `.slo` format: such a module records `2.2.0` (`SLO_FORMAT_MINOR` 2), every
  other module keeps recording the version it records today (`2.0.0`, or `2.1.0` for a DSO-calling module) and keeps its bytes, the precedent of
  gotcha 33 (approved, Q3).

**Why.** It uses only facts the core already gathers through the existing State hook (FR-024: no new edge, no new phase), keeps `complete()`
filling `time` for the four builtins in moving frames, and moves no pinned byte. A ray traced in a frame where nothing moves sees the same scene
at any time (US5-4), so the builtins' time use cannot change a still frame's image.

**Alternatives.** (a) Drop `PARAMETER_TIME` from the four builtin rows: `complete()` would stop filling `time` in moving frames, every `.slo`
calling them would move (stored mask), and no bit is free for a replacement; rejected (SC-004). (b) Count the bit only when something moves:
breaks the explicit `time` read in a still frame (US5-2); rejected. (c) The issue's second candidate (drop the bit for a constant map name):
compile-time, moves bytes, covers neither the traced form nor `transmission()`/`visibility()`; rejected. (d) Scan the JIT module's IR at load
for global loads: the emitter loads `time` itself for some builtins, so the scan cannot tell; rejected.

### R6. `"bias"` on a traced call (FR-014, decision 2)

**Decision.** `shadow()` gets its own lookup class, `CShadowLookup : CEnvironmentLookup` (`shaderPl.{h,cpp}`), used by `SHADOWEXPR_PRE`
(`plBegin`) and by `jitEnvironment` when `shadow` is true (`jitParameterList<CShadowLookup>`). It binds `"bias"` to a new scratch slot,
`textureParams.bias`, whose default is the trace-bias attribute (the value the shared slot has today), and `textureOptions()` hands the map
lookup that slot. The traced form takes `traceParams.bias`, which `"bias"` no longer reaches in a `shadow()` call, so it is always the
attribute's. `environment()` keeps `CEnvironmentLookup` and its traced form keeps honouring `"bias"` (out of scope).

**Effect.** Map images are byte-identical (same default, same value when given). A traced `shadow()` with `"bias"` changes where the value
differed from the attribute: the spec 026 trace replay's shape 2 (`"bias", 0.03`), and `ShadingParity_JitPL_envshadow_raytrace_bias` once its
shadow traces (R13).

**Initialisation.** `textureOptions()` runs for every texture-family lookup, so the new scratch slots (`textureParams.bias`, `sblur`, `tblur`)
are set by every `init` that sets the texture block: `CTextureLookup::init`, `CTextureLookup::staticInit` (the irradiance cache's path),
`CEnvironmentLookup::init` and `CShadowLookup::init` (bias the trace-bias attribute, `sblur`/`tblur` -1). No lookup other than the shadow-map
ones reads them, but none may leave them indeterminate.

### R7. The parameter sets (FR-012, FR-013, FR-015, FR-018)

**Decision.** `CShadowLookup` and `CTraceLookup` accept every name below; nothing in either set is refused.

| Parameter | Map form | Traced form |
|---|---|---|
| `blur` | Table 15.2 (as today) | the cone: the larger of `blur` and `samplecone` (as today) |
| `sblur`, `tblur` | **new**: the blur of one direction; when given it replaces `blur` for that direction | accepted, ignored (a ray has no s/t) |
| `width`, `swidth`, `twidth` | Table 15.2 (as today) | scale the origin footprint, which is how `samplebase` acts: `width` maps onto `samplebase` multiplicatively (as today) |
| `samples` | filter samples (as today) | ray count (as today) |
| `bias` | Table 15.2, the depth bias (R6) | ignored; `Attribute "trace" "bias"` applies (R6) |
| `filter` | Table 15.2 (as today) | accepted, ignored |
| `fill` | Pixie (as today) | accepted, no effect (a traced result is always defined) |
| `samplecone` | accepted, no effect on a map | the cone (as today) |
| `samplebase` | accepted, no effect on a map | **new spelling**, the origin jitter scale |
| `sampleBase` | as `samplebase` | as `samplebase`, **deprecated**: one warning per shader |
| `maxdist`, `label` | accepted, no effect on a map | as today |
| `minsamples` | accepted, no effect | accepted, ignored: no adaptive sampling |
| `subset` | accepted, no effect | accepted, ignored: no trace groups (rayintro's `grouping`, future work) |
| `hitmode` | accepted, no effect | accepted, ignored: the hit mode is the `transmissionhitmode` attribute's (gotcha 35; spec 058 owns ray types and hit modes) |
| `hitsides` | accepted, no effect | accepted, ignored: no one-sided hit test on traced rays (future work, the spec's out-of-scope list) |

`CTraceLookup` (shared by `trace()`, `transmission()`, `environment()`) gains `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides` with the
same meaning, so `transmission()` takes the set RISpec 3.3 lists for it and the traced `shadow()` "is honoured as `transmission()` honours it".
`sblur`/`tblur` reach the shadow and deep-shadow map lookups through two new `TextureOpt` fields (`sblur`, `tblur`, each defaulting to `blur`,
filled in `textureOptions()`), so a call without them is bit-identical (the same expression with the same operand). `environment()` does not
gain `sblur`/`tblur` (out of scope; still refused there).

**Deprecation warnings** (FR-019): once per shader description and spelling, through an atomic bit set on `CShader`
(`deprecationWarned`), from `CShadowLookup`/`CTraceLookup::bind` for `sampleBase` and from the traced-name test for the map name `"shadow"`
(`SHADOWEXPR_PRE`, `jitEnvironment`). Text: `shadow("shadow", ...) is deprecated: use "raytrace" (shader %s)` and `"sampleBase" is deprecated:
use "samplebase" (shader %s)`. The probes that use `sampleBase` today (`jit_pl_trace_probe`, `convergence_arealight`) keep it and will print
the warning; they are not edited (their bytes are pinned), and they now cover the deprecated path.

### R8. The four-point form (FR-017, decision 4)

**Decision.**
- Compiler: `addBuiltInFunction("shadow", "f=SFpppp!", 0)` and `"c=SFpppp!"` (`rslo.cpp`).
- Engine: `DEFSHORTFUNC(ShadowFloat4, "shadow", "f=SFpppp!", ...)` and `ShadowColor4` (`shaderFunctions.h`) with **exactly the bits of the
  one-point rows** (`PARAMETER_DU | PARAMETER_DV | PARAMETER_TIME | PARAMETER_DERIVATIVE`): `computeUsedParameters` ORs every row of the same
  name, so equal bits keep every existing `.slo` mask unchanged. `builtinTables.cpp` is regenerated with
  `test_libshader_compiler_table_drift --emit`, never edited by hand (gotcha 32).
- JIT: two new entries `op_shadow4_f` and `op_shadow4_c` (`rslOps.{h,cpp}`), additive; the emitter's `shadow` branch dispatches on the
  number of point operands before the parameter list (operands 2 to 5 resolve as point variables: four-point; else one-point) and fails the
  compile, naming the call, on any other shape.
- Map: the four points are the lookup's corners (`D0..D3`), no `environmentCorners`.
- Traced: the origin is the centroid of the four points, the far end that of R1 for the call's state, the origin footprint
  `dPdu = ((P2 - P1) + (P4 - P3)) / 2`, `dPdv = ((P3 - P1) + (P4 - P2)) / 2` (the corner order of the eight-coordinate `texture()`), not
  scaled by `du`/`dv` (the points carry the extent), times `swidth`/`twidth`; the far end's footprint as in the one-point form.
- Result in [0, 1] (float) and per channel (colour) as the one-point form.

### R9. The compiler warning (FR-020, FR-021)

**Decision.** `CScriptContext` gains `illuminanceDepth`, incremented by `CIlluminationLoop::getCode` around the body and decremented after;
user functions are inlined at their call sites during code generation, so the depth follows calls (FR-021). `CBuiltinExpression::getCode`, in
the `collectingVariables` traversal (spec 059's place), warns when the function is `shadow`, the first argument is the string literal
`"raytrace"` or `"shadow"`, the shader type is not `light`, and `illuminanceDepth == 0`; once per (node, source location). The text
(contract `compiler-diagnostics.md`): `shadow("raytrace") outside illuminance in a <type> shader answers 0: call it inside illuminance or from a
light`. It goes through the compiler's warning records (`oshader` prints it with the file and line; `--diagnostics=json` carries it); the
status stays success and no byte changes (the warning is not part of the object).

**Conflict found (Q2).** Two test shaders exist to exercise exactly this misplaced call at run time: `tests/visual/shaders/shadow_nolight_surface.sl`
and `shadow_afterloop_surface.sl` (#236). They will print the new warning, which contradicts US4-4/SC-004 ("no new warning on any test
shader"). Decision (approved, Q2): they are the named exceptions; the test that runs `oshader` over the shipped and test shaders names them,
and add one assertion that each prints exactly this warning. Nothing pins their `oshader` output today (their compile is a custom command
with no transcript reference). They print the warning once per call site, and each has two traced calls on separate lines (the float and the colour form), so two warnings each (`shadow_nolight_surface.sl` lines 7 and 8, `shadow_afterloop_surface.sl` lines 8 and 9); the assertion counts those four.

**A third shader (analyze finding H1).** `tests/closures/shaders/cl_gate_probe.sl` (`r_shadow = shadow("raytrace", P)` outside `illuminance`) would print the warning too. It is not an exception: R13 moves its redefinition (the call inside `illuminance`) to the end of Phase 3, before the warning exists, so no unnamed shader warns. `jit_pl_envshadow_probe` passes its map name as a parameter, so it never warns (US4-5).

### R10. #104: one family per kind

**Decision.** `CTextureSystem` keeps two name families, one for 2D textures and one for environment/shadow/deep-shadow maps; `handle(name,
Texture)` searches and inserts only the first, `handle(name, Environment)` only the second, `handle(name, Info)` searches the environment
family, then the texture family, and inserts a load into the family of what it loaded. One name used by `texture()` and `shadow()` then holds
one object of each kind; a load that cannot give the kind asked for is the existing "Failed open ..." error with its dummy. The frame-end
release walks both families. Texturing only, no new edge.

### R11. #256 and #265: read what the depth displays write

**Decision.**
- `CTiffImageInput::readImage` reads a tiled TIFF tile by tile (`TIFFIsTiled`, `TIFFReadTile`, copied into the scanline layout); a strip TIFF
  keeps the scanline path.
- `makeTexture`, `makeSideEnvironment`, `makeShadow` and the other `readImage` callers in `texmake.cpp` treat a `false` from `readImage` as a
  failed read (an error and no output), instead of baking whatever the buffer held.
- `sourceFormat()` (one table for both backends, spec 048 FR-023) gains a content test **for a suffix the table does not know**: a TIFF magic
  number (`II*\0`, `MM\0*`, and BigTIFF `II+\0`/`MM\0+`) gives `ESourceTiff`; any other unknown-suffix file keeps the refusal ("Unsupported or
  unrecognized source image format", once). A known suffix is never second-guessed (a PNG under `.tif` stays an ordinary TIFF read error).
  The `imageio` refusal fixtures (`fmt.jpg`, `fmt.tga`, `fmt.bmp`, `fmt.webp`) hold no TIFF magic and stay refused.

**Reference for FR-027 (approved, Q4).** The old path ignored the failed read, so the old map may have been made from an unread buffer. The new
`MakeShadow` output for the #256 reproduction is compared with the map made from the same depth data read as strips (the depth file rewritten as a
strip TIFF, `tiffcp -s`, and baked by the old path), never with the old output. M6 makes that comparison.

### R12. #148 is verified, not fixed (FR-029)

**Decision.** The nested test is written (a shadow hit with `transmissionhitmode "shader"` whose shader calls `transmission()`, and one that calls a
traced `shadow()` inside `illuminance`, Debug build, JIT off as in #148's report), and run on the starting tree first. Expected pass, by F9; the
validation record then names `ba7a51ca` (spec 056) as the fixing commit and the spec does not claim the fix. If it fails, the fix is a task of
this spec (the save/restore already exists, so a failure would point elsewhere).

### R13. The two probes of decision 7 (FR-030)

- **`jit_pl_envshadow_probe`** (`tests/shaders/probes/`, pinned): the `shadow()` call moves inside an `illuminance(P)` loop that sums it over
  the lights; the `ShadingParity_JitPL_envshadow_*` scenes gain one point light and one camera-invisible occluder (transmission-visible) between
  it and part of the receiver, so the traced shadow's blue channel varies. The cases' engaged-channel lists change: `raytrace_bias` engages
  0 and 1 only (environment keeps `"bias"`, R6) and a new case `raytrace_tracebias` sets `Attribute "trace" "bias"` and engages 2. Its `.rslo`
  reference and its `.rslo`/`.slo` lines in `shaders.sha256` are re-captured on each platform, and its `sloinfo137` lines if the parameter
  list changes (it need not).
- **`cl_gate_probe`** (`tests/closures/shaders/`, not pinned; redefined at the end of Phase 3, before the compiler warning of R9 exists): `r_shadow` moves inside an `illuminance` loop; the closure gate test's scene gets a
  light whose traced shadow is non-zero at the probe point, so "not gated" is distinguishable from "gated".
- **Mutation runs (SC-008)**: each probe is run once with the traced call forced to answer 0 (a local patch, never staged) and must fail.

### R13b. Mixed formats (FR-032)

The new per-light state crosses backends: `CShadedLight::distant` is written at the end of the light's block by whichever backend runs the light
and read on the receiver's pass by whichever backend runs the receiver; the `solar` direction is computed by the light's backend from the receiver's
`Ns`/`costheta`, which the receiver's backend set. Single-format probes cannot see a drift between the two. The plan therefore adds mixed cases
(`Shadow060_mix_*`): a point light and a distant light, a receiver calling a traced `shadow()` inside `illuminance`, the occluder toward and away,
with the light as `.slo` and the receiver as `.rslo` and the reverse, on raytrace (`cells`) and reyes. A name resolves to one format per process
(gotcha 40, #167), so these need spec 059's per-test directories (`mix-slolight`, `mix-rslolight`, `light-globals-scenes.cmake`), which a single
`tests/shaders/probes/` output directory cannot host: the mixed cases compile their shaders into such directories of the suite's build tree.

### R14. Where the new test shaders go

**Decision (approved, Q5).** A suite-local directory, as spec 034 does with `tests/networks/shaders/`: `tests/shadow/shaders/` with
`tests/shadow/CMakeLists.txt`, which compiles them into the build tree (one directory per format, plus the `mix-slolight`/`mix-rslolight` directories
of R13b) and puts that directory first on `SHADERS` for its own tests only. Nothing goes in `tests/shaders/probes/`, so the 137-shader set
(`ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Compiler_Bytes137`, `Compiler_Detection`, `Compiler_MetadataEqualsReader`,
`ShaderMetadata_Shipped`, `Sloinfo_Output137`) and its references stay as they are; the only pinned shader that moves is `jit_pl_envshadow_probe`
(FR-030). The ported `fix-276` material (its `shadow-surface-scenes.cmake` and five shaders, written for `tests/visual/`) moves into the suite. The
#236 shaders `shadow_nolight_surface`, `shadow_afterloop_surface` and `shadow_sumcl_surface` stay where they are (`tests/visual/shaders/`).

**Alternative rejected.** `tests/shaders/probes/` (the #290 default): ten new pinned shaders, ten references per platform, and a count change in
every "137" check.

### R15. Spec 058 overlap

**Decision (approved, Q6: 060 does not step the services version, spec 058 takes 2.8.0).** Nothing in this design edits `situation.cpp`, `shadingProducer.cpp` or any `CRendererServices` member, and
`kRendererServicesVersion` does not step (no services member, request or answer changes; `TextureOpt` is Texturing's struct and gains two
trailing fields with defaults; the `CShadedLight`, `CShader` and lookup-class changes are internal to Shading). 060's surface-side traced ray is
an ordinary transmission ray, classified by today's `Shadow` row (gotcha 35), which spec 058 does not change. The files both specs may touch:
none known; if 058's implementation reaches `executeMisc.cpp` or `shading.cpp`, 060's edits there are in separate functions
(`traceTransmission` is read, not edited, by 060). Recorded so the second to merge checks it.

### R16. Documentation targets

`docs/hugo-viewport` is not merged (checked 2026-12-03: it is not in `git branch --merged master`). The plan edits, in this tree:
`docs/site/content/manual/reference/sl-functions.md` (the `shadow()` prototypes and both parameter sets), `attributes.md` (`"trace" "bias"`
applies to traced `shadow()`; `"bias"` of the call to maps only), `raytraced-shadows-and-reflections.md`, `raytracing-in-sl.md`,
`tutorials/raytraced-shadows.md`, `tutorials/soft-raytraced-shadows.md` (end point, result, `"bias"` rule, the named shadow modes documented for
the first time, deprecations), `references/renderman-rispec.md` (Volume Shading row) and `solid-csg-operations.md` (Interior & Exterior) for the
volume statements. The interior-and-exterior page's lines 30 and 40 are worded in `specs/060-shadow-consistency/docs-handoff.md` for the docs
session (no edit of another branch, no task depending on its merge). `CLAUDE.md` gotchas 25, 36, 48, 50, `DEVNOTES.md`, spec 059's text: a
draft in `specs/060-shadow-consistency/claude-md-draft.md` applied in the docs phase (spec 056/057 practice).

### R17. The maximum ray depth (after #288)

**Facts (merged tree).** #288 made `CHider::traceRay`, the `ITracer` probe entry, refuse a probe while the context's ray depth is at or past
`Option "trace" "maxdepth"` (a miss, nothing traced or counted), moved the ungated body to the protected `CHider::traceRayImpl` (used by the
bundle's continuation rays in `traceGroups`, `CRaytracer::probeDepth` and the photon bounce), added `CHider::probeRefused()`, made the
irradiance sampler keep no cache record for a refused sample, and rewrote the `ITracer::traceRay` comment in `tracer.h`;
`kRendererServicesVersion` is still 2.7.0 (`rendererServices.h`). Nothing in the `shadow()` code changed.

**Decision.** No step of the design moves: the traced `shadow()` (both forms, both sides) is a bundle trace through `traceTransmission`, gated by
`enterRayLevel()`, before and after #288; R1's helper computes end points and traces nothing. The rule for the implement stage: every ray 060
adds goes through `traceTransmission`/`libshader::traceBundle`, or, for a single-ray probe (none is planned), through the gated
`libshader::traceRay`/`ITracer::traceRay`/`occluded`; never through `CHider::traceRayImpl`. A traced `shadow()` called at the maximum depth answers
0 (all misses), which the contract states. `-L probe_depth` (8 tests) is a guard of every phase; 060 changes none of the calls it covers.

## Measurements for the implement stage (none run at plan time)

| # | What | How | Decides |
|---|---|---|---|
| M1 | The `Shadow276_*` probes on the starting tree, with `camerahits` `cells` and `hits` | `ctest -L shadow276` after porting the material, before any fix | the red set the fix must turn green (SC-001) |
| M2 | Static-frame candidates | the grid-shade observer count (`setGridShadeObserver`, `test_static_decision.cpp`'s harness) on a still open-shutter scene with a plain surface, a `shadow()` light, an explicit `time` read, a moving object; both formats | SC-005 |
| M3 | Every image that moves | spec 054's oracle (`specs/054-shading-rate-all-hiders/tools/oracle.py`, 925 scenes) on the starting tree and on each phase's tree, byte comparison | the one-by-one approval list (SC-006, FR-011, FR-025) |
| M4 | Determinism | `ctest -L '^determinism-sweep$' -j2` (915 + new entries) and `-L volume` | SC-006 |
| M5 | The trace replay | `ctest -R ShadingContract_TraceReplay_` (spec 026, `tests/shading_contract/replay/`): expect `replay_shadow`'s shape 2 to move (origin, far end, bias), shape 1 to stay | approval of the re-record (`ShadingContract_TraceReplayRecord`) |
| M6 | #256's map | `MakeShadow` on the #256 reproduction after the change, `cmp` against the map baked from a strip copy of the same depth file | FR-027 (Q4) |
| M7 | #148 on the starting tree | a Debug, JIT-off tree, `ShadingContract_Situations` and the new nested tests `ShadingContract_NestedTransmission` and `ShadingContract_NestedShadow` | R12 |
| M8 | #279's shadow-ray share | the end-of-frame ray statistics (`numTransmissionRays`) of a cell-shaded scene with a `shadow()` light, `cells` against `hits` | the validation record (spec Assumptions) |
| M9 | New warnings | `oshader` over every shipped and test shader before and after, diff of stderr | US4-4; the two named exceptions (Q2) |
| M10 | Pinned bytes | `Shaders_BytesUnchanged`, `ShaderCompilerImmutability` after each phase | SC-004 |
