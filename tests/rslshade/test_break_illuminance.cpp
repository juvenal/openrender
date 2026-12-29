// GitHub #444 Shade_BreakIlluminance: a `break N` or `continue N` (N > 1) whose count includes an `illuminance` is a compile error, with the same text
// under .rslo and .slo. Neither runtime can leave an illuminance by count (the compiler counts it as a loop level; RISpec 3.2 section 13.2 makes only for and
// while loops levels, which a later spec restores). The twins that must still compile and run: a count that stays inside or outside the illuminance.
// Each case is RSL source compiled to memory by libRSLCompile, in each format the build has, and the twins are run by libRSLShade with one classic light.
//
// Usage: rslshade_test_break_illuminance
#include "compile_support.h"
#include "facade_support.h"

#include <sstream>

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SRefused {
            const char *name;
            const char *body;
            const char *message; // the diagnostic that must be reported
    };

    // Every body runs in a surface that declares float i, j, a = 0, b = 0
    const SRefused kRefused[] = {
        {"for_illum_break2", "for (i = 0; i < 4; i += 1) { illuminance(P) { a += 1; break 2; } b += 1; }", "break 2 reaches past an illuminance, which cannot be left"},
        {"for_illum_continue2", "for (i = 0; i < 4; i += 1) { illuminance(P) { a += 1; continue 2; } b += 1; }", "continue 2 reaches past an illuminance, which cannot be left"},
        {"while_illum_break2", "i = 0; while (i < 4) { illuminance(P) { a += 1; break 2; } i += 1; }", "break 2 reaches past an illuminance, which cannot be left"},
        {"for_illum_split_break2", "for (i = 0; i < 4; i += 1) { illuminance(P) { if (s < 0.5) break 2; a += 1; } }", "break 2 reaches past an illuminance, which cannot be left"},
        // the count ends at the illuminance itself, which cannot be left by count either
        {"illum_for_break2", "illuminance(P) { for (j = 0; j < 3; j += 1) { a += 1; break 2; } b += 1; }", "break 2 reaches past an illuminance, which cannot be left"},
        {"illum_for_continue2", "illuminance(P) { for (j = 0; j < 3; j += 1) { a += 1; continue 2; } b += 1; }", "continue 2 reaches past an illuminance, which cannot be left"},
        {"for_illum_for_break3", "for (i = 0; i < 3; i += 1) { illuminance(P) { for (j = 0; j < 3; j += 1) { break 3; } } }", "break 3 reaches past an illuminance, which cannot be left"},
        {"for_illum_for_continue3", "for (i = 0; i < 3; i += 1) { illuminance(P) { for (j = 0; j < 3; j += 1) { continue 3; } } }", "continue 3 reaches past an illuminance, which cannot be left"},
        // inside an unbraced loop body and through a block
        {"for_illum_block_break2", "for (i = 0; i < 3; i += 1) { illuminance(P) { { break 2; } } }", "break 2 reaches past an illuminance, which cannot be left"},
    };

    // Counts that do not include the illuminance: they compile and run. Ci = (a, b, 0) is checked at every point.
    struct STwin {
            const char *name;
            const char *body;
            float a, b;
    };
    const STwin kTwins[] = {
        // break 2 across two loops with an illuminance beside the inner one
        {"break2_beside_illuminance", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { illuminance(P) { a += 1; } if (j == 1) break 2; } b += 1; }", 2, 0},
        // break 2 across two loops inside the illuminance's body
        {"break2_inside_illuminance", "illuminance(P) { for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { if (j == 1) break 2; a += 1; } b += 1; } }", 1, 0},
        {"continue2_inside_illuminance", "illuminance(P) { for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { a += 1; continue 2; } b += 1; } }", 3, 0},
        // an illuminance after the loops that the count leaves
        {"break2_before_illuminance", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { if (j == 1) break 2; a += 1; } } illuminance(P) { b += 1; }", 1, 1},
    };

    const char *kLight = "light bi_lit() {\n    illuminate(point \"shader\" (0, 0, 0)) { Cl = color(1, 1, 1); }\n}\n";

    std::string surfaceSource(const std::string &name, const char *body) {
        return "surface " + name + "() {\n    float i = 0, j = 0, a = 0, b = 0;\n    " + body + "\n    Ci = color(a, b, 0);\n}\n";
    }

} // namespace

