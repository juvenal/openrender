# Proposed CLAUDE.md edits for spec 041 (T145, awaiting the maintainer)

Nothing here is applied. `CLAUDE.md` is untouched by Phase 13. Authorization is the maintainer's, and the edit is announced to the other sessions before it is made
(the 052 session edits the same file). Before applying, confirm `grep -n '^54\. ' CLAUDE.md` is still empty and that `(169)` is still the default determinism count.

## 1. The new gotcha, number 54 (after gotcha 53)

54. **The light service is one object per hider thread, inert without a consumer, and a bound light's contribution already holds its geometry term (spec 041).**
   `CLightService` (`src/libshader/lights/lightService.{h,cpp}`) is a member of `CHider`, installed on the context the hider owns by its constructor, so every hider has it with no hider-specific code;
   `CShadingContext::setLightService()`/`setLightFrame()` are its slots, `kRendererServicesVersion` stays 2.9.0 (no `CRendererServices` or `ITracer` member), and **nothing calls it until a consumer does**
   (spec 042's direct integrator): every image, file and hash equals the tree before the spec (the byte oracle, 1144 scenes). The interface is `OrLightKindTable`, light ABI 1.0.0 (`lightAbi.h`, strict C17,
   `lightRegistry.{h,cpp}`, `OR_REGISTER_LIGHT`; the header's history table is the source of the numbers): ten built-ins (`point`, `spot`, `distant`, `rect`, `sphere`, `environment`, `mesh`, `classic`,
   `boundarea`, `rsl2`), batched queries (`OrLightRefBatch` in, structure-of-arrays out), every density with a measure (`SOLID_ANGLE`, `AREA`, `DELTA`, `NONE`) and `pdfSelect` never folded into `pdf`; the
   table is quoted in `DEVNOTES_DETAILS/LIGHT_SERVICE.md` and `LightService_DocPaths` compares it with `specs/041-light-service/contracts/light-service.md`.
   - *C-1.* A **bound** light (`boundarea`) returns the shader's `Cl`, which for `arealight.sl` **includes the emitter cosine and 1/r^2** (`GEOMETRY_IN_CONTRIBUTION`): its `pdf` is the position density
     `1 / totalArea` (`measure AREA`) and a consumer applies no second `cos theta_l / r^2`. The C++ kinds give plain radiance or irradiance instead.
   - *The classic adapter shares `iterateLights`' code and restores the state.* `iterateLights` is `beginLightRun` + `runClassicLight`/`iterateBoundAreaLight` + `endLightRun` (a statement-for-statement
     move; the oracle, `shading_parity`, `light_globals` and the sweep guard it), and the service runs the same helpers with `forService`, which nulls `lights` AND `freeLights` for the run and restores every
     field byte for byte (`LightRunScope`, `restoreLightRun`, `LightAdapter_StateRestored`). One sample per `illuminate`/`solar` construct that kept a point, in execution order. The adapter is defined inside a
     shading call only (no state: `UNAVAILABLE`); a classic run uses the batch's `time`, not the state's fractions; an `EligibleLights` list is valid only for the batch it was made for (a fingerprint, answered
     `UNAVAILABLE` otherwise).
   - *`cone` and `lightVisibilityEvidence`.* `CShadedLight::cone` is written at every save site (`solarCone` from the `solar` begin sites; fresh and recycled entries alike, `ralloc` does not zero) and no
     existing reader reads it; `CShader::lightVisibilityEvidence` (both loaders) marks the eleven shipped lights that trace their own shadow (`TRACES_OWN_VISIBILITY`), whose visibility is `APPROXIMATE`, `valid` false.
   - *Visibility never answers an unsampled shadow as exact:* no tracer, the maximum ray depth (`CHider::occluded()` itself says "unblocked" there, GitHub #288) or a limit the services cannot answer is
     `APPROXIMATE`; the probe's key is `childKey(pointKey, depth + 1, kLightVisibilitySite, lightKey32, ordinal)`.
   - *A bound light's direct sample is the SUM of `Cl` over the entries that keep the point, its `Ol` the first executed construct's* (`illuminance` walks the light list newest first). Its emission runs in a 0-D
     state of its own (`EmissionStateScope`, restored on every exit), draws the position from the photon-site stream of the sample's key, and its batch key is the light's alone.
   - *Sites and keys.* `0xFF30` to `0xFF3F` in `src/common/sampling.h` are the service's (`kLightSelectSite`, `kLightDirectSite`, `kLightVisibilitySite`, `kLightSubpathSite`); every key is a function of identity
     only, so the same calls give the same bits at -t:1 and -t:4 (`LightService_ThreadIdentity*`, in the default determinism set).
   - *The seam is a test hook.* `setSeamLightProvider` (`lightSeam.h`) is how a test, and spec 042's tests, put a C++ kind into a frame: nothing reachable from RIB, `orender` or the bindings calls it
     (`LightService_NoRibRoute`); the core prepares the seam instances once on the main thread.
   - *#294 stays open and is pinned:* only the service's entries call `refreshMovingDefaults` for a bound light; `LightBound_MovingDefault294` flips its expectation when #294 is fixed.
   - Open and not fixed (`specs/041-light-service/validation.md`): `uberlight` is black under `.slo` (`rsl_smoothstep` with equal edges); a recycled `CShadedLight` keeps the `instance` it was first made for;
     `sampleEmitters`' time units when a shader reads `time`. See `DEVNOTES_DETAILS/LIGHT_SERVICE.md`.

## 2. Testing

After the `-L plugin_abi` family of lines, one line:

    ctest --test-dir build -L light_service -j4             # spec 041: the light kinds, the registry, the service, the classic adapter, the bound light, the emission, visibility, the keys, LightService_DocPaths{,_Mutation}

and the default determinism count: `# default determinism set (169): ...` becomes `(172)` (decision 6: three thread-identity tests).

## 3. Recent Changes and Active Technologies

Active Technologies (one line, after 060's):

    - C++20 and C17 (`lightAbi.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: the light service (`CLightService`, one per hider thread, `src/libshader/lights/`) over a registered table of ten light kinds
      (light ABI 1.0.0), a classic adapter over `iterateLights`' shared helpers, the bound light and its emission, visibility queries, sites `0xFF30` to `0xFF3F`; inert without a consumer (041-light-service)
    - Storage: N/A; memory only; the scenes of `tests/lights/scenes` are generated files (`specs/041-light-service/tools/gen_scenes.py`) (041-light-service)

Recent Changes (one entry at the top):

    - 041-light-service: the light service (GitHub #80): `CLightService`, one per hider thread, answers batched direct-light and emission queries for every kind of light through a registered table (light ABI 1.0.0;
      point, spot, distant, rect, sphere, environment, mesh, the `classic` adapter that runs an RSL light with the state restored, the `boundarea` kind for `AreaLightSource`, `rsl2` refused), each density with a measure,
      a visibility query that never answers an unsampled shadow as exact, keyed sites `0xFF30` to `0xFF3F`, and a seam for tests. `iterateLights` became shared helpers with the same output. Inert without a consumer
      (spec 042): the byte oracle (1144 scenes), the default determinism set (172) and the sweep (1028) equal their baselines; no threshold widened, no reference re-captured, no services, format or `op_*` step.
      Found, not fixed (reported to the maintainer): `uberlight` black under `.slo`, the recycled light entry's `instance`, `sampleEmitters`' time units. See `specs/041-light-service/`, gotcha 54.

## 4. Gotcha 48, "Spec 059", the item "`Ol` is per light"

Append one sentence: "Every save site also writes `CShadedLight::cone` (spec 041: true for a `solar` with a cone; written on fresh and recycled entries alike), which no reader of this item uses."

## 5. Repository layout

Under `libshader/`, after the `shading/` line:

    │   ├── lights/          the light service (spec 041) → libRSLRuntime: CLightService, the light ABI (lightAbi.h, 1.0.0), the registry, the ten kinds (analyticLights, meshLight, classicLight), the seam

## What is not proposed

No edit to the `## Spec-kit agent rules` section, no change to gotchas 28 or 46 (the services version and the bound-light rules are unchanged: the service is another reader of them).
