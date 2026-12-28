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
class CMemPage;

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

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The resizable array (spec 044, Phase 9; contracts/runtime-ops.md section 1, data-model.md "Array header")
    //
    // A resizable array is a header in a local slot (zeroed by prepare()) and a block of the thread memory. Item k of element i at lane p
    // (a point of a varying array; lane 0 of a uniform one, whose `lanes` is 1) is at
    //     data + ((i * items + k) * lanes + p) * comps          (comps floats per item: 1 float, 3 triple, 16 matrix; 2 for a string pointer)
    // so each element is a plane per item and a plane per lane, and the first `length` elements are one run of the block.
    // A point whose tag is not 0 is not active; `tags` may be null (every point active); a call with no active point changes nothing.
    // None of these functions draws a random number, takes a lock or touches the global arena: a growth takes its block from env.memory,
    // which the context brackets around a shader execution (nothing is kept between executions).
    // ---------------------------------------------------------------------------------------------------------------------------------

    // 32 bytes at most: it lives in a local slot of kResizableSlotFloats (8) floats
    struct SArrayHeader {
            void *data;    // the block, null until the first growth
            int length;    // elements in use
            int capacity;  // elements the array may take before the next growth (capacity <= allocated)
            int allocated; // elements the block holds
            int items;     // items per element: 1, or the member's own count for a leaf of a resizable array of structs
            int lanes;     // points per plane: the state's numVertices at the first growth (1 for a uniform array), never numRealVertices
    };

    struct SArrayEnv {
            CMemPage *&memory;          // the thread memory a growth takes its block from (the one place the allocation is taken: spec 045 gives a class member another)
            int lanes;                  // what the first growth makes of `lanes`: numVertices, or 1 for a uniform array
            const CShadingState *state; // the shader's state, for the once-per-shader reports (null: every call reports)
            bool strings = false;       // the elements are string pointers: a new element holds "", not a null pointer
    };

    // Declaration point: length 0, capacity 0 and `items` items per element; the block is kept
    void arrayReset(SArrayHeader &h, int items, int n, const int *tags);

    // dst = the length (or the capacity) in elements
    void arrayQuery(float *dst, int dstStep, const SArrayHeader &h, bool capacity, int n, const int *tags);

    // Length becomes floor(length); new elements are 0 at every lane; 0 also sets the capacity to 0 and keeps the block
    void arrayResize(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env);

    // The same, and every element the array gains takes `def` at every lane (an inactive point included): `def` holds `h.items` items of `comps` floats. One body with arrayResize
    void arrayResizeDefault(SArrayHeader &h, float length, const float *def, int comps, int n, const int *tags, const SArrayEnv &env);

    // Capacity of at least floor(length) (exactly that when it grows); reserve(a, 0) of an empty array sets the capacity to 0
    void arrayReserve(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env);

    // Appends one element, `items` items taken from src (`srcStep` floats per point, 0 for a uniform operand)
    void arrayPush(SArrayHeader &h, const float *src, int srcStep, int comps, int n, const int *tags, const SArrayEnv &env);

    // dst = the last element, the length minus one; an empty array reports and gives 0 (or "")
    void arrayPop(float *dst, int dstStep, SArrayHeader &h, int comps, int n, const int *tags, const SArrayEnv &env);

    // dst[point] = element floor(idx[point]); an index outside [0, length) reads 0 (or "") and reports
    void arrayLoad(float *dst, int dstStep, const SArrayHeader &h, const float *idx, int idxStep, int comps, bool strings, int n, const int *tags, const CShadingState *state);
    // array[floor(idx[point])] = src[point]; an index outside [0, length) writes nothing and reports
    void arrayStore(SArrayHeader &h, const float *idx, int idxStep, const float *src, int srcStep, int comps, int n, const int *tags, const CShadingState *state);

    // dst = src: the destination takes the source's length, the active points their values
    void arrayAssign(SArrayHeader &dst, const SArrayHeader &src, int comps, int n, const int *tags, const SArrayEnv &env);
    // dst = a fixed array of `length` elements (`srcStep` floats per point; the source array's elements are `comps` items)
    void arrayFill(SArrayHeader &dst, const float *src, int srcStep, int length, int comps, int n, const int *tags, const SArrayEnv &env);
    // a fixed array of `length` elements = src when the lengths are equal; otherwise the destination is left alone and the copy error is reported
    void arrayDrain(float *dst, int dstStep, int length, const SArrayHeader &src, int comps, int n, const int *tags, const CShadingState *state);

    // dst[point] = 1 when the two arrays have the same length and every element is equal, else 0. A side whose `*Length` is below 0 is a header; any other
    // is a fixed array of that many elements (`*Step` floats per point). Different lengths give 0 without reading an element.
    void arrayRCompare(float *dst, int dstStep, const void *a, int aStep, int aLength, const void *b, int bStep, int bLength, int comps, bool strings, int n, const int *tags);

    // The strings' flavour of the above: the element is a pointer (comps = sizeof(char *) / sizeof(float)); `step`s are in floats like the others
    inline constexpr int kStringComps = (int)(sizeof(char *) / sizeof(float));

} // namespace libshader

/* The entries of the JIT's code (spec 044, phase 5): thin wrappers over the functions above, so the interpreter and the .slo run one body each
 * (FR-016). Each takes the operands as the other op_* of rslOps.h do: a pointer and a step per point in items of the element type (0 for a uniform
 * operand), the array length in elements, the point count and the tags (null: every point active). The shader's state, for the error report, is the
 * thread's active context's. The names are found at bind time like every op_* function (CLAUDE.md gotcha 3): they are exported by libRSLRuntime and
 * Rsl2_JitSymbols checks it.
 */
