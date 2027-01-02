/**
 * Project: openRender
 *
 * File: rslOps.cpp
 *
 * Description:
 *   Batch (instruction-outer) RSL opcode implementations.
 *   Single source of truth used by the LLVM JIT (.slo path).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "rslOps.h"
#include "activeContext.h"
#include "common/colorSpace.h"
#include "common/diagnostics.h"
#include "common/memory.h"
#include "dsoHandle.h"
#include "include/logging.hpp"
#include "noise.h"
#include "shading.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <unistd.h>

// Per-JIT-invocation grid counter — incremented at op_forend (once per grid).
// Reset never (monotonically increases across grids in a frame).
// Used to correlate op_spline_c log entries to the same grid.
static thread_local int g_jit_grid = -1;

// =========================================================================
// Internal helpers
// =========================================================================

// Index into an array with stride: for uniform (str=0) always returns index 0.
#define IDX(base, str, i) ((base) + (str) * (i))

// Active-vertex guard used in tag-checked loops.
#define ACTIVE(tags, i) (!(tags) || (tags)[i] == 0)

// =========================================================================
// Arithmetic — vector
// =========================================================================

void op_addvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] + IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(a, sa, i)[1] + IDX(b, sb, i)[1];
            IDX(dst, sd, i)
            [2] = IDX(a, sa, i)[2] + IDX(b, sb, i)[2];
        }
}
void op_subvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] - IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(a, sa, i)[1] - IDX(b, sb, i)[1];
            IDX(dst, sd, i)
            [2] = IDX(a, sa, i)[2] - IDX(b, sb, i)[2];
        }
}
void op_mulvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(a, sa, i)[1] * IDX(b, sb, i)[1];
            IDX(dst, sd, i)
            [2] = IDX(a, sa, i)[2] * IDX(b, sb, i)[2];
        }
}
void op_divvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] / IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(a, sa, i)[1] / IDX(b, sb, i)[1];
            IDX(dst, sd, i)
            [2] = IDX(a, sa, i)[2] / IDX(b, sb, i)[2];
        }
}
void op_negv(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = -IDX(a, sa, i)[0];
            IDX(dst, sd, i)
            [1] = -IDX(a, sa, i)[1];
            IDX(dst, sd, i)
            [2] = -IDX(a, sa, i)[2];
        }
}
void op_addvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float fi = IDX(f, sf, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0] + fi;
            IDX(dst, sd, i)
            [1] = IDX(v, sv, i)[1] + fi;
            IDX(dst, sd, i)
            [2] = IDX(v, sv, i)[2] + fi;
        }
}
void op_subvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float fi = IDX(f, sf, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0] - fi;
            IDX(dst, sd, i)
            [1] = IDX(v, sv, i)[1] - fi;
            IDX(dst, sd, i)
            [2] = IDX(v, sv, i)[2] - fi;
        }
}
void op_mulvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float fi = IDX(f, sf, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0] * fi;
            IDX(dst, sd, i)
            [1] = IDX(v, sv, i)[1] * fi;
            IDX(dst, sd, i)
            [2] = IDX(v, sv, i)[2] * fi;
        }
}
void op_divvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float fi = IDX(f, sf, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0] / fi;
            IDX(dst, sd, i)
            [1] = IDX(v, sv, i)[1] / fi;
            IDX(dst, sd, i)
            [2] = IDX(v, sv, i)[2] / fi;
        }
}

// =========================================================================
// Arithmetic — float
// =========================================================================

void op_addff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] + IDX(b, sb, i)[0];
}
void op_subff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] - IDX(b, sb, i)[0];
}
void op_mulff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * IDX(b, sb, i)[0];
}
void op_divff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] / IDX(b, sb, i)[0];
}
void op_negf(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = -IDX(a, sa, i)[0];
}

// =========================================================================
// Float comparisons
// =========================================================================

void op_flt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] < IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}
void op_fle(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] <= IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}
void op_fgt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] > IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}
void op_fge(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] >= IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}
void op_feq(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] == IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}
void op_fne(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] != IDX(b, sb, i)[0] ? 1.0f : 0.0f;
}

// =========================================================================
// Vector comparisons
// =========================================================================

void op_veql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] == bi[0] && ai[1] == bi[1] && ai[2] == bi[2]) ? 1.0f : 0.0f;
        }
}
void op_vneql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] != bi[0] || ai[1] != bi[1] || ai[2] != bi[2]) ? 1.0f : 0.0f;
        }
}
void op_meql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            float same = 1.0f;
            for (int k = 0; k < 16; ++k)
                if (!(ai[k] == bi[k]))
                    same = 0;
            IDX(dst, sd, i)
            [0] = same;
        }
}
void op_velt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] <= bi[0] && ai[1] <= bi[1] && ai[2] <= bi[2]) ? 1.0f : 0.0f;
        }
}
void op_vlt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] < bi[0] && ai[1] < bi[1] && ai[2] < bi[2]) ? 1.0f : 0.0f;
        }
}
void op_vegt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] >= bi[0] && ai[1] >= bi[1] && ai[2] >= bi[2]) ? 1.0f : 0.0f;
        }
}
void op_vgt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            IDX(dst, sd, i)
            [0] = (ai[0] > bi[0] && ai[1] > bi[1] && ai[2] > bi[2]) ? 1.0f : 0.0f;
        }
}

// =========================================================================
// Logical negation
// =========================================================================

// Mirrors the interpreter's NOTEXPR exactly: *res = (float)~((int)(*op));
void op_not(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (float)(~((int)IDX(a, sa, i)[0]));
}

// =========================================================================
// Math — scalar float
// =========================================================================

void op_sqrt(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = sqrtf(IDX(a, sa, i)[0]);
}
void op_inversesqrt(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float v = IDX(a, sa, i)[0];
            IDX(dst, sd, i)
            [0] = (v > 0) ? 1.0f / sqrtf(v) : 0.0f;
        }
}
void op_abs(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = fabsf(IDX(a, sa, i)[0]);
}
void op_sign(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float v = IDX(a, sa, i)[0];
            IDX(dst, sd, i)
            [0] = (v > 0.0f) ? 1.0f : (v < 0.0f) ? -1.0f
                                                 : 0.0f;
        }
}
void op_floor(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = floorf(IDX(a, sa, i)[0]);
}
void op_ceil(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = ceilf(IDX(a, sa, i)[0]);
}

void op_degrees(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    constexpr float kRadToDeg = 180.f / 3.14159265358979323846f;
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * kRadToDeg;
}

void op_round(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = roundf(IDX(a, sa, i)[0]);
}
void op_exp(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = expf(IDX(a, sa, i)[0]);
}
// The interpreter's log(x) (scriptFunctions.h): an argument at or below C_EPSILON is clamped to it, so log(0) and the
// log of a negative number are log(C_EPSILON), not 0 (GitHub #229).
void op_log(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float v = IDX(a, sa, i)[0];
            IDX(dst, sd, i)
            [0] = (float)log((v) > C_EPSILON ? (v) : C_EPSILON);
        }
}
void op_sin(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = sinf(IDX(a, sa, i)[0]);
}
void op_cos(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = cosf(IDX(a, sa, i)[0]);
}
void op_tan(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = tanf(IDX(a, sa, i)[0]);
}
void op_asin(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = asinf(IDX(a, sa, i)[0]);
}
void op_acos(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = acosf(IDX(a, sa, i)[0]);
}
void op_atan(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = atanf(IDX(a, sa, i)[0]);
}
void op_atan2(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = atan2f(IDX(a, sa, i)[0], IDX(b, sb, i)[0]);
}
// log(x, base): the interpreter's LOG2EXP (scriptFunctions.h), unclamped, in double (GitHub #229).
void op_log2(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (float)(log((double)IDX(a, sa, i)[0]) / log((double)IDX(b, sb, i)[0]));
}
void op_pow(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = powf(IDX(a, sa, i)[0], IDX(b, sb, i)[0]);
}
void op_mod(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = fmodf(IDX(a, sa, i)[0], IDX(b, sb, i)[0]);
}

void op_clampf(float *dst, int sd, const float *v, int sv, const float *lo, int sl, const float *hi, int sh, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float val = IDX(v, sv, i)[0], vlo = IDX(lo, sl, i)[0], vhi = IDX(hi, sh, i)[0];
            IDX(dst, sd, i)
            [0] = val < vlo ? vlo : (val > vhi ? vhi : val);
        }
}
void op_mixf(float *dst, int sd, const float *a, int sa, const float *b, int sb, const float *t, int st, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float ti = IDX(t, st, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * (1.0f - ti) + IDX(b, sb, i)[0] * ti;
        }
}

// =========================================================================
// Math — vector
// =========================================================================

void op_normalize(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float x = IDX(a, sa, i)[0], y = IDX(a, sa, i)[1], z = IDX(a, sa, i)[2];
            float len2 = x * x + y * y + z * z;
            float inv = (len2 > 1e-16f) ? 1.0f / sqrtf(len2) : 0.0f;
            IDX(dst, sd, i)
            [0] = x * inv;
            IDX(dst, sd, i)
            [1] = y * inv;
            IDX(dst, sd, i)
            [2] = z * inv;
        }
}
void op_length(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float x = IDX(a, sa, i)[0], y = IDX(a, sa, i)[1], z = IDX(a, sa, i)[2];
            IDX(dst, sd, i)
            [0] = sqrtf(x * x + y * y + z * z);
        }
}
void op_dot(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * IDX(b, sb, i)[0] + IDX(a, sa, i)[1] * IDX(b, sb, i)[1] + IDX(a, sa, i)[2] * IDX(b, sb, i)[2];
}
void op_cross(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float ax = IDX(a, sa, i)[0], ay = IDX(a, sa, i)[1], az = IDX(a, sa, i)[2];
            float bx = IDX(b, sb, i)[0], by = IDX(b, sb, i)[1], bz = IDX(b, sb, i)[2];
            IDX(dst, sd, i)
            [0] = ay * bz - az * by;
            IDX(dst, sd, i)
            [1] = az * bx - ax * bz;
            IDX(dst, sd, i)
            [2] = ax * by - ay * bx;
        }
}

void op_determinant(float *dst, int sd, const float *m, int sm, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = determinantm(IDX(m, sm, i));
}

void op_distance(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *pa = IDX(a, sa, i);
            const float *pb = IDX(b, sb, i);
            const float dx = pa[0] - pb[0], dy = pa[1] - pb[1], dz = pa[2] - pb[2];
            IDX(dst, sd, i)
            [0] = sqrtf(dx * dx + dy * dy + dz * dz);
        }
}

void op_ptlined(float *dst, int sd, const float *pt, int sPt,
                const float *lineA, int sA, const float *lineB, int sB,
                int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *P = IDX(pt, sPt, i);
            const float *A = IDX(lineA, sA, i);
            const float *B = IDX(lineB, sB, i);

            const float ab[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]};
            const float ap[3] = {P[0] - A[0], P[1] - A[1], P[2] - A[2]};
            const float dot1 = ab[0] * ap[0] + ab[1] * ap[1] + ab[2] * ap[2];

            float l;
            if (dot1 <= 0.0f) {
                l = sqrtf(ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2]);
            }
            else {
                const float pa[3] = {A[0] - P[0], A[1] - P[1], A[2] - P[2]};
                const float bp[3] = {B[0] - P[0], B[1] - P[1], B[2] - P[2]};
                const float dot2 = bp[0] * pa[0] + bp[1] * pa[1] + bp[2] * pa[2];
                if (dot2 <= 0.0f) {
                    l = sqrtf(bp[0] * bp[0] + bp[1] * bp[1] + bp[2] * bp[2]);
                }
                else {
                    const float ap2[3] = {A[0] - P[0], A[1] - P[1], A[2] - P[2]};
                    const float ba[3] = {A[0] - B[0], A[1] - B[1], A[2] - B[2]};
                    const float cr[3] = {
                        ap2[1] * ba[2] - ap2[2] * ba[1],
                        ap2[2] * ba[0] - ap2[0] * ba[2],
                        ap2[0] * ba[1] - ap2[1] * ba[0]};
                    l = sqrtf(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]) /
                        sqrtf(ap2[0] * ap2[0] + ap2[1] * ap2[1] + ap2[2] * ap2[2]);
                }
            }
            IDX(dst, sd, i)
            [0] = l;
        }
}

void op_clampv(float *dst, int sd, const float *v, int sv, const float *lo, int sl, const float *hi, int sh, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            for (int k = 0; k < 3; k++) {
                float val = IDX(v, sv, i)[k], vlo = IDX(lo, sl, i)[k], vhi = IDX(hi, sh, i)[k];
                IDX(dst, sd, i)
                [k] = val < vlo ? vlo : (val > vhi ? vhi : val);
            }
}
void op_mixv(float *dst, int sd, const float *a, int sa, const float *b, int sb, const float *t, int st, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float ti = IDX(t, st, i)[0];
            for (int k = 0; k < 3; k++)
                IDX(dst, sd, i)
                [k] = IDX(a, sa, i)[k] * (1.0f - ti) + IDX(b, sb, i)[k] * ti;
        }
}

// =========================================================================
// Component access
// =========================================================================

void op_xcomp(float *dst, int sd, const float *v, int sv, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0];
}
void op_ycomp(float *dst, int sd, const float *v, int sv, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[1];
}
void op_zcomp(float *dst, int sd, const float *v, int sv, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[2];
}
void op_setxcomp(float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(v, sv, i)
            [0] = IDX(f, sf, i)[0];
}
void op_setycomp(float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(v, sv, i)
            [1] = IDX(f, sf, i)[0];
}
void op_setzcomp(float *v, int sv, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(v, sv, i)
            [2] = IDX(f, sf, i)[0];
}

// =========================================================================
// Construction
// =========================================================================

void op_vfromf(float *dst, int sd, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float v = IDX(f, sf, i)[0];
            IDX(dst, sd, i)
            [0] = IDX(dst, sd, i)[1] = IDX(dst, sd, i)[2] = v;
        }
}
void op_vfromvff(float *dst, int sd, const float *v, int sv, const float *f1, int s1, const float *f2, int s2, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(v, sv, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(f1, s1, i)[0];
            IDX(dst, sd, i)
            [2] = IDX(f2, s2, i)[0];
        }
}
void op_vfromfff(float *dst, int sd, const float *f0, int s0, const float *f1, int s1, const float *f2, int s2, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(f0, s0, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(f1, s1, i)[0];
            IDX(dst, sd, i)
            [2] = IDX(f2, s2, i)[0];
        }
}

// =========================================================================
// Move / copy
// =========================================================================

void op_moveff(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(src, ss, i)[0];
}
void op_movevv(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            IDX(dst, sd, i)
            [0] = IDX(src, ss, i)[0];
            IDX(dst, sd, i)
            [1] = IDX(src, ss, i)[1];
            IDX(dst, sd, i)
            [2] = IDX(src, ss, i)[2];
        }
}

// Mirrors Movess (SUNARYEXPR): scriptOpcodes.h:726 declares Movess's operands
// via OPERANDS2EXPR_PRE(char **, char **), and SUNARYEXPR expands to
// `*res = *op;` — a genuine 8-byte pointer copy, same shape as op_seql/
// op_sneql's char** operands, not a float copy.
void op_movess(char **dst, int sd, const char *const *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = const_cast<char *>(IDX(src, ss, i)[0]);
}

void op_vufloat(float *dst, float val) {
    dst[0] = val;
}
void op_vuvector(float *dst, const float *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

// =========================================================================
// smoothstep
// =========================================================================

void rsl_smoothstep(float *dst, int sd, const float *e0, int s0, const float *e1, int s1, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float a = IDX(e0, s0, i)[0], b = IDX(e1, s1, i)[0], v = IDX(x, sx, i)[0];
            float t = (b - a > 1e-20f) ? (v - a) / (b - a) : 0.0f;
            if (t < 0.0f)
                t = 0.0f;
            else if (t > 1.0f)
                t = 1.0f;
            IDX(dst, sd, i)
            [0] = t * t * (3.0f - 2.0f * t);
        }
}

// =========================================================================
// Geometry
// =========================================================================

void op_faceforward(float *dst, int sd, const float *n_in, int sn, const float *i_in, int si, const float *ng, int sng, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            // dot(N, Ng) and dot(I, Ng) — if (N·Ng) > 0 and (I·Ng) > 0, flip N
            float dotNNg = 0.0f, dotINg = 0.0f;
            for (int k = 0; k < 3; k++) {
                dotNNg += IDX(n_in, sn, i)[k] * IDX(ng, sng, i)[k];
                dotINg += IDX(i_in, si, i)[k] * IDX(ng, sng, i)[k];
            }
            float sign = 1.0f;
            if (dotNNg > 0.0f)
                sign = (dotINg > 0.0f) ? -1.0f : 1.0f;
            else
                sign = (dotINg > 0.0f) ? 1.0f : -1.0f;
            for (int k = 0; k < 3; k++)
                IDX(dst, sd, i)
                [k] = IDX(n_in, sn, i)[k] * sign;
        }
}

// =========================================================================
// Conditional tag management — exact interpreter semantics (IF2EXPR)
// =========================================================================

void op_if_update(const float *cond, int scond, int *tags, int n, int *numActive, int *numPassive) {
    for (int i = 0; i < n; i++) {
        if (tags[i] > 0) {
            tags[i]++;
        }
        else {
            if (cond ? IDX(cond, scond, i)[0] != 0.0f : false) {
                tags[i] = 0; // condition true → stay active
            }
            else {
                tags[i] = 1; // condition false → inactive
                if (numActive)
                    (*numActive)--;
                if (numPassive)
                    (*numPassive)++;
            }
        }
    }
}

void op_else_update(int *tags, int n, int *numActive, int *numPassive) {
    for (int i = 0; i < n; i++) {
        if (tags[i] <= 1) {
            if (tags[i] == 1) {
                tags[i] = 0;
                if (numActive)
                    (*numActive)++;
                if (numPassive)
                    (*numPassive)--;
            }
            else {
                tags[i] = 1;
                if (numActive)
                    (*numActive)--;
                if (numPassive)
                    (*numPassive)++;
            }
        }
    }
}

void op_endif_update(int *tags, int n, int *numActive, int *numPassive) {
    for (int i = 0; i < n; i++) {
        if (tags[i] > 0) {
            tags[i]--;
            if (tags[i] == 0) {
                if (numActive)
                    (*numActive)++;
                if (numPassive)
                    (*numPassive)--;
            }
        }
    }
    if (n > 0)
        log_debug("[JIT-endif] grid={} tags[0]={} numActive={}", g_jit_grid,
                  tags ? tags[0] : -999, numActive ? *numActive : -999);
}

// =========================================================================
// Lighting — batch wrappers (same functions the interpreter uses)
// =========================================================================

void op_ambient_batch(float *result, int n [[maybe_unused]], const int *tags) {
    (void)tags; // callAmbient handles tags internally through ss->tags
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->callAmbient(result);
}

// sn: the normal's stride in floats (0 for a uniform normal), so a uniform operand is not read past its end (GitHub #245).
void op_diffuse_batch(float *result, int sr, const float *Nf, int sn, int n, const int *tags) {
    (void)sr;
    (void)n;
    (void)tags;
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->callDiffuse(result, Nf, sn);
}

// diffuse(P, N, angle): sp, sn, sa are the operands' strides in floats (0 for a uniform operand) (GitHub #245).
void op_diffuse_cone_batch(float *result, const float *P, int sp, const float *N, int sn, const float *angle, int sa, int n, const int *tags) {
    (void)n;
    (void)tags;
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->callDiffuseCone(result, P, sp, N, sn, angle, sa);
}

// sn, sv, sr: the operands' strides in floats (0 for a uniform operand), so a
// varying roughness is read per point, as the interpreter does (GitHub #111).
void op_specular_batch(float *result, const float *Nf, int sn, const float *V, int sv, const float *roughness, int sr, int n, const int *tags) {
    (void)n;
    (void)tags;
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->callSpecular(result, Nf, sn, V, sv, roughness, sr);
}

// sn, sv, ss: the operands' strides in floats (0 for a uniform operand), so a
// varying size is read per point, as the interpreter does (GitHub #113).
void op_phong_batch_v2(float *result, const float *Nf, int sn, const float *V, int sv, const float *size, int ss, int n, const int *tags) {
    (void)n;
    (void)tags;
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->callPhong(result, Nf, sn, V, sv, size, ss);
}

// What a .slo compiled before GitHub #113 calls: Nf and V varying, size read at
// the first point only (a null size is 10). Kept so that such a .slo still
// loads and runs until it is recompiled.
void op_phong_batch(float *result, const float *Nf, const float *V, const float *size, int n, const int *tags) {
    static const float kDefaultSize = 10.0f;
    op_phong_batch_v2(result, Nf, 3, V, 3, size ? size : &kDefaultSize, 0, n, tags);
}

// =========================================================================
// random() / urandom() -- (mirrors RANDOMFEXP/RANDOMVEXP in scriptFunctions.h:
// the same CShadingContext::drawRandom() call per vertex, same x/y/z draw order,
// same DEFFUNC numVertices loop bound). The values come from the sampler's
// sub-stream of (point, shader, call site, occurrence) -- the same in both backends.
// =========================================================================

void op_random_f_v2(float *dst, int sd, int n, const int *tags, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    uint32_t *counts = ctx->drawCounters(callSite);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            ctx->drawRandom(i, counts, callSite, IDX(dst, sd, i), 1);
}

void op_random_v_v2(float *dst, int sd, int n, const int *tags, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    uint32_t *counts = ctx->drawCounters(callSite);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            ctx->drawRandom(i, counts, callSite, IDX(dst, sd, i), 3);
}

// =========================================================================
// pnoise() -- 4 argument shapes x 2 result kinds, each a thin per-vertex
// loop over the matching pnoiseFloat/pnoiseVector overload (byte-faithful
// to PNOISE1D1EXPR/PNOISE1D2EXPR/PNOISE1D3EXPR/PNOISE1D4EXPR and their
// PNOISE3D* vector siblings, shaderFunctions.h).
// =========================================================================

void op_pnoise_1d_f(float *dst, int sd, const float *x, int sx, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = pnoiseFloat(IDX(x, sx, i)[0], IDX(p, sp, i)[0]);
}

void op_pnoise_1d_v(float *dst, int sd, const float *x, int sx, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            pnoiseVector(IDX(dst, sd, i), IDX(x, sx, i)[0], IDX(p, sp, i)[0]);
}

void op_pnoise_2d_f(float *dst, int sd, const float *x, int sx, const float *px, int spx,
                    const float *y, int sy, const float *py, int spy, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = pnoiseFloat(IDX(x, sx, i)[0], IDX(px, spx, i)[0], IDX(y, sy, i)[0], IDX(py, spy, i)[0]);
}

void op_pnoise_2d_v(float *dst, int sd, const float *x, int sx, const float *px, int spx,
                    const float *y, int sy, const float *py, int spy, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            pnoiseVector(IDX(dst, sd, i), IDX(x, sx, i)[0], IDX(px, spx, i)[0], IDX(y, sy, i)[0], IDX(py, spy, i)[0]);
}

void op_pnoise_3d_f(float *dst, int sd, const float *P, int sP, const float *pp, int spp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = pnoiseFloat(IDX(P, sP, i), IDX(pp, spp, i));
}

void op_pnoise_3d_v(float *dst, int sd, const float *P, int sP, const float *pp, int spp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            pnoiseVector(IDX(dst, sd, i), IDX(P, sP, i), IDX(pp, spp, i));
}

void op_pnoise_4d_f(float *dst, int sd, const float *P, int sP, const float *t, int st,
                    const float *pp, int spp, const float *pt, int spt, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = pnoiseFloat(IDX(P, sP, i), IDX(t, st, i)[0], IDX(pp, spp, i), IDX(pt, spt, i)[0]);
}

void op_pnoise_4d_v(float *dst, int sd, const float *P, int sP, const float *t, int st,
                    const float *pp, int spp, const float *pt, int spt, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            pnoiseVector(IDX(dst, sd, i), IDX(P, sP, i), IDX(t, st, i)[0], IDX(pp, spp, i), IDX(pt, spt, i)[0]);
}

// =========================================================================
// Shader attribute query
// =========================================================================

// No longer emitted (GitHub #115: op_lightsource_param). Kept as it was for a .slo compiled before that fix, which binds to this symbol.
void op_lightsource_f(float *result, int sr, const char *attrName, float *outParam, int so, int n, const int *tags) {
    (void)n;
    (void)tags;
    // The destination holds 64 bytes, so a vector or matrix parameter would overrun a single float (#115); the scratch holds the
    // largest value and the first float is what the JIT has always used
    float scratch[16] = {0.0f};
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        CShadingState *ss = ctx->currentShadingState;
        if (ss && ss->currentLightInstance) {
            // The last light that ran, floats only, no variable (spec 026, Q2): asked through the services, which write the
            // parameter's default into the scratch. The Light source's exact type rule (Float: one float, GitHub #115) refuses any
            // other parameter before anything is written, so the scratch is never overrun; no size is stated, because since services
            // 2.10.2 (GitHub #505) a Light request with a size is an array destination: the result stays 0, with one warning
            CRendererServices *svc = ctx->getServices();
            if (svc != nullptr) {
                const openrender::shading::MessageAnswer answer =
                    svc->getMessage(openrender::shading::MessageRequest{openrender::shading::MessageSource::Light, ctx->objectHandle(),
                                                                         CShadingContext::shaderHandle(ss->currentLightInstance), attrName,
                                                                         openrender::shading::QueryType::Float, scratch, false, 0});
                if (answer.status == openrender::shading::EQueryStatus::TypeMismatch) {
                    static std::atomic<bool> s_warnedOversized{false};
                    if (!s_warnedOversized.exchange(true))
                        warning(CODE_BADTOKEN, "lightsource(\"%s\"): the parameter holds more than %d bytes, more than the JIT's lightsource() can take; the query is refused and its result is 0\n",
                                attrName, (int)sizeof(scratch));
                }
            }
        }
    }
    const float value = scratch[0];
    if (result)
        IDX(result, sr, 0)
        [0] = value;
    if (outParam)
        IDX(outParam, so, 0)
        [0] = value;
}

// =========================================================================
// Coordinate transforms
// =========================================================================

// Thread-local xform supplied by CRendererContext::init() before jitInitEntry
// so that op_pfrom/op_ptransform can resolve "shader" space at bind time,
// before any render thread sets libshader::activeContext().
static thread_local const float *s_jit_init_from = nullptr;
static thread_local const float *s_jit_init_to = nullptr;

void jitSetInitXform(const float *fromMat, const float *toMat) {
    s_jit_init_from = fromMat;
    s_jit_init_to = toMat;
}

// GitHub #123: every other named space at bind time. The renderer core installs
// a resolver around jitInitEntry (CRendererContext::init()) that answers with the
// same lookup the interpreter's init section uses, so a parameter default such as
// point "world" (...) is converted to the current space by both backends. Shading
// never names the renderer: the pointer is set from the core side only.
static thread_local TJitInitCoordinateResolver s_jit_init_resolver = nullptr;

void jitSetInitCoordinateResolver(TJitInitCoordinateResolver resolver) {
    s_jit_init_resolver = resolver;
}

// GitHub #192: what the string ops need at bind time, where there is no shading context
static thread_local const TJitInitBinding *s_jit_init_binding = nullptr;

void jitSetInitBinding(const TJitInitBinding *binding) {
    s_jit_init_binding = binding;
}

// A bind-time init answers a string op that has no meaning outside shading with "" in every point (GitHub #192)
static void setInitString(char **dst, int sd, const char *value, int n, const int *tags) {
    for (int i = 0; i < n; ++i)
        if (!tags || !tags[i])
            dst[sd * i] = (char *)value;
}

// A cursor, when given, is filled from the renderer's answer so the op can read the system at each vertex's shutter fraction (GitHub #278); the
// bind-time init branch (no active context) never fills it
static bool getFromMatrix(const char *space, const float *&fromMat, CSpaceCursor *cur = nullptr) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx) {
        if (s_jit_init_from && space && strcmp(space, "shader") == 0) {
            fromMat = s_jit_init_from;
            return true;
        }
        const float *to = nullptr;
        if (s_jit_init_resolver && space && s_jit_init_resolver(space, fromMat, to))
            return fromMat != nullptr;
        fromMat = nullptr;
        return false;
    }
    const float *to = nullptr;
    ECoordinateSystem dummy;
    ctx->jitFindCoordinateSystem(space, fromMat, to, dummy, cur);
    return fromMat != nullptr;
}
static bool getToMatrix(const char *space, const float *&toMat, CSpaceCursor *cur = nullptr) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx) {
        if (s_jit_init_to && space && strcmp(space, "shader") == 0) {
            toMat = s_jit_init_to;
            return true;
        }
        const float *from = nullptr;
        if (s_jit_init_resolver && space && s_jit_init_resolver(space, from, toMat))
            return toMat != nullptr;
        toMat = nullptr;
        return false;
    }
    const float *from = nullptr;
    ECoordinateSystem dummy;
    ctx->jitFindCoordinateSystem(space, from, toMat, dummy, cur);
    return toMat != nullptr;
}

void op_pfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        if (n > 0 && ACTIVE(tags, 0)) {
            const float *p0 = IDX(src, ss, 0);
            log_debug("[JIT-pfrom] space='{}' identity in[0]=({:.4f},{:.4f},{:.4f})", space ? space : "null", p0[0], p0[1], p0[2]);
        }
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = IDX(src, ss, i)[0];
                IDX(dst, sd, i)
                [1] = IDX(src, ss, i)[1];
                IDX(dst, sd, i)
                [2] = IDX(src, ss, i)[2];
            }
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i)) {
            const float *p = IDX(src, ss, i);
            float *r = IDX(dst, sd, i);
            if (i == 0)
                log_debug("[JIT-pfrom] space='{}' in[0]=({:.4f},{:.4f},{:.4f})", space, p[0], p[1], p[2]);
            // Homogeneous point transform by column-major 4×4 matrix
            float pw = from[3] * p[0] + from[7] * p[1] + from[11] * p[2] + from[15];
            float inv = (fabsf(pw) > 1e-20f) ? 1.0f / pw : 1.0f;
            r[0] = (from[0] * p[0] + from[4] * p[1] + from[8] * p[2] + from[12]) * inv;
            r[1] = (from[1] * p[0] + from[5] * p[1] + from[9] * p[2] + from[13]) * inv;
            r[2] = (from[2] * p[0] + from[6] * p[1] + from[10] * p[2] + from[14]) * inv;
            if (i == 0)
                log_debug("[JIT-pfrom] space='{}' out[0]=({:.4f},{:.4f},{:.4f})", space, r[0], r[1], r[2]);
        }
    }
}

// op_ptransform: RSL transform("space", P) — current→named (uses "to" matrix).
void op_ptransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *to = nullptr;
    if (!space || !getToMatrix(space, to, &cur)) {
        if (n > 0 && ACTIVE(tags, 0)) {
            const float *p0 = IDX(src, ss, 0);
            log_debug("[JIT-ptransform] space='{}' identity in[0]=({:.4f},{:.4f},{:.4f})", space ? space : "null", p0[0], p0[1], p0[2]);
        }
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = IDX(src, ss, i)[0];
                IDX(dst, sd, i)
                [1] = IDX(src, ss, i)[1];
                IDX(dst, sd, i)
                [2] = IDX(src, ss, i)[2];
            }
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            to = cur.to(i);
        if (ACTIVE(tags, i)) {
            const float *p = IDX(src, ss, i);
            float *r = IDX(dst, sd, i);
            if (i == 0)
                log_debug("[JIT-ptransform] space='{}' in[0]=({:.4f},{:.4f},{:.4f})", space, p[0], p[1], p[2]);
            float pw = to[3] * p[0] + to[7] * p[1] + to[11] * p[2] + to[15];
            float inv = (fabsf(pw) > 1e-20f) ? 1.0f / pw : 1.0f;
            r[0] = (to[0] * p[0] + to[4] * p[1] + to[8] * p[2] + to[12]) * inv;
            r[1] = (to[1] * p[0] + to[5] * p[1] + to[9] * p[2] + to[13]) * inv;
            r[2] = (to[2] * p[0] + to[6] * p[1] + to[10] * p[2] + to[14]) * inv;
            if (i == 0)
                log_debug("[JIT-ptransform] space='{}' out[0]=({:.4f},{:.4f},{:.4f})", space, r[0], r[1], r[2]);
        }
    }
}

// op_vfrom: the vector "space" (...) constructor, named -> current (uses the "from"
// matrix, no translation): the interpreter's VFROMEXPR, mulmv(res, from, op).
// GitHub #124: the emitter used to lower vfrom to op_vtransform, which goes the
// other way (current -> named).
void op_vfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = IDX(src, ss, i)[0];
                IDX(dst, sd, i)
                [1] = IDX(src, ss, i)[1];
                IDX(dst, sd, i)
                [2] = IDX(src, ss, i)[2];
            }
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i))
            mulmv(IDX(dst, sd, i), from, IDX(src, ss, i));
    }
}

// op_vtransform: RSL vtransform("space", V) — current→named (uses "to" matrix, no translation).
void op_vtransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *to = nullptr;
    if (!space || !getToMatrix(space, to, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = IDX(src, ss, i)[0];
                IDX(dst, sd, i)
                [1] = IDX(src, ss, i)[1];
                IDX(dst, sd, i)
                [2] = IDX(src, ss, i)[2];
            }
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            to = cur.to(i);
        if (ACTIVE(tags, i)) {
            const float *p = IDX(src, ss, i);
            float *r = IDX(dst, sd, i);
            r[0] = to[0] * p[0] + to[4] * p[1] + to[8] * p[2];
            r[1] = to[1] * p[0] + to[5] * p[1] + to[9] * p[2];
            r[2] = to[2] * p[0] + to[6] * p[1] + to[10] * p[2];
        }
    }
}

// op_ntransform: RSL ntransform("space", N) — normal transform = from^T * N (mulmn semantics).
void op_ntransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = IDX(src, ss, i)[0];
                IDX(dst, sd, i)
                [1] = IDX(src, ss, i)[1];
                IDX(dst, sd, i)
                [2] = IDX(src, ss, i)[2];
            }
        return;
    }
    // Normals transform as from^T (= mulmn(res, from, p) in mathSpec.h)
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i)) {
            const float *p = IDX(src, ss, i);
            float *r = IDX(dst, sd, i);
            r[0] = from[0] * p[0] + from[1] * p[1] + from[2] * p[2];
            r[1] = from[4] * p[0] + from[5] * p[1] + from[6] * p[2];
            r[2] = from[8] * p[0] + from[9] * p[1] + from[10] * p[2];
        }
    }
}

// GitHub #10: matrix-argument overload transform(M, P) "p=mp" -- mirrors
// TRANSFORM3EXPR exactly: mulmp(res, op1, op2). No space lookup at all.
void op_ptransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            mulmp(IDX(dst, sd, i), IDX(m, sm, i), IDX(src, ss, i));
}

// vtransform(M, V) "v=mv" -- mirrors VTRANSFORM3EXPR: mulmv(res, op1, op2).
void op_vtransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            mulmv(IDX(dst, sd, i), IDX(m, sm, i), IDX(src, ss, i));
}

// ntransform(M, N) "n=mn" -- mirrors NTRANSFORM3EXPR: invertm(mtmp, op1);
// mulmn(res, mtmp, op2). Normals transform by the inverse-transpose.
void op_ntransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix inv;
            invertm(inv, IDX(m, sm, i));
            mulmn(IDX(dst, sd, i), inv, IDX(src, ss, i));
        }
}

// GitHub #10: two-space overload transform(fromSpace, toSpace, P) "p=SSp" --
// mirrors TRANSFORM2EXPR: vtmp = from1*op3 (space1->current); res = to2*vtmp
// (current->space2). Unresolved space(s) fall back to identity passthrough,
// matching the single-space overloads' established convention.
void op_ptransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur1, cur2;
    const float *from1 = nullptr, *to2 = nullptr;
    if (!space1 || !getFromMatrix(space1, from1, &cur1) || !space2 || !getToMatrix(space2, to2, &cur2)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur1.moving)
            from1 = cur1.from(i);
        if (cur2.moving)
            to2 = cur2.to(i);
        if (ACTIVE(tags, i)) {
            vector vtmp;
            mulmp(vtmp, from1, IDX(src, ss, i));
            mulmp(IDX(dst, sd, i), to2, vtmp);
        }
    }
}

// vtransform(fromSpace, toSpace, V) "v=SSv" -- mirrors VTRANSFORM2EXPR (same
// shape as above with mulmv).
void op_vtransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur1, cur2;
    const float *from1 = nullptr, *to2 = nullptr;
    if (!space1 || !getFromMatrix(space1, from1, &cur1) || !space2 || !getToMatrix(space2, to2, &cur2)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur1.moving)
            from1 = cur1.from(i);
        if (cur2.moving)
            to2 = cur2.to(i);
        if (ACTIVE(tags, i)) {
            vector vtmp;
            mulmv(vtmp, from1, IDX(src, ss, i));
            mulmv(IDX(dst, sd, i), to2, vtmp);
        }
    }
}

// ntransform(fromSpace, toSpace, N) "n=SSn" -- mirrors NTRANSFORM2EXPR:
// vtmp = to1*op3; res = from2*vtmp (to/from roles swapped vs the point form,
// matching normals' inverse-transpose convention).
void op_ntransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur1, cur2;
    const float *to1 = nullptr, *from2 = nullptr;
    if (!space1 || !getToMatrix(space1, to1, &cur1) || !space2 || !getFromMatrix(space2, from2, &cur2)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur1.moving)
            to1 = cur1.to(i);
        if (cur2.moving)
            from2 = cur2.from(i);
        if (ACTIVE(tags, i)) {
            vector vtmp;
            mulmn(vtmp, to1, IDX(src, ss, i));
            mulmn(IDX(dst, sd, i), from2, vtmp);
        }
    }
}

// GitHub #10: space+matrix overload transform(space, M, P) "p=Smp" --
// mirrors TRANSFORM4EXPR: vtmp = from*op3 (space->current); res = op2*vtmp
// (apply the given matrix directly to the current-space point).
void op_ptransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i)) {
            vector vtmp;
            mulmp(vtmp, from, IDX(src, ss, i));
            mulmp(IDX(dst, sd, i), IDX(m, sm, i), vtmp);
        }
    }
}

// vtransform(space, M, V) "v=Smv" -- mirrors VTRANSFORM4EXPR (same shape
// with mulmv).
void op_vtransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i)) {
            vector vtmp;
            mulmv(vtmp, from, IDX(src, ss, i));
            mulmv(IDX(dst, sd, i), IDX(m, sm, i), vtmp);
        }
    }
}

// ntransform(space, M, N) "n=Smn" -- mirrors NTRANSFORM4EXPR: invertm(mtmp,
// op2); vtmp = to*op3; res = mtmp*vtmp (normals: invert the given matrix,
// use "to" not "from" for the space leg, matching the inverse-transpose
// convention).
void op_ntransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *to = nullptr;
    if (!space || !getToMatrix(space, to, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                movvv(IDX(dst, sd, i), IDX(src, ss, i));
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            to = cur.to(i);
        if (ACTIVE(tags, i)) {
            matrix inv;
            invertm(inv, IDX(m, sm, i));
            vector vtmp;
            mulmn(vtmp, to, IDX(src, ss, i));
            mulmn(IDX(dst, sd, i), inv, vtmp);
        }
    }
}

// Resolves the ECoordinateSystem for a named color space (hsv/hsl/xyz/...),
// same lookup findCoordinateSystem() uses for point spaces — colorspace names
// and point-space names share one name trie and one ECoordinateSystem enum.
// Falls back to COLOR_RGB (identity in convertColorFrom/To) when unresolved.
static void getColorCoordinateSystem(const char *space, ECoordinateSystem &cSystem) {
    cSystem = COLOR_RGB;
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx || !space)
        return;
    const float *from = nullptr, *to = nullptr;
    ctx->jitFindCoordinateSystem(space, from, to, cSystem);
}

// op_cfrom: RSL color "space" (...) constructor — mirrors CFROMEXPR, delegates
// to the interpreter's own convertColorFrom() (src/common/colorSpace.cpp).
void op_cfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    ECoordinateSystem cSystem;
    getColorCoordinateSystem(space, cSystem);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            convertColorFrom(IDX(dst, sd, i), IDX(src, ss, i), cSystem);
        }
}

// op_ctransform: RSL ctransform("space", c) — mirrors CTRANSFORMEXPR, delegates
// to convertColorTo(). Distinct math from op_pfrom's point-matrix transform.
void op_ctransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    ECoordinateSystem cSystem;
    getColorCoordinateSystem(space, cSystem);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            convertColorTo(IDX(dst, sd, i), IDX(src, ss, i), cSystem);
        }
}

// op_ctransform_ss: RSL ctransform("from", "to", c) "c=SSc" -- mirrors CTRANSFORMSEXPR (shaderFunctions.h): the
// colour is converted from the first space to rgb, then from rgb to the second (spec 026, D8). The lookups go
// through the same jitFindCoordinateSystem() path as the one-space ctransform, from first, then to.
void op_ctransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags) {
    ECoordinateSystem cSystemFrom, cSystemTo;
    getColorCoordinateSystem(space1, cSystemFrom);
    getColorCoordinateSystem(space2, cSystemTo);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            vector vtmp;
            convertColorFrom(vtmp, IDX(src, ss, i), cSystemFrom);
            convertColorTo(IDX(dst, sd, i), vtmp, cSystemTo);
        }
}

// op_mfrom: RSL matrix "space" (...) constructor — mirrors MFROMEXPR (mulmm(res, from, op)).
void op_mfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags) {
    CSpaceCursor cur;
    const float *from = nullptr;
    if (!space || !getFromMatrix(space, from, &cur)) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                memcpy(IDX(dst, sd, i), IDX(src, ss, i), 16 * sizeof(float));
            }
        return;
    }
    for (int i = 0; i < n; i++) {
        if (cur.moving)
            from = cur.from(i);
        if (ACTIVE(tags, i)) {
            mulmm(IDX(dst, sd, i), from, IDX(src, ss, i));
        }
    }
}

// =========================================================================
// Matrix arithmetic
// =========================================================================

void op_addmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            float *r = IDX(dst, sd, i);
            for (int k = 0; k < 16; k++)
                r[k] = ai[k] + bi[k];
        }
}

void op_submm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i), *bi = IDX(b, sb, i);
            float *r = IDX(dst, sd, i);
            for (int k = 0; k < 16; k++)
                r[k] = ai[k] - bi[k];
        }
}

// Mirrors MULMMEXPR exactly, including the temp: guards against dst aliasing an operand.
void op_mulmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix mtmp;
            mulmm(mtmp, IDX(a, sa, i), IDX(b, sb, i));
            movmm(IDX(dst, sd, i), mtmp);
        }
}

// Mirrors DIVMMEXPR exactly: op1 * invert(op2).
void op_divmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix inv;
            invertm(inv, IDX(b, sb, i));
            mulmm(IDX(dst, sd, i), IDX(a, sa, i), inv);
        }
}

void op_negm(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *ai = IDX(a, sa, i);
            float *r = IDX(dst, sd, i);
            for (int k = 0; k < 16; k++)
                r[k] = -ai[k];
        }
}

void op_movemm(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            memcpy(IDX(dst, sd, i), IDX(src, ss, i), 16 * sizeof(float));
        }
}

void op_mfromv(float *dst, int sd, const float *v, int sv, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *vi = IDX(v, sv, i);
            float *r = IDX(dst, sd, i);
            r[0] = vi[0];
            r[1] = 0;
            r[2] = 0;
            r[3] = 0;
            r[4] = 0;
            r[5] = vi[1];
            r[6] = 0;
            r[7] = 0;
            r[8] = 0;
            r[9] = 0;
            r[10] = vi[2];
            r[11] = 0;
            r[12] = 0;
            r[13] = 0;
            r[14] = 0;
            r[15] = 1;
        }
}

void op_mfromf(float *dst, int sd, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float fi = IDX(f, sf, i)[0];
            float *r = IDX(dst, sd, i);
            r[0] = fi;
            r[1] = 0;
            r[2] = 0;
            r[3] = 0;
            r[4] = 0;
            r[5] = fi;
            r[6] = 0;
            r[7] = 0;
            r[8] = 0;
            r[9] = 0;
            r[10] = fi;
            r[11] = 0;
            r[12] = 0;
            r[13] = 0;
            r[14] = 0;
            r[15] = 1;
        }
}

// Mirrors MFROMF17EXPR: e[k]/se[k] are the 16 explicit-float operands (dst excluded).
void op_mfromf16(float *dst, int sd, const float *const *e, const int *se, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float *r = IDX(dst, sd, i);
            for (int k = 0; k < 16; k++)
                r[k] = IDX(e[k], se[k], i)[0];
        }
}

// A light shader's starting counts (GitHub #100): see rslOps.h.
void op_entry_counts(int n, int *numActive, int *numPassive) {
    *numActive = n;
    *numPassive = 0;
    CShadingContext *ctx = libshader::activeContext();
    if (ctx && ctx->currentShadingState) {
        *numActive = ctx->currentShadingState->numActive;
        *numPassive = ctx->currentShadingState->numPassive;
    }
}

// =========================================================================
// for / while loop (JIT .slo path) — mirrors FOR3EXPR_PRE / FOREND3EXPR_PRE
// =========================================================================

void op_for_check(const float *cond, int sc, int *execCount, int *tags, int n, int *numActive, int *numPassive) {
    ++(*execCount);
    const int ec = *execCount;
    for (int i = 0; i < n; ++i) {
        if (tags[i] > 0) {
            tags[i]++;
        }
        else if (!(int)(IDX(cond, sc, i)[0])) {
            tags[i] = ec;
            --(*numActive);
            ++(*numPassive);
        }
    }
}

void op_forend(const int *execCount, int *tags, int n, int *numActive, int *numPassive) {
    const int ec = *execCount;
    ++g_jit_grid;
    log_debug("[JIT-forend] grid={} ec={} n={}", g_jit_grid, ec, n);
    *numActive = 0;
    *numPassive = n;
    for (int i = 0; i < n; ++i) {
        if (tags[i] > 0) {
            tags[i] -= ec;
            if (tags[i] <= 0) {
                tags[i] = 0;
                ++(*numActive);
                --(*numPassive);
            }
        }
        else {
            ++(*numActive);
            --(*numPassive);
        }
    }
}

void op_for_break(const int *execCount, int *tags, int n, int *numActive, int *numPassive) {
    const int ec = *execCount;
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0) {
            tags[i] = ec;
            ++(*numPassive);
            --(*numActive);
        }
    }
}

// GitHub #437: the loops that hold a `continue` (see rslOps.h). The tag a continued lane gets is the interpreter's (CONTINUE1EXPR_PRE).
void op_for_begin_b(const int *tags, int n, int *base) {
    for (int i = 0; i < n; ++i)
        base[i] = tags[i] > 0 ? tags[i] : -1;
}

void op_for_check_b(const float *cond, int sc, int *execCount, int *tags, int n, int *numActive, int *numPassive, int *base) {
    ++(*execCount);
    const int ec = *execCount;
    for (int i = 0; i < n; ++i) {
        if (tags[i] > 0) {
            tags[i]++;
        }
        else if (!(int)(IDX(cond, sc, i)[0])) {
            tags[i] = ec;
            base[i] = 0;
            --(*numActive);
            ++(*numPassive);
        }
    }
}

int op_for_break_b(const int *execCount, int *tags, int n, int *numActive, int *numPassive, int *base) {
    const int ec = *execCount;
    // GitHub #438: a lane that breaks gets the tag of a lane that continued (the enclosing endifs cannot clear it), and the record says it left
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0) {
            tags[i] = 1 << 24;
            base[i] = 0;
            ++(*numPassive);
            --(*numActive);
        }
    }
    bool continued = false;
    for (int i = 0; i < n; ++i) {
        if (base[i] < 0) {
            if (tags[i] < (1 << 23))
                return 0; // a lane waits at an enclosing `if` to run the rest of the body
            continued = true;
        }
    }
    if (continued)
        return 1; // a lane took a continue: go to the latch, the loop runs on for it
    // no lane runs on: leave the loop, every tag as a failed condition leaves it (the code goes to op_forend)
    for (int i = 0; i < n; ++i)
        tags[i] = base[i] + ec;
    *numActive = 0;
    *numPassive = n;
    return 2;
}

int op_for_continue(int *tags, int n, int *numActive, int *numPassive, const int *base) {
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0) {
            tags[i] = 1 << 24;
            --(*numActive);
            ++(*numPassive);
        }
    }
    // 1 when every lane that runs in the loop has taken a continue: the code up to the latch is dead for every lane
    for (int i = 0; i < n; ++i)
        if (base[i] < 0 && tags[i] < (1 << 23))
            return 0;
    return 1;
}

void op_for_latch(const int *execCount, int *tags, int n, int *numActive, int *numPassive, const int *base) {
    const int ec = *execCount;
    *numActive = 0;
    *numPassive = 0;
    for (int i = 0; i < n; ++i) {
        if (base[i] < 0) {
            tags[i] = 0;
            ++(*numActive);
        }
        else {
            tags[i] = base[i] + ec;
            ++(*numPassive);
        }
    }
}

// GitHub #433: `break N` and `continue N`, N > 1 (see rslOps.h). bases[k] and ecs[k] are the record and the execution count of the loop k + 1 levels out
// of the innermost (k = 0), for k < levels. The lanes that run (tag 0) get the tag of a lane that continued; the loops they leave get the record that says
// so: BIG * (levels - m) for the loops m < levels (the lane stays out of them until the loop `levels` is reached: the tag the lane has when the loop m ends,
// that outer loop's own hook and end bring it back) and 0 for loop `levels` when it is a break.
int op_for_levels(int isContinue, int levels, int *const *bases, const int *const *ecs, int *tags, int n, int *numActive, int *numPassive) {
    const int big = 1 << 24;
    for (int i = 0; i < n; ++i) {
        if (tags[i] == 0) {
            tags[i] = big;
            --(*numActive);
            ++(*numPassive);
            for (int m = 1; m < levels; ++m)
                bases[m - 1][i] = big * (levels - m);
            if (!isContinue)
                bases[levels - 1][i] = 0;
        }
    }
    // The outermost loop that can be left at once: every lane that runs in loop m has gone out of it for good (a lane that is waiting at an
    // enclosing `if`, or that goes on in loop m after an inner loop, keeps the code running)
    for (int m = levels; m >= 1; --m) {
        const int *base = bases[m - 1];
        bool waits = false, continued = false;
        for (int i = 0; i < n && !waits; ++i) {
            if (base[i] < 0) {
                if ((m == 1 ? tags[i] : bases[m - 2][i]) < (1 << 23))
                    waits = true;
                else
                    continued = true;
            }
        }
        if (waits)
            continue;
        if (continued)
            return 2 * m - 1; // loop m goes on at its continue label
        for (int i = 0; i < n; ++i)
            tags[i] = base[i] + *ecs[m - 1];
        *numActive = 0;
        *numPassive = n;
        return 2 * m; // no lane runs on in loop m: its end, every tag as a failed condition leaves it
    }
    return 0;
}

// =========================================================================
// illuminance loop (surface shader construct, JIT .slo path)
// =========================================================================

int op_illuminance_begin_v2(const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, uint32_t /*callSite*/) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitIlluminanceBegin(P, sp, N, sn, angle, sa,
                                    tags, n, numActive, numPassive);
}

