/**
 * Project: openRender
 *
 * File: implicitSurface.cpp
 *
 * Description:
 *   This file implements the functionality for implicitSurface.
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
//  File				:	implicitSurface.cpp
//  Classes				:	CImplicit
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <cmath>
#include <math.h>

#include "common/diagnostics.h"
#include "implicitSurface.h"
#include "motion.h"
#include "objectMisc.h"
#include "common/stats.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	CImplicit
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CImplicit::CImplicit(CAttributes *a, CXform *x, int frame, CImplicitModule *loaded, const char *name, float ss, float sf) : CSurface(a, x) {
    module = loaded; // the caller acquired it and reported a failure to load or resolve (NULL)
    data = NULL;

    if (module != NULL) {
        data = module->init(frame, bmin, bmax);

        if (data != NULL) {
            xform->transformBound(bmin, bmax);
            stepSize = ss;
        }
        else {
            error(CODE_BADFILE, "Implicit \"%s\" failed to initialize\n", name);
            module->detach();
            module = NULL;
        }
    }

    scaleFactor = (float)pow((double)fabs(determinantm(xform->from)), 1 / 3.0) * sf * (float)0.5;

    atomicIncrement(stats.numGprims);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	~CImplicit
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CImplicit::~CImplicit() {
    atomicDecrement(stats.numGprims);

    if (module != NULL) {
        module->tini(data);
        module->detach(); // the last reference unloads the module
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	intersect
// Description			:	Intersect the surface with the ray
// Return Value			:	-
// Comments				:
void CImplicit::intersect(IRayContext &, CRay *ray) {
    float tmin, tmax;
    vector lastP, P;
    float lastF, F;
    vector lastdF, dF;

    double lastT, t, dt;

    // Do the freaking ray martching
    if (!(ray->flags & attributes->flags))
        return;

    if (attributes->flags & ATTRIBUTES_FLAGS_LOD) {
        const float importance = attributes->lodImportance;
        if (importance >= 0) {
            if (ray->jimp > importance)
                return;
        }
        else {
            if ((1 - ray->jimp) >= -importance)
                return;
        }
    }

    if (module == NULL)
        return;

    if (dotvv(ray->dir, ray->dir) < 0)
        return;

    tmin = ray->tmin;
    tmax = ray->t;

    // Find an intersection if any
    if (intersectBox(bmin, bmax, ray->from, ray->dir, ray->invDir, tmin, tmax)) {
        lastT = tmin;
        lastP[0] = (float)(ray->from[0] + ray->dir[0] * lastT);
        lastP[1] = (float)(ray->from[1] + ray->dir[1] * lastT);
        lastP[2] = (float)(ray->from[2] + ray->dir[2] * lastT);
        lastF = module->eval(lastdF, data, lastP, openrender::motion::pluginTime(*ray));

        dt = (float)fabs(lastF) * scaleFactor;

    martchLoop:;
        t = lastT + dt;
        if (t > tmax)
            return;

        P[0] = (float)(ray->from[0] + ray->dir[0] * t);
        P[1] = (float)(ray->from[1] + ray->dir[1] * t);
        P[2] = (float)(ray->from[2] + ray->dir[2] * t);
        assert(dotvv(P, P) >= 0);
        F = module->eval(dF, data, P, openrender::motion::pluginTime(*ray));

        if ((lastF * F < 0) && (dt > C_EPSILON)) { // Did we step through the object ?
            dt *= 0.5f;

            goto martchLoop;
        }
        else if (dt > C_EPSILON) { // Are we still going ?
            dt = absf(F) * scaleFactor;

            movvv(lastP, P);
            movvv(lastdF, dF);
            lastT = t;
            lastF = F;

            goto martchLoop;
        }
        else {
            // We found an intersection
            ray->object = this;
            if (module->evalNormal != NULL)
                module->evalNormal(dF, data, P, openrender::motion::pluginTime(*ray));
            mulmn(ray->N, xform->to, dF);
            ray->t = (float)t;
            return;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	sample
// Description			:	Sample the surface
// Return Value			:	-
// Comments				:
void CImplicit::sample(int start, int count, float **varying, float ***, unsigned int &up) const {
    // shade() wrote the hit points' P, Ng and a tangent frame (dPdu, dPdv). The 2-D path then asks for the two offset points of each
    // hit, at (u + du, v) and (u, v + dv): numReal = start, hit i's pair is at start + 2i and start + 2i + 1
    up &= ~(PARAMETER_P | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV);
    if (start == 0)
        return;

    float *P = varying[VARIABLE_P];
    float *Ng = varying[VARIABLE_NG];
    float *dPdu = varying[VARIABLE_DPDU];
    float *dPdv = varying[VARIABLE_DPDV];
    const float *u = varying[VARIABLE_U];
    const float *v = varying[VARIABLE_V];

    for (int k = start; k < start + count; k++) {
        const int i = (k - start) / 2;
        const float du = u[k] - u[i];
        const float dv = v[k] - v[i];

        for (int c = 0; c < 3; c++) {
            P[3 * k + c] = P[3 * i + c] + dPdu[3 * i + c] * du + dPdv[3 * i + c] * dv;
            Ng[3 * k + c] = Ng[3 * i + c];
            dPdu[3 * k + c] = dPdu[3 * i + c];
            dPdv[3 * k + c] = dPdv[3 * i + c];
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	interpolate
// Description			:	Interpolate the surface
// Return Value			:	-
// Comments				:
void CImplicit::interpolate(int, float **, float ***) const {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	dice
// Description			:	Dice the surface for scan-line rendering
// Return Value			:	-
// Comments				:
void CImplicit::dice(IDicer &) {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	instantiate
// Description			:	Create a copy
// Return Value			:	-
// Comments				:
void CImplicit::instantiate(CAttributes *, CXform *, IObjectSink *) const {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CImplicit
// Method				:	shade
// Description			:	Shade the surface
// Return Value			:	-
// Comments				:
void CImplicit::shade(IRayContext &context, int numRays, CRay **rays) {
    float **varying = context.varyings();
    float *P = varying[VARIABLE_P];
    float *N = varying[VARIABLE_NG];
    float *I = varying[VARIABLE_I];
    float *u = varying[VARIABLE_U];
    float *v = varying[VARIABLE_V];
    float *time = varying[VARIABLE_TIME];
    float *du = varying[VARIABLE_DU];
    float *dPdu = varying[VARIABLE_DPDU];
    float *dPdv = varying[VARIABLE_DPDV];
    int i;

    // The module returns a distance and a gradient, so a hit has no global parametrisation (RISpec 3.2 section 5: an implicit
    // surface has a locally defined one): u and v are 0, as are s and t after them (GitHub #119). The gradient is an exact surface
    // normal, so the hit gets a local orthonormal tangent frame (dPdu, dPdv), scaled by the object's bound extent so that the 2-D path's
    // clamp of du at 1 binds when the ray's footprint reaches the size of the object, as it does at the size of a patch. The 2-D path
    // takes du, dv, Du(), Dv(), area() from that frame and the ray's footprint, and the hit modes apply as to any 2-D hit.
    // The field itself is still evaluated in camera space (GitHub #144).
    float extent = fmaxf(bmax[0] - bmin[0], fmaxf(bmax[1] - bmin[1], bmax[2] - bmin[2]));
    if (!(extent > 0) || !std::isfinite(extent))
        extent = 1;

    for (i = numRays; i > 0; i--) {
        const CRay *cRay = *rays++;
        vector n, axis, t1, t2;

        P[0] = cRay->from[0] + cRay->dir[0] * cRay->t;
        P[1] = cRay->from[1] + cRay->dir[1] * cRay->t;
        P[2] = cRay->from[2] + cRay->dir[2] * cRay->t;
        movvv(N, cRay->N);
        subvv(I, P, cRay->from);

        *u++ = 0;
        *v++ = 0;
        *time++ = cRay->time;
        *du++ = cRay->da * cRay->t + cRay->db; // The ray differential

        // t1 x t2 = n, from the world axis the normal is least aligned with
        movvv(n, cRay->N);
        normalizev(n);
        initv(axis, 0, 0, 0);
        {
            const float ax = fabsf(n[0]), ay = fabsf(n[1]), az = fabsf(n[2]);
            axis[(ax <= ay && ax <= az) ? 0 : (ay <= az) ? 1 : 2] = 1;
        }
        crossvv(t1, n, axis);
        normalizev(t1);
        crossvv(t2, n, t1);
        mulvf(dPdu, t1, extent);
        mulvf(dPdv, t2, extent);

        P += 3;
        N += 3;
        I += 3;
        dPdu += 3;
        dPdv += 3;
    }

    if (xform->flip) {
        float *N = varying[VARIABLE_NG];
        float *dPdv = varying[VARIABLE_DPDV];

        for (i = numRays; i > 0; i--) {
            mulvf(N, -1);
            mulvf(dPdv, -1); // dPdu x dPdv stays Ng
            N += 3;
            dPdv += 3;
        }
    }

    context.shade(this, numRays, 1, SHADING_2D, 0);
}
