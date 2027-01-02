/**
 * Project: openRender
 *
 * File: curves.cpp
 *
 * Description:
 *   This file implements the functionality for curves.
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
//  File				:	curves.cpp
//  Classes				:	CCurve
//  Description			:	Curve primitive
//
////////////////////////////////////////////////////////////////////////
#include <math.h>

#include "curves.h"
#include "common/memory.h"
#include "motion.h"
#include "common/stats.h"

// The inverse of the Bezier basis
static matrix invBezier = {0, 0, 0, 1,
                           0, 0, 1 / (float)3, 1,
                           0, 1 / (float)3, 2 / (float)3, 1,
                           1, 1, 1, 1};

///////////////////////////////////////////////////////////////////////
// Function				:	makeCubicBound
// Description			:	Converts the control vertices to Bezier control vertices
// Return Value			:	-
// Comments				:
static inline void makeCubicBound(float *bmin, float *bmax, const float *v0, const float *v1, const float *v2, const float *v3, const float *geometryMatrix, const CXform *xform) {
    htpoint tmp, tmp2;
    vector vtmp0, vtmp1, vtmp2, vtmp3;

    tmp[0] = v0[COMP_X];
    tmp[1] = v1[COMP_X];
    tmp[2] = v2[COMP_X];
    tmp[3] = v3[COMP_X];
    mulpm4(tmp2, tmp, geometryMatrix);
    vtmp0[COMP_X] = tmp2[0];
    vtmp1[COMP_X] = tmp2[1];
    vtmp2[COMP_X] = tmp2[2];
    vtmp3[COMP_X] = tmp2[3];

    tmp[0] = v0[COMP_Y];
    tmp[1] = v1[COMP_Y];
    tmp[2] = v2[COMP_Y];
    tmp[3] = v3[COMP_Y];
    mulpm4(tmp2, tmp, geometryMatrix);
    vtmp0[COMP_Y] = tmp2[0];
    vtmp1[COMP_Y] = tmp2[1];
    vtmp2[COMP_Y] = tmp2[2];
    vtmp3[COMP_Y] = tmp2[3];

    tmp[0] = v0[COMP_Z];
    tmp[1] = v1[COMP_Z];
    tmp[2] = v2[COMP_Z];
    tmp[3] = v3[COMP_Z];
    mulpm4(tmp2, tmp, geometryMatrix);
    vtmp0[COMP_Z] = tmp2[0];
    vtmp1[COMP_Z] = tmp2[1];
    vtmp2[COMP_Z] = tmp2[2];
    vtmp3[COMP_Z] = tmp2[3];

    if (xform != NULL) {
        mulmp(vtmp0, xform->from, vtmp0);
        mulmp(vtmp1, xform->from, vtmp1);
        mulmp(vtmp2, xform->from, vtmp2);
        mulmp(vtmp3, xform->from, vtmp3);
    }

    addBox(bmin, bmax, vtmp0);
    addBox(bmin, bmax, vtmp1);
    addBox(bmin, bmax, vtmp2);
    addBox(bmin, bmax, vtmp3);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCurve
// Method				:	CCurve
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CCurve::CCurve(CAttributes *a, CXform *x, CBase *b, float vmi, float vma, float gvmi, float gvma) : CSurface(a, x) {
    atomicIncrement(stats.numGprims);

    vmin = vmi;
    vmax = vma;
    gvmin = gvmi;
    gvmax = gvma;
    base = b;
    base->attach();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCurve
// Method				:	~CCurve
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CCurve::~CCurve() {
    atomicDecrement(stats.numGprims);

    base->detach();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	interpolate
// Description			:	Interpolate the junk
// Return Value			:	-
// Comments				:
void CCurve::interpolate(int numVertices, float **varying, float ***locals) const {

    // Dispatch the parameters
    if (base->parameters != NULL)
        base->parameters->dispatch(numVertices, varying, locals);

    // Normalize the v parameter
    float *v = varying[VARIABLE_V];
    int i;
    for (i = numVertices; i > 0; i--) {
        float vval = v[0];
        *v++ = (gvmax - gvmin) * vval + gvmin;
    }

    // Get the width
    const float *size;
    int sizeStep;

    if (base->sizeEntry == VARIABLE_WIDTH) {
        size = varying[VARIABLE_WIDTH];
        sizeStep = 1;
    }
    else if (base->sizeEntry == VARIABLE_CONSTANTWIDTH) {
        size = varying[VARIABLE_CONSTANTWIDTH];
        sizeStep = 0;
    }
    else {
        // Neither "width" nor "constantwidth" was given: the width is 1 (GitHub #258)
        size = &base->defaultWidth;
        sizeStep = 0;
    }

    float *dPdu = varying[VARIABLE_DPDU];
    float *P = varying[VARIABLE_P];
    const float *u = varying[VARIABLE_U];
    int j;
    vector tmp;
    for (j = numVertices; j > 0; j--, P += 3, dPdu += 3, size += sizeStep) {
        mulvf(tmp, dPdu, (*u++ - 0.5f) * size[0]);
        mulvf(dPdu, -size[0]);
        addvv(P, tmp);
    }
}

// CCurve::dice() lives in geometryDispatch.cpp (real body) /
// geometryDispatchStub.cpp (ribVector stub) -- see that file's header comment.

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	CCubicCurve
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CCubicCurve::CCubicCurve(CAttributes *a, CXform *x, CBase *b, float vmi, float vma, float gvmi, float gvma) : CCurve(a, x, b, vmi, vma, gvmi, gvma) {

    // Compute the bounding box
    const CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    const int vs = (variables->moving ? vertexSize * 2 : vertexSize);
    const float *vertex = base->vertex;
    const float *v0 = vertex;
    const float *v1 = v0 + vs;
    const float *v2 = v1 + vs;
    const float *v3 = v2 + vs;
    matrix geometryMatrix;

    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);

    mulmm(geometryMatrix, attributes->vBasis, invBezier);

    makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, NULL);

    if (variables->moving) {
        v0 += vertexSize;
        v1 += vertexSize;
        v2 += vertexSize;
        v3 += vertexSize;

        makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, NULL);
    }

    subvf(bmin, base->maxSize);
    addvf(bmax, base->maxSize);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	~CCubicCurve
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CCubicCurve::~CCubicCurve() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	sample
// Description			:	Sample the curves
// Return Value			:	-
// Comments				:
void CCubicCurve::sample(int start, int numVertices, float **varying, float ***locals, unsigned int &up) const {
    float *intr, *intrStart;
    const float *vBasis = attributes->vBasis;
    CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    const int vs = (variables->moving ? vertexSize * 2 : vertexSize);
    const float *v0;
    const float *v1;
    const float *v2;
    const float *v3;

    intr = intrStart = (float *)alloca(numVertices * vertexSize * sizeof(float));

    if ((variables->moving == FALSE) || (up & PARAMETER_BEGIN_SAMPLE)) {
        v0 = base->vertex;
        v1 = v0 + vs;
        v2 = v1 + vs;
        v3 = v2 + vs;
    }
    else {
        // Curves can not be raytraced, so we must be sampling at the beginning or the end
        assert(up & PARAMETER_END_SAMPLE);
        v0 = base->vertex + vertexSize;
        v1 = v0 + vs;
        v2 = v1 + vs;
        v3 = v2 + vs;
    }

    // We should start from beginning
    assert(start == 0);

    const float *v = varying[VARIABLE_V];
    for (int i = numVertices; i > 0; i--) {
        const float cv = *v++;
        float vb[4];
        float tmp[4];

        vb[3] = 1;
        vb[2] = cv;
        vb[1] = cv * cv;
        vb[0] = cv * vb[1];

        tmp[0] = vb[0] * vBasis[element(0, 0)] + vb[1] * vBasis[element(0, 1)] + vb[2] * vBasis[element(0, 2)] + vb[3] * vBasis[element(0, 3)];
        tmp[1] = vb[0] * vBasis[element(1, 0)] + vb[1] * vBasis[element(1, 1)] + vb[2] * vBasis[element(1, 2)] + vb[3] * vBasis[element(1, 3)];
        tmp[2] = vb[0] * vBasis[element(2, 0)] + vb[1] * vBasis[element(2, 1)] + vb[2] * vBasis[element(2, 2)] + vb[3] * vBasis[element(2, 3)];
        tmp[3] = vb[0] * vBasis[element(3, 0)] + vb[1] * vBasis[element(3, 1)] + vb[2] * vBasis[element(3, 2)] + vb[3] * vBasis[element(3, 3)];

        *intr++ = tmp[0] * v0[0] + tmp[1] * v1[0] + tmp[2] * v2[0] + tmp[3] * v3[0];
        *intr++ = tmp[0] * v0[1] + tmp[1] * v1[1] + tmp[2] * v2[1] + tmp[3] * v3[1];
        *intr++ = tmp[0] * v0[2] + tmp[1] * v1[2] + tmp[2] * v2[2] + tmp[3] * v3[2];

        for (int k = 3; k < vertexSize; k++) {
            *intr++ = tmp[0] * v0[k] + tmp[1] * v1[k] + tmp[2] * v2[k] + tmp[3] * v3[k];
        }
    }

    // Dispatch the variables
    variables->dispatch(intrStart, start, numVertices, varying, locals);

    float *dPdv = varying[VARIABLE_DPDV];
    float *dPdu = varying[VARIABLE_DPDU];
    const float *P = varying[VARIABLE_P];
    float *N = varying[VARIABLE_NG];

    v = varying[VARIABLE_V];

    for (int i = numVertices; i > 0; i--, P += 3, dPdu += 3, dPdv += 3, N += 3) {
        const float cv = *v++;
        float vb[4];
        float tmp[4];

        vb[3] = 0;
        vb[2] = 1;
        vb[1] = 2 * cv;
        vb[0] = 3 * cv * cv;

        tmp[0] = vb[0] * vBasis[element(0, 0)] + vb[1] * vBasis[element(0, 1)] + vb[2] * vBasis[element(0, 2)];
        tmp[1] = vb[0] * vBasis[element(1, 0)] + vb[1] * vBasis[element(1, 1)] + vb[2] * vBasis[element(1, 2)];
        tmp[2] = vb[0] * vBasis[element(2, 0)] + vb[1] * vBasis[element(2, 1)] + vb[2] * vBasis[element(2, 2)];
        tmp[3] = vb[0] * vBasis[element(3, 0)] + vb[1] * vBasis[element(3, 1)] + vb[2] * vBasis[element(3, 2)];

        dPdv[0] = tmp[0] * v0[0] + tmp[1] * v1[0] + tmp[2] * v2[0] + tmp[3] * v3[0];
        dPdv[1] = tmp[0] * v0[1] + tmp[1] * v1[1] + tmp[2] * v2[1] + tmp[3] * v3[1];
        dPdv[2] = tmp[0] * v0[2] + tmp[1] * v1[2] + tmp[2] * v2[2] + tmp[3] * v3[2];

        // Do we have a numerical problem?
        if (dotvv(dPdv, dPdv) < C_EPSILON) {

            // Perform a parametric search
            for (float step = 1e-5f; step < 0.1f; step *= 2) {
                int k;

                // On either side
                for (k = 0; k < 2; k++) {
                    const float tv = cv + (k == 0 ? step : -step);

                    if ((tv >= 0) && (tv <= 1)) {
                        vb[3] = 0;
                        vb[2] = 1;
                        vb[1] = 2 * tv;
                        vb[0] = 3 * tv * tv;

                        tmp[0] = vb[0] * vBasis[element(0, 0)] + vb[1] * vBasis[element(0, 1)] + vb[2] * vBasis[element(0, 2)];
                        tmp[1] = vb[0] * vBasis[element(1, 0)] + vb[1] * vBasis[element(1, 1)] + vb[2] * vBasis[element(1, 2)];
                        tmp[2] = vb[0] * vBasis[element(2, 0)] + vb[1] * vBasis[element(2, 1)] + vb[2] * vBasis[element(2, 2)];
                        tmp[3] = vb[0] * vBasis[element(3, 0)] + vb[1] * vBasis[element(3, 1)] + vb[2] * vBasis[element(3, 2)];

                        dPdv[0] = tmp[0] * v0[0] + tmp[1] * v1[0] + tmp[2] * v2[0] + tmp[3] * v3[0];
                        dPdv[1] = tmp[0] * v0[1] + tmp[1] * v1[1] + tmp[2] * v2[1] + tmp[3] * v3[1];
                        dPdv[2] = tmp[0] * v0[2] + tmp[1] * v1[2] + tmp[2] * v2[2] + tmp[3] * v3[2];

                        if (dotvv(dPdv, dPdv) > C_EPSILON)
                            break;
                    }
                }

                if (k < 2)
                    break;
            }
        }

        crossvv(dPdu, dPdv, P);
        crossvv(N, dPdv, dPdu);
        normalizevf(dPdu);
    }

    // Compute dPdtime
    if (up & PARAMETER_DPDTIME) {
        float *dest = varying[VARIABLE_DPDTIME];

        // Do we have motion?
        if (variables->moving) {
            const float *v = varying[VARIABLE_V];
            v0 = base->vertex;
            v1 = v0 + vs;
            v2 = v1 + vs;
            v3 = v2 + vs;

            for (int i = 0; i < numVertices; ++i, dest += 3) {
                const float cv = *v++;
                float vb[4];
                float tmp[4];

                vb[3] = 1;
                vb[2] = cv;
                vb[1] = cv * cv;
                vb[0] = cv * vb[1];

                tmp[0] = vb[0] * vBasis[element(0, 0)] + vb[1] * vBasis[element(0, 1)] + vb[2] * vBasis[element(0, 2)] + vb[3] * vBasis[element(0, 3)];
                tmp[1] = vb[0] * vBasis[element(1, 0)] + vb[1] * vBasis[element(1, 1)] + vb[2] * vBasis[element(1, 2)] + vb[3] * vBasis[element(1, 3)];
                tmp[2] = vb[0] * vBasis[element(2, 0)] + vb[1] * vBasis[element(2, 1)] + vb[2] * vBasis[element(2, 2)] + vb[3] * vBasis[element(2, 3)];
                tmp[3] = vb[0] * vBasis[element(3, 0)] + vb[1] * vBasis[element(3, 1)] + vb[2] * vBasis[element(3, 2)] + vb[3] * vBasis[element(3, 3)];

                // For each component
                for (int k = 0; k < 3; ++k) {
                    dest[k] = (tmp[0] * v0[vertexSize + k] + tmp[1] * v1[vertexSize + k] + tmp[2] * v2[vertexSize + k] + tmp[3] * v3[vertexSize + k]) - (tmp[0] * v0[k] + tmp[1] * v1[k] + tmp[2] * v2[k] + tmp[3] * v3[k]);
                }

                // Scale the dPdtime
                openrender::motion::toShutterRate(dest);
            }
        }
        else {
            // We have no motion, so dPdtime is {0,0,0}
            for (int i = 0; i < numVertices; ++i, dest += 3)
                initv(dest, 0, 0, 0);
        }
    }

    up &= ~(PARAMETER_P | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_DPDTIME | variables->parameters);
}

// CCubicCurve::splitToChildren() lives in geometryDispatch.cpp (real body) /
// geometryDispatchStub.cpp (ribVector stub) -- see that file's header comment.

///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurve
// Method				:	CLinearCurve
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CLinearCurve::CLinearCurve(CAttributes *a, CXform *x, CBase *b, float vmi, float vma, float gvmi, float gvma) : CCurve(a, x, b, vmi, vma, gvmi, gvma) {

    // Compute the bounding box
    const CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    const float *vertex = base->vertex;
    int i;

    if (variables->moving)
        i = 4;
    else
        i = 2;

    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);

    for (; i > 0; i--, vertex += vertexSize)
        addBox(bmin, bmax, vertex);

    subvf(bmin, base->maxSize);
    addvf(bmax, base->maxSize);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurve
// Method				:	~CLinearCurve
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CLinearCurve::~CLinearCurve() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurve
// Method				:	sample
// Description			:	Sample the curves
// Return Value			:	-
// Comments				:
void CLinearCurve::sample(int start [[maybe_unused]], int numVertices, float **varying, float ***locals, unsigned int &up) const {
    int j, k;
    float *intr, *intrStart;
    CVertexData *variables = base->variables;
    const int vertexSize = variables->vertexSize;
    const int vs = (variables->moving ? vertexSize * 2 : vertexSize);
    const int numSavedVertices = numVertices;
    const float *v0;
    const float *v1;

    intr = intrStart = (float *)alloca(numVertices * vertexSize * sizeof(float));

    if ((variables->moving == FALSE) || (up & PARAMETER_BEGIN_SAMPLE)) {
        v0 = base->vertex;
        v1 = v0 + vs;
    }
    else {
        v0 = base->vertex + vertexSize;
        v1 = v0 + vs;
    }

    assert(start == 0);

    const float *v = varying[VARIABLE_V];
    for (j = numVertices; j > 0; j--) {
        const float cv = *v++;

        *intr++ = (v0[0] * (1.0f - cv) + v1[0] * cv);
        *intr++ = (v0[1] * (1.0f - cv) + v1[1] * cv);
        *intr++ = (v0[2] * (1.0f - cv) + v1[2] * cv);

        for (k = 3; k < vertexSize; k++) {
            *intr++ = (v0[k] * (1.0f - cv) + v1[k] * cv);
        }
    }

    // Dispatch the variables
    variables->dispatch(intrStart, 0, numSavedVertices, varying, locals);

    // Compute the normal and derivatives
    float *dPdv = varying[VARIABLE_DPDV];
    float *dPdu = varying[VARIABLE_DPDU];
    const float *P = varying[VARIABLE_P];
    float *N = varying[VARIABLE_NG];

    for (j = numVertices; j > 0; j--, P += 3, dPdu += 3, dPdv += 3, N += 3) {
        subvv(dPdv, v1, v0);
        crossvv(dPdu, dPdv, P);
        crossvv(N, dPdv, dPdu);
        normalizevf(dPdu);
    }

    // Compute dPdtime
    if (up & PARAMETER_DPDTIME) {
        float *dest = varying[VARIABLE_DPDTIME];

        // Do we have motion?
        if (variables->moving) {
            const float *v = varying[VARIABLE_V];
            v0 = base->vertex;
            v1 = v0 + vs;

            // Compute the dPdtime
            for (int i = 0; i < numVertices; ++i, dest += 3) {
                const double cv = *v++;

                // For each component
                for (int k = 0; k < 3; ++k) {
                    dest[k] = (float)((v0[vertexSize + k] * (1.0 - cv) + v1[vertexSize + k] * cv) - (v0[k] * (1.0 - cv) + v1[k] * cv));
                }

                // Scale the dPdtime
                openrender::motion::toShutterRate(dest);
            }
        }
        else {
            // We have no motion, so dPdtime is {0,0,0}
            for (int i = 0; i < numVertices; ++i, dest += 3)
                initv(dest, 0, 0, 0);
        }
    }

    up &= ~(PARAMETER_P | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_DPDTIME | variables->parameters);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurve
// Method				:	split
// Description			:	Dice the curve group into smaller ones
// Return Value			:	-
// Comments				:
// CLinearCurve::splitToChildren() lives in geometryDispatch.cpp (real body) /
// geometryDispatchStub.cpp (ribVector stub) -- see that file's header comment.

///////////////////////////////////////////////////////////////////////
// Function				:	CCurveMesh
// Description			:	CCurveMesh
// Return Value			:	Ctor
// Comments				:	-
CCurveMesh::CCurveMesh(CAttributes *a, CXform *x, CPl *c, int d, int nv, int nc, int *nve, int w) : CObject(a, x) {
    int i, j;
    const float *P;

    atomicIncrement(stats.numGprims);

    // Attach to the PL
    pl = c;

    // Save the data
    numVertices = nv;
    numCurves = nc;
    degree = d;
    nverts = new int[numCurves];
    memcpy(nverts, nve, sizeof(int) * numCurves);
    wrap = w;

    // Extract the maximum width without touching the PL
    sizeVariable = NULL;
    maxSize = 0;
    for (i = 0; i < pl->numParameters; i++) {
        const CVariable *cVar = pl->parameters[i].variable;

        if ((cVar->entry == VARIABLE_WIDTH) || (cVar->entry == VARIABLE_CONSTANTWIDTH)) {
            const int np = pl->parameters[i].numItems;
            const float *vertex = pl->data0 + pl->parameters[i].index;

            assert(cVar->numFloats == 1);

            sizeVariable = cVar;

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
    }

    // Compute the bound
    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);

    if (degree == 1) {
        vector tmp;

        for (P = pl->data0, i = numVertices; i > 0; i--, P += 3) {
            mulmp(tmp, xform->from, P);
            addBox(bmin, bmax, tmp);
        }

        if (pl->data1 != NULL) {
            const float *from = (xform->next != NULL) ? xform->next->from : xform->from;
            for (P = pl->data1, i = numVertices; i > 0; i--, P += 3) {
                mulmp(tmp, from, P);
                addBox(bmin, bmax, tmp);
            }
        }
        else if (xform->next != NULL) {
            const float *from = xform->next->from;
            for (P = pl->data0, i = numVertices; i > 0; i--, P += 3) {
                mulmp(tmp, from, P);
                addBox(bmin, bmax, tmp);
            }
        }
    }
    else {
        int cVertex = 0;
        matrix geometryMatrix;

        assert(degree == 3);

        // Convert to Bezier Matrix
        // FIXME: The order of the multiplication may be wrong !!!
        mulmm(geometryMatrix, attributes->vBasis, invBezier);

        for (i = 0; i < numCurves; i++) {
            const int ncsegs = (wrap == FALSE ? (nverts[i] - 4) / attributes->vStep + 1 : nverts[i] / attributes->vStep);
            int j;

            for (j = 0; j < ncsegs; j++) {
                float *v0 = pl->data0 + (cVertex + (j * attributes->vStep + 0) % nverts[i]) * 3;
                float *v1 = pl->data0 + (cVertex + (j * attributes->vStep + 1) % nverts[i]) * 3;
                float *v2 = pl->data0 + (cVertex + (j * attributes->vStep + 2) % nverts[i]) * 3;
                float *v3 = pl->data0 + (cVertex + (j * attributes->vStep + 3) % nverts[i]) * 3;

                makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, xform);

                if (pl->data1 != NULL) {
                    v0 = pl->data1 + (cVertex + (j * attributes->vStep + 0) % nverts[i]) * 3;
                    v1 = pl->data1 + (cVertex + (j * attributes->vStep + 1) % nverts[i]) * 3;
                    v2 = pl->data1 + (cVertex + (j * attributes->vStep + 2) % nverts[i]) * 3;
                    v3 = pl->data1 + (cVertex + (j * attributes->vStep + 3) % nverts[i]) * 3;

                    if (xform->next != NULL) {
                        makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, xform->next);
                    }
                    else {
                        makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, xform);
                    }
                }
                else if (xform->next != NULL) {
                    makeCubicBound(bmin, bmax, v0, v1, v2, v3, geometryMatrix, xform->next);
                }
            }

            cVertex += nverts[i];
        }
    }

    // Expand the bounding box by the width of the curves
    if (sizeVariable == NULL)
        maxSize = 1;
    maxSize *= 0.5f * powf(fabsf(determinantm(xform->from)), 1.0f / 3.0f);
    addvf(bmax, maxSize);
    subvf(bmin, maxSize);

    // Make it a bound
    makeBound(bmin, bmax);

    // Create the sync mutex
    osCreateMutex(mutex);
}

///////////////////////////////////////////////////////////////////////
// Function				:	CCurveMesh
// Description			:	~CCurveMesh
// Return Value			:	Dtor
// Comments				:	-
CCurveMesh::~CCurveMesh() {
    atomicDecrement(stats.numGprims);

    delete pl;
    delete[] nverts;

    osDeleteMutex(mutex);
}

///////////////////////////////////////////////////////////////////////
// Function				:	CCurveMesh
// Description			:	instantiate
// Return Value			:	Clone the object
// Comments				:	-
void CCurveMesh::instantiate(CAttributes *a, CXform *x, IObjectSink *c) const {
    CXform *nx = new CXform(x);

    nx->concat(xform); // Concetenate the local xform

    if (a == NULL)
        a = attributes;

    c->addObject(new CCurveMesh(a, nx, pl->clone(a), degree, numVertices, numCurves, nverts, wrap));
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCurveMesh
// Method				:	intersect
// Description			:	Intersect with a ray
// Return Value			:	-
// Comments				:	Like CPolygonMesh: the first ray builds the curves, which intersect themselves (GitHub #195)
void CCurveMesh::intersect(IRayContext &context, CRay *) {

    if (children == NULL)
        create(context);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCurveMesh
// Method				:	dice
// Description			:	Dice the primitive
// Return Value			:	-
// Comments				:
void CCurveMesh::dice(IDicer &rasterizer) {

    if (children == NULL)
        create(rasterizer.rayContext());

    CObject::dice(rasterizer);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCurveMesh
// Method				:	dice
// Description			:	Dice the primitive
// Return Value			:	-
// Comments				:
void CCurveMesh::create(IRayContext &context) {

    osLock(mutex);
    if (children != NULL) {
        osUnlock(mutex);
        return;
    }

    int i, j;
    CVertexData *variables;
    int vertexSize;
    float *vertex;
    CObject *allChildren;

    memBegin(context.scratch());

    // Extract the vertices
    vertex = NULL;
    pl->transform(xform);                                                     // Transform the core
    pl->collect(vertexSize, vertex, CONTAINER_VERTEX, context.scratch()); // Obtain the vertex data

    // Multiply the curve width by the expansion in the coordinate system
    const float expansion = powf(fabsf(determinantm(xform->from)), 1.0f / 3.0f);
    {
        for (i = 0; i < pl->numParameters; i++) {
            const CVariable *cVar = pl->parameters[i].variable;

            if (cVar == sizeVariable) {
                const int np = pl->parameters[i].numItems;
                float *vertex = pl->data0 + pl->parameters[i].index;

                for (j = 0; j < np; j++)
                    vertex[j] *= expansion;

                if (pl->data1 != NULL) {
                    vertex = pl->data1 + pl->parameters[i].index;

                    for (j = 0; j < np; j++)
                        vertex[j] *= expansion;
                }

                break;
            }
        }
    }

    // Allocate the variables
    variables = pl->vertexData();
    allChildren = NULL;

    // Instanciate
    if (degree == 3) {
        float *baseVertex;
        int t = 0;
        int cVertex = 0;

        for (baseVertex = vertex, i = 0; i < numCurves; i++) {
            const int ncsegs = (wrap == FALSE ? (nverts[i] - 4) / attributes->vStep + 1 : nverts[i] / attributes->vStep);
            int j;
            const int nvars = ncsegs + 1 - wrap;

            for (j = 0; j < ncsegs; j++) {
                float *v0 = baseVertex + (cVertex + (j * attributes->vStep + 0) % nverts[i]) * vertexSize;
                float *v1 = baseVertex + (cVertex + (j * attributes->vStep + 1) % nverts[i]) * vertexSize;
                float *v2 = baseVertex + (cVertex + (j * attributes->vStep + 2) % nverts[i]) * vertexSize;
                float *v3 = baseVertex + (cVertex + (j * attributes->vStep + 3) % nverts[i]) * vertexSize;
                CParameter *parameters;
                CCurve *cCurve;
                CCurve::CBase *base = new CCurve::CBase;
                const float vmin = j / (float)ncsegs;
                const float vmax = (j + 1) / (float)ncsegs;

                parameters = pl->uniform(i, NULL);
                parameters = pl->varying(t + j, t + (j + 1) % nvars, parameters);

                variables->attach();
                base->maxSize = maxSize;
                base->variables = variables;
                base->sizeEntry = (sizeVariable != NULL) ? sizeVariable->entry : -1;
                base->defaultWidth = expansion;
                base->parameters = parameters;
                base->vertex = new float[vertexSize * 4];
                memcpy(base->vertex + 0 * vertexSize, v0, vertexSize * sizeof(float));
                memcpy(base->vertex + 1 * vertexSize, v1, vertexSize * sizeof(float));
                memcpy(base->vertex + 2 * vertexSize, v2, vertexSize * sizeof(float));
                memcpy(base->vertex + 3 * vertexSize, v3, vertexSize * sizeof(float));

                cCurve = new CCubicCurve(attributes, xform, base, 0, 1, vmin, vmax);
                cCurve->sibling = allChildren;
                allChildren = cCurve;
            }

            cVertex += nverts[i];
            t += nvars;
        }
    }
    if (degree == 1) {
        float *baseVertex;
        int t = 0;
        int cVertex = 0;

        for (baseVertex = vertex, i = 0; i < numCurves; i++) {
            const int ncsegs = (wrap == FALSE ? nverts[i] - 1 : nverts[i]);
            int j;
            const int nvars = nverts[i];

            for (j = 0; j < ncsegs; j++) {
                float *v0 = baseVertex + (cVertex + (j + 0) % nverts[i]) * vertexSize;
                float *v1 = baseVertex + (cVertex + (j + 1) % nverts[i]) * vertexSize;
                CParameter *parameters;
                CCurve *cCurve;
                CCurve::CBase *base = new CCurve::CBase;
                const float vmin = j / (float)ncsegs;
                const float vmax = (j + 1) / (float)ncsegs;

                parameters = pl->uniform(i, NULL);
                parameters = pl->varying(t + j, t + (j + 1) % nvars, parameters);

                variables->attach();
                base->maxSize = maxSize;
                base->variables = variables;
                base->sizeEntry = (sizeVariable != NULL) ? sizeVariable->entry : -1;
                base->defaultWidth = expansion;
                base->parameters = parameters;
                base->vertex = new float[vertexSize * 2];
                memcpy(base->vertex + 0 * vertexSize, v0, vertexSize * sizeof(float));
                memcpy(base->vertex + 1 * vertexSize, v1, vertexSize * sizeof(float));

                cCurve = new CLinearCurve(attributes, xform, base, 0, 1, vmin, vmax);
                cCurve->sibling = allChildren;
                allChildren = cCurve;
            }

            cVertex += nverts[i];
            t += nvars;
        }
    }

    memEnd(context.scratch());

    // Set the child objects
    setChildren(allChildren);

    osUnlock(mutex);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	CCurve::dice
// Description			:	Dice the curve group into smaller ones
// Return Value			:	-
// Comments				:
void CCurve::dice(IDicer &dicer) {
    // We can sample the object, so do so
    float **varying = dicer.rayContext().varyings();
    float *u = varying[VARIABLE_U];
    float *v = varying[VARIABLE_V];
    float *timev = varying[VARIABLE_TIME];

    // Compute the curve bounding box
    float *P = varying[VARIABLE_P];
    vector bmin, bmax;
    initv(bmin, C_INFINITY, C_INFINITY, C_INFINITY);
    initv(bmax, -C_INFINITY, -C_INFINITY, -C_INFINITY);
    int i;

    // Take care of the motion first
    if ((dicer.frame().flags & OPTIONS_FLAGS_MOTIONBLUR) && moving()) {

        // Sample 6 points on the curve

        // Top
        *v++ = vmin;
        *u++ = 0;
        *v++ = vmin;
        *u++ = 1;

        // Middle
        *v++ = (vmin + vmax) * 0.5f;
        *u++ = 0;
        *v++ = (vmin + vmax) * 0.5f;
        *u++ = 1;

        // Bottom
        *v++ = vmax;
        *u++ = 0;
        *v++ = vmax;
        *u++ = 1;

        // Compute the sample positions and corresponding normal vectors
        for (i = 0; i < 6; i++)
            timev[i] = 1;

        dicer.probe(this, 2, 3, SHADING_2D_GRID, PARAMETER_P | PARAMETER_END_SAMPLE);

        for (i = 0; i < 6; i++)
            addBox(bmin, bmax, P + i * 3);

        // The u,v from the end sample will not have changed

        u = varying[VARIABLE_U];
        v = varying[VARIABLE_V];
        timev = varying[VARIABLE_TIME];
    }

    // Sample 6 points on the curve

    // Top
    *v++ = vmin;
    *u++ = 0;
    *v++ = vmin;
    *u++ = 1;

    // Middle
    *v++ = (vmin + vmax) * 0.5f;
    *u++ = 0;
    *v++ = (vmin + vmax) * 0.5f;
    *u++ = 1;

    // Bottom
    *v++ = vmax;
    *u++ = 0;
    *v++ = vmax;
    *u++ = 1;

    // Time 0
    for (i = 0; i < 6; i++)
        timev[i] = 0;

    // Sample the curves
    dicer.probe(this, 2, 3, SHADING_2D_GRID, PARAMETER_P | PARAMETER_BEGIN_SAMPLE);

    // Add start sample bounds
    for (i = 0; i < 6; i++)
        addBox(bmin, bmax, P + i * 3);

    if (bmin[COMP_Z] < C_EPSILON) {
        if (bmax[COMP_Z] < dicer.frame().clipMin) {
            // The curve is behind the screen
        }
        else if (dicer.inFrustum(bmin, bmax) == FALSE) {
            // The curve is out of the viewing frustrum
        }
        else {
            // Split the curve into two pieces
            splitToChildren(dicer);
        }
    }
    else {

        // Estimate the dicing amount
        int udiv, vdiv;
        estimateDicing(P, 1, 2, udiv, vdiv, attributes->shadingRate, attributes->flags & ATTRIBUTES_FLAGS_NONRASTERORIENT_DICE);

        // Make sure we don't split along u
        if (vdiv == 1) {
            int maxUdiv = (dicer.frame().maxGridSize >> 1) - 1;
            if (maxUdiv < udiv) {
                udiv = maxUdiv;
            }
        }

        // Can we render this sucker ?
        if ((udiv + 1) * (vdiv + 1) > dicer.frame().maxGridSize) {
            splitToChildren(dicer);
        }
        else {
            dicer.drawGrid(this, udiv, vdiv, 0, 1, vmin, vmax, nullptr);
        }
    }
}


///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurve
// Method				:	splitToChildren
// Description			:	Split the curve into two children
// Return Value			:	-
// Comments				:
void CCubicCurve::splitToChildren(IDicer &dicer) {
    const float vmid = (vmin + vmax) * 0.5f;

    // Create the children
    CCubicCurve *c0 = new CCubicCurve(attributes, xform, base, vmin, vmid, gvmin, gvmax);
    CCubicCurve *c1 = new CCubicCurve(attributes, xform, base, vmid, vmax, gvmin, gvmax);

    // Insert the children
    dicer.drawObject(c0);
    dicer.drawObject(c1);
}


///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurve
// Method				:	splitToChildren
// Description			:	Split the curve into two children
// Return Value			:	-
// Comments				:
void CLinearCurve::splitToChildren(IDicer &dicer) {
    const float vmid = (vmin + vmax) * 0.5f;

    // Create the children
    CLinearCurve *c0 = new CLinearCurve(attributes, xform, base, vmin, vmid, gvmin, gvmax);
    CLinearCurve *c1 = new CLinearCurve(attributes, xform, base, vmid, vmax, gvmin, gvmax);

    // Insert the children
    dicer.drawObject(c0);
    dicer.drawObject(c1);
}
