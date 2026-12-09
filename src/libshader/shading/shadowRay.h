/**
 * Project: openRender
 *
 * File: shadowRay.h
 *
 * Description:
 *   The far end of a ray-traced shadow() (spec 060, GitHub #276 and #286, decision 1). One function decides which side of the light the
 *   executing shader is on and gives every point its far end, for both backends: the interpreter's SHADOWEXPR macros and the JIT's
 *   CShadingContext::jitEnvironment.
 *
 *     Light     the executing shader is a light:                       Ps - L          (the light's own position)
 *     Receiver  not a light, and a light's illuminance pass is running: Ps + L          (the light's position; L is the light's saved -L)
 *               the same, the light being a distant one:                Ps + L * D_w    (past the world bound; the saved L is a unit vector)
 *     None      neither: no light gives the call a direction: the call answers 0, builds no ray, reads no L, warns once (GitHub #236)
 *
 *   The origin of the ray stays the argument point, so an argument offset moves the origin and not the far end (FR-006). The helper
 *   computes points and traces nothing: every ray the call makes goes to traceTransmission's bundles (research R17).
 *
 *   decideShadowSide() and shadowFarEnds() are pure and are what the unit test drives; shadowSide() and shadowEndpoints() read the shading
 *   state and are what the two backends call.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef SHADOWRAY_H
#define SHADOWRAY_H

class CShadedLight;
class CShadingState;

namespace libshader {

    enum class ShadowSide { None, Light, Receiver };

    // The side from the executing shader's type first and the light being iterated second (research R1, F3: a light run while currentLight still
    // points at the loop's light is a Light). Pure: no state, no warning.
    ShadowSide decideShadowSide(bool executingShaderIsLight, const CShadedLight *currentLight);

    // The side for the shader that is running in `state`. Side None warns once per process, with #236's text.
    ShadowSide shadowSide(const CShadingState *state);

    // The deprecated map name "shadow" of a traced call (spec 060, FR-019): one warning per shader description, naming the shader and the replacement. The call still traces.
    void warnDeprecatedShadowName(const CShadingState *state);

    // The length of the world bound's diagonal (D_w), 1 for an empty (or absent) bound.
    float worldDiagonal(const float *boundMin, const float *boundMax);

    // The far ends of `numVertices` points: Ps - L, Ps + L, or Ps + L * diagonal (the current light being distant). Ps and L are
    // numVertices x 3 floats (the varying arrays); `end` is the same size. A side of None writes nothing.
    void shadowFarEnds(ShadowSide side, const CShadedLight *currentLight, float diagonal, int numVertices, const float *Ps, const float *L, float *end);

    // The grid derivative of an array of vectors (CShadingContext::duVector / dvVector), passed in so that the helper names no shading context.
    struct GridDerivative {
            void (*apply)(void *context, float *dest, const float *src);
            void *context;
    };

    // The whole step both backends take: the side (warning once on None), then, for a light, the far ends in `end` and their grid
    // derivatives in `endDu` and `endDv` (each numVertices x 3; the derivatives are skipped for a null GridDerivative). Returns the side.
    ShadowSide shadowEndpoints(const CShadingState *state, float diagonal, float *end, float *endDu, float *endDv, const GridDerivative &du, const GridDerivative &dv);

} // namespace libshader

#endif
