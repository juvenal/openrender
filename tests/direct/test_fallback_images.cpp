/*
 * Spec 042, Phase 4 (T083), Fallback_*_<hider> and Direct_MixedSurfaceBxdf_<hider> (label direct; FR-017 to FR-020, US3, SC-003): what `direct` does with an object that
 * has only a Surface. Usage: test_fallback_images <Section> <hider> [format ...]; the raytrace rows are registered in Phase 4, the reyes and zbuffer rows in Phase 5
 * (T097: the same file, new registrations). The scenes are generated (specs/042-direct-integrator/tools/gen_scenes.py) and carry no Integrator or Option line: the
 * test puts its own in front, so one file is the classic scene and the direct scene.
 *
 *   Emission      dr-fb-mix (lit matte plane, plastic sphere, half opaque matte quad, a point light, a bound quad light, a fog) renders byte for byte the same under
 *                 `classic` and under `direct` with the default fallback, on each shader format given and on cells and hits (raytrace): SC-003. Under closuremode
 *                 "closures" the classic render reports IR-017 for each Surface and the direct one reports nothing (IR-017 never fires under direct), the images are
 *                 still the same. The frame is shown to have taken the integrator (create, prepare and finish ran) and its render slot to have run 0 times
 *                 (the Surface batches take the colour path), so the equality is not two classic frames.
 *   Hybrid        `hybrid` renders what `emission` renders, and both what classic renders (D6: no bounces)
 *   Error         `error`: one CODE_INCAPABLE error per shader name per frame (two names in the scene, two frames: four errors, each text twice), its whole text naming
 *                 the shader and the setting, at -t:4; the frame is rendered, not refused, and equals the classic render of the same scene with no Surface statement
 *                 (the world's default surface governs, never the user's shader); and a real orender run of the scene: exit status exactly 255 (-1), the image
 *                 written (a refused frame also exits 255 but writes none) and equal to orender's picture of the classic scene, one printed diagnostic per shader name
 *   AttributeWins the attribute over the option, scoped: option error with an `emission` block around the matte sphere (plastic and constant outside it report, matte
 *                 does not); option emission with an `error` block (matte reports, the plastic and constant outside the block do not)
 *   ClassicNoEffect under classic the three values give the same bytes as no statement and report nothing
 *   Mixed         a Bxdf plane behind a Surface sphere under direct: the sphere's fully covered pixels are the classic render's byte for byte, the plane's uncovered
 *                 pixels are the plane-only direct render's byte for byte and the closed form's within the closed-form tolerance of Phase 3
 *
 * Red on the Phase 3 tree is expected only where tasks.md says (Fallback_Error_*, Direct_MixedSurfaceBxdf_*); the others are green on arrival and their evidence is the
 * mutations of T089 (validation.md).
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <sys/wait.h>

#include "directHarness.h"
#include "phase3Support.h"
#include "phase4Support.h"

using namespace directtest;

namespace {

    // The classic and the direct frame of `scene`; `extra` is put after the Integrator line (an Option line)
    struct Pair {
            FbFrame classic, direct;
    };
    Pair renderPair(const std::string &scene, const SessionOptions &o, const std::string &extra = std::string()) {
        Pair p;
        p.classic = renderFb(scene, o, extra);
        p.direct = renderFb(scene, o, "Integrator \"direct\"\n" + extra);
        return p;
    }

    // wantWarnings < 0: the number of warnings is not checked; minLit: the least number of lit pixels a frame must have to count as rendered
    bool frameClean(const char *what, const FbFrame &f, int wantErrors = 0, int wantWarnings = 0, int minLit = 16) {
        bool ok = true;
        if (f.result.errors != wantErrors) {
            std::printf("FAIL: %s: %d error(s), expected %d; first: %s", what, f.result.errors, wantErrors, f.result.errorTexts.empty() ? "?\n" : f.result.errorTexts[0].c_str());
            ok = false;
        }
        if (wantWarnings >= 0 && f.result.warnings != wantWarnings) {
            std::printf("FAIL: %s: %d warning(s), expected %d; first: %s", what, f.result.warnings, wantWarnings, f.result.warningTexts.empty() ? "?\n" : f.result.warningTexts[0].c_str());
            ok = false;
        }
        if (litCount(f.result) < minLit) {
            std::printf("FAIL: %s: only %d lit pixel(s): nothing was rendered, so a comparison with it proves nothing\n", what, litCount(f.result));
            ok = false;
        }
        if (!ok)
            DR_CHECK(false);
        return ok;
    }

    void sectionEmission(const std::string &hider, const std::vector<std::string> &formats) {
        const std::vector<std::string> hits = hider == "raytrace" ? std::vector<std::string>{"cells", "hits"} : std::vector<std::string>{"cells"};
        for (const std::string &format : formats)
            for (const std::string &camera : hits)
                for (const char *mode : {"", "closures"}) {
                    SessionOptions o = optionsFor(hider, format, 1, camera);
                    o.closureMode = mode;
                    const std::string what = hider + " " + format + " camerahits=" + camera + " closuremode=" + (*mode ? mode : "(none)");
                    const Pair p = renderPair("dr-fb-mix.rib", o);
                    const bool closures = *mode != 0;
                    // the classic render reports IR-017 once per Surface shader name when closuremode is closures (matte and plastic, and the bound light's emitter
                    // if it is shaded at all), nothing otherwise: it is the control that shows the scene can raise IR-017, so the zero of the direct render means something
                    if (!frameClean((what + " classic").c_str(), p.classic, 0, closures ? -1 : 0))
                        continue;
                    if (closures) {
                        DR_CHECK_INT(countContaining(p.classic.result.warningTexts, messageIr017("matte", "closures")), 1);
                        DR_CHECK_INT(countContaining(p.classic.result.warningTexts, messageIr017("plastic", "closures")), 1);
                    }
                    if (!frameClean((what + " direct").c_str(), p.direct, 0, 0))
                        continue;
                    if (!accepted(p.direct)) {
                        std::printf("FAIL: %s: the direct frame never reached the integrator (create %llu, prepare %llu, finish %llu)\n", what.c_str(), (unsigned long long)p.direct.delta.create,
                                    (unsigned long long)p.direct.delta.prepare, (unsigned long long)p.direct.delta.finish);
                        DR_CHECK(false);
                        continue;
                    }
                    // measured: no Surface batch reaches the integrator's render slot
                    DR_CHECK_INT((int)p.direct.delta.render, 0);
                    DR_CHECK_INT((int)p.classic.delta.create, 0);
                    std::printf("%s: render slot calls %llu, lit %d\n", what.c_str(), (unsigned long long)p.direct.delta.render, litCount(p.direct.result));
                    DR_CHECK(DR_CHECK_IMAGES((what + ": classic against direct").c_str(), p.classic.result, p.direct.result, (size_t)o.size * o.size, 0.0));
                }
    }

    void sectionHybrid(const std::string &hider, const std::vector<std::string> &formats) {
        for (const std::string &format : formats) {
            const SessionOptions o = optionsFor(hider, format);
            const Pair emission = renderPair("dr-fb-mix.rib", o, "Option \"shade\" \"string surfacefallback\" [\"emission\"]\n");
            const Pair hybrid = renderPair("dr-fb-mix.rib", o, "Option \"shade\" \"string surfacefallback\" [\"hybrid\"]\n");
            const std::string what = hider + " " + format;
            if (!frameClean((what + " emission").c_str(), emission.direct) || !frameClean((what + " hybrid").c_str(), hybrid.direct) || !accepted(hybrid.direct) || !accepted(emission.direct))
                continue;
            DR_CHECK(DR_CHECK_IMAGES((what + ": hybrid against emission").c_str(), hybrid.direct.result, emission.direct.result, (size_t)o.size * o.size, 0.0));
            DR_CHECK(DR_CHECK_IMAGES((what + ": hybrid against classic").c_str(), hybrid.direct.result, emission.classic.result, (size_t)o.size * o.size, 0.0));
        }
    }

    void sectionClassicNoEffect(const std::string &hider, const std::vector<std::string> &formats) {
        for (const std::string &format : formats) {
            const SessionOptions o = optionsFor(hider, format);
            const FbFrame none = renderFb("dr-fb-mix.rib", o);
            const std::string what = hider + " " + format;
            if (!frameClean((what + " no statement").c_str(), none))
                continue;
            DR_CHECK_INT((int)none.delta.create, 0);
            for (const char *value : {"emission", "hybrid", "error"}) {
                const FbFrame f = renderFb("dr-fb-mix.rib", o, std::string("Option \"shade\" \"string surfacefallback\" [\"") + value + "\"]\n");
                if (!frameClean((what + " classic with " + value).c_str(), f))
                    continue;
                DR_CHECK_INT((int)f.delta.create, 0); // a classic frame never reaches the direct integrator, whatever the fallback says
                DR_CHECK(DR_CHECK_IMAGES((what + ": classic with " + value + " against no statement").c_str(), f.result, none.result, (size_t)o.size * o.size, 0.0));
            }
        }
    }

    // One frame of the scene as an archive: the integrator and the fallback lines go inside FrameBegin/FrameEnd, so each frame has its own ClosureFrame
    std::string frames(const std::string &scene, int count, const std::string &lines) {
        const std::string text = readSceneFile(scene);
        std::string all;
        for (int i = 1; i <= count; ++i)
            all += "FrameBegin " + std::to_string(i) + "\n" + lines + text + "FrameEnd\n";
        return all;
    }

    std::string readAll(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    // orender on a complete scene of tests/direct/scenes in the test's working directory; output (both streams) to `log`; the exit status, or -1000 when it did not exit
    int runOrender(const std::string &orender, const std::string &scene, const std::string &log) {
        const std::string command = "\"" + orender + "\" \"" + std::string(DR_SOURCE_DIR) + "/tests/direct/scenes/" + scene + "\" > \"" + log + "\" 2>&1";
        const int status = std::system(command.c_str());
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1000;
    }

    // The exit status of `Integrator "direct"` with surfacefallback error is -1 (255): a real run, because the harness's sink hides RiLastError. A refused frame also exits 255
    // and writes no image, so the image is part of the check: it must exist and equal what orender writes for the classic scene with no Surface statement.
    void sectionErrorExit(const std::string &orender) {
        const std::string work = workDir();
        const std::string image = work + "/dr-fb-error.tif";
        std::filesystem::remove(image);
        const int refRc = runOrender(orender, "dr-fb-error-nosurface-orender.rib", work + "/reference.log");
        DR_CHECK_INT(refRc, 0);
        const std::string reference = readAll(image);
        DR_CHECK(!reference.empty()); // the reference was written
        std::filesystem::remove(image);
        const int rc = runOrender(orender, "dr-fb-error-orender.rib", work + "/error.log");
        DR_CHECK_INT(rc, 255); // -1; a crash is another nonzero value
        const std::string rendered = readAll(image);
        DR_CHECK(!rendered.empty()); // a refused frame writes no image
        DR_CHECK(rendered == reference); // the default surface, byte for byte
        const std::string log = readAll(work + "/error.log");
        for (const char *shader : {"matte", "plastic"}) {
            const std::string message = messageFallbackError(shader);
            size_t n = 0;
            for (size_t at = log.find(message); at != std::string::npos; at = log.find(message, at + 1))
                ++n;
            if (n != 1) {
                std::printf("FAIL: orender printed the diagnostic of \"%s\" %zu time(s), expected 1\n", shader, n);
                DR_CHECK(false);
            }
        }
    }

    void sectionError(const std::string &hider, const std::string &orender) {
        SessionOptions o = optionsFor(hider, "rslo", 4);
        const std::string lines = "Integrator \"direct\"\nOption \"shade\" \"string surfacefallback\" [\"error\"]\n";
        const FbFrame error = renderFb("dr-fb-error.rib", o, lines);
        const FbFrame reference = renderFb("dr-fb-error-nosurface.rib", o);
        // two shader names (matte on two objects, plastic on one): two errors, each once, and nothing else
        if (error.result.errors != 2 || error.result.warnings != 0) {
            std::printf("FAIL: Error %s: %d error(s) and %d warning(s), expected 2 and 0; first error: %s", hider.c_str(), error.result.errors, error.result.warnings,
                        error.result.errorTexts.empty() ? "?\n" : error.result.errorTexts[0].c_str());
            DR_CHECK(false);
        }
        expectCount("Error matte", error.result.errorTexts, messageFallbackError("matte"), 1);
        expectCount("Error plastic", error.result.errorTexts, messageFallbackError("plastic"), 1);
        // the frame is rendered with the default surface, not refused: the integrator took it, the picture is lit and is the classic render of the scene with no Surface statement
        DR_CHECK(accepted(error));
        frameClean("Error reference", reference);
        DR_CHECK_INT(reference.result.errors, 0);
        DR_CHECK(litCount(error.result) >= 16);
        DR_CHECK(DR_CHECK_IMAGES("fallback error against the default surface", error.result, reference.result, (size_t)o.size * o.size, 0.0));
        // once per shader name PER FRAME: two frames, four errors, each text twice
        const FbFrame twice = renderFb("", o, "", frames("dr-fb-error.rib", 2, lines));
        DR_CHECK_INT(twice.result.errors, 4);
        expectCount("Error matte, two frames", twice.result.errorTexts, messageFallbackError("matte"), 2);
        expectCount("Error plastic, two frames", twice.result.errorTexts, messageFallbackError("plastic"), 2);
        DR_CHECK(accepted(twice));
        DR_CHECK_INT((int)twice.delta.create, 2); // one integrator instance per frame: the frames both ran under direct
        // orender's own exit status and image (the scene is the raytrace one; Phase 5 adds the reyes and zbuffer scenes with its rows)
        if (hider == "raytrace" && !orender.empty())
            sectionErrorExit(orender);
    }

    void sectionAttributeWins(const std::string &hider) {
        const SessionOptions o = optionsFor(hider, "rslo", 4);
        // option error, an emission block around the matte sphere: the plastic sphere and the constant plane outside the block are refused, the matte one is not
        const FbFrame a = renderFb("dr-fb-attr-error.rib", o, "Integrator \"direct\"\n");
        DR_CHECK(accepted(a));
        DR_CHECK_INT(a.result.errors, 2);
        expectCount("attr error: plastic", a.result.errorTexts, messageFallbackError("plastic"), 1);
        expectCount("attr error: constant", a.result.errorTexts, messageFallbackError("constant"), 1);
        expectCount("attr error: matte (the attribute wins)", a.result.errorTexts, messageFallbackError("matte"), 0);
        DR_CHECK(litCount(a.result) >= 16);
        // option emission, an error block around the matte sphere: only the matte sphere is refused, and what follows the block is not (the attribute is scoped)
        const FbFrame b = renderFb("dr-fb-attr-emission.rib", o, "Integrator \"direct\"\n");
        DR_CHECK(accepted(b));
        DR_CHECK_INT(b.result.errors, 1);
        expectCount("attr emission: matte (the attribute wins)", b.result.errorTexts, messageFallbackError("matte"), 1);
        expectCount("attr emission: plastic (scoped)", b.result.errorTexts, messageFallbackError("plastic"), 0);
        expectCount("attr emission: constant (scoped)", b.result.errorTexts, messageFallbackError("constant"), 0);
        DR_CHECK(litCount(b.result) >= 16);
        // under classic neither scene reports anything
        for (const char *scene : {"dr-fb-attr-error.rib", "dr-fb-attr-emission.rib"}) {
            const FbFrame c = renderFb(scene, o);
            DR_CHECK_INT(c.result.errors, 0);
            DR_CHECK_INT(c.result.warnings, 0);
            DR_CHECK_INT((int)c.delta.create, 0);
        }
    }

    // The gap that let Phase 3 pass: Plan_Direct_* (test_plan_rows) sets the transport on a hand-built ClosureFrame, so nothing proved a real `Integrator "direct"` frame plans the
    // Direct rows. Here the frame is real, under `closuremode` closures (where the Classic plan would say IR-017) and with the fallback `error` (where the Direct plan reports),
    // then a classic frame right after it in the same process: the transport is decided per frame, no Direct is left over.
    void sectionRealFramePlan(const std::string &hider) {
        SessionOptions o = optionsFor(hider, "rslo", 4);
        o.closureMode = "closures";
        const std::string error = "Integrator \"direct\"\nOption \"shade\" \"string surfacefallback\" [\"error\"]\n";
        const FbFrame direct = renderFb("dr-fb-error.rib", o, error);
        DR_CHECK(accepted(direct));
        DR_CHECK_INT(direct.result.errors, 2); // the Direct row of the plan: matte and plastic are refused by the fallback
        DR_CHECK_INT(countContaining(direct.result.warningTexts, "does not emit closures"), 0); // and IR-017, the Classic row, never fires
        // with no closuremode at all (the inline fast test of shade() must still consult the plan under direct: the fallback applies to a Surface in a frame that sets no mode)
        SessionOptions unset = o;
        unset.closureMode = "";
        const FbFrame noMode = renderFb("dr-fb-error.rib", unset, error);
        DR_CHECK(accepted(noMode));
        DR_CHECK_INT(noMode.result.errors, 2);
        const FbFrame emission = renderFb("dr-fb-error.rib", o, "Integrator \"direct\"\n");
        DR_CHECK(accepted(emission));
        DR_CHECK_INT(emission.result.errors, 0);
        DR_CHECK_INT(emission.result.warnings, 0);
        const FbFrame classic = renderFb("dr-fb-error.rib", o, "Option \"shade\" \"string surfacefallback\" [\"error\"]\n");
        DR_CHECK_INT((int)classic.delta.create, 0);
        DR_CHECK_INT(classic.result.errors, 0); // a classic frame after a direct one: the fallback has no effect, nothing stale
        DR_CHECK_INT(countContaining(classic.result.warningTexts, "does not emit closures: it renders as color under closuremode \"closures\""), 2);
        DR_CHECK(litCount(classic.result) >= 16);
    }

    // The coverage of the Surface sphere (radius 0.03, centred, orthographic window +-0.05) at pixel (px, py) of an 8 x 8 frame: 1 fully covered, 0 not at all, -1 partial.
    // The sphere-only frame's alpha says it, except on the z-buffer hider, which writes no opacity: there the pixel's four corners say it, geometrically
    int sphereCoverage(const std::string &hider, const SessionResult &sphere, int px, int py, int size) {
        if (hider != "zbuffer") {
            const float alpha = pixelAt(sphere, px, py, 3);
            return alpha == 1.0f ? 1 : (alpha == 0.0f ? 0 : -1);
        }
        const double w = 0.05, r = 0.03;
        int inside = 0;
        for (int cy = 0; cy < 2; ++cy)
            for (int cx = 0; cx < 2; ++cx) {
                const double x = -w + (px + cx) * 2.0 * w / size, y = w - (py + cy) * 2.0 * w / size;
                inside += (x * x + y * y < r * r) ? 1 : 0;
            }
        if (inside == 4)
            return 1;
        if (inside > 0)
            return -1;
        // no corner inside: the circle can still clip an edge only when the pixel is closer than r to the centre along an axis
        const double cx0 = -w + px * 2.0 * w / size, cx1 = -w + (px + 1) * 2.0 * w / size, cy0 = w - (py + 1) * 2.0 * w / size, cy1 = w - py * 2.0 * w / size;
        const double nx = std::max(cx0, std::min(0.0, cx1)), ny = std::max(cy0, std::min(0.0, cy1));
        return (nx * nx + ny * ny < r * r) ? -1 : 0;
    }

    void sectionMixed(const std::string &hider) {
        SessionOptions o = optionsFor(hider, "rslo", 1, "cells", 8);
        const FbFrame mixed = renderFb("dr-fb-mixed.rib", o, "Integrator \"direct\"\n");
        const FbFrame classic = renderFb("dr-fb-mixed.rib", o);
        const FbFrame plane = renderFb("dr-fb-mixed-plane.rib", o, "Integrator \"direct\"\n");
        const FbFrame sphere = renderFb("dr-fb-mixed-sphere.rib", o); // classic: its alpha is the sphere's coverage
        // the classic render of a Bxdf plane reports the substitute (IR-026), once: it is the control, not an error
        if (!frameClean("Mixed direct", mixed) || !frameClean("Mixed plane", plane) || !frameClean("Mixed sphere", sphere, 0, 0, 8))
            return;
        const bool opacityWritten = hider != "zbuffer"; // the z-buffer hider writes no alpha: its "full" and "none" pixels come from the sphere's geometry
        DR_CHECK_INT(classic.result.errors, 0);
        DR_CHECK_INT(classic.result.warnings, 1);
        DR_CHECK(accepted(mixed));
        DR_CHECK(mixed.delta.render >= 1); // the plane went through the integrator's render slot
        DR_CHECK(plane.delta.render >= 1);
        int full = 0, none = 0;
        double worstPlane = 0;
        const double centre = pointPlane(0, 0, 0.8, 10.0, 4.0);
        for (int py = 0; py < o.size; ++py)
            for (int px = 0; px < o.size; ++px) {
                const int cover = sphereCoverage(hider, sphere.result, px, py, o.size);
                if (cover == 1) {
                    ++full;
                    for (int c = 0; c < (opacityWritten ? 4 : 3); ++c)
                        DR_CHECK_BITS(pixelAt(mixed.result, px, py, c), pixelAt(classic.result, px, py, c)); // the sphere is the classic one, untouched by the plane
                    DR_CHECK(pixelAt(mixed.result, px, py, 0) > 0.0f);                                          // and lit: a covered pixel that is black proves nothing
                    DR_CHECK(std::fabs(pixelAt(mixed.result, px, py, 0) - pixelAt(plane.result, px, py, 0)) > 1e-3f); // it differs from the plane behind it
                }
                else if (cover == 0) {
                    ++none;
                    for (int c = 0; c < (opacityWritten ? 4 : 3); ++c)
                        DR_CHECK_BITS(pixelAt(mixed.result, px, py, c), pixelAt(plane.result, px, py, c)); // the plane is the plane-only render, untouched by the sphere
                    for (int c = 0; c < 3; ++c)
                        worstPlane = std::max(worstPlane, std::fabs((double)pixelAt(mixed.result, px, py, c) -
                                                                    pixelMean(px, py, o.size, 0.05, [](double x, double y) { return pointPlane(x, y, 0.8, 10.0, 4.0); })));
                }
            }
        std::printf("Mixed %s: %d full-coverage and %d uncovered pixel(s); plane against the closed form: max %.3e (limit %.3e)\n", hider.c_str(), full, none, worstPlane,
                    1.5e-4 * centre);
        DR_CHECK(full >= 8);
        DR_CHECK(none >= 8);
        DR_CHECK(worstPlane <= 1.5e-4 * centre);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    const std::string hider = argc > 2 ? argv[2] : "";
    std::vector<std::string> formats;
    for (int i = 3; i < argc; ++i)
        formats.push_back(argv[i]);
    if (formats.empty())
        formats.push_back("rslo");
    if (hider != "raytrace" && hider != "reyes" && hider != "zbuffer") {
        std::printf("usage: test_fallback_images <Emission|Hybrid|Error|AttributeWins|ClassicNoEffect|RealFramePlan|Mixed> <raytrace|reyes|zbuffer> [rslo] [slo]\n");
        return 2;
    }
    std::string name;
    if (which == "Emission") {
        sectionEmission(hider, formats);
        name = "Fallback_Emission_ByteIdentical_" + hider;
    }
    else if (which == "Hybrid") {
        sectionHybrid(hider, formats);
        name = "Fallback_Hybrid_EqualsEmission_" + hider;
    }
    else if (which == "Error") {
        sectionError(hider, argc > 3 ? argv[3] : "");
        name = "Fallback_Error_Diagnostic_" + hider;
    }
    else if (which == "AttributeWins") {
        sectionAttributeWins(hider);
        name = "Fallback_AttributeWins_" + hider;
    }
    else if (which == "ClassicNoEffect") {
        sectionClassicNoEffect(hider, formats);
        name = "Fallback_Classic_NoEffect_" + hider;
    }
    else if (which == "RealFramePlan") {
        sectionRealFramePlan(hider);
        name = "Plan_Direct_RealFrame_" + hider;
    }
    else if (which == "Mixed") {
        sectionMixed(hider);
        name = "Direct_MixedSurfaceBxdf_" + hider;
    }
    else {
        std::printf("usage: test_fallback_images <Emission|Hybrid|Error|AttributeWins|ClassicNoEffect|RealFramePlan|Mixed> <raytrace|reyes|zbuffer> [rslo] [slo]\n");
        return 2;
    }
    return DR_RESULT(name.c_str());
}
