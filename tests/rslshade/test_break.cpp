// GitHub #438 Shade_BreakSemantics: a `break` ends the loop for every lane that takes it, in both formats, so nothing after it in the body runs for
// those lanes (a uniform statement included) and the lanes that do not take it run on. Each case is RSL source compiled to memory by libRSLCompile and run on a 16 x 16 grid by libRSLShade, in each
// format the build has; Ci = (a, b, 0) is checked against a hand-computed value at every point. The `break` cases that worked before the fix
// are kept as baselines.
//
// Usage: rslshade_test_break
#include "compile_support.h"
#include "facade_support.h"

#include <sstream>

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SCase {
            const char *name;
            const char *body;                                      // the shader body; it leaves a and b
            float a, b;                                            // the expected Ci
            float aLow = -1;                                       // when set: the expected a on the points with s < 0.5 (the cases that split the lanes)
            float bLow = -1;                                       // the same for b
            void (*expect)(float s, float &a, float &b) = nullptr; // when set: the expected (a, b) as a function of the point's s (three-way splits)
    };

    // Every case declares float i, j, k, w, q, a = 0, b = 0. Every point of the grid runs the same uniform control flow, so the varying-condition
    // cases take a condition that depends on s (0..1 over the grid) to split the lanes.
    const SCase kCases[] = {
        // the issue as written: u and ua are uniform, the iteration with u == 2 breaks before it adds anything (digits show the order: 1, 2)
        {"issue_as_written", "uniform float u, ua = 0; for (u = 0; u < 4; u += 1) { if (u == 2) break; ua = ua * 10 + u + 1; } a = ua;", 12, 0},
        {"issue_break1", "uniform float u, ua = 0; for (u = 0; u < 4; u += 1) { if (u == 2) break 1; ua = ua * 10 + u + 1; } a = ua;", 12, 0},
        {"issue_while", "uniform float u = 0, ua = 0; while (u < 4) { if (u == 2) break; ua = ua * 10 + u + 1; u += 1; } a = ua;", 12, 0},
        // the loop ends at the break: the uniform loop variable keeps the value it had there (the update expression does not run)
        {"uniform_exit_value", "uniform float u, ua = 0; for (u = 0; u < 4; u += 1) { if (u == 2) break; ua = ua * 10 + u + 1; } a = ua; b = u;", 12, 2},
        // uniform statements after an unconditional break never run
        {"uniform_dead_after_break", "uniform float ua = 0, uq; for (uq = 0; uq < 4; uq += 1) { ua += 1; break; ua += 100; } a = ua;", 1, 0},
        // break in an else branch, and after a nested if
        {"uniform_break_in_else", "uniform float u, ua = 0; for (u = 0; u < 5; u += 1) { if (u < 2) ua = ua * 10 + u + 1; else break; ua = ua * 10 + 9; } a = ua;", 1929, 0},
        {"uniform_break_nested_if", "uniform float u, ua = 0; for (u = 0; u < 5; u += 1) { if (u > 0) { if (u == 3) break; ua = ua * 10 + u; } ua = ua * 10 + 8; } a = ua;", 81828, 0},
        // break affects only the innermost loop
        {"uniform_nested_loops", "uniform float u, uj, ua = 0; for (u = 0; u < 3; u += 1) { for (uj = 0; uj < 5; uj += 1) { if (uj == 2) break; ua += 1; } ua += 100; } a = ua;", 306, 0},
        {"uniform_nested_both_break", "uniform float u, uj, ua = 0, ub = 0; for (u = 0; u < 4; u += 1) { for (uj = 0; uj < 3; uj += 1) { if (uj == 1) break; ua += 1; } if (u == 2) break; ub += 1; } a = ua; b = ub;", 3, 2},
        // a break and a continue in one loop
        {"uniform_break_and_continue", "uniform float u, ua = 0; for (u = 0; u < 6; u += 1) { if (u == 4) break; if (u == 1) continue; ua = ua * 10 + u + 1; } a = ua;", 134, 0},
        {"uniform_continue_then_break", "uniform float u, ua = 0; for (u = 0; u < 6; u += 1) { if (u == 1) continue; if (u == 3) break; ua = ua * 10 + u + 1; } a = ua;", 13, 0},
        // a varying condition on a varying loop variable, and a break in the first iterations (the enclosing endifs must not wake the lane)
        {"varying_break_first_iteration", "for (i = 0; i < 4; i += 1) { if (i == 0) break; a += 1; }", 0, 0},
        {"varying_break_first_iteration_deep", "for (i = 0; i < 4; i += 1) { if (i >= 0) { if (i == 0) { if (i < 4) break; } a += 1; } a += 10; }", 0, 0},
        {"varying_break_second_iteration", "for (i = 0; i < 4; i += 1) { if (i == 1) break; a += 1; }", 1, 0},
        {"varying_exit_value", "for (i = 0; i < 5; i += 1) { if (i == 2) break; } a = i;", 2, 0},
        {"varying_while", "i = 0; while (i < 5) { if (i == 2) break; a += 1; i += 1; }", 2, 0},
        {"varying_nested_loops", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 5; j += 1) { if (j == 2) break; a += 1; } b += 1; }", 6, 3},
        {"varying_nested_both_break", "for (i = 0; i < 4; i += 1) { for (j = 0; j < 3; j += 1) { if (j == 1) break; a += 1; } if (i == 2) break; b += 1; }", 3, 2},
        // some lanes break, some do not: the lanes with s < 0.5 break at once, or at the third iteration
        {"split_lanes_break", "for (i = 0; i < 4; i += 1) { if (s < 0.5) break; a += 1; b += 1; }", 4, 4, 0, 0},
        {"split_lanes_break_late", "for (i = 0; i < 6; i += 1) { if (s < 0.5) { if (i == 2) break; } a += 1; }", 6, 0, 2},
        {"split_lanes_break_uniform_loop", "uniform float uq; for (uq = 0; uq < 4; uq += 1) { if (s < 0.5) break; a += 1; }", 4, 0, 0},
        {"split_lanes_break_then_after_loop", "for (i = 0; i < 4; i += 1) { if (s < 0.5) break; a += 1; } b = 5;", 4, 5, 0, 5},
        {"split_lanes_break_and_continue", "uniform float u; for (u = 0; u < 4; u += 1) { if (s < 0.5) { if (u == 2) break; continue; } a += 1; }", 4, 0, 0},
        // a loop in a lane-split if: the lanes the if switched off stay off through the loop
        {"loop_in_split_if", "if (s >= 0.5) { for (i = 0; i < 4; i += 1) { if (i == 2) break; a += 1; } } else { b = 7; }", 2, 0, 0, 7},
        // baselines that worked before and must not move
        {"break1", "for (i = 0; i < 4; i += 1) { if (i == 2) break 1; a += 1; }", 2, 0},
        {"break_unconditional", "for (i = 0; i < 4; i += 1) { a += 1; break; }", 1, 0},
        {"varying_digits", "for (i = 0; i < 4; i += 1) { if (i == 2) break; a = a * 10 + i + 1; }", 12, 0},
        {"uniform_break_last_statement", "uniform float u, ua = 0; for (u = 0; u < 4; u += 1) { ua = ua * 10 + u + 1; if (u == 1) break; } a = ua;", 12, 0},
        {"uniform_break_else_form", "uniform float u, ua = 0; for (u = 0; u < 4; u += 1) { if (u == 2) break; else ua = ua * 10 + u + 1; } a = ua;", 12, 0},
        {"loop_no_control", "for (i = 0; i < 4; i += 1) { a += 1; }", 4, 0},
    };

    std::string sourceOf(const std::string &name, const char *body) {
        return "surface " + name + "() {\n    float i = 0, j = 0, k = 0, w = 0, q = 0, a = 0, b = 0;\n    " + body + "\n    Ci = color(a, b, 0);\n}\n";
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
        for (const SCase &tc : kCases) {
            const std::string name = std::string("bk_") + tc.name;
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
                    float wantA = (tc.aLow >= 0 && batch.s[p] < 0.5f) ? tc.aLow : tc.a;
                    float wantB = (tc.bLow >= 0 && batch.s[p] < 0.5f) ? tc.bLow : tc.b;
                    if (tc.expect)
                        tc.expect(batch.s[p], wantA, wantB);
                    same = run.data[3 * p] == wantA && run.data[3 * p + 1] == wantB && run.data[3 * p + 2] == 0.0f;
                    if (!same)
                        firstBad << "point " << p << " (s = " << batch.s[p] << ") Ci is (" << run.data[3 * p] << ", " << run.data[3 * p + 1] << "), expected (" << wantA << ", " << wantB << ")";
                }
                EXPECT_MSG(same, tc.name << " (" << fname << ") " << (run.data.empty() ? std::string("no data") : firstBad.str()));
                orRslsInstanceRelease(in);
            }
            orRslsShaderRelease(sh);
        }
    }
    orRslsSessionDestroy(session);
    return finish("break semantics");
}
