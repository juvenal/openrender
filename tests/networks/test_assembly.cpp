/*
 * Spec 034, Phase 4 (T057), labels networks, state: the shader group a statement with references builds (contracts/shader-group.md "Assembly",
 * data-model.md CShaderNetwork, CShaderGroup, SEdge, SConnection). One program, one section per ctest (argv[1]); every case is a renderer session read
 * through the archive reader, nothing renders.
 *
 *   Diamond                  Network_Assembly_Diamond                one node read by two parameters, through two other nodes, is one layer, once
 *   Order                    Network_Assembly_Order                  nodes in dependency order, depth first in statement order, deterministic
 *   NodeWithReferences       Network_Assembly_NodeWithReferences     a node that is itself a group joins a consumer's group with its edges copied,
 *                                                                    deduplicated, and the run indices recomputed for the new network
 *   OneKeyPerNode            Network_Identity_OneKeyPerNode          a node takes one key, its group takes none, the next shader continues the sequence
 *   SharedNode               Network_Identity_SharedNode             a node read by two consumers in two blocks is one instance, one key
 *   Conversion               Network_Conversion_ColorPointLike       colour and point-like, both directions, one CODE_CONSISTENCY warning per connection
 *   Container                Network_Container_Rule                  the container rule and the float counts of each connection (1, 3, 16)
 *   ConsumerKeepsNode        Network_Scope_ConsumerKeepsNode         US1.2: the group holds its nodes when their scope ends
 *   RedefineAfterBind        Network_Scope_RedefineAfterBind         US1.3: a consumer keeps the node it resolved
 *   PreWorldSurface          Network_Scope_PreWorldSurfaceWithReferencesKept
 *   PreWorldDisplacement     Network_Scope_PreWorldDisplacementAndBxdfWithReferencesKept (the Bxdf half is registered by T075)
 *   ObjectBlock              Network_Scope_SurfaceInObjectBlock
 *   InstanceAndArchive       Network_Scope_InstanceAndArchiveKeepGroup
 *
 * (Network_NoReferenceIsPlainInstance is test_plain_instance.cpp: it needs no group type and is green on arrival.)
 *
 * Red on the starting code: shaderGroup.h has no CShaderGroup and shaderNetwork.h does not exist (the red executable does not compile); and a valid
 * statement is refused with the interim CODE_INCAPABLE.
 */
#include "common/diagnostics.h"
#include "common/stats.h"
#include "nw_support.h"
#include "shaderGroup.h"
#include "shaderNetwork.h"

using namespace nwt;
using namespace openrender::shading;

namespace {

    CShaderGroup *groupOf(const ShaderGroupRef &ref) {
        return dynamic_cast<CShaderGroup *>(shaderInstanceOf(ref));
    }
    CShaderGroup *groupOfNode(const char *handle) {
        return dynamic_cast<CShaderGroup *>(node(handle));
    }
    int indexOf(const CShaderNetwork &n, const CShaderInstance *layer) {
        for (size_t i = 0; i < n.layers.size(); ++i)
            if (n.layers[i] == layer)
                return (int)i;
        return -2;
    }
    const char *kDiamond =
        "Pattern \"nw_s\" \"a\"\n"
        "Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]\n"
        "Pattern \"nw_scale\" \"c\" \"uniform float k\" [3] \"reference float x\" [\"a:f\"]\n"
        "Pattern \"nw_add\" \"d\" \"reference float x\" [\"b:f\"] \"reference float y\" [\"c:f\"]\n"
        "Surface \"nw_surface_f\" \"reference float Kd\" [\"d:f\"]\n";

