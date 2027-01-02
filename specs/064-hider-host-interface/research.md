# Research: The Hider Host Interface (DB-011, part 2)

Source read at `fb1dc405` (master) plus the spec of this branch. No build, test or render was run for this plan. A statement that only a
run can settle is a baseline task (`B-n`) of Phase 1, listed in [contracts/tests.md](contracts/tests.md).

Format of every entry: Decision, Rationale, Alternatives, and where the evidence is.

## R1. The host is an abstract class with an accessor, not a table

**Decision.** Two pieces, both Hiders-owned (`src/ri/hiders/hiderHost.{h,cpp}`):

1. **`IHiderHost`**, an abstract class with the three per-bucket (or once-per-construction) calls: `nextWork`, `commitBucket` and `requirePrimaryVisibleRays`. It is read
   through `hiderHost()`, which never returns null (a default object, `NullHiderHost`, outside a frame: `nextWork` answers End, the other two do nothing).
2. **`hiderFilm()`**, a non-virtual inline accessor that returns `const OrTransportFilm &` from a never-null slot pointer (outside a frame it points at a static all-zero
   film with a default layout and filter), exactly the pattern of `hiderFrameValue()` (spec 063). The film is **not** a member of `IHiderHost`.

The renderer core implements `IHiderHost` (`CCoreHiderHost`, `src/ri/render/rendererHost.{h,cpp}`) and installs both slots in `beginFrame()`.

**Rationale.** The three host calls are per bucket, per photon bundle or once per hider, never per sample, so a virtual call costs nothing measurable (FR-014). The film is
different: its readers are the per-sample and per-pixel paths (`CCompositor::composite` and `compositeNonComp` run per sample, `stochastic.cpp`'s per-fragment `sampleDefaults`
copy, the filter loops), and a virtual `film()` bound once per *function* would still be an indirect call where a plain static load was if that function runs per pixel. So the film
is a data slot read by an inline accessor (a load of a pointer, then the member), never a call: the same cost class as `hiderFrameValue()` and the statics it replaces. The hider
table `OrHiderTable` is internal until spec 051, so there is no ABI to protect and C++ is the shape of `SHiderFrame` and `CHider` already
(D-7). An abstract class is what spec 063 and spec 031 used for the same kind of seam (`IDicer`, `IRayContext`) and what the test double needs (the
double subclasses it). A function-pointer table would be a second convention in one directory for no gain; it is the right shape only when a plug-in
(spec 051) has to implement it, and that spec can wrap this class then.

**Alternatives.** (a) Members on `SHiderFrame`: that struct is built on the stack for `create` and lives only during construction, so a hider would
have to keep a pointer in every instance; the accessor reads the same slot from the render loop, the destructor and a deep-shadow call without a
member. Rejected. (b) Extending `CHiderFrameValue` with the work and the commit: it is a trivially copyable data aggregate by contract (063 R1);
a function in it would break `HiderFrame_EqualsCore`'s memcmp style and the "value, not behaviour" rule. Rejected.

**Evidence.** `hiderAbi.hpp` (`SHiderFrame`), `hiderFrameValue.h`, `hider.h`; gotcha 58.

## R2. The work unit

