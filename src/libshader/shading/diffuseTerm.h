/**
 * Project: openRender
 *
 * File: diffuseTerm.h
 *
 * Description:
 *   The per-point term of the three-argument diffuse(P, N, angle), shared by the
 *   interpreter (DIFFUSE2EXPR in shaderFunctions.h) and the LLVM JIT
 *   (CShadingContext::callDiffuseCone in shading.cpp), so that the two backends
 *   compute it in the same precision and with the same rule (GitHub #245).
 *
 *   The form is an openRender (Pixie) extension: RISpec 3.2 section 15.6 defines
 *   only diffuse(N). For each point and each light, with c = N . normalize(L):
 *   the light contributes (1 - __nondiffuse) * c * Cl when c > cos(angle) and
 *   c > 0, and nothing otherwise. The cone is tested with c itself, before
 *   __nondiffuse is applied, and no light ever subtracts, whatever the angle.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef LIBSHADER_DIFFUSE_TERM_H
#define LIBSHADER_DIFFUSE_TERM_H

#include <math.h>

#include "common/algebra.h"

namespace libshader {

    // cos of the point's cone angle, in the precision the interpreter has always used
    inline float diffuseConeCosine(float angle) {
        return (float)cos(angle);
    }

    // Adds one light's diffuse contribution at one point to R.
    //   N         the normal (not normalized here)
    //   L, Cl     the light's L and Cl at the point
    //   nd        the light's __nondiffuse at the point (0 for a light without one)
    //   cosAngle  diffuseConeCosine() of the point's angle
    inline void diffuseConeAccumulate(float *R, const float *N, const float *L, const float *Cl, float nd, float cosAngle) {
        vector Ltmp;
        normalizev(Ltmp, L);
        const float c = dotvv(N, Ltmp);
        if (c > cosAngle && c > 0) {
            const float coefficient = (1.0f - nd) * c;
            R[COMP_R] += coefficient * Cl[COMP_R];
            R[COMP_G] += coefficient * Cl[COMP_G];
            R[COMP_B] += coefficient * Cl[COMP_B];
        }
    }

} // namespace libshader

#endif
