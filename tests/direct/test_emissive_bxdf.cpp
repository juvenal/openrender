/*
 * Spec 042, Phase 2 (T038), Bxdf_Emissive_* (contracts/estimator-and-cells.md section 5, FR-052): the `emissive` Bxdf.
 *
 *   Bxdf_Emissive_Registry          `emissive` is registered at Bxdf interface 1.1.0 with one parameter `color emittance` (default 1 1 1, range [0, inf), clamp,
 *                                   connectable 1) and builds exactly one component: `uniform_edf` of weight 1 whose emittance is the parameter's value;
 *                                   a connected value goes through buildPoint to the same tree; emittance 0 builds a tree with zero emission
 *   Bxdf_Emissive_ClassicSubstitute under classic (no consumer) `Bxdf "emissive"` is the IR-026 case: one warning for the Bxdf's name, the substitute surface
 *                                   renders, no error, and the same scene with Bxdf "diffuse" gives the same image (the substitute does not read the Bxdf's values)
 *
 * Red on the Phase 1 tree: does not compile (emissiveBxdfTable) and, with a stub, findBxdf("emissive") is Unknown.
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "bxdfRegistry.h"
#include "bxdf_tree_support.h"
#include "closureBuiltins.h"
#include "directHarness.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    void sectionRegistry() {
        const SBxdfLookup found = findBxdf("emissive");
        DR_CHECK(found.reason == BxdfLookupReason::Found && found.table != nullptr);
        if (found.table == nullptr)
            return;
        const OrBxdfTable *t = found.table;
        DR_CHECK(t == emissiveBxdfTable());
        DR_CHECK(t->header.abiVersion == OR_BXDF_ABI_VERSION && t->header.structSize == sizeof(OrBxdfTable));
        DR_CHECK_INT(t->numParams, 1);
        DR_CHECK(std::strcmp(t->params[0].name, "emittance") == 0);
        DR_CHECK(t->params[0].type == OR_BXDF_COLOR);
        for (int k = 0; k < 3; ++k)
            DR_CHECK_NEAR(t->params[0].defaultValue[k], 1.0f, 0.0);
        DR_CHECK_NEAR(t->params[0].minValue, 0.0f, 0.0);
        DR_CHECK(t->params[0].maxValue < t->params[0].minValue); // no upper bound
        DR_CHECK(t->params[0].onOutOfRange == OR_BXDF_CLAMP);
        DR_CHECK(t->connectable != nullptr && t->connectable[0] == 1);
        DR_CHECK(t->buildPoint != nullptr);

        // build: the default and a given value
        for (int pass = 0; pass < 3; ++pass) {
            const float values[3][3] = {{1, 1, 1}, {0.25f, 2.5f, 8.0f}, {0, 0, 0}};
            const void *given[1] = {values[pass]};
            const OrBxdfDiagnostics diag = {nullptr, [](void *, int, const char *) {}};
            OrBxdfData *data = t->create(given, &diag);
            DR_CHECK(data != nullptr);
            if (data == nullptr)
                continue;
            bxtree::Arena arena;
            const OrClosureAllocator alloc = {&arena.page, bxtree::allocate};
            const OrBxdfPoint point = bxtree::pointWith({1, 1, 1});
            const OrClosureNode *tree = t->build(data, &point, &alloc);
            DR_CHECK(tree != nullptr);
            const std::vector<bxtree::Lobe> lobes = bxtree::lobesOfTree(tree, arena);
            DR_CHECK_INT(lobes.size(), 1);
            if (lobes.size() == 1) {
                DR_CHECK_INT(lobes[0].id, kClosureUniformEdf);
                for (int k = 0; k < 3; ++k)
                    DR_CHECK_BITS(lobes[0].weight[(size_t)k], 1.0f);
            }
            float emission[3];
            closureTreeEmission(tree).toArray3(emission);
            for (int k = 0; k < 3; ++k)
                DR_CHECK_BITS(emission[k], values[pass][k]);
            // a connected value arrives through buildPoint and gives the tree build gives for the same values, bit for bit
            const OrClosureNode *viaPoint = t->buildPoint(data, given, &point, &alloc);
            float emission2[3];
            closureTreeEmission(viaPoint).toArray3(emission2);
            for (int k = 0; k < 3; ++k)
                DR_CHECK_BITS(emission2[k], emission[k]);
            // a value other than the one create was given
            const float other[3] = {3, 4, 5};
            const void *otherGiven[1] = {other};
            float emission3[3];
            closureTreeEmission(t->buildPoint(data, otherGiven, &point, &alloc)).toArray3(emission3);
            for (int k = 0; k < 3; ++k)
                DR_CHECK_BITS(emission3[k], other[k]);
            t->destroy(data);
        }
    }

    void sectionClassicSubstitute() {
        auto render = [](const char *bxdf) {
            SessionOptions o;
            o.hider = "raytrace";
            o.cameraHits = "hits";
            o.size = 8;
            o.closureMode = "";
            o.rib = std::string("FrameBegin 1\nProjection \"orthographic\"\nWorldBegin\nAttributeBegin\n") + bxdf + "\nPolygon \"P\" [-2 2 1  2 2 1  2 -2 1  -2 -2 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";
            return runSession(o);
        };
        const SessionResult emissive = render("Bxdf \"emissive\" \"color emittance\" [0.3 0.6 0.9]");
        DR_CHECK_INT(emissive.errors, 0);
        int warned = 0;
        for (const std::string &t : emissive.warningTexts)
            warned += t.find("Bxdf \"emissive\" is bound and no closure consumer is installed") != std::string::npos ? 1 : 0;
        DR_CHECK_INT(warned, 1);
        const SessionResult diffuse = render("Bxdf \"diffuse\" \"float Kd\" [0.5]");
        DR_CHECK_INT(diffuse.errors, 0);
        DR_CHECK(DR_CHECK_IMAGES("the substitute surface does not read the Bxdf's values", emissive, diffuse, 64, 0.0));
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Registry")
        sectionRegistry();
    else if (which == "ClassicSubstitute")
        sectionClassicSubstitute();
    else {
        std::printf("usage: test_emissive_bxdf <Registry|ClassicSubstitute>\n");
        return 2;
    }
    return DR_RESULT(("Bxdf_Emissive_" + which).c_str());
}
