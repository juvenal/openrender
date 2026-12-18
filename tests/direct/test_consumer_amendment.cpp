/*
 * Spec 042, Phase 2 (T031), Consumer_*: the consumer amendment (FR-050, M4, research R5, contracts/consumer-and-scope.md sections 1 to 3).
 *
 *   OutputsCopied         a consumer whose wantsOutput() is true and that writes Ci and Oi sees them copied into VARIABLE_CI/VARIABLE_OI for the
 *                         numRealVertices points after shade(), and Os in the batch is the batch's opacity
 *   NoOutputUnchanged     a consumer that does not ask sees null Ci/Oi and changes nothing: the image equals the 035 consumers' (Ci 0 under closures)
 *   FrameSlotPrecedence   the context's own consumer over the frame's over the process default; usedShaderParameters() is true when any is installed
 *   PreWorldBxdfParameters  a Bxdf bound before WorldBegin under a frame consumer gets Cs and Os in usedParameters after RiWorldBegin's recompute; the same scene
 *                         with no frame consumer computes the 035 bits, byte-identical (R5)
 *
 * The scene is a quad under `Bxdf "diffuse"` under closuremode "closures" on the raytrace hider with per-hit camera shading, one thread: every point is
 * a delivered batch of the 035 kind. Red on the Phase 1 tree: does not compile (ClosureBatch::Os/Ci/Oi, wantsOutput, setFrameClosureConsumer).
 */
#include <cmath>
#include <cstdio>
#include <string>

#include "closureConsumer.h"
#include "directHarness.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/shaderParameters.h"
#include "attributes.h"
#include "renderer.h"
#include "rendererContext.h"

using namespace directtest;
using openrender::shading::ClosureBatch;
using openrender::shading::IClosureConsumer;

namespace {

    const char *kScene = "FrameBegin 1\nProjection \"orthographic\"\nWorldBegin\nAttributeBegin\nColor [0.25 0.5 0.75]\nOpacity [0.5 0.5 0.5]\nBxdf \"diffuse\"\n"
                         "Polygon \"P\" [-4 4 1  4 4 1  4 -4 1  -4 -4 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";

    // A consumer that asks for the outputs and writes a fixed colour and the opacity it was handed
    class COutputConsumer : public CHarnessConsumer {
        public:
            COutputConsumer() {
                setHook([this](CShadingContext &, const ClosureBatch &batch, CRecorder &) {
                    if (batch.Os == nullptr || batch.Ci == nullptr || batch.Oi == nullptr) {
                        ++missing;
                        return;
                    }
                    ++sawOutputs;
                    for (int i = 0; i < batch.numPoints; ++i) {
                        for (int k = 0; k < 3; ++k) {
                            batch.Ci[3 * i + k] = 0.125f * (float)(k + 1);
                            osMean += batch.Os[3 * i + k];
                            batch.Oi[3 * i + k] = batch.Os[3 * i + k];
                        }
                        osPoints += 3;
                    }
                });
            }
            bool wantsOutput() const override { return asks; }
            bool asks = true;
            std::atomic<long> sawOutputs{0}, missing{0};
            double osMean = 0;
            long osPoints = 0;
    };

    SessionResult run(IClosureConsumer *consumer, bool asKind) {
        (void)asKind;
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.threads = 1;
        o.size = 8;
        o.rib = kScene;
        o.consumer = dynamic_cast<CHarnessConsumer *>(consumer);
        return runSession(o);
    }

    void sectionOutputsCopied() {
        COutputConsumer c;
        const SessionResult r = run(&c, true);
        DR_CHECK_INT(r.errors, 0);
        DR_CHECK(c.sawOutputs.load() > 0 && c.missing.load() == 0);
        // Os is the object's opacity (0.5): the batch carries it per point
        DR_CHECK(c.osPoints > 0);
        DR_CHECK_NEAR(c.osMean / (double)c.osPoints, 0.5, 1e-6);
        // Ci and Oi reach VARIABLE_CI/VARIABLE_OI: the displayed pixel is the Ci the consumer wrote (a shader's Ci is premultiplied by its opacity already: the renderer shows it as
        // shaded, and with no output copy the closures frame would show 0), and its alpha is the Oi it wrote
        const float rgb[3] = {pixelAt(r, 4, 4, 0), pixelAt(r, 4, 4, 1), pixelAt(r, 4, 4, 2)};
        DR_CHECK_NEAR(rgb[0], 0.125f, 1e-6);
        DR_CHECK_NEAR(rgb[1], 0.250f, 1e-6);
        DR_CHECK_NEAR(rgb[2], 0.375f, 1e-6);
        DR_CHECK_NEAR(pixelAt(r, 4, 4, 3), 0.5f, 1e-6);
    }

    void sectionNoOutputUnchanged() {
        COutputConsumer c;
        c.asks = false;
        const SessionResult r = run(&c, false);
        DR_CHECK_INT(r.errors, 0);
        DR_CHECK(c.missing.load() > 0 && c.sawOutputs.load() == 0); // null Ci/Oi/Os for a consumer that does not ask
        // closures: Ci is 0; the opacity is the object's
        DR_CHECK_NEAR(pixelAt(r, 4, 4, 0), 0.0f, 0.0);
        DR_CHECK_NEAR(pixelAt(r, 4, 4, 3), 0.5f, 1e-6);
    }

