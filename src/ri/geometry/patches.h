/**
 * Project: openRender
 *
 * File: patches.h
 *
 * Description:
 *   This file defines the interface for patches.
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
//  File				:	patches.h
//  Classes				:	CPointDB
//							CBilinearPatchMesh
//							CBicubicPatchMesh
//  Description			:	Some geometry classes
//
////////////////////////////////////////////////////////////////////////
#ifndef PATCHES_H
#define PATCHES_H

#include "attributes.h" // ETrimSense
#include "common/global.h"
#include "common/memory.h"
#include "object.h"
#include "pl.h"
#include "surface.h"

class CTrimTest; // Forward declaration; full definition below (after CPatchMesh)

///////////////////////////////////////////////////////////////////////
// Class				:	CBilinearPatch
// Description			:	Encapsulates a bilinear patch
// Comments				:
class CBilinearPatch : public CSurface {
    public:
        CBilinearPatch(CAttributes *, CXform *, CVertexData *, CParameter *, float, float, float, float, float *);
        ~CBilinearPatch();
        int countCrossings(IRayContext *, const float *, const float *) const; // Spec 021

        // CObject interface
        void intersect(IRayContext &, CRay *);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }

        // CSurface interface
        int moving() const { return variables->moving; }
        void sample(int, int, float **, float ***, unsigned int &) const;
        void interpolate(int, float **, float ***) const;

        // Spec 054 (GitHub #224): the analytic intersection reports the patch mesh's global parameter (u * uMult + uOrg), sample() reads the patch's local one
        void hitParameters(const CRay &, float &, float &) const;

        // Spec 057 phase 10: the exact quad sampler when the four corners are planar (and the patch claims no trim), else the tessellated table
        void collectEmitters(IRayContext &, CEmitterCollector &out);

    private:
        CVertexData *variables;         // The variables for the patch
        CParameter *parameters;         // The parameters for the patch
        float *vertex;                  // The vertex data
        float uMult, vMult, uOrg, vOrg; // The parametric range of the patch
};

///////////////////////////////////////////////////////////////////////
// Class				:	CBicubicPatch
// Description			:	Encapsulates a bicubic patch
// Comments				:
class CBicubicPatch : public CSurface {
    public:
        CBicubicPatch(CAttributes *, CXform *, CVertexData *, CParameter *, float, float, float, float, float *, const float *uBasis = NULL, const float *vBasis = NULL);
        ~CBicubicPatch();
        int countCrossings(IRayContext *, const float *, const float *) const; // Spec 021

        // CObject interface
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }

        // CSurface interface
        int moving() const { return variables->moving; }
        void sample(int, int, float **, float ***, unsigned int &) const;
        void interpolate(int, float **, float ***) const;

        // Spec 057: a bicubic patch reports itself (the leaf a regular subdivision face becomes, and a RiPatch bicubic mesh's patch:
        // CPatchMesh reports its children), at the default K: one table per subdivision face is the cost that decides it
        void collectEmitters(IRayContext &, CEmitterCollector &out) { collectTessellatedEmitter(out); }

    private:
        void computeVertexData(float *, const float *, int, const float *, const float *);

        CVertexData *variables;         // Variables for the patch
        CParameter *parameters;         // Parameters for the patch
        float *vertex;                  // The vertex data
        float uOrg, vOrg, uMult, vMult; // The parametric range of the patch
};

///////////////////////////////////////////////////////////////////////
// Class				:	CNURBSPatch
// Description			:	Encapsulates a NURBS patch
// Comments				:
class CNURBSPatch : public CSurface {
    public:
        CNURBSPatch(CAttributes *, CXform *, CVertexData *, CParameter *, int, int, float *, float *, float *, CTrimTest * = NULL);
        ~CNURBSPatch();
        int countCrossings(IRayContext *, const float *, const float *) const; // Spec 021

        // CObject interface
        void instantiate(CAttributes *, CXform *, IObjectSink *) const { assert(FALSE); }

        // CSurface interface
        int moving() const { return variables->moving; }
        void sample(int, int, float **, float ***, unsigned int &) const;
        void interpolate(int, float **, float ***) const;

        int getDicingStats(int depth, int &minDivU, int &minDivV) const {
            int uOrderValue = uOrder - 1 - depth;
            if (1 > uOrderValue) {
                minDivU = 1;
            }
            else {
                minDivU = uOrderValue;
            }
            int vOrderValue = vOrder - 1 - depth;
            if (1 > vOrderValue) {
                minDivV = 1;
            }
            else {
                minDivV = vOrderValue;
            }
            return 0;
        }

        bool trimAccepts(float u, float v) const;
        bool hasTrim() const { return trimTest != NULL; }

        // Spec 057 phase 10: the trim-aware tessellated table (areaSampling.h), K = kQuadricTessellationK
        void collectEmitters(IRayContext &, CEmitterCollector &out);

    private:
        void precompBasisCoefficients(double *, unsigned int, unsigned int, unsigned int, const float *);
        void precomputeVertexData(double *, const double *, const double *, float *, int);

        CVertexData *variables;         // The variable data
        CParameter *parameters;         // The parameters for this patch
        double *vertex;                 // The vertex data
        int uOrder, vOrder;             // The order of the patch
        float uOrg, vOrg, uMult, vMult; // The parametric range of the patch
        CTrimTest *trimTest;            // Shared trim classification (refcounted, see CTrimTest); NULL if untrimmed
};

///////////////////////////////////////////////////////////////////////
// Class				:	CPatchMesh
// Description			:	Encapsulates a patch mesh
// Comments				:
class CPatchMesh : public CObject {
    public:
        void materialize(IRayContext &context) { if (children == NULL) create(context); } // Idempotent (spec 021)
        CPatchMesh(CAttributes *, CXform *, CPl *, int, int, int, int, int);
        // Spec 057 phase 10: create the patches as intersect() does (idempotent), then let each report itself
        void collectEmitters(IRayContext &context, CEmitterCollector &out) {
            materialize(context);
            collectChildEmitters(context, out);
        }
        ~CPatchMesh();

        // CObject interface
        void intersect(IRayContext &, CRay *);
        void dice(IDicer &rasterizer);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const;
        int moving() const { return pl->data1 != NULL; } // the vertices' motion keys (spec 054)

        // Raw control-cage data for non-shading consumers (e.g. orender-wire's
        // wireframe extractor), which has no dicer to dice() through.
        void wireData(const float *&positions, int &nu, int &nv) const {
            positions = pl->data0;
            nu = uVertices;
            nv = vVertices;
        }

    private:
        void create(IRayContext &context);

        CPl *pl;
        int degree;
        int uVertices, vVertices, uWrap, vWrap;
        TMutex mutex;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTrimPolyline
// Description			:	A single trim loop, flattened once to a closed
//							polyline in (u,v) parameter space.
// Comments				:
class CTrimPolyline {
    public:
        CTrimPolyline() : numVertices(0), uv(NULL) {}
        ~CTrimPolyline() { delete[] uv; }

        int numVertices;
        float *uv; // Flattened (u,v) pairs, uv[2 * numVertices]
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTrimTest
// Description			:	Hider-agnostic (u,v) inside/outside classification
//							built once per CNURBSPatchMesh from its pending
//							RiTrimCurve state, and consulted identically by
//							every tessellation/sampling code path.
// Comments				:	CRefCounter-based: the owning mesh and every
//							per-span CNURBSPatch that references it each hold
//							an attach(), since diced spans can outlive the
//							mesh once dispatched to worker threads.
class CTrimTest : public CRefCounter {
    public:
        CTrimTest() : numLoops(0), loopPolylines(NULL), sense(TS_INSIDE) {}
        ~CTrimTest() { delete[] loopPolylines; }

        int numLoops;
        CTrimPolyline *loopPolylines; // One flattened polyline per surviving (non-rejected) trim loop
        ETrimSense sense;             // Snapshot of CAttributes::trimSense at mesh-construction time
};

// Flattens a single Trim Loop's connected curves into one closed (u,v)
// polyline, amortized once per loop (FR-018). Assumes the loop has already
// passed weight/closure validation (see CNURBSPatchMesh::create()).
void trimFlattenLoop(const CTrimLoop &loop, CTrimPolyline &polyline);

// Classifies a sampled (u,v) point against a built Shared Trim Test using an
// O(polyline edges) odd-crossing-count test per loop, composed across every
// loop and combined with the test's trim sense (FR-005, FR-006). Returns
// true if the point should be retained (kept) in the diced/tessellated
// surface; false if it should be excluded.
bool trimClassifyPoint(const CTrimTest &test, float u, float v);

///////////////////////////////////////////////////////////////////////
// Class				:	CNURBSPatchMesh
// Description			:	Encapsulates a NURBS patch mesh
// Comments				:
class CNURBSPatchMesh : public CObject {
    public:
        void materialize(IRayContext &context) { if (children == NULL) create(context); } // Idempotent (spec 021)
        // Spec 057 phase 10: as CPatchMesh
        void collectEmitters(IRayContext &context, CEmitterCollector &out) {
            materialize(context);
            collectChildEmitters(context, out);
        }
        // The trailing CTrimTest*/eagerBuildTrim pair exists solely for
        // instantiate()'s use: it passes the template mesh's own already-
        // decided trimTest (attach()'d verbatim, even if NULL) with
        // eagerBuildTrim=FALSE, so a clone never re-derives trim state from
        // the ObjectInstance call-site's ambient CAttributes. The normal
        // RiNuPatchV definition path uses the defaults, eagerly consuming
        // whatever RiTrimCurve loops are pending on the given CAttributes.
        CNURBSPatchMesh(CAttributes *, CXform *, CPl *, int, int, int, int, float *, float *, CTrimTest * = NULL, int = TRUE);
        ~CNURBSPatchMesh();

        // CObject interface
        void intersect(IRayContext &, CRay *);
        void dice(IDicer &rasterizer);
        void instantiate(CAttributes *, CXform *, IObjectSink *) const;
        int moving() const { return pl->data1 != NULL; } // the vertices' motion keys (spec 054)

        // Raw control-cage data for non-shading consumers (e.g. orender-wire's
        // wireframe extractor), which has no dicer to dice() through.
        void wireData(const float *&positions, int &nu, int &nv) const {
            positions = pl->data0;
            nu = uVertices;
            nv = vVertices;
        }

    private:
        void create(IRayContext &context);

        CPl *pl;
        int uVertices, vVertices, uOrder, vOrder;
        float *uKnots, *vKnots;
        TMutex mutex;

        CTrimTest *trimTest; // Shared trim classification for this mesh (nullptr if no TrimCurve was set)
};

#endif
