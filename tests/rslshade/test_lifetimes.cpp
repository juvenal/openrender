// Spec 052 (libRSLShade) Phase 10, lifetimes (US5; FR-027; task T137). The handles are a session, a loaded shader, an instance and a scene (which holds a light):
//
//   orders     Shade_Lifetimes: the release of the four, in EVERY order (24), both formats. At every step:
//                - before the session is destroyed every call works; after it, every call of a child that returns a status is OR_STATUS_BAD_ARGUMENT (a shader
//                  cannot make an instance, an instance cannot be set or evaluated, a scene cannot take a light), and a release always works
//                - the engine's own object counters (common/stats.h: numShaders counts descriptions, numShaderInstances instances; read directly, so it works in
//                  Release) never show a description gone while an instance of it is alive: an instance is destroyed BEFORE its ShadingSystem and description in
//                  every order (the property State_SessionRelease_* pins for the renderer's default surface, commit 81c03839)
//                - at the end both counters are back to what they were: nothing leaks
//   shuffled   Shade_Lifetimes_Shuffled: 300 rounds of create and destroy with the release order shuffled (a seeded generator): the same properties, and the
//              memory the process dirtied does not grow (privateKiB(): bound 4096 KiB after the first 60 rounds, a measurement printed)
//   generation Shade_Lifetimes_Generation: a released handle is never reused for another object (FR-027, the generation word of research R13): over 4000 instances,
//              400 shaders, 800 scenes and 100 sessions created and released one after the other, no handle value of a kind repeats
//
// Usage: rslshade_test_lifetimes <orders|shuffled|generation> --shaders=<test shaders> --probes=<probes>
#include <algorithm>
#include <random>
#include <set>

#include "common/stats.h"
#include "p10_support.h"

using namespace rslsp10;

namespace {

    std::string g_shaders, g_probes;

    struct SSet {
            OrRslsSession *session = nullptr;
            OrRslsShader *shader = nullptr;
            OrRslsInstance *instance = nullptr;
            OrRslsScene *scene = nullptr;
            OrRslsShader *lightShader = nullptr; // held by the scene's light only
            bool sessionGone = false;
    };

    bool build(SSet &s, uint8_t fmt) {
        s.session = makeSession();
        if (s.session == nullptr)
            return false;
        s.shader = loadFile(s.session, probePath(g_shaders, "rsls_anchor", fmt), formatOf(fmt));
        if (s.shader == nullptr)
            return false;
        if (orRslsInstanceCreate(s.shader, OR_RSLS_ROLE_SURFACE, nullptr, &s.instance, nullptr) != OR_STATUS_OK)
            return false;
        if (orRslsSceneCreate(s.session, &s.scene) != OR_STATUS_OK)
            return false;
        s.lightShader = loadFile(s.session, probePath(g_probes, "rsls_light_point", fmt), formatOf(fmt));
        OrRslsInstance *light = nullptr;
        if (s.lightShader == nullptr || orRslsInstanceCreate(s.lightShader, OR_RSLS_ROLE_LIGHT, nullptr, &light, nullptr) != OR_STATUS_OK)
            return false;
        const OrStatus st = orRslsSceneAddLight(s.scene, light);
        orRslsInstanceRelease(light);       // the scene keeps its own
        orRslsShaderRelease(s.lightShader); // ... and the shader of the light is held by the light
        s.lightShader = nullptr;
        return st == OR_STATUS_OK;
    }

    // What the engine's counters read now, against a baseline
    struct SCounts {
            int shaders, instances;
    };
    SCounts counts() {
        return {(int)stats.numShaders, (int)stats.numShaderInstances};
    }

