# Contract: The Hider Host (`src/ri/hiders/hiderHost.h`)

Internal to the project until spec 051 (the hider table, `OrHiderTable` 2.0.0, is internal). C++20. The interface belongs to Hiders; the renderer core
implements it. Nothing here is a plug-in ABI and no version number moves for it; the film table it returns is versioned in
[film-table.md](film-table.md).

## Declarations

```cpp
struct SHiderWorkUnit {
        enum Kind { End, Bucket, PhotonBundle };
        Kind kind;
        int xBucket, yBucket;   // Bucket
        int numPhotons;         // PhotonBundle: the bundle's size
        int firstPhoton;        // PhotonBundle: the first photon's index in the frame's sequence
};

struct SHiderBucketCommit {
        int left, top, xpixels, ypixels;
        float *pixels;          // owned by the hider; the host does not keep it past the call
        int xBucket, yBucket;
};

class IHiderHost {
    public:
        virtual ~IHiderHost() = default;
        // The next unit of work for `thread`. End: the thread stops. May block (the `-P:N` receive, the job lock); honours the cancel request as
        // the dispatchers do today.
        virtual SHiderWorkUnit nextWork(int thread) = 0;
        // A finished bucket. The host counts it, tells the frame observer, clears the crop margins and hands it to the displays; with a `-P:N` client
        // it sends the pixels to the client, releases the network lock, and then sends the bucket's remote channels. Returns when all of that is done.
        virtual void commitBucket(const SHiderBucketCommit &bucket) = 0;
        // The hider needs primary-visible rays. Called from a constructor, before the frame's geometry limits are copied.
        virtual void requirePrimaryVisibleRays() = 0;
};

IHiderHost &hiderHost();         // never null: NullHiderHost outside a frame (nextWork answers End, the other two do nothing)

// The frame's film description for the hiders (OrTransportFilm 2.2.0). NOT a member of IHiderHost: a non-virtual inline read of a never-null slot pointer,
// because its readers run per sample and per pixel (research R1). Outside a frame it is a static all-zero film whose layout and filter point at default structs.
// layout always; filter from Phase 4; deepOutput only when the frame has a deep shadow file.
inline const OrTransportFilm &hiderFilm();
```

## Rules

1. **Install.** `beginHiderHost()` in `CRenderer::beginFrame()`, after `beginHiderFrame()` (spec 063) and before the first hider is built, on the main
   thread; it installs the host and the film together. `endHiderHost()` in `endFrame()` on every path, after the last hider is destroyed. A refused and an aborted frame install it too.
2. **Writers.** The two slots (host pointer, film pointer) are written by `beginHiderHost()`/`endHiderHost()` (`rendererHost.cpp`) and by the two test-seam functions of
   `hiderHost.h`; `HiderHost_SlotWriters` fails on any other file naming either slot.
3. **Threads.** `nextWork` and `commitBucket` are called by every render thread concurrently; the core implementation is as thread-safe as
   `dispatchReyes`/`CRenderer::commit` are today (their own locks). `requirePrimaryVisibleRays` is called while the hiders are built, one thread. `hiderFilm()` is
   read-only and lock-free.
4. **No host call inside a per-sample, per-fragment, per-pixel or per-vertex loop** (FR-014). `nextWork` and `commitBucket` are per bucket or per bundle. The film is read
   through `hiderFilm()` (no call), bound to `const OrFilmLayout &`/`const OrFilmFilter &` locals at the top of the function that reads it, or read in place where the old
   code read the static in place.
5. **Work equivalence.** For every frame and thread count, the sequence of units `nextWork` returns to a thread is the sequence `dispatchJob` gave it
   (`HiderHost_WorkEquivalence`, recorded at baseline B-4 on the starting tree).
6. **Commit equivalence.** `commitBucket` makes the same calls to `CRenderer::commit` and, with a client, `sendBucketDataChannels` as the hiders did,
   in the same order, with the same arguments; with a client the bytes on the socket are the same (`HiderHost_NetCommitSequence`, a socketpair).
7. **Ray flags.** `requirePrimaryVisibleRays()` does the same `|= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE` on `CRenderer::raytracingFlags` at the same moment (the hider's
   constructor) as the hider did; the value `CGeometryFrame` copies equals the starting tree's for each hider, and a flag required in one frame is not present in the next
   unless that frame's hider requires it too (`HiderHost_RayFlags`).

## What the hiders may still include

`hiderHost.h` includes `transport/film.h` (Transport; allowed: `hiderAbi.h` does already), `common/` and the standard library. It includes no
`render/` file. The core implementation includes `hiderHost.h` (the core depends on a domain: allowed). **`hiderHost.cpp` is compiled into `libRIBVector` as well as
`libRIBRender`** (the compositor reads the film there, as `hiderFrameValue.cpp` is compiled in both): it defines the two slots, the default film and `NullHiderHost`, and
names no `CRenderer` and includes no `render/` file.

## The core implementation

`src/ri/render/rendererHost.{h,cpp}`, class `CCoreHiderHost`: `nextWork` calls the dispatcher in `CRenderer::dispatchJob` (still a function pointer set by
`renderFrame`, now declared with `SHiderWorkUnit &`), `commitBucket` is `CRenderer::commit(...)` then `sendBucketDataChannels` (R3), `beginHiderHost()` points the film slot at
`CFrameFilm::film`; `requirePrimaryVisibleRays()` is the `|=` of rule 7. `rendererHost.cpp` and `rendererFilm.cpp` name `CRenderer` and are **not** compiled into `libRIBVector`
(added to its `REMOVE_ITEM` list).
