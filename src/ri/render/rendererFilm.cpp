/**
 * Project: openRender
 *
 * File: rendererFilm.cpp
 *
 * Description:
 *   The frame's film description (spec 064): see rendererFilm.h. The only place the display set-up's layout statics and the pixel filter statics are read to describe the film.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rendererFilm.h"

#include "renderer.h"

namespace {

    // The function of a film when the frame has no pixel filter function (the options always carry one: this keeps the film's rule that it is never NULL)
    float noFilter(float, float, float, float) {
        return 0.0f;
    }

    CFrameFilm theFilm;

} // namespace

CFrameFilm &frameFilm() {
    return theFilm;
}

void buildFrameFilm() {
    CFrameFilm &f = theFilm;

    f.layout = OrFilmLayout{sizeof(OrFilmLayout),
                            CRenderer::numExtraChannels,
                            CRenderer::numExtraCompChannels,
                            CRenderer::numExtraNonCompChannels,
                            CRenderer::sampleOrder,
                            CRenderer::compChannelOrder,
                            CRenderer::nonCompChannelOrder,
                            CRenderer::sampleDefaults};

    // The mode is the value of COptions::FILTER_MODE_PRECOMPUTED (0) or FILTER_MODE_CONTINUOUS (1); the kernel is the core's own array (renderer.cpp, beginFrame)
    f.filter = OrFilmFilter{sizeof(OrFilmFilter),
                            CRenderer::pixelFilterWidth,
                            CRenderer::pixelFilterHeight,
                            CRenderer::pixelFilterMode,
                            CRenderer::pixelFilterKernel,
                            CRenderer::pixelFilter != nullptr ? CRenderer::pixelFilter : noFilter};

    f.film = OrTransportFilm{sizeof(OrTransportFilm), nullptr, nullptr, &f.layout, &f.filter, nullptr};
}
