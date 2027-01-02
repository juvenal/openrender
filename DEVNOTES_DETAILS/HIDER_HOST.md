# The hider host and the film description (spec 064)

The hiders (`src/ri/hiders/`) used to reach the renderer core for three kinds of thing: the next unit of work and the commit of a finished bucket (and, with a `-P:N`
client, its send), the statement that a hider needs primary-visible rays, and the film (the channel layout of the displays, the pixel filter and the deep shadow
tile writer). Spec 063 moved the frame's options to a per-frame value (`DEVNOTES_DETAILS/HIDER_FRAME.md`); spec 064 (GitHub #345) moves the rest. The hiders
now ask an interface that Hiders owns and the renderer core implements, `IHiderHost` (`src/ri/hiders/hiderHost.h`), and read the film through an extended
`OrTransportFilm` (`src/ri/transport/film.h`, integrator interface 2.2.0). No hider names a `CRenderer` static or a `CRendererContext` symbol, and none includes
`src/ri/render/renderer.h`. Every image, file, socket byte and hash is identical to the tree before the spec (the byte oracle, the recorded work and commit
sequences and the `-P:N` transcript).

The `CRenderer` statics stay: the renderer core and the other domains read them, and the host and the film are built from them when the frame begins, as the
hiders' frame value is.

## The host

`IHiderHost` has three members. The work and the commit are per bucket or per photon bundle, never inside a per-sample, per-fragment, per-pixel or per-vertex loop.

| Member | What it does |
|---|---|
| `nextWork` | The next `SHiderWorkUnit` for a render thread: a bucket (`xBucket`, `yBucket`), a photon bundle (`numPhotons`, `firstPhoton`) or the end, which stops the thread. It may block (the `-P:N` receive, the job lock) and honours a request to cancel as the dispatchers did. A value-initialised unit is the end. |
| `commitBucket` | A finished bucket, as a `SHiderBucketCommit` (its rectangle, its pixels, its place in the bucket grid). The host counts it, hands it to the displays and, with a `-P:N` client, sends the pixels, releases the network lock and then sends the bucket's remote channels. It returns when all of that is done; the host keeps the pixels no longer than the call. |
| `requirePrimaryVisibleRays` | The hider needs primary-visible rays. Called from a hider's constructor, before the frame's geometry limits are copied: the same `|=` on the core's ray flags at the same moment as before. |

The core's implementation is `CCoreHiderHost` in `src/ri/render/rendererHost.cpp`. Each call forwards to the `CRenderer` function the hiders called before: `nextWork` to
the frame's dispatcher (`CRenderer::dispatchJob`, still a function pointer the renderer sets for the frame, now taking an `SHiderWorkUnit &`), `commitBucket` to
`CRenderer::commit` and then, only with a client, `CRenderer::sendBucketDataChannels`. The two calls run back to back because the commit sends the pixels under the network
lock and releases it before it returns. Both are called by every render thread at once and are as thread-safe as the functions they forward to.

`hiderHost()` answers the frame's host and never answers null: outside a frame it is a `NullHiderHost` whose `nextWork` says end and whose other two members do nothing, so a
call outside a frame is defined. `hiderHost.cpp` is compiled into `libRIBVector` as well as `libRIBRender` (the compositor reads the film there); it defines the slots, the
default film and the null host, names no `CRenderer` and includes no file of `src/ri/render/`.

## The film

`OrTransportFilm` is the table the integrators' `render` slot already knew (spec 042: `structSize`, `context`, `writeSamples`). Integrator interface 2.2.0 appends three
pointers after `writeSamples`, each read only when `structSize` covers it, so a 2.1.0 film and a 2.1.0 integrator are unchanged and read "no layout, no filter, no deep
output". The integrator ABI version 2.2.0 is a MINOR step of 2.1.0 (the history row of `src/ri/transport/integratorAbi.h`, `DEVNOTES_DETAILS/PLUGIN_ABI.md` and
`DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` say the same). `orender --capabilities` prints the macro, so it reports 2.2.0 with no edit of its own.

| Member of `OrTransportFilm` | Points at | What it holds |
|---|---|---|
| `layout` | `OrFilmLayout` | The display set-up's channel layout: the counts of extra, composited and non-composited channels, `sampleOrder`, `compChannelOrder`, `nonCompChannelOrder` and `sampleDefaults`, as views of the core's arrays (no copies). |
| `filter` | `OrFilmFilter` | The pixel filter: width, height, the mode (`0` a precomputed kernel, `1` a continuous function: the values of `COptions::FILTER_MODE_*`), the kernel and the function, which is never NULL. |
| `deepOutput` | `OrFilmDeepOutput` | The deep shadow tile writer, with the frame's threshold and the two functions of the next section. |

