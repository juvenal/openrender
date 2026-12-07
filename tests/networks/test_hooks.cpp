/*
 * Spec 034, Phase 4 (T060), labels networks, state, shading_parity: the hooks a group meets (FR-016, FR-017, FR-018, K-1, O-1). One program, one section
 * per ctest (argv[1]).
 *
 *   UsedParameters       Network_UsedParameters_Union          the used parameters of a group are the union over every layer (a node that reads dPdu or
 *                                                             s makes the batch compute it, though the terminal never reads it)
 *   StaticForShading     Network_StaticForShading_Time        a node that reads time makes the frame not static for shading (17 strata); the same
 *                                                             frame with a node that does not is static
 *   PrimvarsBindTerminal Network_PrimvarsBindTerminal          findShaderParameter reaches the terminal's parameters only (O-1): a name the terminal and a
 *                                                             node share is the terminal's, a name only a node has is not found
 *   MessagesReadTerminal Network_MessagesReadTerminal          getName, getParameter, getParameterShape and shaderDescription of a group answer for its
 *                                                             terminal, .rslo and .slo (the message-passing builtins and shadername() ask the instance
 *                                                             the slot holds: US5.4, FR-018)
 *   SitesTakeGroup       Network_SitesTakeGroup                every site that reads a slot, with a group in it, on every camera hider and both formats:
 *                                                             shade() surface and displacement, displaceOnly with message passing, and the closure
 *                                                             planning step; no site fails and no backend is handed the group
 *
 * The images of the primitive-variable cases (the connection wins over a primitive variable named like the connected parameter; the node keeps its value
 * against a primitive variable named like its own parameter) are pixel probes (CMakeLists.txt, Network_PrimvarsBindTerminal_*).
 *
 * Red on the starting code: shaderGroup.h has no CShaderGroup (the red executable does not compile); and a statement with a reference is refused.
 */
#include <mutex>

#include "frameShadingTime.h"
#include "hider.h"
#include "nw_support.h"
#include "shaderGroup.h"
#include "shaderNetwork.h"
#include "shaderParameters.h"

using namespace nwt;
using namespace openrender::shading;

namespace {

    void sectionUsedParameters() {
        Session s;
        RiSurface("nw_surface_f", RI_NULL);
        const unsigned int plain = attrs()->usedParameters;
        NW_CHECK((plain & PARAMETER_DPDU) == 0 && (plain & PARAMETER_S) == 0);
        s.rib("Pattern \"nw_readall\" \"a\"\nSurface \"nw_surface_f\" \"reference float Kd\" [\"a:f\"]\n");
        NW_CHECK(diags().empty());
        const unsigned int networked = attrs()->usedParameters;
        NW_CHECK((networked & PARAMETER_DPDU) != 0); // read by the node only
        NW_CHECK((networked & PARAMETER_S) != 0);
        NW_CHECK((networked & plain) == plain); // a superset: the terminal's own are still there
        // the same for a displacement group
        RiSurface("nw_surface_c", RI_NULL);
        RiDisplacement("nw_displace_local", RI_NULL);
        const unsigned int dispPlain = attrs()->usedParameters;
        s.rib("Pattern \"nw_readall\" \"b\"\nDisplacement \"nw_displace\" \"reference float amount\" [\"b:f\"]\n");
        NW_CHECK((attrs()->usedParameters & PARAMETER_ALPHA) != 0 && (dispPlain & PARAMETER_ALPHA) == 0); // nw_readall reads alpha; the plain displacement does not
    }

