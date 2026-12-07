/*
 * Spec 034, Phase 3 (T042), labels networks, scene_interface: the resolution and connection checks (contracts/reference-parameters.md "Resolution and
 * checks", rows 6 to 13, research R9; US1.4, US1.5, US4.1, US4.2, US4.7). The statements are read as RIB text in a renderer session; each case asserts the
 * diagnostic, that the previous binding is unchanged and that the keys of the following statements are those of a run that read nothing. One program, one
 * section per ctest (argv[1]). The accepted color / point-like pair needs a group and is in Phase 4 (T057); a connection that passes every check is refused
 * with the interim CODE_INCAPABLE of this phase (the group exists only from Phase 4: a valid connection is never silently dropped).
 *
 *   Handle      Network_Refusal_Resolve_Handle     row 6: a handle never defined, defined in a closed scope, defined later (US1.4, US1.5, US4.1); the
 *                                                  cycle cases (US4.7): `Pattern "a" "a" "reference float x" ["a:f"]` with no earlier a is unresolved, never a
 *                                                  separate error; with an earlier a it resolves to that earlier node, not to itself
 *   Output      Network_Refusal_Resolve_Output     row 7: an output the node does not have (the diagnostic lists its real outputs, or says it has none)
 *   Parameter   Network_Refusal_Resolve_Parameter  rows 8 and 9: a consumer parameter that does not exist, is an output, an array or a declared global
 *   Declared    Network_Refusal_Resolve_Declared   row 11: the declared type differs from the parameter's
 *   Types       Network_Refusal_Resolve_Types      row 12: float into color and point, point into vector, matrix into color, refused naming both types
 *   Uniform     Network_Refusal_Resolve_Uniform    row 13: a varying output into a uniform parameter ("must be declared varying")
 *   Interim     Network_Refusal_Resolve_Interim    a connection that passes every check is accepted since Phase 4 (a group is bound, a node with references is defined); a
 *                                                  Bxdf with a reference binds a network since Phase 5 (amended 2026-12-05 at implement, T064 and T083: the interim refusal of
 *                                                  the four statements is removed)
 *
 * Red on the starting code: the core does not check a reference (Surface and Displacement pass the parameter on, Pattern is ignored).
 */
#include "bxdfInstance.h"
#include "nw_support.h"
#include "shaderGroup.h"

using namespace nwt;

namespace {

    // nodes: a (nw_s: output f), p (nw_point: output p), c (nw_color: output c), m (nw_matrix: output m), plain (a surface used as a node: no output),
    // two (nw_two: outputs f and c)
    const char *kNodes =
        "Pattern \"nw_s\" \"a\"\n"
        "Pattern \"nw_point\" \"p\"\n"
        "Pattern \"nw_color\" \"c\"\n"
        "Pattern \"nw_matrix\" \"m\"\n"
        "Pattern \"nw_surface_f\" \"plain\"\n"
        "Pattern \"nw_two\" \"two\"\n";

    void surface(const char *what, const std::string &prelude, const std::string &parameter, const std::string &fragment, int code, const char *shader = "nw_surface_f") {
        expectRefused(what, prelude, std::string("Surface \"") + shader + "\" " + parameter + "\n", fragment, code);
    }

