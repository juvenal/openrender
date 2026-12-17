/*
 * Spec 042, Phase 4: what the fallback and the cell-rule tests share (header only; included by test_fallback_images.cpp and test_cell_rules_classic.cpp).
 *
 *   renderFb         one in-process frame of a scene of tests/direct/scenes with `prepend` put before the scene's text (the Integrator and Option lines: the
 *                    Phase 4 scenes carry none, so one file is both the classic and the direct scene), and the direct integrator's lifecycle counters read around
 *                    the session
 *   accepted         the frame took the integrator: create, prepare and finish each ran at least once (the guard of a Surface-only test, whose frame never calls
 *                    the render slot, so Phase 3's checkRendered cannot be its evidence: a byte-identity test that cannot tell a direct frame from a classic one passes
 *                    when both were classic)
 *   texts            exact diagnostic texts: a message is found when its text CONTAINS the whole message of closureInterim.cpp (the handler may add a prefix), so a
 *                    changed word fails the test (T087 changes comments only, and these are what notice it if it does not)
 */
#ifndef TESTS_DIRECT_PHASE4_SUPPORT_H
#define TESTS_DIRECT_PHASE4_SUPPORT_H

#include <cstdio>
#include <string>
#include <vector>

#include "directHarness.h"
#include "ri.h"
#include "transport/directIntegrator.h"

namespace directtest {

    struct FbFrame {
            SessionResult result;
            SDirectLifecycleCounts delta{}; // the integrator's lifecycle calls during the session
    };

    inline SessionOptions optionsFor(const std::string &hider, const std::string &format = "rslo", int threads = 1, const std::string &cameraHits = "cells", int size = 16) {
        SessionOptions o;
        o.hider = hider;
        o.format = format;
        o.threads = threads;
        o.size = size;
        o.pixelSamples = 4;
        o.closureMode = ""; // the harness default is "closures", which makes every shipped Surface report IR-017: a Phase 4 reference never wants that by accident
        o.cameraHits = cameraHits;
        return o;
    }

    inline SDirectLifecycleCounts subtract(const SDirectLifecycleCounts &a, const SDirectLifecycleCounts &b) {
        return {a.create - b.create, a.configure - b.configure, a.prepare - b.prepare, a.render - b.render, a.finish - b.finish, a.destroy - b.destroy};
    }

    // `text` is the whole archive (when non-empty it replaces the scene file; used for the two-frame runs); otherwise the scene is read from tests/direct/scenes
    inline FbFrame renderFb(const std::string &scene, SessionOptions options, const std::string &prepend = std::string(), const std::string &text = std::string()) {
        FbFrame f;
        const std::string body = text.empty() ? readSceneFile(scene) : text;
        if (body.empty()) {
            std::printf("FAIL: the scene %s cannot be read\n", scene.c_str());
            f.result.errors = 1000000;
            return f;
        }
        options.rib = prepend + body;
        options.scene = nullptr;
        const SDirectLifecycleCounts before = transportDirectLifecycleCounts();
        f.result = runSession(options);
        f.delta = subtract(transportDirectLifecycleCounts(), before);
        return f;
    }

    inline int litCount(const SessionResult &r) {
        int n = 0;
        for (size_t i = 0; i + 3 < r.rgba.size(); i += 4)
            if (r.rgba[i] > 0.0f || r.rgba[i + 1] > 0.0f || r.rgba[i + 2] > 0.0f)
                ++n;
        return n;
    }

    // A frame that ran under the integrator (not silently classic)
    inline bool accepted(const FbFrame &f) { return f.delta.create >= 1 && f.delta.prepare >= 1 && f.delta.finish >= 1; }

    // How many of `texts` contain `message` (the message without its trailing newline)
    inline int countContaining(const std::vector<std::string> &texts, const std::string &message) {
        int n = 0;
        for (const std::string &t : texts)
            n += t.find(message) != std::string::npos ? 1 : 0;
        return n;
    }

    // ---- the messages of closureInterim.cpp, whole (no trailing newline) ---------------------------------------------------------------------------

    inline std::string messageFallbackError(const std::string &shader) {
        return "Surface \"" + shader + "\" cannot be lit by the direct integrator (it builds no closure tree) and surfacefallback is \"error\": the object renders with the default "
               "surface, or with no shader when there is none";
    }
    inline std::string messageBxdfSubstitute(const std::string &bxdf) {
        return "Bxdf \"" + bxdf + "\" is bound and no closure consumer is installed: the object renders with the default surface, or with no shader when there is none";
    }
    inline std::string messageIr017(const std::string &shader, const std::string &mode) {
        return "Surface \"" + shader + "\" does not emit closures: it renders as color under closuremode \"" + mode + "\"";
    }
    inline const char *messageIr018() {
        return "closuremode \"closures\" with no closure consumer installed: the lights are not run and the colour is 0; only the opacity is kept";
    }

    // A check that prints why it failed and records the failure (the harness's)
    inline bool expectCount(const char *what, const std::vector<std::string> &texts, const std::string &message, int want) {
        const int got = countContaining(texts, message);
        if (got != want) {
            std::printf("FAIL: %s: %d message(s) contain \"%s\", expected %d\n", what, got, message.c_str(), want);
            DR_CHECK(false);
            return false;
        }
        return true;
    }

} // namespace directtest

#endif
