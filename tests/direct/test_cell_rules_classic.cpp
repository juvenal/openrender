/*
 * Spec 042, Phase 4 (T084), Cell_Classic_*_<hider> and Cell_Direct_IR017_NotFired_<hider> (label direct; FR-020, US4): the interim rules of spec 035 are the permanent
 * rules of the `classic` cells, with their texts unchanged, on every hider. Usage: test_cell_rules_classic <Section> <hider>; the raytrace rows and the reyes and zbuffer
 * `Cell_Classic_*` rows are registered in Phase 4 (classic never needed Phase 5), the `direct` row for reyes and zbuffer in Phase 5.
 *
 *   BxdfSubstitute     a Bxdf under classic (no Integrator statement, and again with `Integrator "classic"`): the substitute surface renders, i.e. the picture of the same
 *                      scene with no material statement, byte for byte, and each Bxdf NAME warns once per frame (IR-026) with its whole text, at -t:4
 *   EmissiveSubstitute `Bxdf "emissive"` under classic is the same substitute (three objects, one name: one warning)
 *   SurfaceClosures    a Surface that cannot emit closures under closuremode both/closures renders as color with IR-017's text once per (shader, mode) (a wrapper of the
 *                      035 delegating backend, tests/closures/cldbl_backend.cpp, used as it is), and a capable one under closures with no consumer renders Ci 0 with its own
 *                      Oi and IR-018's text once (a consumer installed: no warning, trees delivered): the rules of these cells, read from the 035 harness
 *   DirectIr017        under `direct` a Surface object under closuremode closures/both (the Option, and the attribute on each object) renders as under color and IR-017
 *                      never fires; the classic render of the same scenes is the control that fires it
 *
 * The messages are pinned whole (phase4Support.h): changing one word of closureInterim.cpp (T087 changes comments only) fails here.
 */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "directHarness.h"
#include "phase4Support.h"

#include "cldbl_backend.h"
#include "mode_support.h"

using namespace directtest;

namespace {

    bool rendered(const char *what, const FbFrame &f, int wantWarnings) {
        bool ok = true;
        if (f.result.errors != 0) {
            std::printf("FAIL: %s: %d error(s); first: %s", what, f.result.errors, f.result.errorTexts.empty() ? "?\n" : f.result.errorTexts[0].c_str());
            ok = false;
        }
        if (wantWarnings >= 0 && f.result.warnings != wantWarnings) {
            std::printf("FAIL: %s: %d warning(s), expected %d; first: %s", what, f.result.warnings, wantWarnings, f.result.warningTexts.empty() ? "?\n" : f.result.warningTexts[0].c_str());
            ok = false;
        }
        if (litCount(f.result) < 16) {
            std::printf("FAIL: %s: only %d lit pixel(s): nothing was rendered, so a comparison with it proves nothing\n", what, litCount(f.result));
            ok = false;
        }
        if (!ok)
            DR_CHECK(false);
        return ok;
    }

    // dr-cell-bare is every Bxdf scene's reference: the same objects with no material statement, so the world's default surface governs each
    void substituteSection(const std::string &hider, const char *scene, const std::vector<std::string> &names) {
        const SessionOptions o = optionsFor(hider, "rslo", 4);
        const FbFrame reference = renderFb("dr-cell-bare.rib", o);
        if (!rendered("reference (no material statement)", reference, 0))
            return;
        for (const char *prepend : {"", "Integrator \"classic\"\n"}) {
            const std::string what = hider + " " + scene + (*prepend ? " (Integrator classic)" : "");
            const FbFrame f = renderFb(scene, o, prepend);
            if (!rendered(what.c_str(), f, (int)names.size()))
                continue;
            DR_CHECK_INT((int)f.delta.create, 0); // classic: the direct integrator is never created
            std::printf("%s: %d warning(s), %d lit pixel(s)\n", what.c_str(), f.result.warnings, litCount(f.result));
            for (const std::string &n : names)
                expectCount((what + ": " + n).c_str(), f.result.warningTexts, messageBxdfSubstitute(n), 1);
            DR_CHECK(DR_CHECK_IMAGES((what + ": the substitute surface against no material").c_str(), f.result, reference.result, (size_t)o.size * o.size, 0.0));
        }
    }