int op_illuminance_begin_v3(const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, const char *const *category, uint32_t /*callSite*/) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitIlluminanceBegin(P, sp, N, sn, angle, sa,
                                    tags, n, numActive, numPassive, category);
}

int op_illuminance_next(int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitIlluminanceNext(tags, n, numActive, numPassive);
}

// =========================================================================
// gather / gatherElse / gatherEnd (surface shader construct, JIT .slo path)
// =========================================================================

int op_gather_begin(int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitGatherBegin(numActive, numPassive);
}

int op_gather_else(int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitGatherElse(numActive, numPassive);
}

int op_gather_end(int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return 0;
    return ctx->jitGatherEnd(numActive, numPassive);
}

void op_gatherHeader_v2(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, float samples, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitGatherHeaderBegin(names, valuePtrs, steps, isVarying, numPairs,
                              P, strideP, D, strideD, sampleCone, strideSampleCone,
                              &samples, 0, callSite);
}

void op_gatherHeader_v3(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, float samples, uint32_t callSite, const char *const *category) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitGatherHeaderBegin(names, valuePtrs, steps, isVarying, numPairs,
                              P, strideP, D, strideD, sampleCone, strideSampleCone,
                              &samples, 0, callSite, category != nullptr ? category[0] : nullptr);
}

