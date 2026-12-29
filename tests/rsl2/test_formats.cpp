/**
 * tests/rsl2/test_formats.cpp
 *
 * Spec 044, Phase 3 (tasks.md T039 to T049): Rsl2_FormatVersions, the engine's loaders. The program links libRSLRuntime (libshader_shading) and never
 * libRSLInfo (gotcha 42); the other readers are test_formats_info.cpp (libRSLInfo) and test_formats_shade.cpp (libRSLShade).
 *
 * `Rsl2_FormatVersions` adds only what spec 044 introduces. The LibShader_Format_* family (src/libshader/tests/test_format_versions.cpp) already covers an
 * older and a newer MAJOR or MINOR refused, a lower minor loading and the compiler's own object loading.
 *
 *   rslo   parseShaderBuffer
 *            l0_ok.rslo        2.0.0, no format marker: loads (the control of the harness; every RSL 1 object)
 *            l1_ok.rslo        2.1.0 with `#!format 2.0` and two `resizable` variable lines: loads, CShader::languageVersion is "2.0"
 *            l1_nomarker.rslo    2.1.0 without the marker: loads (the minor is ordinary), languageVersion is ""
 *            v20_format.rslo     2.0.0 with the `#!format` line: refused (the minor predates it)
 *            l1_format3.rslo   2.1.0 with `#!format 3.0`: refused (a language level this renderer does not run)
 *            v20_resizable.rslo 2.0.0 with a resizable variable: refused
 *   slo    parseSloShaderBuffer (JIT builds; each module is the real output of `oshader --jit` with its named metadata edited, slo_builder.h)
 *            plain, 2.0.0      loads, no language
 *            l1_ok, 2.3.0      the node openrender.shader.format "2.0" and a resizable variable: loads, languageVersion "2.0"
 *            resizable_ok, 2.3.0  Phase 10: the real `oshader --jit` output for a resizable local (no edit): format 2.3.0, a vars entry with the storage word "resizable"
 *                                 and the slot size "32", loads with languageVersion "2.0"
 *            l1_time, 2.3.0    also reads `time`: the time bits equal those of the 2.2.0 module (the reader looks for the node, not for the number)
 *            v22_format, 2.2.0   the marker node under a format that predates it: refused
 *            l1_nomarker, 2.3.0 a resizable variable and no marker: loads, languageVersion "1.0"
 *            l1_format3, 2.3.0  the marker says "3.0": refused
 *            dso, 2.3.0        a DSO operand call: the load meets the same outcome and messages as the 2.1.0 module (the operand path is reached)
 *   constants   the format constants: .rslo 2.0.0 for an RSL 1 object (RSLO_FORMAT_MINOR_BASE 0), 2.1.0 for a layer-1 one (RSLO_FORMAT_MINOR_LAYER1 1,
 *            RSLO_FORMAT_MINOR 1); .slo SLO_FORMAT_MINOR_LAYER1 3 and SLO_FORMAT_MINOR 3
 *
 * Red on the tree before T043 and T044: the constants and CShader::languageVersion do not exist (tested with the preprocessor and a requires
 * expression, so this program compiles and each missing piece is a named failure), and the loaders refuse or accept the wrong objects.
 */

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../support/scopedTempDir.h"
#include "common/diagnostics.h"
#include "common/memory.h"
#include "common/rsloFormat.h"
#include "common/sloFormat.h"
#include "format_support.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/sloLoader.h"
#include "ri.h"
#ifdef RSL2_HAVE_JIT
#include "slo_builder.h"
#endif

CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length);

using namespace rsl2fmt;

namespace {

    template <class T>
    concept HasLanguageVersion = requires(T t) { t.languageVersion; };

    std::vector<std::string> g_messages;

    // the error handler of the RiBegin session: the engine's lookups of the standard globals need the renderer's services, so the loaders run inside one
    void capture(RtInt, RtInt, const char *message) {
        g_messages.push_back(message);
    }

    std::string allMessages() {
        std::string all;
        for (const std::string &m : g_messages)
            all += m + (m.empty() || m.back() != '\n' ? "\n" : "");
        return all;
    }

    void showMessages(const char *what) {
        for (const std::string &m : g_messages)
            fprintf(stderr, "  [%s] %s%s", what, m.c_str(), (!m.empty() && m.back() == '\n') ? "" : "\n");
    }

    CShader *loadRslo(const char *file, const char *name) {
        const std::string bytes = objectBytes(file);
        RSL2_EXPECT_MSG(!bytes.empty(), file << " is missing (RSL2_OBJECT_DIR)");
        g_messages.clear();
        CShader *s = parseShaderBuffer(name, bytes.data(), bytes.size());
        showMessages(file);
        return s;
    }

