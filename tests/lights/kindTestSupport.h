/*
 * Spec 041, Phase 4: the support header of the analytic-kind tests (tasks.md T037 to T041): no renderer, no shading call. A kind is created from the
 * registry by name with a parameter list, queried through its table (the host is nullptr: an analytic kind must not need one), and compared with closed
 * forms computed HERE, in double, from sources that are not the code under test:
 *   - cornerRectIrradiance: the form factor of a rectangle seen from a point above one of its corners, receiver parallel (Lambert, 1760; Hottel);
 *   - lambertPolygonIrradiance: E / Le = 1/2 * sum_i theta_i (N . Gamma_i) for a planar polygon wholly above the receiver's horizon (Lambert; Nusselt's
 *     analogue; the polygon formula of Arvo 1995, "The irradiance Jacobian for partially occluded polyhedral sources");
 *   - triangleSolidAngle: Van Oosterom and Strakosh 1983, tan(Omega/2) = a.(b x c) / (1 + a.b + b.c + c.a);
 *   - the RISpec 3.2 standard light shaders (Appendix A: pointlight, spotlight, distantlight) in double.
 * The float tolerances below are derived, not chosen by eye: kFloatTol is four units of FLT_EPSILON (an expression of a few float operations,
 * each within half an ulp), kSumTol sixteen (the sum of a stored value, a stored density and a stored cosine, each rounded to float).
 */
#ifndef TESTS_LIGHTS_KIND_TEST_SUPPORT_H
#define TESTS_LIGHTS_KIND_TEST_SUPPORT_H

#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "common/sampling.h"
#include "lightAbi.h"
#include "lightHarness.h"
#include "lightRegistry.h"
#include "mcStats.h"

namespace lighttest::kind {

    inline constexpr double kPi = 3.14159265358979323846;
    inline constexpr double kFloatTol = 4.0 * FLT_EPSILON; // a closed form that takes a few float operations
    inline constexpr double kSumTol = 16.0 * FLT_EPSILON;  // a mean of terms made of three stored floats

    // ---- vectors (double) -------------------------------------------------------------------------------------------------------