// GitHub #541: the count is the operand's pointer and stride, read at the first active point (CShadingContext::gatherSamplesCount)
void op_gatherHeader_v4(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitGatherHeaderBegin(names, valuePtrs, steps, isVarying, numPairs,
                              P, strideP, D, strideD, sampleCone, strideSampleCone,
                              samples, strideSamples, callSite);
}

void op_gatherHeader_v5(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite, const char *const *category) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitGatherHeaderBegin(names, valuePtrs, steps, isVarying, numPairs,
                              P, strideP, D, strideD, sampleCone, strideSampleCone,
                              samples, strideSamples, callSite, category != nullptr ? category[0] : nullptr);
}

// =========================================================================
// illuminate / endilluminate (light shader construct, JIT .slo path)
// =========================================================================

void op_illuminate_begin(const float *from, int sf, int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitIlluminateBegin(from, sf, tags, n, numActive, numPassive);
}

void op_illuminate_end(int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitIlluminateEnd(tags, n, numActive, numPassive);
}

void op_illuminate3_begin(const float *from, int sf, const float *axis, int sa, const float *angle, int st, int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitIlluminate3Begin(from, sf, axis, sa, angle, st, tags, n, numActive, numPassive);
}

// =========================================================================
// solar / endsolar (directional light shader construct, JIT .slo path)
// =========================================================================

