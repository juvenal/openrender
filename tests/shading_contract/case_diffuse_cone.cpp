/**
 * Project: openRender
 *
 * File: case_diffuse_cone.cpp
 *
 * Description:
 *   GitHub #245: diffuse(P, N, angle), in the interpreter and in the JIT, against the rule computed here from the
 *   light's position. For each point and each light, with c = N . normalize(light - P) (P the call's first operand):
 *     the light contributes (1 - __nondiffuse) * c * Cl  when  c > cos(angle)  and  c > 0,  and nothing otherwise.
 *   The cone test reads c itself, before __nondiffuse, and no light ever subtracts, whatever the angle.
 *   The points have a varying P (the call's operand is P + off, not the global P), a varying N and a varying
 *   angle; one run uses a uniform angle; angles above PI/2 are in the data; a light with __nondiffuse 0 and 0.5.
 *   The one-argument form (varying and uniform normal) is the control, and the order of a one-argument call and a
 *   cone call in one shader must not matter (the lights run again when P, N or the angle differ).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include "cases_245.h"

#include <cmath>
#include <vector>

#include "case_common.h"
#include "rendered_harness.h"

namespace {

    constexpr int kN = 5;
    // the light's `from` is in the light's own space, which the session translated by (1, 2, 3) (RiTranslate before the world block): it sits at (0, 0, 10)
    constexpr float kFrom[3] = {-1.0f, -2.0f, 7.0f};
    constexpr double kLight[3] = {0.0, 0.0, 10.0};
    constexpr float kOff[3] = {0.5f, -0.25f, 1.0f};
    // the angle between each point's normal and the direction to the light, and the cone's angle (varying run)
    constexpr double kTheta[kN] = {0.1, 0.5, 1.9, 1.2, 0.2};
    constexpr float kAngle[kN] = {0.3f, 0.3f, 2.0f, 2.0f, 0.45f};
    // point 0: inside the cone; 1: outside; 2: c < 0 with cos(angle) < c < 0, which must give 0 (it is not a subtraction);
    // 3: c > 0 and an angle above PI/2; 4: inside the cone only if the cone test reads c before __nondiffuse is applied

    struct SPoint {
            double p[3]; // the shaded point P
            double d[3]; // unit direction from (P + off) to the light
            double n[3];
    };

    SPoint pointOf(int i) {
        SPoint r;
        const double base[3] = {0.1 * (i + 1), 0.2 * (i + 1), 0.3 * (i + 1)}; // the harness's P
        for (int c = 0; c < 3; c++)
            r.p[c] = base[c];
        double q[3] = {base[0] + kOff[0], base[1] + kOff[1], base[2] + kOff[2]};
        double d[3] = {kLight[0] - q[0], kLight[1] - q[1], kLight[2] - q[2]};
        const double dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (int c = 0; c < 3; c++)
            r.d[c] = d[c] / dl;
        // e: a unit vector perpendicular to d
        double e[3] = {r.d[1] * 0 - r.d[2] * 0, r.d[2] * 1 - r.d[0] * 0, r.d[0] * 0 - r.d[1] * 1}; // d x (1,0,0)
        const double el = std::sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
        for (int c = 0; c < 3; c++)
            e[c] /= el;
        for (int c = 0; c < 3; c++)
            r.n[c] = std::cos(kTheta[i]) * r.d[c] + std::sin(kTheta[i]) * e[c];
        return r;
    }

    // The light's direction as the one-argument form sees it: from the point itself (P, not P + off)
    double cosineOneArg(int i, const double *n) {
        const SPoint pt = pointOf(i);
        double d[3] = {kLight[0] - pt.p[0], kLight[1] - pt.p[1], kLight[2] - pt.p[2]};
        const double dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        return (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) / dl;
    }

    // c of the cone form
    double cosineCone(int i) {
        const SPoint pt = pointOf(i);
        return pt.n[0] * pt.d[0] + pt.n[1] * pt.d[1] + pt.n[2] * pt.d[2];
    }

    // The rule
    float expectedCone(double c, float angle, float nd) {
        const float cosAngle = static_cast<float>(std::cos(static_cast<double>(angle)));
        if (c > cosAngle && c > 0.0)
            return static_cast<float>((1.0f - nd) * c);
        return 0.0f;
    }

    CProgrammableShaderInstance *loadLight(float nondiffuse) {
        const char *tokens[] = {"point from", "float nondiffuse"};
        const void *params[] = {kFrom, &nondiffuse};
        return dynamic_cast<CProgrammableShaderInstance *>(CRenderer::context->getShader("dc_light", SL_LIGHTSOURCE, 2, tokens, params));
    }

    CProgrammableShaderInstance *loadSurface(const char *name, bool withOff, const float *ang) {
        const char *tokens[2];
        const void *params[2];
        int n = 0;
        if (withOff) {
            tokens[n] = "vector off";
            params[n++] = kOff;
        }
        if (ang != nullptr) {
            tokens[n] = "uniform float ang";
            params[n++] = ang;
        }
        return dynamic_cast<CProgrammableShaderInstance *>(CRenderer::context->getShader(name, SL_SURFACE, n, tokens, params));
    }

    struct SRun {
            std::vector<float> ci; // 3 floats per point
    };

    // Run `surface` over kN points: P as the harness sets it, N the point's normal (or the override), s the point's angle
    SRun runCone(CRenderedSession &s, CRProbeContext *ctx, CProgrammableShaderInstance *surface, CProgrammableShaderInstance *light, bool oneArgNormals = false) {
        CAttributes *attributes = new CAttributes();
        attributes->addLight(light);
        CRProbeSurface *object = new CRProbeSurface(attributes, s.xform);
        CRenderedSession::setupState(ctx, kN, object);
        CShadingState *ss = ctx->currentShadingState;
        for (int i = 0; i < kN; i++) {
            const SPoint pt = pointOf(i);
            for (int c = 0; c < 3; c++)
                ss->varying[VARIABLE_N][3 * i + c] = static_cast<float>(pt.n[c]);
            ss->varying[VARIABLE_S][i] = kAngle[i];
        }
        (void)oneArgNormals;
        ss->currentShaderInstance = surface;
        CMemPage *mem = nullptr;
        memoryInit(mem);
        float **locals = surface->prepare(mem, ss->varying, ss->numVertices);
        ctx->execute(surface, locals);
        SRun r;
        for (int i = 0; i < kN; i++)
            r.ci.insert(r.ci.end(), ss->varying[VARIABLE_CI] + 3 * i, ss->varying[VARIABLE_CI] + 3 * i + 3);
        ss->lights = nullptr;
        ss->freeLights = nullptr;
        ss->currentShaderInstance = nullptr;
        memoryTini(mem);
        return r;
    }

    bool near(float a, float b) { return std::fabs(a - b) <= 2e-5f; }

    // Compare channel `ch` (0..2) of the run with `want`; every point is reported
    int compare(const char *what, const SRun &r, const float *want, int ch = 0) {
        int bad = 0;
        for (int i = 0; i < kN; i++) {
            const float got = r.ci[3 * i + ch];
            if (!near(got, want[i])) {
                fprintf(stderr, "  %s: point %d: got %.6f, want %.6f\n", what, i, got, want[i]);
                ++bad;
            }
        }
        return bad;
    }

} // namespace

int caseDiffuseCone(bool jit) {
    CRenderedSession s(jit);
    CRProbeContext *ctx = s.makeContext(s.original);
    printf("diffuse(P, N, angle) contract (%s)\n", jit ? "slo" : "rslo");

    // the data really are the cases the comments say they are
    CT_EXPECT(cosineCone(0) > std::cos(0.3) && cosineCone(1) < std::cos(0.3) && cosineCone(2) < 0.0 && cosineCone(2) > std::cos(2.0));
    CT_EXPECT(cosineCone(3) > 0.0 && cosineCone(3) > std::cos(2.0) && cosineCone(4) > std::cos(0.45) && 0.5 * cosineCone(4) < std::cos(0.45));

    for (float nd : {0.0f, 0.5f}) {
        CProgrammableShaderInstance *light = loadLight(nd);
        CT_EXPECT(light != nullptr);
        if (light == nullptr)
            continue;
        char label[64];

        // control: the one-argument form is c > 0 only, with the light seen from P
        if (nd == 0.0f) {
            CProgrammableShaderInstance *one = loadSurface("dc_one", false, nullptr);
            CT_EXPECT(one != nullptr);
            if (one != nullptr) {
                float want[kN];
                for (int i = 0; i < kN; i++) {
                    const double c = cosineOneArg(i, pointOf(i).n);
                    want[i] = c > 0.0 ? static_cast<float>(c) : 0.0f;
                }
                CT_EXPECT(compare("one-argument form", runCone(s, ctx, one, light), want) == 0);
            }
            // a uniform normal operand of the one-argument form
            CProgrammableShaderInstance *un = loadSurface("dc_unifn", false, nullptr);
            CT_EXPECT(un != nullptr);
            if (un != nullptr) {
                const double nu[3] = {0, 0, 1};
                float want[kN];
                for (int i = 0; i < kN; i++) {
                    const double c = cosineOneArg(i, nu);
                    want[i] = c > 0.0 ? static_cast<float>(c) : 0.0f;
                }
                CT_EXPECT(compare("one-argument form, uniform normal", runCone(s, ctx, un, light), want) == 0);
            }
        }

        // a varying angle
        {
            snprintf(label, sizeof(label), "varying angle, __nondiffuse %.1f", nd);
            CProgrammableShaderInstance *surf = loadSurface("dc_varying", true, nullptr);
            CT_EXPECT(surf != nullptr);
            if (surf != nullptr) {
                float want[kN];
                for (int i = 0; i < kN; i++)
                    want[i] = expectedCone(cosineCone(i), kAngle[i], nd);
                CT_EXPECT(compare(label, runCone(s, ctx, surf, light), want) == 0);
            }
        }
        // a uniform angle: inside the cone for some points, above PI/2 for all
        for (float ang : {0.3f, 2.0f}) {
            snprintf(label, sizeof(label), "uniform angle %.1f, __nondiffuse %.1f", ang, nd);
            CProgrammableShaderInstance *surf = loadSurface("dc_uniform", true, &ang);
            CT_EXPECT(surf != nullptr);
            if (surf != nullptr) {
                float want[kN];
                for (int i = 0; i < kN; i++)
                    want[i] = expectedCone(cosineCone(i), ang, nd);
                CT_EXPECT(compare(label, runCone(s, ctx, surf, light), want) == 0);
            }
        }
        // the one-argument call and the cone call in one shader, in both orders: the lights run again for each
        for (const char *name : {"dc_order_ab", "dc_order_ba"}) {
            snprintf(label, sizeof(label), "%s, __nondiffuse %.1f", name, nd);
            CProgrammableShaderInstance *surf = loadSurface(name, true, nullptr);
            CT_EXPECT(surf != nullptr);
            if (surf != nullptr) {
                const SRun r = runCone(s, ctx, surf, light);
                float wantOne[kN], wantCone[kN];
                for (int i = 0; i < kN; i++) {
                    const double c1 = cosineOneArg(i, pointOf(i).n);
                    wantOne[i] = c1 > 0.0 ? static_cast<float>((1.0f - nd) * c1) : 0.0f;
                    wantCone[i] = expectedCone(cosineCone(i), kAngle[i], nd);
                }
                CT_EXPECT(compare(label, r, wantOne, 0) == 0);
                CT_EXPECT(compare(label, r, wantCone, 1) == 0);
            }
        }
    }

    delete ctx;
    return contract_test::finish();
}
