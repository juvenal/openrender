/**
 * tests/shading_contract/case_smaller_destination.cpp
 *
 * ShadingContract_SmallerDestination_{Interp,Jit} (GitHub #504).
 *
 * attribute(), option(), rendererinfo(), surface(), displacement(), atmosphere(), incident() and opposite() copy a stored
 * value into the shader's variable only when it is that variable's type (RISpec 3.2 section 15.8): otherwise the variable
 * is unchanged and the call returns 0. A stored value that is smaller than the variable (a float asked for through a
 * color or a matrix, a float[2] through a float[3], one string through a string[2]) is not that type either. GitHub #121
 * refused the larger value; this case pins the smaller one.
 *
 * "Matches" is the rule of lightsource() (GitHub #115): the same class (numbers or strings) and the same count (float 1,
 * color, point, vector and normal 3, matrix 16, string 1, an array its length). Type tags are not compared, so a stored
 * float[3] still matches a color and the reverse.
 *
 * The real renderer's services, one shader per builtin and destination group (cm_sd_*.sl). Each shader holds nine destinations (float, color, point, matrix, string,
 * float[2], float[3], float[4], string[2]) filled with a sentinel, calls the builtin once per stored name and encodes in
 * Ci and Oi, for each stored name k, (result + 2 * written) * 4^k, where written says that the destination moved off its
 * sentinel. The case compares each digit with the rule: a match returns 1 and writes (3), anything else returns 0 and
 * writes nothing (0).
 */
#include "case_common.h"
#include "rendered_cases.h"
#include "rendered_harness.h"

using namespace openrender::shading;

namespace {

    // CUserAttributeDictionary::insert() reads `value` as strings or as floats by the declaration; GCC 13 cannot see
    // that and reports -Warray-bounds against a one-float object, so the type is hidden here
    __attribute__((noinline)) void insertUserAttribute(CRenderedSession &s, const char *declaration, const void *value) {
        CVariable var;
        CT_EXPECT(parseVariable(&var, nullptr, declaration));
        s.attributes->userAttributes.insert(&var, value);
    }

    // A value or a destination: numbers (false) or strings (true), and how many
    struct SShape {
            bool str;
            int count;
    };

    // The nine destinations of a shader pair, in the order of gen.py: group 0 is the first five, group 1 the other four
    const char *const kDestName[9] = {"float", "color", "point", "matrix", "string", "float[2]", "float[3]", "float[4]", "string[2]"};
    const SShape kDest[9] = {{false, 1}, {false, 3}, {false, 3}, {false, 16}, {true, 1}, {false, 2}, {false, 3}, {false, 4}, {true, 2}};

    // The producers' and the user attributes' eleven stored values: float, color, point, vector, normal, matrix, string,
    // float[2], float[3], float[4], string[2]
    const char *const kStoredName[11] = {"float", "color", "point", "vector", "normal", "matrix", "string", "float[2]", "float[3]", "float[4]", "string[2]"};
    const SShape kStored[11] = {{false, 1}, {false, 3}, {false, 3}, {false, 3}, {false, 3}, {false, 16}, {true, 1}, {false, 2}, {false, 3}, {false, 4}, {true, 2}};
    // option(): FrameAspectRatio, Format, CropWindow, Shutter, sampling:sampler
    const char *const kOptionName[5] = {"FrameAspectRatio", "Format", "CropWindow", "Shutter", "sampling:sampler"};
    const SShape kOption[5] = {{false, 1}, {false, 3}, {false, 4}, {false, 2}, {true, 1}};
    // rendererinfo(): renderer, version
    const char *const kInfoName[2] = {"renderer", "version"};
    const SShape kInfo[2] = {{true, 1}, {false, 4}};

    bool matches(const SShape &stored, const SShape &dest) { return stored.str == dest.str && stored.count == dest.count; }

