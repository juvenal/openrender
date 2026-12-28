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

#include <algorithm>
#include <math.h>
#include <string.h>
#include <type_traits>

#include "common/diagnostics.h"
#include "common/memory.h"
#include "common/rslArrayLimits.h"
#include "shader.h"
#include "shading.h"

static_assert(sizeof(libshader::SArrayHeader) == 32, "the compiler writes 32 as the size of a resizable array's header slot (llvmEmitter.cpp: kResizableHeaderBytes)");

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

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The resizable array (see arrayOps.h)
    // ---------------------------------------------------------------------------------------------------------------------------------
    namespace {

        bool anyActive(int n, const int *tags) {
            for (int i = 0; i < n; ++i)
                if (ACTIVE(tags, i))
                    return true;
            return false;
        }

        // The state's shader name for a report, and whether this is the first report of `kind` for its description
        bool firstReport(const CShadingState *state, unsigned kind, const char *&name) {
            const CShaderInstance *running = state != nullptr ? state->currentShaderInstance : nullptr;
            const CShader *description = running != nullptr ? running->shaderDescription() : nullptr;
            name = running != nullptr ? const_cast<CShaderInstance *>(running)->getName() : "?";
            return description == nullptr || description->firstArrayError(kind);
        }

        void reportPop(const CShadingState *state) {
            const char *name;
            if (firstReport(state, CShader::ARRAY_ERROR_POP, name))
                warning(CODE_RANGE, "%s: pop of an empty array\n", name);
        }

        void reportBadLength(const CShadingState *state, float length) {
            const char *name;
            if (firstReport(state, CShader::ARRAY_ERROR_LENGTH, name))
                warning(CODE_RANGE, "%s: array length %g is not valid\n", name, (double)length);
        }

        void reportLimit(const CShadingState *state, double length) {
            const char *name;
            if (firstReport(state, CShader::ARRAY_ERROR_LIMIT, name))
                warning(CODE_RANGE, "%s: array length %.0f is over the limit of %d\n", name, length, kMaxResizableLength);
        }

        void reportCopy(const CShadingState *state, int from, int to) {
            const char *name;
            if (firstReport(state, CShader::ARRAY_ERROR_COPY, name))
                warning(CODE_RANGE, "%s: cannot copy an array of length %d to one of length %d\n", name, from, to);
        }

        // The most one growth may take from the thread memory (ralloc() takes an int)
        constexpr size_t kMaxBlockBytes = (size_t)1 << 30;

        inline int itemsOf(const SArrayHeader &h) {
            return h.items > 0 ? h.items : 1;
        }

        // The lane a point reads and writes: the point itself in a varying array, lane 0 in a uniform one
        inline int laneOf(const SArrayHeader &h, int p) {
            return (h.lanes > 1 && p < h.lanes) ? p : 0;
        }

        inline float *itemAddress(const SArrayHeader &h, int comps, int element, int item, int lane) {
            return (float *)h.data + (((size_t)element * itemsOf(h) + item) * (size_t)(h.lanes > 0 ? h.lanes : 1) + lane) * comps;
        }

        // Elements [from, to) read 0 (or "") at every lane
        void clearElements(const SArrayHeader &h, int from, int to, int comps, bool strings) {
            if (h.data == nullptr || to <= from)
                return;
            const size_t floatsPerElement = (size_t)itemsOf(h) * (size_t)(h.lanes > 0 ? h.lanes : 1) * comps;
            float *start = (float *)h.data + (size_t)from * floatsPerElement;
            const size_t count = (size_t)(to - from) * floatsPerElement;
            if (!strings) {
                memset(start, 0, count * sizeof(float));
                return;
            }
            char **pointers = (char **)start;
            for (size_t k = 0; k < count / kStringComps; ++k)
                pointers[k] = kEmptyString;
        }

        // Makes room for `needed` elements (never above the limit: the caller has checked). A growth that crosses `allocated` takes a new block from the thread
        // memory, copies the used part and leaves the rest 0; the old block stays until the execution's bracket closes. `exact` takes the capacity as asked
        // (reserve); otherwise it is min(limit, max(needed, 2 * capacity, 8)). This is the one place a block is taken.
        bool ensureCapacity(SArrayHeader &h, int needed, bool exact, int comps, const SArrayEnv &env) {
            if (needed <= h.capacity)
                return true;
            int capacity = needed;
            if (!exact) {
                capacity = std::max(std::max(needed, 2 * h.capacity), kMinResizableCapacity);
                capacity = std::min(capacity, kMaxResizableLength);
            }
            if (h.items <= 0)
                h.items = 1;
            if (h.lanes <= 0)
                h.lanes = env.lanes > 0 ? env.lanes : 1;
            if (capacity > h.allocated) {
                const size_t floatsPerElement = (size_t)h.items * (size_t)h.lanes * comps;
                const size_t bytes = (size_t)capacity * floatsPerElement * sizeof(float);
                if (bytes > kMaxBlockBytes) {
                    // a block ralloc() cannot take: the same answer as a length over the limit
                    reportLimit(env.state, (double)needed);
                    return false;
                }
                void *block = ralloc((int)bytes, env.memory);
                const size_t used = (size_t)h.length * floatsPerElement * sizeof(float);
                SArrayHeader fresh = h;
                fresh.data = block;
                clearElements(fresh, 0, capacity, comps, env.strings);
                if (h.data != nullptr && used > 0)
                    memcpy(block, h.data, used);
                h.data = block;
                h.allocated = capacity;
            }
            h.capacity = capacity;
            return true;
        }

        // A length given to resize or reserve: false (and reported) when it is not valid, or above the limit
        bool checkLength(float length, const CShadingState *state, int &value) {
            if (!(length >= 0.0f)) {
                reportBadLength(state, length);
                return false;
            }
            const double rounded = floor((double)length);
            if (rounded > (double)kMaxResizableLength) {
                reportLimit(state, rounded);
                return false;
            }
            value = (int)rounded;
            return true;
        }

        // `length` elements, the new ones 0 at every lane; false (the array unchanged) when the block cannot be had
        bool setLength(SArrayHeader &h, int length, int comps, const SArrayEnv &env) {
            if (length == 0) {
                h.length = 0;
                h.capacity = 0;
                return true;
            }
            if (length > h.length) {
                if (!ensureCapacity(h, length, false, comps, env))
                    return false;
                clearElements(h, h.length, length, comps, env.strings);
            }
            h.length = length;
            return true;
        }

        inline void copyItem(float *to, const float *from, int comps) {
            for (int c = 0; c < comps; ++c)
                to[c] = from[c];
        }

        inline void clearItem(float *to, int comps, bool strings) {
            if (strings) {
                *(char **)to = kEmptyString;
                return;
            }
            for (int c = 0; c < comps; ++c)
                to[c] = 0.0f;
        }

        // The address of item `item` of element `i` of one side of a comparison, at point p
        struct SSide {
                const SArrayHeader *header = nullptr; // a header, or
                const float *fixed = nullptr;         // a fixed array, `step` floats per point
                int step = 0;
                int length = 0;
        };

        // `items` is the items of an element (the member's count in a leaf of an array of structs): a fixed side holds them element-major as a header does
        inline const float *sideItem(const SSide &s, int comps, int items, int element, int item, int p) {
            if (s.header != nullptr)
                return itemAddress(*s.header, comps, element, item, laneOf(*s.header, p));
            return s.fixed + (size_t)p * s.step + ((size_t)element * items + item) * comps;
        }

    } // namespace

    void arrayReset(SArrayHeader &h, int items, int n, const int *tags) {
        if (!anyActive(n, tags))
            return;
        if (h.data != nullptr && h.items != items) {
            // the shape of the element changed: the block does not fit
            h.data = nullptr;
            h.allocated = 0;
            h.lanes = 0;
        }
        h.length = 0;
        h.capacity = 0;
        h.items = items;
    }

    void arrayQuery(float *dst, int dstStep, const SArrayHeader &h, bool capacity, int n, const int *tags) {
        const float value = (float)(capacity ? h.capacity : h.length);
        for (int p = 0; p < n; ++p)
            if (ACTIVE(tags, p))
                *STEP(dst, dstStep, p) = value;
    }

    namespace {
        // The one body of resize and of resize with a default (spec 044, Phase 11): the length changes as arrayResize says, then, when `def` is given, every element the
        // array gained takes it, at every lane (an inactive point included: it may become active later and must read the default, not 0). The fill is the last step
        void resizeBody(SArrayHeader &h, float length, const float *def, int comps, int n, const int *tags, const SArrayEnv &env) {
            if (!anyActive(n, tags))
                return;
            int value = 0;
            if (!checkLength(length, env.state, value))
                return;
            const int before = h.length;
            if (!setLength(h, value, comps, env) || def == nullptr || h.length <= before)
                return;
            const int items = itemsOf(h);
            const int lanes = h.lanes > 0 ? h.lanes : 1;
            for (int i = before; i < h.length; ++i)
                for (int k = 0; k < items; ++k)
                    for (int lane = 0; lane < lanes; ++lane)
                        copyItem(itemAddress(h, comps, i, k, lane), def + (size_t)k * comps, comps);
        }
    } // namespace

    void arrayResize(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env) {
        resizeBody(h, length, nullptr, comps, n, tags, env);
    }

    void arrayResizeDefault(SArrayHeader &h, float length, const float *def, int comps, int n, const int *tags, const SArrayEnv &env) {
        resizeBody(h, length, def, comps, n, tags, env);
    }

    void arrayReserve(SArrayHeader &h, float length, int comps, int n, const int *tags, const SArrayEnv &env) {
        if (!anyActive(n, tags))
            return;
        int value = 0;
        if (!checkLength(length, env.state, value))
            return;
        if (value == 0) {
            if (h.length == 0)
                h.capacity = 0; // an empty array is reclaimed: its block serves the next growth
            return;
        }
        if (value > h.capacity)
            (void)ensureCapacity(h, value, true, comps, env);
    }

    void arrayPush(SArrayHeader &h, const float *src, int srcStep, int comps, int n, const int *tags, const SArrayEnv &env) {
        if (!anyActive(n, tags))
            return;
        if (h.length >= kMaxResizableLength) {
            reportLimit(env.state, (double)h.length + 1.0);
            return;
        }
        if (!ensureCapacity(h, h.length + 1, false, comps, env))
            return;
        clearElements(h, h.length, h.length + 1, comps, env.strings);
        const int items = itemsOf(h);
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            const float *from = STEP(src, srcStep, p);
            const int lane = laneOf(h, p);
            for (int k = 0; k < items; ++k)
                copyItem(itemAddress(h, comps, h.length, k, lane), from + k * comps, comps);
        }
        h.length++;
    }

    void arrayPop(float *dst, int dstStep, SArrayHeader &h, int comps, int n, const int *tags, const SArrayEnv &env) {
        if (!anyActive(n, tags))
            return;
        if (h.length == 0) {
            reportPop(env.state);
            for (int p = 0; p < n; ++p)
                if (ACTIVE(tags, p))
                    clearItem(STEP(dst, dstStep, p), comps, env.strings);
            return;
        }
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            // an element of a leaf of a resizable array of structs holds `items` items (a member array): all of them come out
            for (int k = 0; k < itemsOf(h); ++k)
                copyItem(STEP(dst, dstStep, p) + (size_t)k * comps, itemAddress(h, comps, h.length - 1, k, laneOf(h, p)), comps);
        }
        h.length--;
    }

    void arrayLoad(float *dst, int dstStep, const SArrayHeader &h, const float *idx, int idxStep, int comps, bool strings, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            float *res = STEP(dst, dstStep, p);
            const float index = *STEP(idx, idxStep, p);
            const int items = itemsOf(h);
            const int k = selectElement(index, h.length * items);
            if (k < 0) {
                clearItem(res, comps, strings);
                if (!reported) {
                    reportArrayIndexError(state, index, h.length * items);
                    reported = true;
                }
            }
            else {
                copyItem(res, itemAddress(h, comps, k / items, k % items, laneOf(h, p)), comps);
            }
        }
    }

    void arrayStore(SArrayHeader &h, const float *idx, int idxStep, const float *src, int srcStep, int comps, int n, const int *tags, const CShadingState *state) {
        bool reported = false;
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            const float index = *STEP(idx, idxStep, p);
            const int items = itemsOf(h);
            const int k = selectElement(index, h.length * items);
            if (k < 0) {
                if (!reported) {
                    reportArrayIndexError(state, index, h.length * items);
                    reported = true;
                }
            }
            else {
                copyItem(itemAddress(h, comps, k / items, k % items, laneOf(h, p)), STEP(src, srcStep, p), comps);
            }
        }
    }

    void arrayAssign(SArrayHeader &dst, const SArrayHeader &src, int comps, int n, const int *tags, const SArrayEnv &env) {
        if (!anyActive(n, tags) || &dst == &src)
            return;
        const int length = src.length;
        const int items = itemsOf(dst);
        if (!setLength(dst, length, comps, env))
            return;
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            for (int i = 0; i < length; ++i)
                for (int k = 0; k < items; ++k)
                    copyItem(itemAddress(dst, comps, i, k, laneOf(dst, p)), itemAddress(src, comps, i, k, laneOf(src, p)), comps);
        }
    }

    void arrayFill(SArrayHeader &dst, const float *src, int srcStep, int length, int comps, int n, const int *tags, const SArrayEnv &env) {
        if (!anyActive(n, tags))
            return;
        if (!setLength(dst, length, comps, env))
            return;
        const int items = itemsOf(dst); // `length` is in elements: an element of a leaf of an array of structs holds the member's items
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            const float *from = STEP(src, srcStep, p);
            for (int i = 0; i < length; ++i)
                for (int k = 0; k < items; ++k)
                    copyItem(itemAddress(dst, comps, i, k, laneOf(dst, p)), from + ((size_t)i * items + k) * comps, comps);
        }
    }

    void arrayDrain(float *dst, int dstStep, int length, const SArrayHeader &src, int comps, int n, const int *tags, const CShadingState *state) {
        if (!anyActive(n, tags))
            return;
        if (src.length != length) {
            reportCopy(state, src.length, length);
            return;
        }
        const int items = itemsOf(src);
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            float *to = STEP(dst, dstStep, p);
            for (int i = 0; i < length; ++i)
                for (int k = 0; k < items; ++k)
                    copyItem(to + ((size_t)i * items + k) * comps, itemAddress(src, comps, i, k, laneOf(src, p)), comps);
        }
    }

    void arrayRCompare(float *dst, int dstStep, const void *a, int aStep, int aLength, const void *b, int bStep, int bLength, int comps, bool strings, int n, const int *tags) {
        SSide left, right;
        if (aLength < 0) {
            left.header = (const SArrayHeader *)a;
            left.length = left.header->length;
        }
        else {
            left.fixed = (const float *)a;
            left.step = aStep;
            left.length = aLength;
        }
        if (bLength < 0) {
            right.header = (const SArrayHeader *)b;
            right.length = right.header->length;
        }
        else {
            right.fixed = (const float *)b;
            right.step = bStep;
            right.length = bLength;
        }
        const int items = left.header != nullptr ? itemsOf(*left.header) : (right.header != nullptr ? itemsOf(*right.header) : 1);
        for (int p = 0; p < n; ++p) {
            if (!ACTIVE(tags, p))
                continue;
            int equal = left.length == right.length;
            for (int i = 0; equal && i < left.length; ++i) {
                for (int k = 0; equal && k < items; ++k) {
                    const float *x = sideItem(left, comps, items, i, k, p);
                    const float *y = sideItem(right, comps, items, i, k, p);
                    if (strings)
                        equal = stringsEqual(*(char *const *)x, *(char *const *)y);
                    else
                        for (int c = 0; c < comps; ++c)
                            if (!(x[c] == y[c])) {
                                equal = 0;
                                break;
                            }
                }
            }
            *STEP(dst, dstStep, p) = equal ? 1.0f : 0.0f;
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

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The resizable array's entries (spec 044, phase 10): the same functions the interpreter's opcodes call, with the operands' steps the emitter passes
// ---------------------------------------------------------------------------------------------------------------------------------------------------
namespace {
    // The thread memory and the lanes of a header: the point count for an array with varying elements, else 1
    struct RaEnv {
            CShadingContext *ctx;
            libshader::SArrayEnv env;
            RaEnv(int arrStep, int n, bool strings)
                : ctx(libshader::activeContext()),
                  env{ctx != nullptr ? ctx->threadMemory : nullEnvMemory(), arrStep != 0 ? n : 1, ctx != nullptr ? ctx->currentShadingState : nullptr, strings} {}
            static CMemPage *&nullEnvMemory() {
                static thread_local CMemPage *none = nullptr;
                return none;
            }
    };

    // A string operand steps in pointers: the engine counts the floats of a pointer
    inline int stepOf(int step, bool strings) { return strings ? step * libshader::kStringComps : step; }

    template <int Comps, bool Strings>
    struct RaFamily {
            static constexpr int kComps = Strings ? libshader::kStringComps : Comps;
            using Item = typename std::conditional<Strings, char *, float>::type;

            static void push(void *arr, int arrStep, const Item *src, int srcStep, int n, const int *tags) {
                RaEnv e(arrStep, n, Strings);
                libshader::arrayPush(*(libshader::SArrayHeader *)arr, (const float *)src, stepOf(srcStep, Strings), kComps, n, tags, e.env);
            }
            static void pop(Item *dst, int dstStep, void *arr, int arrStep, int n, const int *tags) {
                RaEnv e(arrStep, n, Strings);
                libshader::arrayPop((float *)dst, stepOf(dstStep, Strings), *(libshader::SArrayHeader *)arr, kComps, n, tags, e.env);
            }
            static void load(Item *dst, int dstStep, const void *arr, const float *idx, int idxStep, int n, const int *tags) {
                CShadingContext *ctx = libshader::activeContext();
                libshader::arrayLoad((float *)dst, stepOf(dstStep, Strings), *(const libshader::SArrayHeader *)arr, idx, idxStep, kComps, Strings, n, tags,
                                     ctx != nullptr ? ctx->currentShadingState : nullptr);
            }
            static void store(void *arr, const float *idx, int idxStep, const Item *src, int srcStep, int n, const int *tags) {
                CShadingContext *ctx = libshader::activeContext();
                libshader::arrayStore(*(libshader::SArrayHeader *)arr, idx, idxStep, (const float *)src, stepOf(srcStep, Strings), kComps, n, tags,
                                      ctx != nullptr ? ctx->currentShadingState : nullptr);
            }
            static void copy(void *dst, int dstStep, const void *src, int n, const int *tags) {
                RaEnv e(dstStep, n, Strings);
                libshader::arrayAssign(*(libshader::SArrayHeader *)dst, *(const libshader::SArrayHeader *)src, kComps, n, tags, e.env);
            }
            static void fill(void *dst, int dstStep, const Item *src, int srcStep, int length, int n, const int *tags) {
                RaEnv e(dstStep, n, Strings);
                libshader::arrayFill(*(libshader::SArrayHeader *)dst, (const float *)src, stepOf(srcStep, Strings), length, kComps, n, tags, e.env);
            }
            static void drain(Item *dst, int dstStep, int length, const void *src, int n, const int *tags) {
                CShadingContext *ctx = libshader::activeContext();
                libshader::arrayDrain((float *)dst, stepOf(dstStep, Strings), length, *(const libshader::SArrayHeader *)src, kComps, n, tags,
                                      ctx != nullptr ? ctx->currentShadingState : nullptr);
            }
            static void cmp(float *dst, int dstStep, const void *a, int aStep, int aLength, const void *b, int bStep, int bLength, int n, const int *tags) {
                libshader::arrayRCompare(dst, dstStep, a, stepOf(aStep, Strings), aLength, b, stepOf(bStep, Strings), bLength, kComps, Strings, n, tags);
            }
    };
} // namespace

void op_rareset(void *arr, const float *items, int n, const int *tags) {
    libshader::arrayReset(*(libshader::SArrayHeader *)arr, (int)*items, n, tags);
}

void op_raresize(void *arr, int arrStep, const float *len, int elem, int n, const int *tags) {
    const bool strings = elem < 0;
    RaEnv e(arrStep, n, strings);
    libshader::arrayResize(*(libshader::SArrayHeader *)arr, *len, strings ? libshader::kStringComps : elem, n, tags, e.env);
}

#define OP_RARESIZEDEF(_suffix, _comps, _strings, _ptr)                                                                                               \
    void op_raresizedef##_suffix(void *arr, int arrStep, const float *len, const _ptr *def, int n, const int *tags) {                                 \
        RaEnv e(arrStep, n, _strings);                                                                                                                \
        libshader::arrayResizeDefault(*(libshader::SArrayHeader *)arr, *len, (const float *)def, RaFamily<_comps, _strings>::kComps, n, tags, e.env); \
    }
OP_RARESIZEDEF(f, 1, false, OrRaFloatItem)
OP_RARESIZEDEF(v, 3, false, OrRaFloatItem)
OP_RARESIZEDEF(m, 16, false, OrRaFloatItem)
OP_RARESIZEDEF(s, 1, true, OrRaStringItem)
#undef OP_RARESIZEDEF

void op_rareserve(void *arr, int arrStep, const float *len, int elem, int n, const int *tags) {
    const bool strings = elem < 0;
    RaEnv e(arrStep, n, strings);
    libshader::arrayReserve(*(libshader::SArrayHeader *)arr, *len, strings ? libshader::kStringComps : elem, n, tags, e.env);
}

void op_ralength(float *dst, int dstStep, const void *arr, int n, const int *tags) {
    libshader::arrayQuery(dst, dstStep, *(const libshader::SArrayHeader *)arr, false, n, tags);
}

void op_racapacity(float *dst, int dstStep, const void *arr, int n, const int *tags) {
    libshader::arrayQuery(dst, dstStep, *(const libshader::SArrayHeader *)arr, true, n, tags);
}

#define OP_RA_FAMILY(_suffix, _comps, _strings, _ptr)                                                                                                                                \
    void op_rapush##_suffix(void *arr, int arrStep, const _ptr *src, int srcStep, int n, const int *tags) { RaFamily<_comps, _strings>::push(arr, arrStep, src, srcStep, n, tags); } \
    void op_rapop##_suffix(_ptr *dst, int dstStep, void *arr, int arrStep, int n, const int *tags) { RaFamily<_comps, _strings>::pop(dst, dstStep, arr, arrStep, n, tags); }         \
    void op_raload##_suffix(_ptr *dst, int dstStep, const void *arr, const float *idx, int idxStep, int n, const int *tags) {                                                        \
        RaFamily<_comps, _strings>::load(dst, dstStep, arr, idx, idxStep, n, tags);                                                                                                  \
    }                                                                                                                                                                                \
    void op_rastore##_suffix(void *arr, const float *idx, int idxStep, const _ptr *src, int srcStep, int n, const int *tags) {                                                       \
        RaFamily<_comps, _strings>::store(arr, idx, idxStep, src, srcStep, n, tags);                                                                                                 \
    }                                                                                                                                                                                \
    void op_racopy##_suffix(void *dst, int dstStep, const void *src, int n, const int *tags) { RaFamily<_comps, _strings>::copy(dst, dstStep, src, n, tags); }                       \
    void op_rafill##_suffix(void *dst, int dstStep, const _ptr *src, int srcStep, int length, int n, const int *tags) {                                                              \
        RaFamily<_comps, _strings>::fill(dst, dstStep, src, srcStep, length, n, tags);                                                                                               \
    }                                                                                                                                                                                \
    void op_radrain##_suffix(_ptr *dst, int dstStep, int length, const void *src, int n, const int *tags) {                                                                          \
        RaFamily<_comps, _strings>::drain(dst, dstStep, length, src, n, tags);                                                                                                       \
    }                                                                                                                                                                                \
    void op_racmp##_suffix(float *dst, int dstStep, const void *a, int aStep, int aLength, const void *b, int bStep, int bLength, int n, const int *tags) {                          \
        RaFamily<_comps, _strings>::cmp(dst, dstStep, a, aStep, aLength, b, bStep, bLength, n, tags);                                                                                \
    }

OP_RA_FAMILY(f, 1, false, OrRaFloatItem)
OP_RA_FAMILY(v, 3, false, OrRaFloatItem)
OP_RA_FAMILY(m, 16, false, OrRaFloatItem)
OP_RA_FAMILY(s, 1, true, OrRaStringItem)
#undef OP_RA_FAMILY
