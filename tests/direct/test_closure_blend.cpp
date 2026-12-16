/*
 * Spec 042, Phase 2 (T037), ClosureBlend_*: the corner rule's pure function closureTreeBlend (FR-031, research R9, contracts/visibility-samples.md section 6).
 * A pure function: no context, no session.
 *
 *   Equal           equal trees give the same tree bit for bit; weights (1, 0, 0, 0) give corner 0 exactly (ShadingInterpolation "constant")
 *   Blend           LERP floats and colours, NORMAL normals stay unit, PICK for eta, distribution and flags from the corner of greatest weight (ties: the lowest index)
 *   ZeroNormal      a zero normal sum takes the corner of greatest weight
 *   ShapeChoice     differing shapes choose a corner with the expected frequencies over a key grid; the same u gives the same corner
 *   NullShape       a null tree counts as a shape (all null gives null)
 *   EightCorners    m of 4 and of 8 (two time keys)
 *   NoDescriptor    a component with no descriptor makes the shapes differ
 *
 * Red on the Phase 1 tree: does not compile (closureBlend.h).
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "closureBlend.h"
#include "closureBuiltins.h"
#include "closureRegistry.h"
#include "closureTree.h"
#include "common/memory.h"
#include "directHarness.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    const float kOne[3] = {1, 1, 1};

    const OrClosureNode *diffuse(ClosureTreeBuilder &b, const float N[3], const float w[3] = kOne) {
        ClosureDiffuseBlock d;
        std::memcpy(d.N, N, sizeof(d.N));
        return b.component(kClosureDiffuse, w, &d, sizeof(d));
    }
    const OrClosureComponent *asComponent(const OrClosureNode *n) { return (const OrClosureComponent *)n; }
    const ClosureDiffuseBlock *diffuseBlock(const OrClosureNode *n) { return (const ClosureDiffuseBlock *)(asComponent(n) + 1); }

    bool sameBytes(const OrClosureNode *a, const OrClosureNode *b, size_t bytes) { return std::memcmp(a, b, bytes) == 0; }

    void sectionEqual() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float N[3] = {0.0f, 0.6f, 0.8f};
        const float w[3] = {0.3f, 0.5f, 0.7f};
        const OrClosureNode *t = diffuse(b, N, w);
        const OrClosureNode *trees[4] = {t, diffuse(b, N, w), diffuse(b, N, w), diffuse(b, N, w)};
        const float wts[4] = {0.1f, 0.2f, 0.3f, 0.4f};
        const OrClosureNode *out = closureTreeBlend(4, trees, wts, 0.5f, arena);
        DR_CHECK(out != nullptr && out->id == kClosureDiffuse);
        if (out != nullptr) {
            DR_CHECK_BITS(asComponent(out)->w[0], w[0]);
            DR_CHECK_BITS(asComponent(out)->w[1], w[1]);
            DR_CHECK_BITS(asComponent(out)->w[2], w[2]);
            for (int k = 0; k < 3; ++k)
                DR_CHECK_BITS(diffuseBlock(out)->N[k], N[k]);
        }
        // (1, 0, 0, 0): corner 0 exactly, whatever the other corners hold
        const float M[3] = {1, 0, 0};
        const OrClosureNode *other[4] = {t, diffuse(b, M), diffuse(b, M), diffuse(b, M)};
        const float corner0[4] = {1, 0, 0, 0};
        const OrClosureNode *c0 = closureTreeBlend(4, other, corner0, 0.9f, arena);
        DR_CHECK(c0 != nullptr);
        if (c0 != nullptr) {
            for (int k = 0; k < 3; ++k) {
                DR_CHECK_BITS(diffuseBlock(c0)->N[k], N[k]);
                DR_CHECK_BITS(asComponent(c0)->w[k], w[k]);
            }
        }
        (void)sameBytes;
    }

    void sectionBlend() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        // diffuse: N blends and is renormalised; the colour weight blends linearly
        const float N0[3] = {1, 0, 0}, N1[3] = {0, 1, 0};
        const float w0[3] = {1, 0, 0}, w1[3] = {0, 1, 0};
        const OrClosureNode *trees[4] = {diffuse(b, N0, w0), diffuse(b, N1, w1), diffuse(b, N0, w0), diffuse(b, N1, w1)};
        const float wts[4] = {0.5f, 0.5f, 0.0f, 0.0f};
        const OrClosureNode *out = closureTreeBlend(4, trees, wts, 0.3f, arena);
        DR_CHECK(out != nullptr);
        if (out != nullptr) {
            const float *n = diffuseBlock(out)->N;
            DR_CHECK_NEAR(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1.0, 1e-6); // NORMAL stays unit
            DR_CHECK_NEAR(n[0], std::sqrt(0.5), 1e-6);
            DR_CHECK_NEAR(asComponent(out)->w[0], 0.5, 1e-6); // LERP of the weight colour
            DR_CHECK_NEAR(asComponent(out)->w[1], 0.5, 1e-6);
        }
        // microfacet: alpha LERP, eta and the distribution PICK the corner of greatest weight; a tie goes to the lowest index
        const char *ggx = internClosureString("ggx"), *beckmann = internClosureString("beckmann");
        ClosureMicrofacetBlock m0 = {ggx, {0, 0, 1}, 0.2f, 1.5f, kMicrofacetReflect};
        ClosureMicrofacetBlock m1 = {beckmann, {0, 0, 1}, 0.6f, 2.0f, kMicrofacetReflect};
        const OrClosureNode *mt[4] = {b.component(kClosureMicrofacet, kOne, &m0, sizeof(m0)), b.component(kClosureMicrofacet, kOne, &m1, sizeof(m1)),
                                      b.component(kClosureMicrofacet, kOne, &m0, sizeof(m0)), b.component(kClosureMicrofacet, kOne, &m1, sizeof(m1))};
        const float heavy1[4] = {0.2f, 0.6f, 0.1f, 0.1f};
        const OrClosureNode *o1 = closureTreeBlend(4, mt, heavy1, 0.1f, arena);
        DR_CHECK(o1 != nullptr);
        if (o1 != nullptr) {
            const ClosureMicrofacetBlock *mb = (const ClosureMicrofacetBlock *)(asComponent(o1) + 1);
            DR_CHECK_NEAR(mb->alpha, 0.2 * 0.2 + 0.6 * 0.6 + 0.1 * 0.2 + 0.1 * 0.6, 1e-6);
            DR_CHECK_BITS(mb->eta, 2.0f);     // corner 1 has the greatest weight
            DR_CHECK(mb->distribution == beckmann);
        }
        const float tie[4] = {0.25f, 0.25f, 0.25f, 0.25f};
        const OrClosureNode *o2 = closureTreeBlend(4, mt, tie, 0.1f, arena);
        DR_CHECK(o2 != nullptr);
        if (o2 != nullptr) {
            const ClosureMicrofacetBlock *mb = (const ClosureMicrofacetBlock *)(asComponent(o2) + 1);
            DR_CHECK_BITS(mb->eta, 1.5f); // a tie: the lowest index
            DR_CHECK(mb->distribution == ggx);
        }
    }

    void sectionZeroNormal() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float Na[3] = {0, 0, 1}, Nb[3] = {0, 0, -1};
        const OrClosureNode *trees[4] = {diffuse(b, Na), diffuse(b, Nb), diffuse(b, Na), diffuse(b, Nb)};
        const float wts[4] = {0.5f, 0.5f, 0.0f, 0.0f}; // the normals cancel
        const OrClosureNode *out = closureTreeBlend(4, trees, wts, 0.3f, arena);
        DR_CHECK(out != nullptr);
        if (out != nullptr) {
            const float *n = diffuseBlock(out)->N;
            DR_CHECK_NEAR(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1.0, 1e-6);
            DR_CHECK_BITS(n[2], 1.0f); // the corner of greatest weight, a tie: corner 0
        }
    }

    void sectionShapeChoice() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float N[3] = {0, 0, 1};
        const float half[3] = {0.5f, 0.5f, 0.5f};
        // corner 0 is a diffuse lobe, corners 1 to 3 diffuse + transparent: different shapes
        const OrClosureNode *plain = diffuse(b, N);
        const OrClosureNode *glassy = b.add(diffuse(b, N), b.component(kClosureTransparent, half, nullptr, 0));
        const OrClosureNode *trees[4] = {plain, glassy, glassy, glassy};
        const float wts[4] = {0.1f, 0.2f, 0.3f, 0.4f}; // unequal: an equal-weight pick (the T063 mutation) puts corner 0 at 0.25
        int fromCorner0 = 0;
        const int grid = 4000;
        for (int i = 0; i < grid; ++i) {
            const float u = (i + 0.5f) / grid;
            const OrClosureNode *out = closureTreeBlend(4, trees, wts, u, arena);
            DR_CHECK(out != nullptr);
            if (out == plain || (out != nullptr && out->id == kClosureDiffuse))
                ++fromCorner0;
            // the same u gives the same corner, whatever the call order
            const OrClosureNode *again = closureTreeBlend(4, trees, wts, u, arena);
            DR_CHECK((again == nullptr) == (out == nullptr) && (again == nullptr || again->id == out->id));
        }
        DR_CHECK_NEAR((double)fromCorner0 / grid, 0.1, 1.0 / grid + 1e-9); // the cumulative slot of corner 0 is [0, 0.1)
    }

    void sectionNullShape() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float N[3] = {0, 0, 1};
        const OrClosureNode *none[4] = {nullptr, nullptr, nullptr, nullptr};
        const float wts[4] = {0.25f, 0.25f, 0.25f, 0.25f};
        DR_CHECK(closureTreeBlend(4, none, wts, 0.4f, arena) == nullptr);
        // a null corner is a shape of its own: a mix of null and a tree chooses a corner, and a chosen null stays null
        const OrClosureNode *mixed[4] = {nullptr, diffuse(b, N), diffuse(b, N), diffuse(b, N)};
        DR_CHECK(closureTreeBlend(4, mixed, wts, 0.1f, arena) == nullptr);    // slot of corner 0
        DR_CHECK(closureTreeBlend(4, mixed, wts, 0.9f, arena) != nullptr);    // slot of corner 3
    }

    void sectionEightCorners() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        const float N0[3] = {1, 0, 0}, N1[3] = {0, 1, 0};
        const OrClosureNode *trees[8];
        for (int k = 0; k < 8; ++k)
            trees[k] = diffuse(b, k < 4 ? N0 : N1);
        float wts[8];
        for (int k = 0; k < 8; ++k)
            wts[k] = k < 4 ? 0.0625f : 0.1875f; // sums to 1: 4 * 0.0625 + 4 * 0.1875
        const OrClosureNode *out = closureTreeBlend(8, trees, wts, 0.2f, arena);
        DR_CHECK(out != nullptr);
        if (out != nullptr) {
            const float *n = diffuseBlock(out)->N;
            DR_CHECK_NEAR(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1.0, 1e-6);
            DR_CHECK_NEAR(n[1] / n[0], 3.0, 1e-5); // 0.75 : 0.25 before the renormalisation
        }
    }

    void sectionNoDescriptor() {
        CMemPage *arena;
        memoryInit(arena);
        ClosureTreeBuilder b(arena, 64, nullptr);
        // a component of an id the blend descriptors do not know (a later registration): two equal trees of it still blend as the same shape only if
        // the descriptor is known; an unknown one makes the shapes differ and the corner is chosen
        OrClosureEntry e = {};
        e.structSize = sizeof(e);
        e.name = "dr_blend_probe";
        e.category = OR_CLOSURE_SIGNAL;
        e.blockSize = 4;
        e.blockAlign = 4;
        const int id = registerClosure(e);
        DR_CHECK(id >= kNumClosureBuiltins);
        const float v0 = 1.0f, v1 = 3.0f;
        const OrClosureNode *t0 = b.component(id, kOne, &v0, sizeof(v0));
        const OrClosureNode *t1 = b.component(id, kOne, &v1, sizeof(v1));
        const OrClosureNode *trees[4] = {t0, t1, t1, t1};
        const float wts[4] = {0.5f, 0.5f, 0.0f, 0.0f};
        const OrClosureNode *low = closureTreeBlend(4, trees, wts, 0.1f, arena);
        const OrClosureNode *high = closureTreeBlend(4, trees, wts, 0.9f, arena);
        DR_CHECK(low != nullptr && high != nullptr);
        if (low != nullptr && high != nullptr) {
            DR_CHECK_BITS(*(const float *)(asComponent(low) + 1), v0); // never a blend of 1 and 3
            DR_CHECK_BITS(*(const float *)(asComponent(high) + 1), v1);
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Equal")
        sectionEqual();
    else if (which == "Blend")
        sectionBlend();
    else if (which == "ZeroNormal")
        sectionZeroNormal();
    else if (which == "ShapeChoice")
        sectionShapeChoice();
    else if (which == "NullShape")
        sectionNullShape();
    else if (which == "EightCorners")
        sectionEightCorners();
    else if (which == "NoDescriptor")
        sectionNoDescriptor();
    else {
        std::printf("usage: test_closure_blend <Equal|Blend|ZeroNormal|ShapeChoice|NullShape|EightCorners|NoDescriptor>\n");
        return 2;
    }
    return DR_RESULT(("ClosureBlend_" + which).c_str());
}