    class CNamed : public IClosureConsumer {
        public:
            void consume(CShadingContext &, const ClosureBatch &) override {}
    };

    // The bits usedShaderParameters() computes for a Bxdf bound in a world with the consumers given installed
    unsigned usedBitsWith(IClosureConsumer *frame, IClosureConsumer *def) {
        unsigned bits = 0;
        CShadingContext::setFrameClosureConsumer(frame);
        CShadingContext::setDefaultClosureConsumer(def);
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.closureMode = "";
        o.scene = [&bits]() {
            RiProjection("orthographic", RI_NULL);
            RiSurface("constant", RI_NULL); // a pre-world Surface: no defaultsurface is bound, so the Bxdf's substitute is empty and reads neither Cs nor Os
            RiWorldBegin();
            RiBxdf("diffuse", RI_NULL, RI_NULL);
            bits = libshader::usedShaderParameters(*CRenderer::context->getAttributes(FALSE));
            RiWorldEnd();
        };
        runSession(o);
        CShadingContext::setFrameClosureConsumer(nullptr);
        CShadingContext::setDefaultClosureConsumer(nullptr);
        return bits;
    }

    void sectionPrecedence() {
        CNamed frame, def;
        const unsigned csos = PARAMETER_CS | PARAMETER_OS;
        DR_CHECK(CShadingContext::frameClosureConsumer() == nullptr && CShadingContext::defaultClosureConsumer() == nullptr);
        const unsigned none = usedBitsWith(nullptr, nullptr);
        DR_CHECK((none & csos) == 0);                                        // no consumer: the 035 bits, no Cs and Os (the empty substitute reads neither)
        DR_CHECK_INT(usedBitsWith(&frame, nullptr), (int)(none | csos));   // only the frame's slot
        DR_CHECK_INT(usedBitsWith(nullptr, &def), (int)(none | csos));     // only the process default (035)
        DR_CHECK_INT(usedBitsWith(&frame, &def), (int)(none | csos));
        // the order of resolution of one context: own, frame, default (read inside a shading call, where a context exists)
        CNamed own;
        std::atomic<long> checked{0};
        CHarnessConsumer probe;
        probe.setHook([&](CShadingContext &ctx, const ClosureBatch &, CRecorder &) {
            if (checked++ > 0)
                return;
            DR_CHECK(ctx.closureConsumer() == &probe); // the frame's over the default
            ctx.setClosureConsumer(&own);
            DR_CHECK(ctx.closureConsumer() == &own); // the context's own over the frame's
            ctx.setClosureConsumer(nullptr);
            DR_CHECK(ctx.closureConsumer() == &probe);
            CShadingContext::setFrameClosureConsumer(nullptr);
            DR_CHECK(ctx.closureConsumer() == &def); // no frame consumer: the process default
            CShadingContext::setFrameClosureConsumer(&probe);
        });
        CShadingContext::setFrameClosureConsumer(&probe);
        CShadingContext::setDefaultClosureConsumer(&def);
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.rib = kScene;
        runSession(o);
        CShadingContext::setFrameClosureConsumer(nullptr);
        CShadingContext::setDefaultClosureConsumer(nullptr);
        DR_CHECK(checked.load() > 0);
    }

    void sectionPreWorldBxdf() {
        // A Bxdf bound before WorldBegin: with a frame consumer installed before the world block, RiWorldBegin recomputes the current attributes' usedParameters
        // and the Bxdf's batch parameters (Cs, Os) are in it; with none, the 035 bits are computed, as they were (R5)
        auto bitsWith = [](IClosureConsumer *frameConsumer) {
            unsigned bits = 0;
            CShadingContext::setFrameClosureConsumer(frameConsumer);
            SessionOptions o;
            o.hider = "raytrace";
            o.cameraHits = "hits";
            o.size = 8;
            o.closureMode = "";
            o.scene = [&bits]() {
                RiProjection("orthographic", RI_NULL);
                RiSurface("constant", RI_NULL);       // no defaultsurface is bound: the substitute is empty and reads neither Cs nor Os
                RiBxdf("diffuse", RI_NULL, RI_NULL); // before WorldBegin
                RiWorldBegin();
                bits = CRenderer::context->getAttributes(FALSE)->usedParameters;
                RiWorldEnd();
            };
            runSession(o);
            CShadingContext::setFrameClosureConsumer(nullptr);
            return bits;
        };
        CNamed frame;
        const unsigned csos = PARAMETER_CS | PARAMETER_OS;
        const unsigned withFrame = bitsWith(&frame);
        const unsigned without = bitsWith(nullptr);
        DR_CHECK((without & csos) == 0);
        DR_CHECK_INT(withFrame, (int)(without | csos)); // the frame's consumer adds exactly Cs and Os to the 035 bits
        DR_CHECK_INT(without, bitsWith(nullptr)); // the 035 bits, the same every time
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "OutputsCopied")
        sectionOutputsCopied();
    else if (which == "NoOutputUnchanged")
        sectionNoOutputUnchanged();
    else if (which == "FrameSlotPrecedence")
        sectionPrecedence();
    else if (which == "PreWorldBxdfParameters")
        sectionPreWorldBxdf();
    else {
        std::printf("usage: test_consumer_amendment <OutputsCopied|NoOutputUnchanged|FrameSlotPrecedence|PreWorldBxdfParameters>\n");
        return 2;
    }
    return DR_RESULT(("Consumer_" + which).c_str());
}
