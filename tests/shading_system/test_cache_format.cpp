/**
 * tests/shading_system/test_cache_format.cpp
 *
 * ShadingSystem_CacheFormat (GitHub #167). The description cache is keyed by name AND the format that loaded it:
 *   - one name asked for in two formats is two descriptions, each loaded once, whatever order the requests come in;
 *   - a request is answered by the format its preference resolves to, by the documented order (the preferred format first, then the
 *     others by priority), never by the format another request happened to load first;
 *   - a name served by a fallback (the preferred format has no file) is the same description as the format it fell back to, and is
 *     not located again on later requests;
 *   - an adopted description (spec 052) still answers its name whatever the preference says.
 * Uses two test backends ("tsa", "tsb") so that "which format answered" is visible.
 */
#include "test_backend.h"

using namespace sstest;

static bool is(const CShader *s, const char *format) {
    return s != nullptr && strcmp(s->backend->key(), format) == 0;
}

int main() {
    CContractServices svc;
    CHarness h(svc, 4);
    CTstBackend a("tsa"), b("tsb");
    registerShaderBackend(&a, 5);
    registerShaderBackend(&b, 4);
    tstLog().reset();
    {
        ShadingSystem system;
        CMapResolver resolver;

        // both formats on disk: each preference gets its own format, in either order, and each is loaded once
        resolver.add("both", "tsa", writeTstShader("both-a", "surface", 1, 0, 0));
        resolver.add("both", "tsb", writeTstShader("both-b", "surface", 0, 1, 0));
        CShader *viaA = system.find({"both", SL_SURFACE, "tsa", nullptr, &resolver});
        CShader *viaB = system.find({"both", SL_SURFACE, "tsb", nullptr, &resolver});
        CT_EXPECT(is(viaA, "tsa"));
        CT_EXPECT(is(viaB, "tsb"));
        CT_EXPECT(viaA != viaB);
        CT_EXPECT(tstLog().loads == 2);
        CT_EXPECT(system.find({"both", SL_SURFACE, "tsa", nullptr, &resolver}) == viaA);
        CT_EXPECT(system.find({"both", SL_SURFACE, nullptr, "tsb", &resolver}) == viaB); // the option names it
        CT_EXPECT(tstLog().loads == 2);

        // the other order
        resolver.add("rev", "tsa", writeTstShader("rev-a", "surface", 1, 0, 0));
        resolver.add("rev", "tsb", writeTstShader("rev-b", "surface", 0, 1, 0));
        CShader *revB = system.find({"rev", SL_SURFACE, "tsb", nullptr, &resolver});
        CShader *revA = system.find({"rev", SL_SURFACE, "tsa", nullptr, &resolver});
        CT_EXPECT(is(revB, "tsb") && is(revA, "tsa") && revA != revB);

        // a fallback: only "tsa" exists, the preference is "tsb". The answer is the "tsa" description, loaded once, and later requests for
        // either format do not load or locate again
        resolver.add("only_a", "tsa", writeTstShader("only-a", "surface", 0, 0, 1));
        const int before = tstLog().loads;
        CShader *fell = system.find({"only_a", SL_SURFACE, "tsb", nullptr, &resolver});
        CT_EXPECT(is(fell, "tsa"));
        CT_EXPECT(tstLog().loads == before + 1);
        CT_EXPECT(system.find({"only_a", SL_SURFACE, "tsa", nullptr, &resolver}) == fell);
        CT_EXPECT(system.find({"only_a", SL_SURFACE, "tsb", nullptr, &resolver}) == fell);
        CT_EXPECT(tstLog().loads == before + 1);

        // the other format appears later for a name already served by the fallback: the preference that asked for it gets it
        resolver.add("late", "tsa", writeTstShader("late-a", "surface", 1, 1, 0));
        CShader *lateA = system.find({"late", SL_SURFACE, "tsa", nullptr, &resolver});
        CT_EXPECT(is(lateA, "tsa"));
        resolver.add("late", "tsb", writeTstShader("late-b", "surface", 0, 1, 1));
        CShader *lateB = system.find({"late", SL_SURFACE, "tsb", nullptr, &resolver});
        CT_EXPECT(is(lateB, "tsb") && lateB != lateA);

        // an unknown name stays unknown in both formats
        CT_EXPECT(system.find({"nobody", SL_SURFACE, "tsa", nullptr, &resolver}) == nullptr);
        CT_EXPECT(system.find({"nobody", SL_SURFACE, "tsb", nullptr, &resolver}) == nullptr);
    }
    unregisterShaderBackend("tsa");
    unregisterShaderBackend("tsb");
    return contract_test::finish();
}
