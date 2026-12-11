/*
 * Spec 041, Phase 5 (T054), LightService_FrameLights_{MultiFrame,SessionLight} (labels light_service, shading): the light set of a frame (light-service.md
 * "LightFrame": `LightFrame::lights`, built by the core in renderFrame() and set on every context with setLightFrame(); FR-008, US4-5, decision 5).
 * A world with no light active at WorldBegin gets the default light bound there (rendererContext.cpp, "Auto-bind defaultlight"): it is a light of the frame like any
 * other, bound and active at WorldBegin, a new instance in every frame. A frame's set below is therefore its own lights PLUS that default light whenever nothing is
 * active at WorldBegin (the lights the scenes declare inside the world block are bound after it).
 * Sessions are rendered in-process (raytrace, 2 threads, closuremode "closures"); the consumer's hook is called inside shade() on a render thread, and
 * reads the frame of its own context. A light is identified by its address (allLights owns every instance until the session ends, so an address is never
 * reused); the frame is identified by LightFrame::frame (FrameBegin's number).
 *
 *   MultiFrame    lt-frames-multi.rib (frame 1 holds the light f1, frame 2 the light f2): each frame's set is its own light and the frame's default light, listed
 *                 once (numLights equals the number of distinct lights: 2), the two sets are disjoint. lt-frames-refused.rib (frame 1 names an integrator that the pair
 *                 check refuses, and holds f1; frame 2 renders with f2): the refused frame builds none and renders nothing (no hook runs for frame 1), and the
 *                 next frame's set holds f2 alone, none of the refused frame's light.
 *   SessionLight  lt-frames-session.rib (a light s0 before the first FrameBegin, then f1 and f2): frame 1's set is {s0, f1}, frame 2's {s0, f2}: the session
 *                 light once in each (it is active at WorldBegin, so no default light is bound), the frame's own light, and never the other frame's.
 *                 lt-frames-session-off.rib (Illuminate "s0" 0 before frame 2's WorldBegin): nothing is active at WorldBegin, so frame 2's set is {default, f2}.
 *
 *   Fields        the rest of the LightFrame (lt-frames-attrs.rib: ShadingRate 4 before frame 1's WorldBegin and 16 at its world's top level, 9 and 25 in frame 2):
 *                 worldAttributes is non-null and holds the value current at WorldBegin, not at WorldEnd (shadingRate, the square root of the RIB rate, is 2 and 3, not 4 and
 *                 5); worldMin and worldMax are finite, ordered and contain the receiver (the square of side 8 at z = 1, so min <= (-4, -4, 1) and max >= (4, 4, 1)); frame
 *                 and seed equal the context's sampling configuration (and frame is FrameBegin's number).
 *
 * Every context sees the same set of a frame (each context's list, compared as a set, equals the frame's). The ending-the-session cases of T054 are
 * LightService_SessionCounts (test_service_session_counts.cpp).
 *
 * Red on the Phase 4 tree: does not build (no lightFrame.h).
 */
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <cmath>

#include "attributes.h"
#include "serviceTestSupport.h"

using namespace lighttest;
using namespace lighttest::service;

namespace {

    struct FrameRecord {
            std::set<const void *> lights;  // the union over every context
            std::set<std::set<const void *>> perContext; // each context's own list, as a set
            int numListed = -1;                           // numLights: the same in every context
            bool listedDiffers = false;
            int hooks = 0;
            // the rest of the frame (read from the first context that shades; every context holds the same frame)
            bool haveFields = false, attrNull = true, finiteBound = false, orderedBound = false, configMatches = false;
            float shadingRate = -1.0f, boundMin[3] = {0, 0, 0}, boundMax[3] = {0, 0, 0};
            uint32_t frame = 0xFFFFFFFFu;
    };

    struct Observed {
            std::map<uint32_t, FrameRecord> frames;
            int noFrame = 0;
            SessionResult session;
    };