    struct Seen {
            bool staticForShading;
            int numTimes;
    };
    std::mutex g_lock;
    std::vector<Seen> g_seen;
    void observeFrame(const CGridShadeReport &) {
        const openrender::FrameShadingTime &v = openrender::frameShadingTime();
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_seen.empty() || g_seen.back().staticForShading != v.staticForShading || g_seen.back().numTimes != v.numTimes)
            g_seen.push_back({v.staticForShading, v.numTimes});
    }

    // Spec 034 with spec 060: the frame's decision reads the group's timeGlobals() (a node's and the terminal's own reads of time, dtime and dPdtime), so a
    // network whose node or terminal reads time is shaded at the 17 strata; one that reads none stays static. Both shader formats (the argument)
    void sectionStaticForShading(const std::string &format) {
        struct Case {
                const char *label;
                const char *node;
                const char *terminal;
                bool expectStatic;
        };
        const Case cases[] = {
            {"no time", "nw_s", "nw_surface_f", true},
            {"node reads time", "nw_time", "nw_surface_f", false},
            {"terminal reads time", "nw_s", "nw_surface_time", false},
        };
        for (const char *hider : {"reyes", "raytrace"}) {
            for (const Case &c : cases) {
                const std::string chain = std::string("  Pattern \"") + c.node + "\" \"a\"\n  Surface \"" + c.terminal + "\" \"reference float Kd\" [\"a:f\"]\n" + kUnitPatch();
                g_seen.clear();
                setGridShadeObserver(observeFrame);
                renderFrame(frameText(hider, "hooks-time.tif", chain, format, "Shutter 0 1\n"));
                setGridShadeObserver(nullptr);
                NW_CHECK(diags().empty());
                NW_CHECK(g_seen.size() == 1);
                if (g_seen.size() != 1)
                    continue;
                if (g_seen[0].staticForShading != c.expectStatic || g_seen[0].numTimes != (c.expectStatic ? 1 : 17))
                    std::fprintf(stderr, "  %s on %s (%s): static %d, %d time(s); expected %s\n", c.label, hider, format.c_str(), g_seen[0].staticForShading ? 1 : 0, g_seen[0].numTimes,
                                 c.expectStatic ? "static, 1" : "not static, 17");
                NW_CHECK(g_seen[0].staticForShading == c.expectStatic);
                NW_CHECK(g_seen[0].numTimes == (c.expectStatic ? 1 : 17));
            }
        }
    }

    bool inList(const CVariable *list, const CVariable *p) {
        for (const CVariable *q = list; q != nullptr; q = q->next)
            if (q == p)
                return true;
        return false;
    }

    void sectionPrimvarsBindTerminal() {
        Session s;
        // the terminal nw_add has x, y and f; the node nw_scale has x, k and f: `x` is both, `k` the node's only, `y` the terminal's only
        s.rib("Pattern \"nw_s\" \"a\"\nPattern \"nw_scale\" \"b\" \"reference float x\" [\"a:f\"]\nSurface \"nw_add\" \"reference float x\" [\"b:f\"]\n");
        NW_CHECK(diags().empty());
        CShaderInstance *terminal = terminalOf(instanceOf(attrs()->surface()));
        CShaderInstance *nodeInstance = terminalOf(node("b"));
        NW_CHECK(terminal != nullptr && nodeInstance != nullptr && terminal != nodeInstance);
        if (terminal == nullptr || nodeInstance == nullptr)
            return;
        const CVariable *x = libshader::findShaderParameter(*attrs(), "x");
        NW_CHECK(x != nullptr && inList(terminal->parameters, x) && !inList(nodeInstance->parameters, x)); // the terminal's x
        const CVariable *y = libshader::findShaderParameter(*attrs(), "y");
        NW_CHECK(y != nullptr && inList(terminal->parameters, y));
        NW_CHECK(libshader::findShaderParameter(*attrs(), "k") == nullptr); // a node's own parameter is not reachable by a primitive variable
    }

    void sectionMessagesReadTerminal() {
        for (const char *format : {"rslo", "slo"}) {
            Session s(false);
            s.rib(std::string("Option \"shaderformat\" \"default\" [\"") + format + "\"]\n");
            s.world();
            s.rib("Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_msg\" \"reference float Kd\" [\"a:f\"]\n");
            if (!diags().empty())
                dump("messages", diags());
            NW_CHECK(diags().empty());
            CShaderInstance *group = instanceOf(attrs()->surface());
            CShaderGroup *g = dynamic_cast<CShaderGroup *>(group);
            NW_CHECK(g != nullptr);
            if (g == nullptr)
                continue;
            CShaderInstance *terminal = terminalOf(g);
            NW_CHECK(terminal != nullptr && terminal != g);
            NW_CHECK(std::strcmp(g->getName(), "nw_surface_msg") == 0); // shadername("surface"), the name the services answer
            NW_CHECK(g->shaderDescription() == terminal->shaderDescription());
            NW_CHECK(g->parameters == terminal->parameters);
            float ks = 0;
            NW_CHECK(g->getParameter("Ks", &ks, nullptr, nullptr) != 0 && ks == 0.5f); // the terminal's own parameter, as surface("Ks", x) reads it
            EVariableType type = TYPE_FLOAT;
            int numFloats = 0;
            NW_CHECK(g->getParameterShape("Ks", type, numFloats) && type == TYPE_FLOAT && numFloats == 1);
            NW_CHECK(g->getParameter("f", &ks, nullptr, nullptr) == 0); // the node's output is not a parameter of the terminal
            NW_CHECK(!g->getParameterShape("f", type, numFloats));
            NW_CHECK(g->requiredParameters() == (terminal->requiredParameters() | g->network().usedParameters));
            // and a displacement group reads its terminal the same way
            s.rib("Pattern \"nw_square\" \"d\"\nDisplacement \"nw_displace\" \"reference float amount\" [\"d:f\"]\n");
            CShaderInstance *dispGroup = instanceOf(attrs()->displacement());
            NW_CHECK(dispGroup != nullptr && std::strcmp(dispGroup->getName(), "nw_displace") == 0);
        }
    }

    void sectionSitesTakeGroup() {
        const std::string group = "  Pattern \"nw_s\" \"a\"\n  Surface \"nw_surface_msg\" \"reference float Kd\" [\"a:f\"]\n";
        const std::string displaced =
            "  Pattern \"nw_square\" \"d\"\n  Pattern \"nw_scale\" \"e\" \"uniform float k\" [0.1] \"reference float x\" [\"d:f\"]\n"
            "  Attribute \"displacementbound\" \"float sphere\" [0.2] \"string coordinatesystem\" [\"object\"]\n"
            "  Displacement \"nw_displace\" \"reference float amount\" [\"e:f\"]\n";
        for (const char *hider : {"reyes", "zbuffer", "raytrace", "raytrace-hits"}) {
            for (const char *format : {"rslo", "slo"}) {
                const std::string tag = std::string(hider) + "-" + format;
                // shade(): a surface group and a displacement group
                renderFrame(frameText(hider, "sites-sd.tif", displaced + group + std::string(kUnitPatch()), format));
                if (!diags().empty())
                    dump(tag.c_str(), diags());
                NW_CHECK(diags().empty());
                NW_CHECK(!fileBytes("sites-sd.tif").empty());
                // displaceOnly with message passing: a displacement that reads the Surface's Ks prepares the surface's group, which is not run
                renderFrame(frameText(hider, "sites-msg.tif",
                                      "  Attribute \"displacementbound\" \"float sphere\" [0.2] \"string coordinatesystem\" [\"object\"]\n  Displacement \"nw_disp_msg\"\n" + group +
                                          std::string(kUnitPatch()),
                                      format));
                if (!diags().empty())
                    dump(tag.c_str(), diags());
                NW_CHECK(diags().empty());
                NW_CHECK(!fileBytes("sites-msg.tif").empty());
                // the closure planning step reads the group's terminal (no shipped shader emits closures: IR-017, rendered as colour)
                renderFrame(frameText(hider, "sites-closures.tif", "  Attribute \"shade\" \"closuremode\" [\"both\"]\n" + group + std::string(kUnitPatch()), format));
                NW_CHECK(!fileBytes("sites-closures.tif").empty());
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "UsedParameters")
        sectionUsedParameters();
    else if (section == "StaticForShading")
        sectionStaticForShading(argc > 2 ? argv[2] : "rslo");
    else if (section == "PrimvarsBindTerminal")
        sectionPrimvarsBindTerminal();
    else if (section == "MessagesReadTerminal")
        sectionMessagesReadTerminal();
    else if (section == "SitesTakeGroup")
        sectionSitesTakeGroup();
    else {
        std::fprintf(stderr, "test_hooks: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_hooks %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
