/*
 * Spec 041 (light service), tasks.md T018: the Monte Carlo helper of the light_service tests (the method of spec 035's BSDF tests).
 *
 * A check runs N independent batches, each batch gives one estimate; sigma is the sample standard deviation of the N estimates, and the
 * check is |mean - expected| <= k sigma / sqrt(N) with k = 5. N, sigma, the mean and the bound are printed: no tolerance is set by eye
 * and none is widened afterwards. Header only.
 */
#ifndef TESTS_LIGHTS_MC_STATS_H
#define TESTS_LIGHTS_MC_STATS_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "lightHarness.h"

namespace lighttest {

    inline constexpr double kMcSigmas = 5.0; // the k of the bound: |mean - expected| <= k sigma / sqrt(N)

    struct McResult {
            int n = 0;
            double mean = 0, sigma = 0, bound = 0, deviation = 0, expected = 0;
            bool ok = false;
    };

    // The statistics of N batch estimates against `expected`. Fewer than 2 batches, or a non-finite estimate, is a failure; a zero sigma
    // leaves a zero bound, so the mean must equal `expected` exactly.
    inline McResult mcEvaluate(const std::vector<double> &estimates, double expected) {
        McResult r;
        r.n = (int)estimates.size();
        r.expected = expected;
        if (r.n < 2)
            return r;
        double sum = 0;
        for (double e : estimates) {
            if (!std::isfinite(e))
                return r;
            sum += e;
        }
        r.mean = sum / r.n;
        double ss = 0;
        for (double e : estimates)
            ss += (e - r.mean) * (e - r.mean);
        r.sigma = std::sqrt(ss / (r.n - 1));
        r.bound = kMcSigmas * r.sigma / std::sqrt((double)r.n);
        r.deviation = std::fabs(r.mean - expected);
        r.ok = r.deviation <= r.bound;
        return r;
    }

    // Runs `batch(i)` for i in [0, n) and checks the estimates against `expected`; prints one line with N, sigma, the mean and the bound
    inline McResult mcCheck(const char *file, int line, const char *what, int n, const std::function<double(int)> &batch, double expected) {
        std::vector<double> estimates;
        estimates.reserve((size_t)(n > 0 ? n : 0));
        for (int i = 0; i < n; ++i)
            estimates.push_back(batch(i));
        const McResult r = mcEvaluate(estimates, expected);
        std::printf("  MC %s: N=%d sigma=%.6g mean=%.9g expected=%.9g |dev|=%.6g bound=%.6g (%.0f sigma/sqrt(N)) %s\n", what, r.n, r.sigma, r.mean, r.expected, r.deviation, r.bound,
                    kMcSigmas, r.ok ? "ok" : "FAIL");
        if (!r.ok) {
            char text[256];
            std::snprintf(text, sizeof(text), "%s: |mean - expected| = %.6g exceeds %.6g (N=%d, sigma=%.6g)", what, r.deviation, r.bound, r.n, r.sigma);
            fail(file, line, text);
        }
        return r;
    }

    // A stratified quadrature over the unit sphere of the directions: the integral of f(direction) d(omega), which is 1 for a density that
    // covers its domain. The sphere is cut into nz x nphi strata equal in solid angle (z = cos theta in [-1, 1], phi in [0, 2 pi)); one
    // direction is taken per stratum, at its centre (jitter 0) or at a position from a fixed hash of (stratum, seed) (jitter 1), so a
    // run repeats bit for bit. The strata are equal in solid angle, so the integral is 4 pi times the mean of f.
    inline double integrateSphere(const std::function<double(const double *)> &f, int nz, int nphi, double jitter = 0.0, uint32_t seed = 1) {
        const double pi = 3.14159265358979323846;
        auto hash01 = [](uint32_t x) {
            x ^= x >> 16;
            x *= 0x7feb352du;
            x ^= x >> 15;
            x *= 0x846ca68bu;
            x ^= x >> 16;
            return (double)(x >> 8) / 16777216.0;
        };
        double sum = 0;
        for (int i = 0; i < nz; ++i)
            for (int j = 0; j < nphi; ++j) {
                const uint32_t id = (uint32_t)(i * nphi + j);
                const double ju = 0.5 + jitter * (hash01(id * 2u + seed * 0x9e3779b9u) - 0.5);
                const double jv = 0.5 + jitter * (hash01(id * 2u + 1u + seed * 0x9e3779b9u) - 0.5);
                const double z = -1.0 + 2.0 * (i + ju) / nz;
                const double phi = 2.0 * pi * (j + jv) / nphi;
                const double r = std::sqrt(std::fmax(0.0, 1.0 - z * z));
                const double d[3] = {r * std::cos(phi), r * std::sin(phi), z};
                sum += f(d);
            }
        return 4.0 * pi * sum / ((double)nz * nphi);
    }

} // namespace lighttest

#endif
