/*
 * Spec 041, Phase 6 (T068a), LightService_Eligibility_{Category,CategoryInverted,CategoryZero,IlluminateOff} (labels light_service, shading): the lights the service lists
 * as eligible are exactly the lights iterateLights runs, for a positive, a negative and a zero category, and a light switched off with Illuminate is in neither
 * (FR-008; light-service.md "Eligibility and selection"; the shared function of Phase 6, libshader::lightMatchesCategory).
 *
 * The scene (lt-eligibility.rib) has five lights of tests/lights/shaders/lt_category_light.sl declared before WorldBegin (a world with no light active at WorldBegin gets
 * the default light, a fifth active one), in RIB order:
 *     la  __category "a"        lb  "a,b"        lc  no category        ld  "b"        le  "a", then `Illuminate "le" 0`
 * The test's hook is called inside shade() (under closuremode "closures", on the raytrace hider, one thread), once. For a category c it
 *   1. builds the reference batch with referenceFromState(pi/2) and lists eligibleLights(batch, c): the keys of the lights the
 *      service reports that are not seam lights;
 *   2. calls the PUBLIC iterateLights on the state with the same category (every vertex active, the cone of the whole sphere) and reads the state's light list with its own
 *      reader: the instance key of every CShadedLight it left;
 * and compares the two sets, and both with the set the RISpec gives for the scene (illuminance's category rule, written here from the scene, not from the code):
 *     c = +a   la, lb       (a light with no category matches only an inverted category)
 *     c = -a   lc, ld       (everything outside category a)
 *     c = 0    la, lb, lc, ld
 * le is never in a set (it is not in the attributes' light sources; the LightFrame lists it, which is how the test knows its key).
 *   Category          c = +a
 *   CategoryInverted  c = -a
 *   CategoryZero      c = 0
 *   IlluminateOff     c = 0, +a and -a: le is in neither set in any of them, and it is a light of the frame (it was bound and then switched off)
 *
 * Red on the Phase 5 tree: Category and CategoryInverted fail by assertion (eligibleLights lists every attributes light whatever the category: the filter is a placeholder
 * until libshader::lightMatchesCategory); CategoryZero and IlluminateOff may pass on arrival.
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "attributes.h"
#include "serviceTestSupport.h"
#include "shaderRefs.h"

using namespace lighttest;
using namespace lighttest::service;

namespace {

    using KeySet = std::set<uint64_t>;

    struct Observed {
            bool ran = false;
            std::vector<uint64_t> active; // the attributes' lights in RIB order
            uint64_t offKey = 0;          // the frame's light that is not active
            bool haveOff = false;
            int categoryA = 0;
            struct One {
                    int category = 0;
                    KeySet eligible, iterated;
                    std::string note; // what the state looked like around the call, for a failure message
            };
            std::vector<One> results; // one per category asked
    };

    // `categories` are given as a function of a (the id of category "a"), the way a hook that knows it can
    Observed observe(const std::function<std::vector<int>(int)> &categoriesOf) {
        Observed obs;
        std::mutex lock;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            std::lock_guard<std::mutex> l(lock);
            if (obs.ran)
                return;
            obs.ran = true;
            CShadingState *ss = ctx.currentShadingState;
            CLightService *svc = ctx.lightService();
            const LightFrame *frame = ctx.lightFrame();
            if (ss == nullptr || svc == nullptr || frame == nullptr || ss->currentAttributes == nullptr)
                return;
            for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next) {
                CShaderInstance *inst = lightInstanceOf(*a);
                obs.active.push_back(inst->instanceKey);
                if (obs.categoryA == 0 && inst->categories != nullptr && inst->categories[0] != 0)
                    obs.categoryA = inst->categories[0]; // la is the first light with a category: "a"
            }
            for (int i = 0; i < frame->numLights; ++i) {
                const uint64_t key = frame->lights[i]->instanceKey;
                if (std::find(obs.active.begin(), obs.active.end(), key) == obs.active.end()) {
                    obs.offKey = key;
                    obs.haveOff = true;
                }
            }
            const int n = ss->numVertices;
            for (int saveCat : categoriesOf(obs.categoryA)) {
                Observed::One one;
                one.category = saveCat;
                // 1. the service's list
                const std::optional<OrLightRefBatch> ref = svc->referenceFromState(1.5707963f);
                if (ref.has_value())
                    for (const auto &e : svc->eligibleLights(*ref, saveCat).lights)
                        if (!e.seam)
                            one.eligible.insert(e.key);
                // 2. what iterateLights runs: the public call, then the state's light list
                // illuminance's own arguments: the unit normal (the state's N is the primitive's, not normalized: a light culls a point whose N . L exceeds |L|) and the cone of
                // the whole sphere, so that no light culls a point of its own
                std::vector<float> unitN(3 * (size_t)n);
                for (int i = 0; i < n; ++i) {
                    const float *N = ss->varying[VARIABLE_N] + 3 * i;
                    const float len = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
                    for (int k = 0; k < 3; ++k)
                        unitN[3 * (size_t)i + k] = len > 0.0f ? N[k] / len : N[k];
                }
                std::vector<float> costheta((size_t)n, -1.0f);
                std::vector<int> tags((size_t)n, 0);
                std::fill(ss->tags, ss->tags + n, 0); // a light runs with the state's own tags (under a Bxdf no surface ran and set them): every point active, as illuminance outside any if
                int numActive = n, numPassive = 0;
                ctx.iterateLights(ss->varying[VARIABLE_P], unitN.data(), costheta.data(), n, tags.data(), numActive, numPassive, saveCat, FALSE, ss->varying,
                                  ss->currentShaderInstance);
                int listed = 0;
                for (const CShadedLight *s = ss->lights; s != nullptr; s = s->next) {
                    one.iterated.insert(s->instance->instanceKey);
                    ++listed;
                }
                one.note = "n " + std::to_string(n) + ", gate closed " + std::to_string((int)ctx.lightingGateClosed()) + ", entries " + std::to_string(listed) + ", lights executed " +
                           std::to_string(ss->lightsExecuted) + ", flags";
                for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next)
                    one.note += " " + std::to_string(lightInstanceOf(*a)->flags);
                obs.results.push_back(one);
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.threads = 1;
        o.size = 8;
        o.consumer = &consumer;
        o.rib = readSourceFile("tests/lights/scenes/lt-eligibility.rib");
        LT_CHECK(!o.rib.empty());
        const SessionResult r = runSession(o);
        LT_CHECK_INT(r.errors, 0);
        return obs;
    }

    std::string show(const KeySet &s, const std::vector<uint64_t> &active) {
        std::string out = "{";
        for (uint64_t k : s) {
            const auto it = std::find(active.begin(), active.end(), k);
            out += (it == active.end()) ? " ?" : std::string(" ") + "lalblcld"[2 * (it - active.begin())] + "lalblcld"[2 * (it - active.begin()) + 1];
        }
        return out + " }";
    }

    // the lights of the scene's four active lights, by RIB index (0 la, 1 lb, 2 lc, 3 ld), as a key set
    KeySet keysOf(const Observed &obs, std::initializer_list<int> indices) {
        KeySet s;
        for (int i : indices)
            s.insert(obs.active[(size_t)i]);
        return s;
    }

    void common(const Observed &obs) {
        LT_CHECK(obs.ran);
        LT_CHECK_INT((int)obs.active.size(), 4); // le is not among the attributes' light sources
        LT_CHECK(obs.haveOff);
        LT_CHECK(obs.categoryA != 0);
        KeySet distinct(obs.active.begin(), obs.active.end());
        LT_CHECK_INT((int)distinct.size(), 4); // the four lights have keys of their own
        LT_CHECK(distinct.count(obs.offKey) == 0);
    }

    void checkOne(const Observed &obs, const Observed::One &one, const KeySet &expected, const char *what) {
        if (one.iterated != expected)
            lighttest::fail(__FILE__, __LINE__, std::string(what) + " (category " + std::to_string(one.category) + "): iterateLights ran " + show(one.iterated, obs.active) +
                                                    ", the scene gives " + show(expected, obs.active) + " [" + one.note + "]");
        if (one.eligible != one.iterated)
            lighttest::fail(__FILE__, __LINE__, std::string(what) + " (category " + std::to_string(one.category) + "): eligibleLights lists " + show(one.eligible, obs.active) +
                                                    ", iterateLights ran " + show(one.iterated, obs.active));
        LT_CHECK(one.eligible.count(obs.offKey) == 0 && one.iterated.count(obs.offKey) == 0); // the Illuminate-off light is in neither
    }

    void category() {
        const Observed obs = observe([](int a) { return std::vector<int>{a}; });
        common(obs);
        if (obs.results.size() == 1)
            checkOne(obs, obs.results[0], keysOf(obs, {0, 1}), "category a");
        else
            LT_CHECK(false);
    }

    void categoryInverted() {
        const Observed obs = observe([](int a) { return std::vector<int>{-a}; });
        common(obs);
        if (obs.results.size() == 1)
            checkOne(obs, obs.results[0], keysOf(obs, {2, 3}), "category -a");
        else
            LT_CHECK(false);
    }

    void categoryZero() {
        const Observed obs = observe([](int) { return std::vector<int>{0}; });
        common(obs);
        if (obs.results.size() == 1)
            checkOne(obs, obs.results[0], keysOf(obs, {0, 1, 2, 3}), "category 0");
        else
            LT_CHECK(false);
    }

    void illuminateOff() {
        const Observed obs = observe([](int a) { return std::vector<int>{0, a, -a}; });
        common(obs);
        LT_CHECK_INT((int)obs.results.size(), 3);
        for (const Observed::One &one : obs.results)
            LT_CHECK(one.eligible.count(obs.offKey) == 0 && one.iterated.count(obs.offKey) == 0);
        if (obs.results.size() == 3)
            checkOne(obs, obs.results[0], keysOf(obs, {0, 1, 2, 3}), "category 0 with a light off");
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "Category")
        category();
    else if (c.section == "CategoryInverted")
        categoryInverted();
    else if (c.section == "CategoryZero")
        categoryZero();
    else if (c.section == "IlluminateOff")
        illuminateOff();
    else {
        std::fprintf(stderr, "usage: test_service_eligibility Category|CategoryInverted|CategoryZero|IlluminateOff\n");
        return 2;
    }
    return LT_RESULT(("LightService_Eligibility_" + c.section).c_str());
}
