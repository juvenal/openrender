/**
 * Project: openRender
 *
 * File: rendererFilm.cpp
 *
 * Description:
 *   The frame's film description (spec 064): see rendererFilm.h. The only place the display set-up's layout statics are read to describe the film.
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

    // The filter of a film whose filter description is not built yet (Phase 4 of spec 064 fills it from the pixel filter statics): a defined function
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

    f.filter = OrFilmFilter{sizeof(OrFilmFilter), 0.0f, 0.0f, 0, nullptr, noFilter};

    f.film = OrTransportFilm{sizeof(OrTransportFilm), nullptr, nullptr, &f.layout, &f.filter, nullptr};
}
