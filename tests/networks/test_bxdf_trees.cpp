/*
 * Spec 034, Phase 5 (T075), labels networks, bxdf, closures: the trees of a Bxdf whose parameters are connected to pattern nodes (FR-014, FR-015; US3.1 to
 * US3.2, SC-006). One program, one section per ctest (argv[1]; the PerPointTrees sections take the shader format as argv[2]).
 *
 *   PerPointTrees <fmt>      NetworkBxdf_PerPointTrees_{rslo,slo}  a connected float and a connected colour of each built-in: the tree's weight or parameter
 *                                                                  block holds the node's closed-form value at each point (the point's s and t are its u and v)
 *   FormatsHashEqual         NetworkBxdf_FormatsHashEqual          the trees are bit for bit the same in .rslo, .slo and a mix, and at 1, 2 and 4 threads
 *   NoReferenceTrees         NetworkBxdf_NoReferenceTreesUnchanged a Bxdf with no reference builds the trees of the starting tree (green on arrival)
 *   ColorSamples             NetworkBxdf_ColorSamplesLiteralOnly   a literal colour is converted by ColorSamples, a connected colour is used as computed (O-3)
 *   PreWorld                 Network_Scope_PreWorldBxdfWithReferencesKept   a pre-world Bxdf with references keeps its network through WorldBegin (M6)
 *   NodesOncePerBatch        NetworkBxdf_NodesRunOncePerBatch      with a consumer each node runs once per batch, before the batch's trees are delivered
 *
 * Red on the starting code: a Bxdf with a reference is refused with the interim CODE_INCAPABLE (and bxdfInstance.h has no network member).
 */
#include "bxdfInstance.h"
#include <functional>

#include "bxdf_net_support.h"

using namespace nwt;
using namespace nwb;
using namespace openrender::shading;

namespace {

    const float kEta0 = 0.0f;

    // Each case: the statements and, per point (u, v), the lobes it must build
    struct SCase {
            const char *name;
            std::string statements;
            std::function<bool(const SPointTree &)> check;
    };

    F3 cs() { return {0.8f, 0.2f, 0.1f}; }

