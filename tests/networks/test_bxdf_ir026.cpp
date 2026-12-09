/*
 * Spec 034, Phase 5 (T078), labels networks, bxdf, closures, shading_parity: a Bxdf network with and without a consumer (FR-015, FR-017; US3.4, US3.5; R12). One program,
 * one section per ctest (argv[1]).
 *
 *   NoConsumer          NetworkBxdf_NoConsumerIR026Identity   with no consumer the scene with `reference` parameters renders the image of the same scene without
 *                                                             them (IR-026's substitute surface), on every camera hider and both formats, and no node runs
 *   ModesNotGated       NetworkBxdf_ModesNotGated             under closuremode `both` and `closures` with a consumer the nodes run, are not suppressed by the
 *                                                             surface step's gate, and their own light loops see no light (the trees equal a plain node's)
 *   UsedParameters      Network_UsedParameters_BxdfConsumerOnly  the network's bits are in usedShaderParameters() only while a consumer is installed (R12)
 *
 * Red on the starting code: a Bxdf with a reference is refused with the interim CODE_INCAPABLE.
 */
#include "bxdfInstance.h"
#include "bxdf_net_support.h"
#include "shaderParameters.h"

using namespace nwt;
using namespace nwb;
using namespace openrender::shading;

namespace {

    const char *kLight = "  LightSource \"distantlight\" 1 \"float intensity\" [1] \"point from\" [0 0 0] \"point to\" [0 0 1]\n";

    void sectionNoConsumer() {
        const std::string withRefs = "  Pattern \"nw_s\" \"a\"\n  Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"]\n";
        const std::string without = "  Bxdf \"diffuse\" \"float Kd\" [0.5]\n";
        for (const char *hider : {"reyes", "zbuffer", "raytrace-hits"}) {
            for (const char *format : {"rslo", "slo"}) {
                const std::string tag = std::string(hider) + "-" + format;
                const SResult a = render(hider, format, scene(kLight + withRefs), 1, false);
                const std::string imageA = fileBytes("bxdf-net.tif");
                const SResult b = render(hider, format, scene(kLight + without), 1, false);
                const std::string imageB = fileBytes("bxdf-net.tif");
                NW_CHECK(!imageA.empty() && imageA == imageB);
                if (imageA != imageB)
                    std::fprintf(stderr, "%s: the images differ\n", tag.c_str());
                NW_CHECK(a.runs.empty()); // no consumer: the nodes are not run
                NW_CHECK(b.runs.empty());
                NW_CHECK(a.errors() == 0 && b.errors() == 0);
            }
        }
    }

    void sectionModes() {
        // nw_globals runs the light loops, gather and occlusion; it reports s. The control is a plain nw_s: equal trees mean the node saw no light and wrote nothing
        for (const char *mode : {"both", "closures", "color"}) {
            const std::string attr = std::string("  Attribute \"shade\" \"closuremode\" [\"") + mode + "\"]\n";
            const SResult withNode =
                render("reyes", "rslo", scene(attr + kLight + "  Pattern \"nw_globals\" \"g\"\n  Bxdf \"diffuse\" \"reference float Kd\" [\"g:f\"]\n"));
            const SResult plain = render("reyes", "rslo", scene(attr + kLight + "  Pattern \"nw_s\" \"g\"\n  Bxdf \"diffuse\" \"reference float Kd\" [\"g:f\"]\n"));
            NW_CHECK(withNode.errors() == 0 && plain.errors() == 0);
            NW_CHECK(withNode.runs.count("nw_globals") != 0 && withNode.runs.at("nw_globals") == withNode.batches); // the nodes run, not gated off
            NW_CHECK(hashOfPoints(withNode.points) == hashOfPoints(plain.points) && !withNode.points.empty());
        }
    }

    struct SNullConsumer : IClosureConsumer {
            void consume(CShadingContext &, const ClosureBatch &) override {}
    };

    void sectionUsedParameters() {
        const std::string refs = "Pattern \"nw_readall\" \"n\"\nBxdf \"diffuse\" \"reference float Kd\" [\"n:f\"]\n";
        const std::string plain = "Bxdf \"diffuse\"\n";
        unsigned int plainUsed = 0, noConsumerUsed = 0, consumerUsed = 0, consumerPlainUsed = 0;
        {
            Session s;
            s.rib(plain);
            plainUsed = attrs()->usedParameters;
        }
        {
            Session s;
            s.rib(refs);
            NW_CHECK(diags().empty());
            noConsumerUsed = attrs()->usedParameters;
        }
        SNullConsumer consumer;
        CShadingContext::setDefaultClosureConsumer(&consumer);
        {
            Session s;
            s.rib(plain);
            consumerPlainUsed = attrs()->usedParameters;
        }
        {
            Session s;
            s.rib(refs);
            NW_CHECK(diags().empty());
            consumerUsed = attrs()->usedParameters;
        }
        CShadingContext::setDefaultClosureConsumer(nullptr);
        // no consumer: the answer is the same Bxdf's without references (so the "static for shading" decision is unchanged)
        NW_CHECK(noConsumerUsed == plainUsed);
        NW_CHECK((noConsumerUsed & PARAMETER_ALPHA) == 0 && (noConsumerUsed & PARAMETER_DPDU) == 0);
        // a consumer: the nodes' bits join (nw_readall reads alpha, among every global)
        NW_CHECK((consumerUsed & PARAMETER_ALPHA) != 0);
        NW_CHECK((consumerUsed & consumerPlainUsed) == consumerPlainUsed && consumerUsed != consumerPlainUsed);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "NoConsumer")
        sectionNoConsumer();
    else if (section == "ModesNotGated")
        sectionModes();
    else if (section == "UsedParameters")
        sectionUsedParameters();
    else {
        std::fprintf(stderr, "test_bxdf_ir026: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_bxdf_ir026 %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
