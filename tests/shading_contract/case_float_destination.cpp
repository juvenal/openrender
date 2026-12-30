/**
 * tests/shading_contract/case_float_destination.cpp
 *
 * ShadingContract_FloatDestination_{Interp,Jit} (GitHub #121).
 *
 * attribute(), option(), rendererinfo(), surface(), displacement(), atmosphere(), incident() and opposite() take a
 * destination of one float, one string, three floats (vector, color, point, normal) or sixteen (matrix), and the
 * builtin is not told how large it is. RISpec 3.2 section 15.8: when the stored value's type is not the destination's,
 * the destination is unchanged and the function returns 0. A color or a float[20] asked for through a float, a float[4]
 * through a float and a string[2] through a string are not the type of the destination.
 *
 * The real renderer's services, one shader per builtin (cm_fd_*.sl). Each destination is one float (or one string)
 * with guard values after it: a write of three floats reaches all three guards. The user attributes of the object are
 * float cmfloat, color cmcol, float[20] cmarr and string[2] cmsarr; the bound producers (cm_fd_producer_*) have the
 * same four parameters. The case checks, under the test's backend, for each of the eight builtins:
 *   - the refused calls return 0 and neither the destinations nor any guard is written;
 *   - the float asked for as a float is copied (2.5, or the option's value) and returns 1.
 * And one warning (CODE_BADTOKEN) per builtin kind per process, eight in all, the text naming the builtin.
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

    struct SExpect {
            float refused;   // Ci.r: the sum of the refused calls' results
            float copied;    // Ci.g: the result of the call that fits
            float guards;    // Ci.b: the number of guards intact
            float untouched; // Oi.r: the bit mask of the destinations left untouched
            float value;     // Oi.g: the value the call that fits copied
    };

    void run(CRenderedSession &s, CShadingContext *ctx, const char *name, const SExpect &e) {
        printf("  %s (%s)\n", name, s.useJit ? "slo" : "rslo");
        CProgrammableShaderInstance *shader = s.load(name, SL_SURFACE);
        CT_EXPECT(shader != nullptr);
        if (shader == nullptr)
            return;
        const int n = 3;
        for (int pass = 0; pass < 2; pass++) {
            const SHarnessResult r = CRenderedSession::runSurface(ctx, shader, n, s.object);
            for (int i = 0; i < n; i++) {
                if (pass == 0 && i == 0)
                    printf("    Ci = (%g, %g, %g) Oi = (%g, %g)\n", r.ciAt(i, 0), r.ciAt(i, 1), r.ciAt(i, 2), r.oiAt(i, 0), r.oiAt(i, 1));
                CT_EXPECT_NEAR(r.ciAt(i, 0), e.refused);
                CT_EXPECT_NEAR(r.ciAt(i, 1), e.copied);
                CT_EXPECT_NEAR(r.ciAt(i, 2), e.guards);
                CT_EXPECT_NEAR(r.oiAt(i, 0), e.untouched);
                CT_EXPECT_NEAR(r.oiAt(i, 1), e.value);
            }
        }
    }

    // A one-float destination in the middle of 48 guard floats, and a one-string destination with guard slots around it
    struct SFloatCanary {
            float buf[48];
            SFloatCanary() {
                for (float &f : buf)
                    f = 123.0f;
                buf[24] = -9.0f;
            }
            float *dest() { return buf + 24; }
            bool intact() const {
                for (int i = 0; i < 48; i++)
                    if (buf[i] != (i == 24 ? -9.0f : 123.0f))
                        return false;
                return true;
            }
    };

    struct SStringCanary {
            const char *buf[8];
            SStringCanary() {
                for (int i = 0; i < 8; i++)
                    buf[i] = reinterpret_cast<const char *>(0x10 + i);
                buf[4] = reinterpret_cast<const char *>(0x99);
            }
            const char **dest() { return buf + 4; }
            bool intact() const {
                for (int i = 0; i < 8; i++)
                    if (buf[i] != reinterpret_cast<const char *>(i == 4 ? 0x99 : 0x10 + i))
                        return false;
                return true;
            }
    };

    // The query wrappers of the attribute family with a destination of one float (or one string): what the builtins do
    void direct(CRenderedSession &s, CShadingContext *ctx) {
        ctx->setShadedObject(s.object, openrender::shading::ObjectHandle{static_cast<const CObject *>(s.object)}, s.object->attributes);
        struct SFloatQuery {
                const char *name;
                int scope; // 0 attribute, 1 option, 2 rendererinfo
        };
        // A color (3 floats), a float[20], "Format" (3), "CropWindow" (4), "version" (4): none is the type of a float
        const SFloatQuery refused[] = {{"user:cmcol", 0}, {"user:cmarr", 0}, {"Format", 1}, {"CropWindow", 1}, {"version", 2}};
        for (const SFloatQuery &q : refused) {
            SFloatCanary c;
            const int found = q.scope == 0   ? ctx->queryAttribute(c.dest(), q.name, QueryType::Float, sizeof(float))
                              : q.scope == 1 ? ctx->queryOption(c.dest(), q.name, QueryType::Float, sizeof(float))
                                             : ctx->queryRendererInfo(c.dest(), q.name, QueryType::Float, sizeof(float));
            printf("  direct %s(\"%s\") through one float: returns %d, destination and guards %s\n", q.scope == 0 ? "attribute" : q.scope == 1 ? "option"
                                                                                                                                               : "rendererinfo",
                   q.name, found, c.intact() ? "intact" : "WRITTEN");
            CT_EXPECT(found == 0);
            CT_EXPECT(c.intact());
        }
        {
            SStringCanary c;
            const int found = ctx->queryAttribute(c.dest(), "user:cmsarr", QueryType::String, sizeof(char *));
            printf("  direct attribute(\"user:cmsarr\") through one string: returns %d, destination and guards %s\n", found, c.intact() ? "intact" : "WRITTEN");
            CT_EXPECT(found == 0);
            CT_EXPECT(c.intact());
        }
        {
            SFloatCanary c;
            CT_EXPECT(ctx->queryAttribute(c.dest(), "user:cmfloat", QueryType::Float, sizeof(float)) == 1);
            CT_EXPECT_NEAR(c.dest()[0], 2.5f);
            CT_EXPECT(c.buf[23] == 123.0f && c.buf[25] == 123.0f);
        }
        {
            SFloatCanary c;
            CT_EXPECT(ctx->queryOption(c.dest(), "FrameAspectRatio", QueryType::Float, sizeof(float)) == 1);
            CT_EXPECT_NEAR(c.dest()[0], CRenderer::frameAR);
            CT_EXPECT(c.buf[23] == 123.0f && c.buf[25] == 123.0f);
        }
    }

} // namespace

int caseFloatDestination(bool jit) {
    CRecordingSink sink;
    CDiagnosticSink *previous = nullptr;
    {
        CRenderedSession s(jit);
        // RiBegin installed the renderer's own sink: ours goes in after the session starts (case_real_answers.cpp)
        previous = installDiagnosticSink(&sink);

        // The user attributes of the object
        const float num = 2.5f;
        insertUserAttribute(s, "float cmfloat", &num);
        const float col[3] = {0.25f, 0.5f, 0.75f};
        insertUserAttribute(s, "color cmcol", col);
        const float arr[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
        insertUserAttribute(s, "float[20] cmarr", arr);
        const char *strs[2] = {"a", "b"};
        insertUserAttribute(s, "string[2] cmsarr", strs);

        CProgrammableShaderInstance *pSurface = s.load("cm_fd_producer_surface", SL_SURFACE);
        CProgrammableShaderInstance *pDisplacement = s.load("cm_fd_producer_displacement", SL_DISPLACEMENT);
        CProgrammableShaderInstance *pVolume = s.load("cm_fd_producer_volume", SL_ATMOSPHERE);
        CT_EXPECT(pSurface && pDisplacement && pVolume);
        if (pSurface && pDisplacement && pVolume) {
            s.attributes->bindSurface(ShaderGroupRef::retain(pSurface));
            s.attributes->bindDisplacement(ShaderGroupRef::retain(pDisplacement));
            s.attributes->bindAtmosphere(ShaderGroupRef::retain(pVolume));
            s.attributes->bindInterior(ShaderGroupRef::retain(pVolume));
            s.attributes->bindExterior(ShaderGroupRef::retain(pVolume));

            CRProbeContext *ctx = s.makeContext(s.original);

            // The message-passing locals the shading pipeline would have left: surface(), displacement() and atmosphere()
            // read the producer's current values from them
            CShadingState *state = ctx->currentShadingState;
            CMemPage *producerMemory = NULL;
            memoryInit(producerMemory);
            state->locals[ACCESSOR_SURFACE] = pSurface->prepare(producerMemory, state->varying, 3);
            state->locals[ACCESSOR_DISPLACEMENT] = pDisplacement->prepare(producerMemory, state->varying, 3);
            state->locals[ACCESSOR_ATMOSPHERE] = pVolume->prepare(producerMemory, state->varying, 3);

            direct(s, ctx);

            // Three refused calls (a color and a float[20] through a float, a string[2] through a string), one that fits
            const SExpect message = {0.0f, 1.0f, 50.0f, 7.0f, 2.5f};
            run(s, ctx, "cm_fd_attribute", message);
            run(s, ctx, "cm_fd_msg_surface", message);
            run(s, ctx, "cm_fd_msg_displacement", message);
            run(s, ctx, "cm_fd_msg_atmosphere", message);
            run(s, ctx, "cm_fd_msg_incident", message);
            run(s, ctx, "cm_fd_msg_opposite", message);
            // option(): "Format" and "CropWindow" through a float refused, "FrameAspectRatio" copied
            run(s, ctx, "cm_fd_option", {0.0f, 1.0f, 16.0f, 3.0f, CRenderer::frameAR});
            // option() into a uniform float[3] and float[4] that are as large as the stored values: copied (not touched by the fix)
            {
                CProgrammableShaderInstance *sh = s.load("cm_fd_array", SL_SURFACE);
                CT_EXPECT(sh != nullptr);
                if (sh != nullptr) {
                    printf("  cm_fd_array (%s)\n", jit ? "slo" : "rslo");
                    const SHarnessResult r = CRenderedSession::runSurface(ctx, sh, 3, s.object);
                    for (int i = 0; i < 3; i++) {
                        CT_EXPECT_NEAR(r.ciAt(i, 0), 2.0f);
                        CT_EXPECT_NEAR(r.ciAt(i, 1), (float)CRenderer::xres);
                        CT_EXPECT_NEAR(r.ciAt(i, 2), 1.0f);
                        CT_EXPECT_NEAR(r.oiAt(i, 0), CRenderer::cropBottom);
                        CT_EXPECT_NEAR(r.oiAt(i, 1), 4.0f);
                    }
                }
            }
            // rendererinfo(): "version" through a float refused
            run(s, ctx, "cm_fd_rendererinfo", {0.0f, 0.0f, 8.0f, 1.0f, 0.0f});
            delete ctx;
        }
        // One warning of the kind per builtin kind per process
        CT_EXPECT(sink.count(CODE_BADTOKEN, DIAGNOSTIC_WARNING) == 8);
        for (const char *b : {"attribute", "option", "rendererinfo", "surface(", "displacement(", "atmosphere(", "incident(", "opposite("})
            CT_EXPECT(sink.count(CODE_BADTOKEN, DIAGNOSTIC_WARNING, b) == 1);
        installDiagnosticSink(previous);
    }
    return contract_test::finish();
}
