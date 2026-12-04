# Data Model: shadow() Consistent with the RISpec, Pixar's Ray-Tracing Note and Pixie (spec 060)

The entities are in-memory state of Shading, Graphics State, Texturing and the compiler, plus one optional `.slo` metadata node. No file
format a user writes changes; no new persistent state. Decisions are in [research.md](research.md) (R-numbers).

## 1. Traced shadow ray (Shading; R1, R6, R7, R8)

One `CTraceLocation` per active point, built by `SHADOWEXPR*` (interpreter) or `jitEnvironment` (JIT) and handed to `traceTransmission`.

| Field | One-point form | Four-point form | Rule |
|---|---|---|---|
| `P` (origin) | the argument point | centroid of P1..P4 | FR-006, FR-017 |
| `D` (far end) | `shadowEndpoints(side)`: `Ps - L` (light); `Ps + L` or `Ps + L * D_w` for a distant light (receiver) | same | FR-001, FR-002, FR-004 |
| `N` | (0, 0, 0): no origin guard | same | unchanged |
| `sideN` | `lightSideN` inside a light loop, else the state's `N` | same | spec 056, unchanged |
| `dPdu`, `dPdv` | grid derivatives of the argument times `du*swidth`, `dv*twidth` | the four points' extent times `swidth`, `twidth` | FR-005, FR-017 |
| `dDdu`, `dDdv` | grid derivatives of the far end times `du*swidth`, `dv*twidth` | same | FR-005 |
| `coneAngle` | max(`blur`, `samplecone`) | same | unchanged |
| `numSamples`, `sampleBase`, `maxDist`, `time` | from the parameter list | same | unchanged |
| `bias` | **the trace-bias attribute** (never the call's `"bias"`) | same | FR-014 |

**Side** (an enum of the helper, decided once per call): `Light` if the executing shader is a light; `Receiver` if not and the state has a
`currentLight`; `None` otherwise (answer 0, no ray, one warning; #236).

**Result**: float `1 - mean(C)`, colour `1 - C` per channel (unchanged; documented).

## 2. `CShadedLight` (Shading; R2)

| Field | Change | Written by | Read by |
|---|---|---|---|
| `savedState[0]` (`-L`; `normalize(-L)` for solar) | unchanged | the end of `illuminate`/`solar` | `illuminance` copy-in |
| `savedState[1]` (`Cl`), `savedState[2 + i]`, `savedOl` | unchanged | same | same |
| **`distant`** (`bool`) | **new** | `true` at the end of `solar` (both backends); `false` at the end of `illuminate`; `false` on every ambient and photon-hook entry | the receiver side of a traced `shadow()` |

Every allocation and recycle site writes it (`ralloc` does not zero): research R2 lists them.

## 3. `L` inside `solar` (Shading; R3, R4)

| Form | Direction `u` | `L` |
|---|---|---|
| `solar(axis, 0)` | `axis` | `axis * (dot(R,R) * 2^k)`, the smallest `k >= 0` with `|L| >= D_w` (bit-identical to today where `k = 0`) |
| `solar(axis, angle > 0)`, `solar()` and a zero-length axis (`angle` PI, placeholder axis `(0, 0, 1)`) | `u`, by the precedence below | `u * D_w` |

`D_w` = length of the world bound's diagonal (`rendererWorldBmax - rendererWorldBmin`), 1 when it is zero. The receiver's `illuminance` cone test
runs on the chosen `L`, as today. One helper (`solarDirection`, `solarCone.h`) for the four entry points. Precedence for `u` (`a = normalize(axis)`, `t = -normalize(Ns)` for a non-zero `Ns`; the same as research R4 and contracts/solar.md):

1. `angle <= 0`: `u = a`.
2. `Ns` exactly `(0, 0, 0)` (a volume step): `u = a`, every angle.
3. The receiver's cone is the whole sphere and `angle < PI`: `u = a`. The cone counts as the whole sphere when `costheta <= -1 + 1e-6` (the interpreter's axis-less form passes -1 exactly, the JIT `cosf((float)PI)`): never an exact comparison.
4. `angle >= PI` (`solar()` included): `u = t`.
5. `0 < angle < PI`: `u = t` when `t` is inside the cone around `a`, else `a` turned toward `t` by `angle` on their great circle (`u = a` when `t = -a`).

## 4. `CShadowLookup` and the scratch (Shading; R6, R7)

`CShadowLookup : CEnvironmentLookup` (`shaderPl.{h,cpp}`), one per (instance, call site) as every lookup.

| Scratch field | Default (`init`) | Bound from | Used by |
|---|---|---|---|
| `textureParams.bias` | **new**; the trace-bias attribute | `"bias"` | the map lookup (`TextureOpt::bias`) |
| `traceParams.bias` | the trace-bias attribute (unchanged) | nothing in a `shadow()` call | the traced rays |
| `textureParams.sblur`, `textureParams.tblur` | **new**; -1 (not given) | `"sblur"`, `"tblur"` | `TextureOpt::sblur/tblur` = the value if given, else `blur` |
| `traceParams.sampleBase` | 1 (unchanged) | `"samplebase"` or (deprecated) `"sampleBase"` | rays |
| (none) | | `"minsamples"`, `"subset"`, `"hitmode"`, `"hitsides"`, `"samplecone"`/`"maxdist"`/`"label"` on a map | accepted, ignored |

`CTraceLookup` (trace, transmission, environment) gains `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides` (research R7).

`textureOptions()` reads the three new slots for every texture-family lookup, so every `init` that fills the texture block sets them
(`CTextureLookup::init`, `CTextureLookup::staticInit`, `CEnvironmentLookup::init`, `CShadowLookup::init`): bias the trace-bias attribute (0.01
with no attributes, `traceBias`'s rule), `sblur`/`tblur` -1.

## 5. `CShader` (Shading; R5, R7)

| Field | Type | Meaning |
|---|---|---|
| **`timeGlobals`** | `unsigned` | the subset of `PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME` that the shader names as a global (never from a builtin row). `.rslo`: set by the loader from global operands. `.slo`: from the `openrender.shader.timeglobals` node, or the compatibility rule of R5 when it is absent |
| **`deprecationWarned`** | `std::atomic<unsigned>` | one bit per deprecated spelling (`"shadow"` map name, `"sampleBase"`); `fetch_or` makes the warning once per shader description |

`CShaderInstance` exposes `timeGlobals()` as it exposes `requiredParameters()`.

## 6. Graphics State: `CAttributes::timeGlobals` and the hook (R5)

| Item | Change |
|---|---|
| `SShaderParameterHooks` (`src/ri/state/shaderParameterHooks.h`) | a third member `unsigned int (*timeGlobals)(const CAttributes &)`: the OR of the bound shaders' and active lights' `timeGlobals`; 0 with no hooks |
| `CAttributes::timeGlobals` | new field, recomputed wherever `usedParameters` is (the `bind*()` path and the light-list changes), copied with the attributes |
| `rendererFrame.cpp` `noteObject` | `timeShader` reads `attributes->timeGlobals` instead of `usedParameters & (TIME|DTIME|DPDTIME)` |

Shading implements the member in `shaderParameters.cpp` next to `usedParameters`, installed by `rendererShadingServicesInit()` (gotcha 24:
never from `rendererDeclarations.cpp`). No new include or link edge: State owns the declaration, Shading the implementation, the core the
installation, as today.

**State transitions of the frame decision** (spec 054, unchanged except the input): a frame is static for shading when the shutter is closed
or motion sampling is off, or when nothing moves, the camera does not move, no unexpanded procedural remains, **and no bound shader names a
time global**. A shader that only calls `shadow()`, `environment()`, `transmission()` or `visibility()` no longer makes it non-static.

## 7. Texturing (R7, R10, R11)

| Item | Change |
|---|---|
| `TextureOpt` (`textureSystem.h`) | two trailing fields `sblur`, `tblur` (filled by `textureOptions()`; equal to `blur` when not given) |
| shadow-map and deep-shadow lookups (`texture.cpp`) | jitter `s` by `sblur`, `t` by `tblur` where they jittered both by `blur` (no extra draw: the four-number draw already exists) |
| `CTextureSystem` families | two name families: textures; environments, shadow and deep-shadow maps. `Info` searches both, inserts into the family of what it loaded |
| `CTiffImageInput::readImage` | tiled TIFF read tile by tile |
| `sourceFormat()` | for an unknown suffix only, a TIFF magic number gives `ESourceTiff` (both backends) |
| `texmake.cpp` readers | a failed `readImage` is an error and writes nothing; #256's output is checked against the map baked from a strip copy of the same depth file (Q4) |

## 8. Test shaders and scenes (R13, R14)

Ported from `fix-276-surface-shadow-direction` (`8aeedba9`, unstaged there) and adapted; new ones added. All in the suite-local
`tests/shadow/shaders/` (approved, Q5; as spec 034's `tests/networks/shaders/`), compiled by `tests/shadow/CMakeLists.txt` into the build tree:
none joins the 137-shader set.

| Shader | Kind | Purpose |
|---|---|---|
| `shadow_surface_probe` | surface | traced `shadow()` inside `illuminance`, float and colour, light count in blue (rewritten: 1 toward, 0 away) |
| `shadow_surface_trans_probe` | surface | `transmission(P, P + L)` reference form (carried over) |
| `shadow_flat_point`, `shadow_flat_solar` | light | lights with no shadow of their own |
| `shadow_solar_light` | light | a solar light tracing its own shadow (the `solarlen_*` cases) |
| `shadow_offset_light` | light | **new**: `shadow("raytrace", Ps + offset * normalize(N))` (FR-006's argument-offset test) |
| `shadow_volume_probe` | volume (Exterior) | **new**: traced `shadow()` inside a volume's `illuminance` (US1-4) |
| `shadow_params_probe` | surface | **new**: the parameter matrix (Table 15.2, `transmission()`'s set, map and traced, float and colour, one- and four-point) |
| `shadow_cone_light` | light | **new**: `solar(dir, angle)` with `angle` a parameter (#274, SC-002) |
| `shadow_deprecated_probe` | surface | **new**: `shadow("shadow", P)` and `"sampleBase"` inside `illuminance` (one warning each, image equal to the new spellings) |

Mixed-format cases (research R13b, `Shadow060_mix_*`): `shadow_flat_point`, `shadow_flat_solar` and `shadow_surface_probe` compiled into
spec 059-style per-test directories (`mix-slolight`: lights `.slo`, receiver `.rslo`; `mix-rslolight`: the reverse), in the suite's build tree.

Existing shaders edited: `jit_pl_envshadow_probe` (pinned, bytes move: FR-030), `cl_gate_probe` (unpinned). `shadow_sumcl_surface`,
`shadow_nolight_surface`, `shadow_afterloop_surface` are reused unchanged. The #148 test reuses `sit_transmit`
(`tests/shading_contract/shaders/`) and adds a traced-`shadow()` twin in the same directory (unpinned).

## 9. The `.slo` format (R5)

| Item | Change |
|---|---|
| named metadata `openrender.shader.timeglobals` | **new, optional**: decimal bitmask of the time globals the shader names; written only when non-zero |
| recorded format | 2.2.0 (`SLO_FORMAT_MINOR` 2) for a module that carries the node, cumulative with 2.1.0's DSO slots; every other module keeps its bytes and its recorded version (approved, Q3) |
| `op_shadow4_f`, `op_shadow4_c` | **new** runtime entries (additive); `op_shadow_{f,c}_v3` keep their signature and gain the new far end at run time (an old `.slo` gets the fix without recompiling) |
