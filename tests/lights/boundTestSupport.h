/*
 * Spec 041, Phase 9: what the bound classic light and mesh kind tests share (contracts/classic-adapter.md "serviceSampleBoundLight", research R9). Header only; included by the
 * programs that run inside a shading call (a consumer hook, as adapterTestSupport.h) or against a context with an IAreaLightSampler double.
 *
 *   findBoundLight     the first light of the shading call's attributes with a shader name that AreaLightSource bound (the context's IAreaLightSampler says so)
 *   RefCopy            a copy of a reference batch with its own arrays (and, if asked, every shutter fraction replaced)
 *   quadIrradiance, diskIrradiance
 *                      the closed forms of spec 057's probes (an emitter at x = 3, facing -x, 2 x 2; a disk of radius 1.2 at (3, 0, 2) facing +z) under the shipped arealight, by quadrature in
 *                      double: E = I integral max(0, Ne . (-w)) max(0, nr . w) / r^2 dA, w the unit vector from the receiver to the emitter point. The quad form reproduces
 *                      probe_expected.py's 1.178695 at (-0.125, 0.125, 4), n_r = -z, intensity 10 (checked by hand when this was written)
 *   meshTriangles      the world-space triangles of the mesh scene (lt-bound-mesh.rib), the table gen_scenes.py writes it from
 *   SeamFrame          installs a LightFrame with seam lights on a context for a scope and puts the previous frame back
 *   QuadSampler        an IAreaLightSampler double over one planar quad, area-uniform draws
 *   Pcg, chiSquareCritical
 *                      the fixed-seed generator and the p = 0.001 quantile of spec 057's frequency checks (tests/arealight/area_sampling_checks.h)
 */
#ifndef TESTS_LIGHTS_BOUND_TEST_SUPPORT_H
#define TESTS_LIGHTS_BOUND_TEST_SUPPORT_H

#include <cmath>
#include <cstdint>
#include <vector>

#include "adapterTestSupport.h"
#include "kindTestSupport.h"
#include "libshader/shading/areaLightSampler.h"
#include "serviceTestSupport.h"

namespace lighttest::bound {

    using namespace lighttest::adapter;
    using namespace lighttest::kind;
    using namespace lighttest::service;
    using openrender::shading::AreaLightInfo;
    using openrender::shading::IAreaLightSampler;

    // ---- the fixed-seed generator and the chi-square quantile ------------------------------------------------------------------------

    class Pcg {
        public:
            explicit Pcg(uint64_t seed) : state(0), inc((seed << 1u) | 1u) {
                next32();
                state += seed;
                next32();
            }
            uint32_t next32() {
                const uint64_t old = state;
                state = old * 6364136223846793005ULL + inc;
                const uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
                const uint32_t rot = static_cast<uint32_t>(old >> 59u);
                return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
            }
            float next() { return (float)((next32() >> 8) * (1.0 / 16777216.0)); } // [0, 1), 24 bits

        private:
            uint64_t state, inc;
    };

    // chi-square quantile at p = 0.001 (upper tail), degrees of freedom 1 to 20; -1 when not tabulated
    inline double chiSquareCritical(int dof) {
        static const double table[] = {0, 10.828, 13.816, 16.266, 18.467, 20.515, 22.458, 24.322, 26.124, 27.877, 29.588, 31.264, 32.909, 34.528, 36.123, 37.697, 39.252, 40.790, 42.312, 43.820, 45.315};
        return (dof >= 1 && dof <= 20) ? table[dof] : -1.0;
    }

    // ---- finding the bound light, copying a batch ----------------------------------------------------------------------------------