    // Runs the two shaders of one builtin and compares every (destination, stored name) with the rule
    void run(CRenderedSession &s, CShadingContext *ctx, const char *builtin, int nstored, const char *const *snames, const SShape *shapes) {
        printf("  %s (%s)\n", builtin, s.useJit ? "slo" : "rslo");
        for (int g = 0; g < 2; g++) {
            char name[64];
            snprintf(name, sizeof name, "cm_sd_%s_%d", builtin, g);
            CProgrammableShaderInstance *sh = s.load(name, SL_SURFACE);
            CT_EXPECT(sh != nullptr);
            if (!sh)
                continue;
            const SHarnessResult r = CRenderedSession::runSurface(ctx, sh, 1, s.object);
            const float codes[5] = {r.ciAt(0, 0), r.ciAt(0, 1), r.ciAt(0, 2), r.oiAt(0, 0), r.oiAt(0, 1)};
            const int nd = g == 0 ? 5 : 4;
            for (int di = 0; di < nd; di++) {
                const int d = g == 0 ? di : 5 + di;
                const long code = (long)codes[di];
                for (int k = 0; k < nstored; k++) {
                    const int digit = (int)((code >> (2 * k)) & 3);
                    const int want = matches(shapes[k], kDest[d]) ? 3 : 0;
                    if (digit != want)
                        printf("    FAIL %s(\"%s\") into %s: result+2*written = %d, expected %d\n", builtin, snames[k], kDestName[d], digit, want);
                    CT_EXPECT(digit == want);
                }
            }
        }
    }

} // namespace

int caseSmallerDestination(bool jit) {
    CRecordingSink sink;
    CDiagnosticSink *previous = nullptr;
    {
        CRenderedSession s(jit);
        previous = installDiagnosticSink(&sink);
        const float f = 2.5f, c[3] = {.25f, .5f, .75f}, p[3] = {1, 2, 3}, m[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, a2[2] = {1, 2}, a3[3] = {1, 2, 3}, a4[4] = {1, 2, 3, 4};
        const char *str = "hello", *sa2[2] = {"a", "b"};
        insertUserAttribute(s, "float pf", &f);
        insertUserAttribute(s, "color pc", c);
        insertUserAttribute(s, "point pp", p);
        insertUserAttribute(s, "vector pv", p);
        insertUserAttribute(s, "normal pn", p);
        insertUserAttribute(s, "matrix pm", m);
        insertUserAttribute(s, "string ps", &str);
        insertUserAttribute(s, "float[2] pa2", a2);
        insertUserAttribute(s, "float[3] pa3", a3);
        insertUserAttribute(s, "float[4] pa4", a4);
        insertUserAttribute(s, "string[2] psa2", sa2);

        CProgrammableShaderInstance *pS = s.load("cm_sd_producer_surface", SL_SURFACE);
        CProgrammableShaderInstance *pD = s.load("cm_sd_producer_displacement", SL_DISPLACEMENT);
        CProgrammableShaderInstance *pV = s.load("cm_sd_producer_volume", SL_ATMOSPHERE);
        CT_EXPECT(pS && pD && pV);
        if (pS && pD && pV) {
            s.attributes->bindSurface(ShaderGroupRef::retain(pS));
            s.attributes->bindDisplacement(ShaderGroupRef::retain(pD));
            s.attributes->bindAtmosphere(ShaderGroupRef::retain(pV));
            s.attributes->bindInterior(ShaderGroupRef::retain(pV));
            s.attributes->bindExterior(ShaderGroupRef::retain(pV));
            CRProbeContext *ctx = s.makeContext(s.original);
            CShadingState *state = ctx->currentShadingState;
            CMemPage *mem = NULL;
            memoryInit(mem);
            state->locals[ACCESSOR_SURFACE] = pS->prepare(mem, state->varying, 3);
            state->locals[ACCESSOR_DISPLACEMENT] = pD->prepare(mem, state->varying, 3);
            state->locals[ACCESSOR_ATMOSPHERE] = pV->prepare(mem, state->varying, 3);
            const char *an[11] = {"user:pf", "user:pc", "user:pp", "user:pv", "user:pn", "user:pm", "user:ps", "user:pa2", "user:pa3", "user:pa4", "user:psa2"};
            run(s, ctx, "attribute", 11, an, kStored);
            for (const char *b : {"surface", "displacement", "atmosphere", "incident", "opposite"})
                run(s, ctx, b, 11, kStoredName, kStored);
            run(s, ctx, "option", 5, kOptionName, kOption);
            run(s, ctx, "rendererinfo", 2, kInfoName, kInfo);
            delete ctx;
        }
        installDiagnosticSink(previous);
    }
    return contract_test::finish();
}