    template <class S>
    std::string languageOf(S *s) {
        if constexpr (HasLanguageVersion<S>)
            return s->languageVersion;
        else
            return "<CShader has no languageVersion>";
    }

    void refusedRslo(const char *file, const char *name, const std::string &text) {
        CShader *s = loadRslo(file, name);
        RSL2_EXPECT_MSG(s == nullptr, file << " must be refused");
        RSL2_EXPECT_MSG(contains(allMessages(), text), file << ": the refusal must say \"" << text << "\"");
    }

    int constants() {
#ifdef RSLO_FORMAT_MINOR_LAYER1
        RSL2_EXPECT(RSLO_FORMAT_MINOR_BASE == 0);
        RSL2_EXPECT(RSLO_FORMAT_MINOR_LAYER1 == 1);
        RSL2_EXPECT(RSLO_FORMAT_MINOR == 1);
#else
        RSL2_EXPECT_MSG(false, "RSLO_FORMAT_MINOR_LAYER1 is not defined (common/rsloFormat.h)");
#endif
#ifdef SLO_FORMAT_MINOR_LAYER1
        RSL2_EXPECT(SLO_FORMAT_MINOR_LAYER1 == 3);
        RSL2_EXPECT(SLO_FORMAT_MINOR == 3);
#else
        RSL2_EXPECT_MSG(false, "SLO_FORMAT_MINOR_LAYER1 is not defined (common/sloFormat.h)");
#endif
        RSL2_EXPECT(RSLO_FORMAT_MAJOR == 2 && SLO_FORMAT_MAJOR == 2);
        RSL2_EXPECT_MSG(HasLanguageVersion<CShader>, "CShader::languageVersion does not exist (shading/shader.h)");
        return failures() != 0 ? 1 : 0;
    }

    int rslo() {
        CShader *control = loadRslo("l0_ok.rslo", "l0_ok");
        RSL2_EXPECT_MSG(control != nullptr, "the 2.0.0 control object must load: " << allMessages());
        if (control != nullptr)
            RSL2_EXPECT(languageOf(control).empty() || !HasLanguageVersion<CShader>);

        CShader *l1 = loadRslo("l1_ok.rslo", "l1_ok");
        RSL2_EXPECT_MSG(l1 != nullptr, "the 2.1.0 object with #!format 2.0 and resizable variables must load: " << allMessages());
        if (l1 != nullptr)
            RSL2_EXPECT_MSG(languageOf(l1) == "2.0", "languageVersion is \"" << languageOf(l1) << "\"");

        // the minor is ordinary: a 2.1.0 object without the marker is an RSL 1 object of that minor and loads
        CShader *nomarker = loadRslo("l1_nomarker.rslo", "l1_nomarker");
        RSL2_EXPECT_MSG(nomarker != nullptr, "the 2.1.0 object without the marker must load: " << allMessages());
        if (nomarker != nullptr)
            RSL2_EXPECT_MSG(languageOf(nomarker).empty() || !HasLanguageVersion<CShader>, "languageVersion is \"" << languageOf(nomarker) << "\"");
        refusedRslo("l1_format3.rslo", "l1_format3", rsloFormatUnknown("3.0"));
        refusedRslo("v20_format.rslo", "v20_format", rsloFormatTooOld("2.0.0"));
        refusedRslo("v20_resizable.rslo", "v20_resizable", rsloResizableTooOld("2.0.0"));
        return failures() != 0 ? 1 : 0;
    }

#ifdef RSL2_HAVE_JIT
    CShader *loadSlo(const std::string &path, const char *name) {
        const std::string bytes = readFile(path);
        RSL2_EXPECT_MSG(!bytes.empty(), path << " is missing");
        g_messages.clear();
        CSloModule *module = nullptr;
        CShader *s = parseSloShaderBuffer(name, bytes.data(), bytes.size(), &module);
        showMessages(name);
        return s;
    }