**Decision.** `SHiderWorkUnit { Kind kind; int xBucket, yBucket; int numPhotons; int firstPhoton; }` with `Kind` = `Bucket`, `PhotonBundle`, `End`.
`IHiderHost::nextWork(int thread)` returns it. The core implementation calls the dispatcher the hider table names (`dispatchReyes` or
`dispatchPhoton`, chosen by `renderFrame`'s `dispatchJob` assignment today at `renderer.cpp:917`) and translates its `CJob`. `CRenderer::CJob` and the
two never-produced types are deleted from `renderer.h`; the dispatcher functions keep their bodies, locks, the `-P:N` receive and the cancel check, and
change only their output type (`CJob &` to `SHiderWorkUnit &`, a rename).

**Rationale.** D-4: `NETWORK_BUCKET` and `NETWORK_PHOTON_BUNDLE` are never produced and no loop handles them. One unit type used by both the dispatchers
and the hiders means no copy and no translation layer. Keeping `dispatchJob` as a core-side pointer keeps `renderFrame`'s selection unchanged. The
dispatcher reads `contexts[thread]->shadingContext().currentXBucket` today (A2 of the spec): that stays, and is the only line that touches
`CShadingContext` from this spec, as a read.

**Alternatives.** A separate `IWorkSource` object per thread: nothing needs per-thread state in the source, the dispatchers already take the thread
index. Rejected as an extra type.

**Evidence.** `renderer.h:215-237`, `rendererJobs.cpp`, the three loops (`reyes.cpp:320-358`, `raytracer.cpp:447-463`, `photon.cpp:125-136`).

## R3. The commit and the send are one host call

**Decision.** `IHiderHost::commitBucket(const SHiderBucketCommit &)` with `{left, top, xpixels, ypixels, pixels, xBucket, yBucket}`. The core implementation
runs `CRenderer::commit(left, top, xpixels, ypixels, pixels)` unchanged and then, if `netClient != INVALID_SOCKET`, `sendBucketDataChannels(xBucket, yBucket)`.
`CRenderer::commit` stays a core function (the displays' own tests and the imager reach it) and `sendBucketDataChannels` stays; the hiders call neither.

**Rationale.** D-5: with a client, `commit` sends the pixels under `networkMutex`, unlocks, returns; the hider then sends the channels. Nothing runs between
the calls, so putting the second call right after the first inside one host function keeps the wire sequence, the lock release point and the
`numRenderedBuckets` count. Both hiders call it only under `if (CRenderer::netClient != INVALID_SOCKET)` (`reyes.cpp:566-569`, `raytracer.cpp:498-501`), after
`commit`; the host's `commitBucket` makes the same test, in the core, after the same `commit` call.

**Evidence from the starting tree (Phase 1, B-6).** `tools/net_record.cpp` plays a client on a `socketpair` against the renderer in one process (`RiBegin("#rib:<scene> net:locclient=<fd>")`) for the one-bucket frame of `tools/scenes/netbucket-tsm.rib` and records every byte the server sends: 33710 bytes, identical over three runs, in `tests/hider_host/fixtures/net-reyes.bin` (structure in `net-reyes.txt`). The only per-bucket channel is the TSM channel (the cache and point-cloud channels are per frame), so the scene is a `"tsm"` display, not an irradiance cache. **`sendBucketDataChannels` does not return at once with no client** (read in `remoteChannel.cpp` and `rendererNetwork.cpp`, not run): it ends with an `rcSend` on `INVALID_SOCKET` that fails and calls `fatal(CODE_SYSTEM, "Connection broken")`, which the default handler turns into `exit(-1)`; the host's test of `netClient` before the call is therefore load-bearing, not an optimisation.

**Alternatives.** Moving the channel send into `CRenderer::commit`: changes the lock-release ordering inside one function and the imager's call
path. Rejected; the host function composes two existing calls and leaves both bodies alone.

**Evidence.** `rendererDisplay.cpp:439-520`, `remoteChannel.cpp:254`, `reyes.cpp:567`, `raytracer.cpp:499`.

**How B-6 is recorded (analyze M1).** One in-process program sets `CRenderer::netClient` to one end of a `socketpair`, renders a one-bucket frame with a bucket-data channel (an irradiance cache) through the C API and a reader thread on the other end records the bytes in order (header, pixels, channel data). The same program runs on the instrumented build of the starting source (task T020) to write the recorded bytes, and again, unchanged, as `HiderHost_NetCommitSequence` against the new host in Phase 2, so the baseline and the test are one method.

## R4. The ray-flags statement

**Decision.** `IHiderHost::requirePrimaryVisibleRays()` is called by `CPhotonHider` and `CRaytracer` in their constructors, where they write
`CRenderer::raytracingFlags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE` today (`photon.cpp:79`, `raytracer.cpp:396`). The core implementation does **the same `|=` on the static at
the same moment** (the constructor call), so nothing about when the bit appears changes. `beginGeometryFrame()` copies the static after the constructors as before
(`rendererFrame.cpp:191`, the comment at `renderer.cpp:958`).

**Rationale.** A grep of the tree (checked in this plan) shows two writers (the two constructors), one base assignment per frame (`renderer.cpp:778`), one reader
(`rendererFrame.cpp:191`, plus the Geometry copy it feeds); no code between the constructors and `beginGeometryFrame()` reads the static, but keeping the same `|=` at the same
moment makes that fact irrelevant, and it needs no per-frame state in the host. No leak between frames: `renderer.cpp:778` assigns the base value at the start of every
frame, before any hider is built. A per-frame bit applied in `beginGeometryFrame()` was considered and dropped: it changes the order for no gain.

**Alternatives.** The hider table declaring a capability (`primary-rays`): the traits already carry the hider's capabilities, but a capability is a
negotiation with the integrator, not a statement about Geometry's flags; mixing them would give the vocabulary a second meaning. Rejected.

**Evidence.** `photon.cpp:79`, the `CRaytracer` constructor, `renderer.cpp:778,958`, `rendererFrame.cpp:191`.

## R5. The film description: three sub-structs behind pointers, in `OrTransportFilm`

**Decision.** `film.h` (strict C17) appends after `writeSamples`, read only when `structSize` covers them:

- `const OrFilmLayout *layout`: `structSize`, the three counts, `sampleOrder` (`2 * numExtraChannels` ints), `compChannelOrder` and
  `nonCompChannelOrder` (`4 * count` ints), `sampleDefaults` (`numExtraSamples` floats).
- `const OrFilmFilter *filter`: `structSize`, `width`, `height`, `mode` (0 precomputed, 1 continuous: the values of `COptions::FILTER_MODE_*`), `kernel`
  (`filterWidth * filterHeight` floats, or null in continuous mode if the core does not build it: see R6), `function` (the filter function pointer, a
  C function type `float (*)(float x, float y, float xwidth, float ywidth)`).
- `const OrFilmDeepOutput *deepOutput`: Q6, the hider's film only, NULL in the film passed to `render`; `structSize`, `context`, `threshold`, `beginTile`,
  `endTile` (R7).

Each sub-struct has its own `structSize`, so a later spec adds to one without moving the others. The integrator interface is **2.2.0** (additive: a 2.1.0
writer's film, whose `structSize` stops after `writeSamples`, is read as "no layout, no filter, no deep output"; a 2.1.0 integrator is unchanged).

**Rationale.** FR-005 to FR-008 and FR-017. Pointers to sub-structs keep `OrTransportFilm` small and let the core build each description once per frame
and point every film at it (the three film constructions in `visibilitySamples.cpp`, `cellShading.cpp` and `directFrameConsumer.cpp` copy three
pointers, not three arrays). The arrays are the core's own (`sampleOrder`... are allocated in `beginDisplays()` and live to `endDisplays()`; the kernel
lives in the global arena checkpoint of the frame), so a description holds views, never copies (FR-016): "the pointers and the numbers equal what the
statics hold" is then literally true and `HiderFilm_Layout` compares pointer equality.

**Aggregate initialisers.** The build uses `-Wall -Wextra` (`CMakeLists.txt:312`), and `-Wmissing-field-initializers` warns, under `-Werror`, for an aggregate
initialised with fewer values than members. Every `OrTransportFilm film = {sizeof(OrTransportFilm), ctx, fn}` therefore gains the three new members explicitly
(`layout`, `filter`, `deepOutput`): the three source sites (`visibilitySamples.cpp:220`, `cellShading.cpp:356`, `directFrameConsumer.cpp:116`) fill them from `hiderFilm()`, and the
test sites (`tests/direct/transportDoubles.h`, `directHarness.h`, `test_estimator.cpp`, `test_table_checks.cpp`, `direct_layout_c17.c`) are Phase 3 edits listed in
[contracts/tests.md](contracts/tests.md).

**Alternatives.** (a) The members inline in `OrTransportFilm`: one struct grows by 20 members and every later addition moves the film's size; the
structs-behind-pointers shape lets 050 or 062 add to one concern. (b) A new `OrTransportFrameDescription` table next to the film: Q1 settled that the
film table gets the members, 042's text says so. Rejected by the maintainer's answer.

**Evidence.** `film.h`, `transportServices.h`, `rendererDisplay.cpp:915-971`, `renderer.cpp:742`, `pixelFilter.h:64`.

## R6. The pixel filter: what the description holds and where the hot path binds it

**Decision.** The core fills `OrFilmFilter` from the statics `pixelFilterWidth`, `pixelFilterHeight`, `pixelFilter` (the function), `pixelFilterKernel` and
`pixelFilterMode` after the kernel is built (`renderer.cpp:742-764` runs before `beginDisplays()`; the description is made after both, FR-015). Each hider
site binds `const OrFilmFilter &flt = *hiderFilm().filter` (and the layout the same way) **once per function, bucket or grid where the old code
read the static once**, and reads the member in the loop where the old code read the static in the loop. `CPixelFilterAccumulator::precomputedWeight`
reads a kernel pointer the caller passes in (or binds once per call to its filter function) rather than a `CRenderer` static.

**Rationale.** The old reads are plain loads of a static (an address known at link time); the new ones are a load through a reference bound at function
entry. Where the old site read the static in a per-sample loop (`stochastic.cpp:933-972`, `1359`; `raytracer.cpp:730-799`), the compiler will hoist or not
exactly as it does with a local copy; the plan's rule is therefore "bind to a local const at the top of the enclosing function and read the local", which
gives the optimiser the best case (a const local, which a static is not), never a worse one. The continuous filter is still called through the same
function pointer; the pointer value is read once outside the loop where it was a static read inside it (gotchas 26 and 58: one read of a loop-invariant
value in place of many does not change a result because the pointee never changes during a frame; the plan states this and the oracle proves it).
`precomputedWeight(sx, sy, filterWidth)` is changed to take the kernel pointer; its three callers pass the bound one. **The parameter form is the rule** (analyze M8): each caller binds the kernel once from `hiderFilm().filter->kernel`; the hider-member form below is only the fallback if the timing gate fails.

**Alternatives.** A hider member `const float *kernel` copied at construction: hides the dependency from the reader of the function and makes the hider
carry state a function-local would; chosen only if the timing gate fails (task T-fallback), then recorded.

**Evidence.** `pixelFilter.h`, `stochastic.cpp`, `zbuffer.cpp:277`, `raytracer.cpp`.

## R7. The deep-shadow tile: begin and end, buffer between

**Decision.** `OrFilmDeepOutput`:

```c
typedef struct OrFilmDeepOutput {
        uint32_t structSize;
        void *context;
        float threshold; /* the stochastic hider's tsmThreshold, a copy taken at frame begin */
        /* Takes the file's lock and returns the byte position of the tile (ftell), or a negative value when the frame has no deep shadow file
           (nothing is locked then). Exactly one endTile follows a successful beginTile on the same thread. */
        int64_t (*beginTile)(void *context);
        /* Writes numFloats floats, the tile's bytes, in the file's float format (the core's writeFloat32Array), records the index entry of tile
           `tileIndex` (position, then size = new position - position) and releases the lock. Returns 0, or a non-zero status after reporting one
           CODE_SYSTEM error: then no index entry is recorded, and the lock is released. */
        int (*endTile)(void *context, int64_t position, int tileIndex, const float *data, int64_t numFloats);
} OrFilmDeepOutput;
```

`CStochastic::deepShadowCompute()` calls `beginTile`, runs its filter loop with `startSample`/`outSample`/`finishSample` and the dummy pixels appending to a
thread-owned growing `std::vector<float>` (cleared per tile, capacity kept), then calls `endTile`. The `CTSMData` struct holds a pointer to that buffer
where it holds the `FILE *` today. The index entry stored is `(int)position` and `(int)(size)`, the same `int` the code stores today, and `tileIndex` is
the same expression (`currentYBucket * xBuckets + currentXBucket`, from `hiderFrameValue()` and the context). The threshold is `fp`-style read once in
`startSample`'s caller.

**Rationale.** FR-008 and Q4. The tile's place is taken where it is taken today: at the start, under the lock, so the order of tiles in the file is the
order in which threads acquired the lock, the same as today, at `-t:4` too. The bytes are the bytes `writeFloat32Array` writes (the core calls it on the
buffer), so the encoding stays in one place, and `float` order in the buffer is the order of the old calls.

**Behaviour in a failed write (new question Q7 of the plan).** Today a failed write inside `outSample`/`finishSample` reports a `CODE_SYSTEM` error and
returns from that function only, and the tile still gets its index entry; only the two dummy-pixel writes unlock and return with no entry. With a
buffered tile there is one write, at `endTile`, so a failed write is one error and no index entry (the dummy-pixel behaviour). The file written under a
failing disk is already damaged and has no byte contract, so no byte changes on any success path; the number and texts of the error messages differ.
This is recommended and put to the maintainer (Q7 below) because the spec said "a failed write behaves as today", which is not one behaviour today.

**Alternatives.** (a) A write callback called from every `writeFloat32Array` site in the hider (nine sites) under the lock the hider took with `beginTile`:
no buffer, per-write failure semantics kept exactly, but the hider makes an indirect call per float group inside the sample loop (nine call sites in the
filter's inner loop): violates FR-014's "no indirect call inside a loop that had none". Rejected, unless Q7 is answered "keep per-write".
(b) Compute into the buffer and append under a short lock: reorders tiles, changes the file at `-t:4` (decided by Q4). Rejected.

**Evidence.** `stochastic.cpp:1000-1415`, `rendererDisplay.cpp:213-217,302-320,819-867`, the oracle's `tsm-mixed.rib` exclusion at `-t:4` (GitHub #413).

## R8. The one place that reads the statics for the film

**Decision.** `src/ri/render/rendererFilm.{h,cpp}` (core): `CFrameFilm`, built by `buildFrameFilm()` in `beginFrame()` after `beginDisplays()` and the
filter setup, holds an `OrFilmLayout`, an `OrFilmFilter`, an `OrFilmDeepOutput` and the `OrTransportFilm` the host returns for the hiders (all four
pointing at one another's storage, no allocation per call). `attachFrameTransport()` (`rendererTransport.cpp:201-206`) fills `OrIntegratorFrame`'s
`numExtraSamples`, `ciChannelOffset`, `numCiChannels` from `CFrameFilm::layout`, not from the statics (SC-005); its arithmetic stays the same
expression.

**Rationale.** FR-006. One builder means one reader of the display setup's statics for this purpose; the two copies `HiderFilm_IntegratorFrame` compares can
not drift.

**Evidence.** `rendererTransport.cpp:195-210`, `directFrameConsumer.cpp:116`.

## R9. Install point, order and lifetime

**Decision.** `beginFrame()` order (after the change): `beginFrameTransport` ... `beginDisplays()` ... `beginFrameParams` ... `beginHiderFrame()` (063) ...
**`beginHiderHost()`** (new: builds `CFrameFilm`, resets the ray-flags bit, installs the core host and the film) ... `beginShadingTimeFacts()` ... hiders
built. `endFrame()`: `endHiderHost()` directly after `endHiderFrame()`, on every path (a refused and an aborted frame install it too, 063's rule). The
hiders are destroyed before it, so a destructor may read the host and the film (`HiderHost_Lifetime`). There are two slots, `detail::hiderHostSlot` (the
`IHiderHost *`) and `detail::hiderFilmSlot` (the `const OrTransportFilm *`), written only by `beginHiderHost()`/`endHiderHost()` and by the test seam of R11.

**Rationale.** FR-015. Spec 063's installation point is already "after `beginDisplays()`, before the first hider"; the film needs the same
position (the display set-up writes the layout), so the host is installed next to it. The kernel and the deep-shadow file exist before that point
(`renderer.cpp:742`, `rendererDisplay.cpp:819-867`). `CRaytracer`'s constructor already reads the layout (`numExtraChannels`, `sampleOrder`, `sampleDefaults`) and the filter
width, so the film must be installed before the hiders are built, as it is.

## R10. The `rendererStatics.cpp` row: removed by 064, with its two by-value fixes

**Decision (the plan's answer to the maintainer's request).** After the film layout moves (Phase 3) and the two by-value fixes (Phase 7), no
file `libRIBVector` compiles reads or writes a static `rendererStatics.cpp` defines **except** through the three files #289 item 1 removes
(`rendererFileSearch.cpp`, `rendererNetwork.cpp`, `rendererMutexes.cpp`: they read `netFileMappings`, `temporaryPath`, the mutexes). The row therefore:

- **leaves `ribvector-core-residual.txt` in Phase 7** when #289 item 1 is on master (the branch merges master when it conflicts or when master
  changes what the spec touches, per the project rules, and the task checks the sweep, not the calendar);
- otherwise its "needed by" cell is narrowed to the three #289 rows (`src/ri/render/rendererFileSearch.cpp ...`) and the line stays, as Q2 settled.
  The task is written as one task with the measured condition ("the sweep lists no other referencing file"); it does not depend on the merge of 064.

The three 064-owned reasons are removed in either case:

1. `hiders/compositor.cpp`: its film-layout reads (`sampleDefaults`, `compChannelOrder`, `nonCompChannelOrder`, `numExtraCompChannels`,
   `numExtraNonCompChannels`) become reads of the film description (cluster D, Phase 3). Evidence: the five reads at `compositor.cpp:46,47,141,142,179`;
   `CCompositor::evaluateDepth` has no caller in `libRIBVector` (063's CHK012 note), so the film accessor returns the default (zero) description there
   and nothing reads it.
2. `dataviewer/dataLoad.cpp`: stops writing the eight statics (`fromWorld`, `toWorld`, `fromWorld1`, `toWorld1`, `fromNDC`, `toNDC`, `worldBmin`,
   `worldBmax`). It keeps two local `matrix` identities and two local bound vectors and passes them to the readers (`CIrradianceCacheDocument` already
   takes `from`, `to`, `worldBmin` and `worldBmax` as arguments: `dataLoad.cpp:208`).
3. `render/photonMap.h`: `CPhotonMap(const char *name, FILE *in, const float *fromWorld, const float *toWorld)`, the matrices kept in two members
   (copied at construction; `CPhotonStore` already takes them as arguments), and `write(const CXform *world)` uses the members when `world` is null.
   The core's `rendererFiles.cpp:168` passes `CRenderer::fromWorld/toWorld` (the same values the inline constructor read); the data viewer passes its
   identities. Nothing in `photonMap.h` names `CRenderer` after this, and the include of `renderer.h` in it is replaced by what it needs
   (`xform.h`, `photonStore.h`, `photonMapView`).

**Behaviour that moves, and its evidence.** The only observable difference is `write(NULL)` with no world: it used the renderer's static at write
time, and now the matrices given at construction. That path is used only by two tests (`tests/preview/test_data_world_init.cpp`,
`test_dataview_chunking.cpp`); the core's photon hider always passes `hiderFrameValue().world` (`photon.cpp:109`). The two tests are edited like the
three work-unit doubles (each edit shown to the maintainer before it is written, no expectation changed): `test_data_world_init.cpp` pinned the
statics' seeding as a "landmine", and with no static involved its assertions (the loaded map's `to`/`from` are identity, the bounds are +-infinity) stay
and its set-up that corrupted the statics goes. **This is Q8 of the plan**: the maintainer sees the edit, as with the other test edits.

**What ribVector compiles (found in review of this plan).** `compositor.cpp` is compiled into `libRIBVector`, and so is `hiders/hiderFrameValue.cpp`
(`ri_sources`; neither is in the `REMOVE_ITEM` list). Once the compositor reads `hiderFilm()`, the slots and the default film and `NullHiderHost` must be defined in a Hiders
source that ribVector compiles too: **`hiders/hiderHost.cpp` stays in `ribVector_sources`**, names no `CRenderer` and includes no `render/` file, and
`render/rendererHost.cpp` and `render/rendererFilm.cpp` (which do name `CRenderer`) are **added to the `list(REMOVE_ITEM ribVector_sources ...)`** in `src/ri/CMakeLists.txt`, or
the residual list would grow. Without this the link of `libRIBVector` fails at Phase 3 (an undefined `hiderFilm` slot) or the row could not leave.

**Alternatives.** Leaving the row and narrowing it only: the maintainer's request (Q2 answer) is to remove it, and `libRIBVector` then defines no
renderer static at all once #289 lands.

**Evidence.** `compositor.cpp:46-47,141-142,179`, `dataLoad.cpp:181-208`, `photonMap.h:45,57`, `rendererFiles.cpp:168`, `ribvector-core-residual.txt` line 17,
`specs/038-scene-interface-untangle/tools/ribvector_core_sweep.sh` (the sweep is baseline B-9 and again at the end of Phase 7).

## R11. The test seam and the double

**Decision.** `installHiderHostForTest(IHiderHost *, const OrTransportFilm *)` and `uninstallHiderHostForTest()` (declared in `hiderHost.h`, defined next to the accessors,
documented as "tests only; production installs through `beginHiderHost()`"), which write the same two slots and keep the never-null rule. A scan
(`HiderHost_SlotWriters`) accepts either slot's name only in `hiderHost.{h,cpp}` and `rendererHost.cpp`. The double is `tests/hider_host/hostDouble.{h,cpp}`:
it records every call, returns scripted work, and owns a film description built from a scripted layout. The four-hider driver builds each hider
through `registerBuiltinHiders()` and its table `create` with an `OrHiderCreateInfo` whose `SHiderFrame` carries a double `hiderFrameValue()`
(spec 063's `frame_double.cpp` shows how), poisons the statics of the clusters moved so far (R12: the set grows with the phases), and runs `renderingLoop()` on a one-bucket frame. A second program, `HiderHost_Drives_reyes_deep`, drives the stochastic hider on a deep-shadow frame with a double `OrFilmDeepOutput` (begin and end tile, a refusing end tile: Q7).

**Alternatives.** A mock `CRenderer`: the whole point of the interface is not to need one.

## R12. "No core at run time" and "no CRenderer symbol"

**Decision (Q5 acceptance 3 as the maintainer read it).** Two checks. `HiderHost_NoCoreReach`: before each hider is driven, the statics of the clusters moved so far are
overwritten with poison (**the set grows with the phases**, analyze decision 2026-12-30: Phase 2 poisons the work, send and ray-flag statics F, G and W, because the film does not exist yet; Phases 3, 4 and 5 add D, E and H and extend `_Drives_*` to read the double's film; Phase 6 finalises the test with all 23) (NaN floats, negative counts, pointers to a protected page, a closed socket, a locked mutex that would hang) and the double
asserts the hider finished and what it saw; a hider that reads a poisoned static fails visibly (a signal or a wrong answer), the test names it.
`HiderHost_NoCoreSymbols` (an `nm` script as `Geometry_RibVectorNoStubs` is, one tool per platform): for each hider object file in
`ribRender_obj`, the undefined symbols contain no name that starts with `_ZN9CRenderer` or `_ZN16CRendererContext`. A truly core-free link needs
spec 065 (DB-023: hiders are compiled into `ribRender_obj`).

## R13. The scan and the baseline lists

**Decision.** `tests/architecture/hider_host_moved_names.txt` lists the 23 names; `HiderHost_MovedNames` and `HiderHost_MovedNames_Fixture` are spec 063's
scan (`check_hider_frame_moved_names.cmake`) pointed at a second list, or the same script with a `LIST` argument (the plan prefers one script with two
lists: less code; the fixture directory gains seeded violations for the new names). The match is `CRenderer::<name>` (the whole identifier, comments included, as 063's script matches: a bare word such as `commit` in prose is not a violation; the fixture holds one such line that must not fail). The check also fails on a hider file that includes `renderer.h`
(`"renderer.h"` or `"ri/render/renderer.h"`), comments included, which is what FR-002 asks and archcheck's include edge asks for six files today.

## R14. Includes revealed by dropping `renderer.h`

**Decision.** `reyes.h` includes `renderer.h` today and supplies it to `reyes.cpp`, `stochastic.cpp`, `zbuffer.cpp` and the headers they include
(`zbufferQuad.h`, `stochasticQuad.h`, generated `stochasticPrimitives.h`), so deleting it reveals what those files get through it (`CRenderer`-free
types: `COptions`, `CAttributes`, `rendererc.h`, `ri.h`, `xform.h`, `memory.h`, `object.h`, `surface.h`...). The task is a build loop: remove the include,
compile, add the specific header each error names (never `renderer.h`, never a core header; the include allowlist would fail on it). `occlusion.cpp`
(one include line in the allowlist) is tried first: if it builds without the include it is deleted, else the header it needs replaces it.
`pixelFilter.h` and `compositor.cpp` follow the same rule. A header found to need a type only the core defines (for instance `CPhotonMap` through
`photonMapAccess.h`: Shading's) is a registry question, not a new edge: stop and ask.

## R15. What 064 shares with specs 045 and 073

See [contracts/allowlist-and-handoff.md](contracts/allowlist-and-handoff.md), section "Files shared with other specs". Summary: nothing under
`src/libshader/` is edited; no `shade()`, `shading.{h,cpp}`, `rendererServices.h` or compiler file; the dispatcher reads `currentXBucket/currentYBucket`
as before. Shared: `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, the root `CMakeLists.txt` marker, `src/ri/CMakeLists.txt` (new source lines),
`tests/architecture/allowlist.txt` and `metrics-baseline.txt` (064 deletes lines; 045 and 073 add none), `tests/CMakeLists.txt`. Spec 073's
`src/ri/render/capabilities.cpp` is **not edited** by 064: line 187 prints the version macro.

## Questions of this plan for the maintainer (both approved 2026-12-29)

- **Q7 (R7), approved as recommended. A failed deep-shadow write.** With the tile buffered, a failed write is one `CODE_SYSTEM` error, no index entry and the lock released (today's
  dummy-pixel behaviour); today's per-sample failures keep going and still record the entry. No success-path byte changes. Recommended: accept the
  single end-of-tile failure. Alternative: keep per-write failures exactly (a write callback inside the filter loop, nine indirect call sites; breaks FR-014).
- **Q8 (R10), approved as recommended. Two more tests are edited** for `CPhotonMap`'s new constructor and `write(NULL)`: `tests/preview/test_data_world_init.cpp` and
  `tests/preview/test_dataview_chunking.cpp`; each edit shown to the maintainer before it is written, no expectation changed. Recommended: accept (the
  alternative is to leave the `renderer.h` include and the static reads in `photonMap.h`, and so keep the `rendererStatics.cpp` row).
