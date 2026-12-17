/**
 * Project: openRender
 *
 * File: hider.cpp
 *
 * Description:
 *   CHider (spec 029): builds the shading context a hider owns. References no CRenderer symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "hider.h"

#include "hiderIrradianceSampler.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	CHider
// Description			:	Construct the hider and the shading context of its thread
// Return Value			:	-
// Comments				:
CHider::CHider(int thread) : context(thread) {
    context.setTracer(this);
    context.setIrradianceSampler(&irradianceSamplerInstance());
    context.setAreaLightSampler(this); // a light with no emitter set (a classic light) is answered "not bound": no change for it (spec 057)
    context.setLightService(&lightService);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	~CHider
// Description			:	Destroy the hider; the context goes after this body
// Return Value			:	-
// Comments				:
CHider::~CHider() {
    if (directScratch != nullptr) {
        while (directScratch->prev != nullptr)
            directScratch = directScratch->prev;
        memoryTini(directScratch);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	rewoundDirectScratch
// Description			:	The direct lighting's scratch arena, empty (spec 042, converge)
// Return Value			:	the arena, positioned at its first page
// Comments				:	The first page is made on first use at `firstPageBytes` (exact, never the zone's megabyte); a chunk that needs more chains pages the arena's own way and the
//							chain is kept and reused. Nothing a chunk allocates is read after the chunk
CMemPage *&CHider::rewoundDirectScratch(int firstPageBytes) {
    if (directScratch == nullptr)
        directScratch = memoryNewPageExact(firstPageBytes);
    while (directScratch->prev != nullptr)
        directScratch = directScratch->prev;
    directScratch->memory = directScratch->base;
    directScratch->availableSize = directScratch->totalSize;
    return directScratch;
}
