// GitHub #433 Shade_BreakContinueLevels: `break N` and `continue N` with N > 1 compile and run (RISpec 3.2 section 13.2), and an unbraced loop
// body can hold a plain `continue;`. Each case is RSL source compiled to memory by libRSLCompile and run on a 16 x 16 grid by libRSLShade, in
// each format the build has; Ci = (a, b, 0) is checked against a hand-computed value at every point. The rejected cases (a level beyond the
// enclosing loops) must still fail to compile.
//
// Usage: rslshade_test_break_levels
#include "compile_support.h"
#include "facade_support.h"

#include <sstream>

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SCase {
            const char *name;
            const char *body; // the shader body; it leaves a and b
            float a, b;       // the expected Ci
            float aLow = -1;  // when set: the expected a on the points with s < 0.5 (the cases that split the lanes)
            float bLow = -1;  // the same for b
    };

    // Every case declares float i, j, k, w, a = 0, b = 0.
    const SCase kCases[] = {
        // break 2 leaves both loops: i = 0 adds j = 0, 1, then j = 2 breaks out of everything (b is the outer tail, never reached)
        {"break2", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { if (j > 1) break 2; a += 1; } b += 1; }", 2, 0},
        // continue 2 goes on with the next i and skips the rest of the inner body and the outer tail: one a per i
        {"continue2", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { a += 1; continue 2; a += 100; } b += 1; }", 4, 0},
        // break 3 through a for, a while and a for
        {"break3",
         "for (i = 0; i < 4; i += 1) { w = 0; while (w < 3) { for (k = 0; k < 4; k += 1) { if (i == 1 && k == 1) break 3; a += 1; } w += 1; } }", 13, 0},
        // continue 3 through the same nest: one a per i, b never reached
        {"continue3",
         "for (i = 0; i < 3; i += 1) { w = 0; while (w < 3) { for (k = 0; k < 4; k += 1) { a += 1; continue 3; a += 100; } w += 1; } b += 1; }", 3, 0},
        // the innermost loop's body is the statement itself, with no braces: the walk must start at that loop
        {"break2_unbraced", "for (i = 0; i < 4; i += 1) for (j = 0; j < 4; j += 1) if (j > 1) break 2; else a += 1;", 2, 0},
        {"continue2_unbraced", "for (i = 0; i < 4; i += 1) { a += 1; for (j = 0; j < 4; j += 1) continue 2; a += 100; }", 4, 0},
        // a plain continue as the whole body of an unbraced loop
        {"continue_unbraced", "for (i = 0; i < 4; i += 1) continue; a = 1;", 1, 0},
        {"continue_unbraced_nested", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) continue; a += 1; }", 4, 0},
        // level 1 and the plain statements are as they were
        {"break1", "for (i = 0; i < 4; i += 1) { if (i == 2) break 1; a += 1; }", 2, 0},
        {"continue1", "for (i = 0; i < 4; i += 1) { a += 1; continue 1; a += 100; }", 4, 0},
        {"continue_plain", "for (i = 0; i < 4; i += 1) { a += 1; continue; a += 100; }", 4, 0},
        // uniform conditions on uniform loop variables: no lane is left to run the code that break 2 jumps over
        {"uniform_break2", "uniform float u, uj, ua = 0, ub = 0; for (u = 0; u < 4; u += 1) { for (uj = 0; uj < 4; uj += 1) { if (u == 1 && uj == 2) break 2; ua += 1; } ub += 1; } a = ua; b = ub;", 6, 1},
        {"uniform_continue2", "uniform float u, uj, ua = 0, ub = 0; for (u = 0; u < 3; u += 1) { for (uj = 0; uj < 4; uj += 1) { if (uj == 1) continue 2; ua += 1; } ub += 1; } a = ua; b = ub;", 3, 0},
        // the loop variables keep the value they had where the loops were left (no update expression runs)
        {"break2_exit_values", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { if (j == 1) break 2; } } a = i; b = j;", 0, 1},
        // while and for in one nest
        {"break2_while_for", "i = 0; while (i < 3) { for (j = 0; j < 3; j += 1) { if (j == 2) break 2; a += 1; } b += 1; i += 1; }", 2, 0},
        // N reaches across a block ({ ... } is a level of its own in the compiler, but not a loop)
        {"break2_across_block", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { { if (j == 2) { break 2; } a += 1; } } b += 1; }", 2, 0},
        {"continue2_across_block", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { { a += 1; continue 2; } a += 100; } b += 1; }", 3, 0},
        {"break2_across_two_blocks", "for (i = 0; i < 3; i += 1) { { for (j = 0; j < 3; j += 1) { { { if (j == 1) break 2; } } a += 1; } } b += 1; }", 1, 0},
        // N = 3 with a continue 3 that skips two loops' tails
        {"continue3_tails", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { for (k = 0; k < 3; k += 1) { if (k == 1) continue 3; a += 1; } b += 1; } w += 1; } b += w;", 3, 0},
        // N = 1 and N = 2 in one loop: continue (j == 1), break 2 (i == 2, j == 2), break (j == 3)
        {"mixed_levels", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { if (j == 1) continue; if (i == 2 && j == 2) break 2; if (j == 3) break; a += 1; } b += 1; }", 5, 2},
        {"mixed_levels_uniform",
         "uniform float u, uj, ua = 0, ub = 0; for (u = 0; u < 4; u += 1) { for (uj = 0; uj < 4; uj += 1) { if (uj == 1) continue; if (u == 2 && uj == 2) break 2; if (uj == 3) break; ua += 1; } ub += 1; } a = ua; b = ub;", 5, 2},
        // a varying condition: the lanes with s < 0.5 leave both loops at the second iteration of the inner one, the others never do
        {"split_break2", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { if (s < 0.5 && j > 1) break 2; a += 1; } b += 1; }", 16, 4, 2, 0},
        // ... and then both groups run what follows the nest
        {"split_break2_after", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { if (s < 0.5 && j > 1) break 2; a += 1; } b += 1; } b += 10;", 16, 14, 2, 10},
        {"split_continue2", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { if (s < 0.5) continue 2; a += 1; } b += 1; }", 12, 3, 0, 0},
        {"split_break3",
         "for (i = 0; i < 3; i += 1) { w = 0; while (w < 2) { for (k = 0; k < 3; k += 1) { if (s < 0.5 && k == 1) break 3; a += 1; } w += 1; } b += 1; }", 18, 3, 1, 0},
        // one group leaves the inner loop (break), the other leaves both (break 2): the lanes that left the inner loop only go on in the outer one
        {"split_break_and_break2", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { if (s < 0.5 && j == 1) break; if (s >= 0.5 && j == 2) break 2; a += 1; } b += 1; }", 2, 0, 3, 3},
        // one group continues the inner loop, the other the outer one
        {"split_continue_and_continue2", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { if (s < 0.5) continue; if (j == 1) continue 2; a += 1; } b += 1; }", 3, 0, 0, 3},
        // N reaches through a loop inside a split if, and a split if inside the outer loop
        {"break2_in_split_if", "if (s >= 0.5) { for (i = 0; i < 3; i += 1) { for (j = 0; j < 3; j += 1) { if (j == 1) break 2; a += 1; } b += 1; } } else { b = 7; }", 1, 0, 0, 7},
        {"continue2_in_split_if",
         "for (i = 0; i < 3; i += 1) { if (s >= 0.5) { for (j = 0; j < 3; j += 1) { if (j == 1) continue 2; a += 1; } b += 1; } else { b += 10; } }", 3, 0, 0, 30},
    };

    // A level beyond the enclosing loops, or outside any loop
    struct SBad {
            const char *name;
            const char *body;
            const char *message; // the diagnostic that must be reported
    };
    const SBad kBad[] = {
        {"break2_one_loop", "for (i = 0; i < 4; i += 1) { break 2; }", "Break target not found"},
        {"continue3_two_loops", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 4; j += 1) { continue 3; } }", "Continue target not found"},
        {"break2_no_loop", "break 2;", "Break target not found"},
        {"break2_across_block_one_loop", "for (i = 0; i < 4; i += 1) { { break 2; } }", "Break target not found"},
        {"break0", "for (i = 0; i < 4; i += 1) { break 0; }", "Bad break count"},
        {"continue0", "for (i = 0; i < 4; i += 1) { continue 0; }", "Bad continue count"},
    };

    // A level that would leave a user function into its caller's loops: the walk stops at the function's frame
    struct SBadFull {
            const char *name;
            const char *source;
    };
    const SBadFull kBadFull[] = {
        {"bl_bad_fn_break2",
         "float f(float x) { float q = 0; for (q = 0; q < 2; q += 1) { break 2; } return x; }\n"
         "surface bl_bad_fn_break2() { float i = 0, j = 0, a = 0;\n"
         "    for (i = 0; i < 2; i += 1) for (j = 0; j < 2; j += 1) a += f(1);\n    Ci = color(a, 0, 0); }\n"},
        {"bl_bad_fn_continue2",
         "float f(float x) { float q = 0; for (q = 0; q < 2; q += 1) { continue 2; } return x; }\n"
         "surface bl_bad_fn_continue2() { float i = 0, j = 0, a = 0;\n"
         "    for (i = 0; i < 2; i += 1) for (j = 0; j < 2; j += 1) a += f(1);\n    Ci = color(a, 0, 0); }\n"},
        {"bl_bad_fn_break1_noloop",
         "float f(float x) { break 1; return x; }\n"
         "surface bl_bad_fn_break1_noloop() { float i = 0, a = 0;\n"
         "    for (i = 0; i < 2; i += 1) a += f(1);\n    Ci = color(a, 0, 0); }\n"},
    };

    // `break 2` from inside an illuminance, which the compiler counts as a loop level: the runtime cannot leave one that way, so it refuses
    const char *kIlluminanceSurface =
        "surface bl_illum_break2() {\n    float i = 0, a = 0;\n"
        "    for (i = 0; i < 2; i += 1) { illuminance(P) { a += 1; break 2; } }\n    Ci = color(a, 0, 0);\n}\n";
    const char *kIlluminanceLight = "light bl_illum_light() {\n    illuminate(point \"shader\" (0, 0, 0)) { Cl = color(1, 1, 1); }\n}\n";

    std::string sourceOf(const std::string &name, const char *body) {
        return "surface " + name + "() {\n    float i = 0, j = 0, k = 0, w = 0, a = 0, b = 0;\n    " + body + "\n    Ci = color(a, b, 0);\n}\n";
    }

} // namespace