    // ---- the 035 harness (cldbl wrappers): IR-017 and IR-018 ---------------------------------------------------------------------------------------

    bool isIr017(const std::string &text, const char *mode) {
        const std::string tail = std::string("\" does not emit closures: it renders as color under closuremode \"") + mode + "\"";
        return text.find("Surface \"") != std::string::npos && text.find(tail) != std::string::npos; // the harness may prefix the file and line
    }

    void surfaceClosuresSection(const std::string &hider) {
        using namespace clmode;
        // IR-017: a Surface whose backend cannot emit closures renders as color under both and closures, one warning per (shader name, mode) per frame across 4 threads
        for (const char *mode : {"both", "closures"}) {
            SScene base;
            base.hider = hider;
            base.surface = "cl_probe"; // not closure capable
            base.consumer = true;
            base.threads = 4;
            base.size = 16;
            const SRun color = render(base);
            SScene s = base;
            s.attributeMode = mode;
            const SRun r = render(s);
            DR_CHECK(r.image == color.image);                 // as color
            DR_CHECK_INT((int)r.trees, 0);
            DR_CHECK(r.realPoints > 0 && r.realPoints == color.realPoints); // the shader ran: the point-count oracle of 035
            DR_CHECK_INT(r.warnings, 1);                      // once per (shader, mode) per frame
            DR_CHECK_INT(color.warnings, 0);
            int matching = 0;
            for (const std::string &w : r.warningTexts)
                matching += isIr017(w, mode) ? 1 : 0;
            DR_CHECK_INT(matching, 1);
            DR_CHECK(warningsNaming(r, "cl_probe", mode) == 1);
        }
        // IR-018: a capable surface under closures and no consumer: the gate is closed, Ci 0, its own Oi (0.25: cl_cutout), one warning per frame; with a consumer: none
        SScene base;
        base.hider = hider;
        base.surface = "cl_cutcap";
        base.attributeMode = "closures";
        base.opacity = 0.5f; // the object's Os differs from the shader's own Oi
        base.threads = 4;
        base.size = 16;
        SScene noConsumer = base;
        noConsumer.consumer = false;
        const SRun r = render(noConsumer);
        DR_CHECK_INT((int)r.trees, 0);
        DR_CHECK_INT(r.warnings, 1);
        int matching = 0;
        for (const std::string &w : r.warningTexts)
            matching += w.find(messageIr018()) != std::string::npos ? 1 : 0;
        DR_CHECK_INT(matching, 1);
        DR_CHECK(r.realPoints > 0); // the surface ran
        int checkedAlpha = 0;
        for (int y = 0; y < r.image.height; ++y)
            for (int x = 0; x < r.image.width; ++x) {
                DR_CHECK(r.image.at(x, y, 0) == 0.0f && r.image.at(x, y, 1) == 0.0f && r.image.at(x, y, 2) == 0.0f);
                if (hider != "zbuffer") { // the z-buffer hider writes no opacity
                    DR_CHECK_NEAR(r.image.at(x, y, 3), 0.25, 1e-6);
                    ++checkedAlpha;
                }
            }
        if (hider != "zbuffer")
            DR_CHECK_INT(checkedAlpha, 16 * 16); // every pixel's opacity was read
        SScene withConsumer = base;
        withConsumer.consumer = true;
        const SRun c = render(withConsumer);
        DR_CHECK_INT(c.warnings, 0);
        DR_CHECK(c.trees > 0);
    }

    // ---- direct: IR-017 never fires -------------------------------------------------------------------------------------------------------------

