/*
 * Spec 042, Phase 6: what the parity and plastic tests share (header only).
 *
 *   blockMetric       the visual tests' metric on two float images of a session: 8 x 8 block averages of the 8-bit values, the largest per-channel absolute
 *                     difference of any block (the same figure Direct_PlasticMeasure_raytrace prints, and tests/visual/test_hider_parity.cpp computes from TIFFs)
 *   threshold files   tests/direct/parity/thresholds.txt (one row per measured comparison: key, mean, sigma, max, threshold, then a comment) and
 *                     tests/direct/parity/plastic_full_tolerance.txt (one value, then a comment). A missing, empty or unparsable file, or a missing key, is a failure:
 *                     a test must never fall back to a default number.
 */
#ifndef TESTS_DIRECT_PHASE6_SUPPORT_H
#define TESTS_DIRECT_PHASE6_SUPPORT_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

#include "directHarness.h"

namespace directtest {

    constexpr int kMetricBlock = 8;

    // The metric over two square images of `size` pixels; -1 when either is not that size
    inline double blockMetricOf(const SessionResult &a, const SessionResult &b, int size) {
        if (a.width != size || b.width != size || a.height != size || b.height != size)
            return -1.0;
        double worst = 0;
        for (int by = 0; by < size / kMetricBlock; ++by)
            for (int bx = 0; bx < size / kMetricBlock; ++bx)
                for (int c = 0; c < 3; ++c) {
                    double sa = 0, sb = 0;
                    for (int j = 0; j < kMetricBlock; ++j)
                        for (int i = 0; i < kMetricBlock; ++i) {
                            sa += toByte(pixelAt(a, bx * kMetricBlock + i, by * kMetricBlock + j, c));
                            sb += toByte(pixelAt(b, bx * kMetricBlock + i, by * kMetricBlock + j, c));
                        }
                    worst = std::max(worst, std::fabs(sa - sb) / (kMetricBlock * kMetricBlock));
                }
        return worst;
    }

    struct Threshold {
            bool found = false;
            double mean = 0, sigma = 0, max = 0, value = 0;
    };

    // The row `key` of tests/direct/parity/thresholds.txt; found is false when the file is missing or empty, or has no such row (the caller fails)
    inline Threshold thresholdFor(const std::string &key) {
        Threshold t;
        const std::string text = readSourceFile("tests/direct/parity/thresholds.txt");
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#')
                continue;
            std::istringstream row(line);
            std::string name;
            double mean = 0, sigma = 0, max = 0, value = 0;
            if (row >> name >> mean >> sigma >> max >> value && name == key) {
                t.found = value > 0;
                t.mean = mean;
                t.sigma = sigma;
                t.max = max;
                t.value = value;
                return t;
            }
        }
        return t;
    }

    // The approved full-material tolerance (T081, decision M6): the first number of tests/direct/parity/plastic_full_tolerance.txt; 0 when it cannot be read
    inline double plasticFullTolerance() {
        const std::string text = readSourceFile("tests/direct/parity/plastic_full_tolerance.txt");
        if (text.empty())
            return 0.0;
        char *end = nullptr;
        const double v = std::strtod(text.c_str(), &end);
        return end != text.c_str() && v > 0 ? v : 0.0;
    }

} // namespace directtest

#endif
