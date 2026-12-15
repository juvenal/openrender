# Contract: integrator interface 2.1.0, transport services, film (FR-001 to FR-005)

**Domain**: Transport (`src/ri/transport/`). Strict C17 and C++20, as 2.0.0 (`integratorAbi.h` includes only `orplugin.h` and
`capability.h`; the new `film.h` and `transportServices.h` include `orplugin.h`, `capability.h` and Shading's C headers `closureAbi.h` and
`lightAbi.h`, both strict C17). Internal until spec 051 (not in `OPENRENDER_PUBLIC_HEADERS`). Research R7, R8. Decided by the maintainer on
2026-12-15 (M5 A): the services and the film are C tables now; the built-in `direct` uses them; spec 064 extends them.

## Version history row (appended to `integratorAbi.h`, quoted by `PLUGIN_ABI.md`)

| Version | Change |
|---|---|
| 2.1.0 | Spec 042. Additive: the `render` slot after `finish` (read when `structSize` covers it), `OrRenderWork`, `OrTransportFilm`, the members of `OrTransportHost` (the transport services) and of `OrIntegratorFrame` (the frame view and the film layout); the capability names `light-sampling`, `ray-occlusion` and `surface-closures` defined at 1.0.0 (they were reserved). Non-breaking for a 2.0.0 table (its `structSize` ends at `finish`: accepted, never rendered). `classic` takes the 2.1.0 size with `render = NULL`. |

`OR_INTEGRATOR_ABI_VERSION` becomes `OR_ABI_VERSION(2, 1, 0)`. `checkPluginVersion` already accepts a newer MINOR with one warning and a
table smaller than the host's is refused, **except** that a table whose `structSize` ends at `finish` is accepted as a 2.0.0 table (the
`structSize` floor stays at `finish`, as 035 did for the Bxdf table's `buildPoint`).

## The table

```c
typedef struct OrIntegratorTable {
    /* ... 2.0.0 members unchanged ... */
    void (*finish)(OrIntegratorInstance *, const OrTransportHost *host);
    /* 2.1.0 */
    OrStatus (*render)(OrIntegratorInstance *, const OrTransportHost *host, const OrRenderWork *work);
} OrIntegratorTable;
```

- `render` is called by a hider (through `CHider`'s generic code, never a hider-specific path) on a render thread, concurrently with other
  threads' calls; each call uses only the `host` it is given (bound to the calling thread's shading context) and the instance's read-only frame
  state. It writes every sample of `work` through `work->film` exactly once and returns `OR_STATUS_OK`; any other status makes the caller
  write black with opacity `Os` for the batch and report one `CODE_BUG` per frame.
- A table with no `render` (null, or a 2.0.0 table) is never given work: the hiders take the classic path for every object. `classic` is
  built with `sizeof(OrIntegratorTable)` and `OR_INTEGRATOR_ABI_VERSION` like every table the 030 tests make
  (`tests/unit/registry/test_registry_integrator_table.cpp:103`, `integrator_doubles.cpp:127`), with `render = NULL`.

## `OrRenderWork`

As data-model.md section 2. `scope` says whether `render` must open the sample-point scope (`OR_WORK_OPEN_SCOPE`, the deferred and cell
paths) or is running inside the batch's own shading state (`OR_WORK_IN_STATE`, the consumer path).

## `OrTransportFilm` (`film.h`)

```c
typedef struct OrTransportFilm {
    uint32_t structSize;
    void *context;
    void (*writeSamples)(void *context, int first, int n, const float *radiance, const float *opacity);
} OrTransportFilm;
```

`radiance` is premultiplied by the opacity (FR-015). **Spec 064 hand-off:** 064 appends members here and in `OrIntegratorFrame`'s layout part
(a bucket commit, a channel-layout query, the pixel filter's description, the deep-output writer), implemented by the core; 042's writers keep
working because they never read past their `structSize`. 042 adds no film member that 064 would have to remove.

## `OrIntegratorFrame` 2.1.0

As data-model.md section 6. Filled by the core in `beginFrame` after the hiders are built and before `prepare`; the same view is handed to
each hider by `CHider::attachTransport(const OrIntegratorTable *, OrIntegratorInstance *, const OrIntegratorFrame *)`, so a hider never reads
`frameTransport()` (a renderer-core symbol) and adds no allowlist line.

## `OrTransportServices` (`transportServices.h`), reached as `host->services`

A C table bound to the calling thread's context (`host->call`, opaque). Every function is batched and writes caller-owned arrays.

| Member | Semantics | Backed by |
|---|---|---|
| `openSamplePoints(call, work)` / `closeSamplePoints(call)` | the 0-D scope of `contracts/consumer-and-scope.md` | `CShadingContext::SamplePointScope` |
| `eligibleLights(call, ref, category, list)` | the eligible lights of the batch, in `illuminance` order, with classes | `CLightService::eligibleLights` |
| `sampleLight(call, ref, list, light, u, out)` | every entry of one light for each point | `CLightService::sampleLight` |
| `evalLight(call, ref, list, light, wi, out)` | the light's entry along `wi` (light ABI 1.1.0 `evalDirect`); `UNSUPPORTED` for a kind without it | `CLightService::evalLight` (new) |
| `visibility(call, ref, answer, quality, out)` | binary transmittance, quality, valid | `CLightService::visibility` |
| `bsdf` | `const OrBsdfTable *` | closure ABI 1.0.0, unchanged |
| `treePresence`, `treeEmission`, `treeHoldout`, `treeFlatten` | the 035 accessors | `closureTree.h` |
| `draw(call, key, site, occurrence, index, dims, out)` | numbers from spec 039's sub-streams | `sampling::get1D..4D` |
| `notice(call, key, code, message)` | once per frame per key | `ClosureFrame::firstInFrame` |

Tests: `Direct_AbiLayout` (offsets and sizes; a 2.0.0 table registers and is never rendered), `Direct_TableChecks` (`render` null, a
smaller table, a newer MINOR), `Registry_*` of 030 unchanged.

## Capabilities (`capability.h`)

```c
#define OR_CAP_LIGHT_SAMPLING   "light-sampling"    /* the hider's contexts answer light-service queries */
#define OR_CAP_RAY_OCCLUSION    "ray-occlusion"     /* ITracer::occluded answers for the frame's transmission-visible objects */
#define OR_CAP_SURFACE_CLOSURES "surface-closures"  /* the hider builds closure trees and hands visibility samples to render */
```

Provided by raytrace (`raytracer.cpp:808`) from Phase 3, and by reyes (`stochastic.cpp:1329`) and zbuffer (`zbuffer.cpp:202`) from Phase 5,
the phase that arms their capture (until then `direct` on them is refused by the pair check, never vertex-lit), at `OR_CAP_VERSION`; never by
photon (`photon.cpp:910`). `direct` requires the three. The 030 pair check refuses `photon` + `direct` with its existing `CODE_LIMIT` text.

## `Integrator "direct"` parameters

| Parameter | Type | Default | Rule |
|---|---|---|---|
| `lightsamples` | int | 1 | samples per non-delta light per visibility sample; below 1: not accepted (the existing error, `orender` exits -1) |

Any other parameter is the existing "not defined" error at frame begin (030).
