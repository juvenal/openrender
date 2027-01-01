/**
 * Project: openRender
 *
 * File: hostDouble.cpp
 *
 * Description:
 *   Spec 064 (hider host interface): the doubles of hostDouble.h. Names CRenderer statics, as a test may.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "hostDouble.h"

#include <cstdio>
#include <fstream>

#include "hiderAbi.hpp"
#include "hiderRegistry.h"
#include "renderer.h"
#include "transport/capability.h"

namespace hhtest {

    // ---- CPoison -------------------------------------------------------------------------------------------------

    namespace {

        // A value no real flag word holds, and with the primary-visible bit (1 << 6) clear: a hider that ORs the bit in changes it
        const unsigned kPoisonFlags = 0xA5000000u;
        const long long kPoisonSocket = 987; // a number that is no open descriptor of the test

        int trapCalls = 0;

        // The dispatcher a poisoned frame has: counts the call and answers End, so a hider that still asks the core for work ends instead of hanging
        void trapDispatch(int, SHiderWorkUnit &unit) {
            ++trapCalls;
            unit = SHiderWorkUnit{};
        }

    } // namespace

    CPoison::CPoison(unsigned clusters) : clusters_(clusters) {}

    CPoison::~CPoison() {
        layoutEnd();
        if (createOn_)
            createEnd();
        if (loopOn_)
            loopEnd();
    }

    void CPoison::layoutBegin() {
        if (layoutOn_)
            return;
        layoutOn_ = true;
        savedLayout_ = {CRenderer::numExtraChannels, CRenderer::numExtraCompChannels, CRenderer::numExtraNonCompChannels, CRenderer::sampleOrder,
                        CRenderer::compChannelOrder, CRenderer::nonCompChannelOrder,          CRenderer::sampleDefaults};
        CRenderer::numExtraChannels = 0;
        CRenderer::numExtraCompChannels = 0;
        CRenderer::numExtraNonCompChannels = 0;
        CRenderer::sampleOrder = nullptr;
        CRenderer::compChannelOrder = nullptr;
        CRenderer::nonCompChannelOrder = nullptr;
        CRenderer::sampleDefaults = nullptr;
    }

    void CPoison::layoutEnd() {
        if (!layoutOn_)
            return;
        layoutOn_ = false;
        CRenderer::numExtraChannels = savedLayout_.numExtraChannels;
        CRenderer::numExtraCompChannels = savedLayout_.numExtraCompChannels;
        CRenderer::numExtraNonCompChannels = savedLayout_.numExtraNonCompChannels;
        CRenderer::sampleOrder = savedLayout_.sampleOrder;
        CRenderer::compChannelOrder = savedLayout_.compChannelOrder;
        CRenderer::nonCompChannelOrder = savedLayout_.nonCompChannelOrder;
        CRenderer::sampleDefaults = savedLayout_.sampleDefaults;
    }

    void CPoison::createBegin() {
        createOn_ = true;
        if (clusters_ & kD)
            layoutBegin();
        if (clusters_ & kW) {
            savedFlags_ = CRenderer::raytracingFlags;
            CRenderer::raytracingFlags = kPoisonFlags;
        }
    }

    void CPoison::createEnd() {
        createOn_ = false;
        if (clusters_ & kD)
            layoutEnd();
        if (clusters_ & kW) {
            if (CRenderer::raytracingFlags != kPoisonFlags)
                reached_.push_back("raytracingFlags (written)");
            CRenderer::raytracingFlags = savedFlags_;
        }
    }

    void CPoison::loopBegin() {
        loopOn_ = true;
        if (clusters_ & kD)
            layoutBegin();
        if (clusters_ & kF) {
            savedDispatch_ = CRenderer::dispatchJob;
            savedRendered_ = static_cast<int>(CRenderer::numRenderedBuckets);
            trapCalls = 0;
            CRenderer::dispatchJob = trapDispatch;
        }
        if (clusters_ & kG) {
            savedNetClient_ = static_cast<long long>(CRenderer::netClient);
            CRenderer::netClient = static_cast<decltype(CRenderer::netClient)>(kPoisonSocket);
        }
    }

    void CPoison::loopEnd() {
        loopOn_ = false;
        if (clusters_ & kD)
            layoutEnd();
        if (clusters_ & kF) {
            if (trapCalls != 0)
                reached_.push_back("dispatchJob (called)");
            // commit() counts every bucket it is given: a hider that called it itself leaves the count moved
            if (static_cast<int>(CRenderer::numRenderedBuckets) != savedRendered_)
                reached_.push_back("commit (called)");
            CRenderer::dispatchJob = savedDispatch_;
        }
        if (clusters_ & kG) {
            // a read of netClient that led to a send ends the process at once ("Connection broken"); a write shows here
            if (static_cast<long long>(CRenderer::netClient) != kPoisonSocket)
                reached_.push_back("netClient (written)");
            CRenderer::netClient = static_cast<decltype(CRenderer::netClient)>(savedNetClient_);
        }
    }

    // ---- CScriptedHost -------------------------------------------------------------------------------------------

    namespace {
        // A filter function that is never null: the continuous-mode box
        float doubleFilterFunction(float, float, float, float) {
            return 1.0f;
        }
    } // namespace

    CScriptedHost::CScriptedHost() {
        layout = {};
        layout.structSize = sizeof(OrFilmLayout);
        filterData = {};
        filterData.structSize = sizeof(OrFilmFilter);
        filterData.function = doubleFilterFunction;
        film = {sizeof(OrTransportFilm), this, nullptr, &layout, &filterData, nullptr}; // a film the default is not equal to
    }

    SHiderWorkUnit CScriptedHost::nextWork(int) {
        std::function<void()> first, last;
        SHiderWorkUnit answer = {};
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++workCalls;
            if (!started_) {
                started_ = true;
                first = onFirstWork;
            }
            if (next_ < script.size()) {
                answer = script[next_++];
            }
            else {
                ++endAnswers;
                if (!ended_) {
                    ended_ = true;
                    last = onEnd;
                }
            }
        }
        if (first)
            first();
        if (last)
            last();
        return answer;
    }

    void CScriptedHost::commitBucket(const SHiderBucketCommit &bucket) {
        std::lock_guard<std::mutex> lock(mutex_);
        commits.push_back({bucket, started_});
    }

    void CScriptedHost::requirePrimaryVisibleRays() {
        std::lock_guard<std::mutex> lock(mutex_);
        ++flagRequests;
        if (started_)
            ++flagRequestsAfterFirstWork;
    }

    // ---- CRecordingHost ------------------------------------------------------------------------------------------

    SHiderWorkUnit CRecordingHost::nextWork(int thread) {
        std::function<void()> first, last;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!started_) {
                started_ = true;
                first = onFirstWork;
            }
        }
        if (first)
            first();
        const SHiderWorkUnit unit = inner_.nextWork(thread);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            work.push_back({thread, unit});
            if (unit.kind == SHiderWorkUnit::End && !ended_) {
                ended_ = true;
                last = onEnd;
            }
        }
        if (last)
            last();
        return unit;
    }

    void CRecordingHost::commitBucket(const SHiderBucketCommit &bucket) {
        const int before = static_cast<int>(CRenderer::numRenderedBuckets);
        inner_.commitBucket(bucket);
        const int after = static_cast<int>(CRenderer::numRenderedBuckets);
        std::lock_guard<std::mutex> lock(mutex_);
        commits.push_back({bucket, before, after});
    }

    void CRecordingHost::requirePrimaryVisibleRays() {
        inner_.requirePrimaryVisibleRays();
        std::lock_guard<std::mutex> lock(mutex_);
        ++flagRequests;
    }

    // ---- the wrapped hiders --------------------------------------------------------------------------------------

    const char *wrappedName(EReal real) {
        static const char *names[kNumReal] = {"hhtest-reyes", "hhtest-zbuffer", "hhtest-raytrace", "hhtest-photon"};
        return names[real];
    }

    const char *realName(EReal real) {
        static const char *names[kNumReal] = {"reyes", "zbuffer", "raytrace", "photon"};
        return names[real];
    }

    namespace {

        SWrapSetup theSetup;
        IHiderHost *previousHost = nullptr;
        const OrTransportFilm *previousFilm = nullptr;
        int alive = 0;

        // The default host and film as the process starts, before any frame
        IHiderHost *const initialHost = &hiderHost();
        const OrTransportFilm *const initialFilm = &hiderFilm();

        const OrHiderTable *realTable(EReal real) {
            switch (real) {
                case kReyes:
                    return orHiderTableReyes();
                case kZbuffer:
                    return orHiderTableZbuffer();
                case kRaytrace:
                    return orHiderTableRaytrace();
                default:
                    return orHiderTablePhoton();
            }
        }

        template <int N>
        OrHiderInstance *wrapCreate(const OrHiderCreateInfo *info) {
            SWrapSetup &w = theSetup;
            const OrHiderTable *real = realTable(static_cast<EReal>(N));

            if (info->thread == 0 && w.mode != SWrapSetup::Pass) {
                previousHost = &hiderHost();
                previousFilm = &hiderFilm();
                if (w.mode == SWrapSetup::Record) {
                    if (w.recorder == nullptr) // one for the session: a frame after the first goes on recording
                        w.recorder = new CRecordingHost(*previousHost);
                    const OrTransportFilm *film = w.makeFilm ? w.makeFilm(*previousFilm) : previousFilm;
                    installHiderHostForTest(w.recorder, film);
                    if (w.poison != nullptr) {
                        w.recorder->onFirstWork = []() { theSetup.poison->loopBegin(); };
                        w.recorder->onEnd = []() { theSetup.poison->loopEnd(); };
                    }
                }
                else if (w.scripted != nullptr) {
                    installHiderHostForTest(w.scripted, &w.scripted->film);
                    if (w.poison != nullptr) {
                        w.scripted->onFirstWork = []() { theSetup.poison->loopBegin(); };
                        w.scripted->onEnd = []() { theSetup.poison->loopEnd(); };
                    }
                }
            }

            w.flagsBeforeCreate.push_back(CRenderer::raytracingFlags);
            if (w.mode != SWrapSetup::Pass && w.poison != nullptr)
                w.poison->createBegin();
            OrHiderInstance *instance = real->create(info);
            if (w.mode != SWrapSetup::Pass && w.poison != nullptr)
                w.poison->createEnd();
            w.flagsAfterCreate.push_back(CRenderer::raytracingFlags);

            if (instance != nullptr) {
                ++w.created;
                ++alive;
            }
            return instance;
        }

        template <int N>
        void wrapDestroy(OrHiderInstance *instance) {
            SWrapSetup &w = theSetup;
            realTable(static_cast<EReal>(N))->destroy(instance);
            ++w.destroyed;
            if (--alive == 0 && w.mode != SWrapSetup::Pass && previousHost != nullptr) {
                installHiderHostForTest(previousHost, previousFilm);
                previousHost = nullptr;
            }
        }

        template <int N>
        const OrHiderTable *wrappedTable() {
            static OrHiderTable table;
            static bool made = false;
            if (!made) {
                table = *realTable(static_cast<EReal>(N));
                table.name = wrappedName(static_cast<EReal>(N));
                table.aliases = nullptr;
                table.numAliases = 0;
                table.create = wrapCreate<N>;
                table.destroy = wrapDestroy<N>;
                made = true;
            }
            return &table;
        }

    } // namespace

    SWrapSetup &setup() {
        return theSetup;
    }

    void resetSetup() {
        delete theSetup.recorder;
        theSetup = SWrapSetup();
        alive = 0;
        previousHost = nullptr;
    }

    IHiderHost *defaultHost() {
        return initialHost;
    }

    const OrTransportFilm *defaultFilm() {
        return initialFilm;
    }

    std::string wrapScene(const std::string &rib, EReal real) {
        const std::string from = std::string("Hider \"") + realName(real) + "\"";
        std::string out = rib;
        size_t at = 0;
        while ((at = out.find(from, at)) != std::string::npos) {
            const std::string to = std::string("Option \"limits\" \"numthreads\" [1]\nHider \"") + wrappedName(real) + "\"";
            out.replace(at, from.size(), to);
            at += to.size();
        }
        return out;
    }

    std::string readText(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    std::vector<std::string> readLines(const std::string &path) {
        std::vector<std::string> out;
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            if (!line.empty() && line[0] != '#')
                out.push_back(line);
        return out;
    }

} // namespace hhtest

OR_REGISTER_HIDER(hhtest::wrappedTable<0>)
OR_REGISTER_HIDER(hhtest::wrappedTable<1>)
OR_REGISTER_HIDER(hhtest::wrappedTable<2>)
OR_REGISTER_HIDER(hhtest::wrappedTable<3>)