void op_solar_begin(const float *Nf, int sf, const float *thetaf, int st, int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitSolarBegin(Nf, sf, thetaf, st, tags, n, numActive, numPassive);
}

void op_solar0_begin(int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitSolar0Begin(tags, n, numActive, numPassive);
}

void op_solar_end(int *tags, int n, int *numActive, int *numPassive) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitSolarEnd(tags, n, numActive, numPassive);
}

// =========================================================================
// Layer G — additional math / comparison / built-in ops
// =========================================================================

void op_maxf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (IDX(a, sa, i)[0] > IDX(b, sb, i)[0]) ? IDX(a, sa, i)[0] : IDX(b, sb, i)[0];
}

// min() (spec 017-jit-builtin-function-coverage, US4): copy of op_maxf,
// comparison sense flipped. Float 2-argument form only, matching the
// already-shipped max/maxf dispatch's own coverage level (max has no
// vector-form or >2-argument dispatch under the JIT either, a separately-
// scoped pre-existing gap this task does not fix, FR-017).
void op_minf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (IDX(a, sa, i)[0] < IDX(b, sb, i)[0]) ? IDX(a, sa, i)[0] : IDX(b, sb, i)[0];
}

void op_andf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (float)((int)IDX(a, sa, i)[0] & (int)IDX(b, sb, i)[0]);
}

