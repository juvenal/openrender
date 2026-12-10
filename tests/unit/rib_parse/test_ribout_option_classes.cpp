/**
 * Project: openRender
 *
 * File: test_ribout_option_classes.cpp
 *
 * Description:
 *   GitHub #298, RibOut_OptionClasses: CRibOut::RiOptionV writes every Option class and token the renderer's
 *   CRendererContext::RiOptionV accepts. It used to write only ten classes and, inside them, a subset of the
 *   tokens; the rest reached the final `else`, reported "Unknown option" and wrote nothing, so a scene written
 *   back through the RIB writer could render differently from the scene that was read.
 *
 *   The input RIB holds one Option per class and token (a bare token and an inline declaration where both are
 *   legal). It is parsed straight into the RIB writer, the written text is searched for each option with its
 *   values (white space normalised), and the written file is parsed into the writer again: what the second
 *   pass writes must equal the first (an option the parser refused on re-reading would be missing from it).
 *
 *   In process, modelled on test_ribout_shader_order.cpp: each session resets the lexer (gotcha 20).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "common/memory.h"
#include "renderer.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"
#include "../../support/scopedTempDir.h"

static int failures = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

static void writeFile(const std::string &path, const std::string &text) {
    std::ofstream f(path);
    f << text;
}

static std::string slurp(const std::string &path) {
    std::ifstream f(path);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void parseIntoWriter(const std::string &rib, const std::string &out) {
    RiBegin((RtToken)out.c_str());
    CRenderer::initDeclarations();
    globalArena.init();
    ribParse(rib.c_str(), nullptr);
    globalArena.tini();
    CRenderer::shutdownDeclarations();
    RiEnd();
}

// The Option lines of a written file, white space collapsed and the space before a closing bracket removed
static std::vector<std::string> optionLines(const std::string &text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 7, "Option ") != 0)
            continue;
        std::string norm;
        for (char c : line) {
            if (c == ' ' && (norm.empty() || norm.back() == ' '))
                continue;
            if (c == ']' && !norm.empty() && norm.back() == ' ')
                norm.pop_back();
            norm += c;
        }
        while (!norm.empty() && norm.back() == ' ')
            norm.pop_back();
        lines.push_back(norm);
    }
    return lines;
}

int main() {
    ScopedTempDir scratch("ribout_optclasses");
    const std::string dir = scratch.path();

    const char *input =
        // the seven classes the writer had no branch for
        "Option \"shaderformat\" \"default\" [\"slo\"]\n"
        "Option \"shaderformat\" \"string default\" [\"rslo\"]\n" // inline declaration, written bare
        "Option \"imageio\" \"backend\" [\"legacy\"]\n"
        "Option \"texturecache\" \"enable\" [1]\n"
        "Option \"texturecache\" \"directory\" [\"/tmp/tc\"]\n"
        "Option \"shutter\" \"float offset\" [0.25]\n"
        "Option \"user\" \"int foo\" [7]\n"
        "Option \"user\" \"string bar\" [\"hello\"]\n"
        "Option \"user\" \"float[2] baz\" [1 2]\n"
        "Option \"blobby\" \"opcodeorder\" [\"appnote\"]\n"
        "Option \"blobby\" \"string opcodeorder\" [\"rispec\"]\n"
        "Option \"pixelfilter\" \"mode\" [\"continuous\"]\n"
        // the tokens the existing classes had no branch for
        "Option \"searchpath\" \"geometry\" [\"/g\"]\n"
        "Option \"limits\" \"numthreads\" [2]\n"
        "Option \"limits\" \"threadstride\" [3]\n"
        "Option \"limits\" \"geocachememory\" [100]\n"
        "Option \"limits\" \"othreshold\" [0.5 0.25 0.125]\n"
        "Option \"limits\" \"zthreshold\" [0.75 0.5 0.25]\n"
        "Option \"hider\" \"radiancecache\" [1]\n"
        "Option \"hider\" \"samplespectrum\" [1]\n"
        "Option \"hider\" \"samplemotion\" [0]\n"
        "Option \"hider\" \"filter\" [\"continuous\"]\n"
        "Option \"hider\" \"string filter\" [\"precomputed\"]\n"
        // a class that was already written, unchanged
        "Option \"trace\" \"maxdepth\" [4]\n"
        "WorldBegin\nWorldEnd\n";

    const std::vector<std::string> expected = {
        "Option \"shaderformat\" \"default\" [\"slo\"]",
        "Option \"shaderformat\" \"default\" [\"rslo\"]",
        "Option \"imageio\" \"backend\" [\"legacy\"]",
        "Option \"texturecache\" \"enable\" [1]",
        "Option \"texturecache\" \"directory\" [\"/tmp/tc\"]",
        "Option \"shutter\" \"float offset\" [0.25]",
        "Option \"user\" \"int foo\" [7]",
        "Option \"user\" \"string bar\" [\"hello\"]",
        "Option \"user\" \"float[2] baz\" [1 2]",
        "Option \"blobby\" \"opcodeorder\" [\"appnote\"]",
        "Option \"blobby\" \"opcodeorder\" [\"rispec\"]",
        "Option \"pixelfilter\" \"mode\" [\"continuous\"]",
        "Option \"searchpath\" \"geometry\" \"/g\"",
        "Option \"limits\" \"numthreads\" [2]",
        "Option \"limits\" \"threadstride\" [3]",
        "Option \"limits\" \"geocachememory\" [100]",
        "Option \"limits\" \"othreshold\" [0.5 0.25 0.125]",
        "Option \"limits\" \"zthreshold\" [0.75 0.5 0.25]",
        "Option \"hider\" \"radiancecache\" [1]",
        "Option \"hider\" \"samplespectrum\" [1]",
        "Option \"hider\" \"samplemotion\" [0]",
        "Option \"hider\" \"filter\" [\"continuous\"]",
        "Option \"hider\" \"filter\" [\"precomputed\"]",
        "Option \"trace\" \"maxdepth\" [4]",
    };

    const std::string in = dir + "/in.rib";
    const std::string out = dir + "/out.rib";
    const std::string again = dir + "/again.rib";
    writeFile(in, input);
    parseIntoWriter(in, out);

    const std::string text = slurp(out);
    const std::vector<std::string> written = optionLines(text);
    for (const std::string &want : expected) {
        bool found = false;
        for (const std::string &have : written)
            found = found || have == want;
        if (!found)
            std::fprintf(stderr, "missing from the written RIB: %s\n", want.c_str());
        CHECK(found);
    }
    CHECK(written.size() == expected.size());

    // the written file reads back: writing it again gives the same options in the same order
    parseIntoWriter(out, again);
    const std::vector<std::string> second = optionLines(slurp(again));
    if (second != written) {
        std::fprintf(stderr, "re-read differs; first pass wrote %zu options, second %zu\n", written.size(), second.size());
        std::fprintf(stderr, "written RIB:\n%s\n", text.c_str());
    }
    CHECK(second == written);

    unlink(in.c_str());
    unlink(out.c_str());
    unlink(again.c_str());
    rmdir(dir.c_str());

    if (failures) {
        std::fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    std::printf("RibOut_OptionClasses: %zu options written and read back\n", expected.size());
    return 0;
}
