/**
 * Project: openRender
 *
 * File: shadingProducer.cpp
 *
 * Description:
 *   CHider::shadeSurface (spec 029): the producer behind CShadingContext's Geometry-facing shade(CSurface *, ...). It builds the
 *   point source and the batch description and calls shade(const ShaderGlobals &, IPointSource &) exactly once.
 *   References no CRenderer symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cassert>

#include "hider.h"
#include "situation.h"
#include "state/frameParams.h"
#include "surfacePointSource.h"
#include "hitMatteProbe.h"
#include "treeCapture.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	shadeSurface
// Description			:	Describe the batch and shade it
// Return Value			:	-
// Comments				:	The rules of contracts/point-source-and-globals.md, "The producer's rules"
void CHider::shadeSurface(CSurface *surface, int uVertices, int vVertices, EShadingDim dim, unsigned int usedParameters, int displaceOnly, libshader::BatchOrigin origin) {
    using namespace openrender::shading;

    assert((origin == libshader::BatchOrigin::Displacement) == (displaceOnly != FALSE));
    assert(origin != libshader::BatchOrigin::CameraVisibility || (context.rayDepth() == 0 && !context.inShadowRay()));

    const CAttributes *attributes = surface->attributes;
    CSurfacePointSource source(surface, usedParameters);

    ShaderGlobals g;
    g.numPoints = uVertices * vVertices;
    g.gridU = uVertices;
    g.gridV = vVertices;
    g.shape = (dim == SHADING_2D_GRID) ? BatchShape::Grid : (dim == SHADING_2D) ? BatchShape::Span : BatchShape::PointSet;
    g.object = ObjectHandle{static_cast<const CObject *>(surface)};
    g.pathDepth = context.rayDepth();
    g.shadingCellFootprint = attributes->shadingRate;

    const openrender::FrameParams &frame = openrender::frameParams();
    g.shutterOpen = frame.shutterOpen;
    g.dtime = frame.shutterTime;

    libshader::ShadingSituation situation;
    situation.dim = (int)dim;
    situation.displaceOnly = displaceOnly;
    situation.inShadow = context.inShadowRay() ? TRUE : FALSE;
    situation.rayDepth = context.rayDepth();
    situation.illuminationHook = context.rendererIlluminationHook();
    situation.origin = origin;
    situation.cameraHitMode = attributes->cameraHitMode;
    situation.specularHitMode = attributes->specularHitMode;
    situation.transmissionHitMode = attributes->transmissionHitMode;
    const libshader::ShadingClass cls = libshader::classifyShading(situation);
    g.rayType = cls.rayType;
    g.hitMode = cls.hitMode;
    g.transport = cls.transport;
    g.pass = cls.pass;

    // Spec 042 (T073): an open DeferredCapture under an integrator that renders puts the capture consumer on this context for the call (its own slot: it wins over the frame's)
    if (captureField != nullptr && integratorRenders()) {
        IClosureConsumer *previous = context.ownClosureConsumer();
        IClosureConsumer *fallback = previous != nullptr ? previous : (CShadingContext::frameClosureConsumer() != nullptr ? CShadingContext::frameClosureConsumer() : CShadingContext::defaultClosureConsumer());
        CTreeCapture capture(*captureField, captureKey, fallback);
        context.setClosureConsumer(&capture);
        context.shade(g, source);
        context.setClosureConsumer(previous);
        return;
    }

    context.shade(g, source);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Method				:	shadeCameraHits
// Description			:	Shade camera hits one by one and mark the full-holdout ones
// Return Value			:	-
// Comments				:	Spec 042, Phase 9 (M7). Under an integrator that renders the probe stands in front of the frame's consumer for the call; every hit's flag is cleared first, so a
//						continuation ray that reuses its CRay never keeps the previous hit's value. Under classic nothing is written.
void CHider::shadeCameraHits(CSurface *object, int numHits, CRay **rays) {
    using namespace openrender::shading;

    if (!integratorRenders()) {
        object->shade(*this, numHits, rays);
        return;
    }
    for (int i = 0; i < numHits; ++i)
        rays[i]->matteCell = false;
    IClosureConsumer *previous = context.ownClosureConsumer();
    IClosureConsumer *delegate = previous != nullptr ? previous : (CShadingContext::frameClosureConsumer() != nullptr ? CShadingContext::frameClosureConsumer() : CShadingContext::defaultClosureConsumer());
    if (delegate == nullptr) {
        object->shade(*this, numHits, rays);
        return;
    }
    CHitMatteProbe probe(delegate, rays, numHits);
    context.setClosureConsumer(&probe);
    object->shade(*this, numHits, rays);
    context.setClosureConsumer(previous);
}
