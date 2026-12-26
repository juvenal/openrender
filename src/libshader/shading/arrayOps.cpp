/**
 * Project: openRender
 *
 * File: arrayOps.cpp
 *
 * Description:
 *   The whole-array and checked-access functions of RSL 2.0 layer 1 (see arrayOps.h). The interpreter's opcodes call them; the
 *   JIT's op_* entries (spec 044, phase 5) are thin wrappers over the same functions, so the two backends cannot differ.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "arrayOps.h"
#include "activeContext.h"

#include <math.h>
#include <string.h>

#include "common/diagnostics.h"
#include "shader.h"
#include "shading.h"

#define STEP(base, step, i) ((base) + (step) * (i))
#define ACTIVE(tags, i) (!(tags) || (tags)[i] == 0)

namespace libshader {

    namespace {
        char kEmptyString[] = "";

        // The element an index selects, or -1: the index is rounded down; NaN, negative and not below the length are outside
        inline int selectElement(float index, int length) {
            const float k = floorf(index);
            if (!(k >= 0.0f && k < (float)length))
                return -1;
            return (int)k;
        }

        inline int stringsEqual(const char *a, const char *b) {
            if (a == b)
                return 1;
            if (a == nullptr || b == nullptr)
                return 0;
            return strcmp(a, b) == 0;
        }
    } // namespace

    void reportArrayIndexError(const CShadingState *state, float index, int length) {
        const CShaderInstance *running = state != nullptr ? state->currentShaderInstance : nullptr;
        const CShader *description = running != nullptr ? running->shaderDescription() : nullptr;
        if (description != nullptr && !description->firstArrayError(CShader::ARRAY_ERROR_INDEX))
            return;
        warning(CODE_RANGE, "%s: array index %g is outside [0, %d)\n", running != nullptr ? const_cast<CShaderInstance *>(running)->getName() : "?", (double)floorf(index), length);
    }

    void arrayCheckedLoad(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int comps, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            float *res = STEP(dst, dstStep, i);
            const float index = *STEP(idx, idxStep, i);
            const int k = selectElement(index, length);
            if (k < 0) {
                for (int c = 0; c < comps; ++c)
                    res[c] = 0.0f;
                if (!reported) {
                    reportArrayIndexError(state, index, length);
                    reported = true;
                }
            }
            else {
                const float *src = STEP(arr, arrStep, i) + k * comps;
                for (int c = 0; c < comps; ++c)
                    res[c] = src[c];
            }
        }
    }

    void arrayCheckedLoad(char **dst, int dstStep, char *const *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            char **res = STEP(dst, dstStep, i);
            const float index = *STEP(idx, idxStep, i);
            const int k = selectElement(index, length);
            if (k < 0) {
                *res = kEmptyString;
                if (!reported) {
                    reportArrayIndexError(state, index, length);
                    reported = true;
                }
            }
            else {
                *res = STEP(arr, arrStep, i)[k];
            }
        }
    }

    void arrayCheckedStore(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int comps, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            const float index = *STEP(idx, idxStep, i);
            const int k = selectElement(index, length);
            if (k < 0) {
                if (!reported) {
                    reportArrayIndexError(state, index, length);
                    reported = true;
                }
            }
            else {
                float *res = STEP(arr, arrStep, i) + k * comps;
                const float *value = STEP(src, srcStep, i);
                for (int c = 0; c < comps; ++c)
                    res[c] = value[c];
            }
        }
    }

    void arrayCheckedStore(char **arr, int arrStep, const float *idx, int idxStep, char *const *src, int srcStep, int length, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            const float index = *STEP(idx, idxStep, i);
            const int k = selectElement(index, length);
            if (k < 0) {
                if (!reported) {
                    reportArrayIndexError(state, index, length);
                    reported = true;
                }
            }
            else {
                STEP(arr, arrStep, i)
                [k] = *STEP(src, srcStep, i);
            }
        }
    }

    void arrayCopy(float *dst, int dstStep, const float *src, int srcStep, int length, int comps, int n, const int *tags) {
        const int items = length * comps;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            float *res = STEP(dst, dstStep, i);
            const float *from = STEP(src, srcStep, i);
            for (int k = 0; k < items; ++k)
                res[k] = from[k];
        }
    }

    void arrayCopy(char **dst, int dstStep, char *const *src, int srcStep, int length, int n, const int *tags) {
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            char **res = STEP(dst, dstStep, i);
            char *const *from = STEP(src, srcStep, i);
            for (int k = 0; k < length; ++k)
                res[k] = from[k];
        }
    }

    void arrayCompare(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int comps, int n, const int *tags) {
        const int items = length * comps;
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            const float *left = STEP(a, aStep, i);
            const float *right = STEP(b, bStep, i);
            int equal = 1;
            for (int k = 0; k < items; ++k) {
                if (!(left[k] == right[k])) {
                    equal = 0;
                    break;
                }
            }
            *STEP(dst, dstStep, i) = equal ? 1.0f : 0.0f;
        }
    }

    void arrayCompare(float *dst, int dstStep, char *const *a, int aStep, char *const *b, int bStep, int length, int n, const int *tags) {
        for (int i = 0; i < n; ++i) {
            if (!ACTIVE(tags, i))
                continue;
            char *const *left = STEP(a, aStep, i);
            char *const *right = STEP(b, bStep, i);
            int equal = 1;
            for (int k = 0; k < length; ++k) {
                if (!stringsEqual(left[k], right[k])) {
                    equal = 0;
                    break;
                }
            }
            *STEP(dst, dstStep, i) = equal ? 1.0f : 0.0f;
        }
    }

    void arrayCheckedIndex(float *dst, int dstStep, const float *i, int iStep, const float *j, int jStep, int inner, int n, const int *tags) {
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            const float outer = floorf(*STEP(i, iStep, p)); // the outer index is rounded down like every array index (a fractional element index selects element floor(i))
            const int k = selectElement(*STEP(j, jStep, p), inner);
            *STEP(dst, dstStep, p) = (k < 0 || !(outer >= 0.0f)) ? -1.0f : outer * (float)inner + (float)k;
        }
    }

} // namespace libshader

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The JIT's entries (arrayOps.h): each is one call of the function the interpreter's opcode makes
// ---------------------------------------------------------------------------------------------------------------------------------------------------
namespace {
    const CShadingState *activeState() {
        CShadingContext *ctx = libshader::activeContext();
        return ctx != nullptr ? ctx->currentShadingState : nullptr;
    }
} // namespace

void op_chkloadf(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags) {
    libshader::arrayCheckedLoad(dst, dstStep, arr, arrStep, idx, idxStep, length, 1, n, tags, activeState());
}

void op_chkloadv(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags) {
    libshader::arrayCheckedLoad(dst, dstStep, arr, arrStep, idx, idxStep, length, 3, n, tags, activeState());
}

void op_chkloadm(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags) {
    libshader::arrayCheckedLoad(dst, dstStep, arr, arrStep, idx, idxStep, length, 16, n, tags, activeState());
}

void op_chkloads(char **dst, int dstStep, char *const *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags) {
    libshader::arrayCheckedLoad(dst, dstStep, arr, arrStep, idx, idxStep, length, n, tags, activeState());
}

void op_chkstoref(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCheckedStore(arr, arrStep, idx, idxStep, src, srcStep, length, 1, n, tags, activeState());
}

void op_chkstorev(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCheckedStore(arr, arrStep, idx, idxStep, src, srcStep, length, 3, n, tags, activeState());
}

void op_chkstorem(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCheckedStore(arr, arrStep, idx, idxStep, src, srcStep, length, 16, n, tags, activeState());
}

void op_chkstores(char **arr, int arrStep, const float *idx, int idxStep, char *const *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCheckedStore(arr, arrStep, idx, idxStep, src, srcStep, length, n, tags, activeState());
}

void op_chkindex(float *dst, int dstStep, const float *i, int iStep, const float *j, int jStep, int inner, int n, const int *tags) {
    libshader::arrayCheckedIndex(dst, dstStep, i, iStep, j, jStep, inner, n, tags);
}

void op_acopyf(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCopy(dst, dstStep, src, srcStep, length, 1, n, tags);
}

void op_acopyv(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCopy(dst, dstStep, src, srcStep, length, 3, n, tags);
}

void op_acopym(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCopy(dst, dstStep, src, srcStep, length, 16, n, tags);
}

void op_acopys(char **dst, int dstStep, char *const *src, int srcStep, int length, int n, const int *tags) {
    libshader::arrayCopy(dst, dstStep, src, srcStep, length, n, tags);
}

void op_acmpf(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags) {
    libshader::arrayCompare(dst, dstStep, a, aStep, b, bStep, length, 1, n, tags);
}

void op_acmpv(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags) {
    libshader::arrayCompare(dst, dstStep, a, aStep, b, bStep, length, 3, n, tags);
}

void op_acmpm(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags) {
    libshader::arrayCompare(dst, dstStep, a, aStep, b, bStep, length, 16, n, tags);
}

void op_acmps(float *dst, int dstStep, char *const *a, int aStep, char *const *b, int bStep, int length, int n, const int *tags) {
    libshader::arrayCompare(dst, dstStep, a, aStep, b, bStep, length, n, tags);
}
