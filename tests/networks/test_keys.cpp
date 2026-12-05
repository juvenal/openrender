/*
 * Spec 034, Phase 3 (T044), labels networks, state: the instance keys a Pattern takes (FR-008, FR-009; research R5 and M1; the rule of
 * LightKey_NoLeakAcrossFailedLight extended). One program, one section per ctest (argv[1]).
 *
 *   FailedPatternThenLight   Network_Keys_FailedPatternThenLight   US4.6: a failed Pattern, then a good LightSource with a handle: the light takes the
 *                            key its handle gives, the key it takes without the failed statement; and without a handle the key of its ordinal
 *   OnePerNode               Network_Keys_OnePerNode               a good Pattern takes exactly one key at its statement (the ordinal key); two nodes take two
 *                            consecutive ones, in statement order
 *   RefusedTakesNone         Network_Keys_RefusedTakesNone         every class of refusal, the node rules included (a Pattern naming a light,
 *                            displacement, atmosphere or imager shader; nw_aov; a bad handle; a split refusal; an unresolved reference), takes no key
 *   PreWorldSharesOrdinal    Network_Keys_PreWorldSharesOrdinal    inherited behaviour, pinned, not a requirement (green on arrival: a characterisation):
 *                            with no FrameBegin RiWorldBegin resets shaderOrdinal to 0, so a pre-world Pattern node and the first world shader carry the
 *                            same key; with a FrameBegin the ordinals continue and the keys differ. Changing it would move every scene's keys (FR-021)
 */
#include "nw_support.h"

using namespace nwt;

namespace {

    // The key of the "distantlight" the session's current attributes carry (the default light RiWorldBegin binds is another shader)
    uint64_t distantLightKey() {
        for (CActiveLight *l = attrs()->lightSources; l != nullptr; l = l->next) {
            CShaderInstance *light = shaderInstanceOf(l->light);
            if (light != nullptr && std::strcmp(light->getName(), "distantlight") == 0)
                return light->instanceKey;
        }
        return 0;
    }

    uint64_t lightKeyAfter(const std::string &statements) {
        Session s;
        s.rib(statements);
        return distantLightKey();
    }

    void sectionFailedPatternThenLight() {
        const std::string failed = "Pattern \"nw_scale\" \"b\" \"reference float x\" [\"nowhere:f\"]\n";
        // a light with a handle takes the key its handle gives, whatever statement failed before it
        const uint64_t control = lightKeyAfter("LightSource \"distantlight\" \"h1\"\n");
        NW_CHECK(control != 0);
        NW_CHECK(lightKeyAfter(failed + "LightSource \"distantlight\" \"h1\"\n") == control);
        // a light with no handle takes the key of its ordinal: the failed Pattern did not advance the ordinal
        const uint64_t controlNoHandle = lightKeyAfter("LightSource \"distantlight\"\n");
        NW_CHECK(controlNoHandle != 0);
        NW_CHECK(lightKeyAfter(failed + "LightSource \"distantlight\"\n") == controlNoHandle);
        // and a good Pattern before it takes exactly one ordinal: the light's key is the next one
        const int base = ordinalOf(controlNoHandle);
        NW_CHECK(base >= 0);
        NW_CHECK(lightKeyAfter("Pattern \"nw_s\" \"a\"\nLightSource \"distantlight\"\n") == ordinalKey(static_cast<uint64_t>(base + 1)));
    }

    void sectionOnePerNode() {
        Session s;
        RiPattern("nw_s", "a", RI_NULL);
        CShaderInstance *a = node("a");
        RiPattern("nw_color", "b", RI_NULL);
        CShaderInstance *b = node("b");
        NW_CHECK(a != nullptr && b != nullptr);
        const int first = a != nullptr ? ordinalOf(a->instanceKey) : -1; // RiWorldBegin's default surface and light took the ordinals before
        NW_CHECK(first >= 0);
        NW_CHECK(b != nullptr && b->instanceKey == ordinalKey(static_cast<uint64_t>(first + 1)));
        RiSurface("nw_surface_f", RI_NULL); // the next statement continues the sequence: exactly two keys were taken
        NW_CHECK(instanceOf(attrs()->surface()) != nullptr && instanceOf(attrs()->surface())->instanceKey == ordinalKey(static_cast<uint64_t>(first + 2)));
        NW_CHECK(diags().empty());
    }