#ifdef __cplusplus
extern "C" {
#endif

void op_chkloadf(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags);
void op_chkloadv(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags);
void op_chkloadm(float *dst, int dstStep, const float *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags);
void op_chkloads(char **dst, int dstStep, char *const *arr, int arrStep, const float *idx, int idxStep, int length, int n, const int *tags);

void op_chkstoref(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_chkstorev(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_chkstorem(float *arr, int arrStep, const float *idx, int idxStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_chkstores(char **arr, int arrStep, const float *idx, int idxStep, char *const *src, int srcStep, int length, int n, const int *tags);

void op_chkindex(float *dst, int dstStep, const float *i, int iStep, const float *j, int jStep, int inner, int n, const int *tags);

void op_acopyf(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_acopyv(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_acopym(float *dst, int dstStep, const float *src, int srcStep, int length, int n, const int *tags);
void op_acopys(char **dst, int dstStep, char *const *src, int srcStep, int length, int n, const int *tags);

void op_acmpf(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags);
void op_acmpv(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags);
void op_acmpm(float *dst, int dstStep, const float *a, int aStep, const float *b, int bStep, int length, int n, const int *tags);
void op_acmps(float *dst, int dstStep, char *const *a, int aStep, char *const *b, int bStep, int length, int n, const int *tags);

/* The entries of the resizable array's opcodes (spec 044, phase 10), one per opcode of scriptOpcodes.h: the .slo runs the functions of the interpreter's
 * macros. `arrStep` is the step of the array's operand: 0 for a uniform array, non-zero for one with varying elements (which makes the header's `lanes`
 * the point count `n`, as the interpreter's `operandVaryingStep != 0 ? numVertices : 1`); `arr` is the header slot (an SArrayHeader). The thread memory
 * of a growth and the shader's state are the thread's active context's. A string operand's step is in pointers; a uniform or collapsed instruction
 * comes with n = 1. A point whose tag is not 0 is passive.
 */
void op_rareset(void *arr, const float *items, int n, const int *tags);
/* op_raresize and op_rareserve (the two opcodes that carry no element type in their text) take `elem` after the length: the floats of one item of the array's
 * element type, 1, 3 or 16, or -1 for a string array (the engine's kStringComps pointers' worth, and every new element is ""). The block's size and the clearing of new
 * elements depend on it (it was missing before the follow-up of Phase 11 and a colour, point or matrix array got a third or a sixteenth of its block) */
void op_raresize(void *arr, int arrStep, const float *len, int elem, int n, const int *tags);
void op_rareserve(void *arr, int arrStep, const float *len, int elem, int n, const int *tags);
void op_ralength(float *dst, int dstStep, const void *arr, int n, const int *tags);
void op_racapacity(float *dst, int dstStep, const void *arr, int n, const int *tags);

#define OP_RA_FAMILIES(_suffix, _ptr)                                                                                         \
    void op_rapush##_suffix(void *arr, int arrStep, const _ptr *src, int srcStep, int n, const int *tags);                    \
    void op_rapop##_suffix(_ptr *dst, int dstStep, void *arr, int arrStep, int n, const int *tags);                           \
    void op_raload##_suffix(_ptr *dst, int dstStep, const void *arr, const float *idx, int idxStep, int n, const int *tags);  \
    void op_rastore##_suffix(void *arr, const float *idx, int idxStep, const _ptr *src, int srcStep, int n, const int *tags); \
    void op_racopy##_suffix(void *dst, int dstStep, const void *src, int n, const int *tags);                                 \
    void op_rafill##_suffix(void *dst, int dstStep, const _ptr *src, int srcStep, int length, int n, const int *tags);        \
    void op_radrain##_suffix(_ptr *dst, int dstStep, int length, const void *src, int n, const int *tags);                    \
    void op_racmp##_suffix(float *dst, int dstStep, const void *a, int aStep, int aLength, const void *b, int bStep, int bLength, int n, const int *tags)

typedef float OrRaFloatItem;  /* an element's items are floats ... */
typedef char *OrRaStringItem; /* ... or string pointers (typedefs, so that `const _ptr *` is a pointer to a const item) */
OP_RA_FAMILIES(f, OrRaFloatItem);
OP_RA_FAMILIES(v, OrRaFloatItem);
OP_RA_FAMILIES(m, OrRaFloatItem);
OP_RA_FAMILIES(s, OrRaStringItem);
#undef OP_RA_FAMILIES

/* raresizedef{f,v,m,s} arr len def (spec 044, Phase 11): as op_raresize, every new element takes `def` (the array's `items` items) at every lane. `def` is uniform */
void op_raresizedeff(void *arr, int arrStep, const float *len, const OrRaFloatItem *def, int n, const int *tags);
void op_raresizedefv(void *arr, int arrStep, const float *len, const OrRaFloatItem *def, int n, const int *tags);
void op_raresizedefm(void *arr, int arrStep, const float *len, const OrRaFloatItem *def, int n, const int *tags);
void op_raresizedefs(void *arr, int arrStep, const float *len, const OrRaStringItem *def, int n, const int *tags);

#ifdef __cplusplus
}
#endif

#endif // ARRAYOPS_H
