/*
 * Spec 041, Phase 5 (T051a), LightService_Eligibility_NoState (labels light_service, shading): "no shading state" is a signal the service can rely on, on a
 * HIDER-OWNED context after a real shade() call (FR-008; light-service.md "Where a direct query is defined").
 *
 * The test registers a hider double, "lt_probe", derived from CRaytracer, whose rendering loop first runs the raytrace hider's own loop (so the context shades
 * the scene, which holds one classic light), and then, still on that thread's context, queries the service:
 *   - the context HAS shaded (the consumer saw a batch from this very context) and, after shade() returned, `currentShadingState->currentAttributes` is null:
 *     shade() restores the previous value on every path (shading.cpp:1313 saves it, :1701 restores it);
 *   - the eligible set is the frame's seam lights only: two (a point light, key 601, and a classic light, key 602), although the attributes at the end of the
 *     frame hold a light source: nothing of the attributes is read without a state;
 *   - an analytic kind answers normally (sampleLight of the point light: status OK, measure DELTA);
 *   - a classic direct query answers UNAVAILABLE (status UNAVAILABLE, measure NONE, pdf 0, a zero contribution): the service answers it for the classic and
 *     boundarea kinds before calling them, because those kinds run over the current state.
 *   - when endFrame() destroys the hiders no context still holds a LightFrame (the mutation of T067 that leaves it set is seen here, and nowhere else).
 * validation.md "Phase 5" records what this test found: whether the signal is reliable. The classic light is a seam light whose handle parameter is null (the
 * kind of Phase 5 is a stub; the real classic kind, Phase 8, may refuse a null handle: the test then gives it a real instance).
 *
 * Red on the Phase 4 tree: does not build (no lightService.h, lightFrame.h or lightSeam.h).
 */
#include <cstdio>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

#include "cellShading.h"
#include "hider.h"
#include "hiderAbi.hpp"
#include "hiderPeers.h"
#include "raytracer.h"
#include "renderer.h"
#include "serviceTestSupport.h"
#include "transport/capability.h"

using namespace lighttest;
using namespace lighttest::kind;
using namespace lighttest::service;

namespace {

    struct SProbe {
            bool sawShade = false, noState = false;
            int eligible = -1;
            bool allSeam = false;
            int analyticStatus = -1, analyticMeasure = -1, classicStatus = -1, classicMeasure = -1;
            float classicPdf = -1.0f, classicContribution = -1.0f;
            bool hadService = false, hadFrame = false;
    };
    std::mutex g_lock;
    std::vector<SProbe> g_probes;
    std::set<const CShadingContext *> g_shaded; // contexts the consumer saw inside shade()
    int g_destroyed = 0, g_destroyedWithFrame = 0; // hiders destroyed by endFrame(), and how many of them still had a LightFrame set on their context

    class CProbeHider : public CRaytracer {
        public:
            CProbeHider(int thread, const openrender::ICamera &camera) : CRaytracer(thread, camera) {}
            ~CProbeHider() override {
                std::lock_guard<std::mutex> l(g_lock);
                ++g_destroyed;
                if (shadingContext().lightFrame() != nullptr)
                    ++g_destroyedWithFrame; // the core clears the frame from every context at the join and again in endFrame(), before any hider is destroyed
            }
            void renderingLoop() override {
                CRaytracer::renderingLoop(); // the raytrace hider's own loop: every shade() of the thread has returned when it does
                SProbe p;
                CShadingContext &ctx = shadingContext();
                {
                    std::lock_guard<std::mutex> l(g_lock);
                    p.sawShade = g_shaded.count(&ctx) != 0;
                }
                p.noState = ctx.currentShadingState == nullptr || ctx.currentShadingState->currentAttributes == nullptr;
                CLightService *svc = ctx.lightService();
                const LightFrame *frame = ctx.lightFrame();
                p.hadService = svc != nullptr;
                p.hadFrame = frame != nullptr && frame->numSeamLights == 2;
                if (svc != nullptr) {
                    RefPoints ref({V3{0.1, 0.2, 0.0}});
                    const EligibleLights el = svc->eligibleLights(ref.batch);
                    p.eligible = (int)el.lights.size();
                    p.allSeam = true;
                    for (const auto &l : el.lights)
                        p.allSeam = p.allSeam && l.seam;
                    if (el.lights.size() == 2) {
                        const float u[2] = {0.5f, 0.5f};
                        const OrDirectAnswer a = svc->sampleLight(ref.batch, el, el.lights[0].handle, u);
                        const OrDirectAnswer c = svc->sampleLight(ref.batch, el, el.lights[1].handle, u);
                        if (entryOf(a, 0) >= 0) {
                            p.analyticStatus = a.status[entryOf(a, 0)];
                            p.analyticMeasure = a.measure[entryOf(a, 0)];
                        }
                        if (entryOf(c, 0) >= 0) {
                            const int e = entryOf(c, 0);
                            p.classicStatus = c.status[e];
                            p.classicMeasure = c.measure[e];
                            p.classicPdf = c.pdf[e];
                            p.classicContribution = c.contribution[3 * (size_t)e];
                        }
                    }
                }
                std::lock_guard<std::mutex> l(g_lock);
                g_probes.push_back(p);
            }
    };

