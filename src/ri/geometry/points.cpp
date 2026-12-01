/**
 * Project: openRender
 *
 * File: points.cpp
 *
 * Description:
 *   This file implements the functionality for points.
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
//  File				:	points.cpp
//  Classes				:	CPoints
//  Description			:	Points primitive
//
////////////////////////////////////////////////////////////////////////
#include <algorithm>
#include <cstdint>
#include <math.h>
#include <utility>
#include <vector>

#include "common/memory.h"
#include "motion.h"
#include "points.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	CPoints
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPoints::CPoints(CAttributes *a, CXform *x, CPl *pl, int np) : CSurface(a, x) {
    int i, j;

    atomicIncrement(stats.numGprims);

    this->numPoints = np;
    this->pl = pl;
    this->points = NULL;
    hitLeaf = false;

    // Find the maximum size we'll have
    const float expansion = (float)pow((double)fabs(determinantm(xform->from)), 1.0 / 3.0);
    float maxSize = 0;

    // Compute the maximum point size (for bounding volume computation)
    for (i = 0; i < pl->numParameters; i++) {
        const CVariable *cVar = pl->parameters[i].variable;

        if (cVar->entry == VARIABLE_WIDTH) {
            const float *vertex = pl->data0 + pl->parameters[i].index;

            for (j = 0; j < np; j++) {
                if (vertex[j] > maxSize) {
                    maxSize = vertex[j];
                }
            }

            if (pl->data1 != NULL) {
                vertex = pl->data1 + pl->parameters[i].index;

                for (j = 0; j < np; j++) {
                    if (vertex[j] > maxSize) {
                        maxSize = vertex[j];
                    }
                }
            }

            break;
        }
        else if (cVar->entry == VARIABLE_CONSTANTWIDTH) {
            const float *vertex = pl->data0 + pl->parameters[i].index;

            if (vertex[0] > maxSize) {
                maxSize = vertex[0];
            }

            if (pl->data1 != NULL) {
                vertex = pl->data1 + pl->parameters[i].index;

                if (vertex[0] > maxSize) {
                    maxSize = vertex[0];
                }
            }

            break;
        }
    }

    // Init the bounding box
    vector tmp;
    const float *vertex;
    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);
    for (vertex = pl->data0, i = 0; i < numPoints; i++, vertex += 3) {
        mulmp(tmp, xform->from, vertex);
        addBox(bmin, bmax, tmp);
    }

    if (pl->data1 != NULL) {
        const float *from = (xform->next != NULL) ? xform->next->from : xform->from;
        for (vertex = pl->data1, i = 0; i < numPoints; i++, vertex += 3) {
            mulmp(tmp, from, vertex);
            addBox(bmin, bmax, tmp);
        }
    }
    else if (xform->next != NULL) {
        const float *from = xform->next->from;
        for (vertex = pl->data0, i = 0; i < numPoints; i++, vertex += 3) {
            mulmp(tmp, from, vertex);
            addBox(bmin, bmax, tmp);
        }
    }

    if (maxSize < 0)
        maxSize = 1;
    maxSize *= expansion * 0.5f;
    subvf(bmin, maxSize);
    addvf(bmax, maxSize);
    makeBound(bmin, bmax);

    // Init the base
    base = new CPointBase;
    base->attach();
    base->maxSize = maxSize;
    base->variables = pl->vertexData();
    base->variables->attach();

    // defferred to prep()
    base->parameters = NULL;
    base->vertex = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	CPoints
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CPoints::CPoints(CAttributes *a, CXform *x, CPointBase *b, int np, const float **pi) : CSurface(a, x) {
    int i;

    atomicIncrement(stats.numGprims);

    pl = NULL;
    hitLeaf = false;
    base = b;
    base->attach();

    numPoints = np;
    points = new const float *[numPoints];

    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);
    for (i = 0; i < numPoints; i++) {
        points[i] = pi[i];
        addBox(bmin, bmax, points[i]);
    }

    subvf(bmin, base->maxSize);
    addvf(bmax, base->maxSize);
    makeBound(bmin, bmax);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	~CPoints
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CPoints::~CPoints() {
    atomicDecrement(stats.numGprims);

    if (base != NULL)
        base->detach();
    if (pl != NULL)
        delete pl;

    if (points != NULL) {
        delete[] points;
    }
}

// CPoints::dice() lives in geometryDispatch.cpp (real body) /
// geometryDispatchStub.cpp (ribVector stub) -- see that file's header comment.

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	dispatch
// Description			:	Push all the defined variables into the arrays
// Return Value			:	-
// Comments				:
void CPoints::sample(int start [[maybe_unused]], int numVertices [[maybe_unused]], float **varying, float ***locals, unsigned int &usedParameters) const {
    if (hitLeaf) {
        sampleHits(numVertices, varying, locals, usedParameters);
        return;
    }

    CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    float *vertexData = (float *)alloca(numPoints * vertexSize * sizeof(float));
    float *vertexBase = vertexData;

    assert(numVertices == numPoints);
    assert(start == 0);

    if ((variables->moving) && openrender::motion::sampleKey(usedParameters)) {
        for (int i = 0; i < numPoints; ++i) {
            const float *cP = points[i] + vertexSize;
            memcpy(vertexData, cP, vertexSize * sizeof(float));
            vertexData += vertexSize;
        }
    }
    else {
        for (int i = 0; i < numPoints; ++i) {
            const float *cP = points[i];
            memcpy(vertexData, cP, vertexSize * sizeof(float));
            vertexData += vertexSize;
        }
    }

    // Compute the normal vector
    if (usedParameters & PARAMETER_NG) {
        float *N = varying[VARIABLE_NG];

        for (int i = numPoints; i > 0; --i, N += 3)
            initv(N, 0, 0, -1);
    }

    // Compute dPdtime
    if (usedParameters & PARAMETER_DPDTIME) {
        float *dest = varying[VARIABLE_DPDTIME];

        // Do we have motion?
        if (variables->moving) {
            for (int i = 0; i < numPoints; ++i) {
                subvv(dest, points[i] + vertexSize, points[i]);
                openrender::motion::toShutterRate(dest);
            }
        }
        else {
            // We have no motion, so dPdtime is {0,0,0}
            for (int i = 0; i < numPoints; ++i)
                initv(dest, 0, 0, 0);
        }
    }

    variables->dispatch(vertexBase, 0, numPoints, varying, locals);

    usedParameters &= ~(PARAMETER_NG | PARAMETER_DPDTIME | variables->parameters);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	interpolate
// Description			:	Interpolate the varying junck and save the uniform stuff
// Return Value			:	-
// Comments				:
void CPoints::interpolate(int numVertices, float **varying, float ***locals) const {
    if (base->parameters != NULL)
        base->parameters->dispatch(numVertices, varying, locals);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	instantiate
// Description			:	Clone the points
// Return Value			:	-
// Comments				:
void CPoints::instantiate(CAttributes *a, CXform *x, IObjectSink *c) const {
    CXform *nx = new CXform(x);

    nx->concat(xform); // Concetenate the local xform

    if (a == NULL)
        a = attributes;

    assert(pl != NULL);

    c->addObject(new CPoints(a, nx, pl->clone(a), numPoints));
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	prep
// Description			:	Prepare the points
// Return Value			:	-
// Comments				:
void CPoints::prep() {
    assert(base != NULL);

    osLock(base->mutex);
    prepLocked();
    osUnlock(base->mutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	prepLocked
// Description			:	Prepare the points; base->mutex is held and a second call finds the work done
// Return Value			:	-
// Comments				:
void CPoints::prepLocked() {
    if (pl == NULL)
        return;

    int i;
    const CVertexData *variables;
    variables = base->variables;

    const int vertexSize = (variables->moving ? variables->vertexSize * 2 : variables->vertexSize);

    pl->transform(xform);

    // Transform the size variable (each loop has an index of its own: the parameter found must still index parameters[] for the second key)
    const float expansion = (float)pow((double)fabs(determinantm(xform->from)), 1.0 / 3.0);
    for (i = 0; i < pl->numParameters; i++) {
        const CVariable *cVar = pl->parameters[i].variable;

        if (cVar->entry == VARIABLE_WIDTH) {
            float *vertex = pl->data0 + pl->parameters[i].index;

            for (int k = 0; k < numPoints; k++) {
                vertex[k] *= expansion;
            }

            if (pl->data1 != NULL) {
                vertex = pl->data1 + pl->parameters[i].index;

                for (int k = 0; k < numPoints; k++) {
                    vertex[k] *= expansion;
                }
            }

            break;
        }
        else if (cVar->entry == VARIABLE_CONSTANTWIDTH) {
            float *vertex = pl->data0 + pl->parameters[i].index;

            vertex[0] *= expansion;

            if (pl->data1 != NULL) {
                vertex = pl->data1 + pl->parameters[i].index;

                vertex[0] *= expansion;
            }

            break;
        }
    }

    // The radius a ray tests (GitHub #195), as the rasterizer sizes a point: half the width, 0.5 when the point has none
    base->radius = new float[2 * numPoints];
    for (i = 0; i < 2 * numPoints; i++)
        base->radius[i] = 0.5f;
    for (i = 0; i < pl->numParameters; i++) {
        const CVariable *cVar = pl->parameters[i].variable;

        if ((cVar->entry == VARIABLE_WIDTH) || (cVar->entry == VARIABLE_CONSTANTWIDTH)) {
            const int step = (cVar->entry == VARIABLE_WIDTH) ? 1 : 0;
            const float *k0 = pl->data0 + pl->parameters[i].index;
            const float *k1 = (pl->data1 != NULL) ? pl->data1 + pl->parameters[i].index : k0;

            for (int k = 0; k < numPoints; k++) {
                base->radius[2 * k] = k0[k * step] * 0.5f;
                base->radius[2 * k + 1] = k1[k * step] * 0.5f;
            }
            break;
        }
    }

    base->vertex = new float[vertexSize * numPoints];
    // base->vertex is already allocated, so collect() never touches the page
    CMemPage *noPage = NULL;
    pl->collect(i, base->vertex, CONTAINER_VERTEX, noPage);
    assert(i == vertexSize);

    assert(points == NULL);

    points = new const float *[numPoints];
    const float *vertex = base->vertex;

    for (i = 0; i < numPoints; i++) {
        points[i] = vertex;
        vertex += vertexSize;
    }

    // select out the uniforms
    base->parameters = pl->uniform(0, NULL);

    // trash the pl, it's now in the vertex and parameters
    delete pl;
    pl = NULL;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	dice
// Description			:	See object.h
// Return Value			:	-
// Comments				:
void CPoints::dice(IDicer &dicer) {
    if (pl != NULL)
        prep();

    if (numPoints < dicer.frame().maxGridSize) {
        // We're small enough to render directly
        dicer.drawPoints(this, numPoints);
    }
    else {

        // We're too many, split us
        memBegin(dicer.rayContext().scratch());

        vector D;
        int numFront, numBack;
        int i, j;
        const float **front, **back;
        int *membership;
        vector P0, P1, nP0, nP1;
        int num0, num1, moved;
        CPoints *child;

        front = (const float **)ralloc(numPoints * sizeof(float *), dicer.rayContext().scratch());
        back = (const float **)ralloc(numPoints * sizeof(float *), dicer.rayContext().scratch());
        membership = (int *)ralloc(numPoints * sizeof(int), dicer.rayContext().scratch());

        for (i = 0; i < numPoints; i++)
            membership[i] = -1;

        movvv(P0, points[0]);
        movvv(P1, points[1]);

        // An empty cluster is re-seeded from a keyed stream of (object, number of points, iteration)
        for (j = 0; j < 10; j++) {
            openrender::sampling::CKeyedStream reseed(openrender::sampling::detail::mix(0xC1A57E5ull, stableId, (uint64_t)numPoints, (uint64_t)j));

            initv(nP0, 0);
            initv(nP1, 0);
            num0 = num1 = 0;

            moved = FALSE;

            for (i = 0; i < numPoints; i++) {
                float d0, d1;

                subvv(D, P0, points[i]);
                d0 = dotvv(D, D);

                subvv(D, P1, points[i]);
                d1 = dotvv(D, D);

                if (d0 < d1) {
                    if (membership[i] != 0) {
                        moved = TRUE;
                        membership[i] = 0;
                    }

                    addvv(nP0, points[i]);
                    num0++;
                }
                else {
                    if (membership[i] != 1) {
                        moved = TRUE;
                        membership[i] = 1;
                    }

                    addvv(nP1, points[i]);
                    num1++;
                }
            }

            if (moved == FALSE)
                break;

            if (num0 > 0)
                mulvf(P0, nP0, 1 / (float)num0);
            else
                movvv(P0, points[reseed.nextU32() % numPoints]);

            if (num1 > 0)
                mulvf(P1, nP1, 1 / (float)num1);
            else
                movvv(P1, points[reseed.nextU32() % numPoints]);
        }

        // Partition
        numFront = numBack = 0;
        for (i = 0; i < numPoints; i++) {
            if (membership[i] == 0)
                front[numFront++] = points[i];
            else
                back[numBack++] = points[i];
        }

        // Stupid way of partitionning
        if ((numFront == 0) || (numBack == 0)) {
            numFront = numBack = 0;
            for (i = 0; i < numPoints; i++) {
                if (i & 1)
                    front[numFront++] = points[i];
                else
                    back[numBack++] = points[i];
            }
        }

        // Create the children primitives

        child = new CPoints(attributes, xform, base, numFront, front);
        child->attach();

        dicer.drawObject(child);

        child->detach();

        child = new CPoints(attributes, xform, base, numBack, back);

        child->attach();

        dicer.drawObject(child);

        child->detach();

        memEnd(dicer.rayContext().scratch());
    }
}

///////////////////////////////////////////////////////////////////////
// Ray tracing (GitHub #195)
//
// A point is seen by a ray as a disc of the point's diameter that faces the ray: the ray hits it when it passes within the radius of the
// point's centre, at the distance of the centre's projection onto the ray. That is the disc a camera ray sees on the rasterizers (the plane
// through the centre, for the orthographic camera exactly) and it blocks a shadow or secondary ray from any direction, as a sphere would.
// RISpec 3.2 section 5.5: a particle has an apparent diameter and is shaded once, with no derivative information.
///////////////////////////////////////////////////////////////////////

// The number of points one ray-tracing leaf tests: the leaves are the hierarchy's nodes (CObject::cluster)
static const int kPointsPerLeaf = 8;

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	buildHitLeaves
// Description			:	Prepare the points and split them into the leaves a ray tests, once
// Return Value			:	-
// Comments				:	Thread safe: everything happens under the base's mutex, and a leaf's children are published by setChildren()
void CPoints::buildHitLeaves(IRayContext &) {
    osLock(base->mutex);
    if (children != NULL) {
        osUnlock(base->mutex);
        return;
    }

    prepLocked();

    const CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    CObject *allChildren = NULL;

    // The points go into leaves in Morton order of their shutter-open positions, so a leaf's bound is small whatever order the primitive
    // lists them in (a leaf of eight points that are far apart would defeat the hierarchy); ties keep the primitive's order
    std::vector<const float *> ordered(points, points + numPoints);
    {
        vector lo, hi;
        initv(lo, C_INFINITY, C_INFINITY, C_INFINITY);
        initv(hi, -C_INFINITY, -C_INFINITY, -C_INFINITY);
        for (int i = 0; i < numPoints; i++)
            addBox(lo, hi, points[i]);

        auto spread = [](uint64_t v) { // 21 bits -> every third bit
            v &= 0x1fffff;
            v = (v | v << 32) & 0x1f00000000ffffULL;
            v = (v | v << 16) & 0x1f0000ff0000ffULL;
            v = (v | v << 8) & 0x100f00f00f00f00fULL;
            v = (v | v << 4) & 0x10c30c30c30c30c3ULL;
            v = (v | v << 2) & 0x1249249249249249ULL;
            return v;
        };
        std::vector<std::pair<uint64_t, int>> keyed(numPoints);
        for (int i = 0; i < numPoints; i++) {
            uint64_t code = 0;
            for (int axis = 0; axis < 3; axis++) {
                const double extent = (double)hi[axis] - (double)lo[axis];
                const double t = (extent > 0) ? ((double)points[i][axis] - (double)lo[axis]) / extent : 0.0;
                code |= spread((uint64_t)(t * 2097151.0)) << axis;
            }
            keyed[i] = {code, i};
        }
        std::sort(keyed.begin(), keyed.end());
        for (int i = 0; i < numPoints; i++)
            ordered[i] = points[keyed[i].second];
    }

    for (int first = 0; first < numPoints; first += kPointsPerLeaf) {
        const int count = std::min(kPointsPerLeaf, numPoints - first);
        CPoints *leaf = new CPoints(attributes, xform, base, count, ordered.data() + first);

        leaf->hitLeaf = true;

        // The leaf's bound holds the shutter-open points (the constructor); a moving point's close position belongs in it too
        if (variables->moving) {
            for (int i = 0; i < count; i++) {
                vector key1;
                movvv(key1, leaf->points[i] + vertexSize);
                addBox(leaf->bmin, leaf->bmax, key1);
            }
            subvf(leaf->bmin, base->maxSize);
            addvf(leaf->bmax, base->maxSize);
        }

        leaf->sibling = allChildren;
        allChildren = leaf;
    }

    setChildren(allChildren);
    osUnlock(base->mutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	intersect
// Description			:	See object.h
// Return Value			:	-
// Comments				:	The points primitive itself only builds its leaves; a leaf tests its points
void CPoints::intersect(IRayContext &context, CRay *cRay) {

    if (!hitLeaf) {
        if (children == NULL && numPoints > 0)
            buildHitLeaves(context);
        return;
    }

    // The gates of CSurface::intersect: the ray's flags against the attributes', the emitter of the light being probed, the LOD importance
    if (!(cRay->flags & attributes->flags))
        return;

    if (attributes->areaLight != nullptr && attributes->areaLight == context.excludedEmitter())
        return;

    if (attributes->flags & ATTRIBUTES_FLAGS_LOD) {
        const float importance = attributes->lodImportance;
        if (importance >= 0) {
            if (cRay->jimp > importance)
                return;
        }
        else {
            if ((1 - cRay->jimp) >= -importance)
                return;
        }
    }

    const CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    const int recordSize = variables->moving ? 2 * vertexSize : vertexSize;

    int hit = -1;
    double hitT = cRay->t;

    for (int i = 0; i < numPoints; i++) {
        const float *record = points[i];
        const int index = (int)((record - base->vertex) / recordSize);
        vector centre;
        float radius;

        if (variables->moving) {
            openrender::motion::atTimeV(centre, record, record + vertexSize, cRay->time);
            radius = (float)openrender::motion::atTimeD(base->radius[2 * index], base->radius[2 * index + 1], cRay->time);
        }
        else {
            movvv(centre, record);
            radius = base->radius[2 * index];
        }

        const double wx = (double)centre[0] - (double)cRay->from[0];
        const double wy = (double)centre[1] - (double)cRay->from[1];
        const double wz = (double)centre[2] - (double)cRay->from[2];
        const double tc = wx * (double)cRay->dir[0] + wy * (double)cRay->dir[1] + wz * (double)cRay->dir[2];

        if (!((tc > (double)cRay->tmin) && (tc < hitT)))
            continue;

        const double perp2 = wx * wx + wy * wy + wz * wz - tc * tc;

        if (perp2 <= (double)radius * (double)radius) {
            hit = i;
            hitT = tc;
        }
    }

    if (hit >= 0) {
        cRay->t = (float)hitT;
        cRay->object = this;
        cRay->u = (float)hit;
        cRay->v = 0;
        initv(cRay->N, -cRay->dir[0], -cRay->dir[1], -cRay->dir[2]);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	shade
// Description			:	Shade the ray hits
// Return Value			:	-
// Comments				:	A point has no parametrisation and no derivatives: it is shaded as a 0-D point set, like a DSO object's hit (GitHub #234).
//							The hit's u carries the point's index in this leaf to sample(); sample() resets u and v to 0.
void CPoints::shade(IRayContext &context, int numRays, CRay **rays) {
    assert(hitLeaf);

    float **varying = context.varyings();
    float *u = varying[VARIABLE_U];
    float *v = varying[VARIABLE_V];
    float *time = varying[VARIABLE_TIME];
    float *I = varying[VARIABLE_I];
    float *du = varying[VARIABLE_DU];
    float *dv = varying[VARIABLE_DV];

    for (int i = numRays; i > 0; i--) {
        const CRay *cRay = *rays++;

        *u++ = cRay->u;
        *v++ = 0;
        *time++ = cRay->time;
        *du++ = 0;
        *dv++ = 0;
        mulvf(I, cRay->dir, cRay->t);
        I += 3;
    }

    context.shade(this, numRays, 1, SHADING_0D, 0);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Method				:	sampleHits
// Description			:	sample() of a ray-tracing leaf: the hit points, at the rays' times
// Return Value			:	-
// Comments				:	varying[VARIABLE_U] holds each hit's point index (set by shade())
void CPoints::sampleHits(int numVertices, float **varying, float ***locals, unsigned int &usedParameters) const {
    CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    std::vector<float> vertexData((size_t)numVertices * vertexSize);
    float *dst = vertexData.data();
    float *u = varying[VARIABLE_U];
    float *v = varying[VARIABLE_V];
    const float *time = varying[VARIABLE_TIME];

    std::vector<int> hitIndex(numVertices);

    for (int k = 0; k < numVertices; k++, dst += vertexSize) {
        hitIndex[k] = (int)(u[k] + 0.5f);
        const float *record = points[hitIndex[k]];

        if (variables->moving) {
            for (int f = 0; f < vertexSize; f++)
                dst[f] = (float)openrender::motion::atTimeD(record[f], record[f + vertexSize], time[k]);
        }
        else {
            memcpy(dst, record, vertexSize * sizeof(float));
        }
    }

    // A point has no parametrisation
    for (int k = 0; k < numVertices; k++) {
        u[k] = 0;
        v[k] = 0;
    }

    // The normal faces the camera, as it does on the rasterizers
    if (usedParameters & PARAMETER_NG) {
        float *N = varying[VARIABLE_NG];

        for (int k = numVertices; k > 0; --k, N += 3)
            initv(N, 0, 0, -1);
    }

    if (usedParameters & PARAMETER_DPDTIME) {
        float *dest = varying[VARIABLE_DPDTIME];

        for (int k = 0; k < numVertices; ++k, dest += 3) {
            if (variables->moving) {
                const float *record = points[hitIndex[k]];
                subvv(dest, record + vertexSize, record);
                openrender::motion::toShutterRate(dest);
            }
            else
                initv(dest, 0, 0, 0);
        }
    }

    if (usedParameters & PARAMETER_DPDU)
        memset(varying[VARIABLE_DPDU], 0, 3 * numVertices * sizeof(float));
    if (usedParameters & PARAMETER_DPDV)
        memset(varying[VARIABLE_DPDV], 0, 3 * numVertices * sizeof(float));

    variables->dispatch(vertexData.data(), 0, numVertices, varying, locals);

    usedParameters &= ~(PARAMETER_NG | PARAMETER_DPDTIME | PARAMETER_DPDU | PARAMETER_DPDV | variables->parameters);
}
