/*
 * Spec 034, Phase 3 (T040), labels networks, state: where a Pattern node lives (contracts/pattern-statement.md, FR-003, FR-004; US1.1 to US1.3 for nodes
 * without references). One program, one section per ctest (argv[1]); the consumer-side cases of US1.2 and US1.3 need a group and are Phase 4's (T057).
 *
 *   Exit                       Pattern_Scope_Exit: a node defined in AttributeBegin is not found after AttributeEnd, and an outer node of the same
 *                              handle is again the one found
 *   RedefineReplaces           Pattern_Scope_RedefineReplaces: a same-scope redefinition replaces the entry in place (one entry, the new node)
 *   NestedShadows              Pattern_Scope_NestedShadows: an inner scope sees the outer nodes, its own definition shadows without touching the outer
 *                              one (spec 025's rules)
 *   BeforeWorldBegin           Pattern_Scope_BeforeWorldBegin: a pre-world Pattern is kept through WorldBegin, as a Bxdf is (FR-003)
 *   NetClient                  Pattern_NetClient: on a -P:N client RiPatternV returns without effect: no node, no diagnostic, no key (FR-004)
 *   PreWorldBxdfAndDisplacementKept   characterisation (green on arrival): a pre-world Bxdf and a pre-world Displacement without references are
 *                              still bound after WorldBegin
 *   PreWorldSurfaceKept        characterisation (green on arrival): a pre-world Surface is kept through WorldBegin, as today (spec.md FR-003 corrected 2026-12-05: measured)
 *
 * Red on the starting code: the core ignores Pattern (the base RiPatternV), so no node is ever defined.
 */
#include "bxdfInstance.h"
#include "nw_support.h"

using namespace nwt;

namespace {

    void sectionExit() {
        Session s;
        RiPattern("nw_s", "a", RI_NULL);
        CShaderInstance *outer = node("a");
        NW_CHECK(outer != nullptr);
        RiAttributeBegin();
        RiPattern("nw_color", "a", RI_NULL); // the same handle, another node, in the inner scope
        CShaderInstance *inner = node("a");
        NW_CHECK(inner != nullptr && inner != outer);
        RiPattern("nw_two", "only_inner", RI_NULL);
        NW_CHECK(node("only_inner") != nullptr);
        RiAttributeEnd();
        NW_CHECK(node("only_inner") == nullptr);          // gone with the scope
        NW_CHECK(node("a") == outer && outer != nullptr); // the outer node is the one found again
        NW_CHECK(diags().empty());
    }

    void sectionRedefineReplaces() {
        Session s;
        RiPattern("nw_s", "a", RI_NULL);
        CShaderInstance *first = node("a");
        RiPattern("nw_color", "a", RI_NULL);
        CShaderInstance *second = node("a");
        NW_CHECK(first != nullptr && second != nullptr && first != second);
        NW_CHECK(second != nullptr && std::strcmp(second->getName(), "nw_color") == 0);
        NW_CHECK(attrs()->patterns.size() == 1); // replaced in place, not appended
        NW_CHECK(diags().empty());
    }

    void sectionNestedShadows() {
        Session s;
        RiPattern("nw_s", "a", RI_NULL);
        RiPattern("nw_color", "b", RI_NULL);
        CShaderInstance *outerA = node("a"), *outerB = node("b");
        RiAttributeBegin();
        NW_CHECK(node("a") == outerA && node("b") == outerB); // the inner scope sees the outer nodes
        RiPattern("nw_two", "a", RI_NULL);
        NW_CHECK(node("a") != nullptr && node("a") != outerA); // shadowed
        NW_CHECK(node("b") == outerB);
        NW_CHECK(attrs()->patterns.size() == 2);
        RiAttributeEnd();
        NW_CHECK(node("a") == outerA && node("b") == outerB); // the outer definitions were never touched
        NW_CHECK(attrs()->patterns.size() == 2);
        NW_CHECK(diags().empty());
    }