    Observed render(const char *scene) {
        Observed obs;
        std::mutex lock;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            const LightFrame *f = ctx.lightFrame();
            std::lock_guard<std::mutex> l(lock);
            if (f == nullptr) {
                ++obs.noFrame;
                return;
            }
            FrameRecord &r = obs.frames[f->frame];
            ++r.hooks;
            std::set<const void *> mine;
            for (int i = 0; i < f->numLights; ++i)
                mine.insert(f->lights[i]);
            r.lights.insert(mine.begin(), mine.end());
            r.perContext.insert(mine);
            if (r.numListed >= 0 && r.numListed != f->numLights)
                r.listedDiffers = true;
            r.numListed = f->numLights;
            if (!r.haveFields) {
                r.haveFields = true;
                r.attrNull = f->worldAttributes == nullptr;
                if (!r.attrNull)
                    r.shadingRate = f->worldAttributes->shadingRate;
                r.finiteBound = true;
                r.orderedBound = true;
                for (int k = 0; k < 3; ++k) {
                    r.boundMin[k] = f->worldMin[k];
                    r.boundMax[k] = f->worldMax[k];
                    r.finiteBound = r.finiteBound && std::isfinite(f->worldMin[k]) && std::isfinite(f->worldMax[k]);
                    r.orderedBound = r.orderedBound && f->worldMin[k] <= f->worldMax[k];
                }
                r.frame = f->frame;
                r.configMatches = f->frame == ctx.samplingConfig().frame && f->seed == ctx.samplingConfig().seed;
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.threads = 2;
        o.size = 64;
        o.consumer = &consumer;
        o.rib = readSourceFile(std::string("tests/lights/scenes/") + scene);
        LT_CHECK(!o.rib.empty());
        obs.session = runSession(o);
        return obs;
    }

    // a frame's record: the number of distinct lights, listed once, the same for every context
    void checkFrame(const Observed &obs, uint32_t frame, size_t expectedLights, const char *what) {
        const auto it = obs.frames.find(frame);
        LT_CHECK(it != obs.frames.end());
        if (it == obs.frames.end()) {
            lighttest::fail(__FILE__, __LINE__, std::string(what) + ": frame " + std::to_string(frame) + " rendered nothing");
            return;
        }
        const FrameRecord &r = it->second;
        LT_CHECK(r.hooks > 0);
        if (r.lights.size() != expectedLights)
            lighttest::fail(__FILE__, __LINE__, std::string(what) + ": frame " + std::to_string(frame) + " holds " + std::to_string(r.lights.size()) + " distinct lights, expected " +
                                                    std::to_string(expectedLights));
        LT_CHECK_INT(r.numListed, (int)expectedLights); // listed once each
        LT_CHECK(!r.listedDiffers);
        LT_CHECK_INT((int)r.perContext.size(), 1); // every context sees the same set
    }

    size_t common(const Observed &obs, uint32_t a, uint32_t b) {
        size_t n = 0;
        const auto ia = obs.frames.find(a), ib = obs.frames.find(b);
        if (ia == obs.frames.end() || ib == obs.frames.end())
            return 0;
        for (const void *p : ia->second.lights)
            if (ib->second.lights.count(p) != 0)
                ++n;
        return n;
    }

    void multiFrame() {
        {
            const Observed obs = render("lt-frames-multi.rib");
            LT_CHECK_INT(obs.session.errors, 0);
            LT_CHECK_INT(obs.noFrame, 0);
            LT_CHECK_INT((int)obs.frames.size(), 2);
            checkFrame(obs, 1, 2, "multi"); // f1 and the default light
            checkFrame(obs, 2, 2, "multi");
            LT_CHECK_INT((int)common(obs, 1, 2), 0); // each frame's light is its own
        }
        {
            const Observed obs = render("lt-frames-refused.rib");
            LT_CHECK_INT(obs.session.errors, 1); // the pair check's one error
            LT_CHECK_INT(obs.noFrame, 0);
            LT_CHECK(obs.frames.count(1) == 0); // a refused frame builds no LightFrame and renders nothing
            LT_CHECK_INT((int)obs.frames.size(), 1);
            checkFrame(obs, 2, 2, "refused");   // f2 and the default light: nothing of the refused frame's lights
        }
    }

    void fields() {
        const Observed obs = render("lt-frames-attrs.rib");
        LT_CHECK_INT(obs.session.errors, 0);
        LT_CHECK_INT(obs.noFrame, 0);
        LT_CHECK_INT((int)obs.frames.size(), 2);
        const float expectedRate[2] = {2.0f, 3.0f}; // sqrt(4) and sqrt(9): the values at WorldBegin; 16 and 25 are set inside the world
        for (uint32_t n = 1; n <= 2; ++n) {
            const auto it = obs.frames.find(n);
            LT_CHECK(it != obs.frames.end());
            if (it == obs.frames.end())
                continue;
            const FrameRecord &r = it->second;
            LT_CHECK(r.haveFields);
            LT_CHECK(!r.attrNull);
            LT_CHECK_BITS(r.shadingRate, expectedRate[n - 1]);
            LT_CHECK(r.finiteBound && r.orderedBound);
            const float lo[3] = {-4, -4, 1}, hi[3] = {4, 4, 1};
            for (int k = 0; k < 3; ++k) {
                LT_CHECK(r.boundMin[k] <= lo[k]); // the receiver is inside
                LT_CHECK(r.boundMax[k] >= hi[k]);
            }
            LT_CHECK_INT(r.frame, n);
            LT_CHECK(r.configMatches);
        }
    }

    void sessionLight() {
        {
            const Observed obs = render("lt-frames-session.rib");
            LT_CHECK_INT(obs.session.errors, 0);
            LT_CHECK_INT(obs.noFrame, 0);
            LT_CHECK_INT((int)obs.frames.size(), 2);
            checkFrame(obs, 1, 2, "session");
            checkFrame(obs, 2, 2, "session");
            LT_CHECK_INT((int)common(obs, 1, 2), 1); // the session light and nothing else
        }
        {
            const Observed obs = render("lt-frames-session-off.rib");
            LT_CHECK_INT(obs.session.errors, 0);
            LT_CHECK_INT(obs.noFrame, 0);
            LT_CHECK_INT((int)obs.frames.size(), 2);
            checkFrame(obs, 1, 2, "session off");
            checkFrame(obs, 2, 2, "session off"); // f2 and the default light, and not s0
            LT_CHECK_INT((int)common(obs, 1, 2), 0);
        }
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "MultiFrame")
        multiFrame();
    else if (c.section == "SessionLight")
        sessionLight();
    else if (c.section == "Fields")
        fields();
    else {
        std::fprintf(stderr, "usage: test_service_frame_lights MultiFrame|SessionLight|Fields\n");
        return 2;
    }
    return LT_RESULT(("LightService_FrameLights_" + c.section).c_str());
}
