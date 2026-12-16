/*
 * Spec 042, Phase 2 (T033), Plan_Direct_* (contracts/estimator-and-cells.md section 2; FR-017, FR-020): the rows of planSurfaceStep() for the integrator and the
 * fallback option. Every `direct` frame is refused in Phase 2 (no hider provides the capabilities), so the function is called directly inside a shading call of a
 * classic frame, with a ClosureFrame of the test's own installed on the context for the call.
 *
 *   Plan_Direct_NoSurface     direct, nothing governing: the no-shader plan, any closuremode, no diagnostic
 *   Plan_Direct_SurfaceEmission / _Hybrid  direct, Surface, closuremode closures: the colour path (buildTrees false, the lighting gate open), the surface kept, and
 *                             IR-017 never fires
 *   Plan_Direct_SurfaceError  fallback error: one CODE_INCAPABLE error per shader name per frame naming the shader and the setting, error severity, and the surface
 *                             replaced by the default surface (never the user's)
 *   Plan_Direct_BxdfConsumer  direct, Bxdf, a consumer: trees built and delivered, the Surface slot does not run
 *   Plan_Classic_Rows         the classic rows are 035's, text unchanged: IR-017 for a Surface under `closures`, IR-026 for a Bxdf with no consumer
 *
 * Red on the Phase 1 tree: does not compile (ClosureFrame::setTransport, ClosureFrame::setSurfaceFallback).
 */
#include <cstdio>
#include <cstring>
#include <string>

