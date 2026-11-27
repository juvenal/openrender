# Research: L, Cl and Ol in Light Blocks (spec 059)

**Base**: master `36988670` (the worktree's `0b34b75c` adds only the spec). Every location below was re-read on that tree on 2026-11-26;
line numbers are master's. A build of this tree (`build/`, configured with the shared vcpkg tree, Release) produced the measurements
in M1 to M6. The measurement shaders and scenes are scratch files, not part of the spec.

**Re-based at the tasks revision (2026-11-26)**: the branch tip is the merge `eab9a00b` of master `1e4c5b47` (first parent `3aa27a0d`), which holds spec 035 and the #234 fix. The compiler,
the IR passes, `shaderOpcodes.h` and `photon.cpp` are byte-identical to the plan stage's tree (`git diff 3aa27a0d eab9a00b` is empty for them), and spec 035's own bullet states that with neither of its statements every image,
file and hash is byte-identical, so M1 to M6 stand without re-measurement; the deltas the 13 new shaders (nine `tests/closures/shaders/cl_*.sl`, four `tests/visual/shaders/dlo_uv_*.sl`) bring are noted under M4, M5, M6 and R13.
Line numbers in this document are the plan stage's (`36988670`); the ones that moved are in this table (the tasks cite the merged tree's):

| Plan-stage location | Merged tree |
|---------------------|-------------|
| `shading.cpp` `clearLightGlobals` `2058-2061` (and its comment above) | `2084-2091` |
| calls: `iterateLights` `2135`, `iterateBoundAreaLight` `2217`, `callAmbient` `2316`, `prepareAmbient` `2533` | `2170`, `2252`, `2351`, `2568` |
| `shade()` memsets `1521-1525`; atmosphere `groupExecute` `1600-1606` | `1541-1545`; `1626-1632` |
| ambient allocations `~2296-2303`, `~2516-2523` | `2331-2338`, `2551-2558` |
| `jitIlluminateEnd` `2710-~2780`, `jitSolarEnd` `2864-~2945`, `enterLight` `2945-~2975` (save allocations `2741`, `2893`) | `2745-~2815`, `2899-~2980`, `2980-~3010` (allocations `2776-2780`, `2928-2932`) |
| `shading.h` `CShadedLight` `106-114` | `111-119` |
| `execute.cpp` `runAmbientLights` `409-433` | unchanged lines; `423` now also tests `!lightingGateClosed()` |
| `CLAUDE.md` gotcha 46's #126 sentence `~1097`; 057 bullet `~1228`; gotcha 48 | `1123`; `1283`; `1136` |

## Measured facts (plan stage)

### M1. GitHub #126 does not reproduce on master