    std::vector<SCase> cases() {
        std::vector<SCase> c;
        // diffuse: Kd <- s, roughness <- 0.5 s (above 0: Oren-Nayar with sigma = roughness)
        c.push_back({"diffuse",
                     "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n"
                     "  Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"] \"reference float roughness\" [\"b:f\"]\n",
                     [](const SPointTree &p) {
                         const float s = p.u;
                         return p.lobes.size() == 1 && lobeIs(p.lobes[0], kClosureOrenNayar, bxtree::times(s, cs()), {0.5f * s});
                     }});
        // plastic: Kd <- s, Ks <- 0.5 s, roughness <- 0.2 s, specularcolor <- nw_color's (s, t, 0.25); ior is its default 0 (no Fresnel)
        c.push_back({"plastic",
                     "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n"
                     "  Pattern \"nw_scale\" \"r\" \"uniform float k\" [0.2] \"reference float x\" [\"a:f\"]\n  Pattern \"nw_color\" \"c\"\n"
                     "  Bxdf \"plastic\" \"reference float Kd\" [\"a:f\"] \"reference float Ks\" [\"b:f\"] \"reference float roughness\" [\"r:f\"] \"reference color specularcolor\" [\"c:c\"]\n",
                     [](const SPointTree &p) {
                         const float s = p.u, t = p.v;
                         return p.lobes.size() == 2 && lobeIs(p.lobes[0], kClosureDiffuse, bxtree::times(s, cs()), {}) &&
                                lobeIs(p.lobes[1], kClosureMicrofacet, bxtree::times(0.5f * s, {s, t, 0.25f}), {0.2f * s, kEta0, (float)kMicrofacetReflect});
                     }});
        // conductor: Ks <- s, roughness <- 0.5 s (eta 0: no Fresnel term)
        c.push_back({"conductor",
                     "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n"
                     "  Bxdf \"conductor\" \"reference float Ks\" [\"a:f\"] \"reference float roughness\" [\"b:f\"]\n",
                     [](const SPointTree &p) {
                         const float s = p.u;
                         return p.lobes.size() == 1 && lobeIs(p.lobes[0], kClosureMicrofacet, bxtree::times(s, cs()), {0.5f * s, kEta0, (float)kMicrofacetReflect});
                     }});
        // dielectric: ior <- 1 + s (nw_add), roughness <- 0.1 s, reflectColor <- (s, t, 0.25), transmitColor <- nw_two's (s, t, 0.5)
        c.push_back({"dielectric",
                     "  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_add\" \"i\" \"reference float x\" [\"a:f\"] \"float y\" [1]\n"
                     "  Pattern \"nw_scale\" \"r\" \"uniform float k\" [0.1] \"reference float x\" [\"a:f\"]\n  Pattern \"nw_color\" \"c\"\n  Pattern \"nw_two\" \"two\"\n"
                     "  Bxdf \"dielectric\" \"reference float ior\" [\"i:f\"] \"reference float roughness\" [\"r:f\"] \"reference color reflectColor\" [\"c:c\"] \"reference color transmitColor\" [\"two:c\"]\n",
                     [](const SPointTree &p) {
                         const float s = p.u, t = p.v;
                         return p.lobes.size() == 2 && lobeIs(p.lobes[0], kClosureMicrofacet, {s, t, 0.25f}, {0.1f * s, 1.0f + s, (float)kMicrofacetReflect}) &&
                                lobeIs(p.lobes[1], kClosureMicrofacet, {s, t, 0.5f}, {0.1f * s, 1.0f + s, (float)kMicrofacetRefract});
                     }});
        return c;
    }

    void sectionPerPoint(const std::string &format) {
        for (const SCase &c : cases()) {
            for (const char *hider : {"reyes", "raytrace-hits"}) {
                const SResult r = render(hider, format, scene(c.statements));
                if (r.errors() != 0)
                    dump(c.name, r.diag);
                NW_CHECK(r.errors() == 0);
                NW_CHECK(r.points.size() > 100); // 32 x 32 pixels at least
                int bad = 0;
                for (const SPointTree &p : r.points) {
                    // a point where a closed form is 0 (u = 0: Kd, Ks or the weight is 0) has no lobes: the tree drops a zero weight (closureFlatten)
                    const bool good = !p.empty && (c.check(p) || (p.u == 0.0f && p.lobes.empty() && std::string(c.name) != "dielectric"));
                    if (!good && bad < 3) {
                        std::fprintf(stderr, "  %s: u %.9g v %.9g empty %d, %zu lobes:", c.name, p.u, p.v, (int)p.empty, p.lobes.size());
                        for (const Lobe &l : p.lobes) {
                            std::fprintf(stderr, " [id %d w %.7g %.7g %.7g block", l.id, l.weight[0], l.weight[1], l.weight[2]);
                            for (float f : l.block)
                                std::fprintf(stderr, " %.7g", f);
                            std::fprintf(stderr, "]");
                        }
                        std::fprintf(stderr, "\n");
                    }
                    bad += good ? 0 : 1;
                }
                if (bad != 0)
                    std::fprintf(stderr, "%s on %s (%s): %d of %zu points differ from the closed form\n", c.name, hider, format.c_str(), bad, r.points.size());
                NW_CHECK(bad == 0);
            }
        }
    }

    std::string mixedChain() {
        // nw_s (rslo) -> nw_scale_slo (slo) -> diffuse's Kd and roughness, plus a colour node, each layer's format the attribute at its statement
        return "  Attribute \"shade\" \"shaderformat\" [\"rslo\"]\n  Pattern \"nw_s\" \"a\"\n  Attribute \"shade\" \"shaderformat\" [\"slo\"]\n"
               "  Pattern \"nw_scale_slo\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n"
               "  Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"] \"reference float roughness\" [\"b:f\"]\n";
    }
    std::string chain(const char *scale) {
        return std::string("  Pattern \"nw_s\" \"a\"\n  Pattern \"") + scale + "\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n" +
               "  Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"] \"reference float roughness\" [\"b:f\"]\n";
    }

    void sectionFormatsHash() {
        const SResult rslo = render("reyes", "rslo", scene(chain("nw_scale")));
        const SResult slo = render("reyes", "slo", scene(chain("nw_scale")));
        const SResult mixed = render("reyes", "rslo", scene(mixedChain()));
        NW_CHECK(!rslo.points.empty());
        const uint64_t h = hashOfPoints(rslo.points);
        NW_CHECK(hashOfPoints(slo.points) == h);
        NW_CHECK(hashOfPoints(mixed.points) == h);
        for (int threads : {1, 2, 4}) {
            const SResult r = render("reyes", "rslo", scene(chain("nw_scale")), threads);
            if (hashOfPoints(r.points) != h)
                std::fprintf(stderr, "threads %d: the trees differ\n", threads);
            NW_CHECK(hashOfPoints(r.points) == h);
            const SResult rt = render("raytrace-hits", "rslo", scene(chain("nw_scale")), threads);
            const SResult rt1 = render("raytrace-hits", "rslo", scene(chain("nw_scale")), 1);
            NW_CHECK(hashOfPoints(rt.points) == hashOfPoints(rt1.points));
        }
    }

    void sectionNoReference() {
        // the starting tree's trees, byte for byte: a literal diffuse and a literal plastic (no node, no network)
        const SResult d = render("reyes", "rslo", scene("  Bxdf \"diffuse\" \"float Kd\" [0.7]\n"));
        NW_CHECK(d.errors() == 0 && d.points.size() > 100);
        int bad = 0;
        for (const SPointTree &p : d.points)
            bad += (p.lobes.size() == 1 && lobeIs(p.lobes[0], kClosureDiffuse, bxtree::times(0.7f, cs()), {}, 0.0f)) ? 0 : 1;
        NW_CHECK(bad == 0);
        const SResult pl = render("zbuffer", "rslo", scene("  Bxdf \"plastic\" \"float Kd\" [0.3] \"float Ks\" [0.6] \"float roughness\" [0.2] \"color specularcolor\" [0.5 0.25 1]\n"));
        bad = 0;
        for (const SPointTree &p : pl.points)
            bad += (p.lobes.size() == 2 && lobeIs(p.lobes[0], kClosureDiffuse, bxtree::times(0.3f, cs()), {}, 0.0f) &&
                    lobeIs(p.lobes[1], kClosureMicrofacet, bxtree::times(0.6f, {0.5f, 0.25f, 1.0f}), {0.2f, 0.0f, (float)kMicrofacetReflect}, 0.0f))
                       ? 0
                       : 1;
        NW_CHECK(bad == 0);
        NW_CHECK(d.runs.empty() && pl.runs.empty()); // no network: no node ran
    }

    void sectionColorSamples() {
        // ColorSamples with one component: nRGB converts a one-component colour (g) to (0.3 g, 0.3 g, 0.3 g)
        const std::string samples = "ColorSamples [0.3 0.3 0.3] [0.3333333 0.3333333 0.3333333]\n";
        // the literal colour [0.5] is converted by ColorSamples: specularcolor = 0.15 per channel; Ks = 1
        const SResult lit = render("reyes", "rslo", "  Color [0.5]\n  Bxdf \"plastic\" \"float Ks\" [1] \"color specularcolor\" [0.5]\n" + patch(), 1, true, samples);
        NW_CHECK(lit.errors() == 0 && lit.points.size() > 100);
        int bad = 0;
        for (const SPointTree &p : lit.points)
            bad += (p.lobes.size() == 2 && lobeIs(p.lobes[1], kClosureMicrofacet, {0.15f, 0.15f, 0.15f}, {0.1f, 0.0f, (float)kMicrofacetReflect})) ? 0 : 1;
        NW_CHECK(bad == 0);
        // the connected colour is used exactly as the node computed it: (s, t, 0.25), not converted
        const SResult con = render("reyes", "rslo",
                                   "  Color [0.5]\n  Pattern \"nw_color\" \"c\"\n  Bxdf \"plastic\" \"float Ks\" [1] \"reference color specularcolor\" [\"c:c\"]\n" + patch(), 1, true,
                                   samples);
        NW_CHECK(con.errors() == 0 && con.points.size() > 100);
        bad = 0;
        for (const SPointTree &p : con.points)
            bad += (p.lobes.size() == 2 && lobeIs(p.lobes[1], kClosureMicrofacet, {p.u, p.v, 0.25f}, {0.1f, 0.0f, (float)kMicrofacetReflect})) ? 0 : 1;
        NW_CHECK(bad == 0);
    }

    void sectionPreWorld() {
        Session s(false);
        s.rib("Pattern \"nw_s\" \"a\"\nBxdf \"diffuse\" \"reference float Kd\" [\"a:f\"]\n");
        NW_CHECK(diags().empty());
        const CBxdfInstance *before = bxdfInstanceOf(attrs()->bxdf());
        NW_CHECK(before != nullptr && before->network != nullptr && before->connections.size() == 1);
        s.world();
        const CBxdfInstance *after = bxdfInstanceOf(attrs()->bxdf());
        NW_CHECK(after != nullptr && after == before); // kept through WorldBegin, with its network
        NW_CHECK(after != nullptr && after->network != nullptr && after->network->layers.size() == 1);
        NW_CHECK(node("a") != nullptr);
    }

    void sectionNodesOnce() {
        const SResult r = render("reyes", "rslo", scene(chain("nw_scale")));
        NW_CHECK(r.batches > 0);
        const int s = r.runs.count("nw_s") ? r.runs.at("nw_s") : 0;
        const int sc = r.runs.count("nw_scale") ? r.runs.at("nw_scale") : 0;
        NW_CHECK(s == r.batches && sc == r.batches); // each node once per batch
        // before the trees are built: in every group of events up to a consume, both nodes ran
        int nodesSince = 0, consumes = 0;
        bool orderOk = true;
        for (const std::string &e : r.events) {
            if (e == "consume") {
                orderOk = orderOk && nodesSince == 2;
                nodesSince = 0;
                ++consumes;
            }
            else if (e.rfind("node:", 0) == 0)
                ++nodesSince;
        }
        NW_CHECK(orderOk && consumes == r.batches);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "PerPointTrees")
        sectionPerPoint(argc > 2 ? argv[2] : "rslo");
    else if (section == "FormatsHashEqual")
        sectionFormatsHash();
    else if (section == "NoReferenceTrees")
        sectionNoReference();
    else if (section == "ColorSamples")
        sectionColorSamples();
    else if (section == "PreWorld")
        sectionPreWorld();
    else if (section == "NodesOncePerBatch")
        sectionNodesOnce();
    else {
        std::fprintf(stderr, "test_bxdf_trees: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_bxdf_trees %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
