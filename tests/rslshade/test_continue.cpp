// GitHub #437 Shade_ContinueSemantics: a `continue` skips the rest of the loop body on every lane that takes it, in both formats, and the
// lanes that do not take it run on. Each case is RSL source compiled to memory by libRSLCompile and run on a 16 x 16 grid by libRSLShade, in each
// format the build has; Ci = (a, b, 0) is checked against a hand-computed value at every point. The `break` and `continue 1` cases that worked
// before the fix are kept as baselines.
//
// Usage: rslshade_test_continue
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
        // continue followed by code: the code after it never runs (the report: .rslo 404, .slo fails IR verification)
        {"continue_then_code", "for (i = 0; i < 4; i += 1) { a += 1; continue; a += 100; }", 4, 0},
        {"continue_then_code_while", "i = 0; while (i < 4) { i += 1; a += 1; continue; a += 100; }", 4, 0},
        // uniform condition: the iteration with u == 2 adds nothing; digits appended so the order shows (1, 2, 4)
        // the issue's three rows as written: float i, a; and uniform float ua, u
        {"issue_row1", "for (i = 0; i < 4; i += 1) { a += 1; continue; a += 100; }", 4, 0},
        {"issue_row2", "uniform float ua = 0, u; for (u = 0; u < 4; u += 1) { if (u == 2) continue; ua = ua * 10 + u + 1; } a = ua;", 124, 0},
        {"issue_row3", "for (i = 0; i < 4; i += 1) { if (i == 2) continue; a += 1; }", 3, 0},
        {"uniform_if_continue", "for (q = 0; q < 4; q += 1) { if (q == 2) continue; a = a * 10 + q + 1; }", 124, 0},
        {"uniform_if_continue_while", "q = 0; while (q < 4) { q += 1; if (q == 3) continue; a = a * 10 + q; }", 124, 0},
        // the same with a uniform loop variable and a uniform accumulator
        {"uniform_loop_continue", "uniform float ua = 0; uniform float uq; for (uq = 0; uq < 4; uq += 1) { if (uq == 2) continue; ua = ua * 10 + uq + 1; } a = ua;", 124, 0},
        // uniform statements after an unconditional continue never run (the code between is dead for every lane)
        {"uniform_dead_after_continue", "uniform float ua = 0, uq; for (uq = 0; uq < 4; uq += 1) { ua += 1; continue; ua += 100; } a = ua;", 4, 0},
        // a split continue under a uniform loop: the loop's own update still runs on the lanes that continued
        {"uniform_loop_split_continue", "uniform float uq; for (uq = 0; uq < 4; uq += 1) { if (s < 0.5) continue; a += 1; }", 4, 0, 0},
        // the lane record is the loop's own: a continue of the outer loop is not undone by an inner loop's continue label
        {"outer_split_continue_inner_continue", "for (i = 0; i < 3; i += 1) { if (s < 0.5) continue; for (j = 0; j < 4; j += 1) { if (j == 1) continue; a += 1; } b += 1; }", 9, 3, 0, 0},
        {"outer_split_continue_inner_plain", "for (i = 0; i < 3; i += 1) { if (s < 0.5) continue; for (j = 0; j < 4; j += 1) a += 1; b += 1; }", 12, 3, 0, 0},
        {"outer_continue_inner_continue_always", "for (i = 0; i < 3; i += 1) { b += 1; continue; for (j = 0; j < 4; j += 1) { a += 1; continue; a += 100; } }", 0, 3},
        {"inner_split_continue_outer_continue", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { if (s < 0.5) continue; a += 1; } if (i == 1) continue; b += 1; }", 12, 2, 0, 2},
        {"outer_and_inner_split", "for (i = 0; i < 3; i += 1) { if (s < 0.5) continue; for (j = 0; j < 4; j += 1) { if (s > 0.75) continue; a += 1; } b += 1; }", 0, 0, -1, -1, [](float t, float &a, float &b) { a = t < 0.5f ? 0.0f : (t > 0.75f ? 0.0f : 12.0f); b = t < 0.5f ? 0.0f : 3.0f; }},
        // a continue in a loop that sits in a lane-split if: the lanes the if switched off stay off through the loop
        {"loop_in_split_if", "if (s >= 0.5) { for (i = 0; i < 4; i += 1) { if (i == 1) continue; a += 1; } } else { b = 7; }", 3, 0, 0, 7},
        // a break and a continue in one loop, the break lanes stay out
        {"break_and_continue", "for (i = 0; i < 5; i += 1) { if (i == 3) break; if (i == 1) continue; a += 1; }", 2, 0},
        {"split_break_and_continue", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { if (i == 2) break; continue; } a += 1; b += 1; }", 4, 4, 0, 0},
        // the loop variable is varying: i == 2 continues on every lane
        {"varying_if_continue", "for (i = 0; i < 4; i += 1) { if (i == 2) continue; a += 1; }", 3, 0},
        // some lanes continue, some do not: lanes with s < 0.5 continue every iteration (a counts the others, b all)
        {"split_lanes_continue", "for (i = 0; i < 4; i += 1) { b += 1; if (s < 0.5) continue; a += 1; }", 4, 4, 0},
        {"split_lanes_continue_then_code", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { a += 1; continue; a += 100; } a += 10; }", 40, 0, 4},
        // continue in an else branch and after a nested if
        {"continue_in_else", "for (i = 0; i < 4; i += 1) { if (i < 2) a += 1; else continue; a += 10; }", 22, 0},
        {"continue_nested_if", "for (i = 0; i < 4; i += 1) { if (i > 0) { if (i == 2) continue; a += 1; } b += 1; }", 2, 3},
        // continue affects only the innermost loop
        {"nested_inner_continue", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { if (j == 1) continue; a += 1; } b += 1; }", 9, 3},
        {"nested_inner_continue_always", "for (i = 0; i < 3; i += 1) { for (j = 0; j < 4; j += 1) { continue; a += 100; } b += 1; }", 0, 3},
        // the loop's update still runs on the lanes that continued: the loop ends (an infinite loop would time out)
        {"update_runs", "for (i = 0; i < 6; i += 2) { a += 1; continue; }", 3, 0},
        // baselines that worked before and must not move
        {"break1", "for (i = 0; i < 4; i += 1) { if (i == 2) break 1; a += 1; }", 2, 0},
        {"break_unconditional", "for (i = 0; i < 4; i += 1) { a += 1; break; }", 1, 0},
        {"continue1_conditional_varying", "for (i = 0; i < 4; i += 1) { a += 1; if (i > 5) continue 1; b += 1; }", 4, 4},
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
            const std::string name = std::string("ct_") + tc.name;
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
    return finish("continue semantics");
}