    using V3 = std::array<double, 3>;
    inline V3 operator+(const V3 &a, const V3 &b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
    inline V3 operator-(const V3 &a, const V3 &b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
    inline V3 operator*(double s, const V3 &a) { return {s * a[0], s * a[1], s * a[2]}; }
    inline double dot(const V3 &a, const V3 &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
    inline V3 cross(const V3 &a, const V3 &b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
    inline double length(const V3 &a) { return std::sqrt(dot(a, a)); }
    inline V3 normalize(const V3 &a) { return (1.0 / length(a)) * a; }
    inline V3 vec(const float *p) { return {p[0], p[1], p[2]}; }
    inline V3 vec(const OrLightPoint &p) { return vec(p.P); }

    // ---- closed forms -----------------------------------------------------------------------------------------------------------

    // E / Le at a point at height h above the corner of an a x b rectangle parallel to the receiver: (1/2)[a/sqrt(a^2+h^2) atan(b/sqrt(a^2+h^2)) + the same with a and b swapped]
    inline double cornerRectIrradiance(double a, double b, double h) {
        const double sa = std::sqrt(a * a + h * h), sb = std::sqrt(b * b + h * h);
        return 0.5 * (a / sa * std::atan(b / sa) + b / sb * std::atan(a / sb));
    }

    // E / Le of a planar polygon (any vertex order) wholly above the receiver's horizon at P with normal N
    inline double lambertPolygonIrradiance(const std::vector<V3> &v, const V3 &P, const V3 &N) {
        double sum = 0;
        for (size_t i = 0; i < v.size(); ++i) {
            const V3 a = normalize(v[i] - P), b = normalize(v[(i + 1) % v.size()] - P);
            const double theta = std::acos(std::fmin(1.0, std::fmax(-1.0, dot(a, b))));
            sum += theta * dot(N, normalize(cross(a, b)));
        }
        return std::fabs(0.5 * sum); // the sign is the vertex order's; the polygon is above the horizon, so the irradiance is positive
    }

    // The solid angle of the triangle (p, q, r) seen from P
    inline double triangleSolidAngle(const V3 &P, const V3 &p, const V3 &q, const V3 &r) {
        const V3 a = normalize(p - P), b = normalize(q - P), c = normalize(r - P);
        return 2.0 * std::fabs(std::atan2(dot(a, cross(b, c)), 1.0 + dot(a, b) + dot(b, c) + dot(c, a)));
    }

    // The solid angle of the parallelogram (P0, P0 + e1, P0 + e1 + e2, P0 + e2) seen from P
    inline double parallelogramSolidAngle(const V3 &P, const V3 &P0, const V3 &e1, const V3 &e2) {
        const V3 p1 = P0 + e1, p2 = P0 + e1 + e2, p3 = P0 + e2;
        return triangleSolidAngle(P, P0, p1, p2) + triangleSolidAngle(P, P0, p2, p3);
    }

    // RISpec 3.2 smoothstep(a, b, x): the cubic Hermite step, 0 below a and 1 above b
    inline double smoothstep(double a, double b, double x) {
        const double t = std::fmin(1.0, std::fmax(0.0, (x - a) / (b - a)));
        return t * t * (3.0 - 2.0 * t);
    }

    // The RISpec 3.2 spotlight's attenuation (before the intensity and the colour) at a point P: 0 outside the cone, else
    // pow(cosangle, beta) smoothstep(cos(cone), cos(cone - delta), cosangle) / r^2. `inside` is false outside the cone (illuminate's cone test).
    inline double spotAttenuation(const V3 &from, const V3 &axisUnit, double cone, double delta, double beta, const V3 &P, bool *inside) {
        const V3 L = P - from;
        const double r2 = dot(L, L);
        const double cosangle = dot(L, axisUnit) / std::sqrt(r2);
        *inside = cosangle >= std::cos(cone);
        if (!*inside)
            return 0.0;
        return std::pow(cosangle, beta) / r2 * smoothstep(std::cos(cone), std::cos(cone - delta), cosangle);
    }

    // ---- a keyed random source (test-local keys: no call site of sampling.h is taken) --------------------------------------------

    inline std::vector<float> uniforms(uint64_t seed, int numSamples, int perSample) {
        std::vector<float> u((size_t)numSamples * perSample);
        const openrender::sampling::SubstreamKey key{seed, 0u};
        for (int i = 0; i < numSamples; ++i)
            for (int k = 0; k < perSample; ++k)
                u[(size_t)i * perSample + k] = openrender::sampling::get1D(openrender::sampling::Backend::Independent, key, (uint32_t)k, (uint32_t)i);
        return u;
    }

    // ---- the parameter list of a kind -------------------------------------------------------------------------------------------

    class Params {
        public:
            Params() = default;
            Params(const Params &) = delete; // the list points into store
            Params &operator=(const Params &) = delete;
            Params &f(const char *name, float v) { return add(name, OR_LIGHT_PARAM_FLOAT, {v}); }
            Params &color(const char *name, float r, float g, float b) { return add(name, OR_LIGHT_PARAM_COLOR, {r, g, b}); }
            Params &point(const char *name, float x, float y, float z) { return add(name, OR_LIGHT_PARAM_POINT, {x, y, z}); }
            Params &vector(const char *name, float x, float y, float z) { return add(name, OR_LIGHT_PARAM_VECTOR, {x, y, z}); }
            // a parameter whose declared count is not the number of values (or whose type is not the one the kind expects): `count` is what the record says
            Params &raw(const char *name, int type, int count, std::initializer_list<float> values) {
                add(name, type, values);
                list_.back().count = count;
                return *this;
            }
            const OrLightParam *data() const { return list_.data(); }
            int size() const { return (int)list_.size(); }

        private:
            Params &add(const char *name, int type, std::initializer_list<float> values) {
                store_.emplace_back(values);
                list_.push_back(OrLightParam{name, type, (int)values.size(), store_.back().data()});
                return *this;
            }
            std::vector<std::vector<float>> store_; // an inner vector keeps its buffer when the outer one grows
            std::vector<OrLightParam> list_;
    };

    // An instance of a registered kind, destroyed with the object. The host is nullptr: the analytic kinds need none.
    class Kind {
        public:
            Kind(const char *name, const Params &p = Params()) {
                table = openrender::shading::findLightKind(name);
                if (table != nullptr)
                    instance = table->create(p.size(), p.data());
            }
            ~Kind() {
                if (table != nullptr && instance != nullptr)
                    table->destroy(instance);
            }
            Kind(const Kind &) = delete;
            Kind &operator=(const Kind &) = delete;
            bool ok() const { return table != nullptr && instance != nullptr; }
            // the frame's world bound, for the kinds whose emission needs it (distant, environment)
            void prepare(const V3 &worldMin, const V3 &worldMax, uint32_t frame = 0, uint32_t seed = 0) {
                OrLightFrameView view;
                std::memset(&view, 0, sizeof(view));
                for (int k = 0; k < 3; ++k) {
                    view.worldMin[k] = (float)worldMin[k];
                    view.worldMax[k] = (float)worldMax[k];
                }
                view.frame = frame;
                view.seed = seed;
                view.numChannels = 3;
                table->prepare(instance, nullptr, &view);
            }
            const OrLightKindTable *table = nullptr;
            OrLightInstance *instance = nullptr;
    };

    // ---- a direct query ---------------------------------------------------------------------------------------------------------

    constexpr uint8_t kUnwritten = 0xEE; // what an output the kind did not write still holds

    struct DirectOut {
            int n = 0;
            std::vector<uint8_t> status, lightClass, measure;
            std::vector<uint32_t> flags;
            std::vector<float> wi, contribution, opacity, distance, pdf, nonDiffuse, nonSpecular;
            std::vector<OrLightPoint> point;
            std::vector<int> ordinal, category, first, count;
            // the entry of point i; -1 when the kind wrote none or not exactly one
            int entry(int i) const { return (first[i] >= 0 && first[i] < n && count[i] == 1) ? first[i] : -1; }
            V3 wiOf(int e) const { return vec(&wi[3 * (size_t)e]); }
            V3 contributionOf(int e) const { return vec(&contribution[3 * (size_t)e]); }
    };

    // One entry per point is the capacity: an analytic kind writes one entry per point
    inline DirectOut sampleDirect(Kind &k, const std::vector<float> &P, const std::vector<float> &Ns, const std::vector<float> &u) {
        DirectOut o;
        o.n = (int)(P.size() / 3);
        const size_t n = (size_t)o.n;
        o.status.assign(n, kUnwritten);
        o.lightClass.assign(n, kUnwritten);
        o.measure.assign(n, kUnwritten);
        o.flags.assign(n, 0xDEADBEEFu);
        o.wi.assign(3 * n, -777.0f);
        o.contribution.assign(3 * n, -777.0f);
        o.opacity.assign(3 * n, -777.0f);
        o.distance.assign(n, -777.0f);
        o.pdf.assign(n, -777.0f);
        o.nonDiffuse.assign(n, -777.0f);
        o.nonSpecular.assign(n, -777.0f);
        o.point.assign(n, OrLightPoint{});
        o.ordinal.assign(n, -777);
        o.category.assign(n, -777);
        o.first.assign(n, -1);
        o.count.assign(n, -1);
        std::vector<float> time(n, 0.0f);
        OrLightRefBatch ref;
        std::memset(&ref, 0, sizeof(ref));
        ref.n = o.n;
        ref.P = P.data();
        ref.Ns = Ns.data();
        ref.time = time.data();
        OrDirectSamples s;
        std::memset(&s, 0, sizeof(s));
        s.status = o.status.data();
        s.lightClass = o.lightClass.data();
        s.measure = o.measure.data();
        s.flags = o.flags.data();
        s.wi = o.wi.data();
        s.contribution = o.contribution.data();
        s.opacity = o.opacity.data();
        s.distance = o.distance.data();
        s.pdf = o.pdf.data();
        s.point = o.point.data();
        s.ordinal = o.ordinal.data();
        s.category = o.category.data();
        s.nonDiffuse = o.nonDiffuse.data();
        s.nonSpecular = o.nonSpecular.data();
        s.first = o.first.data();
        s.count = o.count.data();
        s.capacity = o.n;
        k.table->sampleDirect(k.instance, nullptr, &ref, u.data(), &s);
        return o;
    }

    inline std::vector<float> repeat3(const V3 &v, int n) {
        std::vector<float> a((size_t)n * 3);
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k)
                a[(size_t)i * 3 + k] = (float)v[k];
        return a;
    }

    // The density of given (light point, direction) pairs from the reference points (one batch)
    struct PdfOut {
            std::vector<float> pdf;
            std::vector<uint8_t> measure;
    };
    inline PdfOut pdfDirect(Kind &k, const std::vector<float> &P, const std::vector<float> &Ns, const std::vector<OrLightPoint> &points, const std::vector<float> &wi) {
        PdfOut o;
        const size_t n = P.size() / 3;
        o.pdf.assign(n, -777.0f);
        o.measure.assign(n, kUnwritten);
        std::vector<float> time(n, 0.0f);
        OrLightRefBatch ref;
        std::memset(&ref, 0, sizeof(ref));
        ref.n = (int)n;
        ref.P = P.data();
        ref.Ns = Ns.data();
        ref.time = time.data();
        k.table->pdfDirect(k.instance, nullptr, &ref, points.data(), wi.data(), o.pdf.data(), o.measure.data());
        return o;
    }

    // ---- an emission query ------------------------------------------------------------------------------------------------------

    struct EmissionOut {
            int n = 0;
            std::vector<uint8_t> status, positionMeasure, directionMeasure;
            std::vector<uint32_t> flags;
            std::vector<float> origin, direction, Le, pdfPosition, pdfDirection;
            std::vector<OrLightPoint> point;
    };

    // u holds 4 numbers per sample; time is 0 and the keys are the sample indices (the analytic kinds ignore both)
    inline EmissionOut sampleEmission(Kind &k, const std::vector<float> &u) {
        EmissionOut o;
        o.n = (int)(u.size() / 4);
        const size_t n = (size_t)o.n;
        o.status.assign(n, kUnwritten);
        o.positionMeasure.assign(n, kUnwritten);
        o.directionMeasure.assign(n, kUnwritten);
        o.flags.assign(n, 0xDEADBEEFu);
        o.origin.assign(3 * n, -777.0f);
        o.direction.assign(3 * n, -777.0f);
        o.Le.assign(3 * n, -777.0f);
        o.pdfPosition.assign(n, -777.0f);
        o.pdfDirection.assign(n, -777.0f);
        o.point.assign(n, OrLightPoint{});
        std::vector<float> time(n, 0.0f);
        std::vector<uint64_t> keys(n);
        for (size_t i = 0; i < n; ++i)
            keys[i] = i;
        OrEmissionSamples s;
        std::memset(&s, 0, sizeof(s));
        s.status = o.status.data();
        s.positionMeasure = o.positionMeasure.data();
        s.directionMeasure = o.directionMeasure.data();
        s.flags = o.flags.data();
        s.origin = o.origin.data();
        s.direction = o.direction.data();
        s.Le = o.Le.data();
        s.pdfPosition = o.pdfPosition.data();
        s.pdfDirection = o.pdfDirection.data();
        s.point = o.point.data();
        k.table->sampleEmission(k.instance, nullptr, o.n, u.data(), time.data(), keys.data(), &s);
        return o;
    }

    // pdfEmission and evalEmission at the points and directions of a set of samples; the answers are written in the order of the samples
    struct EmissionPdfOut {
            std::vector<float> pdfPosition, pdfDirection, Le;
            std::vector<uint8_t> pdfStatus, evalStatus;
    };
    inline EmissionPdfOut reevaluate(Kind &k, const EmissionOut &s) {
        EmissionPdfOut o;
        const size_t n = (size_t)s.n;
        o.pdfPosition.assign(n, -777.0f);
        o.pdfDirection.assign(n, -777.0f);
        o.Le.assign(3 * n, -777.0f);
        o.pdfStatus.assign(n, kUnwritten);
        o.evalStatus.assign(n, kUnwritten);
        std::vector<float> time(n, 0.0f);
        std::vector<uint64_t> keys(n);
        for (size_t i = 0; i < n; ++i)
            keys[i] = i;
        k.table->pdfEmission(k.instance, nullptr, s.n, s.point.data(), s.direction.data(), o.pdfPosition.data(), o.pdfDirection.data(), o.pdfStatus.data());
        k.table->evalEmission(k.instance, nullptr, s.n, s.point.data(), s.direction.data(), time.data(), keys.data(), o.Le.data(), o.evalStatus.data());
        return o;
    }

    inline bool finite3(const float *p) { return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]); }

} // namespace lighttest::kind

#endif
