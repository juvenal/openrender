// GitHub #439 Shade_BreakSplitLaneUniform: a uniform statement after a `break` or a `continue` inside an `if` whose condition splits the lanes does not run when
// every lane of that `if` has left, in both formats. The lanes that did not take the `if` wait at its endif, so the code cannot jump past what follows the exit
// (#437, #438), and a uniform statement runs whatever the lane tags say. Each case is RSL source compiled to memory by libRSLCompile and run on a 16 x 16 grid by
// libRSLShade, in each format the build has; Ci = (ua, ub, 0) is checked against a hand-computed value at every point. The cases that worked before
// the fix are kept as baselines.
//
// Usage: rslshade_test_break_split_uniform
#include "compile_support.h"
#include "facade_support.h"

#include <sstream>

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SCase {
            const char *name;
            const char *body; // the shader body; it leaves ua and ub
            float a, b;       // the expected Ci
    };

    // Every case declares float i, j, k, w, q, a, b and uniform float u, ua = 0, ub = 0. The grid has 16 columns and s = 0.25 + 0.5 * column / 15, so `s < 0.5` takes
    // the columns 0 to 7, `s < 0.36` the columns 0 to 3 and `s < 0.7` the columns 0 to 13. ua and ub are uniform: one value for the whole batch, and every
    // point reads it, so each case has one expected (a, b) = (ua, ub) for all 256 points. A uniform statement runs when at least one lane is running it, so
    // after a `break` or `continue` that switches every lane of the `if` off, what follows in the `if` does not run, however many lanes wait at the endif.
    const SCase kCases[] = {
        // the issue's probes, in every loop form: ua += 100 is dead for every lane that reaches it
        {"continue_for_varying", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua += 1; continue; ua += 100; } ub += 1; }", 4, 4},
        {"break_for_varying", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua += 1; break; ua += 100; } ub += 1; }", 1, 4},
        {"continue_for_uniform", "for (u = 0; u < 4; u += 1) { if (s < 0.5) { ua += 1; continue; ua += 100; } ub += 1; }", 4, 4},
        {"break_for_uniform", "for (u = 0; u < 4; u += 1) { if (s < 0.5) { ua += 1; break; ua += 100; } ub += 1; }", 1, 4},
        {"continue_while_varying", "i = 0; while (i < 4) { i += 1; if (s < 0.5) { ua += 1; continue; ua += 100; } ub += 1; }", 4, 4},
        {"break_while_varying", "i = 0; while (i < 4) { i += 1; if (s < 0.5) { ua += 1; break; ua += 100; } ub += 1; }", 1, 4},
        {"continue_while_uniform", "u = 0; while (u < 4) { u += 1; if (s < 0.5) { ua += 1; continue; ua += 100; } ub += 1; }", 4, 4},
        {"break_while_uniform", "u = 0; while (u < 4) { u += 1; if (s < 0.5) { ua += 1; break; ua += 100; } ub += 1; }", 1, 4},
        // the dead statement is in the else branch: the lanes of the then branch wait at the endif
        {"continue_in_else", "for (i = 0; i < 4; i += 1) { if (s >= 0.5) { ub += 1; } else { ua += 1; continue; ua += 100; } }", 4, 4},
        {"break_in_else", "for (i = 0; i < 4; i += 1) { if (s >= 0.5) { ub += 1; } else { ua += 1; break; ua += 100; } }", 1, 4},
        // the statement is a uniform call and a uniform assignment of a uniform expression
        {"continue_uniform_expr", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua = ua * 2 + 1; continue; ua = ua * 3; } ub += 1; }", 15, 4},
        {"break_uniform_expr", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua = ua * 2 + 1; break; ua = ua * 3; } ub += 1; }", 1, 4},
        // the `if` that holds the exit is nested in another split-lane `if`: after its endif every lane is still off
        {"continue_nested_if", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { if (s < 1.0) { ua += 1; continue; ua += 100; } ua += 1000; } ub += 1; }", 4, 4},
        {"break_nested_if", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { if (s < 1.0) { ua += 1; break; ua += 100; } ua += 1000; } ub += 1; }", 1, 4},
        // ... with a uniform condition inside the split-lane one
        {"continue_uniform_if_in_split", "for (u = 0; u < 4; u += 1) { if (s < 0.5) { if (u >= 0) { ua += 1; continue; ua += 100; } ua += 1000; } ub += 1; }", 4, 4},
        {"break_uniform_if_in_split", "for (u = 0; u < 4; u += 1) { if (s < 0.5) { if (u >= 0) { ua += 1; break; ua += 100; } ua += 1000; } ub += 1; }", 1, 4},
        // some lanes of the outer `if` leave and some do not: what follows runs for the lanes that stay (columns 4 to 7), and not for the ones that left
        {"continue_partial", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { if (s < 0.36) { ua += 1; continue; ua += 100; } ua += 1000; } ub += 1; }", 4004, 4},
        {"break_partial", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { if (s < 0.36) { ua += 1; break; ua += 100; } ua += 1000; } ub += 1; }", 4001, 4},
        // a loop inside a split-lane if: the lanes the if switched off stay off through the loop
        {"continue_loop_in_split_if", "if (s >= 0.5) { for (i = 0; i < 4; i += 1) { if (s < 0.7) { ua += 1; continue; ua += 100; } ub += 1; } }", 4, 4},
        {"break_loop_in_split_if", "if (s >= 0.5) { for (i = 0; i < 4; i += 1) { if (s < 0.7) { ua += 1; break; ua += 100; } ub += 1; } }", 1, 4},
        // baselines that worked before: every lane of the loop takes the exit, and no lane waits
        {"continue_every_lane", "for (i = 0; i < 4; i += 1) { if (s < 2.0) { ua += 1; continue; ua += 100; } ub += 1; }", 4, 0},
        {"break_every_lane", "for (i = 0; i < 4; i += 1) { if (s < 2.0) { ua += 1; break; ua += 100; } ub += 1; }", 1, 0},
        {"continue_unconditional", "for (i = 0; i < 4; i += 1) { ua += 1; continue; ua += 100; }", 4, 0},
        // the uniform statement after the `if` runs for the lanes that did not take it
        {"continue_then_after_if", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua += 1; continue; ua += 100; } ua += 10; }", 44, 0},
        {"break_then_after_if", "for (i = 0; i < 4; i += 1) { if (s < 0.5) { ua += 1; break; ua += 100; } ua += 10; }", 41, 0},
    };

    std::string sourceOf(const std::string &name, const char *body) {
        return "surface " + name + "() {\n    float i = 0, j = 0, k = 0, w = 0, q = 0, a = 0, b = 0;\n    uniform float u = 0, ua = 0, ub = 0;\n    " + body + "\n    a = ua; b = ub;\n    Ci = color(a, b, 0);\n}\n";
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
            const std::string name = std::string("bs_") + tc.name;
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
                    const float wantA = tc.a;
                    const float wantB = tc.b;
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
    return finish("break and continue under a split-lane if");
}