int main() {
    initFailStream();
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    for (const SBad &bad : kBad) {
        const std::string name = std::string("bl_bad_") + bad.name;
        const SCompiled c = compileSource(sourceOf(name, bad.body), name, OR_RSLC_FORMAT_RSLO);
        EXPECT_MSG(c.status != OR_STATUS_OK, bad.name << " compiled");
        EXPECT_MSG(c.diagnostics.find(bad.message) != std::string::npos, bad.name << ": " << c.diagnostics);
    }
    for (const SBadFull &bad : kBadFull) {
        const SCompiled c = compileSource(bad.source, bad.name, OR_RSLC_FORMAT_RSLO);
        EXPECT_MSG(c.status != OR_STATUS_OK, bad.name << " compiled");
        EXPECT_MSG(c.diagnostics.find("target not found") != std::string::npos, bad.name << ": " << c.diagnostics);
    }
    for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
        if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
            continue;
        const char *fname = cf == OR_RSLC_FORMAT_SLO ? "slo" : "rslo";
        for (const SCase &tc : kCases) {
            const std::string name = std::string("bl_") + tc.name;
            const SCompiled compiled = compileSource(sourceOf(name, tc.body), name, cf);
            EXPECT_MSG(compiled.status == OR_STATUS_OK && !compiled.bytes.empty(), tc.name << " (" << fname << ") compile: " << compiled.diagnostics);
            if (compiled.bytes.empty())
                continue;
            SCall call;
            OrRslsShader *sh = loadMemory(session, name, compiled.bytes.data(), compiled.bytes.size(), formatOf(cf == OR_RSLC_FORMAT_SLO ? 2 : 1), &call);
            EXPECT_MSG(sh != nullptr, tc.name << " (" << fname << ") load: " << recordsText(call.records));
            if (sh == nullptr)
                continue;
            OrRslsInstance *in = instantiate(sh, OR_RSLS_ROLE_SURFACE, &call);
            EXPECT_MSG(in != nullptr, tc.name << " (" << fname << ") instance: " << recordsText(call.records));
            if (in != nullptr) {
                const SBatch batch = makeBatch(true);
                const SRun run = evaluate(session, in, false, batch);
                EXPECT_MSG(run.status == OR_STATUS_OK, tc.name << " (" << fname << ") run: " << recordsText(run.records));
                const size_t n = batch.numPoints;
                bool same = run.status == OR_STATUS_OK && run.data.size() >= 3 * n && n > 0;
                std::ostringstream firstBad;
                for (size_t p = 0; same && p < n; ++p) {
                    const float wantA = (tc.aLow >= 0 && batch.s[p] < 0.5f) ? tc.aLow : tc.a;
                    const float wantB = (tc.bLow >= 0 && batch.s[p] < 0.5f) ? tc.bLow : tc.b;
                    same = run.data[3 * p] == wantA && run.data[3 * p + 1] == wantB && run.data[3 * p + 2] == 0.0f;
                    if (!same)
                        firstBad << "point " << p << " (s = " << batch.s[p] << ") Ci is (" << run.data[3 * p] << ", " << run.data[3 * p + 1]
                                 << "), expected (" << wantA << ", " << wantB << ")";
                }
                EXPECT_MSG(same, tc.name << " (" << fname << ") " << (run.data.empty() ? std::string("no data") : firstBad.str()));
                orRslsInstanceRelease(in);
            }
            orRslsShaderRelease(sh);
        }
    }
    // illuminance: .slo refuses at compile time, .rslo compiles and the shader is nullified when the break runs (a scene with one light)
    {
        const SCompiled slo = hasSlo() ? compileSource(kIlluminanceSurface, "bl_illum_break2", OR_RSLC_FORMAT_SLO) : SCompiled();
        if (hasSlo()) {
            EXPECT_MSG(slo.status != OR_STATUS_OK, "break 2 through an illuminance compiled to .slo");
            EXPECT_MSG(slo.diagnostics.find("reaches past a loop the .slo format cannot leave") != std::string::npos, "slo diagnostics: " << slo.diagnostics);
        }
        const SCompiled surf = compileSource(kIlluminanceSurface, "bl_illum_break2", OR_RSLC_FORMAT_RSLO);
        const SCompiled lit = compileSource(kIlluminanceLight, "bl_illum_light", OR_RSLC_FORMAT_RSLO);
        EXPECT_MSG(surf.status == OR_STATUS_OK && lit.status == OR_STATUS_OK, "illuminance sources: " << surf.diagnostics << lit.diagnostics);
        if (surf.status == OR_STATUS_OK && lit.status == OR_STATUS_OK) {
            SCall call;
            OrRslsShader *ssh = loadMemory(session, "bl_illum_break2", surf.bytes.data(), surf.bytes.size(), formatOf(1), &call);
            OrRslsShader *lsh = loadMemory(session, "bl_illum_light", lit.bytes.data(), lit.bytes.size(), formatOf(1), &call);
            OrRslsInstance *si = ssh ? instantiate(ssh, OR_RSLS_ROLE_SURFACE, &call) : nullptr;
            OrRslsInstance *li = lsh ? instantiate(lsh, OR_RSLS_ROLE_LIGHT, &call) : nullptr;
            EXPECT_MSG(si != nullptr && li != nullptr, "illuminance instances: " << recordsText(call.records));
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
                EXPECT_MSG(st == OR_STATUS_OK, "illuminance run status " << (int)st);
                EXPECT_MSG(text.find("not a for or while loop") != std::string::npos, "illuminance run records: " << text);
                // the shader was nullified: Ci keeps the engine's default (1, 1, 1), not the (a, 0, 0) the shader would have left
                EXPECT_MSG(ci[0] == 1.0f && ci[1] == 1.0f, "illuminance run Ci (" << ci[0] << ", " << ci[1] << ")");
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
    return finish("break and continue levels");
}
