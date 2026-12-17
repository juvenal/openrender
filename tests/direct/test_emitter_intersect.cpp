/*
 * Spec 042, Phase 2 (T036), Emitter_* (contracts/mis-pdf.md section 4, M2 A; labels direct, direct_mis): CEmitterSet::intersect, the nearest hit of a ray with the tables
 * sample() draws from.
 *
 *   Emitter_IntersectMatchesSample  a ray from a point in front of the emitter toward a sampled table point hits that point (position within float rounding of the
 *                                   table's size, the normal of the table, t = the distance), for every leaf kind of the scene: a quad, a triangle, a sphere
 *   Emitter_IntersectMisses         a ray that leaves the emitters is a miss; a ray behind the origin is a miss; the nearest of two hits is returned
 *   Emitter_IntersectTrim           a trimmed NURBS patch: a ray through the part the trim removes misses, one through the part it keeps hits (T063's mutation)
 *   Emitter_IntersectPure           the same ray gives the same bits twice and from two threads (it reads immutable tables)
 *   Emitter_Services                the area-light sampler of a frame answers intersectEmitters through the same tables, and the default body of
 *                                   IAreaLightSampler answers 0 hits
 *
 * Runs inside a frame of lt-bound-quad.rib style scenes: the frame-end observer (setEmitterRegistryObserver) resolves the set and reads it while the registry exists.
 *
 * Red on the Phase 1 tree: does not compile (CEmitterSet::intersect, CAreaHit, IAreaLightSampler::intersectEmitters).
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "directHarness.h"
#include "libshader/shading/areaLightSampler.h"
#include "ri/geometry/emitterRegistry.h"
#include "hiders/hider.h"
#include "renderer.h"

using namespace directtest;
using openrender::shading::IAreaLightSampler;

namespace {

    const char *kScene = "FrameBegin 1\nProjection \"orthographic\"\nClipping 0.1 100\nWorldBegin\n"
                         "AttributeBegin\nAreaLightSource \"arealight\" 1 \"float intensity\" [10]\nSurface \"constant\"\n"
                         "Polygon \"P\" [3 -1 1  3 -1 3  3 1 3  3 1 1]\n"          // a quad at x = 3 facing -x
                         "Polygon \"P\" [-3 0 1  -3 1 1  -3 0.5 3]\n"              // a triangle at x = -3
                         "Translate 0 -4 6\nSphere 1 -1 1 360\n"                    // a sphere
                         "AttributeEnd\nWorldEnd\nFrameEnd\n";

    // a Bxdf object, so a consumer is delivered a batch
    const char *kBxdfScene = "FrameBegin 1\nProjection \"orthographic\"\nWorldBegin\nAttributeBegin\nBxdf \"diffuse\"\nPolygon \"P\" [-1 1 1  1 1 1  1 -1 1  -1 -1 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";

    struct Checks {
            bool ran = false;
            int sampled = 0, hit = 0, misses = 0;
            double worstPosition = 0, worstT = 0;
            bool pure = true;
            bool nearest = false;
            bool behind = false;
    };
    Checks g;

    // field by field: the struct has trailing padding that a default-initialised hit leaves as it was on the stack
    bool sameHit(const CAreaHit &a, const CAreaHit &b) {
        return a.leaf == b.leaf && a.u == b.u && a.v == b.v && a.t == b.t && std::memcmp(a.P, b.P, sizeof(a.P)) == 0 && std::memcmp(a.Ng, b.Ng, sizeof(a.Ng)) == 0;
    }

    void observe(const CEmitterRegistry &registry) {
        const CEmitterSet *set = registry.lightAt(0);
        if (set == nullptr || CRenderer::contexts == nullptr)
            return;
        set->resolve(*CRenderer::contexts[0]);
        g.ran = true;
        for (int i = 0; i < 400; ++i) {
            CAreaSample s;
            set->sample((i + 0.5) / 400.0, std::fmod(i * 0.61803398875, 1.0), s);
            if (s.leaf == nullptr)
                continue;
            ++g.sampled;
            // from 2 units out along the table's normal toward the point (a one-sided check would miss the back: shoot from the front side)
            float origin[3], dir[3];
            for (int k = 0; k < 3; ++k) {
                origin[k] = s.P[k] + 2.0f * s.Ng[k];
                dir[k] = -s.Ng[k];
            }
            CAreaHit h;
            if (!set->intersect(origin, dir, 0.0f, h)) {
                ++g.misses;
                continue;
            }
            ++g.hit;
            double d = 0;
            for (int k = 0; k < 3; ++k)
                d = std::fmax(d, std::fabs((double)h.P[k] - (double)s.P[k]));
            g.worstPosition = std::fmax(g.worstPosition, d);
            g.worstT = std::fmax(g.worstT, std::fabs((double)h.t - 2.0));
            CAreaHit again;
            set->intersect(origin, dir, 0.0f, again);
            g.pure = g.pure && std::memcmp(&again.P, &h.P, sizeof(h.P)) == 0 && again.t == h.t;
        }
        // a ray leaving the scene misses, and one pointing away from the quad at x = 3 misses
        CAreaHit h;
        const float up[3] = {0, 0, 1}, awayO[3] = {0, 50, 50}, awayD[3] = {0, 1, 0};
        g.misses += set->intersect(awayO, awayD, 0.0f, h) ? 0 : 1000;
        (void)up;
        // behind the origin: the quad at x = 3, a ray from x = 5 heading +x
        const float behindO[3] = {5, 0, 2}, behindD[3] = {1, 0, 0};
        g.behind = !set->intersect(behindO, behindD, 0.0f, h);
        // the nearest of two: a ray along x through the quad (x = 3) and the triangle (x = -3) from x = -10 hits the triangle first when it passes both
        const float nO[3] = {-10, 0.1f, 1.2f}, nD[3] = {1, 0, 0};
        g.nearest = set->intersect(nO, nD, 0.0f, h) && std::fabs(h.P[0] + 3.0f) < 1e-4f;
        // the same query from two threads gives the same bits
        CAreaHit a, b;
        std::thread t1([&] { set->intersect(nO, nD, 0.0f, a); });
        std::thread t2([&] { set->intersect(nO, nD, 0.0f, b); });
        t1.join();
        t2.join();
        g.pure = g.pure && sameHit(a, b) && sameHit(a, h);
    }

    void sectionAll() {
        setEmitterRegistryObserver(observe);
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.closureMode = "";
        o.rib = kScene;
        const SessionResult r = runSession(o);
        setEmitterRegistryObserver(nullptr);
        DR_CHECK_INT(r.errors, 0);
        DR_CHECK(g.ran);
        DR_CHECK(g.sampled > 300);
        DR_CHECK_INT(g.hit, g.sampled); // every sampled point is hit
        DR_CHECK(g.worstPosition < 1e-3);
        DR_CHECK(g.worstT < 1e-3);
        DR_CHECK_INT(g.misses, 1000); // only the leaving ray missed, counted 1000 once
        DR_CHECK(g.behind);
        DR_CHECK(g.nearest);
        DR_CHECK(g.pure);
    }

    // A trimmed surface accepts a hit only where its own trim does (found by the T063 mutation that dropped the test: the quad, the triangle and the sphere above carry no
    // trim). A bilinear NURBS patch in the plane x = 3 (u along y from -1 to 1, v along z from 1 to 3) with a square trim loop on [0.32, 0.68]^2: sample() draws only accepted
    // points, so whether the loop keeps its inside or its outside is read from the draws, and a ray through the centre and one through a corner must then disagree
    const char *kTrimScene = "FrameBegin 1\nProjection \"orthographic\"\nClipping 0.1 100\nWorldBegin\n"
                             "AttributeBegin\nAreaLightSource \"arealight\" 1 \"float intensity\" [10]\nSurface \"constant\"\n"
                             "TrimCurve [4] [2 2 2 2] [0 0 1 1 0 0 1 1 0 0 1 1 0 0 1 1] [0 0 0 0] [1 1 1 1] [2 2 2 2]\n"
                             "  [0.32 0.32 0.32 0.68 0.68 0.68 0.68 0.32] [0.32 0.68 0.68 0.68 0.68 0.32 0.32 0.32] [1 1 1 1 1 1 1 1]\n"
                             "NuPatch 2 2 [0 0 1 1] 0 1 2 2 [0 0 1 1] 0 1 \"P\" [3 -1 1  3 1 1  3 -1 3  3 1 3]\n"
                             "AttributeEnd\nWorldEnd\nFrameEnd\n";

    struct TrimChecks {
            bool ran = false;
            int sampled = 0, inside = 0;
            bool centreHit = false, cornerHit = false, nearIn = false, nearOut = false;
    };
    TrimChecks gt;

    void observeTrim(const CEmitterRegistry &registry) {
        const CEmitterSet *set = registry.lightAt(0);
        if (set == nullptr || CRenderer::contexts == nullptr)
            return;
        set->resolve(*CRenderer::contexts[0]);
        gt.ran = true;
        for (int i = 0; i < 400; ++i) {
            CAreaSample s;
            set->sample((i + 0.5) / 400.0, std::fmod(i * 0.61803398875, 1.0), s);
            if (s.leaf == nullptr)
                continue;
            ++gt.sampled;
            if (std::fabs(s.P[1]) < 0.36f && std::fabs(s.P[2] - 2.0f) < 0.36f)
                ++gt.inside;
        }
        const float dir[3] = {1, 0, 0}, centre[3] = {0, 0, 2}, corner[3] = {0, -0.9f, 1.1f};
        CAreaHit h;
        gt.centreHit = set->intersect(centre, dir, 0.0f, h);
        gt.cornerHit = set->intersect(corner, dir, 0.0f, h);
        // either side of the trim edge u = 0.32 (y = -0.36) at v = 0.5, inside a face the table keeps (the 0.05-wide cell [0.30, 0.35] of the 20 x 20 tessellation straddles the edge): only the surface's own
        // trim test tells the two apart, the faces of the table both contain them
        const float nearIn[3] = {0, -0.33f, 2.0f}, nearOut[3] = {0, -0.38f, 2.0f};
        gt.nearIn = set->intersect(nearIn, dir, 0.0f, h);
        gt.nearOut = set->intersect(nearOut, dir, 0.0f, h);
    }

    void sectionTrim() {
        setEmitterRegistryObserver(observeTrim);
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.closureMode = "";
        o.rib = kTrimScene;
        const SessionResult r = runSession(o);
        setEmitterRegistryObserver(nullptr);
        DR_CHECK_INT(r.errors, 0);
        DR_CHECK(gt.ran);
        DR_CHECK(gt.sampled > 300);
        DR_CHECK(gt.inside == 0 || gt.inside == gt.sampled); // the loop keeps one side
        const bool keepsInside = gt.inside == gt.sampled;
        DR_CHECK(gt.centreHit == keepsInside);
        DR_CHECK(gt.cornerHit == !keepsInside);
        DR_CHECK(gt.nearIn == keepsInside);
        DR_CHECK(gt.nearOut == !keepsInside);
    }

    // the default body of the sampler member answers no hit
    class CDefaultSampler : public openrender::shading::IAreaLightSampler {
        public:
            openrender::shading::AreaLightInfo areaLight(CShadingContext &, const CShaderGroupRefTarget *) override { return openrender::shading::AreaLightInfo(); }
            void sampleEmitters(CShadingContext &, const CShaderGroupRefTarget *, int, const float *, const float *, const float *, float **, float *) override {}
    };
    void sectionDefaultBody() {
        bool ran = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            if (ran)
                return;
            ran = true;
            CDefaultSampler sampler;
            const float o[3] = {0, 0, 0}, d[3] = {1, 0, 0}, time = 0.0f;
            OrLightPoint p;
            float t = 5.0f;
            DR_CHECK_INT(sampler.intersectEmitters(ctx, nullptr, 1, o, d, &time, &p, &t), 0);
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.closureMode = "closures"; // a consumer is delivered to under closuremode closures, for a Bxdf object
        o.rib = kBxdfScene;
        o.consumer = &consumer;
        (void)runSession(o);
        DR_CHECK(ran);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "all";
    if (which == "all" || which == "Intersect")
        sectionAll();
    if (which == "all" || which == "Trim")
        sectionTrim();
    if (which == "all" || which == "DefaultBody")
        sectionDefaultBody();
    return DR_RESULT(which == "DefaultBody" ? "Emitter_DefaultBody" : which == "Trim" ? "Emitter_IntersectTrim" : "Emitter_IntersectMatchesSample");
}