A surface whose only lighting call is `illuminance(P) { s += Cl; }`, lit by two lights that set `Cl = 1`, renders 2.0 in every
channel of the probe pixel under `.rslo` and `.slo`, with the raytrace and the reyes hider. The issue is closed on GitHub, but
CLAUDE.md gotcha 46 and DEVNOTES.md (the spec 057 row and the open item "The JIT emitter never lowers the 3- and 4-operand
`illuminance` forms") still describe it as open. Consequence for this spec: the one-argument form is usable in `.slo` surfaces and
volume probes, so every new probe runs in both formats (ruling 3); the documentation phase corrects the three stale texts.

### M2. A volume `illuminance` runs the spawning surface's lights (ruling 2)

A volume shader cannot read `L`, `Cl` or `Ol` on master, but it can contain an `illuminance` (the construct check is dead, R1) and
call `lightsource()` inside it. Probe: lights carry a parameter `id` (1 at world level, 2 in the spawning surface's attribute block,
4 in the hit object's block); the volume sums the ids it sees.

| Path | Hiders | Formats | Sum of ids (full sphere) | Lights run |
|------|--------|---------|--------------------------|------------|
| `Exterior` on a ray traced by a mirror | raytrace, reyes | `.rslo`, `.slo` | 3 | the spawning (mirror) surface's: 1 and 2 |
| `Atmosphere` of a surface | raytrace, reyes | `.rslo`, `.slo` | 3 | that surface's: 1 and 2 |

The hit object's light (4) never runs. Reason in the code: `shadeVolumeSegments()` calls `setShadedObject(spawn.surface,
spawn.object, spawn.attributes)`, and `iterateLights` reads `ss->currentAttributes->lightSources`; the atmosphere runs in the
surface's own state. The assumption of the spec holds as written; no maintainer decision needed.

### M3. The cone forms in a volume follow the state's N (ruled: FR-011 states it)

Same probe, second and third loops: `illuminance(P, N, PI/2)` and `illuminance(P, N, PI/4)`.

| Path | `N` in the state | `(P, N, PI/2)` | `(P, N, PI/4)` |
|------|------------------|----------------|----------------|
| Exterior/Interior segment | 0 (the step zeroes every global) | every light (sum 3) | no light (0) |
| Atmosphere | the surface's `N` (the atmosphere shares the surface's state) | lights in the cone of the surface's `N` (3 here) | the same (3 here) |

A light is culled when `dot(Ns, L) > -cos(angle) * |L|`. With `Ns = 0` that is `0 > -cos(angle) * |L|`, true exactly when
`cos(angle) > 0`. `PI/2` in single precision is 1.5707963705, slightly above pi/2, so `cos` is -4.4e-8 and no light is culled. FR-011's
"the cone forms ... select no light" is therefore true only for a segment and an angle below pi/2. Wording (adopted by ruling
Q2): "In an Interior or Exterior step `N` is 0: a cone form selects no light when its angle is below pi/2 and every light otherwise;
in an Atmosphere `N` is the surface's, so the cone forms behave as in the surface. The full-sphere forms are the portable ones." Probes
pin both measured results in an Interior or Exterior step (`PI/4` selects no light, `PI/2` selects every light), as the behaviour the documentation states; the `PI/2` one is a single-precision rounding artefact, pinned as measured (maintainer's ruling at the tasks stage).

**Ruling (Q2)**: FR-011 states this measured behaviour, and the documents recommend `illuminance(P)` in Interior and Exterior shaders.

### M4. ConstFold folds away the destination of `lightsource()` in `brushedmetal` and `cel` (ruled in scope: FR-022)

`CConstFoldPass` seeds its table from `vufloat` and erases only `instr.result`; a message builtin writes its destination as an
operand. On master, in the compiled `build/shaders/brushedmetal.rslo` (through `loc_illum_ward_anisotropic.slh`):

```
	vufloat  nonspec 0
	lightsource	("f=SF")  temporary_11 "__nonspecular" nonspec
	vufloat  temporary_12 1
	moveff  temporary_11 temporary_12
	if temporary_11 #!Label9
	...
	moveff  temporary_18 temporary_20        (1 - nonspec, folded to 1)
```

`nonspec < 1` became the literal 1 and `(1 - nonspec)` became 1: `brushedmetal` ignores a light's `__nonspecular` in both formats
(the `.slo` is emitted from the same optimized IR). `cel.rslo` is folded the same way for `__nondiffuse` and `__nonspecular` (its
`if` conditions are the literal 1).

Full scan (re-measured after the rulings, on the 319 shaders of the inventory of R13: every shipped and test `.sl` compiled by the
starting tree's `oshader`): 36 destinations of an operand-writing builtin (message builtins, `gatherHeader`, `occlusion`,
`indirectdiffuse`) start from a `vufloat` constant shortly before the call. For each, the reads in the source were compared with the
reads left in the compiled code. Only `brushedmetal` (`nonspec`) and `cel` (`nondiff`, `nonspec`) lost reads. **Correction of the
first version of this section**: the five `tests/shading_contract/shaders/cm_mm_real_msg_*` shaders are *not* folded. Their check
`(df == -4)` compiles to `feql`, which ConstFold does not evaluate, so the read survives (`feql temporary_4 df temporary_5`) and those
contract checks already observe a write. The first scan looked only 40 lines past the call and missed the read. The same holds for
`cm_nullobject*`, `cv_incident_probe`, `incident_opposite_probe`, `textureinfo_probe` and the `msgout_*` shaders: each keeps its read.

Image impact of a fix: none in the starting tree's scenes. The only scenes that use `brushedmetal` (`teapot-brushedmetal-*`, four)
light it with `ambientlight` and `finite`, which declare no `__nonspecular`, so `lightsource()` leaves `nonspec` at 0 and the
unfolded code computes exactly 1 and `true`; no scene uses `cel`. Byte impact of the fix: `brushedmetal` and `cel` (`.rslo` and
`.slo`) move, and no other compiled shader is expected to move for this rule.

Delta on the merged tree (read from the source and the compiled `.rslo` of the 13 added shaders at the tasks revision; the 36 and the 319 are the plan stage's counts and are kept as such): two of the new shaders hold
an operand-written destination. `cl_gate_probe.sl` calls `lightsource("intensity", intensity)` with `intensity` filled by `moveff` (not a `vufloat`, so not a known value) and never read after the call; `cl_msg_disp.sl` calls `surface("x", v)` with
`v` seeded by `vufloat v_1 0` and read afterwards only by `moveff r_msg v_1`, which ConstFold does not fold (the same reason as `cm_mm_real_msg_*`). Neither loses a read, so no third shader is expected to move for FR-022; T049 verifies it.

**Ruling (Q1)**: in scope, as FR-022, through the same `irOperandOutputs()` list as FR-016 (R10). The two shipped shaders are
justified and re-captured with that reason (SC-011). A contract check that fails once the rule is in is a runtime finding, never a
reason to re-capture.

### M5. Byte bounds of the pass changes (FR-015, FR-016, FR-022, FR-024)

A scan of 301 `.rslo` (the `.rslo` count of the plan-stage scan directory; the 319 of M4 and R13 is the count of compiling `.sl`, the 324 sources minus the five that need a DSO path; the plan-stage notes do not account for the 18 that differ, so the implement-stage inventory re-scans every compiling shader: 332 on the merged tree): for each `illuminance`/`illuminate`/`solar` block, the outputs written inside it by a builtin
operand (message builtins, `gatherHeader`, `occlusion`, `indirectdiffuse`) and any instruction up to 25 lines before the block that
reads one of them. Result: none. The shipped pattern declares the destination inside the loop (`float nonspec = 0;`), which puts it
in `loopDefs` through its `vufloat`; a mis-hoist needs the destination declared outside the loop. The LICM change of FR-016 is
therefore expected to move no compiled byte. The light-loop boundary part of ConstFold (FR-015) and the CSE invalidation cannot be
decided from post-pass output (a fold leaves only its literal); `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` give the
exact list at implement, and FR-020 governs any entry in it. No prototype of the passes was built at plan time (the brief limits the
plan stage to compiling with the current tree).

| Change | Measured | Bound (what can move at most) |
|--------|----------|-------------------------------|
| LICM operand outputs (FR-016) | no candidate in the 301 `.rslo` scanned (the inventory re-scans all 332); of the 13 shaders the merge added, `cl_gate_probe` declares `intensity` outside its light loop but nothing reads it. **Superseded by R14 (ruling Q7): LICM hoisted nothing at all, so "no candidate" said nothing; the fix of FR-026 changes that and its bound is measured in `validation.md`** | nothing for this rule; see R14 and FR-026 for the hoisting itself |
| CSE invalidation (FR-016) | not decidable from post-pass output | shaders with an operand-writing builtin and a repeated pure expression of its destination in one block |
| ConstFold `else` depth (FR-025, tasks-stage ruling Q6) | not measured at plan time | **to be measured at implement** (the inventory after the `else` change, and `Shaders_BytesUnchanged`): any shader whose code holds an `else` can fold more; each moved shader is justified one by one and its image stays byte-identical (only constant folding changed) |
| ConstFold light constructs (FR-015) | not decidable from post-pass output | the 27 shipped shaders whose compiled code contains `illuminance`, `illuminate` or `solar`, and the test shaders that do (on the merged tree this includes `cl_count_light` and `cl_gate_probe`) |
| ConstFold operand outputs (FR-022) | `brushedmetal`, `cel` (M4) | those two |
| ConstFold `gather` (FR-024) | not decidable from post-pass output | the ten shaders whose compiled code contains `gather` (counted on the merged tree): shipped `gather_named_probe`, `jit_pl_trace_probe`, `ray_self_hit_probe`, `sampling_jit_probe`, `volume_gather_probe`; test `tests/libshader/triage/gather.sl`, `tests/shading_contract/replay/shaders/replay_gather.sl`, `tests/shading_contract/shaders/cm_gather.sl`, `cv_surface_gather.sl`, and spec 035's `tests/closures/shaders/cl_gate_probe.sl` |
| Builtin-mask check (FR-023) | front end only | no compiled byte |

"Not decidable" means that a fold leaves only its literal. Those bounds are what `Shaders_BytesUnchanged` and
`ShaderCompilerImmutability` are read against at implement; nothing outside a bound may move.

### M6. Nothing in the shipped or test shaders exercises the runtime changes

- No `.sl`/`.slh` under `shaders/`, `tests/` or `src/` names `Ol`: FR-007, FR-008 and FR-013 cannot move an existing image through a
  shader read.
- No shader uses `illuminance(category, P, axis, angle)` (every `illuminance` call form was tallied): FR-012 cannot move an existing image.
- No existing volume shader can read `L`, `Cl` or `Ol` (refused by scope today): FR-010 cannot move an existing image.
- Readers of the surface state's buffers after `shade()` (the `Ol = 1` of R4 and the atmosphere zeroing of R5 write that state):
  a display channel can name a global, which the channel registry maps by its varying entry (`channelRegistry.cpp:60-104`,
  `outType = entry`, sampled through `sampleOrder` in `rendererDisplay.cpp:~876-891`), and a `gather()` can ask a hit for
  `surface:<global>`. No `Display` line in `examples/`, `tests/` (RIBs and the scene text of the `.cmake` files) or the RIBs the build
  wrote names `Ol`, `Cl` or `L`, and no `.sl`/`.slh` asks for `surface:Ol`, `surface:Cl` or `surface:L`. Such a scene would see a
  change: an `Ol` channel of a lit surface becomes the last light's `Ol` (1 by default) instead of 0, and an `L`/`Cl`/`Ol` channel of a
  surface with an atmosphere becomes 0. None exists, so FR-018 holds; the behaviour is documented as it is (Q3 ruling, R6).
- Static construct scan of the 137 shipped and 187 test `.sl` (200 on the merged tree; the 13 added shaders hold constructs only in their own type: `cl_count_light` is a light with `illuminate`, `cl_gate_probe` a surface with `illuminance`): the only hits of a construct in a shader of another type are in
  comments (`shadow_maxdist_light.sl`, `shadow_nolight_surface.sl`, `lightcategory_light.sl`). FR-006's inventory is expected to refuse
  nothing; it is still run at implement with the real checks.

## Decisions

### R1. The construct check runs at code generation, on the AST node (FR-001 to FR-003)

- **Today**: `requiredShaderContext` is seeded with every shader bit (`rslo.cpp:796`), the grammar only ORs bits in
  (`rslo.y:1885`, `1925`, `1940`, `1953`, `1968`, `1982`, `1995`, `2007`, `2020`), so the test in `generateCode()` (`rslo.cpp:1512`)
  never fails. Nothing else reads the member (also true on the 043 and 035 branches).
- **Decision**: `CIlluminationLoop` carries the mask `SLC_SURFACE | SLC_VOLUME`, `CIlluminateSolar` carries `SLC_LIGHT` and its
  construct name (`illuminate` or `solar`, from its begin opcode). Each node's `getCode()` tests `mask & rslo->shaderType` and
  reports one error when it fails. The test runs only in the variable-collection traversal (`rslo->collectingVariables`), and each
  node reports once (a `contextReported` flag), so a construct inside a function inlined twice still yields one error. The error stops
  `generateCode()` before any output is written (it returns on `compileError` after that traversal). `requiredShaderContext` (member,
  seed, nine grammar lines, the test) is deleted.
- **Location**: at code generation `rslo->lineNo` is the end of the file, so the node records the file and line of its keyword at parse
  time: `illuminance` already has a start rule (`rsloIlluminanceStartStatement`), and `illuminate`/`solar` get one each in the same
  style. The report goes through a small `CScriptContext::errorAt(file, line, ...)` that sets the location, calls `error()` and
  restores it, so it works with master's `error()` and with 043's diagnostic records alike. A start rule must add no bison conflict
  (checked by the build).
- **Messages** (one line each): `"illuminance" is valid only in surface and volume shaders, not in a <type> shader`;
  `"illuminate" is valid only in light shaders, not in a <type> shader` (and the same for `solar`).
- **Alternatives rejected**: (a) a parse-time test in the grammar actions: it fires for a header function the shader never calls,
  and before the shader header `shaderType` is 0; (b) seeding `requiredShaderContext` with 0 and keeping the OR scheme: same flaw, the
  actions run for uncalled functions; (c) a check in `CIRBuilder` or an IR pass: the IR has no source location and the same IR feeds
  both emitters, so the error would be later and vaguer.

### R2. Scope of a global read inside a function defined before the shader (FR-004)

- **Today**: `CScriptContext::getVariable()` (`rslo.cpp:1262-1294`) rejects a scope-restricted global only when `shaderType != 0`, so
  a function defined before the shader body is never checked; an `extern` declaration inside such a function is resolved only when
  the function is inlined (`CFuncallExpression::getCode`, `expression.cpp:1102-1121`) and is never checked.
- **Decision**: two hooks, both evaluated in `CFuncallExpression::getCode()` during the collection traversal, so only a function the
  shader actually calls is checked, and a nested call is covered by the recursion:
  1. Direct reads: when `getVariable()` resolves a scope-restricted global while `shaderType == 0`, it records (global name, file,
     line) on the nearest named function (walking `parent` past the `constantBlockName`/`constantLoopName` pseudo-functions). At
     inlining, each record whose mask excludes `shaderType` is reported with its own location.
  2. `extern` reads: when the extern mapping resolves to a global (`SLC_GLOBAL`) whose mask excludes `shaderType`, the same error.
  The message is the existing one: `Variable "L" is not valid in this shader type`. Each function reports once (a flag on
  `CFunction`).
- **Global table**: `L`, `Cl` and `Ol` gain `SLC_VOLUME` (`rslo.cpp:1150`, `1158`, `1159`).
- **Kept**: reads in the shader body are still checked at parse time; reads outside any block stay legal (FR-005, decision 1); the
  `loc_illum_*.slh` and `standard.slh` functions read `L`/`Cl` inside `illuminance`, directly or through `extern`, and are inlined
  into surfaces only.
- **Found**: the builtin functions' scope mask (`CFunctionPrototype::compatibleShaders`) is stored and never read: a second dead check of
  the same kind. In scope since ruling Q4: R13.

### R3. `Ol` per light: a new `CShadedLight` field, the parameter layout untouched (FR-007 to FR-009, FR-013)

- **Decision**: `CShadedLight` (`shading.h:106-114`) gains `float *savedOl` (3 floats per vertex), allocated with `savedState[0]`
  and `savedState[1]` and kept on recycling exactly as they are. `savedState[2 + i]` (the parameters `lightsource()`,
  `__nondiffuse` and `__nonspecular` read) does not move, so existing `.slo` run without recompiling.
- **Save sites** (copy `varying[VARIABLE_OL]` into `savedOl`):
  - interpreter: the `saveLighting` macro (`execute.cpp:58-115`), used by `ILLUMINATEEND`'s and `SOLAREND`'s expressions
    (`shaderOpcodes.h:335`, `485`);
  - JIT: `jitIlluminateEnd` (`shading.cpp:~2711-2780`) and `jitSolarEnd` (`~2870-2945`).
- **Copy-in sites** (copy `savedOl` into `varying[VARIABLE_OL]` for the points whose tag is 0, next to `L` and `Cl`):
  - interpreter: `ILLUMINATION1EXPR_PRE`, `ILLUMINATION2EXPR_PRE` and `ENDILLUMINATIONEXPR_PRE` (`shaderOpcodes.h:46-85`, `100-141`,
    `153-180`); the three identical copy loops become one macro, so the three cannot drift;
  - JIT: `enterLight` (`shading.cpp:~2948-2980`).
- **Ambient entries** (`alights`, never on the `lights` list, so never copied in): `savedOl = NULL` where they are allocated:
  `runAmbientLights` (`execute.cpp:~409-416`), `callAmbient` (`shading.cpp:~2296-2303`), `prepareAmbient` (`~2516-2523`) and the photon
  hider (`photon.cpp:~186-192`). `ralloc` does not zero memory, so every allocation sets the field.
- **Area lights**: `iterateBoundAreaLight` scales only `savedState[1]` of the entries a run pushed (`shading.cpp:~2231`); `savedOl` is
  saved as the light left it and never scaled (FR-013, ruling 1).
- **Not copy-in sites**: `rsl_illuminance_setup`/`rsl_illuminance_next` (`rslBuiltins.cpp:~287-410`, reading `savedState[0]`/`[1]`)
  have no caller (GitHub #275, out of scope); `rsl_diffuse_1v` and the `DIFFUSE`/`SPECULAR` macros read `L`/`Cl` for their own sums, not
  the shader-visible globals.
- **Alternative rejected**: a slot at the end of `savedState` (`savedState[2 + numGlobals]`): it keeps the indices but ties `Ol` to a
  per-run array length that the recycling code rebuilds, and the brief fixes a field.

### R4. `Ol = 1` before every light run, three ambient sites not two (FR-007)

- **Decision**: `clearLightGlobals()` (`shading.cpp:2058-2061`, a file-local helper today) zeroes `L` and `Cl` and sets `Ol` to 1, and
  becomes a private static member of `CShadingContext` so that `execute.cpp` can call it.
- **Call sites**: `iterateLights` (classic lights, `shading.cpp:2135`), `iterateBoundAreaLight` (`2217`, on the composite table, whose
  `Ol` entry is the receiver's buffer), `callAmbient` (`2316`), `prepareAmbient` (`2533`), and **new**: the interpreter's
  `runAmbientLights` macro (`execute.cpp:~423-433`), which `ambient()` under `.rslo` uses and which #236 did not cover. On master an
  interpreter ambient light therefore starts with the previous light's `L` and `Cl`, unlike the JIT's; the parity probe of US1
  scenario 5 covers it.
- **Photon hider**: its own light runs (`photon.cpp`) stay as they are (gotcha 48, spec assumption); no photon path reads `Ol`.

### R5. The atmosphere starts with `L`, `Cl` and `Ol` at 0 (FR-010)

- **Today**: one execution site, `shade()` (`shading.cpp:1600-1606`, `groupExecute(atmosphere, ...)` when `g.pathDepth == 0`); the
  atmosphere runs in the surface's state and sees what the surface's last light loop left.
- **Decision**: zero the three globals of `varying` immediately before that call, with the same helper `shade()` already uses at
  `1521-1525` (factored as `zeroLightGlobals()`). The light cache (`lightsExecuted`) is not reset: a cache hit restores each light's
  saved values on copy-in, so it is correct. `shadeVolumeSegments()` already zeroes every global of its state (`shading.cpp:~712-720`).
- **Image impact**: none (M6: no volume shader can read the three today).

### R6. The state after a light loop (ruled: documented as it is)

Lights run in the receiver's varying table. After any light run (an `illuminance` loop, or `diffuse()`/`specular()`/`ambient()`),
`L` and `Cl` hold the last light's values; after this spec `Ol` holds the last light's `Ol` (1 by default). Gotcha 48's "outside they
read as zero" is already true only before the first light run. This spec does not change that (no requirement asks for it, and no
shader reads `Ol`).

**Ruling (Q3)**: documented as it is, with no restore at the loop exit. The extended gotcha 48 (FR-017) says that `L`, `Cl` and `Ol` read
0 until the first light runs in the shading call, and afterwards hold the last light's values (`Ol` 1 by default).

### R7. The interpreter's `illuminance(category, P, axis, angle)` (FR-012)

`DEFOPCODE(IlluminationCat2, ...)` (`shaderOpcodes.h:148`) passes `ILLUMINATION_RUNLIGHTS`; it becomes `ILLUMINATION_RUNCATLIGHTS`,
as `IlluminationCat1` (`:93`) does. The category rule (leading `-` inverts) is `CATEGORYLIGHT_PRE` and `iterateLights`', shared with
the JIT since #200. DEVNOTES.md's open item for it is closed by this spec (wording without closing keywords).

### R8. The JIT emitter's `illuminance` (FR-014)

`llvmEmitter.cpp:1519-1522` skips a malformed `illuminance` (`continue`) and so runs its body once, unmasked. Decision: replace it with
the hard error `illuminate`/`solar` use (`return false` and a message naming `illuminance` and the unresolved operand), and accept
only the operand counts the compiler emits: 3, 4, 5 and 6 (`expression.cpp:2448-2500`); any other count is the same error. The test
extends `LibShader_IlluminationOperands` (`test_illumination_emitter.cpp`), which already drives `emitLLVMBitcode()` with hand-built
modules for `illuminate`/`solar`. GitHub #237 (the general silent skip) stays open.

### R9. ConstFold respects light constructs, `gather` and operand writes (FR-015, FR-022, FR-024)

`CConstFoldPass::foldFn` (`passConstFold.cpp:283-389`) treats `forbegin`/`forend`/`if`/`else`/`endif` as boundaries, but counts `else` as +1 and `endif` as -1, so every `if`/`else`/`endif` leaves the depth one too high (found at the tasks stage; ruling Q6, FR-025: `else` stops adding to the depth, it is a boundary inside the same nesting level and still flushes). Its pre-scan
collects every variable assigned at depth > 0 and the sweep flushes those at each boundary. Decision: add `illuminance`, `illuminate`,
`solar` to the depth-increasing set and `endilluminance`, `endilluminate`, `endsolar` to the decreasing set, in the pre-scan and the
flush. That covers both directions of FR-015: a value known before the loop is not carried into it for a variable the body assigns,
and a value the body assigns is not carried out. `illuminate`/`solar` are conditionals (masked), not loops, and are bounded for the
same reason as `if`.

- **`gather` (FR-024, ruling Q4)**: `gather` joins the depth-increasing set and the flush, `gatherElse` the flush only (no depth change, as the corrected `else`), `gatherEnd` the decreasing set
  and the flush, in the same change. `gatherHeader` is not a boundary: it sits before the loop and writes the outputs (next point).
  (`gatherElse` closes the hit branch and opens the miss branch, like the corrected `else`: it flushes and adds nothing to the depth, ruling Q6.)
- **Operand writes (FR-022, ruling Q1)**: at an instruction with operand-written outputs (`irOperandOutputs()`, R10), each output is erased
  from the table, and in the pre-scan it counts as assigned when the instruction is at depth > 0. One list, the same as LICM's, CSE's
  and uniform lifting's.
- **Measured at task revision (2026-11-26, the starting `oshader`, compiler unchanged by the merge)**. ConstFold's table is seeded only by `vufloat result <literal>`: a `uniform float x; x = 1;` compiles to `moveff x 1` and is never a known
  value, not even with no control flow, so the probes use `varying` locals and the hand-built IR of T033 to T036 seeds with `vufloat x 1`. The old rule's cost is on a variable assigned **after** an `if`/`else`/`endif`, not before it (the pre-scan flags
  what is assigned at depth above 0, and the depth stays at 1 after the first construct). Probe sources and the lines that matter (`#!Code`, `.rslo`):

  | Probe (all `surface`, `varying float` locals) | Body | Compiled `w` | Verdict |
  |---|---|---|---|
  | A: the shape T036 (f) had before the revision | `y = 0; z = 0; x = 1; if (c > 0) { y = 2; } else { z = 3; } w = x + 1;` | `vufloat  w 2` | folds on the starting code: **green control** |
  | B: the red case | `y = 0; z = 0; v = 0; if (c > 0) { y = 2; } else { z = 3; } x = 1; if (d > 0) { v = 4; } w = x + 1;` | `vufloat  x 1` ... `addff  w x temporary_0` | not folded: **red** |
  | B nested | as B with `if (e > 0) { q = 1; } else { q = 2; }` inside the first `if` branch | `addff  w x temporary_0` | not folded: **red** |
  | B without the `else` | `... if (c > 0) { y = 2; } x = 1; if (d > 0) { v = 4; } w = x + 1;` | `vufloat  w 2` | folds (the depth is balanced): isolates the `else` as the cause |
  | C: no later boundary | `y = 0; z = 0; if (c > 0) { y = 2; } else { z = 3; } x = 1; w = x + 1;` | `vufloat  w 2` | folds: green control |
  | control: no control flow | `x = 1; w = x + 1;` | `vufloat  w 2` | folds |

  The `gather` and light-construct variants of A or B cannot be red on the starting code, because neither construct is a boundary there. Q6's symptom text ("assigned before the construct ... still treated as control-flow assigned") is
  therefore narrower than it reads: the ruling (`else` adds no depth) stands, its bug is the one in the table.
- **Tests**: `test_light_loop_passes.cpp` (R12): the light-loop cases, `float d = 0; lightsource("x", d); if (d < 1)` keeping its
  comparison, and a `gather` body that reassigns a value known before it and one read after `gatherEnd`.
- **Bytes**: M4 and M5.

### R10. One list of operand-written outputs for every pass (FR-016, FR-022)

- **Helper**: one function, `irOperandOutputs(const IRInstr &)`, in a new `passes/irOutputs.{h,cpp}`: the message builtins' last
  operand, `gatherHeader`'s values from operand 6 by twos, `occlusion`'s and `indirectdiffuse`'s values from operand 4 by twos: exactly
  the rule `CUniformLiftingPass::collectGatherOutputs` (`passUniformLifting.cpp:66-113`) applies today, which is rewritten to call it
  (a refactor with no change of output: every compiled byte is compared).
- **LICM** (`passCSE.cpp:283-295`): `loopDefs` also takes `irOperandOutputs(instr)` of every instruction in the body.
- **CSE** (`passCSE.cpp:~185-195`): `invalidateVar` is also called for each operand-written output, so an expression of the old value is
  never reused after the call (within a block, the only scope CSE works in).
- **ConstFold** (R9): erases each operand-written output at the writing instruction (FR-022).
- **Expected bytes**: M5.

### R11. No interface version step (FR-021, SC-009)

`CShadedLight` and `clearLightGlobals` are internal to `libRSLRuntime` (`shading.h` is not in `OPENRENDER_PUBLIC_HEADERS`). No `op_*`
signature changes: `jitIlluminateEnd`, `jitSolarEnd` and `enterLight` are reached through the existing `op_illuminate_end`,
`op_solar_end` and `op_illuminance_*` entries. No `.rslo`/`.slo` format change: no new opcode, no new operand. `kRendererServicesVersion`
stays 2.6.1. A `.slo` compiled on master runs unchanged (a validation step with the starting tree's compiled `.slo`, R12).

### R12. Test inventory (labels: existing ones where they fit)

| Area | Test | Where | Label(s) |
|------|------|-------|----------|
| Construct check (US2.1-2.3) | five refusal fixtures: surface with `illuminate`, surface with `solar`, displacement with `illuminance`, light with `illuminance`, volume with `illuminate`; one error each, naming construct and type | new `src/libshader/tests/test_light_globals_scope.cpp`, fixtures under `src/libshader/tests/fixtures/light_globals/` | `libshader;compiler;unit` |
| Uncalled header function (US2.4) | a surface including a header whose uncalled function contains `illuminate`: compiles, `.rslo` bytes equal the control's | same | same |
| Global scope through functions (US2.5) | displacement calling a header function that reads `L` directly and one through `extern`: refused with the location of the read; a surface calling the same: compiles | same | same |
| Volume globals (US3.1) | a volume shader with `illuminance(P) { Ci += Cl * length(L); }` compiles to `.rslo` and `.slo` | same | same |
| Shipped headers (US2.6) | a surface using each `loc_illum_*.slh` and `standard.slh` compiles | same | same |
| Outside-block reads (US2.7) | a surface reading `L`, `Cl`, `Ol` outside any block compiles with no diagnostic | same | same |
| Inventory (FR-006) | every shipped and test `.sl` compiles with the checks (a scripted run, recorded in validation.md) | task, not a test | n/a |
| ConstFold (US6.1) | `x = 1; illuminance(P) { y = x * 2; x = 5; }` then a use: the post-pass IR keeps `mulff y x 2` in the loop and does not fold `x` after it; the same for an `illuminate` block | new `src/libshader/tests/test_light_loop_passes.cpp`, driving the passes on hand-built `IRModule`s like `test_gate_hardening.cpp` | `libshader;compiler;unit` |
| CSE/LICM (US6.2) | a reader of a `lightsource()` destination declared outside the loop stays in the loop; CSE does not reuse an expression of the destination across the call | same | same |
| Operand-output fold (US6.5, FR-022) | `float d = 0; lightsource("x", d); if (d < 1)` and `1 - d`: both survive; the same for a message builtin and a `gather` output | same | same |
| `else` depth (US6.7, FR-025, SC-014) | a variable assigned after an `if`/`else`/`endif`, then a later boundary, then a read folds (red on the starting code, plain and nested; measured, R9); green controls: assigned before the construct, no later boundary, no `else`, and the `gather`/`gatherElse` and light-construct variants (guarded by T050 (h)); a variable written in the `if` or in the `else` branch never folds after the `endif`, and the `if` branch's value is not read as a constant in the `else` branch (green on the starting code, since the old rule is strictly more conservative: its red evidence is a mutation run) | same | same |
| `gather` boundaries (US6.6, FR-024) | a value known before `gather` and reassigned in its body is not folded inside; a value assigned in the body or the `else` part is not folded after `gatherEnd` | same | same |
| Builtin masks (US2.8-2.10, FR-023) | displacement calling `diffuse(N)`: one error at the call's line; uncalled header function calling `diffuse` in a displacement: compiles, bytes equal; `bake3d` and a message builtin in a displacement: compile; one fixture per corrected mask (R13) | `test_light_globals_scope.cpp` | `libshader;compiler;unit` |
| Moved shipped shaders (SC-011) | `brushedmetal`, `cel`: references re-captured on both platforms with the reason recorded in `validation.md` | `Shaders_BytesUnchanged`, `ShaderCompilerImmutability` | `libshader;regression` (existing) |
| Emitter (US6.3) | an `illuminance` with an unresolvable `P`, and one with 2 and 7 operands: `emitLLVMBitcode()` fails, no `.slo`, a message naming `illuminance` | extend `test_illumination_emitter.cpp` | `libshader;compiler;unit` (existing `LibShader_IlluminationOperands`) |
| Per-light `Ol` (US1.1-1.4) | probe surface writing `Ol` read inside `illuminance` into `Ci`, weighted by light so each light's value is visible in one pixel; lights: `Ol = (0.25, 0.5, 0.75)`, unset, `(0.5, 0.25, 0.125)`; hand-computed pixel; 3 hiders x 2 formats; a mixed-format pair (`.slo` light, `.rslo` surface and the reverse) | new `tests/visual/light-globals-scenes.cmake`, test shaders `tests/visual/shaders/lg_*.sl` compiled into the build tree (the shadow236 pattern) | `visual;regression;shading_parity;light_globals` |
| Ambient and area light (US1.5) | an ambient light and an `AreaLightSource`-bound light seen inside `illuminance` with `Ol` 1; the interpreter's `ambient()` after a light that leaves `L`/`Cl` set: same pixel in both formats | same | same, plus `arealight` for the bound-light case |
| Atmosphere (US4) | atmosphere writing `L`, `Cl`, `Ol` read outside `illuminance`: 0 in both formats, with and without the surface's lights | same | same, plus `volume` |
| Volume illuminance (US3.2) | Interior via a traced ray and Atmosphere, one light, `Ci += Cl * length(L)` style closed form: hand-computed pixel, both formats, raytrace/reyes/zbuffer | same | same, plus `volume` |
| Category with cone (US5) | lights in categories `a` and `b`, `illuminance("a", P, N, PI/2)` and `"-a"`: one-light value, both formats; the other three forms unchanged | same | same |
| Thread identity (SC-004) | the scenes above as files (`examples/rib/tests/lightglobals-*.rib`, generated by `specs/059-light-globals-in-blocks/tools/gen_scenes.py`) join the determinism sweep, with the test-shader directory in front of `SHADERS` for these entries only (the spec 057 pattern) | `tests/visual/determinism-scenes.cmake` (a BEGIN/END spec 059 block) | `determinism-sweep` |
| Old `.slo` (SC-009) | a validation step, not a committed fixture (bitcode is tied to the LLVM that wrote it, so a fixture made on macOS may not load on the Linux tree): the starting tree's compiled shipped `.slo` (kept aside before the first rebuild) are put first on `SHADERS` and the `lightsource`/`__nondiffuse` scenes (`-L shading_parity` entries of `lightsource-scenes.cmake`) and the `Shadow236_*` scenes render the same pixels as with the rebuilt `.slo` | `validation.md` | n/a |
| Unchanged images (FR-018) | the everyday run and the sweep, byte-identical to the starting tree | validation | n/a |

Every new expected value is computed by hand (the light sets a constant `Cl` and `Ol`; the surface writes them unchanged or summed),
never captured from a render. A probe pixel is compared with `test_pixel_probe` at a tolerance of 1e-6 on a float display.

## Overlap with the specs in flight (ruling 4)

**Updated at the tasks revision: spec 035 has landed and is in the base (`4cf35960`, in master `1e4c5b47`); spec 043 is still in flight and not in the base.** The table below is the plan stage's, measured against master `36988670`: 043 by
`git diff <merge-base dd0c8f1e>..043-compiler-library`, 035 by its worktree's index against master. Its 035 column is now history. On the merged tree: `iterateLights` opens with `if (lightingGateClosed()) return;`
(`shading.cpp:2102`), `callAmbient` and `prepareAmbient` test `!inShadow && !lightingGateClosed()` (`2343`, `2563`), and **`runAmbientLights` tests `inShadow == FALSE && !lightingGateClosed()` (`execute.cpp:423`)**, so there is no
conflict left to resolve: the fifth `clearLightGlobals` call goes inside the per-light loop of that macro, inside 035's gate, and 035's gate is untouched. `shading.h` carries 035's blocks (`:73-76`, `:224-227`, `:483-495`, `:1164-1165`, `:1320`); the
private static declaration goes beside the other private statics. 043's column is unchanged and still applies if its shapes are present in the tree when T002 looks.

| File (059's edit) | 043 | 035 | Size of the collision |
|-------------------|-----|-----|-----------------------|
| `compiler/rslo.cpp`: delete the dead check (`1512-1514`) | splits `generateCode()` into `prepareCode()`/`writeCode()`; the check is the first statement of `prepareCode()`, inside 043's hunk `-1506,7` | none | a 3-line textual conflict; resolution: delete the check in `prepareCode()` |
| `compiler/rslo.cpp`: delete the seed (`796`), add `SLC_VOLUME` (`1150-1159`), `getVariable()` record (`1284-1290`), `errorAt` | constructor body moves under `construct()` (`+760,23` before line 783: the seed line stays in place); destructor split (`1179-1255`); `printDefine` (`1326-1330`) | none | adjacent, expected clean; `getVariable` is 40 lines from `printDefine` |
| `compiler/rslo.h`: drop `requiredShaderContext` (`403-406`), add `errorAt`, `CFunction` fields | adds members (`+329`, `+352`, `+364`, `+376`, `+449,4` after line 416) | none | adjacent to `+449` (10 lines), expected clean |
| `compiler/rslo.y`: nine grammar lines (`1885-2020`), two start rules | `74-78`, `2822-2903` (the driver) | none | none |
| `compiler/expression.{h,cpp}`: node fields, `getCode` checks (`2384-2600`), extern and record checks (`1071-1130`), builtin-mask check in `CBuiltinExpression` (`1188-1600`) | `165-210` (top of file) | none | none |
| `compiler/rslo.cpp`: the mask corrections in `addBuiltInFunction` calls (`842-856`, `992-998`, `1032-1038`) | none between `783` and `1179` (the lines stay inside the body 043 moves under `construct()`, unchanged) | none | none |
| `compiler/llvmEmitter.cpp`: `1519-1522` | every emitter `fprintf(stderr, ...)` becomes `emitterMessage(...)`, including `illuminance`'s category message at `1494-1499` | none | 20 lines apart, expected clean; the new message must use `emitterMessage` if 043 lands first |
| `compiler/passes/passConstFold.cpp`, `passCSE.cpp`, `passUniformLifting.cpp`, new `irOutputs.*` | `passManager.{h,cpp}` only | none | none |
| `src/libshader/tests/CMakeLists.txt` | eleven one-line hunks (target renames) | none | new tests appended at the end; a rename of the library target (`libshader_compiler` to `libRSLCompile`) must be followed |
| `shading/shading.cpp`: `clearLightGlobals` (`2054-2061`) | none | adds a gate at the top of `iterateLights` (`2068`, +5 lines) | adjacent (about 7 lines), expected clean |
| `shading/shading.cpp`: ambient `savedOl` lines (`~2297`, `~2517`) | none | edits `if (!inShadow)` in `callAmbient` (`2308`) and `prepareAmbient` (`2528`) | about 10 lines apart, expected clean |
| `shading/shading.cpp`: atmosphere zeroing (`1600-1606`), `shade()` helper (`1521-1525`) | none | rewrites the surface-execute block (`1558-1564`) and adds a delivery after the atmosphere (`1620`) | 15 to 35 lines apart, expected clean |
| `shading/shading.cpp`: `jitIlluminateEnd`, `jitSolarEnd`, `enterLight` (`2711-2980`) | none | none | none |
| `shading/execute.cpp`: `runAmbientLights` (`409-433`) and `saveLighting` (`58-115`) | none | edits the `inShadow` line at `423`, the line next to which R4's `clearLightGlobals` call lands | a real conflict of a few lines in one macro; resolution: keep 035's gate and add the call inside the loop |
| `shading/shading.h`: `CShadedLight` (`106-114`), `clearLightGlobals` declaration | none | `72-75`, `219-226`, `474-494`, `1141-1144`, `1295` | none near `CShadedLight`; the private-static declaration should go away from 035's blocks |
| `shading/shaderOpcodes.h`, `hiders/photon.cpp` | none | none | none |
| `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, `RISPEC_GAPS.md` | yes (043's documents) | yes (035 staged edits) | documentation only; whoever merges second rebases the prose (gotcha 48's extension is 059's alone) |

### R13. The builtins' shader-type masks become a real check (FR-023, ruling Q4)

- **Today**: `addBuiltInFunction(name, prototype, scope, nonuniform)` (`rslo.cpp:842-1140`) stores `scope` in
  `CFunctionPrototype::compatibleShaders` (`rslo.h:294`), and nothing reads it. Every builtin call becomes a `CBuiltinExpression` with its
  prototype (`rslo.y:1415`, `2328`, `2508`, `2634`; DSO operands through `enumerateDso`, mask 0).
- **Masks on master**: only ten names carry a restriction: `Du`, `Dv`, `Deriv` (`SLC_SURFACE | SLC_DISPLACEMENT | SLC_VOLUME`, all
  overloads) and `ambient`, `clearlighting`, `diffuse` (both overloads), `specular`, `specularbrdf`, `phong` (`SLC_SURFACE`). Every other
  builtin is registered with 0 (for example `bake3d`, `texture3d`, `lightsource`, `surface`, `trace`, `shadow`) or with the constructor's
  all-types default. 0 must keep meaning "no restriction": read as a mask, it would refuse `bake3d`, `texture3d` and every DSO operand in
  every shader.
- **Inventory (measured with the starting tree)**: every `.sl` under `shaders/`, `tests/`, `src/` and `examples/` (324 files) compiled by
  the starting tree's `oshader` into a scratch directory, `.rslo` only (the front end is shared with `--jit`): 319 compiled; the five that
  did not are the `tests/plugins/shadeop/probe*.sl` shaders, which need their DSO path and call only DSO operands (mask 0). The compiled
  code holds exactly the code that reaches the shader (an uncalled header function leaves nothing), with each builtin call written as
  its name and prototype, and line 3 gives the shader's type. Uses of the masked builtins: `ambient` 22, `diffuse` 27, `specular` 17,
  `Du` 36, `Dv` 36, `Deriv` 2, `phong` 2, `specularbrdf` 2, `clearlighting` 1, all in surface shaders; `lightsource` 33, all in surfaces.
  **With the starting masks the check refuses none of the 319 shaders, and with the corrected masks below it refuses none either.**
  (A builtin call DCE removed is invisible to the scan; none of the masked builtins is on DCE's removable list.)
- **Inventory on the merged tree** (tasks revision, the starting `oshader`, `.rslo`): 337 sources (137 under `shaders/`, 200 under `tests/`), 332 compile, the same five `tests/plugins/shadeop/probe*.sl` do not. Calls of the masked builtins (call counts, counted as above): `ambient` 24, `diffuse` 29, `specular` 18,
  `specularbrdf` 3, `phong` 3, `clearlighting` 1, `Du` 37, `Dv` 37, `Deriv` 2, `lightsource` 34; the difference from the plan-stage counts is exactly the 13 added shaders. Every shader that uses `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`, `specularbrdf` or `lightsource` is a surface
  shader; the six shaders that use `Du`, `Dv` or `Deriv` are surface shaders too (none is an imager, transformation or generic shader). The same refusal-free result therefore holds for the corrected masks on the merged tree; the implement-stage run is the proof.
- **The masks against RISpec 3.2** (accepted as written by ruling Q5, 2026-11-26; final for FR-023):

| Builtin | Mask on master | RISpec 3.2 | Proposed |
|---------|----------------|------------|----------|
| `Du`, `Dv`, `Deriv` | surface, displacement, volume | §15.1 (Mathematical Functions): no shader-type restriction stated | **decided**: add **light**: a light runs over the receiver's grid and has `u`, `v`, `du`, `dv`, `s`, `t` in openRender's global table (an area-light sample run and a volume segment are 0-D, where a derivative is 0). Imager, transformation and generic stay excluded unless the Phase 2 runtime check shows the derivative is defined there |
| `ambient`, `diffuse`, `specular`, `phong` | surface | §15.6 defines them through `illuminance`, which §13.3 places in surface shaders | **surface and volume**, to follow FR-001's volume `illuminance` extension (they are `illuminance` loops) |
| `clearlighting` | surface | not in RISpec (openRender) | **surface and volume**, like the functions whose cache it resets |
| `specularbrdf` | surface | §15.6: a function of its arguments (`L`, `N`, `V`, `roughness`); no light, no restriction | **no restriction** (0) |
| `lightsource` | none (0) | §15.6: "only available inside illuminance blocks" | **surface and volume** (the shader types that may hold an `illuminance`); the lexical "inside a block" part stays legal and silent, as decision 1 does for `L` and `Cl` |
| every other builtin | none or all | no restriction found | unchanged |

- **Hook**: like R1. `CBuiltinExpression` records the file and line at construction (the call's location while it is parsed). Its
  `getCode()` tests `compatibleShaders` against `rslo->shaderType` in the collection traversal only, when the mask is non-zero, and
  reports once per node: `Function "diffuse" is valid only in surface and volume shaders, not in a displacement shader`. A call inside a
  function is checked only when the function is inlined, so an uncalled header function never trips it; one call site gives one error,
  however often its function is inlined.
- **Bytes**: none (front end only).
- **Tests**: `test_light_globals_scope.cpp` (R12): a displacement calling `diffuse(N)` (one error at the call's line), a light calling
  `ambient()`, a header with an uncalled function calling `diffuse` included by a displacement (compiles, bytes equal to the control's),
  `bake3d` and a message builtin from a displacement (compile), and one fixture per corrected mask (`Du` in a light compiles,
  `specularbrdf` in a light compiles, `diffuse` in a volume compiles, `lightsource` in a displacement is refused).
- **Inventory again**: the FR-006 run includes this check with the Q5 masks; any refusal stops the work and is reported.

### R14. LICM hoists nothing today; the fix and its soundness conditions (FR-026, ruling Q7)

- **Measured (Phase 3 red run, 2026-11-26)**. The scaffold control of `test_light_loop_passes.cpp`, "a loop-invariant pure expression with no operand writer in the loop is hoisted" (`illuminance P ...; mulff t p q; ...; endilluminance`), stays in the loop. On a compiled shader too:
  `illuminance(P, N, PI/2) { float k = Ka * Kb; ... }` keeps `mulff temporary_2 Ka Kb` after `illuminance`. So no compiled `.rslo` or `.slo` has ever had an instruction hoisted by LICM, and research M5's "no mis-hoisted reader" was true because nothing is hoisted, not because the pattern is absent.
- **Root cause** (`passCSE.cpp:289-367`): `loopDefs` (`:289-295`) takes the result of every instruction of the loop body, the candidate's own included; the candidate test (`:317`) skips an instruction whose result is in `loopDefs`; so every candidate with a result is skipped. The self-entry is the defect, but dropping it blindly would be unsound (below): the test was meant to say "the result is defined elsewhere in the loop too", and `:367`'s `loopDefs.erase(copy.result)` shows the intent of a set that holds what the loop defines *other than* the instructions already hoisted.
- **Loop kinds**. The pass's loops today are the light constructs (`illuminance`, `illuminate`, `solar`: `isLoopBegin`). The fix adds `forbegin`/`forend` (`for` and `while` both compile to them: `whilebegin` exists only in the emitter) and does not add `gather`:
  a `gather`'s loop edge is an IR label (`gatherEnd #!Label4` jumps to the block that holds `gather`), so the instruction would have to go before the `gatherHeader` and out of its label block; its outputs (the `gatherHeader` value operands) still count as definitions of any loop that contains it. Nothing is hoisted out of a `gather`; this is a decision, recorded here and tested (a pure invariant in a `gather` body stays), and can be revisited without touching the rest.
- **Soundness conditions** (each has a positive case that hoists and a negative case that stays, in `test_light_loop_passes.cpp`; the negatives are guarded by the mutation runs of T042c):
  - (i) *What is defined in the loop.* Every operand of the candidate must be undefined in the loop. Defined means: the `result` of any instruction in the loop range; every value written through an operand, from the one list `irOperandOutputs()` (R10: the message builtins' last operand, `gatherHeader` values from operand 6, `occlusion`/`indirectdiffuse` values from operand 4); the implicit per-iteration globals `L`, `Cl` and `Ol` for a light construct and for any loop that contains one (the construct's iteration writes them; `isLoopBoundVar` already names them, by `symbolName`); and the outputs of a `gatherHeader` inside the loop. A reader of such a value stays. **`diffuse()`, `specular()`, `phong()`, `ambient()`**: checked how the compiler encodes them (`diffuse ("c=n") temporary_6 N`): an ordinary builtin opcode with its operands and nothing that shows the light globals it reads, so it is *not pure* (not in `isPure`) and is never a candidate, and its result is defined in the loop, which keeps every dependent (`mulvv temporary_5 Cl temporary_6`) in the loop too. The rule is therefore "only the pure list is hoisted", not "a call that reads L/Cl is recognised": no opcode has to be taught which globals it reads.
  - (ii) *The result.* Defined exactly once in the loop range (count the results of every instruction, nested ones included); not an operand of the candidate itself (`acc = acc + p`) nor of any instruction before it in the range (a read before the definition sees the previous iteration's value, and on the first one the value from before the loop); not written through an operand by any instruction in the range; and **not referenced outside the loop range at all** (neither read nor written, in the Code function or in Init, the loop's own begin and end instructions counted as outside). The last condition is what the starting code's self-entry tried to say and the task text did not list: when a loop runs zero times (no light reaches the point, `for` with a false condition) the original leaves the result untouched while the hoisted instruction would overwrite it, and the last iteration's value is only the hoisted one if the loop ran. Only a result nobody outside the loop can see makes the hoist unobservable. It is conservative: the compiler reuses `temporary_N` registers all over a function, so most temporaries fail it and what hoists are the loop-private ones; a liveness-based relaxation (the first reference after the loop is a definition at the same nesting) is out of scope here.
    The result must also be a local or temporary of the module's variable table: not a global (`Ci`, `Oi`, ... are observed after the shader runs even if no instruction reads them), not a parameter or output, not an array, and not unknown to the table.
  - (iii) *Purity.* Only the pass's own `isPure` list (moves, constant loads, float and vector arithmetic, comparisons, math, component reads and constructors), minus the read-modify-write component writes `setxcomp`/`setycomp`/`setzcomp` (the result is an implicit operand), and never an instruction with a stochastic call-site ordinal (`callSite >= 0`). Nothing with a texture, shadow, trace, message-passing, random or shader-state opcode: none of those is in `isPure`.
  - (iv) *Every loop kind and nesting.* The candidate must sit at nesting depth 0 of the loop body: not inside an `if`/`else`, an inner loop (`forbegin`, a light construct) or a `gather`. The pass restarts after each hoist and tries every loop, so an instruction in an inner loop that is invariant for both loops is hoisted to the inner loop's front (depth 0 of the outer body) and then out of the outer loop, and one invariant only for the inner loop stops at the outer body. Defined-in-loop sets are computed per loop over its whole range, so what an inner loop defines counts for the outer one. The insertion point stays "immediately before the loop-begin instruction", so the loop's own begin operands (`illuminance P N angle`) never see the hoisted result (they are outside the loop range, and condition (ii) bars a result they reference).
  - (v) *Masks.* A hoisted instruction runs under the mask that is in effect at the loop's entry, the body's instruction under the body's (a subset: the light selection of one iteration, the lanes still in a `for`, the `if` masks). So the instruction is evaluated for extra lanes, and extra lanes only: for any lane that reads the result in the loop, the operands are the same values the iteration would have read (condition (i): nothing in the loop changes them), the opcode is pure and side-effect free (no trap: float arithmetic yields inf or NaN, never an exception), and the result is the same; lanes that did not run the body never read it (condition (ii): the result is unreferenced outside the loop, and every read inside follows the depth-0 definition under a mask that is a subset). A uniform result is computed once either way. A varying condition that guards an instruction inside the body (`if (c) { t = a * b; }`) is depth 1, so that instruction is not a candidate (condition (iv)): its extra evaluation would be harmless by the argument above, but the read of `t` outside the `if` would not be, and the pass does not analyse that.
- **Bytes** (the byte bound is measured at implement, not assumed): the conditions make the set small (the starting `.rslo` carry few loop-private registers). A read-only prototype of the fix, run over the 337 inventoried shaders at task revision, is in `validation.md` ("Phase 3, ruling Q7"). Each moved shader is justified (T051) and its image stays byte-identical (a pure instruction moved, nothing else).
- **Tests**: `test_light_loop_passes.cpp`: the restored scaffold control and one positive and one negative case per condition; mutation runs (T042c) remove each condition in turn and the matching negative goes red.

## Out of scope (ruling 5)

GitHub #271 (a diagnostic for a use of `L`, `Cl` or `Ol` outside a block, or a `shadow()` outside a light), #273 (the light cache
compares `costheta` through a pointer into released memory), #274 (`solar(axis, angle)` ignores its angle), #275 (the dead
`rsl_illuminance_*` entry points). #237 stays open (FR-014 covers `illuminance` only). The two findings of this research that the first plan
left out (the dead builtin masks, ConstFold and `gather`) are in scope since the rulings (R13, R9).
