/*
 * Spec 034, Phase 2 (T022), labels networks, scene_interface: what each existing call site does with a `reference` declaration (contracts/
 * reference-parameters.md "Who accepts it", plan K-6). In a renderer session (RiBegin(RI_NULL)), one archive per site, one section per ctest
 * (argv[1]).
 *
 * Characterisation (green on arrival: they pin the starting tree's text and must stay green; a scratch flip of one expected string shows each red):
 *   Declare        Network_Refusal_Declare: `Declare "r1" "reference float r1"` reports nothing and declares nothing (riRetrieveVariable answers null)
 *   Attribute      Network_Refusal_Attribute: `Attribute "user" "reference float rf" ["a:b"]` reports `Parameter "reference float rf" is not declared`
 *   Option         Network_Refusal_Option: the same text for Option
 *   DisplayChannel Network_Refusal_DisplayChannel: `DisplayChannel "reference float chan"` reports nothing and registers no channel
 *   Hider          Network_Refusal_Hider: the same text for Hider
 *
 * New behaviour (red on the starting tree):
 *   Primitive      Network_Refusal_Primitive: a primitive's `"reference float rp" ["a:b"]` reports, with CODE_BADTOKEN, `Parameter "reference float rp" is
 *                  a reference; a reference parameter is accepted only by Pattern, Bxdf, Surface and Displacement` and no longer "is not declared"
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "common/diagnostics.h"
#include "ri.h"
#include "riServices.h"

namespace {

    int g_failures = 0;
#define NW_CHECK(cond)                                                                    \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

    struct Diagnostic {
            int code, severity;
            std::string message;
    };
    std::vector<Diagnostic> g_diagnostics;
    void capture(RtInt code, RtInt severity, const char *message) { g_diagnostics.push_back({code, severity, message}); }
    void dump(const char *what) {
        for (const Diagnostic &d : g_diagnostics)
            std::fprintf(stderr, "  [%s] code=%d severity=%d %s", what, d.code, d.severity, d.message.c_str());
    }
    bool has(const std::string &text) {
        for (const Diagnostic &d : g_diagnostics)
            if (d.message.find(text) != std::string::npos)
                return true;
        return false;
    }
    int withCode(int code) {
        int n = 0;
        for (const Diagnostic &d : g_diagnostics)
            n += d.code == code ? 1 : 0;
        return n;
    }

    void writeFile(const std::string &path, const std::string &text) {
        std::ofstream f(path);
        f << text;
    }

    // Reads `body` as an archive in a renderer session, in the world block when `inWorld`; the diagnostics land in g_diagnostics
    void readArchive(const std::string &body, bool inWorld) {
        const std::string path = "reference_sites.rib";
        writeFile(path, body);
        g_diagnostics.clear();
        RiBegin(RI_NULL);
        RiErrorHandler(capture);
        RiFormat(8, 8, 1);
        if (inWorld)
            RiWorldBegin();
        RiReadArchive(const_cast<RtString>(path.c_str()), nullptr, RI_NULL);
        if (inWorld)
            RiWorldEnd();
    }
    void endSession() {
        RiEnd();
        unlink("reference_sites.rib");
    }

    void sectionDeclare() {
        readArchive("Declare \"r1\" \"reference float r1\"\nDeclare \"r2\" \"uniform reference float r2\"\n", false);
        if (!g_diagnostics.empty())
            dump("Declare");
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(riRetrieveVariable("r1") == nullptr);
        NW_CHECK(riRetrieveVariable("r2") == nullptr);
        endSession();
    }

    void sectionAttribute() {
        readArchive("Attribute \"user\" \"reference float rf\" [\"a:b\"]\n", false);
        NW_CHECK(g_diagnostics.size() == 1);
        NW_CHECK(withCode(RIE_BADTOKEN) == 1);
        NW_CHECK(has("Parameter \"reference float rf\" is not declared\n"));
        if (g_diagnostics.size() != 1)
            dump("Attribute");
        endSession();
    }

    void sectionOption() {
        readArchive("Option \"user\" \"reference float ro\" [\"a:b\"]\n", false);
        NW_CHECK(g_diagnostics.size() == 1);
        NW_CHECK(withCode(RIE_BADTOKEN) == 1);
        NW_CHECK(has("Parameter \"reference float ro\" is not declared\n"));
        if (g_diagnostics.size() != 1)
            dump("Option");
        endSession();
    }

    void sectionDisplayChannel() {
        readArchive("DisplayChannel \"reference float chan\"\n", false);
        if (!g_diagnostics.empty())
            dump("DisplayChannel");
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(riRetrieveVariable("chan") == nullptr);
        endSession();
    }

    void sectionHider() {
        readArchive("Hider \"hidden\" \"reference float rh\" [\"a:b\"]\n", false);
        NW_CHECK(g_diagnostics.size() == 1);
        NW_CHECK(withCode(RIE_BADTOKEN) == 1);
        NW_CHECK(has("Parameter \"reference float rh\" is not declared\n"));
        if (g_diagnostics.size() != 1)
            dump("Hider");
        endSession();
    }

    void sectionPrimitive() {
        readArchive("Polygon \"P\" [0 0 1  1 0 1  1 1 1] \"reference float rp\" [\"a:b\"]\n", true);
        NW_CHECK(g_diagnostics.size() == 1);
        NW_CHECK(withCode(RIE_BADTOKEN) == 1);
        NW_CHECK(has("Parameter \"reference float rp\" is a reference; a reference parameter is accepted only by Pattern, Bxdf, Surface and Displacement\n"));
        NW_CHECK(!has("is not declared"));
        if (g_diagnostics.size() != 1 || !has("is a reference"))
            dump("Primitive");
        endSession();
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Declare")
        sectionDeclare();
    else if (which == "Attribute")
        sectionAttribute();
    else if (which == "Option")
        sectionOption();
    else if (which == "DisplayChannel")
        sectionDisplayChannel();
    else if (which == "Hider")
        sectionHider();
    else if (which == "Primitive")
        sectionPrimitive();
    else {
        std::printf("usage: test_reference_sites <Declare|Attribute|Option|DisplayChannel|Hider|Primitive>\n");
        return 2;
    }
    if (g_failures != 0) {
        std::printf("Network_Refusal_%s: FAILED (%d)\n", which.c_str(), g_failures);
        return 1;
    }
    std::printf("Network_Refusal_%s: ok\n", which.c_str());
    return 0;
}
