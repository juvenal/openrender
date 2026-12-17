/**
 * Project: openRender
 *
 * File: treeField.h
 *
 * Description:
 *   The tree field of a cell (spec 042, data-model.md section 4, research R2; D20: material per cell). The closure trees, the geometry and the opacity a Bxdf's shading
 *   left at the vertices of a cell's grid, kept after the shading so that a visibility sample can be lit later at its own point: P, Ng and I (camera space), the folded
 *   opacity Oi = Os * presence and the holdout weight of each vertex, and a copy of its closure tree, at each of numKeys time keys. numKeys is 1 (a cell shaded once, a frame
 *   static for shading), 2 (the second-stage form: the shutter-open and the shutter-close shading of a moving grid) or 17 (the strata of a frame that is not static, key k at
 *   t = k / 16). No other count exists.
 *
 *   A key is written once, by the thread that shades that key (under the cell entry's lock), and is read-only after: the writer's lock release and the reader's acquire of the
 *   entry's state publish it. Every key has an arena of its own (the copies of its trees), so two keys of one field may be written by two threads at the same time. The arenas
 *   are freed with the field; a key's first page is sized from its first tree (closureTreeCopyBytes x the number of vertices), not the zone's megabyte (spec 042, converge). A field allocates the storage of a key when the key is first written, so a field no capture ever wrote (a Surface object, a classic frame) costs
 *   its key table only. No renderer-core symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TREEFIELD_H
#define TREEFIELD_H

#include <vector>

#include "libshader/closures/closureAbi.h"
#include "common/memory.h"

class CTreeField {
    public:
        static bool validNumKeys(int numKeys) { return numKeys == 1 || numKeys == 2 || numKeys == 17; }
        // 17 with strata, else 2 for the second-stage form, else 1
        static int numKeysFor(bool strata, bool secondStage) { return strata ? 17 : (secondStage ? 2 : 1); }

        // The number of fields alive in the process (a test seam: a direct frame frees every field with its grid)
        static int liveFields();

        CTreeField(int numVertices, int numKeys);
        ~CTreeField();
        CTreeField(const CTreeField &) = delete;
        CTreeField &operator=(const CTreeField &) = delete;

        int numVertices() const { return vertices; }
        int numKeys() const { return keys; }
        // The shutter fraction key k stands for
        float keyTime(int key) const { return keys <= 1 ? 0.0f : (float)key / (float)(keys - 1); }

        // True once key `key` was written (the capture saw at least one vertex of it)
        bool hasKey(int key) const { return key >= 0 && key < keys && data[(size_t)key].filled; }

        // One vertex of one key: the tree is copied (closureTreeCopy, into the key's arena; a null tree stays null), the rest by value
        void set(int key, int vertex, const OrClosureNode *tree, const float P[3], const float Ng[3], const float I[3], const float Oi[3], float holdout);

        const OrClosureNode *tree(int key, int vertex) const { return hasKey(key) ? data[(size_t)key].trees[(size_t)vertex] : nullptr; }
        const float *P(int key, int vertex) const { return at(key, vertex, &KeyData::P, 3); }
        const float *Ng(int key, int vertex) const { return at(key, vertex, &KeyData::Ng, 3); }
        const float *I(int key, int vertex) const { return at(key, vertex, &KeyData::I, 3); }
        const float *Oi(int key, int vertex) const { return at(key, vertex, &KeyData::Oi, 3); }
        float holdout(int key, int vertex) const { return hasKey(key) ? data[(size_t)key].holdout[(size_t)vertex] : 0.0f; }
        // True when key `key` was written and every vertex of the field has a holdout of at least 1 there (M7: a full holdout, which the hider treats as a matte)
        bool fullHoldout(int key) const { return hasKey(key) && data[(size_t)key].fullHoldoutVertices == vertices; }

    private:
        struct KeyData {
                bool filled = false;
                std::vector<float> P, Ng, I, Oi, holdout;
                std::vector<const OrClosureNode *> trees;
                CMemPage *arena = nullptr; // the page the next copy is made on (closureTreeCopy moves it forward)
                CMemPage *first = nullptr; // the first page of the key's chain, the one memoryTini() takes
                int fullHoldoutVertices = 0; // the number of vertices whose holdout is at least 1
        };

        const float *at(int key, int vertex, std::vector<float> KeyData::*member, int stride) const {
            static const float zero[3] = {0, 0, 0};
            return hasKey(key) ? (data[(size_t)key].*member).data() + (size_t)vertex * stride : zero;
        }

        int vertices;
        int keys;
        std::vector<KeyData> data;
};

#endif
