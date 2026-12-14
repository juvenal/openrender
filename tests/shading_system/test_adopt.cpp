/**
 * tests/shading_system/test_adopt.cpp
 *
 * ShadingSystem_Adopt (spec 052, tasks T037, engine change E8, FR-016).
 *
 * The shading runtime library loads a shader from bytes its host holds, with its own loader, so the description never
 * comes from a backend's load(). E8 gives the facade one member for it:
 *
 *     bool ShadingSystem::adopt(CShader *desc)
 *
 * It inserts a pre-loaded description in the cache under its own name. It refuses a name that is already present (returns
 * false and leaves the caller the ownership of desc). After a successful adopt() the system owns the description: bind()
 * finds it with no backend load() (no file is located, no loader runs, the backend still instantiates and initialises the
 * instance), and destroying the system destroys the description. The renderer never calls it, so the find() route is as
 * before: one load per name, cached.
 *
 * The description is built here by hand over the "tst" test backend of test_backend.h; its payload counts its destruction.
 * Red on the starting tree: adopt does not exist (a build failure); it was written first and
 * seen red, and is registered unconditionally since E8 landed.
 */
#include "test_backend.h"

using namespace sstest;

namespace {

    int g_destroyed = 0;

    // The payload of an adopted description: it says when the system freed it
    class CCountingPayload : public CTstPayload {
        public:
            ~CCountingPayload() override { ++g_destroyed; }
    };

    CShader *makeDescription(const char *name, const CTstBackend &backend, int type = SL_SURFACE) {
        CShader *desc = new CShader(name);
        desc->type = type;
        desc->backend = &backend;
        CCountingPayload *payload = new CCountingPayload;
        payload->colour[0] = 0.25f;
        payload->colour[1] = 0.5f;
        payload->colour[2] = 0.75f;
        desc->payload = payload;
        return desc;
    }

} // namespace

int main() {
    CContractServices svc;
    CHarness h(svc, 4);
    CTstBackend backend("tst");
    registerShaderBackend(&backend, 5);
    tstLog().reset();
    {
        ShadingSystem system;
        CMapResolver resolver; // no file at all: a shader found through it could only come from a loader
        CRecordingHost host;

        // adopt() inserts the description; the name was absent
        CShader *adopted = makeDescription("adopted_one", backend);
        CT_EXPECT(system.adopt(adopted));
        CT_EXPECT(g_destroyed == 0); // the system keeps it

        // the name is present now: a second description of it is refused, and stays the caller's
        CShader *duplicate = makeDescription("adopted_one", backend);
        CT_EXPECT(!system.adopt(duplicate));
        CT_EXPECT(g_destroyed == 0); // nothing was freed by the refusal
        delete duplicate;            // the caller's to free
        CT_EXPECT(g_destroyed == 1);
        g_destroyed = 0;

        // find() answers the adopted description with no loader run and no file asked for
        const ShaderRequest request{"adopted_one", SL_SURFACE, "tst", nullptr, &resolver};
        CT_EXPECT(system.find(request) == adopted);
        CT_EXPECT(tstLog().loads == 0);
        CT_EXPECT(resolver.asked("adopted_one.tst") == 0);

        // bind() finds it too: the instance and the bind-time init come from the backend, the load does not
        CShaderInstance *instance = system.bind(request, h.attributes, h.xform, host);
        CT_EXPECT(instance != nullptr);
        CT_EXPECT(tstLog().loads == 0);
        CT_EXPECT(tstLog().instantiates == 1);
        CT_EXPECT(tstLog().initialises == 1);
        CT_EXPECT(host.keysTaken == 1);
        CT_EXPECT(resolver.asked("adopted_one.tst") == 0);
        CT_EXPECT(instance != nullptr && instance->shaderDescription() == adopted);

        // the type check still applies to an adopted description
        CT_EXPECT(system.bind({"adopted_one", SL_LIGHTSOURCE, "tst", nullptr, &resolver}, h.attributes, h.xform, host) == nullptr);

        // a light description is adopted and registered like a loaded one
        CShader *light = makeDescription("adopted_light", backend, SL_LIGHTSOURCE);
        CT_EXPECT(system.adopt(light));
        CShaderInstance *lightInstance = system.bind({"adopted_light", SL_LIGHTSOURCE, "tst", nullptr, &resolver}, h.attributes, h.xform, host);
        CT_EXPECT(lightInstance != nullptr);
        CT_EXPECT(host.lights.size() == 1);

        // the find() route is unchanged: one load per name, cached, and a loaded name cannot be adopted over
        resolver.add("loaded_one", "tst", writeTstShader("loaded_one", "surface", 1, 0, 0));
        const ShaderRequest loadedRequest{"loaded_one", SL_SURFACE, "tst", nullptr, &resolver};
        CShader *loaded = system.find(loadedRequest);
        CT_EXPECT(loaded != nullptr && loaded != adopted);
        CT_EXPECT(tstLog().loads == 1);
        CT_EXPECT(system.find(loadedRequest) == loaded);
        CT_EXPECT(tstLog().loads == 1);
        CShader *over = makeDescription("loaded_one", backend);
        CT_EXPECT(!system.adopt(over));
        delete over;
        g_destroyed = 0;

        // a name that is neither adopted nor loadable still fails as before
        CT_EXPECT(system.find({"nobody", SL_SURFACE, "tst", nullptr, &resolver}) == nullptr);

        if (instance != nullptr)
            instance->detach();
        if (lightInstance != nullptr)
            lightInstance->detach();
        CT_EXPECT(g_destroyed == 0); // still owned by the system, not by the instances
    }
    // destroying the system freed the two adopted descriptions (and the loaded one, whose payload is not the counting kind)
    CT_EXPECT(g_destroyed == 2);

    unregisterShaderBackend("tst");
    return contract_test::finish();
}
