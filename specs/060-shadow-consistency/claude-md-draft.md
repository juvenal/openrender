# CLAUDE.md draft (spec 060, T148)
The edits to `CLAUDE.md`, exactly as applied in this worktree (authorized by the maintainer for the worktree only; T149's pause is covered by that authorization, recorded in validation.md). Each hunk names where it goes, the text it replaces (an excerpt where long) and the text that replaces it.
- No new gotcha: the default (none) stands; spec 034 adds gotcha 52 on its own branch, so a 060 gotcha, if ever wanted, is 53.
- `kRendererServicesVersion` stays 2.8.0; the `.slo` format is 2.2.0.
- No closing keyword stands next to an issue number.

## Hunk 1: Testing commands: the two new labels (after the `-L arealight` line)

Replaces:

```
ctest --test-dir build -L arealight -j4              # spec 057:
```

With:

```
ctest --test-dir build -L shadow060 -j4                # spec 060: the traced shadow() from every shader type, solar, parameters, deprecations, MakeShadow and same-name, the still frame (Shadow060_*, 421 tests; `-L shadow276` is the fix-276 half, 144)
ctest --test-dir build -L arealight -j4              # spec 057:
```

## Hunk 2: Testing commands: the sweep count

Replaces:

```
# opt-in full sweep (915 entries, ~13 min on macOS and ~26 min on Linux at -j2)
```

With:

```
# opt-in full sweep (995 entries, 915 + the 80 of spec 060; ~13 min on macOS and ~26 min on Linux at -j2)
```

## Hunk 3: Gotcha 25: the traced names, one family per kind, MakeShadow reads what the displays write

Replaces:

```
`environment()` and `shadow()`
   trace **by name** (`"raytrace"` or the shader's own `"reflection"`/`"shadow"`),
   never because a handle is missing.
```

With:

```
`environment()` and `shadow()`
   trace **by name** (`environment()`: `"raytrace"` or `"reflection"`; `shadow()`: `"raytrace"`, and the deprecated `"shadow"`, which warns once per shader, spec 060),
   never because a handle is missing. Since spec 060 (GitHub #104) the system keeps **one name family per kind**: `handle(name, Texture)` searches and inserts the texture family,
   `handle(name, Environment)` the environment family (environments, shadow and deep shadow maps), so one file name used by `texture()` and by `shadow()` holds one object of each kind in either order;
   a name that cannot give the kind asked for is the existing `Failed open ...` error with a substitute of that kind, and `Info` answers a real object of either family (environments first), else loads an
   environment, then a texture, into the family of what it loaded (a substitute left by a failed lookup is its answer only when nothing loads). `MakeShadow` reads the tiled TIFF the `"shadow"` display's in-place bake
   leaves under the display's name (`CTiffImageInput::readImage` reads tiles), takes a TIFF by its header for a suffix `sourceFormat()` does not know (a `.z` depth file; a known suffix is never second-guessed), and the
   `texmake.cpp` bakes write nothing for a failed `readImage` (`readSourceImage()`: one `Failed to read the source image` error).
```

## Hunk 4: Gotcha 28: the interface version

Replaces:

```
`CRendererServices` is version 2.7.0 (`kRendererServicesVersion`
```

With:

```
`CRendererServices` is version 2.8.0 (`kRendererServicesVersion`
```

## Hunk 5: Gotcha 28: spec 060 steps nothing (end of the 2.8.0 sentence)

Replaces:

```
which runs the init again through `IShaderBackend::initialiseAt` per distinct shutter fraction into thread-private scratch).
```

With:

```
which runs the init again through `IShaderBackend::initialiseAt` per distinct shutter fraction into thread-private scratch). Spec 060 changes no member of the interface: `kRendererServicesVersion` is still 2.8.0.
```

## Hunk 6: Gotcha 33: the `.slo` format records

Replaces:

```
Only such a module records the `.slo` format 2.1.0
   (`SLO_FORMAT_MINOR`); every other module records `SLO_FORMAT_MINOR_BASE` (2.0.0), so shipped `.slo` keep
   their bytes.
```

With:

```
Only such a module records the `.slo` format 2.1.0
   (`SLO_FORMAT_MINOR_DSO`); a module that carries the named metadata `openrender.shader.timeglobals` (spec 060, gotcha 50: written only when the shader names `time`, `dtime` or `dPdtime`) records 2.2.0
   (`SLO_FORMAT_MINOR_TIMEGLOBALS`, `SLO_FORMAT_MINOR` is 2); every other module records `SLO_FORMAT_MINOR_BASE` (2.0.0), so shipped `.slo` keep
   their bytes.
```

## Hunk 7: Gotcha 36: a surface's traced shadow ray

Replaces:

```
which is why `iterateLights` snapshots `N` into `lightSideN` first.
```

With:

```
which is why `iterateLights` snapshots `N` into `lightSideN` first. A traced `shadow()` called by a surface or a volume shader inside `illuminance` (spec 060) takes its side the same way from the state's `N` (not `lightSideN`: it is the
   receiver's own call), and its ray ends at the light's position, so its last segment ends there (`Ps + L`; a distant light's `Ps + L * D_w`, a bound area light's sampled emitter point).
```

## Hunk 8: Gotcha 48: the title and the traced call (the `shadowLightState()` text is replaced)

Replaces:

```
A traced `shadow("raytrace"|"shadow", P)` forms its ray from `Ps` and `L`, so it asks
   `CShadingContext::shadowLightState()` first: true while the executing shader is a light (its `shaderDescription()->type`, not `lightSideN`, because the photon hider runs lights
   outside `iterateLights`) or `currentLight` is set (a surface inside its loop); otherwise the call answers 0 (not shadowed), builds no ray, reads no `L` and warns once, in the
   interpreter (`SHADOWEXPR_PRE`/`SHADOWEXPR`) and in `jitEnvironment`.
```

With:

```
A traced `shadow("raytrace"|"shadow", P)` forms its ray from its argument point `P` to the light's position, for every shader type (spec 060, GitHub #276, #286), through one
   helper both backends call, `libshader::shadowSide`/`shadowEndpoints` (`shadowRay.{h,cpp}`; `shadowLightState()` is gone): the side is `Light` while the executing shader is a light (its `shaderDescription()->type`, not `lightSideN`,
   because the photon hider runs lights outside `iterateLights`; far end `Ps - L`), `Receiver` while `currentLight` is set (a surface or a volume shader inside `illuminance`; far end `Ps + L`, the light's saved
   `-L`, `CShadedLight::distant` marking a solar light, whose far end is `Ps + L * D_w` past the world bound, a bound area light's `L` being its sampled emitter point), and `None` otherwise: the call answers 0 (not
   shadowed), builds no ray, reads no `L` and warns once (its #236 answer and once-warning live in `shadowSide`), in the interpreter (`SHADOWEXPR_PRE`/`SHADOWEXPR`) and in `jitEnvironment`.
```

## Hunk 9: Gotcha 48: what spec 060 adds (new bullets before the `Shadow236_*` line)

Replaces:

```
   `Shadow236_*` (`-L shadow236`) pins the #236 part;
```

With:

```
   **Spec 060 (one traced shadow() for every shader type), what it adds:**
   - *The origin is the argument, the end is the light.* Both ends are computed from the argument and the light state, never from a clamp: an argument offset along `N` moves the origin and not the end (FR-006). The footprint
     and the volume side come from the corrected end point (`lightSideN` for a light, the state's `N` for a receiver). A call made at `Option "trace" "maxdepth"` traces nothing and answers 0. Every ray goes through
     `traceTransmission`'s bundles (never `traceRayImpl`: R17).
   - *`L` inside `solar` has a defined length.* `solar(axis, 0)`: `L` along `axis`, at least `D_w` long (`D_w` is the world-bound diagonal, 1 for an empty bound); `solar(axis, angle > 0)` and `solar()` (the cone of PI around
     the placeholder axis `(0, 0, 1)`): `L` is `D_w` long, along the direction in the cone nearest the receiver's `illuminance` axis (`solarCone.h`; contracts/solar.md of the spec, openRender's own definition where RISpec 3.2 leaves it open).
     A shader must not rely on the exact length, only on `Ps - L` lying past the world bound.
   - *Parameters.* Both forms accept every RISpec Table 15.2 parameter and the traced parameters of `transmission()` (`sblur`, `tblur`, `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides` included); a parameter a form does not use is ignored,
     never an "Unknown parameter" error. On a traced call `"bias"` is ignored and `Attribute "trace" "bias"` applies; on a map call `"bias"` is the depth bias. `"sampleBase"` and the map name `"shadow"` are deprecated (a warning once per
     shader; `CShader::deprecationWarned`). The four-point form `shadow(name, P1, P2, P3, P4)` exists for maps (the region filter) and for a traced call (a ray from the centroid, the points' extent as the footprint).
   - *The compiler warns, and changes no byte.* `oshader` warns once per call site, with file and line, for a literal `"raytrace"` or `"shadow"` in a shader that is not a light, outside every `illuminance` after inlining (`CScriptContext::illuminanceDepth`);
     `shadow_nolight_surface` and `shadow_afterloop_surface` are the two named test shaders that print it (two each). The `L`, `Cl` and `Ol` half of #271 is not done and #271 stays open.
   - *Pinned shader.* `jit_pl_envshadow_probe` calls the traced form inside `illuminance(P)` (its `.rslo` and `.slo` bytes and references moved); `cl_gate_probe`'s `r_shadow` does too. The mutation run that forces `shadowSide` to `None` fails both probes.
   `Shadow236_*` (`-L shadow236`) pins the #236 part;
```

## Hunk 10: Gotcha 48: the pins line

Replaces:

```
`LibShader_LightLoopPasses`, `LibShader_IlluminationOperands` pin 059.
```

With:

```
`LibShader_LightLoopPasses`, `LibShader_IlluminationOperands` pin 059; `Shadow060_*` and `Shadow276_*` (`-L shadow060`, `-L shadow276`), `ShadowEndpoints`, `Solar_*` and `Compiler_Shadow*` pin 060.
```

## Hunk 11: Gotcha 50: the static decision reads `timeGlobals`

Replaces:

```
no bound shader (displacement, surface, atmosphere, interior, exterior, any bound light) whose `usedParameters` include `PARAMETER_TIME`, `DTIME` or `DPDTIME` (so a shader that calls `shadow()`, `environment()`,
     `visibility()` or `transmission()` counts: the test over-approximates)
```

With:

```
no bound shader (displacement, surface, atmosphere, interior, exterior, any bound light) that reads `time`, `dtime` or `dPdtime` as a global: the decision reads `CAttributes::timeGlobals` (spec 060, FR-023: the time bits a shader
     got from a global operand, `CShader::timeGlobals`, filled by the `.rslo` loader from the operands it resolves and by the `.slo` loader from the node `openrender.shader.timeglobals`, gotcha 33, through the third member of `SShaderParameterHooks`; a module with no node and none of
     `op_shadow*`, `op_environment*`, `op_transmission*`, `op_visibility*` declared takes its stored mask's time bits as reads, one that declares one is taken as not reading), not `usedParameters`: a shader that only calls `shadow()`, `environment()`, `visibility()` or `transmission()` no longer makes a still frame
     non-static, though those builtins still set the time bits of `usedParameters` (which the pinned bytes keep)
```

## Hunk 12: Active Technologies: the spec 060 bullet

Replaces:

```
- Storage: N/A; memory only; the probe scenes are generated files (`specs/059-light-globals-in-blocks/tools/gen_scenes.py`) (059-light-globals-in-blocks)

```

With:

```
- Storage: N/A; memory only; the probe scenes are generated files (`specs/059-light-globals-in-blocks/tools/gen_scenes.py`) (059-light-globals-in-blocks)

- C++20, CMake >=3.19, `-Werror`; no new dependencies: one traced `shadow()` from every shader type (`libshader::shadowEndpoints`, `CShadedLight::distant`), a defined `L` inside `solar`, `shadow()`'s whole parameter set and four-point form, the deprecation warnings, the `timeGlobals` static-frame decision (`.slo` format 2.2.0),
  one texture-system family per kind and `MakeShadow` reading tiled TIFFs by content; `kRendererServicesVersion` stays 2.8.0 (060-shadow-consistency)
- Storage: N/A; memory only; the probe scenes are generated files (`specs/060-shadow-consistency/tools/gen_scenes.py`) (060-shadow-consistency)

```

## Hunk 13: Recent Changes: the spec 060 entry (first)

Replaces:

```
## Recent Changes

```

With:

```
## Recent Changes
- 060-shadow-consistency: one traced `shadow()` for every shader type (GitHub #286, folding #276, #274, #148, #104, #256 and #265; #271 for its shadow half only). A traced `shadow("raytrace", P)` runs from its argument point to the light's position in a light, in a surface or a volume shader inside
  `illuminance` (the end is `Ps + L`; past the world bound for a distant light, the sampled emitter for a bound area light), and answers 0 with a warning once outside every light state; both backends call `libshader::shadowEndpoints` (`shadowLightState()` is gone). `solar` has a defined `L` length and cone. The traced form
  accepts every Table 15.2 and `transmission()` parameter, ignores the call's `"bias"` (`Attribute "trace" "bias"` applies), and has a four-point form; `"shadow"` and `"sampleBase"` are deprecated (a warning once per shader) and `oshader` warns for a traced call outside `illuminance` in a non-light shader.
  A frame whose only time-carrying shaders call `shadow()`, `environment()`, `transmission()` or `visibility()` is static for shading (`CAttributes::timeGlobals`; `.slo` format 2.2.0 with the node `openrender.shader.timeglobals`); the `.rslo` and `.slo` of such shaders keep their bytes. The texture system keeps one family per kind (#104), `MakeShadow` reads the
  tiled TIFF a depth display bakes and a TIFF depth file under any name (#256, #265), a failed read writes nothing. `jit_pl_envshadow_probe` (re-captured) and `cl_gate_probe` call the traced form where it traces; #148 was verified fixed by `ba7a51ca`. `kRendererServicesVersion` stays 2.8.0. Moved references, one by one with approval: the trace
  replay, `jit_pl_envshadow_probe`, `ShaderFormat_Precedence`'s format text and the test expectations named in the spec's validation. The determinism sweep is 995 entries (80 new). Filed and open: #271 (the `L`/`Cl`/`Ol` half), #279, #174, #172, #295, #297. See `specs/060-shadow-consistency/`.

```

## `DEVNOTES.md` (T151, applied)

One status row after the spec 059 row of the status table: "One traced `shadow()` for every shader type (spec 060, GitHub #286)" (what changed, `kRendererServicesVersion` 2.8.0, `.slo` 2.2.0, the 995-entry sweep, the open issues #271, #279, #174, #172). No other line of `DEVNOTES.md` changes.

## `specs/059-light-globals-in-blocks/` (T151)

No change. The grep of its `spec.md`, `plan.md`, `research.md`, `data-model.md`, `quickstart.md`, `contracts/` and `validation.md` finds no sentence that says the traced `shadow()` is defined only in a light: `spec.md` line 55 says "a traced `shadow()` with no light answers 0", which is still true (a call outside every light state answers 0), and spec 059 is a merged record of its own state. Spec 060's own documents carry the extension (a surface's traced `shadow()` inside `illuminance`).
