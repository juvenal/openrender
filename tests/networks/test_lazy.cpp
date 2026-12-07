/*
 * Spec 034, Phase 4 (T058), labels networks, shading_parity: a node that nothing reads never runs, and one that something reads runs once per batch
 * (FR-019, US6). The seam is setNetworkRunObserver (shaderGroup.h, null in production): it reports every layer run with the batch's vertex count. One
 * program, one section per ctest (argv[1]); every case renders a frame in-process, one render thread, 32 x 32.
 *
 *   UnreadNodeNeverRuns      Network_Lazy_UnreadNodeNeverRuns        a Pattern no consumer reads is never run (US6.1)
 *   ReadOnlyByUnreadNever    Network_Lazy_ReadOnlyByUnreadNever      a node read only by an unread node never runs, nor does the unread node (US6.2)
 *   ReadNodeRunsOncePerBatch Network_Lazy_ReadNodeRunsOncePerBatch   a node read by two parameters runs as often as when it is read by one; the image is
 *                                                                    that of a scene without the unread nodes (outputs equal an eager run's); on a ray hit
 *                                                                    the batch is the derivative-expanded one (a multiple of three real vertices) (US6.3)
 *
 * Red on the starting code: shaderGroup.h has no setNetworkRunObserver (the red executable does not compile).
 */
#include <map>
#include <mutex>

#include "nw_support.h"
#include "shaderGroup.h"

using namespace nwt;
using namespace openrender::shading;

namespace {

    std::mutex g_lock;
    std::map<std::string, int> g_runs; // layer shader name -> runs
    std::vector<int> g_batches;        // the vertex count of every run

    void observe(const CShaderInstance *layer, int numVertices) {
        std::lock_guard<std::mutex> guard(g_lock);
        ++g_runs[const_cast<CShaderInstance *>(layer)->getName()];
        g_batches.push_back(numVertices);
    }

    int runs(const char *name) {
        const auto it = g_runs.find(name);
        return it == g_runs.end() ? 0 : it->second;
    }

    void renderObserved(const std::string &hider, const std::string &display, const std::string &world, const std::string &format = "rslo") {
        g_runs.clear();
        g_batches.clear();
        setNetworkRunObserver(observe);
        renderFrame(frameText(hider, display, world, format));
        setNetworkRunObserver(nullptr);
    }

    const std::string kFrame = std::string("  ") + "Surface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n" + kUnitPatch();

    void sectionUnread() {
        for (const char *hider : {"reyes", "raytrace"}) {
            renderObserved(hider, "lazy-unread.tif",
                           "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_random\" \"u\"\n  Pattern \"nw_square\" \"v\"\n" + kFrame);
            NW_CHECK(diags().empty());
            NW_CHECK(runs("nw_s") > 0);
            NW_CHECK(runs("nw_random") == 0 && runs("nw_square") == 0);
            NW_CHECK(g_runs.size() == 1);
        }
    }

    void sectionReadOnlyByUnread() {
        for (const char *hider : {"reyes", "raytrace"}) {
            renderObserved(hider, "lazy-chain.tif",
                           "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"reference float x\" [\"a:f\"]\n  Pattern \"nw_square\" \"c\"\n"
                           "  Surface \"nw_surface_f\" \"reference float Kd\" [\"c:f\"]\n" +
                               std::string(kUnitPatch()));
            NW_CHECK(diags().empty());
            NW_CHECK(runs("nw_square") > 0);
            NW_CHECK(runs("nw_s") == 0 && runs("nw_scale") == 0); // neither the unread node nor the node only it reads
            NW_CHECK(g_runs.size() == 1);
        }
    }

    void sectionOncePerBatch() {
        // the node read by one parameter
        renderObserved("reyes", "lazy-one.tif", "  Pattern \"nw_s\" \"a\"\n  Surface \"nw_add\" \"reference float x\" [\"a:f\"]\n" + std::string(kUnitPatch()));
        const int single = runs("nw_s");
        NW_CHECK(single > 0);
        // read by both parameters of the consumer: once per batch, not once per read
        renderObserved("reyes", "lazy-two.tif",
                       "  Pattern \"nw_s\" \"a\"\n  Surface \"nw_add\" \"reference float x\" [\"a:f\"] \"reference float y\" [\"a:f\"]\n" + std::string(kUnitPatch()));
        NW_CHECK(runs("nw_s") == single);
        // a chain: every layer runs as many times as there are batches
        renderObserved("reyes", "lazy-chain3.tif",
                       "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]\n"
                       "  Surface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]\n" +
                           std::string(kUnitPatch()));
        NW_CHECK(runs("nw_s") == runs("nw_scale") && runs("nw_s") > 0);
        const std::string eager = fileBytes("lazy-chain3.tif");
        NW_CHECK(!eager.empty());
        // unread nodes added: the image does not change
        renderObserved("reyes", "lazy-chain3-extra.tif",
                       "  Pattern \"nw_random\" \"u\"\n  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]\n"
                       "  Pattern \"nw_square\" \"v\"\n  Surface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]\n" +
                           std::string(kUnitPatch()));
        NW_CHECK(fileBytes("lazy-chain3-extra.tif") == eager);
        // the derivative vertices of a ray hit (a terminal that takes derivatives of a connected parameter): each batch has three times its real vertices
        renderObserved("raytrace-hits", "lazy-hits.tif",
                       "  Pattern \"nw_square\" \"a\"\n  Surface \"nw_surface_deriv\" \"reference float Kd\" [\"a:f\"]\n" + std::string(kUnitPatch()));
        NW_CHECK(!g_batches.empty());
        bool allTriple = !g_batches.empty();
        for (int n : g_batches)
            allTriple = allTriple && n > 0 && n % 3 == 0;
        if (!allTriple) {
            std::fprintf(stderr, "  batch sizes of the per-hit frame:");
            for (int n : g_batches)
                std::fprintf(stderr, " %d", n);
            std::fprintf(stderr, "\n");
        }
        NW_CHECK(allTriple);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "Unread")
        sectionUnread();
    else if (section == "ReadOnlyByUnread")
        sectionReadOnlyByUnread();
    else if (section == "OncePerBatch")
        sectionOncePerBatch();
    else {
        std::fprintf(stderr, "test_lazy: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_lazy %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
