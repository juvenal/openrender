// No new warning on any shader but the two named ones (spec 060, FR-020, US4-4, SC-004, M9; maintainer decisions Q2 and H2).
//
// Compiles every .sl of shaders/ and tests/ (not includes/, not a build directory), in .rslo and, in a JIT build, .slo, with the include paths of
// specs/060-shadow-consistency/tools/oshader_all.py (shaders/includes, the shader's own directory, tests/shaders/probes), and requires
//   - the warning "outside illuminance" exactly twice, per format, on tests/visual/shaders/shadow_nolight_surface.sl (lines 7 and 8) and shadow_afterloop_surface.sl
//     (lines 8 and 9): the #236 tests of the misplaced call, which print it by design (one warning per call site, a float and a colour call each);
//   - never anywhere else (tests/closures/shaders/cl_gate_probe.sl was moved inside illuminance in Phase 3 and is not an exception);
//   - and that every shader that compiled on the starting tree still compiles (exit 0). The ones that did not (the negative fixtures and the shadeop probes) are on
//     the named skip list reference/oshader_all_skip.txt, generated from the starting tree's record.
// Environment: OSHADER_BIN, SOURCE_ROOT (the repository), SKIP_LIST, HAVE_JIT.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include "../../../tests/support/scopedTempDir.h"

namespace fs = std::filesystem;

static int g_passed = 0, g_failed = 0;

#define CHECK(cond, msg)                                                                          \
    do {                                                                                          \
        if (cond) {                                                                               \
            ++g_passed;                                                                           \
        }                                                                                         \
        else {                                                                                    \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", std::string(msg).c_str(), __FILE__, __LINE__); \
            ++g_failed;                                                                           \
        }                                                                                         \
    } while (0)

static std::string readFile(const std::string &path) {
    std::string s;
    if (FILE *f = fopen(path.c_str(), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            s.append(buf, n);
        fclose(f);
    }
    return s;
}

static int count(const std::string &text, const std::string &needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
        ++n;
    return n;
}

int main() {
    const char *bin = getenv("OSHADER_BIN");
    const char *root = getenv("SOURCE_ROOT");
    const char *skipPath = getenv("SKIP_LIST");
    CHECK(bin && root && skipPath, "OSHADER_BIN, SOURCE_ROOT and SKIP_LIST must be set");
    if (!bin || !root || !skipPath)
        return 1;
    const bool haveJit = getenv("HAVE_JIT") != nullptr && std::string(getenv("HAVE_JIT")) == "1";

    std::set<std::string> skip;
    {
        std::ifstream in(skipPath);
        std::string line;
        while (std::getline(in, line))
            if (!line.empty() && line[0] != '#')
                skip.insert(line);
    }
    CHECK(skip.size() > 50, "the skip list must be read (" + std::to_string(skip.size()) + " keys)");

    std::vector<std::string> shaders;
    for (const char *top : {"shaders", "tests"}) {
        for (auto it = fs::recursive_directory_iterator(fs::path(root) / top); it != fs::recursive_directory_iterator(); ++it) {
            if (it->is_directory()) {
                const std::string name = it->path().filename().string();
                if (name.rfind("build", 0) == 0 || name == "includes" || name == ".git")
                    it.disable_recursion_pending();
                continue;
            }
            if (it->path().extension() == ".sl")
                shaders.push_back(fs::relative(it->path(), root).string());
        }
    }
    std::sort(shaders.begin(), shaders.end());
    CHECK(shaders.size() > 300, "the shaders must be found (" + std::to_string(shaders.size()) + ")");

    const std::string work = ScopedTempDir::processDir("no_new_shadow_warnings");
    const std::set<std::string> exceptions = {"tests/visual/shaders/shadow_nolight_surface.sl", "tests/visual/shaders/shadow_afterloop_surface.sl"};
    int compiled = 0, warnedOn = 0;
    for (const std::string &sl : shaders) {
        for (int jit = 0; jit < (haveJit ? 2 : 1); ++jit) {
            const std::string fmt = jit ? "slo" : "rslo";
            const std::string key = sl + "|" + fmt;
            if (skip.count(key))
                continue;
            const std::string out = work + "/out." + fmt;
            const std::string log = work + "/out.log";
            unlink(out.c_str());
            const std::string dir = (fs::path(root) / sl).parent_path().string();
            const std::string cmd = std::string("cd \"") + work + "\" && \"" + bin + "\" -q " + (jit ? "--jit " : "") + "-I \"" + root + "/shaders/includes\" -I \"" + dir + "\" -I \"" + root +
                                    "/tests/shaders/probes\" -o \"" + out + "\" \"" + root + "/" + sl + "\" >\"" + log + "\" 2>&1";
            const int rc = system(cmd.c_str());
            const int status = WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
            const std::string text = readFile(log);
            ++compiled;
            const int warnings = count(text, "outside illuminance");
            const int expected = exceptions.count(sl) ? 2 : 0;
            warnedOn += warnings > 0 ? 1 : 0;
            CHECK(status == 0, key + ": it compiled on the starting tree and must still compile (exit " + std::to_string(status) + "): " + text);
            CHECK(warnings == expected, key + ": expected " + std::to_string(expected) + " warning(s) \"outside illuminance\", found " + std::to_string(warnings) + ": " + text);
        }
    }
    printf("%d compiles, %d with the warning (expected %d), %d checks passed, %d failed\n", compiled, warnedOn, haveJit ? 4 : 2, g_passed, g_failed);
    CHECK(warnedOn == (haveJit ? 4 : 2), "the warning must appear on exactly the two named shaders in each format");
    return g_failed == 0 ? 0 : 1;
}