    void sectionHandle() {
        // never defined
        surface("never defined", kNodes, "\"reference float Kd\" [\"zz:f\"]", "no pattern node \"zz\" is defined in this scope at this statement", RIE_BADHANDLE);
        // the statement names the consumer, the parameter and the handle
        surface("names the parameter", kNodes, "\"reference float Kd\" [\"zz:f\"]", "parameter \"Kd\"", RIE_BADHANDLE);
        // defined in a closed scope
        expectRefused("closed scope", "AttributeBegin\nPattern \"nw_s\" \"inner\"\nAttributeEnd\n", "Surface \"nw_surface_f\" \"reference float Kd\" [\"inner:f\"]\n",
                      "no pattern node \"inner\" is defined in this scope at this statement", RIE_BADHANDLE);
        // defined later (the statement is read first)
        {
            const Run r = run("", "Surface \"nw_surface_f\" \"reference float Kd\" [\"later:f\"]\nPattern \"nw_s\" \"later\"\n", "later");
            NW_CHECK(has(r.diag, "no pattern node \"later\" is defined in this scope at this statement"));
            NW_CHECK(r.surfaceBefore == r.surfaceAfter); // the refused Surface changed nothing (the later Pattern is no Surface)
            NW_CHECK(r.handleDefined);
        }
        // US4.7, a cycle with no earlier node: unresolved, never a separate error (the statement is refused: nothing defined, no key)
        expectRefused("self reference", "", "Pattern \"nw_scale\" \"a\" \"reference float x\" [\"a:f\"]\n",
                      "no pattern node \"a\" is defined in this scope at this statement", RIE_BADHANDLE, "a");
        // with an earlier node of that handle the reference resolves to the EARLIER node, never to itself: every check passes, the statement defines a node
        // that is a group over the earlier one, and replaces the entry (amended 2026-12-05 at implement, T064: this case pinned the interim refusal of Phase 3)
        {
            Session s;
            RiPattern("nw_s", "a", RI_NULL);
            CShaderInstance *earlier = node("a");
            diags().clear();
            s.rib("Pattern \"nw_scale\" \"a\" \"reference float x\" [\"a:f\"]\n");
            NW_CHECK(!has(diags(), "no pattern node"));
            NW_CHECK(diags().empty());
            CShaderGroup *later = dynamic_cast<CShaderGroup *>(node("a"));
            NW_CHECK(earlier != nullptr && later != nullptr);
            NW_CHECK(later != nullptr && later->network().layers.size() == 1 && later->network().layers[0] == earlier);
        }
    }

    void sectionOutput() {
        surface("unknown output", kNodes, "\"reference float Kd\" [\"a:nope\"]", "node \"a\" (shader \"nw_s\") has no output \"nope\"; its outputs are: f", RIE_BADTOKEN);
        surface("two outputs listed", kNodes, "\"reference float Kd\" [\"two:zz\"]", "its outputs are: f, c", RIE_BADTOKEN);
        surface("node with no output", kNodes, "\"reference float Kd\" [\"plain:f\"]", "has no output parameters", RIE_BADTOKEN);
        surface("not an output parameter", kNodes, "\"reference float Kd\" [\"plain:Kd\"]", "has no output parameters", RIE_BADTOKEN);
    }

    void sectionParameter() {
        surface("no such parameter", kNodes, "\"reference float nonesuch\" [\"a:f\"]", "shader \"nw_surface_f\" has no parameter \"nonesuch\"", RIE_BADTOKEN);
        // the consumer parameter is an output
        surface("an output", kNodes, "\"reference float f\" [\"a:f\"]", "is an output", RIE_BADTOKEN, "nw_s");
        // an array
        surface("an array", kNodes, "\"reference float K\" [\"a:f\"]", "is an array", RIE_BADTOKEN, "nw_surface_array");
        // a declared global (an AOV): the loader turns the parameter into STORAGE_GLOBAL
        surface("a declared global", std::string(kNodes) + "Declare \"aov_f\" \"global varying float\"\n", "\"reference float aov_f\" [\"a:f\"]", "is a declared global", RIE_BADTOKEN, "nw_aov");
        // the same checks for a Displacement and for a Pattern's own parameters
        expectRefused("displacement", kNodes, "Displacement \"nw_displace\" \"reference float nonesuch\" [\"a:f\"]\n", "shader \"nw_displace\" has no parameter \"nonesuch\"", RIE_BADTOKEN);
        expectRefused("pattern", kNodes, "Pattern \"nw_scale\" \"n1\" \"reference float nonesuch\" [\"a:f\"]\n", "shader \"nw_scale\" has no parameter \"nonesuch\"", RIE_BADTOKEN, "n1");
    }

    void sectionDeclared() {
        surface("declared color, parameter float", kNodes, "\"reference color Kd\" [\"a:f\"]", "declared reference color but parameter \"Kd\" of \"nw_surface_f\" is float", RIE_BADTOKEN);
        surface("declared float, parameter color", kNodes, "\"reference float Kd\" [\"a:f\"]", "declared reference float but parameter \"Kd\" of \"nw_surface_c\" is color", RIE_BADTOKEN,
                "nw_surface_c");
    }

