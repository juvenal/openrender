/**
 * Project: openRender
 *
 * File: solarCone.h
 *
 * Description:
 *   L inside a solar block (spec 060, FR-008 to FR-011, GitHub #274; research R3 and R4, contracts/solar.md, data-model.md section 3). One helper for the
 *   four entries that set L (SOLAR1EXPR_PRE, SOLAR2EXPR_PRE, jitSolar0Begin, jitSolarBegin), so the interpreter and the JIT cannot differ, and the two
 *   expressions the end of a solar block saves the receiver's vector with (SOLAREND_PRE, jitSolarEnd), exposed here so that a test calls the real ones
 *   (maintainer decision D9). Header-only; the world diagonal comes from shadowRay.h.
 *
 *   solar(axis, 0)              L = axis * (dot(R, R) * 2^k), k >= 0 the smallest power that makes |L| >= D_w. Where today's vector axis * dot(R, R) already
 *                               reaches (k = 0) it is that vector, bit for bit. A power of two commutes with IEEE rounding, so the vector each save
 *                               expression derives from L, normalize(-L), is the same bits as today's: no receiver image moves (Solar_PowerOfTwoBitIdentity)
 *   solar(axis, angle > 0)      L = u * D_w, u by the precedence below. solar() and a zero-length axis are a cone of PI about the placeholder axis (0, 0, 1)
 *
 *   u (a = normalize(axis), t = -normalize(Ns), Ns the receiver's illuminance axis):
 *     1. angle <= 0: a                      2. Ns exactly (0, 0, 0) (a volume step): a
 *     3. the receiver's cone is the whole sphere (costheta <= -1 + 1e-6, never an exact comparison) and angle < PI: a
 *     4. angle >= PI: t                     5. t when it is inside the cone about a, else a turned toward t by angle on their great circle (a when t = -a)
 *
 *   The illumination hook (photon emission) never reaches this: its branches are untouched.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef SOLARCONE_H
#define SOLARCONE_H

#include <float.h>
#include <math.h>

#include "common/algebra.h"
#include "libshader/shading/shadowRay.h"

namespace libshader {

    // The frame's world bound as solar reads it: d2 = dot(R, R) of the bound's diagonal R as the old code computed it, and D_w = |R| (shadowRay.h's
    // worldDiagonal). An absent, empty or non-finite bound has nothing to scale: both are 1 (D_w = 1, research R3).
    struct SolarWorld {
            float d2;
            float diagonal;
    };

    inline SolarWorld solarWorld(const float *boundMin, const float *boundMax) {
        SolarWorld world{1.0f, 1.0f};
        if (boundMin == nullptr || boundMax == nullptr)
            return world;
        vector R;
        subvv(R, boundMax, boundMin);
        const float d2 = dotvv(R, R);
        const float diagonal = worldDiagonal(boundMin, boundMax);
        if (diagonal < FLT_MAX)
            world.diagonal = diagonal;
        world.d2 = (d2 > 0 && d2 < FLT_MAX) ? d2 : world.diagonal;
        return world;
    }

    // solar(axis, 0): L = axis * (d2 * 2^k). Returns k. A zero, NaN or infinite length is left at k = 0 (the doubling is capped as well).
    inline int solarAxisVector(const float *axis, const SolarWorld &world, float *L) {
        const double length = sqrt((double)axis[0] * axis[0] + (double)axis[1] * axis[1] + (double)axis[2] * axis[2]) * (double)world.d2;
        float scale = world.d2;
        int k = 0;
        if (length > 0 && length < (double)FLT_MAX) {
            double reach = length;
            while (k < 126 && reach < (double)world.diagonal) {
                reach *= 2;
                scale *= 2;
                ++k;
            }
        }
        L[0] = axis[0] * scale;
        L[1] = axis[1] * scale;
        L[2] = axis[2] * scale;
        return k;
    }

    // Whether a point's solar is a cone of directions rather than the one direction of rule 1 (spec 041, the cone marker of the saved entry): solar() and a zero-length or
    // non-finite axis are a cone of PI about the placeholder axis; solar(axis, angle) is a cone when angle > 0 and the direction `axis` otherwise (a NaN angle too).
    // Mirrors the first lines of solarVector: change one with the other.
    inline bool solarIsCone(const float *axis, float angle) {
        if (axis != nullptr) {
            const double length = sqrt((double)axis[0] * axis[0] + (double)axis[1] * axis[1] + (double)axis[2] * axis[2]);
            if (length > 0 && length < (double)FLT_MAX)
                return angle > 0;
        }
        return true;
    }

    // L for one point of a solar block. `axis` is null for solar() (no arguments); `Ns` and `costheta` are the receiver's illuminance axis and cone cosine.
    inline void solarVector(const float *axis, float angle, const float *Ns, float costheta, const SolarWorld &world, float *L) {
        const float kPi = 3.14159265358979f; // the float PI an RSL shader (and the compiler's illuminance(P) short form) carries
        double a[3] = {0, 0, 1};
        bool hasAxis = false;
        if (axis != nullptr) {
            const double length = sqrt((double)axis[0] * axis[0] + (double)axis[1] * axis[1] + (double)axis[2] * axis[2]);
            if (length > 0 && length < (double)FLT_MAX) {
                a[0] = axis[0] / length;
                a[1] = axis[1] / length;
                a[2] = axis[2] / length;
                hasAxis = true;
            }
        }
        if (!hasAxis)
            angle = kPi; // solar(), a zero-length axis (or one that is not finite): a cone of PI about the placeholder axis
        else if (!(angle > 0)) {
            solarAxisVector(axis, world, L); // rule 1 (a NaN angle too)
            return;
        }

        double u[3] = {a[0], a[1], a[2]};
        const double nsLength = sqrt((double)Ns[0] * Ns[0] + (double)Ns[1] * Ns[1] + (double)Ns[2] * Ns[2]);
        if (nsLength > 0 && nsLength < (double)FLT_MAX) { // rule 2 otherwise: the axis
            const bool wholeSphere = costheta <= -1.0f + 1e-6f;
            if (!(wholeSphere && angle < kPi)) { // rule 3: the axis
                const double t[3] = {-Ns[0] / nsLength, -Ns[1] / nsLength, -Ns[2] / nsLength};
                if (angle >= kPi) { // rule 4
                    u[0] = t[0];
                    u[1] = t[1];
                    u[2] = t[2];
                }
                else { // rule 5
                    double cosAT = a[0] * t[0] + a[1] * t[1] + a[2] * t[2];
                    cosAT = cosAT > 1 ? 1 : (cosAT < -1 ? -1 : cosAT);
                    if (acos(cosAT) <= (double)angle) {
                        u[0] = t[0];
                        u[1] = t[1];
                        u[2] = t[2];
                    }
                    else {
                        double p[3] = {t[0] - cosAT * a[0], t[1] - cosAT * a[1], t[2] - cosAT * a[2]};
                        const double pLength = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
                        if (pLength >= 1e-9) { // else t = -a: no great circle, the axis
                            const double c = cos((double)angle), s = sin((double)angle);
                            for (int j = 0; j < 3; ++j)
                                u[j] = c * a[j] + s * (p[j] / pLength);
                        }
                    }
                }
            }
        }
        L[0] = (float)(u[0] * world.diagonal);
        L[1] = (float)(u[1] * world.diagonal);
        L[2] = (float)(u[2] * world.diagonal);
    }

    // What the end of a solar block saves for the receiver: normalize(-L). The interpreter's (SOLAREND_PRE) and the JIT's (jitSolarEnd) expressions are
    // different on purpose (double 1 / sqrt, no guard; float 1 / sqrtf behind a length test): each keeps its own, statement for statement (gotcha 26).
    inline void solarSaveInterpreter(const float *L, float *Lsave) {
        mulvf(Lsave, L, -1);
        normalizev(Lsave);
    }

    inline void solarSaveJit(const float *L, float *Ls) {
        Ls[0] = -L[0];
        Ls[1] = -L[1];
        Ls[2] = -L[2];
        const float lenSq = Ls[0] * Ls[0] + Ls[1] * Ls[1] + Ls[2] * Ls[2];
        if (lenSq > 0.f) {
            const float inv = 1.f / sqrtf(lenSq);
            Ls[0] *= inv;
            Ls[1] *= inv;
            Ls[2] *= inv;
        }
    }

} // namespace libshader

#endif