    void sectionRefusedTakesNone() {
        const std::string aov = "Declare \"aov_f\" \"global varying float\"\nPattern \"nw_s\" \"a\"\n";
        struct Case {
                const char *what;
                const char *prelude;
                const char *statement;
        };
        const Case cases[] = {
            {"split: a type", "Pattern \"nw_s\" \"a\"\n", "Pattern \"nw_scale\" \"n1\" \"reference string x\" [\"a:f\"]\n"},
            {"split: no colon", "Pattern \"nw_s\" \"a\"\n", "Pattern \"nw_scale\" \"n1\" \"reference float x\" [\"nocolon\"]\n"},
            {"unresolved", "", "Pattern \"nw_scale\" \"n1\" \"reference float x\" [\"nowhere:f\"]\n"},
            {"unknown output", "Pattern \"nw_s\" \"a\"\n", "Pattern \"nw_scale\" \"n1\" \"reference float x\" [\"a:nope\"]\n"},
            {"valid but interim", "Pattern \"nw_s\" \"a\"\n", "Pattern \"nw_scale\" \"n1\" \"reference float x\" [\"a:f\"]\n"},
            {"a light shader", "", "Pattern \"nw_light\" \"n1\"\n"},
            {"a displacement shader", "", "Pattern \"nw_disp\" \"n1\"\n"},
            {"an atmosphere shader", "", "Pattern \"nw_atmos\" \"n1\"\n"},
            {"an imager shader", "", "Pattern \"nw_imager\" \"n1\"\n"},
            {"not found", "", "Pattern \"no_such_node_shader\" \"n1\"\n"},
            {"empty handle", "", "Pattern \"nw_s\" \"\"\n"},
            {"bad handle", "", "Pattern \"nw_s\" \"two words\"\n"},
        };
        for (const Case &c : cases) {
            const Run control = run(c.prelude, "", "n1");
            const Run r = run(c.prelude, c.statement, "n1");
            if (r.nextKey != control.nextKey || r.handleDefined || r.diag.empty())
                std::fprintf(stderr, "%s: key %llu against control %llu, defined %d, %zu diagnostics\n", c.what, (unsigned long long)r.nextKey, (unsigned long long)control.nextKey,
                             (int)r.handleDefined, r.diag.size());
            NW_CHECK(r.nextKey == control.nextKey);
            NW_CHECK(!r.handleDefined);
            NW_CHECK(!r.diag.empty());
        }
        // nw_aov (R4): the channel must be declared before the shader loads
        {
            const Run control = run(aov, "", "n1");
            const Run r = run(aov, "Pattern \"nw_aov\" \"n1\"\n", "n1");
            NW_CHECK(r.nextKey == control.nextKey && !r.handleDefined && !r.diag.empty());
        }
    }

    void sectionPreWorldSharesOrdinal() {
        // no FrameBegin: RiWorldBegin resets shaderOrdinal to 0 and then binds the world's default surface (ordinal 0) and default light (1), so a
        // pre-world node (ordinal 0) and the world's default surface carry the same key, as a pre-world Displacement and the default surface do today
        {
            Session s(false);
            RiPattern("nw_s", "pre", RI_NULL);
            CShaderInstance *pre = node("pre");
            NW_CHECK(pre != nullptr && pre->instanceKey == ordinalKey(0));
            s.world();
            CShaderInstance *defaultSurface = instanceOf(attrs()->surface());
            NW_CHECK(defaultSurface != nullptr && std::strcmp(defaultSurface->getName(), "defaultsurface") == 0);
            NW_CHECK(defaultSurface != nullptr && pre != nullptr && defaultSurface->instanceKey == pre->instanceKey); // the shared key
            RiSurface("nw_surface_f", RI_NULL);                                                                       // the first user shader is the third instance of the world: ordinal 2
            NW_CHECK(instanceOf(attrs()->surface()) != nullptr && instanceOf(attrs()->surface())->instanceKey == ordinalKey(2));
        }
        // with a FrameBegin the ordinals continue through WorldBegin (it resets nothing): the default surface takes ordinal 1, not 0
        {
            diags().clear();
            RiBegin(RI_NULL);
            RiErrorHandler(capture);
            RiFormat(8, 8, 1);
            RiFrameBegin(1);
            RiPattern("nw_s", "pre", RI_NULL);
            CShaderInstance *pre = node("pre");
            RiWorldBegin();
            CShaderInstance *defaultSurface = instanceOf(attrs()->surface());
            NW_CHECK(pre != nullptr && pre->instanceKey == ordinalKey(0));
            NW_CHECK(defaultSurface != nullptr && pre != nullptr && defaultSurface->instanceKey == ordinalKey(1) && defaultSurface->instanceKey != pre->instanceKey);
            RiWorldEnd();
            RiFrameEnd();
            RiEnd();
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string name = "Network_Keys_" + which;
    if (which == "FailedPatternThenLight")
        sectionFailedPatternThenLight();
    else if (which == "OnePerNode")
        sectionOnePerNode();
    else if (which == "RefusedTakesNone")
        sectionRefusedTakesNone();
    else if (which == "PreWorldSharesOrdinal")
        sectionPreWorldSharesOrdinal();
    else {
        std::printf("usage: test_keys <FailedPatternThenLight|OnePerNode|RefusedTakesNone|PreWorldSharesOrdinal>\n");
        return 2;
    }
    if (failures() != 0) {
        std::printf("%s: FAILED (%d)\n", name.c_str(), failures());
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
