/*
 * Spec 034, Phase 4 (T059), labels networks, shading_parity: what a node cannot do to the batch, and the lighting gate it runs behind (FR-007, A10, K-3).
 * One program, one section per ctest (argv[1]).
 *
 *   GateNesting     Network_Gate_Nesting     LightingGate (shading.h, moved out of closureStep.cpp) saves and restores the previous state: a node run
 *                                            inside a `closures` surface step (the gate already closed) leaves it closed when the node's gate ends
 *   GlobalTable     Network_Isolation_GlobalTable   the standard-global copy table (shaderNetwork.h) names every global of the renderer's list from P to
 *                                            DPDTIME with the container and the float count the renderer declared, and no other (R3)
 *
 * The images that pin the rest are render pairs (CMakeLists.txt): Network_Isolation_EveryGlobal (a node that writes every global, then one that reads
 * every global, against the reader alone), Network_Isolation_LightsAndGI (a node that runs the light loops, gather and occlusion, against a plain node,
 * in front of a lit terminal) and Network_Isolation_GlobalList (cmake: the test shaders name every global of the compiler's list).
 *
 * Red on the starting code: shading.h has no LightingGate and shaderNetwork.h does not exist (the red executable does not compile).
 */
#include "nw_support.h"
#include "shaderNetwork.h"
#include "shading.h"

using namespace nwt;
using namespace openrender::shading;

namespace {

    void sectionGateNesting() {
        CShadingState state;
        state.lightingSuppressed = 0;
        {
            LightingGate open(&state, false); // never closes
            NW_CHECK(state.lightingSuppressed == 0);
        }
        NW_CHECK(state.lightingSuppressed == 0);
        {
            LightingGate outer(&state, true);
            NW_CHECK(state.lightingSuppressed != 0);
            {
                LightingGate inner(&state, true); // a node inside a gated step
                NW_CHECK(state.lightingSuppressed != 0);
            }
            NW_CHECK(state.lightingSuppressed != 0); // the inner gate's end does not reopen what the outer closed
            {
                LightingGate passive(&state, false);
            }
            NW_CHECK(state.lightingSuppressed != 0);
        }
        NW_CHECK(state.lightingSuppressed == 0); // the outermost gate's end does
        // a gate that was already closed when a lone node starts stays closed after it
        state.lightingSuppressed = 1;
        {
            LightingGate node(&state, true);
        }
        NW_CHECK(state.lightingSuppressed == 1);
    }

    void sectionGlobalTable() {
        Session s;
        // every entry lies in the renderer's own list: the container and float count the renderer declared
        const std::vector<SStandardGlobal> &table = standardGlobals(*CShadingContext::defaultServices());
        NW_CHECK(!table.empty());
        int seen = 0;
        for (const SStandardGlobal &g : table) {
            const CVariable *declared = CShadingContext::defaultServices()->globalVariable(g.variable);
            NW_CHECK(declared != nullptr);
            if (declared == nullptr)
                continue;
            const bool uniform = declared->container == CONTAINER_UNIFORM || declared->container == CONTAINER_CONSTANT;
            NW_CHECK(g.uniform == uniform);
            NW_CHECK(g.numFloats == declared->numFloats);
            NW_CHECK(g.variable >= (int)VARIABLE_P && g.variable <= (int)VARIABLE_DPDTIME);
            ++seen;
        }
        // P to DPDTIME, every one: the nameable globals of the compiler are all in this range
        NW_CHECK(seen == (int)VARIABLE_DPDTIME - (int)VARIABLE_P + 1);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "GateNesting")
        sectionGateNesting();
    else if (section == "GlobalTable")
        sectionGlobalTable();
    else {
        std::fprintf(stderr, "test_isolation: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_isolation %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
