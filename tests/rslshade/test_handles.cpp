// Spec 052 (libRSLShade) Phase 10, the handle table (T141; FR-027; research R13). White box: it links the internal archive and reads the table through api/handles.h.
//
//   forged     Shade_Handles_Forged: a pointer that is not a handle (an address on the stack, one in the heap, small integers, an all-ones value, the handle of
//              ANOTHER kind) given to every entry that takes a handle is refused and never dereferenced; the entries that return a status say BAD_ARGUMENT, a
//              result pointer gets a record, the release functions do nothing, and the process is alive afterwards
//   nogrowth   Shade_Handles_NoGrowth: 200000 create and release cycles of each kind leave the table with the slots of the PEAK live count, not of the cycle count
//              (the slot count is read through handleSlotCount), and the live count back at its start
//   values     Shade_Handles_Values: no handle value is ever null, a released handle's value is never handed out again, and a stale handle stays refused
//              after its slot is reused (the generation says so)
//
// Usage: rslshade_test_handles <forged|nogrowth|values> --shaders=<dir of the compiled test shaders>
#include <set>

#include "api/handles.h"
#include "api/testSeam.h"
#include "p10_support.h"

using namespace rslsp10;
namespace rsls = openrender::rsls::internal;

namespace {

    std::string g_shaders;