    void sectionDiamond() {
        Session s;
        s.rib(kDiamond);
        NW_CHECK(diags().empty());
        CShaderGroup *g = groupOf(attrs()->surface());
        NW_CHECK(g != nullptr);
        if (g == nullptr)
            return;
        const CShaderNetwork &n = g->network();
        // a, b, c and d, once each: a is read by b and by c, and is one layer
        NW_CHECK(n.layers.size() == 4);
        NW_CHECK(n.layers.size() == 4 && n.layers[0] == node("a"));
        NW_CHECK(indexOf(n, node("a")) == 0);
        NW_CHECK(indexOf(n, terminalOf(node("b"))) == 1 && indexOf(n, terminalOf(node("c"))) == 2 && indexOf(n, terminalOf(node("d"))) == 3);
        // five distinct edges: a->b, a->c, b->d, c->d, d->terminal
        NW_CHECK(n.edges.size() == 5);
        NW_CHECK(n.connections.size() == 5);
        NW_CHECK(n.terminal == terminalOf(g));
        NW_CHECK(std::strcmp(terminalOf(g)->getName(), "nw_surface_f") == 0);
    }

    void sectionOrder() {
        // Surface x = c (a lone node), y = b (a node over a): statement order, depth first: c, then a, then b
        const char *text =
            "Pattern \"nw_s\" \"a\"\n"
            "Pattern \"nw_s\" \"c\"\n"
            "Pattern \"nw_scale\" \"b\" \"reference float x\" [\"a:f\"]\n"
            "Surface \"nw_add\" \"reference float x\" [\"c:f\"] \"reference float y\" [\"b:f\"]\n";
        std::vector<std::string> names;
        for (int pass = 0; pass < 2; ++pass) {
            Session s;
            s.rib(text);
            CShaderGroup *g = groupOf(attrs()->surface());
            NW_CHECK(g != nullptr);
            if (g == nullptr)
                return;
            const CShaderNetwork &n = g->network();
            NW_CHECK(n.layers.size() == 3);
            NW_CHECK(n.layers.size() == 3 && n.layers[0] == node("c") && n.layers[1] == node("a") && n.layers[2] == terminalOf(node("b")));
            // dependency order: every connection's source precedes its destination
            for (const SConnection &c : n.connections)
                NW_CHECK(c.destLayer == kTerminal || c.sourceLayer < c.destLayer);
            std::string order;
            for (CShaderInstance *l : n.layers)
                order += std::string(l->getName()) + ",";
            names.push_back(order);
        }
        NW_CHECK(names.size() == 2 && names[0] == names[1]); // deterministic
    }

