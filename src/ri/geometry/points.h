/**
 * Project: openRender
 *
 * File: points.h
 *
 * Description:
 *   This file defines the interface for points.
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
//  File				:	points.h
//  Classes				:	CPoints
//  Description			:	Points primitive
//
////////////////////////////////////////////////////////////////////////
#ifndef POINTS_H
#define POINTS_H

#include "common/global.h"
#include "pl.h"
#include "ray.h"
#include "common/refCounter.h"
#include "surface.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CPoints
// Description			:	Implements a points primitive
// Comments				:
class CPoints : public CSurface {

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CPointBase
        // Description			:	This class holds the memory for the points
        // Comments				:
        class CPointBase : public CRefCounter {
            public:
                CPointBase() : radius(NULL) { osCreateMutex(mutex); }
                ~CPointBase() {
                    variables->detach();
                    delete[] radius;
                    if (parameters != NULL)
                        delete parameters;
                    if (vertex != NULL)
                        delete vertex;
                    osDeleteMutex(mutex);
                }

                float *vertex;          // The vertex data for the points
                CParameter *parameters; // The parameters for the points
                CVertexData *variables; // The vertex data
                float maxSize;          // The maximum size of the point in camera space
                float *radius;          // Ray tracing (GitHub #195): the camera-space radius of each point at the two shutter keys, 2 per point (key 1 = key 0 when static); set by prep()
                TMutex mutex;           // Holds the synchronization object
        };

    public:
        CPoints(CAttributes *, CXform *, CPl *, int);
        CPoints(CAttributes *, CXform *, CPointBase *, int, const float **);
        ~CPoints();
        int honorsRegion() const { return FALSE; } // Encloses no volume (spec 021)

        // Object interface
        void intersect(IRayContext &, CRay *);
        void dice(IDicer &);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const;

        // Surface interface
        void sample(int, int, float **, float ***, unsigned int &) const;
        int moving() const { return (pl != NULL ? (pl->data1 != NULL) : base->variables->moving); }
        void interpolate(int, float **, float ***) const;
        void shade(IRayContext &, int, CRay **); // Shade ray hits: a ray-facing disc hit is shaded as a 0-D point (GitHub #195)

        // Raw vertex data for non-shading consumers (e.g. orender-wire's
        // wireframe extractor), which has no dicer to dice() through.
        // Only ever called on objects built via the CPl* constructor (the RIB-
        // level object-graph representation reached through instantiate()/
        // addObject()); the CPointBase* constructor below is prep()'s internal,
        // per-hider split representation and never flows through addObject().
        void wireData(const float *&positions, int &numPoints) const {
            assert(pl != NULL);
            positions = pl->data0;
            numPoints = this->numPoints;
        }

    private:
        void prep();
        void prepLocked();                    // prep() with base->mutex held
        void buildHitLeaves(IRayContext &);      // Build the ray-tracing leaves (kPointsPerLeaf points each) as children, once
        void sampleHits(int, float **, float ***, unsigned int &) const;

        // A ray-tracing leaf: a few points that a ray tests as discs facing it (GitHub #195); its u is the point's index in `points`
        bool hitLeaf;

        int numPoints; // The number of points
        CPl *pl;       // The parameter list

        // The variables below will only be ready after prep() is called

        const float **points; // Entry points to points

        CPointBase *base; // The point base
};

#endif
