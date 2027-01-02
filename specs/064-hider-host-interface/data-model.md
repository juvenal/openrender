# Data Model: The Hider Host Interface

Every entity is per frame and immutable once installed, except the host's work and commit functions (calls) and the ray-flags bit (written during
hider construction, read once). Shapes are in [contracts/hider-host.md](contracts/hider-host.md) and [contracts/film-table.md](contracts/film-table.md).

## Entities

### IHiderHost (Hiders-owned, `src/ri/hiders/hiderHost.h`)

An abstract class; the renderer core implements it (`CCoreHiderHost`). Never null through `hiderHost()`.

| Member | Meaning | Replaces |
|---|---|---|
| `SHiderWorkUnit nextWork(int thread)` | the next unit of work for the thread | `CRenderer::dispatchJob(thread, job)` |
| `void commitBucket(const SHiderBucketCommit &)` | hand over a finished bucket; the host does the commit and, with a client, the channel send | `CRenderer::commit(...)` + `sendBucketDataChannels(x, y)` + the `netClient` test |
| `void requirePrimaryVisibleRays()` | state that this hider needs primary-visible rays (the core does the same `\|=` at the same moment) | `CRenderer::raytracingFlags \|= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE` |

### hiderFilm() (Hiders-owned inline accessor, not a member of the host)

Returns `const OrTransportFilm &` from a never-null slot pointer: the frame's film description for the hiders (the layout, filter and deep-shadow statics' replacement).
Outside a frame it is a static all-zero film with default layout and filter structs. Defined in `hiderHost.cpp`, which `libRIBVector` also compiles.

### SHiderWorkUnit

`kind` (Bucket, PhotonBundle, End), `xBucket`, `yBucket` (Bucket), `numPhotons`, `firstPhoton` (PhotonBundle; the first photon's index in the frame's
sequence). Equal field for field to the used part of `CRenderer::CJob`; the two network types do not exist.

### SHiderBucketCommit

`left`, `top`, `xpixels`, `ypixels`, `pixels` (the float buffer the hider owns; the host does not retain it), `xBucket`, `yBucket`.
Validation: `xpixels * ypixels * numSamples` floats are readable (as for `CRenderer::commit` today).

### OrTransportFilm (appended members, integrator interface 2.2.0)

`layout`, `filter`, `deepOutput`: three pointers after `writeSamples`, each read only when `structSize` covers it. A film built by a 2.1.0 writer has none.

### OrFilmLayout

| Field | Length | Source static |
|---|---|---|
| `numExtraChannels` | | `CRenderer::numExtraChannels` |
| `numExtraCompChannels` | | `CRenderer::numExtraCompChannels` |
| `numExtraNonCompChannels` | | `CRenderer::numExtraNonCompChannels` |
| `sampleOrder` | `2 * numExtraChannels` ints (variable entry, numSamples) | `CRenderer::sampleOrder` |
| `compChannelOrder` | `4 * numExtraCompChannels` ints (offset, numSamples, matteMode, variableEntry) | `CRenderer::compChannelOrder` |
| `nonCompChannelOrder` | `4 * numExtraNonCompChannels` ints | `CRenderer::nonCompChannelOrder` |
| `sampleDefaults` | `numExtraSamples` floats | `CRenderer::sampleDefaults` |

`numExtraSamples` stays in `CHiderFrameValue` (spec 063). Invariant (asserted today in `beginDisplays()`): `numExtraCompChannels + numExtraNonCompChannels == numExtraChannels`.

### OrFilmFilter

`width`, `height` (the filter's), `mode` (0 precomputed, 1 continuous: `COptions::FILTER_MODE_*`), `kernel` (`(pixelXsamples + 2 xSampleOffset) * (pixelYsamples + 2 ySampleOffset)`
floats, in precomputed mode; the arena kernel the core already builds), `function` (`float (*)(float, float, float, float)`). Invariant: `function != NULL`.

### OrFilmDeepOutput

`context`, `threshold`, `beginTile`, `endTile`. Present only in the hider's film and only when the frame has a deep-shadow file; otherwise NULL.
Tile state is the pair (position returned by `beginTile`, the lock held) from `beginTile` to `endTile` on one thread.

### CFrameFilm (core, `render/rendererFilm.{h,cpp}`)

Owns one of each of the three descriptions and the `OrTransportFilm` the film slot points at; built once per frame by `buildFrameFilm()` after `beginDisplays()`
and the filter setup; holds views of the display setup's arrays (no copies). Destroyed with the frame (`endHiderHost()`). The film handed to an integrator's
`render` is made by the hider from the same descriptions with `deepOutput = NULL` (Q6).

### The 23 names (the moved-names list)

The cluster letters (D, E, F, G, H, W) are also the names of the poison sets of the test double: `HiderHost_NoCoreReach` poisons F, G and W in Phase 2, adds D, E and H in Phases 3 to 5 and all 23 from Phase 6 (the set grows with the phases; spec.md, Clarifications 2026-12-30).

| Cluster | Names |
|---|---|
| D layout (7) | `numExtraChannels`, `numExtraCompChannels`, `numExtraNonCompChannels`, `sampleOrder`, `compChannelOrder`, `nonCompChannelOrder`, `sampleDefaults` |
| E filter (6) | `pixelFilterWidth`, `pixelFilterHeight`, `pixelFilter`, `pixelFilterKernel`, `pixelFilterMode`, `FILTER_MODE_PRECOMPUTED` |
| F work and commit (3) | `CJob`, `dispatchJob`, `commit` |
| G send (2) | `netClient`, `sendBucketDataChannels` |
| H deep shadow (4) | `deepShadowFile`, `deepShadowMutex`, `deepShadowIndex`, `tsmThreshold` |
| W ray flags (1) | `raytracingFlags` |

## Relationships and lifetimes

```
beginFrame()
  beginDisplays()  --writes--> layout statics, deep file/index/threshold     (existing)
  kernel built (renderer.cpp:742-764)                                        (existing, earlier in the function)
  beginHiderFrame()                                                          (spec 063)
  beginHiderHost()  --builds--> CFrameFilm --views--> statics' arrays
                    --installs--> hiderHostSlot and hiderFilmSlot (never null)
  hiders built      --call--> requirePrimaryVisibleRays() (photon, raytrace)
  attachFrameTransport() --reads--> CFrameFilm::layout  --fills--> OrIntegratorFrame (2.1.0 members, unchanged)
  beginGeometryFrame()   --copies--> CRenderer::raytracingFlags (the hiders' constructors OR'd the bit through requirePrimaryVisibleRays)
render threads: hiders --nextWork/commitBucket--> CCoreHiderHost; hiders --hiderFilm()--> the film slot (a load) --> dispatchReyes|dispatchPhoton, CRenderer::commit, sendBucketDataChannels
endFrame(): hiders destroyed ... endHiderFrame() ... endHiderHost() (slot back to the default) ...
```

State transitions: none beyond installed / not installed, and the tile pair above.
