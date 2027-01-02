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

#include "common/diagnostics.h"
#include "common/os.h"
#include "common/portable_io.h"
#include "renderer.h"

namespace {

    // The function of a film when the frame has no pixel filter function (the options always carry one: this keeps the film's rule that it is never NULL)
    float noFilter(float, float, float, float) {
        return 0.0f;
    }

    // The deep shadow tile (spec 064, Phase 5): what CStochastic::deepShadowCompute() did with the file, its lock and its index, written once here. The
    // tile's place is taken under the lock at beginTile and the lock is held to endTile, so the tiles are in the file in the order the threads took the lock
    int64_t beginTile(void *) {
        if (CRenderer::deepShadowFile == NULL)
            return -1;
        osLock(CRenderer::deepShadowMutex);
        return ftell(CRenderer::deepShadowFile);
    }

    // A failed write is one error, no index entry; the lock is released either way
    int endTile(void *, int64_t position, int tileIndex, const float *data, int64_t numFloats) {
        int status = 0;

        if (!writeFloat32Array(CRenderer::deepShadowFile, data, (size_t)numFloats)) {
            error(CODE_SYSTEM, "Failed to write deep shadow tile %d\n", tileIndex);
            status = 1;
        }
        else {
            // Record the index in the file
            //	we now save sizes too in order to support arbitrary bucket orders
            //	indices are now bucket starts
            CRenderer::deepShadowIndex[tileIndex] = (int)position;
            CRenderer::deepShadowIndex[tileIndex + CRenderer::xBuckets * CRenderer::yBuckets] = ftell(CRenderer::deepShadowFile) - (int)position;
        }

        osUnlock(CRenderer::deepShadowMutex);
        return status;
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

    // The deep output is the hiders' film only (research R7, Q6): the films a render call is given are built elsewhere with a null one. The threshold is
    // the one the display parameter (or the option) gave, a copy taken now
    f.deep = OrFilmDeepOutput{sizeof(OrFilmDeepOutput), nullptr, CRenderer::tsmThreshold, beginTile, endTile};

    f.film = OrTransportFilm{sizeof(OrTransportFilm), nullptr, nullptr, &f.layout, &f.filter, CRenderer::deepShadowFile != NULL ? &f.deep : nullptr};
}
