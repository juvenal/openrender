/**
 * Project: openRender
 *
 * File: arrayOps.h
 *
 * Description:
 *   The run-time functions of the whole-array and checked-access opcodes of RSL 2.0 layer 1 (spec 044, contracts/runtime-ops.md):
 *   acopy, acmp, chkload, chkstore and chkindex, one family per element type (f float, v three floats, m sixteen floats, s string).
 *
 *   Each function is one call for the batch, whatever the storage of its operands: an operand comes with its step per point (0 for a
 *   uniform operand, the number of items of the operand for a varying one), in items of the element type (floats or strings). A point
 *   whose tag is not 0 is not active: it is neither read, checked nor written. `tags` may be null (every point active). None of them
 *   draws a random number.
 *
 *   An index is rounded down; one that is NaN, negative or not below the length reads 0 (or ""), writes nothing, and is reported once
 *   per shader description (CShader::arrayErrors) through the engine's warning path; the shader goes on (R9, FR-012).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef ARRAYOPS_H
#define ARRAYOPS_H

class CShadingState;

namespace libshader {

    // dst[point] = array[point][floor(idx[point])]; an element is `comps` items. `length` is the array's length in elements.
    void arrayCheckedLoad(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int comps, int n, const int *tags, const CShadingState *state);
    void arrayCheckedLoad(char **dst, int dstStep, char *const *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags, const CShadingState *state);

    // array[point][floor(idx[point])] = src[point]
    void arrayCheckedStore(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int comps, int n, const int *tags, const CShadingState *state);
    void arrayCheckedStore(char **arr, int arrStep, const float *idx, int idxStep, char *const *src, int srcStep, int length, int n, const int *tags, const CShadingState *state);

    // dst[point][0, length) = src[point][0, length): two fixed arrays of the same length (the compiler has checked it)
    void arrayCopy(float *dst, int dstStep, const float *src, int srcStep, int length, int comps, int n, const int *tags);
    void arrayCopy(char **dst, int dstStep, char *const *src, int srcStep, int length, int n, const int *tags);

    // dst[point] = 1 when every element of a[point] equals the same element of b[point], else 0
    void arrayCompare(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int comps, int n, const int *tags);
    void arrayCompare(float *dst, int dstStep, char *const *a, int aStep, char *const *b, int bStep, int length, int n, const int *tags);

    // dst[point] = i[point] * inner + floor(j[point]), or -1 when j is NaN, negative or not below `inner` (or i is already -1)
    void arrayCheckedIndex(float *dst, int dstStep, const float *i, int iStep, const float *j, int jStep, int inner, int n, const int *tags);

    // The first report of an out-of-range index of the shader running in `state` (once per shader description)
    void reportArrayIndexError(const CShadingState *state, float index, int length);

} // namespace libshader

#endif // ARRAYOPS_H
