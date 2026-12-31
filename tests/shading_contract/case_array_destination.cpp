/**
 * tests/shading_contract/case_array_destination.cpp
 *
 * ShadingContract_ArrayDestination_{Interp,Jit} (GitHub #505).
 *
 * surface(), displacement(), atmosphere(), incident(), opposite() and attribute() copy a stored value into the shader's
 * variable when it is that variable's type (RISpec 3.2 section 15.8). The stored value of a destination that is an array
 * (float[3], color[2], point[2], matrix[2], string[2]), or a color asked for through a float[3] and the reverse, is
 * copied in full: every element, at every point, whether the destination is uniform or varying. Before GitHub #505 only
 * element 0 was copied (the macros and the JIT's finish copied one item of the call's kind), while the call returned 1.
 *
 * "Matches" is the rule of GitHub #504: the same class (numbers or strings) and the same count. The pairs below are the
 * matching ones only (a non-matching pair is ShadingContract_SmallerDestination's); every one must return 1 and leave
 * every element of the destination equal to the stored value, at each of three points.
 *
 * The real renderer's services, one shader per builtin (cm_ad_*.sl). Each shader holds the destinations of kDigits, a
 * uniform and a varying one of each, fills them with a sentinel before every call and encodes in Ci and Oi, for every
 * (destination, stored name k) pair, (result + 2 * every element equals the stored value) * 4^k, packed into six slots.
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

    // One destination of a shader: where its digits are, and the stored names it is called with (generated with the shaders)
    struct SDigits {
            int slot;
            int shift; // the first digit's position in the slot
            const char *dest;
            bool varying;
            std::vector<const char *> names;
    };

    const SDigits kDigits[] = {
    {0, 0, "f3", false, {"pfa3", "pc", "pp", "pv", "pn"}},
    {0, 5, "f3", true, {"pfa3", "pc", "pp", "pv", "pn"}},
    {0, 10, "f2", false, {"pfa2"}},
    {1, 0, "f2", true, {"pfa2"}},
    {1, 1, "f6", false, {"pfa6", "pca2", "ppa2"}},
    {1, 4, "f6", true, {"pfa6", "pca2", "ppa2"}},
    {1, 7, "f16", false, {"pm", "pfa16"}},
    {1, 9, "f16", true, {"pm", "pfa16"}},
    {2, 0, "c2", false, {"pca2", "pfa6", "ppa2"}},
    {2, 3, "c2", true, {"pca2", "pfa6", "ppa2"}},
    {2, 6, "p2", false, {"ppa2", "pca2", "pfa6"}},
    {3, 0, "p2", true, {"ppa2", "pca2", "pfa6"}},
    {3, 3, "m2", false, {"pma2", "pfa32"}},
    {3, 5, "m2", true, {"pma2", "pfa32"}},
    {3, 7, "s2", false, {"psa2"}},
    {4, 0, "cs", false, {"pc", "pp", "pv", "pn", "pfa3"}},
    {4, 5, "cs", true, {"pc", "pp", "pv", "pn", "pfa3"}},
    {5, 0, "ms", false, {"pm", "pfa16"}},
    {5, 2, "ms", true, {"pm", "pfa16"}},
    };

    // The lightsource() probe's destinations: as SDigits, and whether each parameter must be copied (true) or refused with the destination untouched (false)
    struct SLightDigits {
            int slot;
            int shift;
            const char *dest;
            bool varying;
            std::vector<const char *> names;
            std::vector<bool> copied;
    };

    const SLightDigits kLightDigits[] = {
    {0, 0, "f3", false, {"pfa3", "pc", "pf", "pfa6"}, {true, true, false, false}},
    {0, 4, "f3", true, {"pfa3", "pc", "pf", "pfa6"}, {true, true, false, false}},
    {0, 8, "f6", false, {"pfa6", "pca2"}, {true, true}},
    {1, 0, "f6", true, {"pfa6", "pca2"}, {true, true}},
    {1, 2, "c2", false, {"pca2", "pfa6", "ppa2", "pfa3"}, {true, true, true, false}},
    {1, 6, "c2", true, {"pca2", "pfa6", "ppa2", "pfa3"}, {true, true, true, false}},
    {1, 10, "s2", false, {"psa2"}, {true}},
    {2, 0, "f16", false, {"pm", "pfa16"}, {true, true}},
    {2, 2, "f16", true, {"pm", "pfa16"}, {true, true}},
    {2, 4, "cs", false, {"pc", "pfa3"}, {true, true}},
    {2, 6, "cs", true, {"pc", "pfa3"}, {true, true}},
    };

    // lightsource() over three points, one light (cm_ad_light) bound: the digit is 3 for a copied parameter and 0 for a refused one
    void runLightsource(CRenderedSession &s, bool jit) {
        fprintf(stderr, "  lightsource (%s)\n", jit ? "slo" : "rslo");
        CProgrammableShaderInstance *light = s.load("cm_ad_light", SL_LIGHTSOURCE);
        CT_EXPECT(light != nullptr);
        if (!light)
            return;
        s.attributes->addLight(light);
        CRProbeContext *ctx = s.makeContext(s.original);
        CProgrammableShaderInstance *sh = s.load("cm_ad_lightsource", SL_SURFACE);
        CT_EXPECT(sh != nullptr);
        if (sh) {
            const int n = 3;
            const SHarnessResult r = CRenderedSession::runSurface(ctx, sh, n, s.object);
            for (int i = 0; i < n; i++) {
                const float codes[6] = {r.ciAt(i, 0), r.ciAt(i, 1), r.ciAt(i, 2), r.oiAt(i, 0), r.oiAt(i, 1), r.oiAt(i, 2)};
                for (const SLightDigits &d : kLightDigits) {
                    const long code = (long)codes[d.slot];
                    for (size_t k = 0; k < d.names.size(); k++) {
                        const int digit = (int)((code >> (2 * (d.shift + (int)k))) & 3);
                        const int want = d.copied[k] ? 3 : 0;
                        if (digit != want)
                            fprintf(stderr, "    FAIL point %d: lightsource(\"%s\") into a %s %s destination: result + 2 * outcome = %d, expected %d\n", i, d.names[k], d.varying ? "varying" : "uniform", d.dest, digit, want);
                        CT_EXPECT(digit == want);
                    }
                }
            }
        }
        delete ctx;
    }

    // Runs one builtin's shader over three points and compares every digit with 3 (returned 1 and copied every element)
    void run(CRenderedSession &s, CShadingContext *ctx, const char *builtin) {
        fprintf(stderr, "  %s (%s)\n", builtin, s.useJit ? "slo" : "rslo");
        char name[64];
        snprintf(name, sizeof name, "cm_ad_%s", builtin);
        CProgrammableShaderInstance *sh = s.load(name, SL_SURFACE);
        CT_EXPECT(sh != nullptr);
        if (!sh)
            return;
        const int n = 3;
        const SHarnessResult r = CRenderedSession::runSurface(ctx, sh, n, s.object);
        for (int i = 0; i < n; i++) {
            const float codes[6] = {r.ciAt(i, 0), r.ciAt(i, 1), r.ciAt(i, 2), r.oiAt(i, 0), r.oiAt(i, 1), r.oiAt(i, 2)};
            for (const SDigits &d : kDigits) {
                const long code = (long)codes[d.slot];
                for (size_t k = 0; k < d.names.size(); k++) {
                    const int digit = (int)((code >> (2 * (d.shift + (int)k))) & 3);
                    if (digit != 3)
                        fprintf(stderr, "    FAIL point %d: %s(\"%s\") into a %s %s destination: result + 2 * copied = %d, expected 3\n", i, builtin, d.names[k], d.varying ? "varying" : "uniform", d.dest, digit);
                    CT_EXPECT(digit == 3);
                }
            }
        }
    }

    // A uniform destination called with a varying result is written at its own address for every point: the 24 uniform guards and the 12 neighbours around it stay
    // intact and the values are copied (the macros stepped it by a constant 1, 3 or 16 per point)
    void runOverrun(CRenderedSession &s, CShadingContext *ctx) {
        fprintf(stderr, "  overrun (%s)\n", s.useJit ? "slo" : "rslo");
        CProgrammableShaderInstance *sh = s.load("cm_ad_overrun", SL_SURFACE);
        CT_EXPECT(sh != nullptr);
        if (!sh)
            return;
        const SHarnessResult r = CRenderedSession::runSurface(ctx, sh, 3, s.object);
        for (int i = 0; i < 3; i++) {
            if (r.ciAt(i, 0) != 36.0f || r.ciAt(i, 1) != 1.0f || r.ciAt(i, 2) != 1.0f)
                fprintf(stderr, "    FAIL point %d: guards intact %g of 36, floats copied %g, float[3] copied %g\n", i, r.ciAt(i, 0), r.ciAt(i, 1), r.ciAt(i, 2));
            CT_EXPECT_NEAR(r.ciAt(i, 0), 36.0f);
            CT_EXPECT_NEAR(r.ciAt(i, 1), 1.0f);
            CT_EXPECT_NEAR(r.ciAt(i, 2), 1.0f);
        }
    }

} // namespace

int caseArrayDestination(bool jit) {
    CRecordingSink sink;
    CDiagnosticSink *previous = nullptr;
    {
        CRenderedSession s(jit);
        previous = installDiagnosticSink(&sink);
        float f16[16], f32[32], f6[6];
        for (int i = 0; i < 32; i++)
            f32[i] = (float)(i + 1);
        for (int i = 0; i < 16; i++)
            f16[i] = (float)(i + 1);
        for (int i = 0; i < 6; i++)
            f6[i] = (float)(i + 1);
        const float f = 2.5f, c[3] = {.25f, .5f, .75f}, p[3] = {1, 2, 3}, v[3] = {4, 5, 6}, nn[3] = {7, 8, 9}, a2[2] = {1, 2}, a3[3] = {1, 2, 3}, a4[4] = {1, 2, 3, 4};
        const float ca2[6] = {.125f, .25f, .375f, .5f, .625f, .75f}, pa2[6] = {11, 12, 13, 14, 15, 16};
        const char *str = "hello", *sa2[2] = {"a", "b"};
        insertUserAttribute(s, "float pf", &f);
        insertUserAttribute(s, "color pc", c);
        insertUserAttribute(s, "point pp", p);
        insertUserAttribute(s, "vector pv", v);
        insertUserAttribute(s, "normal pn", nn);
        insertUserAttribute(s, "matrix pm", f16);
        insertUserAttribute(s, "string ps", &str);
        insertUserAttribute(s, "float[2] pfa2", a2);
        insertUserAttribute(s, "float[3] pfa3", a3);
        insertUserAttribute(s, "float[4] pfa4", a4);
        insertUserAttribute(s, "float[6] pfa6", f6);
        insertUserAttribute(s, "float[16] pfa16", f16);
        insertUserAttribute(s, "float[32] pfa32", f32);
        insertUserAttribute(s, "color[2] pca2", ca2);
        insertUserAttribute(s, "point[2] ppa2", pa2);
        insertUserAttribute(s, "matrix[2] pma2", f32);
        insertUserAttribute(s, "string[2] psa2", sa2);

        CProgrammableShaderInstance *pS = s.load("cm_ad_producer_surface", SL_SURFACE);
        CProgrammableShaderInstance *pD = s.load("cm_ad_producer_displacement", SL_DISPLACEMENT);
        CProgrammableShaderInstance *pV = s.load("cm_ad_producer_volume", SL_ATMOSPHERE);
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
            for (const char *b : {"surface", "displacement", "atmosphere", "incident", "opposite", "attribute"})
                run(s, ctx, b);
            runOverrun(s, ctx);
            delete ctx;
        }
        runLightsource(s, jit);
        installDiagnosticSink(previous);
    }
    return contract_test::finish();
}
