/**
 * Project: openRender
 *
 * File: test_object_block_attributes.cpp
 *
 * Description:
 *   GitHub #207: RISpec 3.2 section 5.10 says an object's attributes are inherited when it is instanced, so
 *   "shader assignments or other attributes are not allowed within an Object block. The only exception is RiBasis".
 *   The parser accepted every attribute call there. Transformations, primitives, Motion blocks and RiBasis stay
 *   allowed (RiTrimCurve too: the list of trim curves belongs to the NuPatch that follows it). An attribute call is
 *   refused with one CODE_NESTING "Bad scope" report and ignored (RISpec section 7.2), wherever it sits inside the
 *   block: directly, or inside a TransformBegin, SolidBegin or MotionBegin that the object contains.
 *
 *   capi   the C interface: every refused call directly and nested, the allowed calls, the scope after ObjectEnd
 *   rib    the same through the RIB reader (a RIB read with RiReadArchive)
 *
 *   Red before the fix: no attribute call is refused, and a MotionBegin directly inside ObjectBegin is.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>
#include <unistd.h>
#include <vector>

#include "attributes.h"
#include "common/diagnostics.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"
#include "../../support/scopedTempDir.h"

static int failures = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

struct Diagnostic {
        int code, severity;
        std::string message;
};
static std::vector<Diagnostic> diagnostics;
static void capture(RtInt code, RtInt severity, const char *message) {
    diagnostics.push_back({code, severity, message});
}
static void dump(const char *label) {
    for (const Diagnostic &d : diagnostics)
        std::fprintf(stderr, "  [%s] diagnostic code %d: %s", label, d.code, d.message.c_str());
}

static const float *surfaceColor() {
    return CRenderer::context->getAttributes(FALSE)->surfaceColor;
}
static bool colorIs(float r, float g, float b) {
    const float *c = surfaceColor();
    return c[0] == r && c[1] == g && c[2] == b;
}

// One refused attribute call: exactly one CODE_NESTING report that names the call, so it was stopped by check()
static void expectRefused(const char *label, const char *callName, const std::function<void()> &call) {
    diagnostics.clear();
    call();
    int nesting = 0;
    bool named = false;
    for (const Diagnostic &d : diagnostics) {
        nesting += d.code == RIE_NESTING ? 1 : 0;
        named = named || (d.message.find("Bad scope") != std::string::npos && d.message.find(callName) != std::string::npos);
    }
    if (nesting != 1 || !named || diagnostics.size() != 1) {
        std::fprintf(stderr, "%s:%d: %s: expected one \"Bad scope for %s\" report, got %zu (%d nesting)\n", __FILE__, __LINE__, label, callName, diagnostics.size(), nesting);
        dump(label);
        ++failures;
    }
}

static void expectAccepted(const char *label, const std::function<void()> &call) {
    diagnostics.clear();
    call();
    if (!diagnostics.empty()) {
        std::fprintf(stderr, "%s:%d: %s: expected no report, got %zu\n", __FILE__, __LINE__, label, diagnostics.size());
        dump(label);
        ++failures;
    }
}

// Every attribute call the parser guards, with arguments that would be valid outside the block
static RtLightHandle g_light = NULL; // a light made outside the block, for RiIlluminate

static std::vector<std::pair<const char *, std::function<void()>>> attributeCalls() {
    return {
        {"RiColor", [] { RtColor c = {1, 0, 0}; RiColor(c); }},
        {"RiOpacity", [] { RtColor c = {.5f, .5f, .5f}; RiOpacity(c); }},
        {"RiTextureCoordinates", [] { RiTextureCoordinates(0, 0, 1, 0, 0, 1, 1, 1); }},
        {"RiLightSource", [] { RiLightSource("pointlight", RI_NULL); }},
        {"RiAreaLightSource", [] { RiAreaLightSource("arealight", RI_NULL); }},
        {"RiIlluminate", [] { RiIlluminate(g_light, RI_TRUE); }},
        {"RiSurface", [] { RiSurface("matte", RI_NULL); }},
        {"RiBxdf", [] { RiBxdf("diffuse", RI_NULL, RI_NULL); }},
        {"RiAtmosphere", [] { RiAtmosphere("fog", RI_NULL); }},
        {"RiInterior", [] { RiInterior("fog", RI_NULL); }},
        {"RiExterior", [] { RiExterior("fog", RI_NULL); }},
        {"RiDisplacement", [] { RiDisplacement("bumpy", RI_NULL); }},
        {"RiShadingRate", [] { RiShadingRate(2); }},
        {"RiShadingInterpolation", [] { RiShadingInterpolation("constant"); }},
        {"RiMatte", [] { RiMatte(RI_TRUE); }},
        {"RiBound", [] { RtBound b = {-1, 1, -1, 1, -1, 1}; RiBound(b); }},
        {"RiDetail", [] { RtBound b = {-1, 1, -1, 1, -1, 1}; RiDetail(b); }},
        {"RiDetailRange", [] { RiDetailRange(0, 0, 10, 10); }},
        {"RiGeometricApproximation", [] { RiGeometricApproximation("focusfactor", 0.5f); }},
        {"RiGeometricRepresentation", [] { RiGeometricRepresentation("primitive"); }},
        {"RiOrientation", [] { RiOrientation("rh"); }},
        {"RiReverseOrientation", [] { RiReverseOrientation(); }},
        {"RiSides", [] { RiSides(1); }},
        {"RiAttribute", [] { RtString fmt = const_cast<RtString>("rslo"); RiAttribute("shade", "shaderformat", &fmt, RI_NULL); }},
    };
}

static void primitiveAndTransformCalls() {
    // Everything RISpec 3.2 section 5.10 leaves in an Object block, and RiBasis, the one attribute exception
    expectAccepted("RiTranslate", [] { RiTranslate(1, 0, 0); });
    expectAccepted("RiScale", [] { RiScale(1, 2, 1); });
    expectAccepted("RiBasis", [] { RiBasis(RiBezierBasis, RI_BEZIERSTEP, RiBezierBasis, RI_BEZIERSTEP); });
    expectAccepted("RiSphere", [] { RiSphere(1, -1, 1, 360, RI_NULL); });
    expectAccepted("RiTrimCurve", [] {
        RtInt ncurves[1] = {1}, order[1] = {2}, n[1] = {2};
        RtFloat knot[4] = {0, 0, 1, 1}, amin[1] = {0}, amax[1] = {1}, u[2] = {0, 1}, v[2] = {0, 1}, w[2] = {1, 1};
        RiTrimCurve(1, ncurves, order, knot, amin, amax, n, u, v, w);
    });
    expectAccepted("TransformBegin/End", [] { RiTransformBegin(); RiTranslate(0, 1, 0); RiTransformEnd(); });
}

// ---- capi --------------------------------------------------------------------------------------------------------
static int capi() {
    RiBegin(RI_NULL);
    RiErrorHandler(capture);
    RiWorldBegin();
    {
        RtColor blue = {0, 0, 1};
        RiColor(blue);
    }

    g_light = RiLightSource("ambientlight", RI_NULL);
    CHECK(g_light != NULL);
    diagnostics.clear();

    RtObjectHandle object = RiObjectBegin();
    CHECK(object != NULL);

    // Directly inside the block
    for (const auto &c : attributeCalls())
        expectRefused("direct", c.first, c.second);
    CHECK(colorIs(0, 0, 1)); // the refused Color changed nothing

    // Inside a block the object contains
    RiTransformBegin();
    for (const auto &c : attributeCalls())
        expectRefused("in TransformBegin", c.first, c.second);
    expectRefused("AttributeBegin in TransformBegin", "RiAttributeBegin", [] { RiAttributeBegin(); });
    RiTransformEnd();

    RiSolidBegin(RI_PRIMITIVE);
    for (const auto &c : attributeCalls())
        expectRefused("in SolidBegin", c.first, c.second);
    RiSolidEnd();

    expectAccepted("MotionBegin directly in the object", [] { RiMotionBegin(2, 0.0, 1.0); });
    for (const auto &c : attributeCalls())
        expectRefused("in MotionBegin", c.first, c.second);
    expectAccepted("transform in the motion block", [] { RiTranslate(0, 0, 0); RiTranslate(1, 0, 0); });
    expectAccepted("RiMotionEnd", [] { RiMotionEnd(); });
    CHECK(colorIs(0, 0, 1));

    primitiveAndTransformCalls();

    // A second object inside the first was already refused, and must not change the depth
    diagnostics.clear();
    CHECK(RiObjectBegin() == NULL);
    CHECK(!diagnostics.empty());

    expectAccepted("RiObjectEnd", [] { RiObjectEnd(); });
    CHECK(colorIs(0, 0, 1)); // ObjectEnd restores the attributes

    // After the block every attribute call is accepted again, and takes effect
    expectAccepted("Color after ObjectEnd", [] { RtColor g = {0, 1, 0}; RiColor(g); });
    CHECK(colorIs(0, 1, 0));
    expectAccepted("Sides after ObjectEnd", [] { RiSides(1); });
    expectAccepted("AttributeBegin/End after ObjectEnd", [] { RiAttributeBegin(); RiAttributeEnd(); });
    expectAccepted("ObjectInstance", [object] { RiObjectInstance(object); });
    expectAccepted("Color after the instance", [] { RtColor r = {1, 0, 0}; RiColor(r); });
    CHECK(colorIs(1, 0, 0));

    // A second block opens and closes the same way
    RtObjectHandle second = RiObjectBegin();
    CHECK(second != NULL);
    expectRefused("second object", "RiColor", [] { RtColor c = {0, 0, 0}; RiColor(c); });
    RiObjectEnd();
    expectAccepted("Color after the second object", [] { RtColor g = {0, 1, 0}; RiColor(g); });

    RiWorldEnd();
    RiEnd();
    return failures;
}

// ---- rib ---------------------------------------------------------------------------------------------------------
static int rib() {
    ScopedTempDir scratch("object_block_attrs");
    const std::string dir = scratch.path();
    const std::string inside = dir + "/inside.rib";
    const std::string after = dir + "/after.rib";
    {
        std::ofstream f(inside);
        f << "Color 0 0 1\n"
             "ObjectBegin 1\n"
             "  Color 1 0 0\n"
             "  Opacity 0.5 0.5 0.5\n"
             "  Surface \"matte\"\n"
             "  Sides 1\n"
             "  Attribute \"blobby\" \"float tolerance\" [0.04]\n"
             "  Basis \"bezier\" 3 \"bezier\" 3\n"
             "  Translate 1 0 0\n"
             "  TransformBegin\n"
             "    ShadingRate 2\n"
             "  TransformEnd\n"
             "  MotionBegin [0 1]\n"
             "    Translate 0 0 0\n"
             "    Translate 1 0 0\n"
             "  MotionEnd\n"
             "  Sphere 1 -1 1 360\n"
             "ObjectEnd\n";
        std::ofstream g(after);
        g << "Color 0 1 0\n"
             "Sides 1\n";
    }

    RiBegin(RI_NULL);
    RiErrorHandler(capture);
    RiWorldBegin();
    diagnostics.clear(); // RiWorldBegin reports a display it cannot open in this environment
    RiReadArchive((RtString)inside.c_str(), nullptr, RI_NULL);
    int nesting = 0;
    for (const Diagnostic &d : diagnostics)
        nesting += d.code == RIE_NESTING ? 1 : 0;
    // Color, Opacity, Surface, Sides, Attribute, and ShadingRate inside the TransformBegin: six statements
    if (nesting != 6 || diagnostics.size() != 6) {
        std::fprintf(stderr, "%s:%d: expected six \"Bad scope\" reports, got %zu (%d nesting)\n", __FILE__, __LINE__, diagnostics.size(), nesting);
        dump("rib");
        ++failures;
    }
    CHECK(colorIs(0, 0, 1));

    diagnostics.clear();
    RiReadArchive((RtString)after.c_str(), nullptr, RI_NULL);
    CHECK(diagnostics.empty());
    CHECK(colorIs(0, 1, 0));
    RiWorldEnd();
    RiEnd();
    unlink(inside.c_str());
    unlink(after.c_str());
    rmdir(dir.c_str());
    return failures;
}

int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "";
    if (!std::strcmp(which, "capi"))
        capi();
    else if (!std::strcmp(which, "rib"))
        rib();
    else {
        std::fprintf(stderr, "usage: test_object_block_attributes capi|rib\n");
        return 2;
    }
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
