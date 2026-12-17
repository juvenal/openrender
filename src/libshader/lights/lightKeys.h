/**
 * Project: openRender
 *
 * File: lightKeys.h
 *
 * Description:
 *   The keyed draws of the light service (spec 041, contracts/sampling-keys.md; FR-006, FR-007). Header-inline and pure: each helper turns the
 *   identity of a shading point (or of a light subpath), the light and the sample index into the numbers a service entry takes, through spec 039's
 *   sub-streams and the call sites of common/sampling.h (kLightSelectSite to kLightSubpathSite, 0xFF30 to 0xFF33; the block 0xFF30 to 0xFF3F is
 *   spec 041's). The service itself never calls a generator: a consumer with sequences of its own passes its own numbers. Every helper takes the
 *   sampling backend first (CShadingContext::samplingConfig().backend). Every key is a function of (point identity, light, sample index, frame, seed)
 *   only: no counter and no thread index, so the same calls give bit-identical numbers on one thread and on four (SC-006).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTKEYS_H
#define LIGHTKEYS_H

#include <cstdint>

#include "common/sampling.h"

namespace openrender::shading::lightkeys {

    // The constant salt of the subpath root: it keeps the root out of the camera (0xCA3E4A) and cell (0xCE11) families
    inline constexpr uint64_t kSubpathSalt = 0x11A5;

    // The key of the probe ray of sample j of light L is childKey(point, depth + 1, kLightVisibilitySite, lightKey32(L), j)
    inline uint32_t lightKey32(uint64_t key) { return static_cast<uint32_t>(key ^ (key >> 32)); }

    // The identity of a light subpath: no camera, cell or child ancestor, so a root of its own. full == path, no pixel sample (pixelSampleIndex -1,
    // so substream() seeds from `full`, as a cell does). `index` is the consumer's subpath index.
    inline sampling::SampleKey subpathRoot(uint32_t frame, uint32_t seed, uint32_t index) {
        sampling::SampleKey k;
        k.full = sampling::detail::mix(kSubpathSalt, frame, seed, index);
        k.path = k.full;
        k.pixelSampleIndex = -1;
        k.kind = static_cast<uint8_t>(sampling::SampleKind::Cell); // debug only, never hashed: a root with no pixel sample
        return k;
    }

    // The 1D light selection of a direct query at sample j of n: keyed by the point, the sample count and the depth, with no light in the key
    inline float selectDraw(sampling::Backend backend, const sampling::SampleKey &point, uint32_t j, uint32_t n, uint16_t depth) {
        return sampling::drawAt1D(backend, sampling::substream(point, 0, sampling::kLightSelectSite, 0, depth, n), 0, j);
    }

    // The 2D position or direction on the chosen light at sample j of n: the light is in the key
    inline sampling::Sample2D lightDraw(sampling::Backend backend, const sampling::SampleKey &point, uint64_t lightKey, uint32_t j, uint32_t n, uint16_t depth) {
        return sampling::drawAt2D(backend, sampling::substream(point, lightKey, sampling::kLightDirectSite, 0, depth, n), 0, j);
    }

    // A light-subpath start: the selection (no light in its key), then the position and the direction on the chosen light
    struct SubpathDraws {
            sampling::SampleKey root;
            float select;
            sampling::Sample2D position, direction;
    };

    inline SubpathDraws subpathDraws(sampling::Backend backend, uint32_t frame, uint32_t seed, uint32_t index, uint64_t lightKey) {
        SubpathDraws d;
        d.root = subpathRoot(frame, seed, index);
        d.select = sampling::drawAt1D(backend, sampling::substream(d.root, 0, sampling::kLightSubpathSite, 0, 0, 1), 0, 0);
        const sampling::SubstreamKey place = sampling::substream(d.root, lightKey, sampling::kLightSubpathSite, 1, 0, 1);
        d.position = sampling::drawAt2D(backend, place, 0, 0);
        d.direction = sampling::drawAt2D(backend, place, 1, 0);
        return d;
    }

} // namespace openrender::shading::lightkeys

#endif
