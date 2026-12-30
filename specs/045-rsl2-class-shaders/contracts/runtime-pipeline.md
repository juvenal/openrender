# Contract: the shading pipeline of a class, members and message passing

Everything here is Shading's, with one addition to Graphics State's hook table (section 6). No `CRendererServices`, `ITracer` or `ShaderGlobals` member changes;
`kRendererServicesVersion` stays 2.10.0.

## 1. Stages and order

Per shading call of a class instance, in one locals buffer prepared once by `groupPrepare` (the buffer of the surface slot, `ACCESSOR_SURFACE`):

| Step | Runs | When |
|---|---|---|
| 0 | the bound `Displacement`, if any | as today, before the class (Q10: both run, the `Displacement` first) |
| 1 | `begin` | once, immediately before the first class entry that runs in this call (Q21, answered) |
| 2 | `displacement` entry | when the class defines it and the call displaces (not for a shadow-ray shortcut that skips displacement) |
| 3 | `opacity` | when defined |
| 4 | `surface`, or `prelighting`, `lighting`, `postlighting` in this order | when defined |

A displacement-only pass (`ShadingPass::DisplaceOnly`, the dicer's bound and grid probes) runs step 0, then `begin` and `displacement`, and nothing else. No method is skipped, cached or run early
(Q2, Q10). An entry starts with every point active and no conditional state; entries share only the locals. After step 2 the displaced `P` and `N` are the globals that steps 3 and 4 read, as
the classic order does (displace, then surface), and `Oi` of step 3 is the one `surface` sees.

Light kinds: `begin`, then `light`, in `CProgrammableShaderInstance::illuminate`, wherever a classic light runs (illuminance loops, `ambient()`, `diffuse()`, `specular()`, `phong()`,
photon emission, spec 041's classic adapter, spec 057's `iterateBoundAreaLight`). Volume kinds: `begin`, then `volume`, at `shadeVolumeSegments()` and `runAtmosphereShader`. Imager: `begin`,
then `imager`, where the imager runs.

The engine asks the instance through `CShaderInstance::executeStage(context, stage, locals)` (NEW, default: `execute` for stage 0). `groupExecute` forwards a stage to the terminal
of a group (a class is never a node, so a class instance is always its own terminal).

## 2. The locals of a call

`prepare()` allocates the buffer (parameters, members, variables) and copies each parameter's default **and each member's snapshot** into it (the snapshot of a member that has an initialiser is not read: the prologue at the head of `begin` sets that member to its initialiser, Q23). A `varying` member is broadcast over the
lanes. Everything the call writes to a member is in that buffer and is discarded with it. Two calls, on any threads, never share a buffer (FR-009, SC-007's memory rule).

## 3. `construct()`

Run by `CShaderInstance::construct()` (NEW virtual, a no-op for a classic shader), called by `ShaderGroupBuilder::bindLayer` after `setParameters` and before the light's `createCategories()`
(both binding paths), inside `arenaBegin`/`arenaEnd` under the arena lock. It reads the parameter values of the statement, `option()` and `rendererinfo()`; it may write `constant` and `uniform`
members; it may not read a `varying` member or a varying global and may not call `attribute()` (compile errors). After it the `constant` members and the members that have no initialiser are snapshotted into instance storage (a resizable member's snapshot is the empty array: data left in one is emptied with the D33 warning, Q24). It runs once per instance, at shutter open (the bind-time scope of time 0); the
#285 refresh does not re-run it (Q18, answered). If a lookup it makes answers a moving coordinate system (`BindTimeScope::sawMovingSystem`), the construct step issues the warning of row D34 of [diagnostics.md](diagnostics.md), once per shader, and changes nothing else. `libRSLShade` runs it lazily at the first evaluation after the last `setParameters` (Q19).

## 4. Members are not parameters

| Operation | Member | Parameter |
|---|---|---|
| RIB statement or `setParameters` names it | the existing "unknown parameter" error | sets it |
| primitive variable of that name | ignored as for any non-parameter | binds it |
| `usedParameters`, `findParameter` | not listed | listed |
| `getParameter` / `getParameterShape` | found after the parameters, only when `public` | found |
| `sloinfo` | `class.members` | `parameters` |

## 5. Message passing (FR-014, Q7)

`surface("m", x)`, `displacement(...)`, `atmosphere(...)`, `lightsource(...)` and `getMessage` reach `CProgrammableShaderInstance::getParameter` and `getParameterShape`. With `wantVariable` true the answer
is the member's `CVariable` and the value is read from the **locals of the call that is running** (the caller's `locals[ACCESSOR_SURFACE]` and the like). Without it the member's snapshot is copied. The
type rules and the `TypeMismatch` refusals of `getMessage` apply as for a parameter. A class light's `lightsource()` reads the light's saved state: public members are saved with the mutable parameters,
after them (`savedState[2 + parameterIndex]` is unchanged for a parameter). Open #504 and #505 change the same function; 045's tests pin the member rows only.

## 6. Graphics State: the displacement-stage flag (Q20)

| Item | Change |
|---|---|
| `SShaderParameterHooks` (`ri/state/shaderParameterHooks.h`) | one new member, `bool (*surfaceDisplaces)(const CAttributes &)`; may be `nullptr` in a double (then false), like `timeGlobals` |
| `CAttributes` | `bool surfaceDisplaces` derived in `checkParameters()`; `bool hasDisplacementStage() const { return displacement() || surfaceDisplaces; }` |
| Readers that change | `shading.cpp` (the two decisions at ~1297-1302 and ~1331-1335), `ri/geometry/surface.cpp` `buildLayout` (~549) and the displacement estimate (~2448), `shaderParameters.cpp` (reads of `attributes.displacement()` for `usedParameters`, `timeGlobals` and `findShaderParameter`, which already see the instance) |
| Not changed | the `displacement()` accessor and the slot; every classic scene (the flag is false) |

`CAttributes` copy, `restore()` and every `bind*()` carry the flag through `checkParameters()` as they carry `usedParameters`. A State-only test that binds doubles runs with no hook installed: the flag is false.

## 7. The call-site ordinals (spec 039, FR-032)

`passCallSites` numbers the stochastic builtin calls (`random`, `noise` with keyed draws, `gather` ...) over the whole object in this fixed order: the init (parameter defaults, member initialisers,
`construct()`), `begin`, `displacement`, `opacity`, `surface`, `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager`; inside each, in source order after inlining. A class that
defines a subset keeps the relative order. The keyed draw of a call site is a function of the ordinal, the point's identity and the frame, so a render is identical at any thread count and under `-P:N`.
A classic shader's ordinals are as today.

## 8. What a class never does

Closure output (FR-017: the surface is closure-incapable and takes the cell a classic `Surface` takes); networks (FR-017a: `Pattern` and `reference` are refused with `CODE_INCAPABLE`, binding nothing);
`Ci` and `Oi` as globals (FR-005); a set from RIB or a primitive variable of a member (FR-012).
