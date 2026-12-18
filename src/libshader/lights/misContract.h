/**
 * Project: openRender
 *
 * File: misContract.h
 *
 * Description:
 *   The MIS pdf contract (spec 042, contracts/mis-pdf.md sections 1 to 3; FR-034): the conversion from the area density a bound light reports
 *   (measure AREA, p_A on the emitter) to the solid-angle density a BSDF density is compared with, and the power heuristic that weighs a light
 *   sample against a BSDF sample. Header only, pure, no state; Shading's light directory, which the Transport domain and spec 062 read.
 *
 *   solidAngleFromArea(pA, r2, cosLight) is pA * r2 / |cosLight|, 0 when pA or cosLight is 0, and never infinite. powerHeuristic(pa, pb) is
 *   pa^2 / (pa^2 + pb^2), written as a ratio so that no square overflows: 1 when pb is 0 and pa is positive, 0 when pa is 0, and a value in [0, 1]
 *   for every finite input. For finite positive pa and pb the two weights of a pair sum to one within an ulp. weights() applies the delta rules:
 *   a delta light has weight {1, 0} (no BSDF companion exists), a delta lobe has {0, 1} (light sampling never evaluates it), a zero density
 *   contributes 0. No input, finite or zero, produces NaN or infinity.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef MISCONTRACT_H
#define MISCONTRACT_H

#include <cfloat>
#include <cmath>

namespace openrender::shading::mis {

    // pA * r2 / |cosLight|: the solid-angle density of a point drawn by area; 0 when pA or cosLight is 0 or an input is not a number, never infinite
    inline float solidAngleFromArea(float pA, float r2, float cosLight) {
        const double c = std::fabs(static_cast<double>(cosLight));
        if (!(pA > 0.0f) || !(r2 >= 0.0f) || !(c > 0.0)) // also false for NaN
            return 0.0f;
        const double p = static_cast<double>(pA) * static_cast<double>(r2) / c;
        if (!(p < static_cast<double>(FLT_MAX)))
            return FLT_MAX;
        return static_cast<float>(p);
    }

    // pa^2 / (pa^2 + pb^2) through the ratio of the smaller to the larger, so that it overflows nowhere
    inline float powerHeuristic(float pa, float pb) {
        if (!(pa > 0.0f)) // 0, negative or NaN: this strategy did not produce the sample
            return 0.0f;
        if (!(pb > 0.0f))
            return 1.0f;
        if (pa >= pb) {
            const float r = pb / pa;
            return 1.0f / (1.0f + r * r);
        }
        const float r = pa / pb;
        const float r2 = r * r;
        return r2 / (1.0f + r2);
    }

    struct Weights {
            float light, bsdf;
    };

    // The weights of the two strategies for one direction: pLight and pBsdf are solid-angle densities (ignored for a delta), the flags say which of the two is a delta
    inline Weights weights(float pLight, bool deltaLight, float pBsdf, bool deltaLobe) {
        if (deltaLight)
            return {1.0f, 0.0f};
        if (deltaLobe)
            return {0.0f, 1.0f};
        return {powerHeuristic(pLight, pBsdf), powerHeuristic(pBsdf, pLight)};
    }

} // namespace openrender::shading::mis

#endif
