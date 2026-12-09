/*
 * Spec 034, Phase 2 (T020), labels networks, scene_interface: the Pattern statement as the Scene Interface carries it (contracts/pattern-statement.md
 * "RIB", "C API", "Back-ends"). A recording CRiInterface registered as a named back-end ("pattern-record") and started with RiBeginBackEnd, so the
 * session is CRiStandardSession and a context of this file, never the renderer core: nothing here depends on what the core does with the statement
 * (Phase 3). One program, one section per ctest (argv[1]).
 *
 *   Rib            Pattern_Grammar_Rib: `Pattern "n" "h" "float f" [1]` reaches RiPatternV with the name, the handle and the parameter list;
 *                  a second statement with a literal and a reference declaration passes both as written
 *   MissingHandle  Pattern_Grammar_MissingHandle: `Pattern "checker" "float frequency" [8]` is a syntax error at [8] (the handle is mandatory,
 *                  there is no one-string form): the parser reports "RIB Parse error" and the parameter never reaches the back-end
 *   CApi           Pattern_Grammar_CApi: RiPattern (variadic) and RiPatternV reach the same hook with the same arguments
 *   ObjectBegin    Pattern_Grammar_ObjectBegin: inside ObjectBegin the call is refused as an out-of-scope request ("Bad scope for RiPattern",
 *                  RISpec 3.2 section 5.10, GitHub #207, VALID_BXDF_BLOCKS), however deep in blocks it sits; nothing reaches the back-end
 *   BeforeWorldBegin  Pattern_Grammar_BeforeWorldBegin: valid wherever Bxdf is (before WorldBegin, in an attribute block, in the world), no diagnostic
 *
 * Red on the starting tree: does not compile (RiPattern, RiPatternV and CRiInterface::RiPatternV do not exist).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "common/memory.h"
#include "ri.h"
#include "riHooks.h"
#include "riInterface.h"
#include "rib.h"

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
    bool anyDiagnosticNaming(const std::string &a, const std::string &b = "") {
        for (const Diagnostic &d : g_diagnostics)
            if (d.message.find(a) != std::string::npos && (b.empty() || d.message.find(b) != std::string::npos))
                return true;
        return false;
    }
    int diagnosticsWithCode(int code) {
        int n = 0;
        for (const Diagnostic &d : g_diagnostics)
            n += d.code == code ? 1 : 0;
        return n;
    }

    // What RiPatternV received: the name, the handle (empty for a null one), every token and, for a float parameter, its first value; for a
    // string parameter its first string
    struct Call {
            std::string name, handle;
            bool nullHandle = false;
            std::vector<std::string> tokens;
            std::vector<float> firstFloat;
            std::vector<std::string> firstString;
    };
    std::vector<Call> g_calls;

    class CRecorder : public CRiInterface {
        public:
            void RiPatternV(const char *name, const char *handle, int n, const char *tokens[], const void *params[]) override {
                Call c;
                c.name = name != nullptr ? name : "<null>";
                c.nullHandle = handle == nullptr;
                c.handle = handle != nullptr ? handle : "";
                for (int i = 0; i < n; ++i) {
                    c.tokens.push_back(tokens[i]);
                    const bool isString = std::strstr(tokens[i], "string") != nullptr || std::strstr(tokens[i], "reference") != nullptr;
                    c.firstFloat.push_back(isString ? 0.0f : static_cast<const float *>(params[i])[0]);
                    c.firstString.push_back(isString ? static_cast<const char *const *>(params[i])[0] : "");
                }
                g_calls.push_back(c);
            }
    };

    CRiInterface *makeRecorder(void *) { return new CRecorder(); }

    // A session of the recording back-end: the arena and the standard services are the caller's to end with finish()
    CRiInterface *g_context = nullptr;
    void start() {
        g_calls.clear();
        g_diagnostics.clear();
        RiRegisterBackEnd("pattern-record", &makeRecorder);
        globalArena.init();
        g_context = RiBeginBackEnd("pattern-record", nullptr);
        NW_CHECK(g_context != nullptr);
        RiErrorHandler(capture);
    }
    void finish() {
        RiEndBackEnd(g_context);
        globalArena.tini();
        g_context = nullptr;
    }

    void writeFile(const std::string &path, const std::string &text) {
        std::ofstream f(path);
        f << text;
    }

    // ---- Rib -------------------------------------------------------------------------------------------------------------
    void sectionRib() {
        writeFile("pattern_rib.rib",
                  "Pattern \"n\" \"h\" \"float f\" [1]\n"
                  "Pattern \"m\" \"h2\" \"uniform float g\" [2.5] \"reference color Kd\" [\"chk:Cout\"]\n"
                  "Pattern \"plain\" \"h3\"\n");
        start();
        ribParse("pattern_rib.rib", nullptr);
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(g_calls.size() == 3);
        if (g_calls.size() == 3) {
            NW_CHECK(g_calls[0].name == "n" && g_calls[0].handle == "h" && !g_calls[0].nullHandle);
            NW_CHECK(g_calls[0].tokens.size() == 1 && g_calls[0].tokens[0] == "float f" && g_calls[0].firstFloat[0] == 1.0f);
            NW_CHECK(g_calls[1].name == "m" && g_calls[1].handle == "h2");
            NW_CHECK(g_calls[1].tokens.size() == 2 && g_calls[1].tokens[0] == "uniform float g" && g_calls[1].firstFloat[0] == 2.5f);
            NW_CHECK(g_calls[1].tokens.size() == 2 && g_calls[1].tokens[1] == "reference color Kd" && g_calls[1].firstString[1] == "chk:Cout");
            NW_CHECK(g_calls[2].name == "plain" && g_calls[2].handle == "h3" && g_calls[2].tokens.empty());
        }
        finish();
        unlink("pattern_rib.rib");
    }

    // ---- MissingHandle ---------------------------------------------------------------------------------------------------
    void sectionMissingHandle() {
        writeFile("pattern_nohandle.rib", "Pattern \"checker\" \"float frequency\" [8]\n");
        start();
        ribParse("pattern_nohandle.rib", nullptr);
        // The rule is `Pattern <name> <handle> <parameter list>`, so the second string is the handle and `[8]` cannot follow it: the parser reports a
        // syntax error at `[`. Bison's default reduction runs the statement's action before it looks at `[`, so the back-end can see the statement
        // with the handle "float frequency" and no parameter (finding F3 of validation.md); what it must never see is the parameter, and the error must be reported.
        for (const Call &c : g_calls)
            NW_CHECK(c.tokens.empty());
        NW_CHECK(g_calls.size() <= 1);
        NW_CHECK(anyDiagnosticNaming("RIB Parse error")); // the parser's report of a syntax error
        finish();
        unlink("pattern_nohandle.rib");
    }

    // ---- CApi ------------------------------------------------------------------------------------------------------------
    void sectionCApi() {
        start();
        RtFloat f = 0.5f;
        RiPattern("n", "h", "float f", &f, RI_NULL);
        RtToken tokens[1] = {const_cast<RtToken>("float g")};
        RtFloat g = 3.0f;
        RtPointer values[1] = {&g};
        RiPatternV("m", "h2", 1, tokens, values);
        RiPatternV("p", "h3", 0, nullptr, nullptr);
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(g_calls.size() == 3);
        if (g_calls.size() == 3) {
            NW_CHECK(g_calls[0].name == "n" && g_calls[0].handle == "h" && g_calls[0].tokens.size() == 1 && g_calls[0].firstFloat[0] == 0.5f);
            NW_CHECK(g_calls[1].name == "m" && g_calls[1].handle == "h2" && g_calls[1].tokens[0] == "float g" && g_calls[1].firstFloat[0] == 3.0f);
            NW_CHECK(g_calls[2].name == "p" && g_calls[2].handle == "h3" && g_calls[2].tokens.empty());
        }
        finish();
    }

    // ---- ObjectBegin -----------------------------------------------------------------------------------------------------
    void sectionObjectBegin() {
        start();
        RiWorldBegin();
        RiObjectBegin();
        g_diagnostics.clear();
        RtFloat f = 1.0f;
        RiPattern("n", "h", "float f", &f, RI_NULL); // refused: check() reports "Bad scope" and the statement is ignored
        NW_CHECK(diagnosticsWithCode(RIE_NESTING) == 1);
        NW_CHECK(anyDiagnosticNaming("Bad scope", "RiPattern"));
        NW_CHECK(g_calls.empty());
        RiObjectEnd();
        g_diagnostics.clear();
        RiPattern("n3", "h3", RI_NULL); // outside the block the same statement is accepted
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(g_calls.size() == 1 && g_calls[0].name == "n3");
        RiWorldEnd();
        finish();
    }

    // ---- BeforeWorldBegin ------------------------------------------------------------------------------------------------
    void sectionBeforeWorldBegin() {
        start();
        RiPattern("pre", "h0", RI_NULL); // before WorldBegin, as Bxdf is
        RiWorldBegin();
        RiAttributeBegin();
        RiPattern("in", "h1", RI_NULL);
        RiAttributeEnd();
        RiPattern("world", "h2", RI_NULL);
        RiWorldEnd();
        NW_CHECK(g_diagnostics.empty());
        NW_CHECK(g_calls.size() == 3);
        if (g_calls.size() == 3)
            NW_CHECK(g_calls[0].name == "pre" && g_calls[1].name == "in" && g_calls[2].name == "world");
        finish();
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Rib")
        sectionRib();
    else if (which == "MissingHandle")
        sectionMissingHandle();
    else if (which == "CApi")
        sectionCApi();
    else if (which == "ObjectBegin")
        sectionObjectBegin();
    else if (which == "BeforeWorldBegin")
        sectionBeforeWorldBegin();
    else {
        std::printf("usage: test_pattern_statement <Rib|MissingHandle|CApi|ObjectBegin|BeforeWorldBegin>\n");
        return 2;
    }
    if (g_failures != 0) {
        std::printf("Pattern_Grammar_%s: FAILED (%d)\n", which.c_str(), g_failures);
        return 1;
    }
    std::printf("Pattern_Grammar_%s: ok\n", which.c_str());
    return 0;
}
