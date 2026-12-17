/*
 * Spec 042, Phase 2 (T030), Fallback_Token_*: the `surfacefallback` token through the four layers (FR-017, data-model.md "Fallback mode",
 * contracts/estimator-and-cells.md section 4).
 *
 *   Parse        Option and Attribute "shade" "string surfacefallback" take emission (the default), hybrid and error; the attribute wins over the option
 *   Scope        the attribute is scoped by AttributeBegin/End and the option by FrameBegin/End
 *   BadValue     a bad value is one CODE_RANGE (RIE_RANGE) and keeps the previous value
 *   Declared     the declared set holds the new name (the count move of declared_set.txt is T048)
 *   RoundTrip    ribOut writes both and the written scene parses back to the same state
 *   Classic_NoEffect (Fallback_Classic_NoEffect) under classic the value is stored and never read: a scene with `error` renders as one without it
 *   (the Python and Lua helpers: Fallback_Token_Bindings_python and _lua, tests/python and tests/lua)
 *
 * Red on the Phase 1 tree: does not compile (RI_SURFACEFALLBACK, SurfaceFallback, COptions::surfaceFallback, CAttributes::surfaceFallback).
 */
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "attributes.h"
#include "directHarness.h"
#include "options.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "rib.h"
#include "stateVocabulary.h"
#include "support/ribTextCompare.h"

using namespace directtest;

namespace {

    struct Diagnostic {
            int code, severity;
            std::string message;
    };
    std::vector<Diagnostic> g_diagnostics;
    void capture(RtInt code, RtInt severity, const char *message) { g_diagnostics.push_back({code, severity, message}); }

    COptions *options() { return CRenderer::context->getOptions(); }
    CAttributes *attributes() { return CRenderer::context->getAttributes(FALSE); }

    void optionValue(const char *v) {
        RtString s = const_cast<RtString>(v);
        RiOption(RI_SHADE, RI_SURFACEFALLBACK, &s, RI_NULL);
    }
    void attributeValue(const char *v) {
        RtString s = const_cast<RtString>(v);
        RiAttribute(RI_SHADE, RI_SURFACEFALLBACK, &s, RI_NULL);
    }

    void sectionParse() {
        RiBegin(RI_NULL);
        RiErrorHandler(capture);
        DR_CHECK((int)options()->surfaceFallback == (int)SurfaceFallback::Emission); // the default
        DR_CHECK((int)attributes()->surfaceFallback == (int)SurfaceFallback::Unset);
        for (auto pair : {std::pair<const char *, SurfaceFallback>{"emission", SurfaceFallback::Emission}, {"hybrid", SurfaceFallback::Hybrid}, {"error", SurfaceFallback::Error}}) {
            optionValue(pair.first);
            DR_CHECK((int)options()->surfaceFallback == (int)pair.second);
            attributeValue(pair.first);
            DR_CHECK((int)attributes()->surfaceFallback == (int)pair.second);
        }
        // the attribute wins over the option: the attributes' value is what resolveSurfaceFallback returns when set
        optionValue("emission");
        attributeValue("error");
        DR_CHECK((int)resolveSurfaceFallback(attributes()->surfaceFallback, options()->surfaceFallback) == (int)SurfaceFallback::Error);
        RiAttributeBegin();
        RiAttributeEnd();
        DR_CHECK(g_diagnostics.empty());
        RiEnd();
    }

    void sectionScope() {
        RiBegin(RI_NULL);
        RiErrorHandler(capture);
        attributeValue("hybrid");
        RiAttributeBegin();
        DR_CHECK((int)attributes()->surfaceFallback == (int)SurfaceFallback::Hybrid); // a block inherits
        attributeValue("error");
        DR_CHECK((int)attributes()->surfaceFallback == (int)SurfaceFallback::Error);
        RiAttributeEnd();
        DR_CHECK((int)attributes()->surfaceFallback == (int)SurfaceFallback::Hybrid); // restored
        optionValue("hybrid");
        RiFrameBegin(1);
        optionValue("error");
        DR_CHECK((int)options()->surfaceFallback == (int)SurfaceFallback::Error);
        RiFrameEnd();
        DR_CHECK((int)options()->surfaceFallback == (int)SurfaceFallback::Hybrid);
        RiEnd();
        DR_CHECK(g_diagnostics.empty());
    }

    void sectionBadValue() {
        RiBegin(RI_NULL);
        RiErrorHandler(capture);
        g_diagnostics.clear();
        attributeValue("hybrid");
        attributeValue("fog"); // outside the three spellings
        DR_CHECK_INT(g_diagnostics.size(), 1);
        if (!g_diagnostics.empty()) {
            DR_CHECK(g_diagnostics[0].code == RIE_RANGE);
            const std::string &m = g_diagnostics[0].message;
            DR_CHECK(m.find("fog") != std::string::npos && m.find("emission") != std::string::npos && m.find("hybrid") != std::string::npos && m.find("error") != std::string::npos);
        }
        DR_CHECK((int)attributes()->surfaceFallback == (int)SurfaceFallback::Hybrid); // the previous value is kept
        g_diagnostics.clear();
        optionValue("error");
        optionValue("fog");
        DR_CHECK(g_diagnostics.size() == 1 && g_diagnostics[0].code == RIE_RANGE);
        DR_CHECK((int)options()->surfaceFallback == (int)SurfaceFallback::Error);
        RiEnd();
    }

