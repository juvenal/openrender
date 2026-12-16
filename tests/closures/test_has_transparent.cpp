/*
 * Closure_TreeHasTransparent (spec 042, maintainer decision S2 of 2026-12-16, FR-015)
 *
 *   closureTreeHasTransparent(tree)  true when the tree holds a `transparent` component at all, whatever its weight (even 0, even under a multiply by 0);
 *                                    false for a tree with none and for the empty tree
 *
 * The direct integrator's presence is the `transparent` weight when the component exists and 1 when it is absent; closureTreePresence() alone is 0 for both
 * "absent" and "present with weight 0", so it needs this question beside it.
 *
 * Written red first: closureTreeHasTransparent does not exist.
 */
#include "common/memory.h"
#include "closureAbi.h"
#include "closureBuiltins.h"
#include "closureRegistry.h"
#include "closureTree.h"
#include "closures/test_support.h"

using namespace openrender::shading;

int main() {
    CMemPage *arena;
    memoryInit(arena);
    ClosureTreeBuilder b(arena, 64, nullptr);
    ClosureDiffuseBlock d = {{0, 0, 1}};
    const float one[3] = {1, 1, 1};
    const float half[3] = {0.5f, 0.5f, 0.5f};
    const float zero[3] = {0, 0, 0};

    const OrClosureNode *diffuse = b.component(0, one, &d, sizeof(d));
    CL_CHECK(!closureTreeHasTransparent(diffuse));
    CL_CHECK(!closureTreeHasTransparent(nullptr));
    CL_CHECK(!closureTreeHasTransparent(b.mul(half, diffuse)));

    // present, with a weight
    const OrClosureNode *tr = b.component(5, half, nullptr, 0);
    CL_CHECK(closureTreeHasTransparent(tr));
    CL_CHECK(closureTreeHasTransparent(b.mul(half, tr)));
    CL_CHECK(closureTreeHasTransparent(b.add(diffuse, tr)));
    CL_CHECK(closureTreeHasTransparent(b.add(tr, diffuse)));

    // present with weight 0: the walk of closureEvaluateGeneric skips it, the structure does not
    const OrClosureNode *trZero = b.component(5, zero, nullptr, 0);
    CL_CHECK_BITS(closureTreePresence(trZero), 0.0f);
    CL_CHECK(closureTreeHasTransparent(trZero));
    CL_CHECK(closureTreeHasTransparent(b.add(diffuse, trZero)));
    // present under a multiply by 0
    CL_CHECK(closureTreeHasTransparent(b.mul(zero, tr)));

    memoryTini(arena);
    return CL_RESULT("Closure_TreeHasTransparent");
}
