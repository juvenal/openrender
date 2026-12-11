/**
 * Project: openRender
 *
 * File: api/objects.cpp
 *
 * Description:
 *   The session's engine and the lifetime rules of the loaded-shader handle (spec 052): who frees what, in which order.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/objects.h"
#include "api/testSeam.h"

#include <cstring>

#include "config.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shading.h"
#include "ri/state/attributes.h"
#include "ri/state/xform.h"
#ifdef OPENRENDER_HAVE_LLVM
#include "libshader/shading/llvmJit.h"
#endif

// The .rslo buffer loader (rslo.y, E6): not declared by any header of the engine
CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length);

namespace openrender::rsls::internal {

    // The compiled probe (api/lightProbeData.cpp, generated at build time from probe/rsls_lightprobe.sl)
    extern const unsigned char kLightProbeBytes[];
    extern const size_t kLightProbeSize;

    SEngine::SEngine(const SSessionSettings &settings) : services(settings) {
    }

    SEngine::~SEngine() {
        // the contexts first: they point at the services and give their pages back to the arena
        slots.clear();
        probe.reset();
    }

    SEngine &engineOf(OrRslsSession *session) {
        std::lock_guard<std::mutex> lock(session->engineMutex);
        if (!session->engine)
            session->engine = std::make_shared<SEngine>(session->settings);
        return *static_cast<SEngine *>(session->engine.get());
    }

    void retireInstanceAddress(OrRslsSession *session, const void *address) {
        SEngine &engine = engineOf(session);
        std::lock_guard<std::mutex> lock(engine.lock);
        engine.retired.push_back(address);
        if (engine.retired.size() > kMaxRetiredAddresses) {
            // a context that has not forgotten the whole list cannot be brought up to date from a shorter one: it forgets everything when it is taken
            for (SSlot &slot : engine.slots)
                if (slot.context && slot.retiredSeen < engine.retired.size())
                    slot.forgetAll = true;
            engine.retired.clear();
            for (SSlot &slot : engine.slots)
                slot.retiredSeen = 0;
        }
    }

    static_assert(kMaxRetiredAddresses == kMaxRetiredAddressesSeam, "the test seam names the engine's bound");

    size_t retiredAddressCount(OrRslsSession *session) {
        SEngine &engine = engineOf(session);
        std::lock_guard<std::mutex> lock(engine.lock);
        return engine.retired.size();
    }

    CServicesGuard::CServicesGuard(OrRslsSession *session) {
        previous_ = CShadingContext::installThreadServices(&engineOf(session).services);
    }

    CServicesGuard::~CServicesGuard() {
        CShadingContext::installThreadServices(previous_);
    }

    bool isScene(const OrRslsScene *sc) {
        return sc != nullptr && sc->magic == kSceneMagic;
    }

    SLightProbe::~SLightProbe() {
        if (instance != nullptr)
            instance->detach();
        if (xform != nullptr)
            xform->detach();
        system.reset(); // the description is the system's
    }

    SLightShare::~SLightShare() {
        // the engine's contexts key caches by this address: they forget it before an evaluation takes them (SEngine::retired)
        if (instance != nullptr) {
            retireInstanceAddress(shader->session, instance);
            instance->detach();
        }
        if (xform != nullptr)
            xform->detach();
        releaseShaderReference(shader);
    }

    namespace {

        // The probe is bound with an instance key of its own: it draws no random numbers
        class CProbeHost final : public openrender::shading::IShaderBindHost {
            public:
                uint64_t takeInstanceKey() override { return 1; }
                void registerLight(CShaderInstance *) override {}
        };

    } // namespace

    SLightProbe *lightProbeOf(OrRslsSession *session, CCallScope &scope) {
        SEngine &engine = engineOf(session);
        std::lock_guard<std::mutex> lock(engine.probeLock);
        if (engine.probe)
            return engine.probe.get();
        std::unique_ptr<SLightProbe> probe(new SLightProbe());
        CServicesGuard services(session);
        probe->system.reset(new openrender::shading::ShadingSystem());
        CShader *description = parseShaderBuffer("rsls_lightprobe", kLightProbeBytes, kLightProbeSize);
        if (description == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_INTERNAL, "the light probe could not be loaded (see the records of the engine)");
            return nullptr;
        }
        if (!probe->system->adopt(description)) {
            delete description;
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_INTERNAL, "the light probe could not be adopted");
            return nullptr;
        }
        probe->description = description;
        probe->xform = new CXform();
        probe->xform->attach();
        CProbeHost host;
        std::unique_ptr<CAttributes> attributes(new CAttributes());
        attributes->attach();
        const openrender::shading::ShaderRequest request = {description->name, description->type, nullptr, nullptr, nullptr};
        probe->instance = probe->system->bind(request, attributes.get(), probe->xform, host);
        attributes.release()->detach();
        if (probe->instance == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_INTERNAL, "the light probe could not be bound (see the records of the engine)");
            return nullptr;
        }
        engine.probe = std::move(probe);
        return engine.probe.get();
    }

    void freeScene(OrRslsScene *sc) {
        OrRslsSession *session = sc->session;
        sc->magic = 0;
        delete sc; // the lights: each share is released (the last holder of a share frees the engine instance and the shader reference)
        if (session != nullptr)
            releaseSessionReference(session);
    }

    bool isShader(const OrRslsShader *sh) {
        return sh != nullptr && sh->magic == kShaderMagic;
    }

    bool isInstance(const OrRslsInstance *in) {
        return in != nullptr && in->magic == kInstanceMagic;
    }

    void releaseShaderReference(OrRslsShader *sh) {
        if (sh->references.fetch_sub(1) != 1)
            return;
        OrRslsSession *session = sh->session;
        sh->magic = 0;
        delete sh; // the instances are gone (each held a reference): the description with its system, then the module
        if (session != nullptr)
            releaseSessionReference(session);
    }

} // namespace openrender::rsls::internal

OrRslsShader::~OrRslsShader() {
    system.reset();
    description = nullptr;
#ifdef OPENRENDER_HAVE_LLVM
    if (module != nullptr)
        CLLVMJitEngine::getInstance().releaseModule(module);
#endif
    module = nullptr;
}