    void sectionDeclared() {
        RiBegin(RI_NULL);
        EVariableType type = TYPE_FLOAT;
        const void *value = nullptr;
        int iv = 0;
        float fv = 0;
        DR_CHECK(options()->find("surfacefallback", RI_SHADE, type, value, iv, fv) && type == TYPE_STRING && value != nullptr);
        DR_CHECK(std::string((const char *)value) == "emission"); // unset answers the default
        DR_CHECK(attributes()->find("surfacefallback", RI_SHADE, type, value, iv, fv) && type == TYPE_STRING);
        RiEnd();
    }

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }
    void writeFile(const std::string &path, const std::string &text) {
        std::ofstream f(path);
        f << text;
    }
    struct Fallbacks {
            SurfaceFallback option, attribute;
            bool operator==(const Fallbacks &o) const { return option == o.option && attribute == o.attribute; }
    };
    Fallbacks parseWithRenderer(const std::string &rib) {
        RiBegin(RI_NULL);
        RiReadArchive((RtString)rib.c_str(), nullptr, RI_NULL);
        const Fallbacks f{options()->surfaceFallback, attributes()->surfaceFallback};
        RiEnd();
        return f;
    }
    void parseIntoWriter(const std::string &rib, const std::string &out) {
        RiBegin((RtToken)out.c_str());
        CRenderer::initDeclarations();
        globalArena.init();
        ribParse(rib.c_str(), nullptr);
        globalArena.tini();
        CRenderer::shutdownDeclarations();
        RiEnd();
    }

    void sectionRoundTrip() {
        auto scratch = scratchDir("surfacefallback_roundtrip");
        const std::string dir = scratch->path();
        const std::string declared = dir + "/declared.rib", inlined = dir + "/inline.rib", written = dir + "/written.rib", again = dir + "/again.rib";
        writeFile(declared, "Option \"shade\" \"surfacefallback\" [\"hybrid\"]\nAttribute \"shade\" \"surfacefallback\" [\"error\"]\n");
        writeFile(inlined, "Option \"shade\" \"string surfacefallback\" [\"hybrid\"]\nAttribute \"shade\" \"string surfacefallback\" [\"error\"]\n");
        const Fallbacks expected{SurfaceFallback::Hybrid, SurfaceFallback::Error};
        DR_CHECK(parseWithRenderer(declared) == expected);
        DR_CHECK(parseWithRenderer(inlined) == expected);
        parseIntoWriter(declared, written);
        const std::string text = slurp(written);
        const size_t option = text.find("Option \"shade\""), attribute = text.find("Attribute \"shade\"");
        DR_CHECK(option != std::string::npos && attribute != std::string::npos && option < attribute);
        DR_CHECK(text.find("surfacefallback") != std::string::npos && text.find("hybrid") != std::string::npos && text.find("error") != std::string::npos);
        DR_CHECK(parseWithRenderer(written) == expected);
        parseIntoWriter(written, again); // stable
        DR_CHECK(ribTextWithoutCreationDate(slurp(again)) == ribTextWithoutCreationDate(slurp(written)));
        // a scene that never sets it writes no surfacefallback line (the existing ribOut references do not move)
        writeFile(dir + "/plain.rib", "Option \"shade\" \"closuremode\" [\"both\"]\n");
        parseIntoWriter(dir + "/plain.rib", dir + "/plain-out.rib");
        DR_CHECK(slurp(dir + "/plain-out.rib").find("surfacefallback") == std::string::npos);
    }

    // Under classic the value is stored and never read: a scene with `error` renders the same image as one without it
    void sectionClassicNoEffect() {
        auto render = [](const char *statement) {
            SessionOptions o;
            o.hider = "raytrace";
            o.cameraHits = "hits";
            o.size = 8;
            o.closureMode = "";
            o.rib = std::string("FrameBegin 1\n") + statement + "Projection \"orthographic\"\nWorldBegin\nAttributeBegin\nColor [0.25 0.5 0.75]\nSurface \"constant\"\n"
                    "Polygon \"P\" [-4 4 1  4 4 1  4 -4 1  -4 -4 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";
            return runSession(o);
        };
        const SessionResult plain = render("");
        const SessionResult error = render("Option \"shade\" \"surfacefallback\" [\"error\"]\n");
        DR_CHECK_INT(error.errors, 0);
        DR_CHECK(DR_CHECK_IMAGES("surfacefallback error under classic", plain, error, 64, 0.0));
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Parse")
        sectionParse();
    else if (which == "Scope")
        sectionScope();
    else if (which == "BadValue")
        sectionBadValue();
    else if (which == "Declared")
        sectionDeclared();
    else if (which == "RoundTrip")
        sectionRoundTrip();
    else if (which == "Classic_NoEffect") {
        sectionClassicNoEffect();
        return DR_RESULT("Fallback_Classic_NoEffect");
    }
    else {
        std::printf("usage: test_fallback_token <Parse|Scope|BadValue|Declared|RoundTrip|Classic_NoEffect>\n");
        return 2;
    }
    return DR_RESULT(("Fallback_Token_" + which).c_str());
}
