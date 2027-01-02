/**
 * Project: openRender
 *
 * File: hiderHost.h
 *
 * Description:
 *   The hider host (spec 064, GitHub #345): what the hiders ask of the renderer core, as an interface that Hiders owns and the core implements.
 *   A hider asks the host for its next unit of work (a bucket, a photon bundle, or the end), hands it each finished bucket (the host commits it
 *   and, for a `-P:N` client, sends it and the bucket's remote channels) and states that it needs primary-visible rays; it reads no CRenderer
 *   static for any of these. The core's implementation is CCoreHiderHost (render/rendererHost.cpp).
 *
 *   The host is installed in CRenderer::beginFrame() by beginHiderHost() and cleared in endFrame() by endHiderHost() on every path, so a hider's
 *   constructor and destructor may call it. With nothing installed hiderHost() answers a NullHiderHost: nextWork says End and the other two
 *   do nothing, so a call outside a frame is defined. The slot is constant-initialised, so no static-initialisation order matters.
 *
 *   Internal to the project until spec 051 (the hider table is internal); no plug-in ABI and no version number moves for it. This header includes
 *   Transport (transport/film.h), common/ and the standard library only, and no render/ file: it is compiled into libRIBVector as well.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef HIDERHOST_H
#define HIDERHOST_H

#include "transport/film.h" // OrTransportFilm (Transport)

///////////////////////////////////////////////////////////////////////
// Class				:	SHiderWorkUnit
// Description			:	One unit of work a hider thread is given: the used part of the old work-unit struct of the renderer core
// Comments				:	A value-initialised unit is End
struct SHiderWorkUnit {
        enum Kind { End,          // The thread stops (the old TERMINATE)
                    Bucket,       // Render the bucket (xBucket, yBucket)
                    PhotonBundle  // Trace a bundle of photons
        };

        Kind kind;
        int xBucket, yBucket; // Bucket: the bucket to render
        int numPhotons;       // PhotonBundle: the bundle's size
        int firstPhoton;      // PhotonBundle: the index of the bundle's first photon in the frame's sequence
};

///////////////////////////////////////////////////////////////////////
// Class				:	SHiderBucketCommit
// Description			:	A finished bucket: its rectangle in the image, its pixels and its place in the bucket grid
// Comments				:	pixels is the hider's; the host does not keep it past the call
struct SHiderBucketCommit {
        int left, top, xpixels, ypixels;
        float *pixels;
        int xBucket, yBucket;
};

///////////////////////////////////////////////////////////////////////
// Class				:	IHiderHost
// Description			:	What a hider asks of the renderer core
// Comments				:	Called by every render thread at once; the core's implementation is as thread-safe as the functions it forwards to
//							are. No call is made inside a per-sample, per-fragment, per-pixel or per-vertex loop.
class IHiderHost {
    public:
        virtual ~IHiderHost() = default;

        // The next unit of work for the thread. End: the thread stops. May block (the `-P:N` receive, the job lock) and honours a request to
        // cancel as the dispatchers did
        virtual SHiderWorkUnit nextWork(int thread) = 0;

        // A finished bucket: the host counts it, hands it to the displays and, with a `-P:N` client, sends the pixels, releases the network lock
        // and then sends the bucket's remote channels. Returns when all of that is done
        virtual void commitBucket(const SHiderBucketCommit &bucket) = 0;

        // The hider needs primary-visible rays. Called from a constructor, before the frame's geometry limits are copied
        virtual void requirePrimaryVisibleRays() = 0;
};

namespace detail {
    // Written by beginHiderHost() and endHiderHost() (render/rendererHost.cpp) and by the two test-seam functions below, and by nothing else
    // (HiderHost_SlotWriters). Never null
    extern IHiderHost *hiderHostSlot;
    extern const OrTransportFilm *hiderFilmSlot;
} // namespace detail

// The frame's host. Never null: a NullHiderHost outside a frame
inline IHiderHost &hiderHost() {
    return *detail::hiderHostSlot;
}

// The frame's film description for the hiders. Never null: a static all-zero film outside a frame. Read through a never-null slot pointer, not a
// virtual call, because its readers run per sample and per pixel (the film has been installed since Phase 3 of the spec)
inline const OrTransportFilm &hiderFilm() {
    return *detail::hiderFilmSlot;
}

// Tests only; production installs through beginHiderHost(). Both write the two slots; a null argument keeps the never-null rule by installing the default
void installHiderHostForTest(IHiderHost *host, const OrTransportFilm *film);
void uninstallHiderHostForTest();

// The two slots' production writers (render/rendererHost.cpp calls them)
void installHiderHost(IHiderHost *host, const OrTransportFilm *film);
void uninstallHiderHost();

#endif
