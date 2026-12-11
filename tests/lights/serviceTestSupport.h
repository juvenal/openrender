/*
 * Spec 041, Phase 5: what the CLightService tests share (light-service.md "The API", "Eligibility and selection", "LightFrame" and "The seam").
 * Header only. Nothing here is written against code that exists before T059 to T065: it compiles only once lightService.h, lightFrame.h and
 * lightSeam.h do, which is the compile-red state of the Phase 5 tests.
 *
 *   StandaloneService  a CShadingContext(thread) built directly (no hider, no shading state), a CLightService over it installed with
 *                      setLightService(), and a LightFrame of seam lights installed with setLightFrame(): the unit-test form of a frame the
 *                      core would build. The seam lights' instances belong to the caller (SeamSet); prepare() is the caller's, as the core's
 *                      is (light-service.md "Preparation").
 *   SeamSet            makeSeamLight() results kept together, destroyed in reverse order
 *   RefPoints          an OrLightRefBatch over vectors it owns
 *   flatten            every field of an answer as bytes, so two answers compare bit for bit
 */
#ifndef TESTS_LIGHTS_SERVICE_TEST_SUPPORT_H
#define TESTS_LIGHTS_SERVICE_TEST_SUPPORT_H

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "common/memory.h"
#include "kindTestSupport.h"
#include "lightFrame.h"
#include "lightSeam.h"
#include "lightService.h"
#include "libshader/shading/shading.h"

namespace lighttest::service {

    using namespace lighttest::kind;
    using openrender::shading::CLightService;
    using openrender::shading::EligibleLights;
    using openrender::shading::LightFrame;
    using openrender::shading::OrDirectAnswer;
    using openrender::shading::OrEmissionAnswer;
    using openrender::shading::OrEmissionPdfs;
    using openrender::shading::OrLightHandle;
    using openrender::shading::SeamLight;

    // The seam lights of a test: instances made through makeSeamLight and destroyed with the set
    class SeamSet {
        public:
            SeamSet() = default;
            SeamSet(const SeamSet &) = delete;
            SeamSet &operator=(const SeamSet &) = delete;
            ~SeamSet() {
                for (size_t i = lights.size(); i-- > 0;)
                    openrender::shading::destroySeamLight(lights[i]);
            }
            // adds a light of `kind` with `params` and the key `key`; false when the instance was not made
            bool add(const char *kind, const Params &params, uint64_t key) {
                lights.push_back(openrender::shading::makeSeamLight(kind, params.size(), params.data(), key));
                return lights.back().instance != nullptr;
            }
            std::vector<SeamLight> lights;
    };

    // n reference points (camera space), all with the normal (0, 0, 1) and the shutter fractions in `times`
    struct RefPoints {
            std::vector<float> P, Ns, time;
            OrLightRefBatch batch{};
            explicit RefPoints(const std::vector<V3> &points, float time0 = 0.0f) {
                for (const V3 &p : points) {
                    for (int k = 0; k < 3; ++k)
                        P.push_back((float)p[k]);
                    Ns.push_back(0.0f);
                    Ns.push_back(0.0f);
                    Ns.push_back(1.0f);
                    time.push_back(time0);
                }
                batch.n = (int)points.size();
                batch.P = P.data();
                batch.Ns = Ns.data();
                batch.time = time.data();
            }
            RefPoints(const RefPoints &) = delete;
            RefPoints &operator=(const RefPoints &) = delete;
    };

    // A context with no hider, a service installed on it and a frame of the seam lights (and no shading state: `referenceFromState` answers nothing)
    class StandaloneService {
        public:
            explicit StandaloneService(const SeamSet &seams, int thread = 0) {
                if (globalArena.top == nullptr)
                    globalArena.init();
                context = std::make_unique<CShadingContext>(thread);
                service = std::make_unique<CLightService>(*context);
                context->setLightService(service.get());
                frame.seamLights = seams.lights.data();
                frame.numSeamLights = (int)seams.lights.size();
                for (int k = 0; k < 3; ++k) {
                    frame.worldMin[k] = -10.0f;
                    frame.worldMax[k] = 10.0f;
                }
                context->setLightFrame(&frame);
            }
            ~StandaloneService() {
                context->setLightFrame(nullptr);
                context->setLightService(nullptr);
            }
            StandaloneService(const StandaloneService &) = delete;
            StandaloneService &operator=(const StandaloneService &) = delete;
            std::unique_ptr<CShadingContext> context;
            std::unique_ptr<CLightService> service;
            LightFrame frame;
    };

    // ---- bytes of an answer ----------------------------------------------------------------------------------------------------

    template <typename T>
    inline void put(std::vector<uint8_t> &out, const T &v) {
        const uint8_t *b = reinterpret_cast<const uint8_t *>(&v);
        out.insert(out.end(), b, b + sizeof(T));
    }

    // Every per-entry field of a direct answer, point by point (entries by first[] and count[])
    inline std::vector<uint8_t> flatten(const OrDirectAnswer &a) {
        std::vector<uint8_t> out;
        put(out, a.numPoints);
        for (int p = 0; p < a.numPoints; ++p) {
            put(out, a.first[p]);
            put(out, a.count[p]);
            for (int j = 0; j < a.count[p]; ++j) {
                const int e = a.first[p] + j;
                put(out, a.status[e]);
                put(out, a.lightClass[e]);
                put(out, a.measure[e]);
                put(out, a.flags[e]);
                put(out, a.light[e].index);
                put(out, a.light[e].kind);
                for (int k = 0; k < 3; ++k) {
                    put(out, a.wi[3 * e + k]);
                    put(out, a.contribution[3 * e + k]);
                    put(out, a.opacity[3 * e + k]);
                }
                put(out, a.distance[e]);
                put(out, a.pdf[e]);
                put(out, a.pdfSelect[e]);
                put(out, a.point[e]);
            }
        }
        return out;
    }

    inline std::vector<uint8_t> flatten(const OrEmissionAnswer &a) {
        std::vector<uint8_t> out;
        put(out, a.n);
        for (int i = 0; i < a.n; ++i) {
            put(out, a.status[i]);
            put(out, a.positionMeasure[i]);
            put(out, a.directionMeasure[i]);
            put(out, a.flags[i]);
            put(out, a.light[i].index);
            put(out, a.light[i].kind);
            for (int k = 0; k < 3; ++k) {
                put(out, a.origin[3 * i + k]);
                put(out, a.direction[3 * i + k]);
                put(out, a.Le[3 * i + k]);
            }
            put(out, a.pdfPosition[i]);
            put(out, a.pdfDirection[i]);
            put(out, a.pdfSelect[i]);
            put(out, a.point[i]);
        }
        return out;
    }

    // The entry of point p of an answer holding exactly one entry for it; -1 otherwise
    inline int entryOf(const OrDirectAnswer &a, int p) { return (p >= 0 && p < a.numPoints && a.count[p] == 1) ? a.first[p] : -1; }

} // namespace lighttest::service

#endif
