/*
 * Spec 034, Phase 4 (T057), labels networks, state: Network_NoReferenceIsPlainInstance (FR-010, R16 item 3). A binding with no `reference` parameter is the plain
 * instance of its shader, not a group: the Surface, the Displacement and a Pattern node of a scene with no reference hold a CProgrammableShaderInstance and nothing
 * else, so the path of every such scene is the one the starting tree has. The test names no group type, so it compiles and passes on the starting code
 * (a characterisation, green on arrival) and must stay green when the group exists.
 */
#include "nw_support.h"

using namespace nwt;

int main() {
    {
        Session s;
        s.rib("Pattern \"nw_s\" \"a\"\nSurface \"nw_surface_c\"\nDisplacement \"nw_displace_local\"\n");
        CShaderInstance *a = node("a");
        NW_CHECK(a != nullptr && dynamic_cast<CProgrammableShaderInstance *>(a) != nullptr);
        CShaderInstance *surface = instanceOf(attrs()->surface());
        NW_CHECK(surface != nullptr && dynamic_cast<CProgrammableShaderInstance *>(surface) != nullptr);
        CShaderInstance *displacement = instanceOf(attrs()->displacement());
        NW_CHECK(displacement != nullptr && dynamic_cast<CProgrammableShaderInstance *>(displacement) != nullptr);
        NW_CHECK(diags().empty());
    }
    {
        // a Surface with a literal parameter and a light are plain instances too
        Session s;
        s.rib("Surface \"nw_surface_f\" \"float Kd\" [0.5]\nLightSource \"distantlight\" 1\n");
        CShaderInstance *surface = instanceOf(attrs()->surface());
        NW_CHECK(surface != nullptr && dynamic_cast<CProgrammableShaderInstance *>(surface) != nullptr);
        NW_CHECK(diags().empty());
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_plain_instance: %d check(s) failed\n", failures());
    return failures() == 0 ? 0 : 1;
}