    void sectionTypes() {
        surface("float into color", kNodes, "\"reference color Kd\" [\"a:f\"]", "output \"f\" of \"a\" is float, parameter \"Kd\" of \"nw_surface_c\" is color", RIE_BADTOKEN, "nw_surface_c");
        surface("float into point", kNodes, "\"reference point p\" [\"a:f\"]", "is float", RIE_BADTOKEN, "nw_surface_point");
        surface("point into vector", kNodes, "\"reference vector v\" [\"p:p\"]", "output \"p\" of \"p\" is point, parameter \"v\" of \"nw_surface_point\" is vector", RIE_BADTOKEN,
                "nw_surface_point");
        surface("point into normal", kNodes, "\"reference normal n\" [\"p:p\"]", "is point", RIE_BADTOKEN, "nw_surface_point");
        surface("matrix into color", kNodes, "\"reference color Kd\" [\"m:m\"]", "is matrix, parameter \"Kd\" of \"nw_surface_c\" is color", RIE_BADTOKEN, "nw_surface_c");
        surface("color into float", kNodes, "\"reference float Kd\" [\"c:c\"]", "is color, parameter \"Kd\" of \"nw_surface_f\" is float", RIE_BADTOKEN);
    }

    void sectionUniform() {
        surface("varying into uniform", kNodes, "\"reference float Kd\" [\"a:f\"]", "output \"f\" of \"a\" is varying; parameter \"Kd\" of \"nw_surface_uniform\" is uniform and must be declared varying to be connected",
                RIE_BADTOKEN, "nw_surface_uniform");
    }

    void sectionInterim() {
        // a valid connection passes rows 6 to 13 and binds a group (Phase 4)
        for (const char *shader : {"nw_surface_f"}) {
            Session s;
            s.rib(kNodes);
            diags().clear();
            s.rib(std::string("Surface \"") + shader + "\" \"reference float Kd\" [\"a:f\"]\n");
            NW_CHECK(diags().empty());
            NW_CHECK(dynamic_cast<CShaderGroup *>(instanceOf(attrs()->surface())) != nullptr);
        }
        {
            Session s;
            s.rib(kNodes);
            diags().clear();
            s.rib("Surface \"nw_surface_c\" \"reference color Kd\" [\"c:c\"]\n");
            NW_CHECK(diags().empty());
            NW_CHECK(dynamic_cast<CShaderGroup *>(instanceOf(attrs()->surface())) != nullptr);
        }
        {
            Session s;
            s.rib(kNodes);
            diags().clear();
            s.rib("Displacement \"nw_displace\" \"reference float amount\" [\"a:f\"]\n");
            NW_CHECK(diags().empty());
            NW_CHECK(dynamic_cast<CShaderGroup *>(instanceOf(attrs()->displacement())) != nullptr);
        }
        {
            Session s;
            s.rib(kNodes);
            diags().clear();
            s.rib("Pattern \"nw_scale\" \"n1\" \"reference float x\" [\"a:f\"]\n");
            NW_CHECK(diags().empty());
            NW_CHECK(dynamic_cast<CShaderGroup *>(node("n1")) != nullptr);
        }
        // and so does a Bxdf, since Phase 5 (amended 2026-12-05 at implement, T083: this case pinned the interim refusal of the Bxdf statement)
        {
            Session s;
            s.rib(kNodes);
            diags().clear();
            s.rib("Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"]\n");
            NW_CHECK(diags().empty());
            const openrender::shading::CBxdfInstance *b = openrender::shading::bxdfInstanceOf(attrs()->bxdf());
            NW_CHECK(b != nullptr && b->network != nullptr && b->connections.size() == 1);
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string name = "Network_Refusal_Resolve_" + which;
    if (which == "Handle")
        sectionHandle();
    else if (which == "Output")
        sectionOutput();
    else if (which == "Parameter")
        sectionParameter();
    else if (which == "Declared")
        sectionDeclared();
    else if (which == "Types")
        sectionTypes();
    else if (which == "Uniform")
        sectionUniform();
    else if (which == "Interim")
        sectionInterim();
    else {
        std::printf("usage: test_refusal_resolve <Handle|Output|Parameter|Declared|Types|Uniform|Interim>\n");
        return 2;
    }
    if (failures() != 0) {
        std::printf("%s: FAILED (%d)\n", name.c_str(), failures());
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
