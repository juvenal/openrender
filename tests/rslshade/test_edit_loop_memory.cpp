// Spec 052 (libRSLShade) Shade_EditLoopMemory (FR-016, SC-007; tasks T097): the editor's loop, load -> instantiate -> evaluate -> release,
// 1,000 times per format with the bytes alternating between two versions of one shader (the same logical name), in one session. The resident
// size after the first --warm (100) iterations (the caches have settled) and after the last differs by less than --growth-kb (first bound 4096, a
// bound from a measurement this test prints; it is not widened to pass: validation.md records the measured growth). A library that keeps a
// description, a module or a JIT image per load grows by the size of one per iteration and fails it.
//
// With --load-only the loop is load and release alone (no instance, no evaluation): the second variant of T108's measurement.
//
// Usage: rslshade_test_edit_loop_memory --sources=<dir of rsls_edit_a.sl, rsls_edit_b.sl> [--iterations=1000] [--warm=100] [--growth-kb=4096] [--load-only]
#include <cstdlib>

#include "compile_support.h"
#include "facade_support.h"

#if defined(__APPLE__)
#include <mach/mach.h>
#endif

using namespace rslsface;
using namespace rslstest;

namespace {

    // resident set size in KiB
    long residentKiB() {
#if defined(__APPLE__)
        mach_task_basic_info info;
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
            return -1;
        return (long)(info.resident_size / 1024);
#else
        FILE *f = fopen("/proc/self/statm", "r");
        if (f == nullptr)
            return -1;
        long size = 0, resident = 0;
        const int got = fscanf(f, "%ld %ld", &size, &resident);
        fclose(f);
        return got == 2 ? resident * (sysconf(_SC_PAGESIZE) / 1024) : -1;
#endif
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string sources = argValue(argc, argv, "sources");
    const std::string it = argValue(argc, argv, "iterations"), gk = argValue(argc, argv, "growth-kb");
    const int iterations = it.empty() ? 1000 : atoi(it.c_str());
    const long growthLimit = gk.empty() ? 4096 : atol(gk.c_str());
    const std::string wm = argValue(argc, argv, "warm");
    const int warm = wm.empty() ? 100 : atoi(wm.c_str());
    bool loadOnly = false;
    for (int i = 1; i < argc; ++i)
        loadOnly = loadOnly || std::string(argv[i]) == "--load-only";
    if (sources.empty()) {
        fprintf(failStream(), "usage: rslshade_test_edit_loop_memory --sources=<dir>\n");
        return 2;
    }
    const std::string a = readText(sources + "/rsls_edit_a.sl"), b = readText(sources + "/rsls_edit_b.sl");
    EXPECT(!a.empty() && !b.empty());
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    const SBatch batch = makeBatch(true);
    for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
        if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
            continue;
        const OrRslsFormat f = cf == OR_RSLC_FORMAT_SLO ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO;
        const SCompiled ca = compileSource(a, "rsls_edit", cf), cb = compileSource(b, "rsls_edit", cf);
        EXPECT(ca.status == OR_STATUS_OK && cb.status == OR_STATUS_OK);
        long settled = -1, last = -1;
        size_t bad = 0;
        for (int i = 0; i < iterations; ++i) {
            const SCompiled &c = (i % 2 == 0) ? ca : cb;
            OrRslsShader *sh = loadMemory(session, "rsls_edit", c.bytes.data(), c.bytes.size(), f);
            OrRslsInstance *in = sh != nullptr && !loadOnly ? instantiate(sh, OR_RSLS_ROLE_SURFACE) : nullptr;
            if (loadOnly) {
                if (sh == nullptr)
                    ++bad;
            }
            else if (in == nullptr) {
                ++bad;
            }
            else {
                const SRun run = evaluate(session, in, false, batch);
                const float want = (i % 2 == 0) ? 0.1f : 0.4f;
                if (run.status != OR_STATUS_OK || run.data[0] != want)
                    ++bad;
                orRslsInstanceRelease(in);
            }
            orRslsShaderRelease(sh);
            if (i + 1 == warm)
                settled = residentKiB();
        }
        last = residentKiB();
        const long growth = last - settled;
        printf("%s: %d iterations, resident %ld KiB after %d, %ld KiB after %d: growth %ld KiB (bound %ld)\n", cf == OR_RSLC_FORMAT_SLO ? "slo" : "rslo", iterations, settled, warm, last, iterations, growth, growthLimit);
        EXPECT_MSG(bad == 0, bad << " iterations failed to load, bind or give the right value");
        EXPECT_MSG(settled >= 0 && last >= 0, "the resident size cannot be read");
        EXPECT_MSG(growth < growthLimit, "resident growth " << growth << " KiB over " << (iterations - warm) << " iterations (bound " << growthLimit << ")");
    }
    orRslsSessionDestroy(session);
    return finish("edit loop memory");
}