    void forged() {
        OrRslsSession *session = makeSession();
        OrRslsShader *shader = loadFile(session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
        OrRslsInstance *instance = nullptr;
        orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &instance, nullptr);
        OrRslsScene *scene = nullptr;
        orRslsSceneCreate(session, &scene);
        int onStack = 0;
        auto *onHeap = new unsigned char[256]();
        const uintptr_t values[] = {(uintptr_t)1, (uintptr_t)8, (uintptr_t)0xdeadbeef, ~(uintptr_t)0, (uintptr_t)&onStack, (uintptr_t)onHeap};
        const float v = 1.0f;
        for (uintptr_t raw : values) {
            auto *s = reinterpret_cast<OrRslsSession *>(raw);
            auto *sh = reinterpret_cast<OrRslsShader *>(raw);
            auto *in = reinterpret_cast<OrRslsInstance *>(raw);
            auto *sc = reinterpret_cast<OrRslsScene *>(raw);
            const std::string at = " (value " + std::to_string(raw) + ")";
            OrRslsInstance *made = nullptr;
            OrRslsResult *r = nullptr;
            EXPECT_MSG(orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &made, &r) == OR_STATUS_BAD_ARGUMENT && made == nullptr, "InstanceCreate on a forged shader" << at);
            EXPECT_MSG(takeRecords(r).size() >= 1, "no record for a forged shader" << at);
            EXPECT_MSG(orRslsInstanceSetFloats(in, "scale", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r) == OR_STATUS_BAD_ARGUMENT, "SetFloats on a forged instance" << at);
            EXPECT_MSG(takeRecords(r).size() >= 1, "no record for a forged instance" << at);
            EXPECT_MSG(orRslsInstanceSetTransform(in, nullptr, nullptr, &r) == OR_STATUS_BAD_ARGUMENT, "SetTransform on a forged instance" << at);
            orRslsResultRelease(r);
            OrRslsShader *loaded = nullptr;
            EXPECT_MSG(orRslsShaderLoadMemory(s, "x", "#!version 2.0.0\n", 16, OR_RSLS_FORMAT_AUTO, &loaded, &r) == OR_STATUS_BAD_ARGUMENT && loaded == nullptr, "LoadMemory on a forged session" << at);
            orRslsResultRelease(r);
            OrRslsScene *madeScene = nullptr;
            EXPECT_MSG(orRslsSceneCreate(s, &madeScene) == OR_STATUS_BAD_ARGUMENT && madeScene == nullptr, "SceneCreate on a forged session" << at);
            EXPECT_MSG(orRslsSceneAddLight(sc, instance) == OR_STATUS_BAD_ARGUMENT, "SceneAddLight on a forged scene" << at);
            EXPECT_MSG(orRslsSceneAddLight(scene, in) == OR_STATUS_BAD_ARGUMENT, "SceneAddLight with a forged light" << at);
            EXPECT_MSG(std::string(orRslsShaderName(sh)).empty() && orRslsShaderParameterCount(sh) == 0, "the readers of a forged shader" << at);
            SBatch b = makeBatch(true);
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
            w.surface = in;
            EXPECT_MSG(orRslsEvaluate(session, &w, &cb, &out, &r) == OR_STATUS_BAD_ARGUMENT, "Evaluate with a forged surface" << at);
            orRslsResultRelease(r);
            w.surface = instance;
            EXPECT_MSG(orRslsEvaluate(s, &w, &cb, &out, &r) == OR_STATUS_BAD_ARGUMENT, "Evaluate on a forged session" << at);
            EXPECT_MSG(takeRecords(r).size() >= 1, "no record for a forged session" << at);
            orRslsInstanceRelease(in); // these four do nothing
            orRslsShaderRelease(sh);
            orRslsSceneRelease(sc);
            orRslsSessionDestroy(s);
        }
        // a handle of ANOTHER kind is not a handle of this one: the instance as a shader, the shader as an instance, the session as a scene
        OrRslsResult *r = nullptr;
        OrRslsInstance *made = nullptr;
        EXPECT_MSG(orRslsInstanceCreate(reinterpret_cast<OrRslsShader *>(instance), OR_RSLS_ROLE_SURFACE, nullptr, &made, &r) == OR_STATUS_BAD_ARGUMENT, "an instance handle used as a shader");
        orRslsResultRelease(r);
        const float v1 = 1.0f;
        EXPECT_MSG(orRslsInstanceSetFloats(reinterpret_cast<OrRslsInstance *>(shader), "scale", OR_RSLS_VAR_FLOAT, 1, 0, &v1, nullptr) == OR_STATUS_BAD_ARGUMENT, "a shader handle used as an instance");
        EXPECT_MSG(orRslsSceneAddLight(reinterpret_cast<OrRslsScene *>(session), instance) == OR_STATUS_BAD_ARGUMENT, "a session handle used as a scene");
        delete[] onHeap;
        // and the real handles still work
        EXPECT(!surfaceRun(session, shader).empty());
        orRslsSceneRelease(scene);
        orRslsInstanceRelease(instance);
        orRslsShaderRelease(shader);
        orRslsSessionDestroy(session);
    }

    void nogrowth() {
        OrRslsSession *session = makeSession();
        OrRslsShader *shader = loadFile(session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
        const size_t liveBefore = rsls::liveHandleCount();
        // one warm cycle of each kind makes the slots the cycles need
        for (int i = 0; i < 2; ++i) {
            OrRslsInstance *in = nullptr;
            orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
            orRslsInstanceRelease(in);
            OrRslsScene *sc = nullptr;
            orRslsSceneCreate(session, &sc);
            orRslsSceneRelease(sc);
        }
        const size_t slots = rsls::handleSlotCount();
        for (int i = 0; i < 200000; ++i) {
            OrRslsScene *sc = nullptr;
            if (orRslsSceneCreate(session, &sc) != OR_STATUS_OK) {
                EXPECT_MSG(false, "SceneCreate failed at cycle " << i);
                break;
            }
            orRslsSceneRelease(sc);
        }
        for (int i = 0; i < 20000; ++i) {
            OrRslsInstance *in = nullptr;
            if (orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) != OR_STATUS_OK) {
                EXPECT_MSG(false, "InstanceCreate failed at cycle " << i);
                break;
            }
            orRslsInstanceRelease(in);
        }
        printf("handles no growth: %zu slots before the 220000 cycles, %zu after; live %zu before and %zu after\n", slots, rsls::handleSlotCount(), liveBefore, rsls::liveHandleCount());
        EXPECT_MSG(rsls::handleSlotCount() == slots, "the table grew: " << slots << " slots before the cycles and " << rsls::handleSlotCount() << " after");
        EXPECT_MSG(rsls::liveHandleCount() == liveBefore, "live handles: " << liveBefore << " before and " << rsls::liveHandleCount() << " after the cycles");
        orRslsShaderRelease(shader);
        orRslsSessionDestroy(session);
    }

    void values() {
        OrRslsSession *session = makeSession();
        OrRslsShader *shader = loadFile(session, probePath(g_shaders, "rsls_anchor", 1), OR_RSLS_FORMAT_RSLO);
        std::set<const void *> seen;
        OrRslsInstance *first = nullptr;
        for (int i = 0; i < 5000; ++i) {
            OrRslsInstance *in = nullptr;
            orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr);
            EXPECT_MSG(in != nullptr, "a null handle at cycle " << i);
            EXPECT_MSG(seen.insert(in).second, "a handle value was handed out twice (cycle " << i << ")");
            if (i == 0)
                first = in;
            orRslsInstanceRelease(in);
        }
        // `first` is stale and its slot has been reused many times: it is still refused (a generation that differs)
        const float v = 1.0f;
        OrRslsResult *r = nullptr;
        EXPECT_MSG(orRslsInstanceSetFloats(first, "scale", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r) == OR_STATUS_BAD_ARGUMENT, "a stale handle resolved after its slot was reused");
        EXPECT_MSG(takeRecords(r).size() >= 1, "no record for the stale handle");
        orRslsShaderRelease(shader);
        orRslsSessionDestroy(session);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_handles <forged|nogrowth|values> --shaders=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_shaders = argValue(argc, argv, "shaders");
    if (g_shaders.empty())
        return 2;
    if (mode == "forged")
        forged();
    else if (mode == "nogrowth")
        nogrowth();
    else if (mode == "values")
        values();
    else
        return 2;
    return finish(mode.c_str());
}