    inline CShaderInstance *findBoundLight(CShadingContext &ctx, const std::string &name) {
        const CShadingState *ss = ctx.currentShadingState;
        if (ss == nullptr || ss->currentAttributes == nullptr || ctx.areaLightSampler() == nullptr)
            return nullptr;
        for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next) {
            CShaderInstance *inst = lightInstanceOf(*a);
            if (inst != nullptr && name == inst->getName() && ctx.areaLightSampler()->areaLight(ctx, inst).bound)
                return inst;
        }
        return nullptr;
    }

    struct RefCopy {
            std::vector<float> P, Ns, cosAngle, time;
            OrLightRefBatch batch{};
            // `fraction` >= 0 replaces every shutter fraction
            explicit RefCopy(const OrLightRefBatch &r, float fraction = -1.0f) {
                const size_t n = (size_t)r.n;
                P.assign(r.P, r.P + 3 * n);
                Ns.assign(r.Ns, r.Ns + 3 * n);
                if (r.cosAngle != nullptr)
                    cosAngle.assign(r.cosAngle, r.cosAngle + n);
                time.assign(r.time, r.time + n);
                if (fraction >= 0.0f)
                    std::fill(time.begin(), time.end(), fraction);
                batch = r;
                batch.P = P.data();
                batch.Ns = Ns.data();
                batch.cosAngle = r.cosAngle != nullptr ? cosAngle.data() : nullptr;
                batch.time = time.data();
                batch.Ng = batch.wo = nullptr;
            }
            RefCopy(const RefCopy &) = delete;
            RefCopy &operator=(const RefCopy &) = delete;
    };

    // ---- the closed forms of spec 057's probes -------------------------------------------------------------------------------------

    // the unit vector of a receiver normal
    inline V3 unitOf(const float *n) { return normalize(V3{n[0], n[1], n[2]}); }

    // E = I integral max(0, Ne . (-w)) max(0, nr . w) / r^2 dA over an emitter given by `sampleAt(i, j, N, &point, &dA)`: midpoint rule on an N x M grid of cells
    template <typename F>
    inline double facingIrradiance(const V3 &P, const V3 &nr, const V3 &emitterNormal, int cellsU, int cellsV, F pointAndArea, double intensity) {
        double total = 0.0;
        for (int i = 0; i < cellsU; ++i)
            for (int j = 0; j < cellsV; ++j) {
                V3 x;
                double dA;
                pointAndArea(i, j, &x, &dA);
                const V3 w = x - P;
                const double r2 = dot(w, w), r = std::sqrt(r2);
                const V3 wh = (1.0 / r) * w;
                const double ce = std::max(0.0, -dot(emitterNormal, wh)), cr = std::max(0.0, dot(nr, wh));
                total += ce * cr / r2 * dA;
            }
        return intensity * total;
    }

    // the quad of spec 057's probe: x = 3, y in [-1, 1], z in [1, 3], facing -x (area 4)
    inline double quadIrradiance(const V3 &P, const V3 &nr, double intensity) {
        const int n = 240;
        return facingIrradiance(P, nr, V3{-1, 0, 0}, n, n, [&](int i, int j, V3 *x, double *dA) {
            *x = V3{3.0, -1.0 + 2.0 * (i + 0.5) / n, 1.0 + 2.0 * (j + 0.5) / n};
            *dA = 4.0 / ((double)n * n);
        }, intensity);
    }

    // the disk of spec 057's probe: radius 1.2, centre (3, 0, 2), in the plane z = 2, facing +z (area pi 1.44); polar midpoint rule
    inline double diskIrradiance(const V3 &P, const V3 &nr, double intensity) {
        const int nr_ = 200, nphi = 360;
        const double R = 1.2;
        return facingIrradiance(P, nr, V3{0, 0, 1}, nr_, nphi, [&](int i, int j, V3 *x, double *dA) {
            const double rad = R * (i + 0.5) / nr_, phi = 2.0 * kPi * (j + 0.5) / nphi;
            *x = V3{3.0 + rad * std::cos(phi), rad * std::sin(phi), 2.0};
            *dA = rad * (R / nr_) * (2.0 * kPi / nphi);
        }, intensity);
    }

    inline constexpr double kQuadArea = 4.0;
    inline const double kDiskArea = kPi * 1.2 * 1.2;

    // ---- the mesh scene ----------------------------------------------------------------------------------------------------------

    struct MeshTri {
            V3 p[3];
            V3 n;        // the unit normal of the winding the scene uses (toward the receivers); 0 for a degenerate face
            double area; // 0 for a degenerate face
    };

    // the five faces of lt-bound-mesh.rib in world space; the tables are gen_scenes.py's (MESH_PARAM_POINTS, MESH_FACES, MESH_TRANSLATE, MESH_SCALE) and the winding it picks to face z = 4
    inline std::vector<MeshTri> meshTriangles() {
        static const double sy[11][2] = {{0, 0}, {2, 0}, {0, 2}, {3, 0}, {2, 0.5}, {0.5, 2}, {0, 2.2}, {1, 0}, {1, 2}, {2, 2}, {1, 3}};
        static const int faces[5][3] = {{0, 1, 2}, {1, 3, 4}, {2, 5, 6}, {0, 7, 1}, {8, 9, 10}};
        auto world = [&](int i) { return V3{3.0 + 1.0 * sy[i][0], 0.0 + 3.0 * sy[i][1], 2.0 + 0.5 * sy[i][0]}; };
        std::vector<MeshTri> out;
        for (const auto &f : faces) {
            MeshTri t;
            t.p[0] = world(f[0]);
            t.p[1] = world(f[1]);
            t.p[2] = world(f[2]);
            V3 c = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
            if (dot(c, V3{0, 0, 4} - t.p[0]) < 0) { // the scene swaps two vertices when the winding faces away from the receivers
                std::swap(t.p[1], t.p[2]);
                c = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
            }
            t.area = 0.5 * length(c);
            t.n = t.area > 1e-12 ? normalize(c) : V3{0, 0, 0};
            out.push_back(t);
        }
        return out;
    }

    inline double meshTotalArea(const std::vector<MeshTri> &m) {
        double a = 0;
        for (const MeshTri &t : m)
            a += t.area;
        return a;
    }

    // the triangle holding the point (by barycentric coordinates, in the plane of the triangle, with a small tolerance); -1 for none; degenerate faces never hold one
    inline int meshTriangleOf(const std::vector<MeshTri> &m, const V3 &x) {
        for (size_t k = 0; k < m.size(); ++k) {
            const MeshTri &t = m[k];
            if (!(t.area > 1e-12))
                continue;
            const V3 e1 = t.p[1] - t.p[0], e2 = t.p[2] - t.p[0], d = x - t.p[0];
            if (std::fabs(dot(d, t.n)) > 1e-4)
                continue;
            const double d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), dd1 = dot(d, e1), dd2 = dot(d, e2);
            const double den = d11 * d22 - d12 * d12;
            const double a = (d22 * dd1 - d12 * dd2) / den, b = (d11 * dd2 - d12 * dd1) / den;
            const double eps = 1e-4;
            if (a >= -eps && b >= -eps && a + b <= 1 + eps)
                return (int)k;
        }
        return -1;
    }

    // ---- a seam frame for a scope -------------------------------------------------------------------------------------------------

    class SeamFrame {
        public:
            SeamFrame(CShadingContext &ctx, const SeamSet &seams) : ctx_(ctx), previous_(ctx.lightFrame()) {
                if (previous_ != nullptr)
                    frame_ = *previous_;
                frame_.seamLights = seams.lights.data();
                frame_.numSeamLights = (int)seams.lights.size();
                ctx_.setLightFrame(&frame_);
            }
            ~SeamFrame() { ctx_.setLightFrame(previous_); }
            SeamFrame(const SeamFrame &) = delete;
            SeamFrame &operator=(const SeamFrame &) = delete;

        private:
            CShadingContext &ctx_;
            const openrender::shading::LightFrame *previous_;
            openrender::shading::LightFrame frame_{};
    };

    // a seam mesh light with the identity `emitters`, intensity and the colour (1, 1, 1): adds it to the set, false when it was not made
    inline bool addMesh(SeamSet &seams, const void *emitters, float intensity, uint64_t key) {
        const float lightcolor[3] = {1.0f, 1.0f, 1.0f};
        const void *handle[1] = {emitters};
        const OrLightParam params[3] = {{"intensity", OR_LIGHT_PARAM_FLOAT, 1, &intensity}, {"lightcolor", OR_LIGHT_PARAM_COLOR, 3, lightcolor}, {"emitters", OR_LIGHT_PARAM_HANDLE, 1, handle}};
        seams.lights.push_back(openrender::shading::makeSeamLight("mesh", 3, params, key));
        return seams.lights.back().instance != nullptr;
    }

    // ---- an IAreaLightSampler double over one planar quad ------------------------------------------------------------------------

    class QuadSampler : public IAreaLightSampler {
        public:
            QuadSampler(const V3 &p0, const V3 &e1, const V3 &e2) : p0_(p0), e1_(e1), e2_(e2), n_(normalize(cross(e1, e2))), area_(length(cross(e1, e2))) {}
            double area() const { return area_; }
            const V3 &normal() const { return n_; }
            AreaLightInfo areaLight(CShadingContext &, const CShaderGroupRefTarget *) override {
                AreaLightInfo info;
                info.bound = true;
                info.totalArea = area_;
                info.sceneSamples = 16;
                return info;
            }
            void sampleEmitters(CShadingContext &, const CShaderGroupRefTarget *, int m, const float *u1, const float *u2, const float *, float **out, float *pdfA) override {
                for (int i = 0; i < m; ++i) {
                    const V3 x = p0_ + (double)u1[i] * e1_ + (double)u2[i] * e2_;
                    for (int k = 0; k < 3; ++k) {
                        out[VARIABLE_P][3 * i + k] = (float)x[k];
                        out[VARIABLE_N][3 * i + k] = (float)n_[k];
                        out[VARIABLE_NG][3 * i + k] = (float)n_[k];
                        out[VARIABLE_DPDU][3 * i + k] = (float)e1_[k];
                        out[VARIABLE_DPDV][3 * i + k] = (float)e2_[k];
                    }
                    out[VARIABLE_U][i] = out[VARIABLE_S][i] = u1[i];
                    out[VARIABLE_V][i] = out[VARIABLE_T][i] = u2[i];
                    pdfA[i] = (float)(1.0 / area_);
                }
            }

        private:
            V3 p0_, e1_, e2_, n_;
            double area_;
    };

} // namespace lighttest::bound

#endif
