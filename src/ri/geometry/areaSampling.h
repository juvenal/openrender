/**
 * Project: openRender
 *
 * File: areaSampling.h
 *
 * Description:
 *   Spec 057 (area-light geometry), FR-006 to FR-009: area sampling of a leaf, in Geometry. A leaf's CAreaTable draws a
 *   point uniformly by area as a pure function of two numbers (no state, no allocation, no random()); an emitter set
 *   (emitterRegistry.h) chooses the leaf by area and then asks its table.
 *
 *   Three samplers, all built from camera-space geometry at shutter open:
 *     - the exact triangle (the polygon mesh's triangle, PolygonTriangle map: the point's (u,v) are the triangle's own
 *       parametrization, P = v0 (1-u) + v1 u v + v2 u (1-v));
 *     - the exact planar quad (BilinearQuad map): two triangles chosen by area, the drawn point mapped back to the face's
 *       (u,v) by inverse bilinear. A quad that is not planar, or whose diagonal split is not convex, falls back to the
 *       tessellated table;
 *     - the tessellated table (Affine map): K x K cells of the surface (K = kAreaTessellationK), each two flat triangles,
 *       areas from the true surface evaluation. The drawn point is placed in a cell's triangle and its (u,v) are interpolated
 *       affinely across the cell; P and Ng are then the TRUE surface's at that (u,v) (CSurface::samplePoint), so the point lies
 *       on the surface the ray path sees. The density is 1 / (the tessellated area): it carries the O(K^-2) bias of
 *       research R3.
 *   Ng is the unit geometric normal oriented as dPdu x dPdv (Orientation is applied by the caller, as for shading).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef AREASAMPLING_H
#define AREASAMPLING_H

#include <cstddef>
#include <vector>

#include "object.h"

// Cells per side of a tessellated table (subdivision limit patches, non-planar quads, the free-form patches)
inline constexpr int kAreaTessellationK = 8;

// Cells per side of the table of a quadric with no analytic sampler (paraboloid, hyperboloid, torus, and any quadric under a transform that
// is not a rigid motion with a uniform scale). Measured on the torus (major radius 2, minor 0.5): the flat-triangle table loses 8.6 % of the
// area at K = 8, 2.2 % at K = 16 and about 1.4 % at K = 20 (the loss goes as K^-2; the (2 pi / K)^2 / 24 per direction estimate of research R3
// was too low for a doubly curved surface)
inline constexpr int kQuadricTessellationK = 20;

///////////////////////////////////////////////////////////////////////
// Class				:	CAreaSample
// Description			:	One draw: a point of a leaf and the density of drawing it
// Comments				:	pdfA = 1 / (the light's total emitter area), or 0 with leaf == nullptr when the light has no area
struct CAreaSample {
        const CSurface *leaf = nullptr; // the leaf the point belongs to; (u, v) are its own parametric coordinates
        float u = 0, v = 0;
        float P[3] = {0, 0, 0};  // camera space, shutter open
        float Ng[3] = {0, 0, 0}; // unit, oriented as dPdu x dPdv
        float pdfA = 0;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CAreaHit
// Description			:	The nearest point of a light's emitters along a ray (spec 042, M2: CEmitterSet::intersect)
// Comments				:	The fields of CAreaSample, for the same surfaces and the same tables: P and Ng are the true surface's where
//							the table's sample() takes them from the true surface, the flat face's where it takes them from the face.
//							t is along the ray's direction as given (not normalised).
struct CAreaHit {
        const CSurface *leaf = nullptr;
        float u = 0, v = 0;
        float P[3] = {0, 0, 0};
        float Ng[3] = {0, 0, 0};
        float t = 0;
};

// Affine, PolygonTriangle and BilinearQuad draw from flat faces; Sphere, Disk, Cylinder and Cone are the analytic samplers of a quadric
// (spec 057 phase 7): an equal-area map from the two numbers to the surface's own (u, v), and P and Ng evaluated on the true surface
enum class EAreaMap { Affine, PolygonTriangle, BilinearQuad, Sphere, Disk, Cylinder, Cone };

// One flat triangle of a table
struct CAreaFace {
        double P[3][3] = {{0}};
        float uv[3][2] = {{0}}; // the corners' parametric coordinates (Affine map)
        double area = 0;
        double normal[3] = {0, 0, 0}; // unit, oriented as dPdu x dPdv; zero for a face of no area
        float anchor[2] = {0, 0};     // a TRIMMED surface's table: a (u, v) the surface's trim accepts, inside this face (the draw's last resort)
};

// A trimmed surface (CSurface::hasTrim(): a NURBS patch with trim loops) gets a trim-aware tessellated table (spec 057 phase 10, validation.md
// section 28). Per face (a cell's triangle) the table probes the trim at an 8 x 8 lattice of the cell (the points (k + 0.5) / 8 of the cell,
// the lattice's diagonal points belonging to both triangles) and weighs the face by its area times its accepted fraction f; a face with f below
// 1/8 is dropped. A draw picks the face by weight and a point in it, and ALWAYS tests the point with the surface's own trimAccepts(u, v): a
// rejected point is replaced by the next of at most kAreaTrimCandidates points of the same face, each a pure hash of the draw's two numbers and
// the candidate's number (no stream, no state: the same on every thread); when every candidate is rejected the face's anchor is emitted.
inline constexpr int kAreaTrimProbes = 8;      // probes per side of a cell
inline constexpr int kAreaTrimCandidates = 64; // candidates per draw in one face
inline constexpr double kAreaTrimFloor = 0.125; // a face with an accepted fraction below this is dropped

///////////////////////////////////////////////////////////////////////
// Class				:	CAreaTable
// Description			:	A leaf's own area table: its flat triangles, their cumulative areas and the map from a drawn point
//							to the leaf's (u, v)
// Comments				:	Built once (resolution), read-only afterwards
class CAreaTable {
    public:
        EAreaMap map = EAreaMap::Affine;
        const CSurface *surface = nullptr; // non-null: P and Ng are evaluated on this surface at the drawn (u, v)
        double quad[4][3] = {{0}};         // BilinearQuad: the corners A (u0 v0), B (u1 v0), D (u0 v1), C (u1 v1), in that order
        std::vector<CAreaFace> faces;
        std::vector<double> cdf; // cumulative face areas, normalized, cdf.back() == 1; empty when area == 0
        double area = 0;
        double vRange[2] = {0, 0}; // Sphere: the latitude limits vmin, vmax (radians) the map inverts; no faces, no cdf for the analytic kinds

        // Sums the faces' areas and builds the cdf
        void finalize();

        // A point uniformly by area from (u1, u2) in [0, 1): u1 chooses the face in the cdf and is rescaled in double.
        // Fills leaf-local fields (u, v, P, Ng) of `out`; FALSE (and out untouched) when the table has no area.
        bool draw(double u1, double u2, CAreaSample &out) const;

        // The leaf-local (u, v) of the point with barycentric weights (w0, w1, w2) in `face`: the same expressions draw() uses for the point it places there
        void faceUV(const CAreaFace &face, double w0, double w1, double w2, double &u, double &v) const;
};

// The bin of `u` in a normalized cumulative table (cdf.back() == 1), never a zero-width one, and u rescaled into that bin
// in double: u in [cdf[i-1], cdf[i]) -> [0, 1). Requires a non-empty cdf.
size_t areaPickBin(const std::vector<double> &cdf, double u, double &rescaled);

// A polygon mesh triangle (CPolygonTriangle's parametrization): corners v0, v1, v2 in camera space
CAreaTable makeTriangleTable(const float *v0, const float *v1, const float *v2);

// A polygon mesh quad (CPolygonQuad's parametrization: P = (v0 (1-u) + v1 u)(1-v) + (v2 (1-u) + v3 u) v), corners in camera space.
// Planar and convex along a diagonal: the exact sampler. Otherwise the tessellated table of `surface`.
CAreaTable makeQuadTable(const CSurface *surface, const float *v0, const float *v1, const float *v2, const float *v3, int fallbackK = kAreaTessellationK);

// The analytic table of a quadric (kind Sphere, Disk, Cylinder or Cone) of camera-space area `area` (zero or less: an empty table, never
// chosen). A sphere's latitude limits are vmin and vmax; the other kinds ignore them. Valid only while the surface's area element is uniform
// in the map, i.e. under a rigid motion with a uniform scale (the quadric checks that before it asks for this table).
CAreaTable makeQuadricTable(const CSurface *surface, EAreaMap kind, double area, double vmin = 0.0, double vmax = 0.0);

// The tessellated table of a surface over [0, 1]^2 at shutter open, K x K cells
CAreaTable makeTessellatedTable(const CSurface *surface, int K = kAreaTessellationK);

#endif
