/**
 * Project: openRender
 *
 * File: curves.h
 *
 * Description:
 *   This file defines the interface for curves.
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
//  File				:	curves.h
//  Classes				:	CCurve
//  Description			:	Curve primitive
//
////////////////////////////////////////////////////////////////////////
#ifndef CURVES_H
#define CURVES_H

#include "common/global.h"
#include "object.h"
#include "pl.h"

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurves
// Description			:	Implements a curve primitive
// Comments				:
class CCurve : public CSurface {
    public:
        ///////////////////////////////////////////////////////////////////////
        // Class				:	CBase
        // Description			:	This class holds the data about a single curve
        // Comments				:
        class CBase : public CRefCounter {
            public:
                CBase() {
                }

                ~CBase() {
                    delete[] vertex;
                    variables->detach();
                    if (parameters != NULL)
                        delete parameters;
                }

                int sizeEntry;          // The size variable entry (-1: neither width nor constantwidth was given)
                float defaultWidth;     // The width used when sizeEntry is -1 (RISpec 3.2: 1 in object space)
                float maxSize;          // The maximum size of the curve
                CVertexData *variables; // The variables for the curve
                CParameter *parameters; // Da parameters
                float *vertex;          // Da vertex data
        };

    public:
        CCurve(CAttributes *, CXform *, CBase *, float, float, float, float);
        ~CCurve();
        int honorsRegion() const { return FALSE; } // Encloses no volume (spec 021)

        // Object interface
        void dice(IDicer &);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }

        // Surface interface
        int moving() const { return base->variables->moving; }
        void interpolate(int, float **, float ***) const;

    protected:
        virtual void splitToChildren(IDicer &) = 0;

        CBase *base;
        float vmin, vmax;   // The parametric range of the curves
        float gvmin, gvmax; // The global vmin/vmax
};

///////////////////////////////////////////////////////////////////////
// Class				:	CCubicCurves
// Description			:	Implements a curve primitive
// Comments				:
class CCubicCurve : public CCurve {
    public:
        CCubicCurve(CAttributes *, CXform *, CBase *, float, float, float, float);
        ~CCubicCurve();

        // Surface interface
        void sample(int, int, float **, float ***, unsigned int &) const;

    protected:
        void splitToChildren(IDicer &);
};

///////////////////////////////////////////////////////////////////////
// Class				:	CLinearCurves
// Description			:	Implements a linear primitive
// Comments				:
class CLinearCurve : public CCurve {
    public:
        CLinearCurve(CAttributes *, CXform *, CBase *, float, float, float, float);
        ~CLinearCurve();

        // Surface interface
        void sample(int, int, float **, float ***, unsigned int &) const;

    protected:
        void splitToChildren(IDicer &);
};

///////////////////////////////////////////////////////////////////////
// Class				:	CCurvesMesh
// Description			:	Encapsulates a curves mesh
// Comments				:
class CCurveMesh : public CObject {
    public:
        CCurveMesh(CAttributes *, CXform *, CPl *, int, int, int, int *, int);
        ~CCurveMesh();
        int honorsRegion() const { return FALSE; } // Encloses no volume (spec 021)

        // Object interface
        void intersect(IRayContext &, CRay *);
        void dice(IDicer &rasterizer);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const;
        int moving() const { return pl->data1 != NULL; } // the vertices' motion keys (spec 054)

        // Raw vertex/topology data for non-shading consumers (e.g. orender-wire's
        // wireframe extractor), which has no dicer to dice() through.
        void wireData(const float *&positions, int &numCurves, const int *&nverts, int &wrap) const {
            positions = pl->data0;
            numCurves = this->numCurves;
            nverts = this->nverts;
            wrap = this->wrap;
        }

    private:
        void create(IRayContext &context);

        CPl *pl;
        int numVertices;
        int numCurves;
        int *nverts;
        int degree, wrap;
        TMutex mutex;

        const CVariable *sizeVariable;
        float maxSize;
};

#endif
