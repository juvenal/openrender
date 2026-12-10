/**
 * Project: openRender
 *
 * File: tests/cellshading/test_option.cpp
 *
 * Description:
 *   Spec 054 (ShadingRate in every hider), contracts/option.md; FR-050, US4 scenario 3. tasks.md T027.
 *   One program, three modes (one ctest each):
 *
 *   parse        CellOption_Parse. Option "shadingrate" "camerahits": the default (cells since the flip, T129; hits before), both values in both spellings (the inline
 *                "string camerahits" and the pre-declared "camerahits"), the read back through find() as the category "shadingrate"
 *                (what the option() builtin and the services' getAttribute ask), a misspelt token (CODE_BADTOKEN "Unknown shadingrate
 *                option: <token>"), an unknown value (CODE_RANGE "shadingrate camerahits: unknown value "<v>" (hits or cells)"), the
 *                setting unchanged after each error, and never CODE_LOG.
 *   roundtrip    CellOption_RibRoundTrip. The RIB writer writes the statement (bare, the Option "arealight" pattern) and what it wrote
 *                parses back to the same setting; writing what it wrote gives the same text.
 *   frameparams  CellOption_FrameParams. FrameParams::cameraHits follows the Option in force at RiWorldBegin, is Cells with no Option (Hits before the flip),
 *                and is back to the default value after the frame.
 *
 *   Red on the starting tree: does not compile (RI_SHADINGRATE_OPTION, CameraHitShading, COptions::cameraHits and
 *   FrameParams::cameraHits do not exist).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "../support/ribTextCompare.h"
#include "frameParams.h"
#include "options.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "riHooks.h"
#include "riInterface.h"
#include "rib.h"
#include "../support/scopedTempDir.h"

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, label)                                                                 \
    do {                                                                                   \
        if (cond)                                                                          \
            ++g_passed;                                                                    \
        else {                                                                             \
            ++g_failed;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s -- %s\n", __FILE__, __LINE__, #cond, label); \
        }                                                                                  \
    } while (0)

struct Diagnostic {
        int code, severity;
        std::string message;
};
static std::vector<Diagnostic> diagnostics;

static void capture(RtInt code, RtInt severity, const char *message) {
    diagnostics.push_back({code, severity, message});
}
static void ignoreDiagnostics(RtInt, RtInt, const char *) {}

static COptions *options() {
    return static_cast<CRiInterface *>(const_cast<void *>(RiGetContext()))->getOptions();
}

// the read back through find(), category "shadingrate" (the shading option() builtin's "shadingrate:camerahits" split at the colon)
static bool findCameraHits(const COptions *holder, std::string &out) {
    EVariableType type = TYPE_FLOAT;
    const void *value = nullptr;
    int intValue = 0;
    float floatValue = 0;
    if (!holder->find("camerahits", RI_SHADINGRATE_OPTION, type, value, intValue, floatValue) || type != TYPE_STRING || value == nullptr)
        return false;
    out = static_cast<const char *>(value);
    return true;
}

// both spellings: the inline declaration and the pre-declared token
static void optionInline(const char *v) {
    RtString s = const_cast<RtString>(v);
    RiOption(RI_SHADINGRATE_OPTION, (RtToken) "string camerahits", &s, RI_NULL);
}
static void optionDeclared(const char *v) {
    RtString s = const_cast<RtString>(v);
    RiOption(RI_SHADINGRATE_OPTION, RI_CAMERAHITS, &s, RI_NULL);
}
static void optionMisspelt() {
    RtString s = const_cast<RtString>("cells");
    RiOption(RI_SHADINGRATE_OPTION, (RtToken) "string camerahit", &s, RI_NULL);
}

// exactly one diagnostic since the last clear: its code, never RIE_LOG, and a substring list
static void expectOneDiagnostic(int code, const char *label, const std::vector<const char *> &parts) {
    CHECK(diagnostics.size() == 1, label);
    if (diagnostics.size() == 1) {
        const Diagnostic &d = diagnostics.front();
        fprintf(stderr, "    %s: code %d: %s", label, d.code, d.message.c_str());
        CHECK(d.code == code, label);
        CHECK(d.code != RIE_LOG, "never CODE_LOG");
        for (const char *p : parts)
            CHECK(d.message.find(p) != std::string::npos, p);
    }
    diagnostics.clear();
}

// ---- parse --------------------------------------------------------------------------------------------------------------------
static void parse() {
    RiBegin(RI_NULL);
    RiErrorHandler(capture);
    int one = 1;
    RiOption(RI_LIMITS, RI_NUMTHREADS, &one, RI_NULL);
    RiFormat(8, 8, 1);
    RiDisplay("cell-option-parse.tif", "file", "rgba", RI_NULL);

    std::string s;
    CHECK(options()->cameraHits == CameraHitShading::Cells, "the default is cells (the flip, T129)");
    CHECK(options()->cameraHits == kDefaultCameraHits, "and it is the one named constant");
    CHECK(findCameraHits(options(), s) && s == "cells", "the default reads back as cells");

    diagnostics.clear();
    optionInline("cells");
    CHECK(diagnostics.empty(), "a valid value reports nothing");
    CHECK(options()->cameraHits == CameraHitShading::Cells, "the inline spelling stores cells");
    CHECK(findCameraHits(options(), s) && s == "cells", "cells reads back");
    optionInline("hits");
    CHECK(options()->cameraHits == CameraHitShading::Hits, "the inline spelling stores hits");
    optionDeclared("cells");
    CHECK(diagnostics.empty(), "the pre-declared spelling reports nothing");
    CHECK(options()->cameraHits == CameraHitShading::Cells, "the pre-declared spelling stores cells");
    CHECK(findCameraHits(options(), s) && s == "cells", "and reads back");

    // errors: one diagnostic each, never RIE_LOG, the setting left unchanged
    diagnostics.clear();
    optionMisspelt();
    expectOneDiagnostic(RIE_BADTOKEN, "a misspelt token", {"Unknown shadingrate option", "camerahit"});
    CHECK(options()->cameraHits == CameraHitShading::Cells, "a misspelt token leaves the setting unchanged");
    optionInline("bogus");
    expectOneDiagnostic(RIE_RANGE, "an unknown value", {"shadingrate camerahits", "unknown value", "bogus", "hits or cells"});
    CHECK(options()->cameraHits == CameraHitShading::Cells, "an unknown value leaves the setting unchanged");
    optionInline("Cells");
    expectOneDiagnostic(RIE_RANGE, "the values are case sensitive", {"Cells"});
    optionInline("hits");
    CHECK(options()->cameraHits == CameraHitShading::Hits, "a valid value after the errors is stored");

    RiErrorHandler(ignoreDiagnostics);
    RiEnd();
}

// ---- roundtrip ------------------------------------------------------------------------------------------------------------------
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

// Parse a RIB with a renderer context (no frame is rendered: a RIB with no WorldEnd) and read the setting back
static bool parseWithRenderer(const std::string &rib, CameraHitShading &out) {
    RiBegin(RI_NULL);
    RiErrorHandler(capture);
    diagnostics.clear();
    RiReadArchive((RtString)rib.c_str(), nullptr, RI_NULL);
    out = options()->cameraHits;
    const bool clean = diagnostics.empty();
    RiErrorHandler(ignoreDiagnostics);
    RiEnd();
    return clean;
}

static void parseIntoWriter(const std::string &rib, const std::string &out) {
    RiBegin((RtToken)out.c_str());
    // The RIB writer never goes through CRenderer::beginRenderer(): the parser's declarations and arena are set up by hand
    CRenderer::initDeclarations();
    globalArena.init();
    ribParse(rib.c_str(), nullptr);
    globalArena.tini();
    CRenderer::shutdownDeclarations();
    RiEnd();
}

static void roundtrip() {
    ScopedTempDir scratch("cell_option");
    const std::string dir = scratch.path();
    const std::string declared = dir + "/declared.rib", inlined = dir + "/inline.rib", written = dir + "/written.rib", writtenInline = dir + "/written-inline.rib",
                      again = dir + "/again.rib";
    // no world block: RiEnd in an open one is refused ("Bad scope")
    writeFile(declared, "Option \"shadingrate\" \"camerahits\" [\"cells\"]\n");
    writeFile(inlined, "Option \"shadingrate\" \"string camerahits\" [\"cells\"]\n");

    CameraHitShading v = CameraHitShading::Hits;
    // 1. the parser accepts both spellings and stores the same setting (the oracle prepends the pre-declared one)
    CHECK(parseWithRenderer(declared, v) && v == CameraHitShading::Cells, "the declared spelling parses");
    CHECK(parseWithRenderer(inlined, v) && v == CameraHitShading::Cells, "the inline spelling parses");

    // 2. parser -> writer: the statement is written, bare
    parseIntoWriter(declared, written);
    parseIntoWriter(inlined, writtenInline);
    for (const std::string &path : {written, writtenInline}) {
        const std::string text = slurp(path);
        fprintf(stderr, "%s:\n%s\n", path.c_str(), text.c_str());
        CHECK(text.find("Option \"shadingrate\"") != std::string::npos, "the writer writes the Option statement");
        CHECK(text.find("camerahits") != std::string::npos && text.find("cells") != std::string::npos, "with its token and value");
    }

    // 3. writer -> parser: the re-parsed setting equals the original; the writer's output is stable
    CHECK(parseWithRenderer(written, v) && v == CameraHitShading::Cells, "the written text re-parses to cells");
    CHECK(parseWithRenderer(writtenInline, v) && v == CameraHitShading::Cells, "and so does the inline one");
    parseIntoWriter(written, again);
    CHECK(ribTextWithoutCreationDate(slurp(again)) == ribTextWithoutCreationDate(slurp(written)), "writing what it wrote gives the same text");

    for (const std::string &p : {declared, inlined, written, writtenInline, again})
        unlink(p.c_str());
    rmdir(dir.c_str());
}

// ---- frameparams ----------------------------------------------------------------------------------------------------------------
namespace {
    class CCheckContext : public CRendererContext {
        public:
            CameraHitShading seen = CameraHitShading::Hits;
            int objects = 0;
            virtual void addObject(CObject *o) {
                seen = openrender::frameParams().cameraHits;
                ++objects;
                CRendererContext::addObject(o);
            }
    };
    CCheckContext *g_context = nullptr;
    CRiInterface *makeContext() {
        g_context = new CCheckContext();
        return g_context;
    }

    // One frame; value == nullptr: no Option statement. Returns what FrameParams::cameraHits read inside the frame.
    CameraHitShading frame(const char *value, int &objects) {
        RiSetContextFactory(makeContext);
        RiBegin(RI_NULL);
        RiHider("raytrace", RI_NULL);
        RiFormat(8, 8, 1);
        RiPixelSamples(1, 1);
        RiDisplay("cell-option-frame.tif", "file", "rgba", RI_NULL);
        if (value != nullptr)
            optionInline(value);
        RiWorldBegin();
        RiAttributeBegin();
        RiTranslate(0.0f, 0.0f, 5.0f);
        RiSphere(1.0f, -1.0f, 1.0f, 360.0f, RI_NULL);
        RiAttributeEnd();
        const CameraHitShading seen = g_context->seen;
        objects = g_context->objects;
        RiWorldEnd();
        RiEnd();
        RiSetContextFactory(NULL);
        g_context = nullptr;
        return seen;
    }
} // namespace

static void frameparams() {
    const openrender::FrameParams *dflt = &openrender::frameParams();
    CHECK(dflt->cameraHits == CameraHitShading::Cells, "the default FrameParams carries cells");

    int n = 0;
    CHECK(frame(nullptr, n) == CameraHitShading::Cells && n == 1, "no Option: the frame reads cells");
    CHECK(frame("cells", n) == CameraHitShading::Cells && n == 1, "Option cells before WorldBegin: the frame reads cells");
    CHECK(frame("hits", n) == CameraHitShading::Hits && n == 1, "Option hits: the frame reads hits");
    // a fresh session starts from the default again (the setting is the session's, not a process static)
    CHECK(frame(nullptr, n) == CameraHitShading::Cells, "the next session with no Option reads cells again");
    CHECK(&openrender::frameParams() == dflt, "after the frame the default value is installed again");
    CHECK(openrender::frameParams().cameraHits == CameraHitShading::Cells, "and it carries cells");
}

int main(int argc, char *argv[]) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "parse")
        parse();
    else if (mode == "roundtrip")
        roundtrip();
    else if (mode == "frameparams")
        frameparams();
    else {
        fprintf(stderr, "usage: %s parse|roundtrip|frameparams\n", argv[0]);
        return 2;
    }
    printf("CellOption_%s: %d checks passed, %d failed\n", mode.c_str(), g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
