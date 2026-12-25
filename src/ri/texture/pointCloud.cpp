/**
 * Project: openRender
 *
 * File: pointCloud.cpp
 *
 * Description:
 *   This file implements the functionality for pointCloud.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	pointCloud.cpp
//  Classes				:	CPointCloud
//  Description			:	Implementation - George
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include "common/portable_io.h"
#include "common/diagnostics.h"
#include "common/cancel.h"
#include "common/memory.h"
#include "pointCloud.h"
#include "common/random.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	CPointCloud
// Description			:	Ctor
// Return Value			:
// Comments				:	for a write-mode map, ch and nc must be provided
CPointCloud::CPointCloud(const char *n, const float *from, const float *to, const float *toNDC, const char *channelDefs, int write) : CTexture3d(n, from, to, toNDC), CMap<CPointCloudPoint>(), storable(true), unbalanced(true), warnedLoaded(false) {
    // Create our data areas
    flush = write;
    maxdP = 0;

    // Assign the channels
    defineChannels(channelDefs);

    // Make sure we have a root
    // (but only if we're looking up, otherwise we'd add duff data)
    if (!write)
        balance();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	CPointCloud
// Description			:	Ctor
// Return Value			:
// Comments				:	for a write-mode map via ptcapi, ch and nc must be provided
CPointCloud::CPointCloud(const char *n, const float *from, const float *to, const float *toNDC, int numChannels, char **channelNames, char **channelTypes, int write) : CTexture3d(n, from, to, toNDC), CMap<CPointCloudPoint>(), storable(true), unbalanced(true), warnedLoaded(false) {
    // Create our data areas
    flush = write;
    maxdP = 0;

    // Assign the channels
    defineChannels(numChannels, channelNames, channelTypes);

    // Make sure we have a root
    // (but only if we're looking up, otherwise we'd add duff data)
    if (!write)
        balance();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	CPointCloud
// Description			:	Ctor
// Return Value			:
// Comments				:	for a write-mode map, ch and nc must be provided
CPointCloud::CPointCloud(const char *n, const float *from, const float *to, FILE *in) : CTexture3d(n, from, to), CMap<CPointCloudPoint>(), storable(false), unbalanced(false), warnedLoaded(false) {

    // Create our data areas
    flush = FALSE;
    maxdP = 0;

    // Try to read the point cloud

    // Read the header
    readChannels(in);

    // Read the points
    CMap<CPointCloudPoint>::read(in);

    // Reserve the actual space
    data.reserve(numItems * dataSize);

    // Read the data (portable I/O - Phase 2)
    if (!readFloat32Array(in, data.array, numItems * dataSize)) {
        error(CODE_SYSTEM, "Failed to read point cloud data array\n");
        fclose(in);
        return;
    }
    data.numItems = numItems * dataSize;

    // Read the maximum radius (portable I/O - Phase 2)
    float32_p maxdP_f;
    if (!readFloat32(in, maxdP_f)) {
        error(CODE_SYSTEM, "Failed to read point cloud maxdP\n");
        fclose(in);
        return;
    }
    maxdP = maxdP_f;

    // Close the file
    fclose(in);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	~CPointCloud
// Description			:	Dtor
// Return Value			:
// Comments				:
CPointCloud::~CPointCloud() {
    // Not for a cancelled frame (spec 067, M1): the file would hold part of the points, and an older file of the name stays as it was
    if (flush && !discardFrameData())
        write();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	reset
// Description			:	Reset the photonmap
// Return Value			:
// Comments				:
void CPointCloud::reset() {
    std::unique_lock<std::shared_mutex> guard(lock);
    unbalanced.store(true, std::memory_order_release);
    CMap<CPointCloudPoint>::reset();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	write
// Description			:	Write the photon map into a file
// Return Value			:
// Comments				:
void CPointCloud::write() {
    // Flush the photonmap
    FILE *out = ropen(name, "wb", filePointCloud);

    if (out != NULL) {

        // Balance the map
        balance();

        // Write out the header and channels
        writeChannels(out);

        // Write the map
        CMap<CPointCloudPoint>::write(out);

        // Write the data (portable I/O - Phase 2)
        if (!writeFloat32Array(out, data.array, numItems * dataSize)) {
            error(CODE_SYSTEM, "Failed to write point cloud data array\n");
            fclose(out);
            return;
        }

        // Write the maximum radius (portable I/O - Phase 2)
        if (!writeFloat32(out, static_cast<float32_p>(maxdP))) {
            error(CODE_SYSTEM, "Failed to write point cloud maxdP\n");
            fclose(out);
            return;
        }

        // Close the file
        fclose(out);
    }
    else {
        error(CODE_BADFILE, "Failed to open \"%s\" for writing\n", name);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	lookup
// Description			:	Locate the nearest points
// Return Value			:
// Comments				:	Nl	must be normalized
//							Il	must be normalized
void CPointCloud::lookup(float *Cl, const float *Pl, const float *Nl, float) {
    // A cloud loaded from a file is never written: no lock. One made for writing may be stored into by another thread
    // (bake3d() then texture3d() on one cloud), and a store can reallocate the array, so the walk runs under the shared lock,
    // and only once the stores are balanced into a tree: until then nothing is found (GitHub #122).
    if (!storable) {
        search(Cl, Pl, Nl);
        return;
    }

    // A store sets `unbalanced` before it waits for the lock: a lookup arriving once stores are under way finds nothing without
    // taking the lock, so readers cannot keep a writer waiting; one already inside makes the store wait until it is done.
    if (!unbalanced.load(std::memory_order_acquire)) {
        std::shared_lock<std::shared_mutex> guard(lock);
        if (!unbalanced.load(std::memory_order_acquire) && numItems > 0) {
            search(Cl, Pl, Nl);
            return;
        }
    }

    for (int i = 0; i < dataSize; i++)
        Cl[i] = 0.0f;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	search
// Description			:	Locate the nearest points in a balanced map
// Return Value			:
// Comments				:	Nl	must be normalized
//							Il	must be normalized
void CPointCloud::search(float *Cl, const float *Pl, const float *Nl) {
    const int maxFound = 16;
    const CPointCloudPoint **indices = (const CPointCloudPoint **)alloca((maxFound + 1) * sizeof(CPointCloudPoint *));
    float *distances = (float *)alloca((maxFound + 1) * sizeof(float));
    CPointLookup l;
    int i, j;
    const float scale = 2.5f; // By controlling this, we

    distances[0] = maxdP * maxdP * scale * scale;
    l.maxFound = maxFound;
    l.numFound = 0;
    l.ignoreNormal = dotvv(Nl, Nl) < C_EPSILON;

    // Perform lookup in the world coordinate system
    mulmp(l.P, to, Pl);
    mulmn(l.N, from, Nl);
    mulvf(l.N, -1); // Photonmaps have N reversed, we must reverse
                    // N when looking up it it
    if (dotvv(Nl, Nl) > C_EPSILON)
        normalizevf(l.N);

    l.gotHeap = FALSE;
    l.indices = indices;
    l.distances = distances;

    // The caller holds the shared lock of a storable cloud
    lookup(&l, 1, scale);

    for (i = 0; i < dataSize; i++)
        Cl[i] = 0.0f; // GSHTODO: channel fill values

    if (l.numFound < 2)
        return;

    int numFound = l.numFound;
    float totalWeight = 0;

    for (i = 1; i <= numFound; i++) {
        const CPointCloudPoint *p = indices[i];

        assert(distances[i] <= distances[0]);

        const float t = sqrtf(distances[i]) / (p->dP * scale);
        const float weight = l.ignoreNormal ? (1 - t) : (1 - t) * (-dotvv(l.N, p->N));

        float *dest = Cl;
        const float *src = data.array + p->entryNumber;
        for (j = 0; j < dataSize; j++) {
            *dest++ += (*src++) * weight;
        }
        totalWeight += weight;
    }

    if (totalWeight > 0) {
        // Divide the contribution
        const float weight = 1.0f / totalWeight;
        for (i = 0; i < dataSize; i++)
            Cl[i] *= weight;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	balance
// Description			:	Balance the map
// Return Value			:
// Comments				:
void CPointCloud::balance() {
    std::unique_lock<std::shared_mutex> guard(lock);
    balanceLocked();
}

void CPointCloud::balanceLocked() {
    // If we have no points in the map, add a dummy one to avoid an if statement during the lookup
    if (numItems == 0) {
        vector P = {0, 0, 0};
        vector N = {0, 0, 0};
        float *data = (float *)alloca(dataSize * sizeof(float));

        for (int i = 0; i < dataSize; i++)
            data[i] = 0;

        // Store the fake data
        storeLocked(data, P, N, 0);
    }

    // Balance the data
    CMap<CPointCloudPoint>::balance();
    unbalanced.store(false, std::memory_order_release);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	store
// Description			:	Store a photon
// Return Value			:
// Comments				:
void CPointCloud::store(const float *C, const float *cP, const float *cN, float dP) {
    // A cloud loaded from a file is a balanced tree that lookups read without a lock: it takes no stores
    if (!storable) {
        if (!warnedLoaded.exchange(true))
            error(CODE_BADTOKEN, "Cannot bake3d() into \"%s\": the point cloud was loaded from a file and is read-only, nothing is stored\n", name);
        return;
    }

    unbalanced.store(true, std::memory_order_release);
    std::unique_lock<std::shared_mutex> guard(lock);
    storeLocked(C, cP, cN, dP);
}

void CPointCloud::storeLocked(const float *C, const float *cP, const float *cN, float dP) {
    vector P, N;
    CPointCloudPoint *point;

    // Store in the world coordinate system
    mulmp(P, to, cP);
    mulmn(N, from, cN);
    dP *= dPscale;

    unbalanced.store(true, std::memory_order_release);
    point = CMap<CPointCloudPoint>::store(P, N);
    point->entryNumber = data.numItems;
    point->dP = dP;

    for (int i = 0; i < dataSize; i++)
        data.push(C[i]);

    if (dP > maxdP) {
        maxdP = dP;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	getPoint
// Description			:	Retrieve an indexed point
// Return Value			:
// Comments				:
void CPointCloud::getPoint(int i, float *C, float *P, float *N, float *dP) {
    const CPointCloudPoint *p = items + i;
    const float *src = data.array + p->entryNumber;
    float *dest = C;

    for (int j = 0; j < dataSize; j++) {
        *dest++ = *src++;
    }

    movvv(P, p->P);
    movvv(N, p->N);
    dP[0] = p->dP;
}

//////////////////////////////////////////////////////////////////////
// Class				:	CPointCloud
// Method				:	draw
// Description			:	Gui interface
// Return Value			:
// Comments				:
void CPointCloud::bound(float *bmin, float *bmax) {
    movvv(bmin, this->bmin);
    movvv(bmax, this->bmax);
}
