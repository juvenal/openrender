/**
 * Project: openRender
 *
 * File: hostDouble.h
 *
 * Description:
 *   Spec 064 (hider host interface): the doubles the tests of label hider_host share.
 *
 *   - CScriptedHost: an IHiderHost with a scripted work list that records every call (the commits, the ray-flag requests, when the
 *     first and the last work request came). It owns a fixed OrTransportFilm.
 *   - CRecordingHost: an IHiderHost that forwards to the host it replaced (the core's) and records what it forwards.
 *   - CPoison: overwrites, by cluster (data-model.md "The 23 names": F work and commit, G send, W ray flags, and from later phases D, E
 *     and H), the CRenderer statics a hider must no longer read, and says which of them a hider reached.
 *   - The wrapped built-in hiders: four registered tables ("hhtest-reyes", "-zbuffer", "-raytrace", "-photon") that copy a built-in
 *     table and install a double host around its create and destroy, so a REAL hider is built and driven by a double. The scene names
 *     the wrapped hider; setup() says which double the next frame gets.
 *
 *   This file names CRenderer statics, as a test may; nothing in src/ names it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef HOSTDOUBLE_H
#define HOSTDOUBLE_H

#include <cstdint>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "hiderHost.h"

namespace hhtest {

    // The poison sets: a call site names the clusters it poisons (research R12; the set grew with the phases and is all six clusters from phase 6)
    enum Cluster : unsigned { kF = 1,
                              kG = 2,
                              kW = 4,
                              kD = 8,
                              kE = 16,
                              kH = 32 };

    ///////////////////////////////////////////////////////////////////////
    // Class				:	CPoison
    // Description			:	Poisons the statics of a set of clusters at the four points of a hider's life that read them
    // Comments				:	createBegin/createEnd bracket the hider's constructor (W), loopBegin/loopEnd the work loop (F, G). Every
    //							overwritten static is restored on the matching End and, whatever happens, by the destructor. reached() lists what a hider
    //							touched, by the name of the static; an empty list is the pass.
    class CPoison {
        public:
            explicit CPoison(unsigned clusters);
            ~CPoison();

            void createBegin();
            void createEnd();
            void loopBegin();
            void loopEnd();

            const std::vector<std::string> &reached() const { return reached_; }
            unsigned clusters() const { return clusters_; }

        private:
            unsigned clusters_;
            bool createOn_ = false, loopOn_ = false;
            unsigned savedFlags_ = 0;
            void (*savedDispatch_)(int, SHiderWorkUnit &) = nullptr;
            long long savedNetClient_ = 0;
            int savedRendered_ = 0;
            bool layoutOn_ = false;
            struct SLayoutStatics {
                    int numExtraChannels, numExtraCompChannels, numExtraNonCompChannels;
                    int *sampleOrder, *compChannelOrder, *nonCompChannelOrder;
                    float *sampleDefaults;
            } savedLayout_ = {};
            void layoutBegin(); // D: the seven layout statics become "no extra channels": counts 0, arrays null
            void layoutEnd();
            bool filterOn_ = false;
            struct SFilterStatics {
                    float width, height;
                    int mode;
                    float *kernel;
                    float (*function)(float, float, float, float);
            } savedFilter_ = {};
            void filterBegin(); // E: the pixel filter statics become a zero extent, the other mode, a null kernel and a null function
            void filterEnd();
            bool deepOn_ = false;
            struct SDeepStatics {
                    FILE *file;
                    int *index;
                    float threshold;
            } savedDeep_ = {};
            void deepBegin(); // H: the deep shadow file and index are null and the threshold is a value no display sets (the mutex is left alone)
            void deepEnd();
            std::vector<std::string> reached_;
    };

    ///////////////////////////////////////////////////////////////////////
    // Class				:	CScriptedHost
    // Description			:	Answers nextWork from a list, then End forever; records the rest
    class CScriptedHost : public IHiderHost {
        public:
            struct SCommit {
                    SHiderBucketCommit commit;
                    bool afterFirstWork;
            };

            CScriptedHost();

            SHiderWorkUnit nextWork(int thread) override;
            void commitBucket(const SHiderBucketCommit &bucket) override;
            void requirePrimaryVisibleRays() override;

            std::vector<SHiderWorkUnit> script; // answered in order; End once it is used up
            std::function<void()> onFirstWork;  // called by the first nextWork, before it answers
            std::function<void()> onEnd;        // called by the first nextWork that answers End, before it answers

            std::vector<SCommit> commits;
            int flagRequests = 0;
            int flagRequestsAfterFirstWork = 0; // a request after the loop started: the old |= happened in the constructor
            int workCalls = 0;
            int endAnswers = 0;
            OrTransportFilm film;    // the fixed film this double installs: it points at the two below
            OrFilmLayout layout;     // scripted by a test; a null-array layout with every count zero to begin with
            OrFilmFilter filterData; // a default filter (a function that is never null)

        private:
            std::mutex mutex_;
            size_t next_ = 0;
            bool started_ = false, ended_ = false;
    };

    ///////////////////////////////////////////////////////////////////////
    // Class				:	CRecordingHost
    // Description			:	Forwards to the host it replaced and records the calls with what the core did for them
    class CRecordingHost : public IHiderHost {
        public:
            struct SWork {
                    int thread;
                    SHiderWorkUnit unit;
            };
            struct SCommit {
                    SHiderBucketCommit commit;
                    int renderedBefore, renderedAfter; // CRenderer::numRenderedBuckets around the forwarded call
            };

            explicit CRecordingHost(IHiderHost &inner) : inner_(inner) {}

            SHiderWorkUnit nextWork(int thread) override;
            void commitBucket(const SHiderBucketCommit &bucket) override;
            void requirePrimaryVisibleRays() override;

            std::vector<SWork> work;
            std::vector<SCommit> commits;
            int flagRequests = 0;
            std::function<void()> onFirstWork; // called by the first nextWork, before it answers
            std::function<void()> onEnd;       // called by the first nextWork that answers End, after it answered

        private:
            IHiderHost &inner_;
            std::mutex mutex_;
            bool started_ = false, ended_ = false;
    };

    ///////////////////////////////////////////////////////////////////////
    // Class				:	CDeepDouble
    // Description			:	A double OrFilmDeepOutput for the film a hider reads (spec 064, Phase 5)
    // Comments				:	Two forms. Forward: calls the core's deep output (the one of the film it is built over) and records what went through, so a frame
    //							with it writes the core's file. Own: writes nowhere but to its own buffer (a position is the bytes so far), has a scripted
    //							threshold, takes no lock and can refuse the tile it is given: it reports one CODE_SYSTEM error and answers 1. Both record every
    //							call in order. Used from one hider thread (the tests run one thread).
    class CDeepDouble {
        public:
            struct STile {
                    int64_t position; // what beginTile answered
                    int tileIndex;    // what endTile was given
                    int64_t numFloats;
                    std::vector<float> data;
                    bool refused;
            };

            // Built over `core` (its deepOutput is the forwarded one); `forward` false: the own form with `threshold`
            const OrTransportFilm *build(const OrTransportFilm &core, bool forward, float threshold);

            int refuseTile = -1;      // Own form: the endTile call (0-based) that is refused
            std::vector<char> events; // 'b' for a beginTile, 'e' for an endTile, in order
            std::vector<STile> tiles; // one per endTile
            float threshold() const { return table_.threshold; }

        private:
            static int64_t beginTile(void *context);
            static int endTile(void *context, int64_t position, int tileIndex, const float *data, int64_t numFloats);

            OrFilmDeepOutput table_ = {};
            OrTransportFilm film_ = {};
            const OrFilmDeepOutput *core_ = nullptr;
            bool forward_ = false;
            int64_t bytes_ = 0;
            int64_t lastBegin_ = 0;
    };

    // ---- the wrapped built-in hiders -------------------------------------------------------------------------------

    enum EReal { kReyes = 0,
                 kZbuffer = 1,
                 kRaytrace = 2,
                 kPhoton = 3,
                 kNumReal = 4 };

    const char *wrappedName(EReal real); // "hhtest-reyes" ...
    const char *realName(EReal real);    // "reyes" ...

    // What the next frames' wrapped hiders do. Set before the session, cleared after it
    struct SWrapSetup {
            enum Mode { Pass,
                        Record,
                        Script } mode = Pass;
            CRecordingHost *recorder = nullptr; // Record: made by the wrapper over the host that was installed (read after the session)
            CScriptedHost *scripted = nullptr;  // Script: installed by the wrapper, owned by the test
            CPoison *poison = nullptr;          // Script and Record: optional
            // Record: a film the frame's hiders read in place of the core's. Called once per frame from the first hider's create, with the film the
            // core installed and the CRenderer statics already set; the test owns what it returns
            std::function<const OrTransportFilm *(const OrTransportFilm &core)> makeFilm;

            // Observations of the wrapper (per create, in order)
            std::vector<unsigned> flagsBeforeCreate, flagsAfterCreate;
            int created = 0, destroyed = 0;
    };

    SWrapSetup &setup();
    void resetSetup();

    // The host installed before the session (the default one), to compare with what a frame installs
    IHiderHost *defaultHost();
    const OrTransportFilm *defaultFilm();

    // Replaces every `Hider "<name>"` of the scene by the wrapped hider's, with one thread. A scene of the tests names its hider this way
    std::string wrapScene(const std::string &rib, EReal real);

    // Files
    std::string readText(const std::string &path);
    std::vector<std::string> readLines(const std::string &path); // without the comment lines (those that begin with '#')

} // namespace hhtest

#endif
