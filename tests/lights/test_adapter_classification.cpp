/*
 * Spec 041, Phase 7 (T074), LightAdapter_SelfShadowingClassification-{rslo,slo} (labels light_service, shading): every loaded light shader says whether it calls
 * shadow(), visibility(), transmission() or environment(), `CShader::lightVisibilityEvidence` (FR-014, FR-021; data-model.md `CShader.lightVisibilityEvidence` and
 * `SLOShaderInfo.declaresVisibilityBuiltin`). The classic adapter's visibility rule (Phase 8) reads it: a light that traces its own shadow rays is not asked again.
 *
 * The 17 shipped light shaders (every shader under shaders/ that contains illuminate or solar) and the test lights are bound as lights, in the named format, by an in-process
 * session (Option "shaderformat"; one format per process: the first format loaded for a name serves every later request, GitHub #167), and a consumer hook reads the
 * description of each light the attributes hold. The evidence is TRUE exactly for the eleven FR-021 names
 *     shadowspot shadowarea shadowpoint shadowdistant rayarea raypoint raydistant uberlight mtorDirectionalLight quadlight spherelight
 * and for two test lights: lt_environment, which calls environment() and nothing else (no shipped light calls environment(), so without it a missing `environment` in the
 * evidence list would go unseen; shadow, visibility and transmission are each called by a shipped light), and lt_time_shadow, which reads the global `time` AND calls shadow() (in BOTH formats: the .slo module carries the time-globals node, which must not
 * hide the declaration of op_shadow*, and the .rslo's time bit must not hide the shadow call). It is FALSE for the other six shipped lights (arealight distantlight finite
 * pointlight spotlight windowlight) and for every other test light, solar and illuminate alike. A difference is reported to the maintainer: the test lists every name that
 * differs, with the value it got, and does not absorb one.
 *
 * Each description's backend key must equal the format asked for (a silent .rslo fallback would make the slo run meaningless).
 *
 * Red on the Phase 6 tree: does not build (no CShader::lightVisibilityEvidence).
 */
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "attributes.h"
#include "serviceTestSupport.h"
#include "shaderBackend.h"
#include "shaderRefs.h"

using namespace lighttest;
using namespace lighttest::service;

namespace {

    const char *const kShipped[] = {"arealight", "distantlight", "finite", "mtorDirectionalLight", "rayarea", "raypoint", "pointlight", "quadlight", "raydistant",
                                    "shadowdistant", "shadowspot", "shadowpoint", "shadowarea", "spherelight", "spotlight", "windowlight", "uberlight"};
    const char *const kTest[] = {"lt_time_shadow", "lt_environment", "lt_solar_cone", "lt_solar_cone_angle", "lt_solar_delta", "lt_two_construct", "lt_loop", "lt_nocl", "lt_cull_all", "lt_category_light"};
    const std::set<std::string> kEvidence = {"shadowspot", "shadowarea", "shadowpoint", "shadowdistant", "rayarea", "raypoint", "raydistant", "uberlight", "mtorDirectionalLight",
                                             "quadlight", "spherelight", "lt_time_shadow", "lt_environment"};

    void classify(const std::string &format) {
        std::vector<std::string> names;
        for (const char *n : kShipped)
            names.push_back(n);
        for (const char *n : kTest)
            names.push_back(n);
        std::string rib = "Projection \"orthographic\"\n";
        for (size_t i = 0; i < names.size(); ++i)
            rib += "LightSource \"" + names[i] + "\" \"h" + std::to_string(i) + "\"\n";
        rib += "WorldBegin\n  AttributeBegin\n    Bxdf \"diffuse\"\n    Polygon \"P\" [-4 -4 1  4 -4 1  4 4 1  -4 4 1]\n  AttributeEnd\nWorldEnd\n";

        std::map<std::string, bool> got;
        std::map<std::string, std::string> backendOf; // the key of the backend that loaded each description
        std::mutex lock;
        bool ran = false;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            std::lock_guard<std::mutex> l(lock);
            if (ran || ctx.currentShadingState == nullptr || ctx.currentShadingState->currentAttributes == nullptr)
                return;
            ran = true;
            for (const CActiveLight *a = ctx.currentShadingState->currentAttributes->lightSources; a != nullptr; a = a->next) {
                const CShader *d = lightInstanceOf(*a)->shaderDescription();
                got[d->name] = d->lightVisibilityEvidence;
                backendOf[d->name] = d->backend != nullptr ? d->backend->key() : "";
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.threads = 1;
        o.size = 8;
        o.format = format;
        o.consumer = &consumer;
        o.rib = rib;
        const SessionResult r = runSession(o);
        for (const std::string &t : r.errorTexts)
            lighttest::fail(__FILE__, __LINE__, "the session reported an error: " + t);
        LT_CHECK(ran);
        LT_CHECK_INT((int)got.size(), (int)names.size()); // every light bound and listed once
        int measuredTrue = 0;
        for (const std::string &n : names) {
            const auto it = got.find(n);
            if (it == got.end()) {
                lighttest::fail(__FILE__, __LINE__, n + " was not bound as a light");
                continue;
            }
            // the format asked for is the format loaded: a silent .rslo fallback would make the slo run say nothing about the .slo loader
            if (backendOf[n] != format)
                lighttest::fail(__FILE__, __LINE__, n + ": loaded by the \"" + backendOf[n] + "\" backend, the run asked for \"" + format + "\"");
            const bool expected = kEvidence.count(n) != 0;
            if (it->second)
                ++measuredTrue;
            if (it->second != expected)
                lighttest::fail(__FILE__, __LINE__, n + " (" + format + "): lightVisibilityEvidence is " + (it->second ? "true" : "false") + ", the evidence set says " +
                                                        (expected ? "true" : "false"));
        }
        std::printf("  %s: evidence on %d of %zu lights (the eleven of FR-021 and the two test lights: %zu)\n", format.c_str(), measuredTrue, names.size(), kEvidence.size());
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section != "rslo" && c.section != "slo") {
        std::fprintf(stderr, "usage: test_adapter_classification rslo|slo\n");
        return 2;
    }
    classify(c.section);
    return LT_RESULT(("LightAdapter_SelfShadowingClassification-" + c.section).c_str());
}