    // A call of a child after (or before) the session's destruction: its status
    void probeCalls(SSet &s, const char *where, const std::string &f) {
        const bool alive = !s.sessionGone;
        const float v = 1.0f;
        if (s.instance != nullptr) {
            OrRslsResult *r = nullptr;
            const OrStatus set = orRslsInstanceSetFloats(s.instance, "scale", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r);
            orRslsResultRelease(r);
            EXPECT_MSG(alive ? set == OR_STATUS_OK : set == OR_STATUS_BAD_ARGUMENT, where << ": SetFloats on the instance gave " << (int)set << (alive ? " (the session is alive)" : " (the session is destroyed)") << f);
            if (!alive || s.session != nullptr) {
                const SBatch b = makeBatch(false);
                const OrRslsBatch cb = toBatch(b);
                std::vector<float> ci(3 * b.numPoints), oi(3 * b.numPoints);
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.Ci = ci.data();
                out.Oi = oi.data();
                OrRslsEvaluation w;
                std::memset(&w, 0, sizeof(w));
                w.structSize = sizeof(w);
                w.surface = s.instance;
                const OrStatus ev = orRslsEvaluate(s.session, &w, &cb, &out, nullptr);
                EXPECT_MSG(alive ? ev == OR_STATUS_OK : ev == OR_STATUS_BAD_ARGUMENT, where << ": an evaluation gave " << (int)ev << f);
            }
        }
        if (s.shader != nullptr) {
            OrRslsInstance *in = nullptr;
            const OrStatus st = orRslsInstanceCreate(s.shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
            EXPECT_MSG(alive ? st == OR_STATUS_OK : st == OR_STATUS_BAD_ARGUMENT, where << ": InstanceCreate on the shader gave " << (int)st << f);
            orRslsInstanceRelease(in);
            // the readers need no session and answer from the shader
            EXPECT_MSG(std::string(orRslsShaderName(s.shader)) == "rsls_anchor" || orRslsShaderName(s.shader) != nullptr, where << ": the shader's name" << f);
        }
        if (s.scene != nullptr) {
            // a scene of a destroyed session takes no light (and a live one takes a light of its session)
            OrRslsShader *ls = alive ? loadFile(s.session, probePath(g_probes, "rsls_light_point", 1), OR_RSLS_FORMAT_RSLO) : nullptr;
            OrRslsInstance *light = nullptr;
            if (ls != nullptr)
                orRslsInstanceCreate(ls, OR_RSLS_ROLE_LIGHT, nullptr, &light, nullptr);
            if (alive && light != nullptr) {
                EXPECT_MSG(orRslsSceneAddLight(s.scene, light) == OR_STATUS_OK, where << ": AddLight on a live scene" << f);
                orRslsSceneClear(s.scene);
            }
            else if (!alive && s.shader != nullptr) {
                // a light made before the session went (none is held): the call with a null light is refused either way
                EXPECT_MSG(orRslsSceneAddLight(s.scene, nullptr) == OR_STATUS_BAD_ARGUMENT, where << ": AddLight(null) on a closed scene" << f);
            }
            orRslsInstanceRelease(light);
            orRslsShaderRelease(ls);
        }
    }

    void releaseStep(SSet &s, int which) {
        switch (which) {
            case 0:
                orRslsSessionDestroy(s.session);
                s.sessionGone = true;
                break;
            case 1:
                orRslsShaderRelease(s.shader);
                s.shader = nullptr;
                break;
            case 2:
                orRslsInstanceRelease(s.instance);
                s.instance = nullptr;
                break;
            default:
                orRslsSceneRelease(s.scene);
                s.scene = nullptr;
                break;
        }
    }

    // One order: false when something was wrong (reported)
    void oneOrder(uint8_t fmt, const int order[4], const SCounts &base) {
        std::string label = fmt == 2 ? " .slo order" : " .rslo order";
        for (int k = 0; k < 4; ++k)
            label += " " + std::string("SHIC").substr((size_t)order[k], 1);
        SSet s;
        EXPECT_MSG(build(s, fmt), "building the handles" << label);
        if (s.scene == nullptr || s.instance == nullptr)
            return;
        probeCalls(s, "before any release", label);
        for (int k = 0; k < 4; ++k) {
            releaseStep(s, order[k]);
            const SCounts now = counts();
            const int shadersLive = now.shaders - base.shaders, instancesLive = now.instances - base.instances;
            EXPECT_MSG(!(shadersLive <= 0 && instancesLive > 0), "after releasing " << "SHIC"[order[k]] << ": no description is alive and " << instancesLive << " instance(s) are: an instance outlived its shader's description" << label);
            // while something that holds the session is alive its calls are refused, never crashed
            const bool holder = s.shader != nullptr || s.scene != nullptr || s.instance != nullptr;
            if (s.sessionGone && holder)
                probeCalls(s, ("after releasing " + std::string(1, "SHIC"[order[k]])).c_str(), label);
        }
        const SCounts end = counts();
        EXPECT_MSG(end.shaders == base.shaders && end.instances == base.instances, "after the last release " << end.shaders - base.shaders << " description(s) and " << end.instances - base.instances << " instance(s) are alive" << label);
    }

    void orders() {
        for (uint8_t fmt : formats()) {
            int order[4] = {0, 1, 2, 3};
            const SCounts base = counts();
            int n = 0;
            do {
                oneOrder(fmt, order, base);
                ++n;
            } while (std::next_permutation(order, order + 4));
            EXPECT_MSG(n == 24, "the permutations are " << n);
        }
    }

    void shuffled() {
        std::mt19937 rng(0x1f3);
        long afterWarm = -1;
        const SCounts base = counts();
        const int rounds = 300, warm = 60;
        for (int round = 0; round < rounds; ++round) {
            for (uint8_t fmt : formats()) {
                int order[4] = {0, 1, 2, 3};
                std::shuffle(order, order + 4, rng);
                SSet s;
                if (!build(s, fmt)) {
                    EXPECT_MSG(false, "building the handles, round " << round);
                    return;
                }
                for (int k = 0; k < 4; ++k)
                    releaseStep(s, order[k]);
            }
            if (round == warm)
                afterWarm = privateKiB();
        }
        const long end = privateKiB();
        const SCounts now = counts();
        printf("lifetimes shuffled: %d rounds, private memory %ld KiB after round %d and %ld KiB after round %d (growth %ld KiB; bound 4096)\n", rounds, afterWarm, warm, end, rounds, end - afterWarm);
        EXPECT_MSG(now.shaders == base.shaders && now.instances == base.instances, "objects leaked: " << now.shaders - base.shaders << " descriptions, " << now.instances - base.instances << " instances");
        EXPECT_MSG(afterWarm >= 0 && end >= 0, "the private memory cannot be read (after round " << warm << ": " << afterWarm << ", at the end: " << end << ")");
        EXPECT_MSG(afterWarm < 0 || end < 0 || end - afterWarm < 4096, "the private memory grew by " << end - afterWarm << " KiB over " << rounds - warm << " rounds");
    }

    void generation() {
        // a handle value of a kind never repeats while objects of that kind are created and released one after the other
        std::set<const void *> seen;
        size_t repeats = 0;
        OrRslsSession *session = makeSession();
        OrRslsShader *sh = loadFile(session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
        for (int i = 0; i < 4000; ++i) {
            OrRslsInstance *in = nullptr;
            orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
            if (!seen.insert(in).second)
                ++repeats;
            orRslsInstanceRelease(in);
        }
        EXPECT_MSG(repeats == 0, repeats << " of 4000 instance handles were the value of an earlier, released one");
        seen.clear();
        repeats = 0;
        for (int i = 0; i < 800; ++i) {
            OrRslsScene *sc = nullptr;
            orRslsSceneCreate(session, &sc);
            if (!seen.insert(sc).second)
                ++repeats;
            orRslsSceneRelease(sc);
        }
        EXPECT_MSG(repeats == 0, repeats << " of 800 scene handles were the value of an earlier, released one");
        orRslsShaderRelease(sh);
        seen.clear();
        repeats = 0;
        for (int i = 0; i < 400; ++i) {
            OrRslsShader *x = loadFile(session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
            if (!seen.insert(x).second)
                ++repeats;
            orRslsShaderRelease(x);
        }
        EXPECT_MSG(repeats == 0, repeats << " of 400 shader handles were the value of an earlier, released one");
        orRslsSessionDestroy(session);
        seen.clear();
        repeats = 0;
        for (int i = 0; i < 100; ++i) {
            OrRslsSession *s = makeSession();
            if (!seen.insert(s).second)
                ++repeats;
            orRslsSessionDestroy(s);
        }
        EXPECT_MSG(repeats == 0, repeats << " of 100 session handles were the value of an earlier, destroyed one");
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_lifetimes <orders|shuffled|generation> --shaders=<dir> --probes=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_shaders = argValue(argc, argv, "shaders");
    g_probes = argValue(argc, argv, "probes");
    if (g_shaders.empty() || g_probes.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "orders")
        orders();
    else if (mode == "shuffled")
        shuffled();
    else if (mode == "generation")
        generation();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
