/*
 * Spec 042, Phase 2 (T034), Direct_Atmosphere_Order (contracts/estimator-and-cells.md section 3): the order of the atmosphere against the closure consumer's outputs.
 *
 * Today shade() runs the atmosphere before deliverClosures, so for a Bxdf batch it would fog Ci = 0 and the consumer's output would then overwrite the fog. The rule
 * of FR-021: when the plan delivers to a consumer that writes outputs (wantsOutput()), shade() runs the atmosphere after the outputs are copied into Ci/Oi.
 *
 * Every direct frame is refused in Phase 2, so the rule is tested in a classic frame with the FRAME consumer installed: a Bxdf plane and an Atmosphere "fog", the
 * consumer writing Ci = Os * (0.4, 0.6, 0.8), Oi = Os. The pixel must equal the pixel of the same plane drawn by Surface "constant" of that colour under the same fog
 * (the fog of the lit colour), and must not be the unfogged colour or the fog of black.
 *
 * Direct_Atmosphere_ClassicOrder (section ClassicOrder, the same target): a classic scene with an atmosphere keeps today's order, byte for byte: the hash of each camera
 * hider's float image against the hash captured on the Phase 1 tree (`emit` prints it) in references/atmosphere-classic-order-{macos,linux}.sha.
 *
 * Red on the Phase 1 tree: does not compile (CShadingContext::setFrameClosureConsumer, IClosureConsumer::wantsOutput, ClosureBatch::Ci/Oi/Os).
 */
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "directHarness.h"
#include "frameConsumerSession.h"
#include "libshader/closures/closureConsumer.h"
#include "libshader/shading/shading.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    const char *kColor = "color [0.4 0.6 0.8]";

    class COutputConsumer : public IClosureConsumer {
        public:
            bool wantsOutput() const override { return true; }
            void consume(CShadingContext &, const ClosureBatch &batch) override {
                for (int i = 0; i < batch.numPoints; ++i)
                    for (int k = 0; k < 3; ++k) {
                        batch.Ci[3 * i + k] = batch.Os[3 * i + k] * (k == 0 ? 0.4f : (k == 1 ? 0.6f : 0.8f));
                        batch.Oi[3 * i + k] = batch.Os[3 * i + k];
                    }
            }
    };

    std::string scene(const char *material) {
        return std::string("FrameBegin 1\nProjection \"orthographic\"\nScreenWindow -1 1 -1 1\nAtmosphere \"fog\" \"float distance\" [2.0] \"color background\" [0.1 0.1 0.1]\n"
                           "WorldBegin\nAttributeBegin\n") +
               material + "\nPolygon \"P\" [-2 2 1  2 2 1  2 -2 1  -2 -2 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";
    }

    SessionResult render(const std::string &rib, IClosureConsumer *frameConsumer) {
        SessionOptions o;
        o.hider = "raytrace";
        o.cameraHits = "hits";
        o.size = 8;
        o.closureMode = frameConsumer != nullptr ? "closures" : "";
        o.rib = rib;
        return frameConsumer != nullptr ? runSessionWithFrameConsumer(o, frameConsumer) : runSession(o);
    }

    void sectionOrder() {
        COutputConsumer consumer;
        const SessionResult lit = render(scene("Bxdf \"diffuse\""), &consumer);
        const SessionResult reference = render(scene((std::string("Color [0.4 0.6 0.8]\nSurface \"constant\"")).c_str()), nullptr);
        DR_CHECK_INT(lit.errors, 0);
        DR_CHECK_INT(reference.errors, 0);
        DR_CHECK_INT(lit.width, 8);
        DR_CHECK(DR_CHECK_IMAGES("the fog of the lit colour", lit, reference, 64, 1e-6));
        // not the unfogged colour, not the fog of black
        const float fogged = pixelAt(lit, 4, 4, 0);
        DR_CHECK(std::fabs(fogged - 0.4f) > 1e-3f);
        DR_CHECK(fogged > 0.1f * 0.0f + 0.05f);
        (void)kColor;
    }

    // ---- Direct_Atmosphere_ClassicOrder -------------------------------------------------------------------------------------------

    const char *kClassicScene = "FrameBegin 1\nProjection \"orthographic\"\nScreenWindow -1 1 -1 1\nAtmosphere \"fog\" \"float distance\" [2.0] \"color background\" [0.1 0.1 0.1]\n"
                         "WorldBegin\nAttributeBegin\nColor [0.4 0.6 0.8]\nSurface \"constant\"\nPolygon \"P\" [-2 2 1  2 2 1  2 -2 1  -2 -2 1]\nAttributeEnd\nWorldEnd\nFrameEnd\n";

    // FNV-1a 64 over the float bytes of the image
    uint64_t hashImage(const SessionResult &r) {
        uint64_t h = 1469598103934665603ull;
        for (float f : r.rgba) {
            uint32_t bits;
            std::memcpy(&bits, &f, sizeof(bits));
            for (int i = 0; i < 4; ++i) {
                h ^= (uint64_t)((bits >> (8 * i)) & 0xFF);
                h *= 1099511628211ull;
            }
        }
        return h;
    }

    SessionResult renderClassic(const char *hider) {
        SessionOptions o;
        o.hider = hider;
        o.cameraHits = "hits";
        o.size = 8;
        o.closureMode = "";
        o.rib = kClassicScene;
        return runSession(o);
    }

    // The hash of each camera hider's float image of a classic scene with an atmosphere, against the one captured on the Phase 1 tree (references/atmosphere-classic-order-{macos,linux}.sha).
    // `emit` prints the lines instead (how the reference was captured, before any edit of shade()).
    void sectionClassicOrder(bool emit) {
        const char *hiders[] = {"reyes", "zbuffer", "raytrace"};
#ifdef __APPLE__
        const std::string reference = readSourceFile("tests/direct/references/atmosphere-classic-order-macos.sha");
#else
        const std::string reference = readSourceFile("tests/direct/references/atmosphere-classic-order-linux.sha");
#endif
        for (const char *hider : hiders) {
            const SessionResult r = renderClassic(hider);
            DR_CHECK_INT(r.errors, 0);
            DR_CHECK(!r.rgba.empty());
            char line[96];
            std::snprintf(line, sizeof(line), "%s %016llx", hider, (unsigned long long)hashImage(r));
            if (emit)
                std::printf("%s\n", line);
            else
                DR_CHECK(reference.find(line) != std::string::npos);
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "Order";
    if (which == "ClassicOrder" || which == "emit") {
        sectionClassicOrder(which == "emit");
        return DR_RESULT("Direct_Atmosphere_ClassicOrder");
    }
    sectionOrder();
    return DR_RESULT("Direct_Atmosphere_Order");
}