    std::weak_ptr<CCellShader> g_cellShader;

    OrHiderInstance *probeCreate(const OrHiderCreateInfo *info) {
        const SHiderFrame &frame = frameOf(info->frame);
        CProbeHider *hider = new CProbeHider(info->thread, *frame.camera);
        std::shared_ptr<CCellShader> shader;
        if (info->thread == 0) {
            shader = std::make_shared<CCellShader>();
            g_cellShader = shader;
        }
        else
            shader = g_cellShader.lock();
        if (shader)
            hider->attachCellShader(shader, info->thread == 0);
        return instanceOf(hider);
    }
    void probeDestroy(OrHiderInstance *instance) { delete hiderOf(instance); }

    const OrCapability kProvides[] = {{OR_CAP_DISPLAY_OUTPUT, OR_CAP_VERSION}, {OR_CAP_DISPLAY_CHANNELS, OR_CAP_VERSION}};
    const OrHiderTable *probeTable() {
        static const OrHiderTable table = {{sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, "lt_probe", nullptr, 0, kProvides, 2, OR_HIDER_DISPATCH_BUCKETS, nullptr, probeCreate, probeDestroy};
        return &table;
    }

    class CProvider : public openrender::shading::ISeamLightProvider {
        public:
            std::vector<SeamLight> lights;
            int seamLights(const SeamLight **out) override {
                *out = lights.data();
                return (int)lights.size();
            }
    };

    void noState() {
        SeamSet seams;
        Params point;
        point.f("intensity", 2.0f).point("from", 0, 0, 3);
        LT_CHECK(seams.add("point", point, 601));
        const void *nullHandle[1] = {nullptr};
        const OrLightParam classicParam{"shader", OR_LIGHT_PARAM_HANDLE, 1, nullHandle};
        seams.lights.push_back(openrender::shading::makeSeamLight("classic", 1, &classicParam, 602));
        LT_CHECK(seams.lights.size() == 2 && seams.lights[1].instance != nullptr);
        if (seams.lights.size() != 2)
            return;
        CProvider provider;
        provider.lights = seams.lights;
        openrender::shading::setSeamLightProvider(&provider);

        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            std::lock_guard<std::mutex> l(g_lock);
            g_shaded.insert(&ctx);
        });
        SessionOptions o;
        o.hider = "lt_probe";
        o.threads = 1;
        o.size = 16;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-frames-multi.rib"); // two frames, each with a world light
        const SessionResult r = runSession(o);
        openrender::shading::setSeamLightProvider(nullptr);
        LT_CHECK_INT(r.errors, 0);
        LT_CHECK_INT((int)g_probes.size(), 2); // one per frame (one thread)
        LT_CHECK_INT(g_destroyed, 2);
        LT_CHECK_INT(g_destroyedWithFrame, 0); // no context still points at a frame that endFrame() releases
        for (const SProbe &p : g_probes) {
            LT_CHECK(p.sawShade); // the context shaded before it was asked
            LT_CHECK(p.noState);  // and shade() restored currentAttributes to null
            LT_CHECK(p.hadService && p.hadFrame);
            LT_CHECK_INT(p.eligible, 2); // the seam lights only
            LT_CHECK(p.allSeam);
            LT_CHECK_INT(p.analyticStatus, OR_LIGHT_STATUS_OK);
            LT_CHECK_INT(p.analyticMeasure, OR_LIGHT_MEASURE_DELTA);
            LT_CHECK_INT(p.classicStatus, OR_LIGHT_STATUS_UNAVAILABLE);
            LT_CHECK_INT(p.classicMeasure, OR_LIGHT_MEASURE_NONE);
            LT_CHECK_BITS(p.classicPdf, 0.0f);
            LT_CHECK_BITS(p.classicContribution, 0.0f);
        }
    }

} // namespace

OR_REGISTER_HIDER(probeTable)

int main() {
    noState();
    return LT_RESULT("LightService_Eligibility_NoState");
}