void op_orf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (float)((int)IDX(a, sa, i)[0] | (int)IDX(b, sb, i)[0]);
}

void op_radians(float *dst, int sd, const float *a, int sa, int n, const int *tags) {
    constexpr float kDegToRad = 3.14159265358979323846f / 180.f;
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = IDX(a, sa, i)[0] * kDegToRad;
}

void op_seql(float *dst, int sd, const char *const *a, int sa, const char *const *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const char *ai = IDX(a, sa, i)[0];
            const char *bi = IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [0] = (ai && bi && strcmp(ai, bi) == 0) ? 1.f : 0.f;
        }
}

void op_sneql(float *dst, int sd, const char *const *a, int sa, const char *const *b, int sb, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const char *ai = IDX(a, sa, i)[0];
            const char *bi = IDX(b, sb, i)[0];
            IDX(dst, sd, i)
            [0] = (ai && bi && strcmp(ai, bi) != 0) ? 1.f : 0.f;
        }
}

void op_filterstep(float *dst, int sd, const float *edge, int se, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = (IDX(x, sx, i)[0] >= IDX(edge, se, i)[0]) ? 1.f : 0.f;
}

void op_reflect(float *dst, int sd, const float *I, int si, const float *N, int sn, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            reflect(IDX(dst, sd, i), IDX(I, si, i), IDX(N, sn, i));
}