    void sectionNodeWithReferences() {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\n"
              "Pattern \"nw_scale\" \"b\" \"reference float x\" [\"a:f\"]\n"
              "Surface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]\n");
        NW_CHECK(diags().empty());
        CShaderGroup *b = groupOfNode("b");
        CShaderGroup *g = groupOf(attrs()->surface());
        NW_CHECK(b != nullptr && g != nullptr); // a node with a reference is itself a group
        if (b == nullptr || g == nullptr)
            return;
        NW_CHECK(b->network().layers.size() == 1 && b->network().layers[0] == node("a"));
        const CShaderNetwork &n = g->network();
        NW_CHECK(n.layers.size() == 2 && n.layers[0] == node("a") && n.layers[1] == terminalOf(b));
        NW_CHECK(n.edges.size() == 2); // a->b (copied from b's network) and b->terminal; not twice
        NW_CHECK(n.connections.size() == 2);
        int toNode = 0, toTerminal = 0;
        for (const SConnection &c : n.connections) {
            if (c.destLayer == kTerminal) {
                ++toTerminal;
                NW_CHECK(c.sourceLayer == 1); // b's own instance feeds the terminal
            }
            else {
                ++toNode;
                NW_CHECK(c.sourceLayer == 0 && c.destLayer == 1); // a feeds b, indices of THIS network
            }
        }
        NW_CHECK(toNode == 1 && toTerminal == 1);
        // b's own network is untouched by the join
        NW_CHECK(b->network().connections.size() == 1 && b->network().connections[0].destLayer == kTerminal);
    }

    void sectionOneKeyPerNode() {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\nPattern \"nw_scale\" \"b\" \"reference float x\" [\"a:f\"]\nSurface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]\n");
        NW_CHECK(diags().empty());
        CShaderInstance *a = node("a");
        CShaderGroup *b = groupOfNode("b");
        CShaderGroup *g = groupOf(attrs()->surface());
        NW_CHECK(a != nullptr && b != nullptr && g != nullptr);
        if (a == nullptr || b == nullptr || g == nullptr)
            return;
        const int first = ordinalOf(a->instanceKey);
        NW_CHECK(first >= 0);
        NW_CHECK(terminalOf(b)->instanceKey == ordinalKey((uint64_t)(first + 1)));
        NW_CHECK(terminalOf(g)->instanceKey == ordinalKey((uint64_t)(first + 2)));
        // a group is its terminal's identity: it takes no key of its own
        NW_CHECK(b->instanceKey == terminalOf(b)->instanceKey && g->instanceKey == terminalOf(g)->instanceKey);
        RiSurface("nw_surface_c", RI_NULL); // continues the sequence: three keys were taken
        NW_CHECK(instanceOf(attrs()->surface()) != nullptr && instanceOf(attrs()->surface())->instanceKey == ordinalKey((uint64_t)(first + 3)));
    }

    void sectionSharedNode() {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\n");
        ShaderGroupRef one, two;
        RiAttributeBegin();
        s.rib("Surface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        one = attrs()->surface();
        RiAttributeEnd();
        RiAttributeBegin();
        s.rib("Surface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        two = attrs()->surface();
        RiAttributeEnd();
        NW_CHECK(diags().empty());
        CShaderGroup *g1 = dynamic_cast<CShaderGroup *>(shaderInstanceOf(one)), *g2 = dynamic_cast<CShaderGroup *>(shaderInstanceOf(two));
        NW_CHECK(g1 != nullptr && g2 != nullptr && g1 != g2);
        if (g1 == nullptr || g2 == nullptr)
            return;
        NW_CHECK(g1->network().layers.size() == 1 && g2->network().layers.size() == 1);
        NW_CHECK(g1->network().layers[0] == g2->network().layers[0]); // one instance
        NW_CHECK(g1->network().layers[0] == node("a"));
        NW_CHECK(g1->network().layers[0]->instanceKey == g2->network().layers[0]->instanceKey); // one key
    }

    void sectionConversion() {
        for (int direction = 0; direction < 2; ++direction) {
            Session s;
            if (direction == 0)
                s.rib("Pattern \"nw_color\" \"a\"\nSurface \"nw_surface_point\" \"reference point p\" [\"a:c\"]\n"); // colour output into a point
            else
                s.rib("Pattern \"nw_point\" \"a\"\nSurface \"nw_surface_c\" \"reference color Kd\" [\"a:p\"]\n"); // point output into a colour
            if (countCode(diags(), RIE_CONSISTENCY) != 1)
                dump("conversion", diags());
            NW_CHECK(countCode(diags(), RIE_CONSISTENCY) == 1); // exactly one warning, for the one connection
            NW_CHECK(has(diags(), "implicit conversion"));
            CShaderGroup *g = groupOf(attrs()->surface());
            NW_CHECK(g != nullptr); // accepted
            if (g != nullptr) {
                NW_CHECK(g->network().connections.size() == 1 && g->network().connections[0].numFloats == 3); // the three floats are copied as they are
                NW_CHECK(g->network().edges.size() == 1 && g->network().edges[0].pair == SEdge::Pair::ColorPointLike);
            }
        }
    }

    void sectionContainer() {
        struct Case {
                const char *what, *rib;
                bool sourceUniform, destUniform;
                int numFloats;
        };
        const Case cases[] = {
            {"varying -> varying float", "Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n", false, false, 1},
            {"uniform -> varying (broadcast)", "Pattern \"nw_uniform\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n", true, false, 1},
            {"uniform -> uniform", "Pattern \"nw_uniform\" \"a\"\nSurface \"nw_surface_uniform\" \"reference float Kd\" [\"a:f\"]\n", true, true, 1},
            {"varying colour", "Pattern \"nw_color\" \"a\"\nSurface \"nw_surface_c\" \"reference color Kd\" [\"a:c\"]\n", false, false, 3},
            {"varying matrix", "Pattern \"nw_matrix\" \"a\"\nSurface \"nw_surface_m\" \"reference matrix M\" [\"a:m\"]\n", false, false, 16},
        };
        for (const Case &c : cases) {
            Session s;
            s.rib(c.rib);
            CShaderGroup *g = groupOf(attrs()->surface());
            if (g == nullptr) {
                std::fprintf(stderr, "%s: no group\n", c.what);
                dump(c.what, diags());
            }
            NW_CHECK(g != nullptr);
            if (g == nullptr || g->network().connections.size() != 1) {
                NW_CHECK(false);
                continue;
            }
            const SConnection &k = g->network().connections[0];
            if (k.sourceUniform != c.sourceUniform || k.destUniform != c.destUniform || k.numFloats != c.numFloats)
                std::fprintf(stderr, "%s: source uniform %d dest uniform %d numFloats %d\n", c.what, k.sourceUniform, k.destUniform, k.numFloats);
            NW_CHECK(k.sourceUniform == c.sourceUniform);
            NW_CHECK(k.destUniform == c.destUniform);
            NW_CHECK(k.numFloats == c.numFloats);
            NW_CHECK(k.sourceLayer == 0 && k.destLayer == kTerminal);
        }
    }

    void sectionConsumerKeepsNode() {
        const int before = stats.numShaderInstances;
        ShaderGroupRef kept;
        {
            Session s;
            const int base = stats.numShaderInstances;
            RiAttributeBegin();
            s.rib("Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
            kept = attrs()->surface(); // the slot's handle, held past the scope
            RiAttributeEnd();
            NW_CHECK(node("a") == nullptr); // the table entry went with the scope
            CShaderGroup *g = dynamic_cast<CShaderGroup *>(shaderInstanceOf(kept));
            NW_CHECK(g != nullptr);
            if (g != nullptr) {
                NW_CHECK(g->network().layers.size() == 1);
                NW_CHECK(g->network().layers.size() == 1 && std::strcmp(g->network().layers[0]->getName(), "nw_s") == 0); // alive: the group holds it
                // node, terminal and group are three instances, all still alive
                NW_CHECK(stats.numShaderInstances == base + 3);
            }
        }
        // the session ended, the handle still holds the group, which holds the rest; letting go frees all three
        kept.reset();
        NW_CHECK(stats.numShaderInstances <= before);
    }

    void sectionRedefineAfterBind() {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        const ShaderGroupRef early = attrs()->surface();
        CShaderInstance *oldNode = node("a");
        s.rib("Pattern \"nw_square\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        const ShaderGroupRef late = attrs()->surface();
        CShaderInstance *newNode = node("a");
        NW_CHECK(oldNode != nullptr && newNode != nullptr && oldNode != newNode);
        CShaderGroup *e = dynamic_cast<CShaderGroup *>(shaderInstanceOf(early));
        CShaderGroup *l = dynamic_cast<CShaderGroup *>(shaderInstanceOf(late));
        NW_CHECK(e != nullptr && l != nullptr && e != l);
        if (e != nullptr && l != nullptr) {
            NW_CHECK(e->network().layers[0] == oldNode); // the earlier consumer still uses the node it resolved
            NW_CHECK(l->network().layers[0] == newNode); // the later one uses the new one
            NW_CHECK(std::strcmp(e->network().layers[0]->getName(), "nw_s") == 0);
        }
    }

    void sectionPreWorldSurface() {
        Session s(false);
        s.rib("Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        CShaderGroup *before = groupOf(attrs()->surface());
        NW_CHECK(before != nullptr);
        s.world();
        CShaderGroup *after = groupOf(attrs()->surface());
        NW_CHECK(after != nullptr && after == before); // kept through WorldBegin, as a pre-world Surface without references is
        NW_CHECK(node("a") != nullptr);                // and the node, as a pre-world Pattern is
    }

    void sectionPreWorldDisplacement() {
        Session s(false);
        s.rib("Pattern \"nw_square\" \"a\"\nDisplacement \"nw_displace\" \"reference float amount\" [\"a:f\"]\n");
        CShaderGroup *before = groupOf(attrs()->displacement());
        NW_CHECK(before != nullptr);
        s.world();
        CShaderGroup *after = groupOf(attrs()->displacement());
        NW_CHECK(after != nullptr && after == before);
        // the Bxdf half waits for Phase 5 (T075)
    }

    // Measured (2026-12-05): the parser refuses every shader assignment inside an object definition ("Bad scope", RISpec 3.2 section 5.10: checkAttribute()), a Surface
    // with references as it refuses a plain one. So a Surface never resolves a reference from inside ObjectBegin; the group an object holds is the one bound
    // before the definition began (the next section). The case pins the refusal and that a Pattern is refused there too (amended 2026-12-05 at implement, T057).
    void sectionObjectBlock() {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\n");
        const void *before = attrs()->surface().get();
        diags().clear();
        s.rib("ObjectBegin \"plain\"\n  Surface \"nw_surface_c\"\n  Polygon \"P\" [0 0 1  1 0 1  1 1 1]\nObjectEnd\n");
        NW_CHECK(has(diags(), "Bad scope for \"RiSurface\"")); // the control: a plain Surface is refused there today
        diags().clear();
        s.rib("ObjectBegin \"o\"\n  Surface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n  Polygon \"P\" [0 0 1  1 0 1  1 1 1]\nObjectEnd\n");
        NW_CHECK(has(diags(), "Bad scope for \"RiSurface\"")); // and so is one with references, the same way
        NW_CHECK(attrs()->surface().get() == before);          // nothing was bound
        diags().clear();
        s.rib("ObjectBegin \"p\"\n  Pattern \"nw_s\" \"inner\"\nObjectEnd\n");
        NW_CHECK(has(diags(), "Bad scope for \"RiPattern\"")); // a Pattern is refused as a Bxdf is
        NW_CHECK(node("inner") == nullptr);
    }

    void sectionInstanceAndArchive() {
        const int base = stats.numShaderInstances;
        {
            Session s;
            const int inWorld = stats.numShaderInstances;
            // the group is bound before ObjectBegin, inside a block whose end drops the node's table entry; the object's primitive holds the attributes, and with
            // them the group (the archive reader runs every statement here: a group bound in a read archive is the same case)
            s.rib("AttributeBegin\n"
                  "  Pattern \"nw_s\" \"a\"\n"
                  "  Surface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n"
                  "  ObjectBegin \"o\"\n    Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n  ObjectEnd\n"
                  "AttributeEnd\n"
                  "ObjectInstance \"o\"\n"); // one archive: an object's name is local to the archive that defined it
            if (!diags().empty())
                dump("instance", diags());
            NW_CHECK(diags().empty());
            NW_CHECK(node("a") == nullptr); // the scope that defined the node ended
            // node, terminal and group: held by the object definition, whose attributes hold the group
            NW_CHECK(stats.numShaderInstances == inWorld + 3);
        }
        NW_CHECK(stats.numShaderInstances <= base); // everything is released with the session
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "Diamond")
        sectionDiamond();
    else if (section == "Order")
        sectionOrder();
    else if (section == "NodeWithReferences")
        sectionNodeWithReferences();
    else if (section == "OneKeyPerNode")
        sectionOneKeyPerNode();
    else if (section == "SharedNode")
        sectionSharedNode();
    else if (section == "Conversion")
        sectionConversion();
    else if (section == "Container")
        sectionContainer();
    else if (section == "ConsumerKeepsNode")
        sectionConsumerKeepsNode();
    else if (section == "RedefineAfterBind")
        sectionRedefineAfterBind();
    else if (section == "PreWorldSurface")
        sectionPreWorldSurface();
    else if (section == "PreWorldDisplacement")
        sectionPreWorldDisplacement();
    else if (section == "ObjectBlock")
        sectionObjectBlock();
    else if (section == "InstanceAndArchive")
        sectionInstanceAndArchive();
    else {
        std::fprintf(stderr, "test_assembly: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_assembly %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
