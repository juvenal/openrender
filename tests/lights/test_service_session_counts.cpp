/*
 * Spec 041, Phase 5 (T054, the "further case"), LightService_SessionCounts (labels light_service, shading): what a session leaves behind. The core of this
 * spec keeps the frame's lights (a raw list), a counted reference to the attributes at WorldBegin and a frame mark; commit 81c03839 showed that a counted
 * reference kept past the end-of-session check aborts a Debug build and goes unseen in a Release one. This test reads, after RiEnd, the counters that
 * CStats::check() asserts are 0 (stats.numAttributes, numXforms, numOptions, numShaders, numShaderInstances, numParameters, numObjects, numGprims, numSurfaces,
 * numVertexDatas, numPls, numDelayeds), so it is meaningful in a Release build too: a reference this spec leaks shows as a count that is not what the same
 * sequence leaves on the starting tree.
 *
 * Three sequences (one process each, the section; the counters are read after RiEnd):
 *   frames    lt-frames-multi.rib: two complete frames
 *   nowend    lt-frames-nowend.rib: FrameBegin, WorldBegin, one light, and RiEnd with no WorldEnd (kept only if it is reachable through the RI calls: it is)
 *   refused   lt-frames-refused.rib: frame 1 refused by the pair check, frame 2 renders
 * The expected counters are the ones recorded on the STARTING tree (the Phase 4 tree has no core edit of this spec, so it is the starting tree for these
 * sequences): validation.md "Phase 5" records them and the table kExpected below is that record. This program uses none of the light service API: it builds
 * today and must pass today and after Phase 5; its failure capability is the mutation of T067 that keeps the world attributes attached.
 *
 * The integrator double of tests/unit/registry ("double-needs-missing") is compiled into this program for the refused sequence.
 */
#include <cstdio>
#include <string>
#include <vector>

#include "common/stats.h"
#include "lightHarness.h"

using namespace lighttest;

namespace {

    struct Counts {
            int numAttributes, numXforms, numOptions, numShaders, numShaderInstances, numParameters, numObjects, numGprims, numSurfaces, numVertexDatas, numPls, numDelayeds;
    };

    Counts read() {
        return Counts{(int)stats.numAttributes, (int)stats.numXforms,     (int)stats.numOptions,      (int)stats.numShaders,   (int)stats.numShaderInstances, (int)stats.numParameters,
                      (int)stats.numObjects,    (int)stats.numGprims,     (int)stats.numSurfaces,     (int)stats.numVertexDatas, (int)stats.numPls,           (int)stats.numDelayeds};
    }

    const char *const kNames[] = {"numAttributes", "numXforms", "numOptions", "numShaders", "numShaderInstances", "numParameters", "numObjects", "numGprims", "numSurfaces", "numVertexDatas", "numPls", "numDelayeds"};

    // Recorded on the starting tree (validation.md "Phase 5"); the order is kNames'
    struct Expected {
            const char *section, *scene;
            int finishCalls; // the display's finish calls of the session: how many frames really rendered (a session that read nothing would leave 0 everywhere)
            int errors;
            int counts[12];
    };
    const Expected kExpected[] = {
        {"frames", "lt-frames-multi.rib", 2, 0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        // a session that ends inside the world block leaves its attributes, transforms, options, shaders, shader instances and one object on the starting tree
        // (the frame's own resources leak: endFrame() runs only from RiWorldEnd); these numbers are that tree's, and this tree must leave the same
        {"nowend", "lt-frames-nowend.rib", 0, 1, {4, 3, 3, 3, 3, 0, 1, 0, 0, 0, 0, 0}},
        {"refused", "lt-frames-refused.rib", 1, 1, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    };

    void sequence(const Expected &e) {
        SessionOptions o;
        o.hider = "reyes";
        o.size = 16;
        o.closureMode = "";
        o.rib = readSourceFile(std::string("tests/lights/scenes/") + e.scene);
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.finishCalls, e.finishCalls); // the frames that were rendered: the sequence did run
        LT_CHECK_INT(r.errors, e.errors);
        const Counts c = read();
        const int *have = &c.numAttributes;
        std::string line = std::string(e.scene) + ":";
        for (int i = 0; i < 12; ++i) {
            line += " " + std::string(kNames[i]) + "=" + std::to_string(have[i]);
            if (have[i] != e.counts[i])
                lighttest::fail(__FILE__, __LINE__, std::string(e.scene) + ": " + kNames[i] + " is " + std::to_string(have[i]) + " after RiEnd, the starting tree leaves " + std::to_string(e.counts[i]));
        }
        std::printf("  %s\n", line.c_str());
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    bool found = false;
    for (const Expected &e : kExpected)
        if (c.section == e.section) {
            sequence(e);
            found = true;
        }
    if (!found) {
        std::fprintf(stderr, "usage: test_service_session_counts frames|nowend|refused\n");
        return 2;
    }
    return LT_RESULT(("LightService_SessionCounts_" + c.section).c_str());
}
