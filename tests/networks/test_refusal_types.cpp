/*
 * Spec 034, Phase 3 (T043), labels networks, scene_interface: the statements that take no reference and the node rules (contracts/reference-parameters.md
 * "Who accepts it"; contracts/pattern-statement.md step 6; FR-006, FR-008, FR-013; US4.3). One program, one section per ctest (argv[1]).
 *
 *   Light, AreaLight, Atmosphere, Interior, Exterior, Imager
 *                         Network_Refusal_ShaderType_<statement>: a reference given to the statement is refused with CODE_INCAPABLE naming the shader
 *                         type and the parameter; nothing is bound or keyed, and the lights' failure exit clears pendingInstanceKey (the key a light
 *                         handle would have left pending moves the next light's key if it leaked)
 *   NodeType              Network_Refusal_ShaderType_NodeType: a Pattern naming a light, displacement, atmosphere or imager shader is refused naming the
 *                         type; no node, no key (the node rules run on the find() description before bind())
 *   Aov                   Network_Refusal_ShaderType_Aov: a node with a parameter that is a declared global (nw_aov, R4) is refused naming the parameter
 *   ObjectBlock           Network_Refusal_ShaderType_ObjectBlock: Pattern inside ObjectBegin is refused (Bad scope)
 *   NotFound              Network_Refusal_ShaderType_NotFound: a consumer or node shader that is not found behaves as today: the shading system's
 *                         diagnostic; a Surface binds nothing (as today), a Pattern defines nothing
 *
 * Red on the starting code: the six statements pass a reference on as an unknown parameter and Pattern is ignored.
 */
#include "nw_support.h"

using namespace nwt;

namespace {

    const char *kNodes = "Pattern \"nw_s\" \"a\"\n";

    // "a light", "an atmosphere": the article the diagnostics use
    const char *article(const std::string &noun) {
        return std::strchr("aeiou", noun[0]) != nullptr ? "an" : "a";
    }

    void sectionStatement(const std::string &statement, const char *typeName, bool light, bool preWorld) {
        // a light statement takes its handle (a number) before the parameter list
        const std::string handleSuffix = light ? " 7" : "";
        const std::string text = statement + handleSuffix + " \"reference float intensity\" [\"a:f\"]\n";
        const std::string fragment = std::string(article(typeName)) + " " + typeName + " shader takes no reference parameters";
        expectRefused(statement.c_str(), kNodes, text, fragment, RIE_INCAPABLE, nullptr, !preWorld);
        NW_CHECK(has(run(kNodes, text, nullptr, !preWorld).diag, "parameter \"reference float intensity\""));
        if (light) {
            // a handle the refused light carried must not become the key of the next light: with a handle ("h") and without
            const Run control = run(kNodes, "LightSource \"distantlight\" \"h2\"\n");
            const Run r = run(kNodes, statement + " \"h1\" \"reference float intensity\" [\"a:f\"]\nLightSource \"distantlight\" \"h2\"\n");
            NW_CHECK(has(r.diag, "takes no reference parameters"));
            NW_CHECK(r.nextKey == control.nextKey);
        }
    }

    void sectionNodeType() {
        expectRefused("light", kNodes, "Pattern \"nw_light\" \"n1\"\n", "shader \"nw_light\" is a light shader; a pattern node must be a surface shader", RIE_NOSHADER, "n1");
        expectRefused("displacement", kNodes, "Pattern \"nw_disp\" \"n1\"\n", "shader \"nw_disp\" is a displacement shader", RIE_NOSHADER, "n1");
        expectRefused("atmosphere", kNodes, "Pattern \"nw_atmos\" \"n1\"\n", "shader \"nw_atmos\" is an atmosphere shader", RIE_NOSHADER, "n1");
        expectRefused("imager", kNodes, "Pattern \"nw_imager\" \"n1\"\n", "shader \"nw_imager\" is an imager shader", RIE_NOSHADER, "n1");
    }

    void sectionAov() {
        const std::string prelude = std::string(kNodes) + "Declare \"aov_f\" \"global varying float\"\n";
        expectRefused("aov", prelude, "Pattern \"nw_aov\" \"n1\"\n", "parameter \"aov_f\" of shader \"nw_aov\" has the name and type of a declared global variable", RIE_CONSISTENCY, "n1");
    }

    void sectionObjectBlock() {
        Session s;
        s.rib("ObjectBegin \"o\"\nPattern \"nw_s\" \"n1\"\nObjectEnd\n");
        NW_CHECK(has(diags(), "Bad scope for \"RiPattern\""));
        NW_CHECK(node("n1") == nullptr);
        // outside the block the same statement defines the node
        s.rib("Pattern \"nw_s\" \"n1\"\n");
        NW_CHECK(node("n1") != nullptr);
    }

    void sectionNotFound() {
        // a Surface naming no shader: today's diagnostic, and the slot is bound to nothing
        {
            Session s;
            RiSurface("nw_surface_f", RI_NULL);
            diags().clear();
            s.rib(std::string(kNodes) + "Surface \"no_such_surface_shader\" \"reference float Kd\" [\"a:f\"]\n");
            NW_CHECK(has(diags(), "Failed to find shader \"no_such_surface_shader\""));
            NW_CHECK(!attrs()->surface());
        }
        // a Pattern naming no shader defines nothing and takes no key
        expectRefused("pattern not found", "", "Pattern \"no_such_node_shader\" \"n1\"\n", "Failed to find shader \"no_such_node_shader\"", RIE_NOSHADER, "n1");
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string name = "Network_Refusal_ShaderType_" + which;
    if (which == "Light")
        sectionStatement("LightSource \"distantlight\"", "light", true, false);
    else if (which == "AreaLight")
        sectionStatement("AreaLightSource \"arealight\"", "light", true, false);
    else if (which == "Atmosphere")
        sectionStatement("Atmosphere \"fog\"", "atmosphere", false, false);
    else if (which == "Interior")
        sectionStatement("Interior \"fog\"", "interior", false, false);
    else if (which == "Exterior")
        sectionStatement("Exterior \"fog\"", "exterior", false, false);
    else if (which == "Imager")
        sectionStatement("Imager \"background\"", "imager", false, true);
    else if (which == "NodeType")
        sectionNodeType();
    else if (which == "Aov")
        sectionAov();
    else if (which == "ObjectBlock")
        sectionObjectBlock();
    else if (which == "NotFound")
        sectionNotFound();
    else {
        std::printf("usage: test_refusal_types <Light|AreaLight|Atmosphere|Interior|Exterior|Imager|NodeType|Aov|ObjectBlock|NotFound>\n");
        return 2;
    }
    if (failures() != 0) {
        std::printf("%s: FAILED (%d)\n", name.c_str(), failures());
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