    int slo() {
        ScopedTempDir dir("rsl2_formats_slo");
        const std::string d = dir.path();

        SSloSpec plain;
        const std::string pPlain = buildSlo(d, "plain", plain);
        RSL2_EXPECT_MSG(!pPlain.empty(), "oshader --jit could not build the plain module (OSHADER_BIN)");
        if (pPlain.empty())
            return 1;
        int fmt[3] = {0, 0, 0};
        // GitHub #405: every module the compiler writes records 2.3.0 and a marker, "1.0" for a source within RISpec 3.2
        RSL2_EXPECT(sloFormatOf(pPlain, fmt) && fmt[0] == 2 && fmt[1] == SLO_FORMAT_MINOR_LAYER1);
        RSL2_EXPECT(sloHasNode(pPlain, "openrender.shader.format"));
        CShader *control = loadSlo(pPlain, "plain");
        RSL2_EXPECT_MSG(control != nullptr, "the plain module must load: " << allMessages());
        if (control != nullptr && HasLanguageVersion<CShader>)
            RSL2_EXPECT_MSG(languageOf(control) == "1.0", "languageVersion is \"" << languageOf(control) << "\"");
        // a module written before (2.0.0, no marker node) is RSL 1 and loads with no warning
        SSloSpec legacy;
        legacy.minor = 0;
        legacy.noMarker = true;
        const std::string pLegacy = buildSlo(d, "legacy", legacy);
        RSL2_EXPECT(!pLegacy.empty());
        if (!pLegacy.empty()) {
            CShader *old = loadSlo(pLegacy, "legacy");
            RSL2_EXPECT_MSG(old != nullptr, "the legacy module must load: " << allMessages());
            if (old != nullptr && HasLanguageVersion<CShader>)
                RSL2_EXPECT_MSG(languageOf(old).empty() || languageOf(old) == "1.0", "languageVersion is \"" << languageOf(old) << "\"");
        }

        SSloSpec l1;
        l1.minor = 3;
        l1.formatNode = "2.0";
        l1.resizableVar = true;
        const std::string pL1 = buildSlo(d, "l1_ok", l1);
        RSL2_EXPECT(!pL1.empty());
        CShader *s1 = pL1.empty() ? nullptr : loadSlo(pL1, "l1_ok");
        RSL2_EXPECT_MSG(s1 != nullptr, "the 2.3.0 module with the marker node and a resizable variable must load: " << allMessages());
        if (s1 != nullptr)
            RSL2_EXPECT_MSG(languageOf(s1) == "2.0", "languageVersion is \"" << languageOf(s1) << "\"");

        // the node of format 2.2.0 (spec 060) and the marker node of 2.3.0 live together: the reader looks for each node, not for the number
        SSloSpec timePlain;
        timePlain.source = ESource::Time;
        const std::string pTimePlain = buildSlo(d, "time_v22", timePlain);
        SSloSpec timeL1 = timePlain;
        timeL1.minor = 3;
        timeL1.formatNode = "2.0";
        const std::string pTimeL1 = buildSlo(d, "l1_time", timeL1);
        RSL2_EXPECT(!pTimePlain.empty() && !pTimeL1.empty());
        if (!pTimePlain.empty() && !pTimeL1.empty()) {
            RSL2_EXPECT(sloHasNode(pTimePlain, "openrender.shader.timeglobals"));
            CShader *a = loadSlo(pTimePlain, "time_v22");
            CShader *b = loadSlo(pTimeL1, "l1_time");
            RSL2_EXPECT_MSG(a != nullptr && b != nullptr, "both time modules must load: " << allMessages());
            if (a != nullptr && b != nullptr) {
                RSL2_EXPECT_MSG(a->timeGlobals != 0, "the time bits of the 2.2.0 module are 0");
                RSL2_EXPECT_MSG(a->timeGlobals == b->timeGlobals, "time bits " << a->timeGlobals << " against " << b->timeGlobals);
            }
        }

#ifdef RSL2_P10_SLO
        // Phase 10 (T139): a resizable local compiled by `oshader --jit` (no edit of the module): the format 2.3.0 and a vars entry [name, type, "resizable",
        // writable, "<slot bytes>", default] with the slot of an array header (32 bytes), which the loader turns into a uniform slot of that size (no refusal, no message)
        SSloSpec resizable;
        resizable.source = ESource::Resizable;
        const std::string pResizable = buildSlo(d, "resizable_ok", resizable);
        RSL2_EXPECT_MSG(!pResizable.empty(), "oshader --jit could not build the resizable module (the .slo of a resizable array)");
        if (!pResizable.empty()) {
            int rfmt[3] = {0, 0, 0};
            RSL2_EXPECT_MSG(sloFormatOf(pResizable, rfmt) && rfmt[0] == 2 && rfmt[1] == SLO_FORMAT_MINOR_LAYER1, "the module of a resizable array records 2." << rfmt[1] << ", want 2." << SLO_FORMAT_MINOR_LAYER1);
            const std::vector<std::string> entry = sloVarsEntry(pResizable, "a");
            RSL2_EXPECT_MSG(entry.size() == 6, "the vars entry of \"a\" has " << entry.size() << " strings, want 6");
            if (entry.size() == 6) {
                RSL2_EXPECT_MSG(entry[1] == "float", "type \"" << entry[1] << "\"");
                RSL2_EXPECT_MSG(entry[2] == "resizable", "storage word \"" << entry[2] << "\", want \"resizable\"");
                RSL2_EXPECT_MSG(entry[4] == "32", "slot size \"" << entry[4] << "\", want \"32\"");
            }
            CShader *r = loadSlo(pResizable, "resizable_ok");
            RSL2_EXPECT_MSG(r != nullptr, "the module of a resizable array must load: " << allMessages());
            if (r != nullptr && HasLanguageVersion<CShader>)
                RSL2_EXPECT_MSG(languageOf(r) == "2.0", "languageVersion is \"" << languageOf(r) << "\"");
        }
#endif

        // the minor is ordinary here too: 2.3.0 without the marker loads, and a marker that names a level this renderer does not run refuses
        SSloSpec noMarker;
        noMarker.minor = 3;
        noMarker.noMarker = true;
        noMarker.resizableVar = true;
        const std::string pNoMarker = buildSlo(d, "l1_nomarker", noMarker);
        SSloSpec three;
        three.minor = 3;
        three.formatNode = "3.0";
        const std::string pThree = buildSlo(d, "l1_format3", three);
        RSL2_EXPECT(!pNoMarker.empty() && !pThree.empty());
        if (!pNoMarker.empty() && !pThree.empty()) {
            CShader *n = loadSlo(pNoMarker, "l1_nomarker");
            RSL2_EXPECT_MSG(n != nullptr, "a 2.3.0 module without the marker must load: " << allMessages());
            if (n != nullptr)
                RSL2_EXPECT_MSG(languageOf(n).empty() || languageOf(n) == "1.0" || !HasLanguageVersion<CShader>, "languageVersion is \"" << languageOf(n) << "\"");
            CShader *t = loadSlo(pThree, "l1_format3");
            RSL2_EXPECT_MSG(t == nullptr, "a module whose marker says 3.0 must be refused");
            RSL2_EXPECT_MSG(contains(allMessages(), sloFormatUnknown("3.0")), "the refusal must say \"" << sloFormatUnknown("3.0") << "\"");
        }

        // a format that predates the marker node refuses it
        SSloSpec old;
        old.minor = 2;
        old.formatNode = "2.0";
        const std::string pOld = buildSlo(d, "v22_format", old);
        RSL2_EXPECT(!pOld.empty());
        if (!pOld.empty()) {
            CShader *s = loadSlo(pOld, "v22_format");
            RSL2_EXPECT_MSG(s == nullptr, "a 2.2.0 module with the marker node must be refused");
            RSL2_EXPECT_MSG(contains(allMessages(), sloFormatTooOld("2.2.0")), "the refusal must say \"" << sloFormatTooOld("2.2.0") << "\"");
        }

        // the DSO node (2.1.0): the same name in two directories, the same outcome and the same messages (the operand is found or not found by both alike), and the 2.3.0 module is not refused for its format
        if (std::getenv("SHADEOP_MODULE_DIR") != nullptr) {
            ScopedTempDir dirA("rsl2_formats_dso_a"), dirB("rsl2_formats_dso_b");
            SSloSpec dsoOld;
            dsoOld.source = ESource::Dso;
            SSloSpec dsoNew = dsoOld;
            dsoNew.minor = 3;
            dsoNew.formatNode = "2.0";
            const std::string pa = buildSlo(dirA.path(), "dso_probe", dsoOld);
            const std::string pb = buildSlo(dirB.path(), "dso_probe", dsoNew);
            RSL2_EXPECT(!pa.empty() && !pb.empty());
            if (!pa.empty() && !pb.empty()) {
                RSL2_EXPECT(sloHasNode(pa, "openrender.shader.shadeops") && sloHasNode(pb, "openrender.shader.shadeops"));
                CShader *a = loadSlo(pa, "dso_probe");
                const std::string ma = allMessages();
                CShader *b = loadSlo(pb, "dso_probe");
                const std::string mb = allMessages();
                RSL2_EXPECT_MSG((a == nullptr) == (b == nullptr), "the 2.3.0 DSO module meets another outcome than the 2.1.0 one");
                RSL2_EXPECT_MSG(ma == mb, "the DSO operand path differs:\n--- 2.1.0\n"
                                              << ma << "--- 2.3.0\n"
                                              << mb);
                RSL2_EXPECT_MSG(!contains(mb, "format"), "the 2.3.0 DSO module is refused for its format: " << mb);
            }
        }
        return failures() != 0 ? 1 : 0;
    }
#endif

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: test_rsl2_formats rslo|slo|constants\n");
        return 2;
    }
    RiBegin(RI_NULL);
    RiErrorHandler(capture);
    const std::string mode = argv[1];
    int rc = 2;
    if (mode == "constants")
        rc = constants();
    else if (mode == "rslo")
        rc = rslo();
    else if (mode == "slo") {
#ifdef RSL2_HAVE_JIT
        rc = slo();
#else
        fprintf(stderr, "SKIP: no JIT in this build\n");
        RiEnd();
        return 77;
#endif
    }
    RiEnd();
    if (rc == 0)
        printf("test_rsl2_formats %s: ok\n", mode.c_str());
    return rc;
}