    void sectionBeforeWorldBegin() {
        Session s(false);
        RiPattern("nw_s", "pre", RI_NULL);
        CShaderInstance *pre = node("pre");
        NW_CHECK(pre != nullptr);
        s.world();
        NW_CHECK(node("pre") == pre && pre != nullptr); // kept through WorldBegin
        NW_CHECK(diags().empty());
    }

    void sectionNetClient() {
        Session s;
        const int saved = CRenderer::netNumServers;
        CRenderer::netNumServers = 2;
        RiPattern("nw_s", "a", RI_NULL);
        RiPattern("nw_no_such_node_shader", "b", RI_NULL); // not even looked up: no diagnostic
        CRenderer::netNumServers = saved;
        NW_CHECK(node("a") == nullptr && node("b") == nullptr);
        NW_CHECK(diags().empty());
        // and no key was taken: the next Surface takes the ordinal after the world's default surface and default light (0 and 1)
        RiSurface("nw_surface_f", RI_NULL);
        CShaderInstance *surface = instanceOf(attrs()->surface());
        NW_CHECK(surface != nullptr && surface->instanceKey == ordinalKey(2));
        RiPattern("nw_s", "a", RI_NULL); // and with no servers the same statement defines the node
        NW_CHECK(node("a") != nullptr);
    }

    void sectionPreWorldBxdfAndDisplacementKept() {
        Session s(false);
        RiBxdf("diffuse", RI_NULL, RI_NULL);
        RiDisplacement("nw_displace", RI_NULL);
        NW_CHECK(openrender::shading::bxdfInstanceOf(attrs()->bxdf()) != nullptr);
        NW_CHECK(attrs()->displacement());
        s.world();
        NW_CHECK(openrender::shading::bxdfInstanceOf(attrs()->bxdf()) != nullptr);
        NW_CHECK(attrs()->displacement());
        NW_CHECK(attrs()->displacement() && std::strcmp(instanceOf(attrs()->displacement())->getName(), "nw_displace") == 0);
        NW_CHECK(diags().empty());
    }

    void sectionPreWorldSurfaceKept() {
        Session s(false);
        RiSurface("nw_surface_f", RI_NULL);
        const void *before = attrs()->surface().get();
        NW_CHECK(before != nullptr && std::strcmp(instanceOf(attrs()->surface())->getName(), "nw_surface_f") == 0);
        s.world();
        // today's behaviour (measured; spec.md FR-003 corrected 2026-12-05): RiWorldBegin binds the default surface only when no Surface is bound, so the
        // Surface bound before WorldBegin is the one that shades the world
        NW_CHECK(attrs()->surface().get() == before);
        CShaderInstance *after = instanceOf(attrs()->surface());
        NW_CHECK(after != nullptr && std::strcmp(after->getName(), "nw_surface_f") == 0);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    std::string name = "Pattern_Scope_" + which;
    if (which == "Exit")
        sectionExit();
    else if (which == "RedefineReplaces")
        sectionRedefineReplaces();
    else if (which == "NestedShadows")
        sectionNestedShadows();
    else if (which == "BeforeWorldBegin")
        sectionBeforeWorldBegin();
    else if (which == "NetClient") {
        sectionNetClient();
        name = "Pattern_NetClient";
    }
    else if (which == "PreWorldBxdfAndDisplacementKept")
        sectionPreWorldBxdfAndDisplacementKept();
    else if (which == "PreWorldSurfaceKept")
        sectionPreWorldSurfaceKept();
    else {
        std::printf("usage: test_pattern_scope <Exit|RedefineReplaces|NestedShadows|BeforeWorldBegin|NetClient|PreWorldBxdfAndDisplacementKept|PreWorldSurfaceKept>\n");
        return 2;
    }
    if (failures() != 0) {
        dump(name.c_str(), diags());
        std::printf("%s: FAILED (%d)\n", name.c_str(), failures());
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