The layout and the filter are filled in every film, for the whole frame. The rule for `deepOutput` is this: deepOutput is NULL in the film passed to an integrator's render,
and the hiders' film of a frame that has a deep shadow file is the only one that holds it (filling it in a film given to `render` is a later MINOR step, spec 050's).
The hiders' film also has it NULL when the frame has no deep shadow file.

`hiderFilm()` is not a member of `IHiderHost`: it is a non-virtual inline read of a never-null slot pointer, because its readers run per sample and per pixel. Outside a
frame it is a static all-zero film whose layout and filter point at default structs. A function that reads the film binds `const OrFilmLayout &` or `const OrFilmFilter &`
locals once at its top (or reads in place where the old code read the static in place); no host call sits inside a hot loop.

The frame's film is built by `buildFrameFilm()` (`src/ri/render/rendererFilm.cpp`, the struct `CFrameFilm` in `rendererFilm.h`), the one place that reads the display set-up's
statics to describe the film; the `OrIntegratorFrame` an integrator is given is filled from the same description, so the two cannot drift.

### The deep shadow tile

`OrFilmDeepOutput` has two function pointers and the frame's threshold. `beginTile` takes the deep shadow file's lock and answers the tile's byte position; it answers a negative
number and takes no lock when the frame has no deep shadow file. `endTile` writes the tile's floats at the file's current position, records the index entries of the tile (its
position and the byte count since it) and releases the lock. Exactly one `endTile` follows each successful `beginTile`, on the same thread, so the tiles are in the file in the
order the threads took the lock, as before. A failed write reports one `CODE_SYSTEM` error ("Failed to write deep shadow tile"), records no index entry and still releases the
lock; the hider goes on. `CStochastic::deepShadowCompute()` is the one caller.

## Installing and lifetime

`beginHiderHost()` (`src/ri/render/rendererHost.cpp`) runs in `CRenderer::beginFrame()` on the main thread, after `beginDisplays()` has written the layout and the deep shadow
statics and the kernel is built, after `beginHiderFrame()` (spec 063) and before the first hider is built. It builds the film and installs the host and the film together.
`endHiderHost()` runs in `endFrame()` on every path, after the last hider is destroyed, and puts both slots back to their defaults. A refused frame (an unsupported hider and
integrator pair) and an aborted one install and clear the host too, so a hider's constructor and destructor may call it. `attachFrameTransport()` reads the layout from the film and
`beginGeometryFrame()` copies the ray flags after the hiders' constructors have required theirs; a flag one frame required is not present in the next unless that frame's hider
requires it too.

## The two slots and their writers

The host pointer and the film pointer live in two slots of `src/ri/hiders/hiderHost.h`, `hiderHostSlot` and `hiderFilmSlot` (namespace `detail`). They are constant-initialised,
never null and not `const`, and they are written by `installHiderHost` and `uninstallHiderHost` (the production writers, called by the two functions above) and by the two
functions of the test seam, `installHiderHostForTest` and `uninstallHiderHostForTest`, which are defined in `src/ri/hiders/hiderHost.cpp` and nowhere else. `HiderHost_SlotWriters`
(`-L architecture`) fails on any other file that names either slot. `libRIBRender` and `libRIBVector` each hold their own copy of the slots, as they do of the frame value's.
The accessors are `hiderHost()` and `hiderFilm()`.

## The 23 names

Twenty-three `CRenderer` names are no longer read by the hiders. They are in six clusters, and the test double poisons them by cluster:

| Cluster | Names |
|---|---|
| D layout (7) | `numExtraChannels`, `numExtraCompChannels`, `numExtraNonCompChannels`, `sampleOrder`, `compChannelOrder`, `nonCompChannelOrder`, `sampleDefaults` |
| E filter (6) | `pixelFilterWidth`, `pixelFilterHeight`, `pixelFilter`, `pixelFilterKernel`, `pixelFilterMode`, `FILTER_MODE_PRECOMPUTED` |
| F work and commit (3) | `CJob`, `dispatchJob`, `commit` |
| G send (2) | `netClient`, `sendBucketDataChannels` |
| H deep shadow (4) | `deepShadowFile`, `deepShadowMutex`, `deepShadowIndex`, `tsmThreshold` |
| W ray flags (1) | `raytracingFlags` |

