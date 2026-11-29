/**
 * Project: openRender
 *
 * File: polygons.h
 *
 * Description:
 *   This file defines the interface for polygons.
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
//  File				:	polygons.h
//  Classes				:	CPolygonMesh
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef POLYGONS_H
#define POLYGONS_H

#include "common/global.h"
#include "object.h"
#include "patches.h"
#include "pl.h"

// Some forward declarations
class CPolygonTriangle;

///////////////////////////////////////////////////////////////////////
// Class				:	CPolygonMesh
// Description			:	Encapsulates a polygon mesh
// Comments				:
class CPolygonMesh : public CObject {
    public:
        void materialize(IRayContext &context) { if (children == NULL) create(context); } // Idempotent (spec 021)
        CPolygonMesh(CAttributes *, CXform *, CPl *, int, int *, int *, int *);
        ~CPolygonMesh();

        void intersect(IRayContext &, CRay *);
        void dice(IDicer &);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const;
        int moving() const { return pl->data1 != NULL; } // the vertices' motion keys (spec 054)

        // Spec 057: the mesh's triangles and quads, created as a ray hit creates them, report themselves
        void collectEmitters(IRayContext &, CEmitterCollector &);

        // Raw vertex/topology data for non-shading consumers (e.g. orender-wire's
        // wireframe extractor), which has no dicer to dice() through.
        void wireData(const float *&positions, int &npoly, const int *&nholes, const int *&nvertices, const int *&vertices) const {
            positions = pl->data0;
            npoly = this->npoly;
            nholes = this->nholes;
            nvertices = this->nvertices;
            vertices = this->vertices;
        }

    private:
        void create(IRayContext &);

        CPl *pl;
        int npoly, nloops, nverts;
        int *nholes, *nvertices, *vertices;

        unsigned int parameters;
        TMutex mutex;

        friend class CPolygonTriangle;
        friend class CPolygonQuad;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CPolygonTriangle
// Description			:	This class is used during the tesselation
//							Every polygon is first triangulated to obtain a
//							meaningful parameter space. Then individual triangles
//							(this class) is tesselated into microtriangles
// Comments				:
class CPolygonTriangle : public CSurface {
    public:
        CPolygonTriangle(CAttributes *, CXform *, CPolygonMesh *, int v0, int v1, int v2, int fv0, int fv1, int fv2, int uniform);
        ~CPolygonTriangle();

        void intersect(IRayContext &, CRay *);
        int countCrossings(IRayContext *, const float *, const float *) const;
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }
        void collectEmitters(IRayContext &, CEmitterCollector &); // Spec 057: the exact triangle sampler

        int moving() const { return mesh->pl->data1 != NULL; }
        void sample(int, int, float **, float ***, unsigned int &) const;
        void interpolate(int, float **, float ***) const;

        CPolygonMesh *mesh; // The mesh data
        int v0, v1, v2;     // The vertex indices
        int fv0, fv1, fv2;  // The facevarying indices
        int uniform;        // The uniform index
};

///////////////////////////////////////////////////////////////////////
// Class				:	CPolygonQuad
// Description			:	Holds a bilinear polygon
// Comments				:
class CPolygonQuad : public CSurface {
    public:
        CPolygonQuad(CAttributes *, CXform *, CPolygonMesh *, int v0, int v1, int v2, int v3, int fv0, int fv1, int fv2, int fv3, int uniform);
        ~CPolygonQuad();

        void intersect(IRayContext &, CRay *);
        int countCrossings(IRayContext *, const float *, const float *) const;
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }
        void collectEmitters(IRayContext &, CEmitterCollector &); // Spec 057: the exact quad sampler

        int moving() const { return mesh->pl->data1 != NULL; }
        void sample(int, int, float **, float ***, unsigned int &) const;
        void interpolate(int, float **, float ***) const;

        CPolygonMesh *mesh;     // The mesh data
        int v0, v1, v2, v3;     // The vertex indices
        int fv0, fv1, fv2, fv3; // The facevarying indices
        int uniform;            // The uniform index
};
#endif
