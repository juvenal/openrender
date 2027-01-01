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

#include "hiderHost.h"
#include "renderer.h"
#include "transport/capability.h"
#include "transport/integratorAbi.hpp"

namespace hftest {

    namespace {

        std::vector<SFrameSnapshot> gSnapshots;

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

            gSnapshots.push_back(std::move(s));
            return OR_STATUS_OK;
        }

        void finishDouble(OrIntegratorInstance *, const OrTransportHost *) {}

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

    } // namespace

    std::vector<SFrameSnapshot> &snapshots() {
        return gSnapshots;
    }

    void clearSnapshots() {
        gSnapshots.clear();
    }

} // namespace hftest

OR_REGISTER_INTEGRATOR(hftest::doubleTable)
