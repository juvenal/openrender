/**
 * Project: openRender
 *
 * File: test_hider_host_replay.cpp
 *
 * Description:
 *   Spec 064 (hider host interface): HiderHost_WorkEquivalence and HiderHost_CommitOrder (argument "work" or "commit").
 *   The real built-in hiders, wrapped by hostDouble.cpp, render the scenes of scenes/ at one thread with a recording host between them and
 *   the core's, so every call reaches the core as it does in a frame, and what the recording host saw is compared with the fixtures that the
 *   starting tree recorded (tests/hider_host/fixtures, baselines B-4 and B-5):
 *     work    the units nextWork answered (the dispatchers' answers: kind, bucket, photon range, the final End) equal work-*.txt;
 *     commit  the rectangles commitBucket was given equal commit-*.txt, each one reached the core's commit() exactly once (the count of
 *             committed buckets moved by one), and no commit came from anywhere else.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hostDouble.h"
#include "registry_testing.h"
#include "renderer.h"

using namespace regtest;

namespace {

    struct SCase {
            hhtest::EReal hider;
            const char *scene;
            const char *fixture; // after "work-" or "commit-"
    };

    const SCase kWorkCases[] = {{hhtest::kReyes, "filter-pre-reyes", "reyes-bucket"},          {hhtest::kReyes, "crop-window-reyes", "reyes-crop"},
                                {hhtest::kZbuffer, "filter-pre-zbuffer", "zbuffer-bucket"},    {hhtest::kZbuffer, "crop-window-zbuffer", "zbuffer-crop"},
                                {hhtest::kRaytrace, "filter-pre-raytrace", "raytrace-bucket"}, {hhtest::kRaytrace, "crop-window-raytrace", "raytrace-crop"},
                                {hhtest::kPhoton, "work-photon-twobundle", "photon-twobundle"}, {hhtest::kPhoton, "photon-bundles", "photon-fivebundle"}};

    const SCase kCommitCases[] = {{hhtest::kReyes, "filter-pre-reyes", "reyes-bucket"},       {hhtest::kReyes, "crop-window-reyes", "reyes-crop"},
                                  {hhtest::kZbuffer, "filter-pre-zbuffer", "zbuffer-bucket"}, {hhtest::kZbuffer, "crop-window-zbuffer", "zbuffer-crop"},
                                  {hhtest::kRaytrace, "filter-pre-raytrace", "raytrace-bucket"}, {hhtest::kRaytrace, "crop-window-raytrace", "raytrace-crop"}};

    std::string line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
    std::string line(const char *fmt, ...) {
        char buf[256];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        return buf;
    }

    // Renders one scene with the recording host between the hider and the core
    bool render(const SCase &c, const char *what) {
        hhtest::resetSetup();
        hhtest::setup().mode = hhtest::SWrapSetup::Record;
        const std::string rib = hhtest::wrapScene(hhtest::readText(std::string(HH_SCENES) + "/" + c.scene + ".rib"), c.hider);
        REG_CHECK_MSG(!rib.empty(), "[%s %s] the scene is missing", what, c.scene);
        const SSession s = renderRib(rib, std::string("hh_") + what + "_" + c.scene + ".rib");
        REG_CHECK_MSG(s.frames.errors() == 0, "[%s %s] errors:\n%s", what, c.scene, s.frames.text().c_str());
        REG_CHECK_MSG(hhtest::setup().recorder != nullptr && hhtest::setup().created == 1 && hhtest::setup().destroyed == 1, "[%s %s] the wrapped hider was not built once", what, c.scene);
        return hhtest::setup().recorder != nullptr;
    }

    void compare(const char *what, const SCase &c, const std::vector<std::string> &got, const std::vector<std::string> &want) {
        REG_CHECK_MSG(!want.empty(), "[%s %s] the fixture is empty or missing", what, c.scene);
        REG_CHECK_MSG(got.size() == want.size(), "[%s %s] %zu lines, the fixture has %zu", what, c.scene, got.size(), want.size());
        for (size_t i = 0; i < got.size() && i < want.size(); i++)
            REG_CHECK_MSG(got[i] == want[i], "[%s %s] line %zu: got \"%s\", the starting tree gave \"%s\"", what, c.scene, i, got[i].c_str(), want[i].c_str());
    }

    void work() {
        for (const SCase &c : kWorkCases) {
            if (!render(c, "work"))
                continue;
            std::vector<std::string> got;
            for (const hhtest::CRecordingHost::SWork &w : hhtest::setup().recorder->work) {
                switch (w.unit.kind) {
                    case SHiderWorkUnit::Bucket:
                        got.push_back(line("thread=%d kind=BUCKET x=%d y=%d", w.thread, w.unit.xBucket, w.unit.yBucket));
                        break;
                    case SHiderWorkUnit::PhotonBundle:
                        got.push_back(line("thread=%d kind=PHOTON first=%d count=%d", w.thread, w.unit.firstPhoton, w.unit.numPhotons));
                        break;
                    default:
                        got.push_back(line("thread=%d kind=TERMINATE", w.thread));
                        break;
                }
            }
            compare("work", c, got, hhtest::readLines(std::string(HH_FIXTURES) + "/work-" + c.fixture + ".txt"));
        }
    }

    void commit() {
        for (const SCase &c : kCommitCases) {
            if (!render(c, "commit"))
                continue;
            std::vector<std::string> got;
            for (const hhtest::CRecordingHost::SCommit &k : hhtest::setup().recorder->commits) {
                got.push_back(line("left=%d top=%d xpixels=%d ypixels=%d bucket=%d,%d", k.commit.left, k.commit.top, k.commit.xpixels, k.commit.ypixels, k.commit.xBucket,
                                   k.commit.yBucket));
                REG_CHECK_MSG(k.renderedAfter == k.renderedBefore + 1, "[commit %s] a commitBucket reached the core's commit() %d times", c.scene, k.renderedAfter - k.renderedBefore);
                REG_CHECK_MSG(k.commit.pixels != nullptr, "[commit %s] no pixels", c.scene);
            }
            compare("commit", c, got, hhtest::readLines(std::string(HH_FIXTURES) + "/commit-" + c.fixture + ".txt"));
            // every commit of the frame came through the host: the core counted exactly as many as the host was given
            REG_CHECK_MSG(static_cast<size_t>(static_cast<int>(CRenderer::numRenderedBuckets)) == got.size(), "[commit %s] the core counted %d commits, the host was given %zu", c.scene,
                          static_cast<int>(CRenderer::numRenderedBuckets), got.size());
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "work")
        work();
    else if (mode == "commit")
        commit();
    else {
        std::fprintf(stderr, "usage: test_hider_host_replay work|commit\n");
        return 2;
    }
    hhtest::resetSetup();
    return finish(mode == "work" ? "HiderHost_WorkEquivalence" : "HiderHost_CommitOrder");
}
