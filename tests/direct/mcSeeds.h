/*
 * Spec 042 (direct integrator), tasks.md T019: the 30-seed driver of the Monte Carlo tests.
 *
 * The method is spec 039's and 041's (tasks.md "Monte Carlo tolerances"): N batches, one per frame seed; sigma is measured over them; the
 * check is |mean - expected| <= 5 sigma / sqrt(N) (tests/lights/mcStats.h, used as it is and not copied), and the bound must itself be small
 * against the value it checks. N, sigma, the mean and the bound are printed and recorded in validation.md at the first measurement; none is
 * set by eye and none is widened afterwards. Header only.
 *
 * A seed is the value of `Option "sampling" "int seed"` of a frame: batch i runs with the seed kSeedBase + i, so a rerun repeats bit for bit and
 * a new test never reuses another's list by accident (kSeedBase is the spec's own).
 */
#ifndef TESTS_DIRECT_MC_SEEDS_H
#define TESTS_DIRECT_MC_SEEDS_H

#include <cstdint>
#include <functional>

#include "mcStats.h"

namespace directtest {

    inline constexpr int kSeedCount = 30;          // N of the conventions
    inline constexpr uint32_t kSeedBase = 0x04200; // seed of batch 0: 042 in the spec's own range

    inline uint32_t seedOf(int batch) { return kSeedBase + (uint32_t)batch; }

    // Runs `estimate(seed)` for the kSeedCount seeds and checks the estimates against `expected` (mcCheck: the mean within 5 sigma / sqrt(N) AND
    // the bound within the cap, 2% of |expected| by default). Prints one line with N, sigma, the mean, the bound and the limit.
    inline lighttest::McResult mcCheckSeeds(const char *file, int line, const char *what, const std::function<double(uint32_t)> &estimate, double expected, const lighttest::McCap &cap = lighttest::McCap()) {
        return lighttest::mcCheck(file, line, what, kSeedCount, [&](int i) { return estimate(seedOf(i)); }, expected, cap);
    }

} // namespace directtest

#define DR_MC_CHECK_SEEDS(what, estimate, expected) directtest::mcCheckSeeds(__FILE__, __LINE__, what, estimate, expected)
#define DR_MC_CHECK_SEEDS_CAP(what, estimate, expected, cap) directtest::mcCheckSeeds(__FILE__, __LINE__, what, estimate, expected, cap)

#endif