// refract() (spec 017-jit-builtin-function-coverage, US4): same shape as
// op_reflect, plus a 4th scalar eta operand (REFRACTEXP, scriptFunctions.h).
void op_refract(float *dst, int sd, const float *I, int si, const float *N, int sn, const float *eta, int se, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            refract(IDX(dst, sd, i), IDX(I, si, i), IDX(N, sn, i), IDX(eta, se, i)[0]);
}

void op_specularbrdf(float *dst, int sd, const float *L, int sL, const float *N, int sN,
                     const float *V, int sV, const float *roughness, int sR, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float hx = IDX(V, sV, i)[0] + IDX(L, sL, i)[0];
            const float hy = IDX(V, sV, i)[1] + IDX(L, sL, i)[1];
            const float hz = IDX(V, sV, i)[2] + IDX(L, sL, i)[2];
            const float hlen2 = hx * hx + hy * hy + hz * hz;
            float *out = IDX(dst, sd, i);
            if (hlen2 > 0.0f) {
                const float inv = 1.0f / sqrtf(hlen2);
                const float nhx = hx * inv, nhy = hy * inv, nhz = hz * inv;
                const float dotProduct = IDX(N, sN, i)[0] * nhx + IDX(N, sN, i)[1] * nhy + IDX(N, sN, i)[2] * nhz;
                const float clampedDot = (dotProduct > 0.0f) ? dotProduct : 0.0f;
                const float val = powf(clampedDot, 10.0f / IDX(roughness, sR, i)[0]);
                out[0] = out[1] = out[2] = val;
            }
            else {
                out[0] = out[1] = out[2] = 0.0f;
            }
        }
}

void op_fresnel(const float *I, int si, const float *N, int sn, const float *eta, int se, float *Kr, int skr, float *Kt, int skt, float *R, int sr, float *T, int st, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float kr = 0.f, kt = 0.f;
            float tmpR[3] = {0, 0, 0}, tmpT[3] = {0, 0, 0};
            fresnel(IDX(I, si, i), IDX(N, sn, i), IDX(eta, se, i)[0], kr, kt, tmpR, tmpT);
            IDX(Kr, skr, i)
            [0] = kr;
            IDX(Kt, skt, i)
            [0] = kt;
            if (R) {
                IDX(R, sr, i)
                [0] = tmpR[0];
                IDX(R, sr, i)
                [1] = tmpR[1];
                IDX(R, sr, i)
                [2] = tmpR[2];
            }
            if (T) {
                IDX(T, st, i)
                [0] = tmpT[0];
                IDX(T, st, i)
                [1] = tmpT[1];
                IDX(T, st, i)
                [2] = tmpT[2];
            }
        }
}

void op_noise_ff(float *dst, int sd, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = noiseFloat(IDX(x, sx, i)[0]);
}

void op_noise_fp(float *dst, int sd, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = noiseFloat(IDX(p, sp, i));
}

void op_noise_vf(float *dst, int sd, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            noiseVector(IDX(dst, sd, i), IDX(x, sx, i)[0]);
}

void op_noise_vp(float *dst, int sd, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            noiseVector(IDX(dst, sd, i), IDX(p, sp, i));
            if (i == 0) {
                const float *pi = IDX(p, sp, 0);
                const float *di = IDX(dst, sd, 0);
                log_debug("[JIT-noise-vp] in[0]=({:.4f},{:.4f},{:.4f}) out[0]=({:.4f},{:.4f},{:.4f})", pi[0], pi[1], pi[2], di[0], di[1], di[2]);
            }
        }
}

void op_cellnoise_ff(float *dst, int sd, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = cellNoiseFloat(IDX(x, sx, i)[0]);
}
void op_cellnoise_fp(float *dst, int sd, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = cellNoiseFloat(IDX(p, sp, i));
}
void op_cellnoise_vf(float *dst, int sd, const float *x, int sx, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            cellNoiseVector(IDX(dst, sd, i), IDX(x, sx, i)[0]);
}
void op_cellnoise_vp(float *dst, int sd, const float *p, int sp, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            cellNoiseVector(IDX(dst, sd, i), IDX(p, sp, i));
}
void op_cellnoise_fff(float *dst, int sd, const float *x, int sx, const float *y, int sy, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = cellNoiseFloat(IDX(x, sx, i)[0], IDX(y, sy, i)[0]);
}
void op_cellnoise_fpf(float *dst, int sd, const float *p, int sp, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            IDX(dst, sd, i)
            [0] = cellNoiseFloat(IDX(p, sp, i), IDX(f, sf, i)[0]);
}
void op_cellnoise_vff(float *dst, int sd, const float *x, int sx, const float *y, int sy, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            cellNoiseVector(IDX(dst, sd, i), IDX(x, sx, i)[0], IDX(y, sy, i)[0]);
}
void op_cellnoise_vpf(float *dst, int sd, const float *p, int sp, const float *f, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            cellNoiseVector(IDX(dst, sd, i), IDX(p, sp, i), IDX(f, sf, i)[0]);
}

// =========================================================================
// Layer G — context-dependent geometric built-ins
// =========================================================================

// Du()/Dv() take the derivative of the whole operand into scratch memory, then copy it to the
// active lanes of the destination only (found during the GitHub #61 investigation; the interpreter
// does the same, shaderFunctions.h). Handing the destination to the derivative helper directly
// overwrote the lanes an enclosing varying `if` switched off, and `x = Du(x)` (destination ==
// source) read lane i as the neighbour of lane i + 1 after overwriting it.
static void maskedDerivative(CShadingContext *ctx, void (CShadingContext::*derivative)(float *, const float *, int),
                             float *dst, int sd, const float *src, int n, const int *tags, int comps) {
    // The helpers write every lane of the shading state, whatever n is
    const int lanes = (ctx->currentShadingState && ctx->currentShadingState->numVertices > n) ? ctx->currentShadingState->numVertices : n;
    float *tmp = (float *)ralloc(lanes * comps * (int)sizeof(float), ctx->threadMemory);
    (ctx->*derivative)(tmp, src, n);
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i))
            for (int c = 0; c < comps; c++)
                IDX(dst, sd, i)
                [c] = tmp[i * comps + c];
}

void op_Du_ff(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    if (ss == 0) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                IDX(dst, sd, i)
                [0] = 0.f;
        return;
    }
    maskedDerivative(ctx, &CShadingContext::jitDuFloat, dst, sd, src, n, tags, 1);
}

void op_Dv_ff(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    if (ss == 0) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i))
                IDX(dst, sd, i)
                [0] = 0.f;
        return;
    }
    maskedDerivative(ctx, &CShadingContext::jitDvFloat, dst, sd, src, n, tags, 1);
}

void op_Du_vv(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    if (ss == 0) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = 0.f;
                IDX(dst, sd, i)
                [1] = 0.f;
                IDX(dst, sd, i)
                [2] = 0.f;
            }
        return;
    }
    maskedDerivative(ctx, &CShadingContext::jitDuVector, dst, sd, src, n, tags, 3);
}

void op_Dv_vv(float *dst, int sd, const float *src, int ss, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    if (ss == 0) {
        for (int i = 0; i < n; i++)
            if (ACTIVE(tags, i)) {
                IDX(dst, sd, i)
                [0] = 0.f;
                IDX(dst, sd, i)
                [1] = 0.f;
                IDX(dst, sd, i)
                [2] = 0.f;
            }
        return;
    }
    maskedDerivative(ctx, &CShadingContext::jitDvVector, dst, sd, src, n, tags, 3);
}

void op_area(float *dst, int sd, const float *P, int /*sp*/, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitArea(dst, sd, P, n, tags);
    if (n > 0 && ACTIVE(tags, 0))
        log_debug("[JIT-area] P[0]=({:.4f},{:.4f},{:.4f}) area={:.6f}", P[0], P[1], P[2], IDX(dst, sd, 0)[0]);
}

