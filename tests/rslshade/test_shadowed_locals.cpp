// GitHub #461 Shade_ShadowedLocals: two locals of one name in different scopes are two variables, in every format. The JIT's variable table
// entered each local under its code name (`x`, `x_1`) and under its source name (`x`), so the second `x` took the first one's entry and the
// outer `x` read the inner one's value after the inner block. Each case is RSL source compiled to memory by libRSLCompile and run on a 16 x 16
// grid by libRSLShade, in each format the build has; Ci = (a, b, 0) is checked against a hand-computed value at every point.
//
// Usage: rslshade_test_shadowed_locals
#include "compile_support.h"
#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SCase {
            const char *name;
            const char *source; // the whole shader, named bl_<name>
            float a, b;         // the expected Ci
    };

#define SHADER(NAME, BODY) "surface sl_" NAME "() {\n    float a = 0, b = 0;\n    " BODY "\n    Ci = color(a, b, 0);\n}\n"

    const SCase kCases[] = {
        // the issue: the outer x survives an inner block that declares its own
        {"inner_block", SHADER("inner_block", "float x = 1; { float x = 2; a = x; } b = x;"), 2, 1},
        // the outer x is also read after the inner one is written to
        {"inner_write", SHADER("inner_write", "float x = 1; { float x = 5; x += 1; a = x; } x += 10; b = x;"), 6, 11},
        // the inner one is declared first, the outer one after the block
        {"inner_first", SHADER("inner_first", "{ float x = 3; a = x; } float x = 4; b = x;"), 3, 4},
        // two sibling blocks, then the outer one
        {"siblings", SHADER("siblings", "float x = 1; { float x = 2; a += x; } { float x = 3; a += x; } b = x;"), 5, 1},
        // three levels
        {"three_levels", SHADER("three_levels", "float x = 1; { float x = 2; { float x = 3; a = x; } b = x; } a += x * 100;"), 103, 2},
        // a loop body that declares the name of a variable of the enclosing scope
        {"loop_body", SHADER("loop_body", "float x = 1, i; for (i = 0; i < 3; i += 1) { float x = i; a += x; } b = x;"), 3, 1},
        // a varying outer and a uniform inner of one name
        {"varying_uniform", SHADER("varying_uniform", "float x = s; { uniform float x = 2; a = x; } b = x - s;"), 2, 0},
        // the shadowing local is a colour, the outer a float of the same name
        {"type_differs", SHADER("type_differs", "float x = 1; { color x = color(2, 2, 2); a = comp(x, 0); } b = x;"), 2, 1},
        // a local that has the name of the shader's parameter
        {"shadows_parameter",
         "surface sl_shadows_parameter(float x = 1) {\n    float a = 0, b = 0;\n    { float x = 2; a = x; } b = x;\n    Ci = color(a, b, 0);\n}\n", 2, 1},
        // a local that has the name of an RSL global, then the global itself after the block
        {"shadows_global", SHADER("shadows_global", "{ float u = 7; a = u; } if (u < 2) b = 1;"), 7, 1},
        // an if/else, each branch with a local of the name
        {"if_else",
         SHADER("if_else", "float x = 1; if (s < 2) { float x = 2; a = x; } else { float x = 3; a = x; } b = x;"), 2, 1},
        // a local of a function whose name the shader also uses
        {"function_local",
         "float f(float v) { float x = v * 2; return x; }\n"
         "surface sl_function_local() {\n    float x = 1, a = 0, b = 0;\n    a = f(5); b = x;\n    Ci = color(a, b, 0);\n}\n", 10, 1},
        // the same name in two functions and in the shader
        {"two_functions",
         "float f(float v) { float x = v; float w = 0; { float x = v + 1; w = x; } return w + x; }\n"
         "surface sl_two_functions() {\n    float x = 1, a = 0, b = 0;\n    { float x = 9; b = x; } a = f(5) + x;\n    Ci = color(a, b, 0);\n}\n", 12, 9},
    };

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
            const std::string name = std::string("sl_") + tc.name;
            const SCompiled compiled = compileSource(tc.source, name, cf);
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
                    same = run.data[3 * p] == tc.a && run.data[3 * p + 1] == tc.b && run.data[3 * p + 2] == 0.0f;
                    if (!same)
                        firstBad << "point " << p << " Ci is (" << run.data[3 * p] << ", " << run.data[3 * p + 1] << "), expected (" << tc.a << ", " << tc.b << ")";
                }
                EXPECT_MSG(same, tc.name << " (" << fname << ") " << (run.data.empty() ? std::string("no data") : firstBad.str()));
                orRslsInstanceRelease(in);
            }
            orRslsShaderRelease(sh);
        }
    }
    orRslsSessionDestroy(session);
    return finish("shadowed locals");
}