#include "directHarness.h"
#include "lightHarness.h"
#include "libshader/closures/closureFrame.h"
#include "libshader/closures/closureStep.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/shaderRefs.h"
#include "ri.h"
#include "state/stateVocabulary.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    const char *kSurfaceScene = "FrameBegin 1\nProjection \"orthographic\"\nWorldBegin\nSurface \"constant\"\nBxdf \"diffuse\"\nPolygon \"P\" [-1 1 1  1 1 1  1 -1 1  -1 -1 1]\nWorldEnd\nFrameEnd\n";
    const char *kBxdfScene = "FrameBegin 1\nProjection \"orthographic\"\nWorldBegin\nBxdf \"diffuse\"\nPolygon \"P\" [-1 1 1  1 1 1  1 -1 1  -1 -1 1]\nWorldEnd\nFrameEnd\n";

    struct Probe {
            bool ran = false;
    };

    // Runs `body` once inside the first shading call of a classic raytrace frame of `rib`
    template <typename F>
    void inShading(const char *rib, F &&body) {
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.closureMode = "closures"; // a consumer is installed below, so the classic frame delivers
        o.rib = rib;
        Probe probe;
        lighttest::CHarnessConsumer consumer([&](CShadingContext &ctx, const ClosureBatch &, lighttest::CRecorder &) {
            if (probe.ran)
                return;
            probe.ran = true;
            body(ctx);
        });
        o.consumer = &consumer;
        (void)runSession(o);
        DR_CHECK(probe.ran); // the body ran: a body that never ran passes every check in it (found by the T063 mutation of the Direct row, which this file passed)
    }

    struct Planned {
            SurfaceStepPlan plan;
            CShaderInstance *surface;
            unsigned used;
    };
    Planned planWith(CShadingContext &ctx, ClosureFrame &frame, ClosureFrame::Transport transport, SurfaceFallback fallback, ClosureMode scene, bool surfaceGoverns = true) {
        (void)scene;
        const ClosureFrame *previous = ctx.closureFrame();
        frame.setTransport(transport);
        frame.setSurfaceFallback(fallback);
        ctx.setClosureFrame(&frame);
        // The scene binds a Surface and then a Bxdf (a Bxdf object is what delivers a batch, so the body runs at all): plan for the Surface alone, as the object would be if it were
        // bound last
        const CAttributes &current = *ctx.currentShadingState->currentAttributes;
        CAttributes attrs(&current);
        if (surfaceGoverns)
            attrs.bindSurface(current.surface());
        Planned p;
        p.surface = shaderInstanceOf(attrs.surface());
        p.used = 0;
        ShaderGlobals globals = {};
        p.plan = planSurfaceStep(ctx, attrs, p.surface, globals, p.used);
        ctx.setClosureFrame(previous);
        return p;
    }

    void sectionSurfaceKept(const char *name, SurfaceFallback fallback) {
        inShading(kSurfaceScene, [&](CShadingContext &ctx) {
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Closures);
            CShaderInstance *original = shaderInstanceOf(ctx.currentShadingState->currentAttributes->surface());
            const Planned p = planWith(ctx, frame, ClosureFrame::Transport::Direct, fallback, ClosureMode::Closures);
            DR_CHECK(!p.plan.buildTrees && !p.plan.suppressLighting && !p.plan.deliver); // the colour path, the gate open
            DR_CHECK(p.surface == original);                                                // the surface is kept
            DR_CHECK_INT(sink.countContaining("closures"), 0);                              // IR-017 never fires under direct
            DR_CHECK_INT(sink.total(), 0);
        });
        (void)name;
    }

    void sectionSurfaceError() {
        inShading(kSurfaceScene, [](CShadingContext &ctx) {
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Unset);
            CShaderInstance *original = shaderInstanceOf(ctx.currentShadingState->currentAttributes->surface());
            const Planned p = planWith(ctx, frame, ClosureFrame::Transport::Direct, SurfaceFallback::Error, ClosureMode::Unset);
            DR_CHECK(!p.plan.buildTrees);
            DR_CHECK(p.surface != original); // the default surface, not the user's
            DR_CHECK_INT(sink.total(), 1);
            DR_CHECK_INT(sink.countContaining("constant"), 1);        // the shader's name
            DR_CHECK_INT(sink.countContaining("surfacefallback"), 1); // and the setting
            // an error, not a warning: the capture sink replaces the renderer's sink, so RiLastError (set by the handler the renderer's sink forwards to) is not the evidence here; the record's severity is
            DR_CHECK_INT(sink.countOfSeverity(DIAGNOSTIC_ERROR), 1);
            // once per shader name per frame
            (void)planWith(ctx, frame, ClosureFrame::Transport::Direct, SurfaceFallback::Error, ClosureMode::Unset);
            DR_CHECK_INT(sink.total(), 1);
            // a fresh frame reports again
            ClosureFrame next(ClosureMode::Unset);
            (void)planWith(ctx, next, ClosureFrame::Transport::Direct, SurfaceFallback::Error, ClosureMode::Unset);
            DR_CHECK_INT(sink.total(), 2);
        });
    }

    void sectionNoSurface() {
        inShading(kBxdfScene, [](CShadingContext &ctx) {
            // a surface slot with nothing in it: the attributes of this scene hold a Bxdf; clear the Surface by planning through a null
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Closures);
            frame.setTransport(ClosureFrame::Transport::Direct);
            ctx.setClosureFrame(&frame);
            CAttributes plain; // no surface, no Bxdf: the world's default attributes
            CShaderInstance *surface = nullptr;
            unsigned used = 0;
            ShaderGlobals globals = {};
            const SurfaceStepPlan plan = planSurfaceStep(ctx, plain, surface, globals, used);
            DR_CHECK(!plan.buildTrees && !plan.deliver && surface == nullptr && used == 0);
            DR_CHECK_INT(sink.total(), 0);
        });
    }

    void sectionBxdfConsumer() {
        inShading(kBxdfScene, [](CShadingContext &ctx) {
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Unset);
            const Planned p = planWith(ctx, frame, ClosureFrame::Transport::Direct, SurfaceFallback::Emission, ClosureMode::Unset, false);
            DR_CHECK(p.plan.buildTrees && p.plan.deliver && p.plan.bxdf != nullptr);
            DR_CHECK(p.surface == nullptr); // the Surface slot does not run
            DR_CHECK_INT(sink.total(), 0);
        });
    }

    // Phase 6 (T122 extra (a)): the classic row for a Bxdf with no consumer, asserted on the plan alone, so a mutant that takes the consumer row with no consumer fails here by an
    // assertion and not by the crash its null consumer causes later (the Phase 4 mutation M3 was caught only by SEGFAULT): no trees built, nothing delivered, no consumer in the plan,
    // the substitute surface chosen, IR-026 said once
    void sectionBxdfNoConsumer() {
        inShading(kBxdfScene, [](CShadingContext &ctx) {
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Unset);
            IClosureConsumer *const ownConsumer = ctx.ownClosureConsumer();
            IClosureConsumer *const defaultConsumer = CShadingContext::defaultClosureConsumer();
            ctx.setClosureConsumer(nullptr);
            CShadingContext::setDefaultClosureConsumer(nullptr);
            DR_CHECK(ctx.closureConsumer() == nullptr || ctx.closureConsumer() == CShadingContext::frameClosureConsumer()); // the case under test: no consumer of the context or the process
            const Planned p = planWith(ctx, frame, ClosureFrame::Transport::Classic, SurfaceFallback::Emission, ClosureMode::Unset, false);
            CShadingContext::setDefaultClosureConsumer(defaultConsumer);
            ctx.setClosureConsumer(ownConsumer);
            DR_CHECK(!p.plan.buildTrees);
            DR_CHECK(!p.plan.deliver);
            DR_CHECK(p.plan.consumer == nullptr);
            DR_CHECK(p.plan.bxdf == nullptr);
            DR_CHECK(p.surface != nullptr); // the substitute surface, which runs on the colour path
            DR_CHECK_INT(sink.countContaining("Bxdf \"diffuse\" is bound and no closure consumer is installed"), 1);
            DR_CHECK_INT(sink.total(), 1);
        });
    }

    void sectionClassicRows() {
        inShading(kSurfaceScene, [](CShadingContext &ctx) {
            lighttest::CaptureSink sink;
            ClosureFrame frame(ClosureMode::Closures);
            const Planned p = planWith(ctx, frame, ClosureFrame::Transport::Classic, SurfaceFallback::Error, ClosureMode::Closures); // the fallback is never read
            DR_CHECK(!p.plan.buildTrees);
            DR_CHECK_INT(sink.total(), 1); // IR-017, 035's text
            DR_CHECK_INT(sink.countContaining("constant"), 1);
            DR_CHECK_INT(sink.countContaining("surfacefallback"), 0);
        });
        // classic, a Bxdf and no consumer: the substitute surface (IR-026, permanent), one warning per Bxdf name per frame, text unchanged
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.closureMode = "";
        o.rib = kBxdfScene;
        const SessionResult r = runSession(o);
        DR_CHECK_INT(r.errors, 0);
        int substitute = 0;
        for (const std::string &t : r.warningTexts)
            substitute += t.find("Bxdf \"diffuse\" is bound and no closure consumer is installed") != std::string::npos ? 1 : 0;
        DR_CHECK_INT(substitute, 1);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "NoSurface")
        sectionNoSurface();
    else if (which == "SurfaceEmission")
        sectionSurfaceKept("emission", SurfaceFallback::Emission);
    else if (which == "SurfaceHybrid")
        sectionSurfaceKept("hybrid", SurfaceFallback::Hybrid);
    else if (which == "SurfaceError")
        sectionSurfaceError();
    else if (which == "BxdfConsumer")
        sectionBxdfConsumer();
    else if (which == "BxdfNoConsumer") {
        sectionBxdfNoConsumer();
        return DR_RESULT("Plan_Classic_BxdfNoConsumer");
    }
    else if (which == "ClassicRows") {
        sectionClassicRows();
        return DR_RESULT("Plan_Classic_Rows");
    }
    else {
        std::printf("usage: test_plan_rows <NoSurface|SurfaceEmission|SurfaceHybrid|SurfaceError|BxdfConsumer|BxdfNoConsumer|ClassicRows>\n");
        return 2;
    }
    return DR_RESULT(("Plan_Direct_" + which).c_str());
}