void op_calculatenormal(float *dst, int sd, const float *P, int /*sp*/, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    log_debug("[JIT-calculatenormal] ctx={} n={}", (void *)ctx, n);
    if (!ctx)
        return;
    ctx->jitCalculateNormal(dst, sd, P, n, tags);
    if (n > 0 && ACTIVE(tags, 0)) {
        const float *r0 = IDX(dst, sd, 0);
        log_debug("[JIT-calculatenormal] out[0]=({:.4f},{:.4f},{:.4f})", r0[0], r0[1], r0[2]);
    }
}

void op_depth(float *dst, int sd, const float *P, int sp, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx)
        return;
    ctx->jitDepth(dst, sd, P, sp, n, tags);
}

// =========================================================================
// Layer G — texture / environment / shadow
// namepp is a char** (locals[idx] → char* string); namepp[0] = the string.
// =========================================================================

// The texture(), environment() and shadow() entry points take, after their positional operands and strides, n and
// tags, the call's optional parameter list (GitHub #55: names, values, steps, isVarying, numPairs) and the call
// site. The color and float entries share an implementation; the channel operand is carried by every form.
#define TEXTURE_PL_ARGS const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite

static void textureLookupOp(float *dst, int sd, const char *const *namepp, bool color, const float *chan, int numCoords, const float *const *coords,
                            const int *strides, int n, const int *tags, const CShadingContext::TJitParamList &pl, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx || !namepp || !namepp[0])
        return;
    ctx->jitTexture(dst, sd, namepp[0], color, chan ? (int)chan[0] : 0, numCoords, coords, strides, n, tags, pl, callSite);
}

static void environmentLookupOp(float *dst, int sd, const char *const *namepp, bool color, bool shadow, const float *D, int sD, int n, const int *tags,
                                const CShadingContext::TJitParamList &pl, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx || !namepp || !namepp[0])
        return;
    ctx->jitEnvironment(dst, sd, namepp[0], color, shadow, D, sD, n, tags, pl, callSite);
}

void op_texture_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *s, int ss, const float *t, int st, int n, const int *tags,
                     TEXTURE_PL_ARGS) {
    const float *coords[2] = {s, t};
    const int strides[2] = {ss, st};
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    textureLookupOp(dst, sd, namepp, false, chan, 2, coords, strides, n, tags, pl, callSite);
}

void op_texture_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *s, int ss, const float *t, int st, int n, const int *tags,
                     TEXTURE_PL_ARGS) {
    const float *coords[2] = {s, t};
    const int strides[2] = {ss, st};
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    textureLookupOp(dst, sd, namepp, true, chan, 2, coords, strides, n, tags, pl, callSite);
}

void op_texture_full_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *const *coords, const int *strides, int n,
                          const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    textureLookupOp(dst, sd, namepp, false, chan, 8, coords, strides, n, tags, pl, callSite);
}

void op_texture_full_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *const *coords, const int *strides, int n,
                          const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    textureLookupOp(dst, sd, namepp, true, chan, 8, coords, strides, n, tags, pl, callSite);
}

void op_environment_f_v3(float *dst, int sd, const char *const *namepp, const float *, const float *D, int sD, int n, const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    environmentLookupOp(dst, sd, namepp, false, false, D, sD, n, tags, pl, callSite);
}

void op_environment_c_v3(float *dst, int sd, const char *const *namepp, const float *, const float *D, int sD, int n, const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    environmentLookupOp(dst, sd, namepp, true, false, D, sD, n, tags, pl, callSite);
}

void op_shadow_f_v3(float *dst, int sd, const char *const *namepp, const float *, const float *Ps, int sPs, int n, const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    environmentLookupOp(dst, sd, namepp, false, true, Ps, sPs, n, tags, pl, callSite);
}

void op_shadow_c_v3(float *dst, int sd, const char *const *namepp, const float *, const float *Ps, int sPs, int n, const int *tags, TEXTURE_PL_ARGS) {
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    environmentLookupOp(dst, sd, namepp, true, true, Ps, sPs, n, tags, pl, callSite);
}

void op_shadow4_f(float *dst, int sd, const char *const *namepp, const float *, const float *const P[4], const int sP[4], int n, const int *tags, TEXTURE_PL_ARGS) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx || !namepp || !namepp[0])
        return;
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    ctx->jitShadow4(dst, sd, namepp[0], false, P, sP, n, tags, pl, callSite);
}

void op_shadow4_c(float *dst, int sd, const char *const *namepp, const float *, const float *const P[4], const int sP[4], int n, const int *tags, TEXTURE_PL_ARGS) {
    CShadingContext *ctx = libshader::activeContext();
    if (!ctx || !namepp || !namepp[0])
        return;
    const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
    ctx->jitShadow4(dst, sd, namepp[0], true, P, sP, n, tags, pl, callSite);
}

void op_visibility_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                const float *du, const float *dv, const float *N, const float *time,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitVisibility(dst, sd, P, sP, D, sD, du, dv, N, time, n, tags, pl, callSite);
    }
}

void op_transmission_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                const float *du, const float *dv, const float *N, const float *time,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitTransmission(dst, sd, P, sP, D, sD, du, dv, N, time, n, tags, pl, callSite);
    }
}

void op_trace_f_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                const float *du, const float *dv, const float *N, const float *time,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitTraceF(dst, sd, P, sP, D, sD, du, dv, N, time, n, tags, pl, callSite);
    }
}

void op_trace_c_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                const float *du, const float *dv, const float *N, const float *time,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitTraceC(dst, sd, P, sP, D, sD, du, dv, N, time, n, tags, pl, callSite);
    }
}

// comp()/MComp() (spec 017-jit-builtin-function-coverage, US1): pure
// indexed reads (scriptFunctions.h's COMPEXP/MCOMPEXP), no CShadingContext
// state -- unlike the raytracing-tier functions above, these are plain
// free functions like op_maxf.
void op_comp(float *dst, int sd, const float *v, int sv, const float *idx, int si,
             int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            int k = (int)IDX(idx, si, i)[0];
            IDX(dst, sd, i)[0] = IDX(v, sv, i)[k];
        }
}

void op_mcomp(float *dst, int sd, const float *m, int sm, const float *ridx, int sr,
              const float *cidx, int sc, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            int r = (int)IDX(ridx, sr, i)[0];
            int c = (int)IDX(cidx, sc, i)[0];
            // element(r,c) = r + c*4 (algebra.h) -- must match op_setmcomp
            // below exactly, or comp() reads the transpose of what
            // setcomp() wrote (GitHub #9, fixed in lockstep with
            // scriptFunctions.h's MCOMPEXP, its interpreter counterpart).
            IDX(dst, sd, i)[0] = IDX(m, sm, i)[r + c * 4];
        }
}

void op_setcomp(float *v, int sv, const float *idx, int si, const float *val, int sf,
                int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            int k = (int)IDX(idx, si, i)[0];
            IDX(v, sv, i)[k] = IDX(val, sf, i)[0];
        }
}

// Uses `r + c*4` (element(), algebra.h), matching op_mcomp above and
// scriptFunctions.h's SETMCOMPEXP/MCOMPEXP -- comp(m,r,c) reads back
// exactly what setcomp(m,r,c,v) wrote (GitHub #9).
void op_setmcomp(float *m, int sm, const float *ridx, int sr, const float *cidx, int sc,
                 const float *val, int sf, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            int r = (int)IDX(ridx, sr, i)[0];
            int c = (int)IDX(cidx, sc, i)[0];
            IDX(m, sm, i)[r + c * 4] = IDX(val, sf, i)[0];
        }
}

void op_translate(float *dst, int sd, const float *m, int sm, const float *p, int sp,
                  int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix mtmp, result;
            const float *pi = IDX(p, sp, i);
            translatem(mtmp, pi[0], pi[1], pi[2]);
            mulmm(result, IDX(m, sm, i), mtmp);
            movmm(IDX(dst, sd, i), result);
        }
}

void op_scale(float *dst, int sd, const float *m, int sm, const float *p, int sp,
              int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix mtmp, result;
            const float *pi = IDX(p, sp, i);
            scalem(mtmp, pi[0], pi[1], pi[2]);
            mulmm(result, IDX(m, sm, i), mtmp);
            movmm(IDX(dst, sd, i), result);
        }
}

void op_rotate(float *dst, int sd, const float *m, int sm, const float *angle, int sa,
               const float *axis, int sax, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            matrix mtmp, result;
            const float *ax = IDX(axis, sax, i);
            rotatem(mtmp, ax[0], ax[1], ax[2], IDX(angle, sa, i)[0]);
            mulmm(result, IDX(m, sm, i), mtmp);
            movmm(IDX(dst, sd, i), result);
        }
}

// The interpreter's ROTATEEXP (scriptFunctions.h): rotate Q about the axis through P1 and P2 (GitHub #229).
void op_rotatep(float *dst, int sd, const float *q, int sq, const float *angle, int sa,
                const float *p1, int s1, const float *p2, int s2, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            vector axis, rel, rotated;
            matrix mtmp;
            const float *a = IDX(p1, s1, i);
            subvv(axis, IDX(p2, s2, i), a);
            rotatem(mtmp, axis, IDX(angle, sa, i)[0]);
            subvv(rel, IDX(q, sq, i), a);
            mulmp(rotated, mtmp, rel);
            addvv(IDX(dst, sd, i), rotated, a);
        }
}

void op_occlusion_v3(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                const float *samples, int sSamples, const float *du, const float *dv,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitOcclusion(dst, sd, P, sP, N, sN, samples, sSamples, du, dv, n, tags, pl, callSite);
    }
}

void op_indirectdiffuse_v3(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                const float *samples, int sSamples, const float *du, const float *dv,
                int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx) {
        const CShadingContext::TJitParamList pl = {names, values, steps, isVarying, numPairs};
        ctx->jitIndirectDiffuse(dst, sd, P, sP, N, sN, samples, sSamples, du, dv, n, tags, pl, callSite);
    }
}

void op_texture3d(float *dst, int sd, const char *const *name,
                  const float *P, int sP, const float *N, int sN,
                  const float *du, const float *dv, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitTexture3d(dst, sd, name, P, sP, N, sN, du, dv, n, tags);
}

void op_bake3d(float *dst, int sd, const char *const *name, const char *const *channels,
              const float *P, int sP, const float *N, int sN,
              const float *du, const float *dv, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitBake3d(dst, sd, name, channels, P, sP, N, sN, du, dv, n, tags);
}

