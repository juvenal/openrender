/**
 * Project: openRender
 *
 * File: tests/cellshading/test_cellmap_locate.cpp
 *
 * Description:
 *   Spec 054, CellMap_Locate (contracts/cell-mapping.md, "locate rules"; FR-063, FR-011). tasks.md T028.
 *   A Geometry-only program: it builds hand-made layouts and asks CCellLayout::locate (contracts/cell-mapping.md):
 *     1. one leaf (4 x 2 divisions): the quad, the local coordinates, the corner indices (row-major) and the weights of interior points
 *     2. a 2 x 2 split of the unit square: a point on the shared edge goes to the upper/right leaf (the half-open tie rule), u = 1 and
 *        v = 1 stay in the last leaf and the last quad, a point on a quad edge goes to the upper/right quad (s or r = 0)
 *     3. a T-junction: leaves of different divisions side by side, each point answered in the leaf that holds it
 *     4. a layout with a culled hole: a point in the hole returns false and leaves the output alone
 *     5. a NaN is treated as 0, values below 0 and above 1 are clamped
 *     6. every weight is in [0, 1] and the four sum to 1 within one ulp each; the corner indices are the leaf's grid vertices; the
 *        mapping rebuilds the parameter: gridParam(i) + s * (gridParam(i + 1) - gridParam(i)) equals u
 *     7. locate is pure: the same layout and the same (u, v) give identical answers twice, and a finished layout answers from a
 *        second thread the same as from the first
 *
 *   cached (CellMap_LocateCached, Q10 of spec 054 Phase 7): a lookup that starts from the previous lookup's node and quad (CCellHint) answers exactly what a lookup
 *   from the root answers, on boundary-heavy points (every leaf's vertex parameters and the floats on either side of them, the split midpoints, 0, 1, out of range,
 *   NaN), visited in coherent and in shuffled order, over a deep dyadic layout with holes and over a non-dyadic layout (a scanned list node)
 *
 *   Red on the starting tree: does not compile (cellMap.h does not exist).
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <thread>
#include <utility>
#include <vector>

#include "cellMap.h"
#include "patchLayout.h" // gridParam

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, label)                                                                 \
    do {                                                                                   \
        if (cond)                                                                          \
            ++g_passed;                                                                    \
        else {                                                                             \
            ++g_failed;                                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s -- %s\n", __FILE__, __LINE__, #cond, label); \
        }                                                                                  \
    } while (0)

static CCellLeaf leaf(float umin, float umax, float vmin, float vmax, int udiv, int vdiv, int index) {
    CCellLeaf l;
    l.umin = umin;
    l.umax = umax;
    l.vmin = vmin;
    l.vmax = vmax;
    l.udiv = udiv;
    l.vdiv = vdiv;
    l.index = index;
    return l;
}

// the weights are in [0, 1] and sum to 1 within one ulp each (four ulps in all)
static bool weightsOk(const CCellHit &h) {
    float sum = 0;
    for (int k = 0; k < 4; ++k) {
        if (!(h.weight[k] >= 0.0f && h.weight[k] <= 1.0f))
            return false;
        sum += h.weight[k];
    }
    return std::fabs(sum - 1.0f) <= 4.0f * FLT_EPSILON;
}

// the corners are the leaf's grid vertices of quad (i, j), row-major
static bool cornersOk(const CCellHit &h, int udiv) {
    const int base = h.j * (udiv + 1) + h.i;
    return h.corner[0] == base && h.corner[1] == base + 1 && h.corner[2] == base + (udiv + 1) && h.corner[3] == base + (udiv + 2);
}

// the mapping rebuilds the parameter that was asked
static bool rebuilds(const CCellLeaf &l, const CCellHit &h, float u, float v) {
    const float u0 = gridParam(l.umin, l.umax, l.udiv, h.i), u1 = gridParam(l.umin, l.umax, l.udiv, h.i + 1);
    const float v0 = gridParam(l.vmin, l.vmax, l.vdiv, h.j), v1 = gridParam(l.vmin, l.vmax, l.vdiv, h.j + 1);
    return std::fabs(u0 + h.s * (u1 - u0) - u) <= 4.0f * FLT_EPSILON && std::fabs(v0 + h.r * (v1 - v0) - v) <= 4.0f * FLT_EPSILON;
}

static void oneLeaf() {
    CCellLayout layout;
    layout.add(leaf(0, 1, 0, 1, 4, 2, 0));
    layout.finish();
    CHECK(layout.leaves().size() == 1, "one leaf recorded");

    CCellHit h;
    CHECK(layout.locate(0.3f, 0.3f, h), "an interior point is found");
    CHECK(h.leaf == 0 && h.i == 1 && h.j == 0, "u = 0.3 is quad 1 of 4, v = 0.3 is quad 0 of 2");
    CHECK(std::fabs(h.s - 0.2f) < 1e-6f && std::fabs(h.r - 0.6f) < 1e-6f, "s = (0.3 - 0.25) / 0.25 and r = 0.3 / 0.5");
    CHECK(cornersOk(h, 4), "the corners are (i, j), (i + 1, j), (i, j + 1), (i + 1, j + 1) of a row of 5");
    CHECK(h.corner[0] == 1 && h.corner[1] == 2 && h.corner[2] == 6 && h.corner[3] == 7, "which are 1, 2, 6, 7");
    CHECK(std::fabs(h.weight[0] - 0.8f * 0.4f) < 1e-6f && std::fabs(h.weight[1] - 0.2f * 0.4f) < 1e-6f && std::fabs(h.weight[2] - 0.8f * 0.6f) < 1e-6f &&
              std::fabs(h.weight[3] - 0.2f * 0.6f) < 1e-6f,
          "the weights are (1-s)(1-r), s(1-r), (1-s)r, s r");
    CHECK(weightsOk(h), "and sum to one");
    CHECK(rebuilds(layout.leaves()[0], h, 0.3f, 0.3f), "the mapping rebuilds (u, v)");

    // a point on a quad edge goes to the upper/right quad
    CHECK(layout.locate(0.25f, 0.5f, h), "a point on two quad edges is found");
    CHECK(h.i == 1 && h.j == 1 && h.s == 0.0f && h.r == 0.0f, "u = 0.25 is quad 1 with s = 0 and v = 0.5 is quad 1 with r = 0");
    CHECK(h.weight[0] == 1.0f && h.weight[1] == 0.0f && h.weight[2] == 0.0f && h.weight[3] == 0.0f, "so the whole weight is on corner 0");

    // u = 1 and v = 1 stay in the last quad, with s = 1 and r = 1
    CHECK(layout.locate(1.0f, 1.0f, h) && h.i == 3 && h.j == 1 && h.s == 1.0f && h.r == 1.0f, "(1, 1) is the last quad, s = r = 1");
    CHECK(h.weight[3] == 1.0f && h.weight[0] == 0.0f, "the whole weight is on the last corner");
    CHECK(cornersOk(h, 4) && h.corner[3] == 14, "whose corners end at the last vertex (14)");
    CHECK(layout.locate(1.0f, 0.2f, h) && h.i == 3 && h.s == 1.0f, "u = 1 stays in the last quad");
    CHECK(layout.locate(0.2f, 1.0f, h) && h.j == 1 && h.r == 1.0f, "v = 1 stays in the last quad");
    CHECK(layout.locate(0.0f, 0.0f, h) && h.i == 0 && h.j == 0 && h.s == 0.0f && h.r == 0.0f, "(0, 0) is the first quad");

    // clamping and NaN
    CHECK(layout.locate(-0.5f, 2.0f, h) && h.i == 0 && h.j == 1 && h.s == 0.0f && h.r == 1.0f, "values outside [0, 1] are clamped");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(layout.locate(nan, nan, h) && h.i == 0 && h.j == 0 && h.s == 0.0f && h.r == 0.0f, "a NaN is 0");
}

static void splitIntoFour() {
    // the four dyadic children of the unit square; each leaf has its own divisions
    CCellLayout layout;
    layout.add(leaf(0.0f, 0.5f, 0.0f, 0.5f, 2, 2, 0));
    layout.add(leaf(0.5f, 1.0f, 0.0f, 0.5f, 2, 2, 1));
    layout.add(leaf(0.0f, 0.5f, 0.5f, 1.0f, 2, 2, 2));
    layout.add(leaf(0.5f, 1.0f, 0.5f, 1.0f, 2, 2, 3));
    layout.finish();

    CCellHit h;
    CHECK(layout.locate(0.2f, 0.2f, h) && h.leaf == 0, "(0.2, 0.2) is leaf 0");
    CHECK(layout.locate(0.7f, 0.2f, h) && h.leaf == 1, "(0.7, 0.2) is leaf 1");
    CHECK(layout.locate(0.2f, 0.7f, h) && h.leaf == 2, "(0.2, 0.7) is leaf 2");
    CHECK(layout.locate(0.7f, 0.7f, h) && h.leaf == 3, "(0.7, 0.7) is leaf 3");

    // ties: the shared edges go to the upper/right leaf
    CHECK(layout.locate(0.5f, 0.2f, h) && h.leaf == 1 && h.i == 0 && h.s == 0.0f, "u = 0.5 is leaf 1, quad 0, s = 0");
    CHECK(layout.locate(0.2f, 0.5f, h) && h.leaf == 2 && h.j == 0 && h.r == 0.0f, "v = 0.5 is leaf 2, quad 0, r = 0");
    CHECK(layout.locate(0.5f, 0.5f, h) && h.leaf == 3 && h.i == 0 && h.j == 0, "(0.5, 0.5) is leaf 3");
    // u = 1 and v = 1 stay in the last leaf
    CHECK(layout.locate(1.0f, 1.0f, h) && h.leaf == 3 && h.i == 1 && h.j == 1 && h.s == 1.0f && h.r == 1.0f, "(1, 1) is leaf 3, the last quad");
    CHECK(layout.locate(1.0f, 0.0f, h) && h.leaf == 1 && h.i == 1 && h.j == 0, "(1, 0) is leaf 1, the last quad in u");
    CHECK(layout.locate(0.0f, 1.0f, h) && h.leaf == 2 && h.i == 0 && h.j == 1, "(0, 1) is leaf 2, the last quad in v");
    // a point just below the shared edge stays in the lower leaf
    CHECK(layout.locate(std::nextafter(0.5f, 0.0f), 0.2f, h) && h.leaf == 0 && h.i == 1 && h.s > 0.999f, "the float below 0.5 is leaf 0, its last quad");
}

static void tJunction() {
    // a tall leaf on the left (2 x 4), then two leaves on the right of different shape (4 x 2 below, 1 x 1 above)
    CCellLayout layout;
    layout.add(leaf(0.0f, 0.5f, 0.0f, 1.0f, 2, 4, 0));
    layout.add(leaf(0.5f, 1.0f, 0.0f, 0.5f, 4, 2, 1));
    layout.add(leaf(0.5f, 1.0f, 0.5f, 1.0f, 1, 1, 2));
    layout.finish();
    const float pts[][2] = {{0.1f, 0.1f}, {0.1f, 0.9f}, {0.3f, 0.6f}, {0.55f, 0.1f}, {0.95f, 0.45f}, {0.6f, 0.8f}, {0.99f, 0.99f}, {0.5f, 0.5f}, {0.5f, 0.0f}};
    const int want[] = {0, 0, 0, 1, 1, 2, 2, 2, 1};
    for (size_t k = 0; k < sizeof(want) / sizeof(want[0]); ++k) {
        CCellHit h;
        const bool found = layout.locate(pts[k][0], pts[k][1], h);
        CHECK(found && h.leaf == want[k], "each point of the T-junction is answered in the leaf that holds it");
        if (found) {
            const CCellLeaf &l = layout.leaves()[h.leaf];
            CHECK(weightsOk(h), "weights sum to one");
            CHECK(cornersOk(h, l.udiv), "corners are the leaf's grid vertices");
            CHECK(rebuilds(l, h, pts[k][0], pts[k][1]), "the mapping rebuilds (u, v)");
        }
    }
}

static void hole() {
    // the unit square minus its upper right quadrant
    CCellLayout layout;
    layout.add(leaf(0.0f, 0.5f, 0.0f, 0.5f, 2, 2, 0));
    layout.add(leaf(0.5f, 1.0f, 0.0f, 0.5f, 2, 2, 1));
    layout.add(leaf(0.0f, 0.5f, 0.5f, 1.0f, 2, 2, 2));
    layout.finish();
    CCellHit h;
    memset(&h, 0x5A, sizeof(h));
    CCellHit before = h;
    CHECK(!layout.locate(0.7f, 0.7f, h), "a point in the culled node is not found");
    CHECK(memcmp(&h, &before, sizeof(h)) == 0, "and the output is left alone");
    CHECK(!layout.locate(1.0f, 1.0f, h), "(1, 1) is in the hole");
    CHECK(layout.locate(0.2f, 0.7f, h) && h.leaf == 2, "the other three quadrants are found");
}

static void pure() {
    CCellLayout layout;
    layout.add(leaf(0.0f, 0.5f, 0.0f, 1.0f, 3, 5, 0));
    layout.add(leaf(0.5f, 1.0f, 0.0f, 1.0f, 7, 2, 1));
    layout.finish();
    int differ = 0;
    auto sweep = [&](CCellHit *out, bool *found) {
        for (int a = 0; a < 40; ++a)
            for (int b = 0; b < 40; ++b)
                found[a * 40 + b] = layout.locate(a / 39.0f, b / 39.0f, out[a * 40 + b]);
    };
    static CCellHit r1[1600], r2[1600], r3[1600];
    static bool f1[1600], f2[1600], f3[1600];
    sweep(r1, f1);
    sweep(r2, f2);
    std::thread t([&] { sweep(r3, f3); });
    t.join();
    for (int k = 0; k < 1600; ++k)
        if (f1[k] != f2[k] || f1[k] != f3[k] || (f1[k] && (memcmp(&r1[k], &r2[k], sizeof(CCellHit)) != 0 || memcmp(&r1[k], &r3[k], sizeof(CCellHit)) != 0)))
            ++differ;
    CHECK(differ == 0, "locate is a pure function: two sweeps and a sweep from another thread answer the same");
    int found = 0;
    for (int k = 0; k < 1600; ++k)
        found += f1[k] ? 1 : 0;
    CHECK(found == 1600, "the two leaves cover the unit square");
    for (int k = 0; k < 1600; ++k) {
        if (!f1[k])
            continue;
        const CCellLeaf &l = layout.leaves()[r1[k].leaf];
        const float u = (k / 40) / 39.0f, v = (k % 40) / 39.0f;
        if (!weightsOk(r1[k]) || !cornersOk(r1[k], l.udiv) || !rebuilds(l, r1[k], u, v)) {
            CHECK(false, "a sweep point's weights, corners or rebuilt parameter are wrong");
            break;
        }
    }
}

// ---- cached (Q10): the hinted lookup equals the lookup from the root ----------------------------------------------------------------------------------
namespace {
    unsigned lcg(unsigned &state) {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }

    // A dyadic layout: split [u0,u1) x [v0,v1) at its midpoints (the expression CPatch uses) down to `depth`, a leaf with its own divisions or a hole at the bottom
    void dyadic(CCellLayout &layout, unsigned &state, float u0, float u1, float v0, float v1, int depth, int axis, int &count) {
        const unsigned roll = lcg(state) % 10;
        if (depth == 0 || (depth < 4 && roll < 3)) {
            if (roll == 9 && depth < 5)
                return; // a hole
            layout.add(leaf(u0, u1, v0, v1, 1 + (int)(lcg(state) % 9), 1 + (int)(lcg(state) % 9), count++));
            return;
        }
        if (axis == 0) {
            const float m = (u0 + u1) * 0.5f;
            dyadic(layout, state, u0, m, v0, v1, depth - 1, 1, count);
            dyadic(layout, state, m, u1, v0, v1, depth - 1, 1, count);
        }
        else {
            const float m = (v0 + v1) * 0.5f;
            dyadic(layout, state, u0, u1, v0, m, depth - 1, 0, count);
            dyadic(layout, state, u0, u1, m, v1, depth - 1, 0, count);
        }
    }

    // Every leaf's vertex parameters, the floats on either side of each, and the special values
    std::vector<float> boundaryValues(const CCellLayout &layout, bool uAxis) {
        std::vector<float> out = {0.0f, 1.0f, -0.25f, 1.5f, std::numeric_limits<float>::quiet_NaN(), 0.5f, std::nextafter(1.0f, 0.0f), std::nextafter(0.0f, 1.0f)};
        for (const CCellLeaf &l : layout.leaves()) {
            const int div = uAxis ? l.udiv : l.vdiv;
            for (int k = 0; k <= div; ++k) {
                const float p = uAxis ? gridParam(l.umin, l.umax, l.udiv, k) : gridParam(l.vmin, l.vmax, l.vdiv, k);
                out.push_back(p);
                out.push_back(std::nextafter(p, 0.0f));
                out.push_back(std::nextafter(p, 1.0f));
            }
        }
        return out;
    }

    // Visit every (u, v) of the two value lists, in row order (coherent) and shuffled, with one hint each, and compare with the lookup from the root
    void compareAll(const CCellLayout &layout, const char *what, int &visited, int &differ, unsigned seed) {
        const std::vector<float> us = boundaryValues(layout, true), vs = boundaryValues(layout, false);
        std::vector<std::pair<float, float>> pts;
        for (float v : vs)
            for (float u : us)
                pts.push_back({u, v});
        for (int order = 0; order < 2; ++order) {
            if (order == 1) { // shuffled
                unsigned state = seed;
                for (size_t k = pts.size(); k > 1; --k)
                    std::swap(pts[k - 1], pts[lcg(state) % k]);
            }
            CCellHint hint;
            for (const auto &p : pts) {
                CCellHit a, b;
                memset(&a, 0x33, sizeof(a));
                memset(&b, 0x33, sizeof(b));
                const bool fa = layout.locate(p.first, p.second, a);
                const bool fb = layout.locate(p.first, p.second, b, hint);
                ++visited;
                if (fa != fb || memcmp(&a, &b, sizeof(CCellHit)) != 0) {
                    if (differ < 5)
                        fprintf(stderr, "  %s: (%.9g, %.9g) differs: root %d leaf %d quad %d,%d; hinted %d leaf %d quad %d,%d\n", what, p.first, p.second, fa, a.leaf, a.i, a.j, fb, b.leaf, b.i, b.j);
                    ++differ;
                }
            }
        }
    }
} // namespace

static void cached() {
    int visited = 0, differ = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        CCellLayout layout;
        unsigned state = seed * 7919u;
        int count = 0;
        dyadic(layout, state, 0.0f, 1.0f, 0.0f, 1.0f, 7, (int)(seed % 2), count);
        layout.finish();
        compareAll(layout, "dyadic", visited, differ, seed);
    }
    // a non-dyadic layout: a split at 0.3 straddles the midpoint, so the root keeps a scanned list
    CCellLayout list;
    list.add(leaf(0.0f, 0.3f, 0.0f, 1.0f, 3, 4, 0));
    list.add(leaf(0.3f, 1.0f, 0.0f, 0.6f, 5, 2, 1));
    list.add(leaf(0.3f, 1.0f, 0.6f, 1.0f, 2, 7, 2));
    list.finish();
    compareAll(list, "list", visited, differ, 99);
    printf("  cached: %d lookups compared, %d differ\n", visited, differ);
    CHECK(visited > 100000, "the boundary-heavy set is large");
    CHECK(differ == 0, "a lookup from the previous node and quad answers exactly what a lookup from the root answers");
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "cached") == 0) {
        cached();
        printf("CellMap_LocateCached: %d checks passed, %d failed\n", g_passed, g_failed);
        return g_failed == 0 ? 0 : 1;
    }
    oneLeaf();
    splitIntoFour();
    tJunction();
    hole();
    pure();
    printf("CellMap_Locate: %d checks passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
