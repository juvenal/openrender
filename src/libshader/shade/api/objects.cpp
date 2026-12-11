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

#include "config.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shading.h"
#ifdef OPENRENDER_HAVE_LLVM
#include "libshader/shading/llvmJit.h"
#endif

namespace openrender::rsls::internal {

    SEngine::SEngine(const SSessionSettings &settings) : services(settings) {
    }

    SEngine::~SEngine() {
        // the contexts first: they point at the services and give their pages back to the arena
        slots.clear();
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