void op_lightsource_param(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitLightsourceParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #505: an array destination states its size in bytes
void op_lightsource_param_v2(float *dst, int sd, const char *const *name,
                             void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitLightsourceParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_surface_param(float *dst, int sd, const char *const *name,
                      void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitSurfaceParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_surface_param_v2(float *dst, int sd, const char *const *name,
                         void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitSurfaceParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_displacement_param(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitDisplacementParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_displacement_param_v2(float *dst, int sd, const char *const *name,
                              void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitDisplacementParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_atmosphere_param(float *dst, int sd, const char *const *name,
                         void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitAtmosphereParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_atmosphere_param_v2(float *dst, int sd, const char *const *name,
                            void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitAtmosphereParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_incident_param(float *dst, int sd, const char *const *name,
                       void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitIncidentParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_incident_param_v2(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitIncidentParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_opposite_param(float *dst, int sd, const char *const *name,
                       void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitOppositeParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_opposite_param_v2(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitOppositeParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_attribute_param(float *dst, int sd, const char *const *name,
                        void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitAttributeParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_attribute_param_v2(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitAttributeParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_option_param(float *dst, int sd, const char *const *name,
                     void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitOptionParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_option_param_v2(float *dst, int sd, const char *const *name,
                        void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitOptionParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_rendererinfo_param(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitRendererInfoParameter(dst, sd, name, dest, sDest, n, tags, resultKind);
}

// GitHub #121: an array destination states its size in bytes
void op_rendererinfo_param_v2(float *dst, int sd, const char *const *name,
                              void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitRendererInfoParameter(dst, sd, name, dest, sDest, n, tags, resultKind, destBytes);
}

void op_textureinfo(float *dst, int sd, const char *const *name,
                    const char *const *query, void *dest, int sDest,
                    int n, const int *tags, int resultKind) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitTextureInfo(dst, sd, name, query, dest, sDest, n, tags, resultKind);
}

void op_deriv_f(float *dst, int sd, const float *num, int sNum,
                const float *denom, int sDenom, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitDerivF(dst, sd, num, sNum, denom, sDenom, n, tags);
}

void op_deriv_v(float *dst, int sd, const float *num, int sNum,
                const float *denom, int sDenom, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitDerivV(dst, sd, num, sNum, denom, sDenom, n, tags);
}

void op_rayinfo(float *dst, int sd, const char *const *query, int sQuery,
                void *dest, int sDest, int n, const int *tags, int isStringDest) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitRayInfo(dst, sd, query, sQuery, dest, sDest, n, tags, isStringDest != 0);
}

void op_raylabel(char **dst, int sd, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitRayLabel(dst, sd, n, tags);
    else if (s_jit_init_binding)
        setInitString(dst, sd, "", n, tags);
}

void op_raydepth(float *dst, int sd, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitRayDepth(dst, sd, n, tags);
}

void op_photonmap(float *dst, int sd, const char *const *name,
                  const float *P, int sP, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitPhotonMap(dst, sd, name, P, sP, n, tags);
}

void op_shadername(char **dst, int sd, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitShaderName(dst, sd, n, tags);
    else if (s_jit_init_binding)
        setInitString(dst, sd, s_jit_init_binding->shaderName, n, tags);
}

void op_shadername_s(char **dst, int sd, const char *const *type, int sType,
                     int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitShaderNameS(dst, sd, type, sType, n, tags);
    else if (s_jit_init_binding)
        setInitString(dst, sd, "", n, tags);
}

void op_concat(char **dst, int sd, const char *const *const *operands,
               const int *strides, int numOperands, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitConcat(dst, sd, operands, strides, numOperands, n, tags);
    else if (s_jit_init_binding)
        libshader::concatStrings(dst, sd, operands, strides, numOperands, n, tags, s_jit_init_binding->keepString,
                                 s_jit_init_binding->state);
}

void op_format(char **dst, int sd, const char *const *fmt, int sf,
               void *const *operands, const int *strides, int numOperands,
               int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitFormat(dst, sd, fmt, sf, operands, strides, numOperands, n, tags);
    else if (s_jit_init_binding)
        libshader::formatStrings(dst, sd, fmt, sf, operands, strides, n, tags, s_jit_init_binding->keepString,
                                 s_jit_init_binding->state);
}

void op_dso_call(void *slotEntry, int isVoid, int inInit, int argc, void **argv, const int *steps, int n, const int *tags) {
    CShadeopOperand *operand = static_cast<CDSO *>(slotEntry)->operand;
    dsoExecFunction exec = shadeopOperandExec(operand);
    // The init function runs once at bind time on one thread, with no active context: the shared init data.
    void *data = shadeopOperandData(operand, inInit ? 0 : libshader::activeContext()->thread);

    if (n == 1 && tags == nullptr) {
        exec(data, argc, argv);
        return;
    }
    const int first = isVoid ? 1 : 0; // a void operand has no destination to advance
    for (int v = 0; v < n; ++v) {
        if (ACTIVE(tags, v))
            exec(data, argc, argv);
        for (int i = first; i <= argc; ++i)
            argv[i] = static_cast<char *>(argv[i]) + steps[i];
    }
}

void op_printf(const char *const *fmt, int sf, void *const *operands,
               const int *strides, int numOperands, int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitPrintf(fmt, sf, operands, strides, numOperands, n, tags);
}

void op_clearlighting() {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitClearLighting();
}

void op_debug(int n, const int *tags) {
    CShadingContext *ctx = libshader::activeContext();
    if (ctx)
        ctx->jitDebug(n, tags);
}

// =========================================================================
// Spline interpolation — Catmull-Rom basis (default, no basis-string form)
// =========================================================================
// Weights derived from rslo SPLINEPEXPR: ub=[u²,u²,u,1] (ub[0]=u*ub[2]=u²),
// tmp[j] = col_j(RiCatmullRomBasis) · ub.  Expanding each column:
//   w0 = 0.5u²-0.5u,  w1 = -u²+1,  w2 = 0.5u²+0.5u,  w3 = 0  (sum=1).
static inline void catmullRomWeights(float u, float weights[4]) {
    float u2 = u * u;
    weights[0] = 0.5f * u2 - 0.5f * u;
    weights[1] = -u2 + 1.0f;
    weights[2] = 0.5f * u2 + 0.5f * u;
    weights[3] = 0.0f;
}

// Spline control points are constant-per-shader-call even when stored as varying;
// access only index [0] (and [1],[2] for RGB) from each knot pointer.
void op_spline_c(float *dst, int sd, const float *t, int st, int numKnots, float **knots, int n, const int *tags) {
    if (numKnots < 4)
        return;
    const int numPieces = numKnots - 3;
    if (n > 0) {
        float cmin = 1e30f, cmax = -1e30f;
        for (int i = 0; i < n; ++i) {
            if (tags && tags[i])
                continue;
            float v = IDX(t, st, i)[0];
            if (v < cmin)
                cmin = v;
            if (v > cmax)
                cmax = v;
        }
        log_debug("[JIT-spline-c] grid={} csp[0]={:.6f} range=[{:.6f},{:.6f}]", g_jit_grid, IDX(t, st, 0)[0], cmin, cmax);
    }
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        float *r = IDX(dst, sd, i);
        float tv = IDX(t, st, i)[0];
        if (tv <= 0.0f) {
            r[0] = knots[1][0];
            r[1] = knots[1][1];
            r[2] = knots[1][2];
        }
        else if (tv >= 1.0f) {
            int last = numKnots - 2;
            r[0] = knots[last][0];
            r[1] = knots[last][1];
            r[2] = knots[last][2];
        }
        else {
            int piece = (int)(tv * numPieces);
            if (piece >= numPieces)
                piece = numPieces - 1;
            float u = tv * numPieces - piece;
            float w[4];
            catmullRomWeights(u, w);
            r[0] = r[1] = r[2] = 0.0f;
            for (int k = 0; k < 4; ++k) {
                r[0] += w[k] * knots[piece + k][0];
                r[1] += w[k] * knots[piece + k][1];
                r[2] += w[k] * knots[piece + k][2];
            }
        }
    }
    if (n > 0) {
        log_debug("[JIT-spline-c-out] grid={} Ct[0]=({:.4f},{:.4f},{:.4f})",
                  g_jit_grid, IDX(dst, sd, 0)[0], IDX(dst, sd, 0)[1], IDX(dst, sd, 0)[2]);
    }
}

void op_spline_f(float *dst, int sd, const float *t, int st, int numKnots, float **knots, int n, const int *tags) {
    if (numKnots < 4)
        return;
    const int numPieces = numKnots - 3;
    for (int i = 0; i < n; ++i) {
        if (tags && tags[i])
            continue;
        float *r = IDX(dst, sd, i);
        float tv = IDX(t, st, i)[0];
        if (tv <= 0.0f) {
            r[0] = knots[1][0];
        }
        else if (tv >= 1.0f) {
            r[0] = knots[numKnots - 2][0];
        }
        else {
            int piece = (int)(tv * numPieces);
            if (piece >= numPieces)
                piece = numPieces - 1;
            float u = tv * numPieces - piece;
            float w[4];
            catmullRomWeights(u, w);
            r[0] = 0.0f;
            for (int k = 0; k < 4; ++k)
                r[0] += w[k] * knots[piece + k][0];
        }
    }
}

void op_ffroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *op1 = IDX(arr, arrStride, i);
            const float *op2 = IDX(idx, idxStride, i);
            float *res = IDX(dst, sd, i);
            *res = op1[(int)(*op2)];
        }
}

void op_vfroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *op1 = IDX(arr, arrStride, i);
            const float *op2 = IDX(idx, idxStride, i);
            float *res = IDX(dst, sd, i);
            movvv(res, &op1[((int)(*op2)) * 3]);
        }
}

void op_mfroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const float *op1 = IDX(arr, arrStride, i);
            const float *op2 = IDX(idx, idxStride, i);
            float *res = IDX(dst, sd, i);
            movmm(res, &op1[((int)(*op2)) * 16]);
        }
}

void op_sfroma(char **dst, int sd, const char *const *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            const char *const *op1 = IDX(arr, arrStride, i);
            const float *op2 = IDX(idx, idxStride, i);
            char **res = IDX(dst, sd, i);
            *res = const_cast<char *>(op1[(int)(*op2)]);
        }
}

void op_ftoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float *res = IDX(arr, arrStride, i);
            const float *op1 = IDX(idx, idxStride, i);
            const float *op2 = IDX(val, valStride, i);
            res[(int)(*op1)] = *op2;
        }
}

void op_vtoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float *res = IDX(arr, arrStride, i);
            const float *op1 = IDX(idx, idxStride, i);
            const float *op2 = IDX(val, valStride, i);
            movvv(res + ((int)(*op1)) * 3, op2);
        }
}

void op_mtoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            float *res = IDX(arr, arrStride, i);
            const float *op1 = IDX(idx, idxStride, i);
            const float *op2 = IDX(val, valStride, i);
            movmm(res + ((int)(*op1)) * 16, op2);
        }
}

void op_stoa(char **arr, int arrStride, const float *idx, int idxStride, const char *const *val, int valStride, int n, const int *tags) {
    for (int i = 0; i < n; i++)
        if (ACTIVE(tags, i)) {
            char **res = IDX(arr, arrStride, i);
            const float *op1 = IDX(idx, idxStride, i);
            const char *const *op2 = IDX(val, valStride, i);
            res[(int)(*op1)] = const_cast<char *>(*op2);
        }
}