int main() {
    initFailStream();
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
        if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
            continue;
        const char *fname = cf == OR_RSLC_FORMAT_SLO ? "slo" : "rslo";
        const uint8_t fmt = cf == OR_RSLC_FORMAT_SLO ? 2 : 1;
        for (const SRefused &bad : kRefused) {
            const std::string name = std::string("bi_") + bad.name;
            const SCompiled c = compileSource(surfaceSource(name, bad.body), name, cf);
            EXPECT_MSG(c.status != OR_STATUS_OK, bad.name << " (" << fname << ") compiled");
            EXPECT_MSG(c.diagnostics.find(bad.message) != std::string::npos, bad.name << " (" << fname << "): " << c.diagnostics);
            // one diagnostic only: the walk does not go on to report a missing target as well
            EXPECT_MSG(c.diagnostics.find("target not found") == std::string::npos, bad.name << " (" << fname << "): " << c.diagnostics);
        }
        const SCompiled lit = compileSource(kLight, "bi_lit", cf);
        EXPECT_MSG(lit.status == OR_STATUS_OK, fname << " light: " << lit.diagnostics);
        if (lit.status != OR_STATUS_OK)
            continue;
        for (const STwin &tc : kTwins) {
            const std::string name = std::string("bi_") + tc.name;
            const SCompiled s = compileSource(surfaceSource(name, tc.body), name, cf);
            EXPECT_MSG(s.status == OR_STATUS_OK, tc.name << " (" << fname << ") compile: " << s.diagnostics);
            if (s.status != OR_STATUS_OK)
                continue;
            SCall call;
            OrRslsShader *ssh = loadMemory(session, name, s.bytes.data(), s.bytes.size(), formatOf(fmt), &call);
            OrRslsShader *lsh = loadMemory(session, "bi_lit", lit.bytes.data(), lit.bytes.size(), formatOf(fmt), &call);
            OrRslsInstance *si = ssh ? instantiate(ssh, OR_RSLS_ROLE_SURFACE, &call) : nullptr;
            OrRslsInstance *li = lsh ? instantiate(lsh, OR_RSLS_ROLE_LIGHT, &call) : nullptr;
            EXPECT_MSG(si != nullptr && li != nullptr, tc.name << " (" << fname << ") load: " << recordsText(call.records));
            OrRslsScene *scene = nullptr;
            if (si != nullptr && li != nullptr && orRslsSceneCreate(session, &scene) == OR_STATUS_OK && orRslsSceneAddLight(scene, li) == OR_STATUS_OK) {
                const SBatch batch = makeBatch(true);
                const OrRslsBatch cb = toBatch(batch);
                std::vector<float> ci(3 * batch.numPoints, -12345.0f), oi(3 * batch.numPoints, -12345.0f);
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.Ci = ci.data();
                out.Oi = oi.data();
                OrRslsEvaluation what;
                std::memset(&what, 0, sizeof(what));
                what.structSize = sizeof(what);
                what.surface = si;
                what.scene = scene;
                OrRslsResult *r = nullptr;
                const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &r);
                const std::string text = recordsText(takeRecords(r));
                EXPECT_MSG(st == OR_STATUS_OK, tc.name << " (" << fname << ") run status " << (int)st << ": " << text);
                bool same = batch.numPoints > 0;
                for (size_t p = 0; p < batch.numPoints; ++p)
                    same = same && ci[3 * p] == tc.a && ci[3 * p + 1] == tc.b && ci[3 * p + 2] == 0.0f;
                EXPECT_MSG(same, tc.name << " (" << fname << ") Ci (" << ci[0] << ", " << ci[1] << "), expected (" << tc.a << ", " << tc.b << "): " << text);
            }
            if (scene != nullptr)
                orRslsSceneRelease(scene);
            if (si != nullptr)
                orRslsInstanceRelease(si);
            if (li != nullptr)
                orRslsInstanceRelease(li);
            if (ssh != nullptr)
                orRslsShaderRelease(ssh);
            if (lsh != nullptr)
                orRslsShaderRelease(lsh);
        }
    }
    orRslsSessionDestroy(session);
    return finish("break and continue counts through an illuminance");
}
