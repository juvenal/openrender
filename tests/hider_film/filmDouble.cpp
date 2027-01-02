/**
 * Project: openRender
 *
 * File: filmDouble.cpp
 *
 * Description:
 *   Spec 064 (hider host interface): the integrator double of filmDouble.h. Names CRenderer statics, as a test may.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "filmDouble.h"

#include <mutex>

#include "hiderHost.h"
#include "renderer.h"
#include "transport/capability.h"
#include "transport/integratorAbi.hpp"
#include "transport/transportServices.h" // OrRenderWork

namespace hftest {

    namespace {

        std::vector<SFrameSnapshot> gSnapshots;
        std::vector<SRenderCall> gRenderCalls;
        std::mutex gRenderMutex;

        template <typename T>
        std::vector<T> copyOf(const T *p, int n) {
            return (p != nullptr && n > 0) ? std::vector<T>(p, p + n) : std::vector<T>();
        }

        OrIntegratorInstance *createDouble(void) {
            static int token;
            return reinterpret_cast<OrIntegratorInstance *>(&token);
        }

        void destroyDouble(OrIntegratorInstance *) {}

        OrStatus configureDouble(OrIntegratorInstance *, const OrIntegratorSettings *, int *) {
            return OR_STATUS_OK;
        }

        OrStatus prepareDouble(OrIntegratorInstance *, const OrTransportHost *, const OrIntegratorFrame *frame) {
            SFrameSnapshot s;
            s.frame = *frame;

            const OrTransportFilm &film = hiderFilm();
            s.filmStructSize = film.structSize;
            if (film.layout != nullptr) {
                s.haveLayout = true;
                s.layout = *film.layout;
                s.sampleOrder = copyOf(film.layout->sampleOrder, 2 * film.layout->numExtraChannels);
                s.compOrder = copyOf(film.layout->compChannelOrder, 4 * film.layout->numExtraCompChannels);
                s.nonCompOrder = copyOf(film.layout->nonCompChannelOrder, 4 * film.layout->numExtraNonCompChannels);
                s.defaults = copyOf(film.layout->sampleDefaults, CRenderer::numExtraSamples);
            }

            s.filmLayoutPtr = film.layout;
            s.filmFilterPtr = film.filter;
            if (film.deepOutput != nullptr) {
                s.haveDeepOutput = true;
                s.filmDeepStructSize = film.deepOutput->structSize;
                s.deepThreshold = film.deepOutput->threshold;
                s.deepHasFunctions = film.deepOutput->beginTile != nullptr && film.deepOutput->endTile != nullptr;
            }
            s.sDeepFile = CRenderer::deepShadowFile != nullptr;
            s.sTsmThreshold = CRenderer::tsmThreshold;

            s.numExtraChannels = CRenderer::numExtraChannels;
            s.numExtraCompChannels = CRenderer::numExtraCompChannels;
            s.numExtraNonCompChannels = CRenderer::numExtraNonCompChannels;
            s.numExtraSamples = CRenderer::numExtraSamples;
            s.pSampleOrder = CRenderer::sampleOrder;
            s.pCompOrder = CRenderer::compChannelOrder;
            s.pNonCompOrder = CRenderer::nonCompChannelOrder;
            s.pDefaults = CRenderer::sampleDefaults;
            s.sSampleOrder = copyOf(CRenderer::sampleOrder, 2 * CRenderer::numExtraChannels);
            s.sCompOrder = copyOf(CRenderer::compChannelOrder, 4 * CRenderer::numExtraCompChannels);
            s.sNonCompOrder = copyOf(CRenderer::nonCompChannelOrder, 4 * CRenderer::numExtraNonCompChannels);
            s.sDefaults = copyOf(CRenderer::sampleDefaults, CRenderer::numExtraSamples);

            if (film.filter != nullptr) {
                s.haveFilter = true;
                s.filter = *film.filter;
                s.sWidth = CRenderer::pixelFilterWidth;
                s.sHeight = CRenderer::pixelFilterHeight;
                s.sMode = CRenderer::pixelFilterMode;
                s.sXSamples = CRenderer::pixelXsamples;
                s.sYSamples = CRenderer::pixelYsamples;
                s.sXOffset = CRenderer::xSampleOffset;
                s.sYOffset = CRenderer::ySampleOffset;
                s.pKernel = CRenderer::pixelFilterKernel;
                s.sFunctionSet = CRenderer::pixelFilter != nullptr;
                s.sameFunction = film.filter->function == CRenderer::pixelFilter;
                const int kernelFloats = (s.sXSamples + 2 * s.sXOffset) * (s.sYSamples + 2 * s.sYOffset);
                s.kernel = copyOf(film.filter->kernel, kernelFloats);
                s.sKernel = copyOf(CRenderer::pixelFilterKernel, kernelFloats);
                if (film.filter->function != nullptr && CRenderer::pixelFilter != nullptr) {
                    const float points[5][2] = {{0.0f, 0.0f}, {0.3f, -0.2f}, {-0.7f, 0.5f}, {1.1f, 0.9f}, {-1.4f, -1.2f}};
                    for (const auto &pt : points) {
                        s.filmResponse.push_back(film.filter->function(pt[0], pt[1], s.sWidth, s.sHeight));
                        s.staticResponse.push_back(CRenderer::pixelFilter(pt[0], pt[1], s.sWidth, s.sHeight));
                    }
                }
            }

            gSnapshots.push_back(std::move(s));
            return OR_STATUS_OK;
        }

        void finishDouble(OrIntegratorInstance *, const OrTransportHost *) {}

        // The render slot of the second double: records the film it is given and lights nothing (the samples keep what the hider gave them)
        OrStatus renderDouble(OrIntegratorInstance *, const OrTransportHost *, const OrRenderWork *work) {
            SRenderCall c;
            c.numSamples = work->n;
            if (work->film != nullptr) {
                c.haveFilm = true;
                c.filmStructSize = work->film->structSize;
                c.layout = work->film->layout;
                c.filter = work->film->filter;
                c.deepOutput = work->film->deepOutput;
                c.layoutEqualsHiders = work->film->layout == hiderFilm().layout;
                c.filterEqualsHiders = work->film->filter == hiderFilm().filter;
            }
            std::lock_guard<std::mutex> lock(gRenderMutex);
            gRenderCalls.push_back(c);
            return OR_STATUS_OK;
        }

        const OrIntegratorTable *doubleTable() {
            static const OrIntegratorTable table = {{sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION},
                                                    FILM_DOUBLE_INTEGRATOR,
                                                    nullptr,
                                                    0,
                                                    nullptr,
                                                    0,
                                                    nullptr,
                                                    0,
                                                    createDouble,
                                                    destroyDouble,
                                                    configureDouble,
                                                    prepareDouble,
                                                    finishDouble,
                                                    nullptr};
            return &table;
        }

        const OrIntegratorTable *renderDoubleTable() {
            static const OrIntegratorTable table = {{sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION},
                                                    FILM_DOUBLE_RENDER_INTEGRATOR,
                                                    nullptr,
                                                    0,
                                                    nullptr,
                                                    0,
                                                    nullptr,
                                                    0,
                                                    createDouble,
                                                    destroyDouble,
                                                    configureDouble,
                                                    prepareDouble,
                                                    finishDouble,
                                                    renderDouble};
            return &table;
        }

    } // namespace

    std::vector<SFrameSnapshot> &snapshots() {
        return gSnapshots;
    }

    std::vector<SRenderCall> &renderCalls() {
        return gRenderCalls;
    }

    void clearSnapshots() {
        gSnapshots.clear();
        gRenderCalls.clear();
    }

} // namespace hftest

OR_REGISTER_INTEGRATOR(hftest::doubleTable)
OR_REGISTER_INTEGRATOR(hftest::renderDoubleTable)
