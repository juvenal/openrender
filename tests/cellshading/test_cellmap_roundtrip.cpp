/**
 * Project: openRender
 *
 * File: tests/cellshading/test_cellmap_roundtrip.cpp
 *
 * Description:
 *   Spec 054, CellMap_RoundTrip_<kind> (contracts/cell-mapping.md "Tests"; FR-014, FR-063; research R2). tasks.md T029.
 *   Consumer program, one kind per run (argv[1]): it builds the primitive in an in-process session (the capture session of
 *   tests/unit/motion/replay_capture.h), fires a lattice of camera-space rays at it, and for every hit
 *     1. converts the hit's (ray.u, ray.v) with CSurface::hitParameters into the domain sample() reads,
 *     2. maps it through a hand-built one-leaf CCellLayout (8 x 8 divisions over the unit square) and checks that
 *        gridParam(i) + s * (gridParam(i + 1) - gridParam(i)) rebuilds the converted u and v, and the weights sum to one,
 *     3. calls sample() at the converted (u, v) and checks that the surface point it reproduces is the hit point
 *        from + dir * t, within the kind's intersection tolerance (analytic kinds 0.2 percent of the extent, tessellated
 *        kinds 3 percent: a hit on a flat facet against the true surface).
 *   A kind must produce at least 40 hits (a test that hits nothing tests nothing).
 *
 *   Kinds: triangle quad sphere cone cylinder disk paraboloid hyperboloid torus bilinear bilinear-mesh bicubic nurbs nurbs-trimmed
 *   subdiv blobby. The bilinear-mesh row (a 2 x 2 patch mesh, uMult != 1) is red until CBilinearPatch::hitParameters exists
 *   (research R2, GitHub #224: the analytic intersection writes the mesh-global parameter and sample() reads it as local).
 *
 *   Red on the starting tree: does not compile (cellMap.h and CSurface::hitParameters do not exist).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "cellMap.h"
#include "object.h"
#include "patchLayout.h"
#include "renderer.h"
#include "replay_capture.h"
#include "ri.h"

using motionreplay::CReplaySession;

namespace {

    int g_failed = 0;

    void fail(const char *kind, const char *what) {
        ++g_failed;
        fprintf(stderr, "FAIL [%s] %s\n", kind, what);
    }

    // ---- the kinds ------------------------------------------------------------------------------------------------------------

    struct SKind {
            const char *name;
            bool tessellated; // a hit on a flat facet of a tessellation: the wider tolerance
            std::function<void()> emit;
    };

    // The primitive sits at z = 5 and is turned so that no ray runs along an axis of symmetry.
    void place() {
        RiTranslate(0.0f, 0.0f, 5.0f);
        RiRotate(-35.0f, 1.0f, 0.0f, 0.0f);
        RiRotate(20.0f, 0.0f, 1.0f, 0.0f);
    }

    void gridPoints(float *P, int n, float size) { // an n x n lattice in the xy plane, z wavy
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                float *p = P + (j * n + i) * 3;
                p[0] = ((float)i / (n - 1) - 0.5f) * size;
                p[1] = ((float)j / (n - 1) - 0.5f) * size;
                p[2] = 0.15f * std::sin(2.0f * p[0]) * std::cos(1.5f * p[1]);
            }
    }

    std::vector<SKind> kinds() {
        std::vector<SKind> k;
        k.push_back({"triangle", false, [] {
                         float P[9] = {-1.2f, -1.0f, 0.0f, 1.3f, -0.8f, 0.2f, 0.1f, 1.4f, -0.1f};
                         place();
                         RiPolygon(3, RI_P, P, RI_NULL);
                     }});
        k.push_back({"quad", false, [] {
                         float P[12] = {-1.2f, -1.0f, 0.0f, 1.3f, -0.9f, 0.1f, 1.1f, 1.2f, 0.0f, -1.0f, 1.1f, -0.1f};
                         place();
                         RiPolygon(4, RI_P, P, RI_NULL);
                     }});
        k.push_back({"sphere", false, [] { place(); RiSphere(1.2f, -0.9f, 1.0f, 300.0f, RI_NULL); }});
        k.push_back({"cone", false, [] { place(); RiCone(1.6f, 1.1f, 320.0f, RI_NULL); }});
        k.push_back({"cylinder", false, [] { place(); RiCylinder(1.0f, -1.0f, 1.2f, 330.0f, RI_NULL); }});
        k.push_back({"disk", false, [] { place(); RiDisk(0.1f, 1.4f, 340.0f, RI_NULL); }});
        k.push_back({"paraboloid", false, [] { place(); RiParaboloid(1.1f, 0.0f, 1.4f, 300.0f, RI_NULL); }});
        k.push_back({"hyperboloid", false, [] {
                         float p1[3] = {1.0f, 0.0f, -0.8f}, p2[3] = {0.6f, 0.5f, 0.9f};
                         place();
                         RiHyperboloid(p1, p2, 320.0f, RI_NULL);
                     }});
        k.push_back({"torus", false, [] { place(); RiTorus(1.2f, 0.45f, 0.0f, 360.0f, 330.0f, RI_NULL); }});
        k.push_back({"bilinear", false, [] {
                         float P[12] = {-1.2f, -1.0f, 0.0f, 1.3f, -0.9f, 0.1f, -1.0f, 1.1f, -0.1f, 1.1f, 1.2f, 0.0f};
                         place();
                         RiPatch(RI_BILINEAR, RI_P, P, RI_NULL);
                     }});
        k.push_back({"bilinear-mesh", false, [] { // 2 x 2 patches: every patch has uMult = vMult = 1/2 (research R2)
                         float P[27];
                         gridPoints(P, 3, 2.6f);
                         place();
                         int nu = 3, nv = 3;
                         RiPatchMesh(RI_BILINEAR, nu, RI_NONPERIODIC, nv, RI_NONPERIODIC, RI_P, P, RI_NULL);
                     }});
        k.push_back({"bicubic", true, [] {
                         float P[48];
                         gridPoints(P, 4, 2.4f);
                         place();
                         RiPatch(RI_BICUBIC, RI_P, P, RI_NULL);
                     }});
        k.push_back({"nurbs", true, [] {
                         float P[75];
                         gridPoints(P, 5, 2.4f);
                         float knots[9] = {0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 1.0f, 1.0f};
                         place();
                         RiNuPatch(5, 4, knots, 0.0f, 1.0f, 5, 4, knots, 0.0f, 1.0f, RI_P, P, RI_NULL);
                     }});
        k.push_back({"nurbs-trimmed", true, [] {
                         float P[75];
                         gridPoints(P, 5, 2.4f);
                         float knots[9] = {0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 1.0f, 1.0f};
                         // a square hole [0.3, 0.7]^2: one loop of four linear curves (order 2), the rim of the patch is the outer loop
                         RtInt nloops = 1, ncurves[1] = {4}, order[4] = {2, 2, 2, 2}, n[4] = {2, 2, 2, 2};
                         RtFloat tknots[16] = {0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1};
                         RtFloat amin[4] = {0, 0, 0, 0}, amax[4] = {1, 1, 1, 1};
                         RtFloat u[8] = {0.3f, 0.3f, 0.3f, 0.7f, 0.7f, 0.7f, 0.7f, 0.3f};
                         RtFloat v[8] = {0.3f, 0.7f, 0.7f, 0.7f, 0.7f, 0.3f, 0.3f, 0.3f};
                         RtFloat w[8] = {1, 1, 1, 1, 1, 1, 1, 1};
                         place();
                         RiTrimCurve(nloops, ncurves, order, tknots, amin, amax, n, u, v, w);
                         RiNuPatch(5, 4, knots, 0.0f, 1.0f, 5, 4, knots, 0.0f, 1.0f, RI_P, P, RI_NULL);
                     }});
        k.push_back({"subdiv", true, [] {
                         float P[25 * 3];
                         gridPoints(P, 5, 2.4f);
                         int nverts[16], verts[64];
                         for (int f = 0; f < 16; ++f) {
                             const int i = f % 4, j = f / 4;
                             nverts[f] = 4;
                             verts[f * 4 + 0] = j * 5 + i;
                             verts[f * 4 + 1] = j * 5 + i + 1;
                             verts[f * 4 + 2] = (j + 1) * 5 + i + 1;
                             verts[f * 4 + 3] = (j + 1) * 5 + i;
                         }
                         RtToken tags[1] = {(RtToken) "interpolateboundary"};
                         int nargs[2] = {0, 0};
                         place();
                         RiSubdivisionMesh("catmull-clark", 16, nverts, verts, 1, tags, nargs, NULL, NULL, RI_P, P, RI_NULL);
                     }});
        k.push_back({"blobby", true, [] { // the polygon mesh RiBlobby derives from one ellipsoid
                         RtInt code[2] = {1001, 0};
                         RtFloat floats[16] = {1.1f, 0, 0, 0, 0, 1.1f, 0, 0, 0, 0, 1.1f, 0, 0, 0, 0, 1};
                         RtString strings[1] = {(RtString) ""};
                         place();
                         RiBlobby(1, 2, code, 16, floats, 1, strings, RI_NULL);
                     }});
        return k;
    }

    // ---- the queries ----------------------------------------------------------------------------------------------------------

    // Intersect the object and everything below it, the way CShadingContext::trace() walks the hierarchy
    void traceFrom(IRayContext *ctx, CObject *start, CRay *ray) {
        std::vector<CObject *> stack;
        stack.push_back(start);
        long visits = 0;
        while (!stack.empty()) {
            CObject *o = stack.back();
            stack.pop_back();
            if (++visits > 3000000)
                abort();
            const float tmin = nearestBox(o->bmin, o->bmax, ray->from, ray->invDir, ray->tmin, ray->t);
            if (!(tmin < ray->t))
                continue;
            if ((o->flags & OBJECT_DUMMY) == 0)
                o->intersect(*ctx, ray);
            if ((o->flags & OBJECT_HIERARCHY_READY) == 0) {
                osLock(CRenderer::hierarchyMutex);
                if ((o->flags & OBJECT_HIERARCHY_READY) == 0) {
                    o->cluster(*ctx);
                    o->flags |= OBJECT_HIERARCHY_READY;
                }
                osUnlock(CRenderer::hierarchyMutex);
            }
            std::vector<CObject *> kids;
            for (CObject *c = o->children; c != NULL; c = c->sibling)
                kids.push_back(c);
            for (size_t k = kids.size(); k > 0; --k)
                stack.push_back(kids[k - 1]);
        }
    }

    // sample() at one (u, v): the camera-space point
    bool surfacePoint(const CSurface *s, float u, float v, float *P) {
        std::vector<std::vector<float>> storage(VARIABLE_CONSTANTWIDTH + 1, std::vector<float>(16, 0.0f));
        float *varying[VARIABLE_CONSTANTWIDTH + 1];
        for (unsigned int k = 0; k <= VARIABLE_CONSTANTWIDTH; ++k)
            varying[k] = storage[k].data();
        varying[VARIABLE_U][0] = u;
        varying[VARIABLE_V][0] = v;
        varying[VARIABLE_TIME][0] = 0.0f;
        unsigned int up = PARAMETER_P | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_BEGIN_SAMPLE;
        std::vector<float **> locals(64, (float **)NULL);
        s->sample(0, 1, varying, locals.data(), up);
        for (int c = 0; c < 3; ++c)
            P[c] = varying[VARIABLE_P][c];
        return true;
    }

    void run(const SKind &kind) {
        CReplaySession session(0.0f, 0.0f, motionreplay::CAMERA_STATIC);
        session.add(kind.emit);
        IRayContext *ctx = session.ctx();
        if (ctx == NULL) {
            fail(kind.name, "no shading context");
            return;
        }
        std::vector<CObject *> tops(session.capture()->captured.begin(), session.capture()->captured.end());
        if (tops.empty()) {
            fail(kind.name, "the primitive created no object");
            return;
        }

        // the extent of what was created, camera space
        float bmin[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, bmax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (CObject *o : tops)
            for (int c = 0; c < 3; ++c) {
                bmin[c] = std::min(bmin[c], o->bmin[c]);
                bmax[c] = std::max(bmax[c], o->bmax[c]);
            }
        const float extent = std::max(std::max(bmax[0] - bmin[0], bmax[1] - bmin[1]), bmax[2] - bmin[2]);
        const double tolerance = (kind.tessellated ? 0.03 : 0.002) * extent;

        // a one-leaf layout over the unit square: the mapping every hit goes through
        CCellLayout layout;
        CCellLeaf leaf;
        leaf.umin = 0;
        leaf.umax = 1;
        leaf.vmin = 0;
        leaf.vmax = 1;
        leaf.udiv = 8;
        leaf.vdiv = 8;
        leaf.index = 0;
        layout.add(leaf);
        layout.finish();

        int hits = 0, bad = 0;
        double worst = 0;
        const int n = 17;
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const double x = bmin[0] + (i + 0.5) / n * (bmax[0] - bmin[0]);
                const double y = bmin[1] + (j + 0.5) / n * (bmax[1] - bmin[1]);
                CRay ray;
                ray.from[0] = (float)x;
                ray.from[1] = (float)y;
                ray.from[2] = bmin[2] - 1.0f;
                double d[3] = {0.013, -0.021, 1.0};
                const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                for (int c = 0; c < 3; ++c) {
                    ray.dir[c] = (float)(d[c] / len);
                    ray.invDir[c] = 1.0 / (double)ray.dir[c];
                    ray.N[c] = 0.0f;
                }
                ray.u = ray.v = 0.0f;
                ray.time = 0.0f;
                ray.flags = ATTRIBUTES_FLAGS_PRIMARY_VISIBLE;
                ray.t = C_INFINITY;
                ray.tmin = 0.0f;
                ray.da = 0.0f;
                ray.db = 0.05f;
                ray.jimp = 0.0f;
                ray.object = NULL;
                ray.child = NULL;
                for (CObject *top : tops)
                    traceFrom(ctx, top, &ray);
                if (ray.object == NULL)
                    continue;
                const CSurface *surface = dynamic_cast<const CSurface *>(ray.object);
                if (surface == NULL) {
                    fail(kind.name, "the hit object is not a CSurface");
                    return;
                }
                ++hits;

                float u = ray.u, v = ray.v;
                surface->hitParameters(ray, u, v);

                // the mapping rebuilds the converted parameter
                CCellHit h;
                if (!layout.locate(u, v, h)) {
                    ++bad;
                    continue;
                }
                const float u0 = gridParam(0, 1, 8, h.i), u1 = gridParam(0, 1, 8, h.i + 1), v0 = gridParam(0, 1, 8, h.j), v1 = gridParam(0, 1, 8, h.j + 1);
                const float wsum = h.weight[0] + h.weight[1] + h.weight[2] + h.weight[3];
                if (std::fabs(u0 + h.s * (u1 - u0) - std::min(std::max(u, 0.0f), 1.0f)) > 1e-5f || std::fabs(v0 + h.r * (v1 - v0) - std::min(std::max(v, 0.0f), 1.0f)) > 1e-5f ||
                    std::fabs(wsum - 1.0f) > 4 * FLT_EPSILON)
                    ++bad;

                // sample() at the converted parameter reproduces the hit point
                float P[3];
                surfacePoint(surface, u, v, P);
                double err = 0;
                for (int c = 0; c < 3; ++c) {
                    const double hit = (double)ray.from[c] + (double)ray.dir[c] * (double)ray.t;
                    err += (P[c] - hit) * (P[c] - hit);
                }
                err = std::sqrt(err);
                worst = std::max(worst, err);
                if (!(err <= tolerance)) {
                    ++bad;
                    if (bad <= 3)
                        fprintf(stderr, "    [%s] ray (%d, %d): hit u %g v %g -> converted u %g v %g: sample() is %g from the hit point (tolerance %g)\n", kind.name, i, j, ray.u, ray.v, u, v, err,
                                tolerance);
                }
            }
        printf("  %s: %d hits, %d outside tolerance, worst %g (tolerance %g, extent %g)\n", kind.name, hits, bad, worst, tolerance, extent);
        if (hits < 40)
            fail(kind.name, "fewer than 40 hits: the scene does not exercise the kind");
        if (bad != 0)
            fail(kind.name, "a hit's converted parameter does not map back or does not reproduce the hit point");
    }

} // namespace

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <kind>\n", argv[0]);
        return 2;
    }
    for (const SKind &k : kinds())
        if (strcmp(k.name, argv[1]) == 0) {
            run(k);
            printf("CellMap_RoundTrip_%s: %s\n", k.name, g_failed == 0 ? "passed" : "FAILED");
            return g_failed == 0 ? 0 : 1;
        }
    fprintf(stderr, "unknown kind %s\n", argv[1]);
    return 2;
}
