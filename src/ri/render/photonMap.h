/**
 * Project: openRender
 *
 * File: photonMap.h
 *
 * Description:
 *   CPhotonMap (spec 032): the photon map the renderer core hands out, composed from the Texturing store
 *   (CPhotonStore: kd-tree, file format, estimates), the Graphics State handle target and Shading's access interfaces
 *   (CPhotonMapRefTarget) and the data viewer's adapter (CPhotonMapView). Header-only on purpose: libRIBVector (the data
 *   viewer) constructs the map and has no render/photonMap.cpp to link.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	photonMap.h
//  Classes				:	CPhotonMap
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef PHOTONMAP_H
#define PHOTONMAP_H

#include "photonMapAccess.h"
#include "photonMapView.h"
#include "photonStore.h"
#include "xform.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMap
// Description			:	A Photon map
// Comments				:	One CRefCounter base (through CMapRefTarget), so refCount, attach() and detach() are unambiguous
class CPhotonMap : public CPhotonStore, public openrender::shading::CPhotonMapRefTarget, public CPhotonMapView {
    public:
        // The world matrices are values (spec 064): the core passes the frame's, the data viewer identity. The store combines them with the
        // file's own on a read, and write(NULL) writes them when there is no world to write
        CPhotonMap(const char *name, FILE *in, const float *fromWorld, const float *toWorld) : CPhotonStore(name, in, fromWorld, toWorld), CPhotonMapView(this) {
            movmm(worldFrom, fromWorld);
            movmm(worldTo, toWorld);
            attach(); // Count the fileResource reference
        }

        // IPhotonLookup, IPhotonEstimator and IPhotonStore: forwards to the store
        void lookup(float *C, const float *P, int maxFound) override { CPhotonStore::lookup(C, P, maxFound); }
        void estimate(float *C, const float *P, const float *N, int maxFound) override { CPhotonStore::lookup(C, P, N, maxFound); }
        bool storePhotonForFrame(const float *P, const float *N, const float *I, const float *C, uint64_t key) override { return CPhotonStore::storePhotonForFrame(P, N, I, C, key); }
        void writePhotons(const CXform *world) override { write(world); }

        // The matrices written are the world's, or the ones the map was constructed with when there is none (the data viewer's tests write(NULL))
        void write(const CXform *world) {
            CPhotonStore::write(world != NULL ? world->from : worldFrom, world != NULL ? world->to : worldTo);
        }

        // The members both the store and the viewer declare: one final overrider each
        void bound(float *bmin, float *bmax) override { CPhotonStore::bound(bmin, bmax); }
        const char *typeName() const override { return CPhotonStore::typeName(); }

    private:
        matrix worldFrom; // The matrices the map was constructed with
        matrix worldTo;
};

#endif
