/**
 * Project: openRender
 *
 * File: treeField.cpp
 *
 * Description:
 *   See treeField.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "treeField.h"

#include <atomic>
#include <algorithm>
#include <cassert>
#include <cstring>

#include "libshader/closures/closureTree.h"

namespace {
    std::atomic<int> liveFieldCount{0};
    constexpr size_t kMinPageBytes = 4096;
}

int CTreeField::liveFields() {
    return liveFieldCount.load();
}

CTreeField::CTreeField(int numVertices, int numKeys) : vertices(numVertices), keys(numKeys), data((size_t)(validNumKeys(numKeys) ? numKeys : 1)) {
    assert(validNumKeys(numKeys));
    if (!validNumKeys(numKeys))
        keys = 1;
    liveFieldCount++;
}

CTreeField::~CTreeField() {
    liveFieldCount--;
    for (KeyData &k : data)
        if (k.first != nullptr)
            memoryTini(k.first);
}

void CTreeField::set(int key, int vertex, const OrClosureNode *tree, const float P[3], const float Ng[3], const float I[3], const float Oi[3], float holdout) {
    assert(key >= 0 && key < keys && vertex >= 0 && vertex < vertices);
    if (key < 0 || key >= keys || vertex < 0 || vertex >= vertices)
        return;
    KeyData &k = data[(size_t)key];
    if (!k.filled) {
        k.P.assign((size_t)vertices * 3, 0.0f);
        k.Ng.assign((size_t)vertices * 3, 0.0f);
        k.I.assign((size_t)vertices * 3, 0.0f);
        k.Oi.assign((size_t)vertices * 3, 0.0f);
        k.holdout.assign((size_t)vertices, 0.0f);
        k.trees.assign((size_t)vertices, nullptr);
        // the first page holds the copies of every vertex of the key at the size of this vertex's tree (the trees of one grid have one shape in practice); a tree that
        // does not fit later makes its own page below, never a megabyte of the zone's
        const size_t need = openrender::shading::closureTreeCopyBytes(tree);
        k.first = k.arena = memoryNewPageExact((int)std::max<size_t>(need * (size_t)vertices, kMinPageBytes));
        k.filled = true;
    }
    std::memcpy(&k.P[(size_t)vertex * 3], P, 3 * sizeof(float));
    std::memcpy(&k.Ng[(size_t)vertex * 3], Ng, 3 * sizeof(float));
    std::memcpy(&k.I[(size_t)vertex * 3], I, 3 * sizeof(float));
    std::memcpy(&k.Oi[(size_t)vertex * 3], Oi, 3 * sizeof(float));
    if (k.holdout[(size_t)vertex] >= 1.0f)
        --k.fullHoldoutVertices;
    if (holdout >= 1.0f)
        ++k.fullHoldoutVertices;
    k.holdout[(size_t)vertex] = holdout;
    const size_t need = openrender::shading::closureTreeCopyBytes(tree);
    if (need > (size_t)k.arena->availableSize) {
        // chain an exact page (ralloc would take the zone's megabyte) for this and the vertices still to come at this size
        CMemPage *page = memoryNewPageExact((int)std::max(need * (size_t)(vertices - vertex), kMinPageBytes));
        page->prev = k.arena;
        k.arena->next = page;
        k.arena = page;
    }
    k.trees[(size_t)vertex] = openrender::shading::closureTreeCopy(tree, k.arena);
}
