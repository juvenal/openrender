/*
 * Spec 034, Phase 5 (T076), labels networks, bxdf, closures: a connected value outside its parameter's range (FR-014, US3.3, O-2, Q5). One program, one section per
 * ctest (argv[1]).
 *
 *   ClampOncePerFrame      NetworkBxdf_ClampOncePerFrame      a connected roughness above its maximum at many points is clamped as a literal is, and one CODE_RANGE warning
 *                                                             is given for the (Bxdf, parameter) pair in the frame, not one per point or batch; a frame in range gives none
 *   ClampOncePerFrameIor   NetworkBxdf_ClampOncePerFrame_Ior  `ior` is OR_BXDF_REFUSE for a literal and clamps per point when connected: the frame is never refused
 *   IorExclusiveMin        NetworkBxdf_IorExclusiveMin        a connected ior at or below 0 becomes nextafterf(0, 1) (O-2); `create` still refuses a literal 0
 *
 * Red on the starting code: a Bxdf with a reference is refused with the interim CODE_INCAPABLE.
 */
#include <cmath>

#include "bxdf_net_support.h"

using namespace nwt;
using namespace nwb;
using namespace openrender::shading;

namespace {

    void sectionClamp() {
        // roughness <- 4 s: above its maximum 1 for s > 0.25. Oren-Nayar's sigma is the clamped roughness
        const SResult r = render("reyes", "rslo",
                                 scene("  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [4] \"reference float x\" [\"a:f\"]\n"
                                       "  Bxdf \"diffuse\" \"reference float roughness\" [\"b:f\"]\n"));
        NW_CHECK(r.errors() == 0 && r.points.size() > 100);
        int bad = 0, clamped = 0;
        for (const SPointTree &p : r.points) {
            const float want = std::min(1.0f, 4.0f * p.u);
            if (4.0f * p.u > 1.0f)
                ++clamped;
            if (want > 0.0f)
                bad += (p.lobes.size() == 1 && lobeIs(p.lobes[0], kClosureOrenNayar, {0.8f, 0.2f, 0.1f}, {want})) ? 0 : 1;
        }
        NW_CHECK(clamped > 10 && bad == 0);
        // one warning for the pair, however many points and batches (a frame renders several grids)
        if (r.warningsWith("connected parameter \"roughness\"") != 1) {
            std::fprintf(stderr, "expected one clamp warning, got %d\n", r.warningsWith("connected parameter \"roughness\""));
            dump("clamp", r.diag);
        }
        NW_CHECK(r.warningsWith("connected parameter \"roughness\"") == 1);
        NW_CHECK(r.warningsWith("Bxdf \"diffuse\"") == 1);
        NW_CHECK(r.batches > 0);
        // a connected value in range gives no warning
        const SResult ok = render("reyes", "rslo",
                                  scene("  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [0.5] \"reference float x\" [\"a:f\"]\n"
                                        "  Bxdf \"diffuse\" \"reference float roughness\" [\"b:f\"]\n"));
        NW_CHECK(ok.warningsWith("connected parameter") == 0);
        // a second frame in the same process warns again: the key is per frame
        const SResult again = render("zbuffer", "rslo",
                                     scene("  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [4] \"reference float x\" [\"a:f\"]\n"
                                           "  Bxdf \"diffuse\" \"reference float roughness\" [\"b:f\"]\n"));
        NW_CHECK(again.warningsWith("connected parameter \"roughness\"") == 1);
    }

    void sectionClampIor() {
        // ior <- -s: negative (or zero) at every point. The literal -1 refuses the statement; the connected value clamps per point and the frame renders
        const SResult r = render("reyes", "rslo",
                                 scene("  Pattern \"nw_s\" \"a\"\n  Pattern \"nw_scale\" \"b\" \"uniform float k\" [-1] \"reference float x\" [\"a:f\"]\n"
                                       "  Bxdf \"dielectric\" \"reference float ior\" [\"b:f\"]\n"));
        NW_CHECK(r.errors() == 0); // never refused
        NW_CHECK(r.points.size() > 100);
        int bad = 0;
        for (const SPointTree &p : r.points)
            bad += (p.lobes.size() == 2 && p.lobes[0].block.size() == 6 && p.lobes[0].block[4] == std::nextafter(0.0f, 1.0f)) ? 0 : 1;
        NW_CHECK(bad == 0);
        NW_CHECK(r.warningsWith("connected parameter \"ior\"") == 1);
        // the literal is still refused
        Session s;
        s.rib("Bxdf \"dielectric\" \"float ior\" [-1]\n");
        NW_CHECK(has(diags(), "outside its range; the statement is refused"));
        NW_CHECK(!attrs()->bxdf());
    }

    void sectionExclusiveMin() {
        // a uniform output of exactly 0 into ior: at the exclusive minimum, so it becomes the next float above 0
        const SResult r = render("reyes", "rslo",
                                 scene("  Pattern \"nw_uniform\" \"z\" \"uniform float f\" [0]\n  Bxdf \"dielectric\" \"reference float ior\" [\"z:f\"]\n"));
        NW_CHECK(r.errors() == 0 && r.points.size() > 100);
        int bad = 0;
        for (const SPointTree &p : r.points)
            bad += (p.lobes.size() == 2 && p.lobes[0].block[4] == std::nextafter(0.0f, 1.0f) && p.lobes[1].block[4] == std::nextafter(0.0f, 1.0f)) ? 0 : 1;
        NW_CHECK(bad == 0);
        // create still refuses a literal 0 (the descriptor's minimum is inclusive: only create knows ior = 0 is illegal)
        Session s;
        s.rib("Bxdf \"dielectric\" \"float ior\" [0]\n");
        NW_CHECK(has(diags(), "must be greater than 0"));
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "ClampOncePerFrame")
        sectionClamp();
    else if (section == "ClampOncePerFrameIor")
        sectionClampIor();
    else if (section == "IorExclusiveMin")
        sectionExclusiveMin();
    else {
        std::fprintf(stderr, "test_bxdf_clamp: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_bxdf_clamp %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