`HiderHost_MovedNames` (`-L architecture`) fails on a `CRenderer::` read of any of the 23 names in any file of `src/ri/hiders/`, comments included. The constant
`FILTER_MODE_PRECOMPUTED` is `COptions::FILTER_MODE_PRECOMPUTED` (its own definition) in the two hider files that read it.

## What the hiders may still include

`hiderHost.h` includes `transport/film.h` (Transport, which `hiderAbi.h` already includes), `common/` and the standard library. The hiders include no `src/ri/render/renderer.h`
(the six includes went in Phase 6) and no file of `src/ri/render/`. The core's implementation includes `hiderHost.h`, which is a dependency the allowed-dependency table permits.
`HiderHost_NoCoreSymbols` runs `nm -u` over every hider object and fails on an undefined `CRenderer` or `CRendererContext` symbol.

## The architecture data

DB-011 (Hiders read renderer-core state) is Resolved by spec 064: the registry (`DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`) moved it from Open to Resolved. The allowlist holds 0 lines
(`tests/architecture/allowlist.txt`: spec 063 deleted 93 DB-011 lines and this spec the 49 left, 6 include and 43 link), and the Hiders metric of `tests/architecture/metrics-baseline.txt`
is Hiders 0 references and 0 members. The residual list of `libRIBVector` (`tests/architecture/ribvector-core-residual.txt`) lost the `rendererStatics.cpp` row in Phase 7, because the
last reader of the layout statics in that library, the compositor, reads the film now, and the data viewer's irradiance cache and photon map take their world bound and matrices
from the caller (`CPhotonMap` keeps the pair in members, and `write(NULL)` writes them).

## Tests

- `ctest -L '^hider_host$'` (`tests/hider_host/`): `HiderHost_Default`, `HiderHost_Lifetime`, `HiderHost_WorkEquivalence` and `HiderHost_CommitOrder` (against the recorded sequences of the
  tree before the spec), `HiderHost_NetCommitSequence` (the bytes a `-P:N` client receives, over a socket pair), `HiderHost_RayFlags`, `HiderHost_Drives_*` (each built-in hider driven by a double
  host), `HiderHost_NoCoreReach` (the same four with every static of the 23 poisoned), `HiderHost_NoCoreSymbols`, and `HiderHost_DocPaths` with `HiderHost_DocPaths_Mutation`, which
  read this guide against the headers, the architecture data and `docs/constraints/064-hider-host-interface.txt`.
- `ctest -L '^hider_film$'` (`tests/hider_film/`): `HiderFilm_Default`, `HiderFilm_Layout`, `HiderFilm_Filter`, `HiderFilm_IntegratorFrame`, `HiderFilm_Deep_Tile`, `HiderFilm_Deep_FailedWrite`,
  `HiderFilm_Deep_NullInRender` and `FilmAbi_C17` (the sizes and offsets of the appended structs).
- `ctest -L architecture`: `HiderHost_MovedNames`, `HiderHost_SlotWriters` (each with a `_Fixture` run that must fail), `HiderFrame_MovedNames` and the archcheck tests over the allowlist and the metric.
- The host double of the tests is `tests/hider_host/hostDouble.h`: a scripted host that records every call, a recording host that forwards to the core's, the poison sets, and four registered
  tables that wrap the built-in hiders so a real hider is built and driven by a double.

## What is not done

- A core-free link of the hiders (the hiders still link the renderer core) is spec 065's (DB-023); this spec removes every name and include that would stop it.
- A `deepOutput` in the film an integrator's `render` receives is spec 050's, as a MINOR step of the integrator interface.
- The hider table (`OrHiderTable`) stays internal until spec 051; nothing here is a plug-in ABI, and the host and the film carry no version of their own beyond the integrator
  interface's 2.2.0.

## The hand-off

- Spec 065 (the hiders as a library of their own) inherits a hider that names no core symbol, with the host and the film as its only ways to the core.
- Spec 051 (runtime plug-ins) takes `IHiderHost` and the film as the surface a hider outside the core is given.
- Spec 050 (`pathtrace`) may fill `deepOutput` in the film it renders into.
- Spec 062 (the environment light) is unaffected apart from reading the same film.