    void directIr017Section(const std::string &hider) {
        // (a) the Option, over dr-fb-error (matte x2, plastic): the classic control fires IR-017 once per shader name, the direct frame never does and renders as color
        for (const char *mode : {"both", "closures"}) {
            SessionOptions o = optionsFor(hider, "rslo", 4);
            const FbFrame color = renderFb("dr-fb-error.rib", o);
            o.closureMode = mode;
            const FbFrame classic = renderFb("dr-fb-error.rib", o);
            const FbFrame direct = renderFb("dr-fb-error.rib", o, "Integrator \"direct\"\n");
            const std::string what = std::string(hider) + " Option closuremode " + mode;
            if (!rendered((what + " color").c_str(), color, 0) || !rendered((what + " classic").c_str(), classic, 2) || !rendered((what + " direct").c_str(), direct, 0))
                continue;
            DR_CHECK(accepted(direct));
            int fired = 0;
            for (const std::string &w : classic.result.warningTexts)
                fired += isIr017(w, mode) ? 1 : 0;
            DR_CHECK_INT(fired, 2); // matte and plastic: the control fires
            DR_CHECK_INT(countContaining(direct.result.warningTexts, "does not emit closures"), 0);
            DR_CHECK(DR_CHECK_IMAGES((what + ": direct against color").c_str(), direct.result, color.result, (size_t)o.size * o.size, 0.0));
        }
        // (b) the attribute on each object (dr-cell-surface): the same
        {
            const SessionOptions o = optionsFor(hider, "rslo", 4);
            const FbFrame classic = renderFb("dr-cell-surface.rib", o);
            const FbFrame direct = renderFb("dr-cell-surface.rib", o, "Integrator \"direct\"\n");
            const std::string what = std::string(hider) + " Attribute closuremode closures";
            if (rendered((what + " classic").c_str(), classic, 2) && rendered((what + " direct").c_str(), direct, 0)) {
                DR_CHECK(accepted(direct));
                DR_CHECK_INT(countContaining(classic.result.warningTexts, "does not emit closures: it renders as color under closuremode \"closures\""), 2);
                DR_CHECK_INT(countContaining(direct.result.warningTexts, "does not emit closures"), 0);
                DR_CHECK(DR_CHECK_IMAGES((what + ": direct against classic").c_str(), direct.result, classic.result, (size_t)o.size * o.size, 0.0));
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    cldbl::registerBackend();
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string hider = argc > 2 ? argv[2] : "";
    int rc = 2;
    if (hider != "raytrace" && hider != "reyes" && hider != "zbuffer")
        std::printf("usage: test_cell_rules_classic <BxdfSubstitute|EmissiveSubstitute|SurfaceClosures|DirectIr017> <raytrace|reyes|zbuffer>\n");
    else if (which == "BxdfSubstitute") {
        substituteSection(hider, "dr-cell-bxdf.rib", {"diffuse", "plastic"});
        rc = DR_RESULT(("Cell_Classic_Bxdf_Substitute_" + hider).c_str());
    }
    else if (which == "EmissiveSubstitute") {
        substituteSection(hider, "dr-cell-emissive.rib", {"emissive"});
        rc = DR_RESULT(("Cell_Classic_Emissive_Substitute_" + hider).c_str());
    }
    else if (which == "SurfaceClosures") {
        surfaceClosuresSection(hider);
        rc = DR_RESULT(("Cell_Classic_Surface_Closures_" + hider).c_str());
    }
    else if (which == "DirectIr017") {
        directIr017Section(hider);
        rc = DR_RESULT(("Cell_Direct_IR017_NotFired_" + hider).c_str());
    }
    else
        std::printf("usage: test_cell_rules_classic <BxdfSubstitute|EmissiveSubstitute|SurfaceClosures|DirectIr017> <raytrace|reyes|zbuffer>\n");
    cldbl::unregisterBackend();
    return rc;
}
