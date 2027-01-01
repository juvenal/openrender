/**
 * Project: openRender
 *
 * File: filmDouble.h
 *
 * Description:
 *   Spec 064 (hider host interface): the double of the tests of label hider_film. An integrator ("hftest-integrator") whose prepare() runs after
 *   the frame's hiders are built and snapshots what the core gave it (the OrIntegratorFrame) beside what the hiders read (hiderFilm(), the film
 *   the core installed) and the CRenderer layout statics the film describes. A test reads the snapshots after the session.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef FILMDOUBLE_H
#define FILMDOUBLE_H

#include <cstdint>
#include <vector>

#include "transport/film.h"
#include "transport/integratorAbi.h"

#define FILM_DOUBLE_INTEGRATOR "hftest-integrator"

namespace hftest {

    struct SFrameSnapshot {
            OrIntegratorFrame frame = {};

            // the film as the hiders read it
            uint32_t filmStructSize = 0;
            bool haveLayout = false;
            OrFilmLayout layout = {};
            std::vector<int> sampleOrder, compOrder, nonCompOrder; // what layout points at, copied (2n, 4c and 4m ints)
            std::vector<float> defaults;                           // numExtraSamples floats

            // the CRenderer statics the layout describes
            int numExtraChannels = 0, numExtraCompChannels = 0, numExtraNonCompChannels = 0, numExtraSamples = 0;
            const int *pSampleOrder = nullptr, *pCompOrder = nullptr, *pNonCompOrder = nullptr;
            const float *pDefaults = nullptr;
            std::vector<int> sSampleOrder, sCompOrder, sNonCompOrder; // the statics' arrays, copied
            std::vector<float> sDefaults;

            // the film's filter as the hiders read it (spec 064, Phase 4)
            bool haveFilter = false;
            OrFilmFilter filter = {};
            std::vector<float> kernel; // what filter.kernel points at: kernelFloats floats, copied

            // the CRenderer statics the filter describes
            float sWidth = 0, sHeight = 0;
            int sMode = -1, sXSamples = 0, sYSamples = 0, sXOffset = 0, sYOffset = 0;
            const float *pKernel = nullptr;
            bool sFunctionSet = false;
            bool sameFunction = false;                   // the film's function is the static's (same pointer)
            std::vector<float> sKernel;                  // the static's kernel, copied (the same size)
            std::vector<float> filmResponse, staticResponse; // both functions on the same points (the film's answers what the static does)
    };

    std::vector<SFrameSnapshot> &snapshots(); // one per prepare, in order
    void clearSnapshots();

} // namespace hftest

#endif
