/**
 * Project: openRender
 *
 * File: api/scene.cpp
 *
 * Description:
 *   Scenes of lights (spec 052, task T129; data-model.md "Preview scene"): orRslsSceneCreate, orRslsSceneAddLight, orRslsSceneClear and orRslsSceneRelease.
 *   A scene holds the lights in the order they were added, each as the SLightShare it shares with the instance handle it came from (api/objects.h), so a scene
 *   keeps a light alive after the caller releases its handle and sees a later change of the light. It says nothing of how the engine runs a light (FR-023):
 *   an evaluation gives the lights to the engine's own light path (api/evaluate.cpp). Changing a scene that an evaluation is using is the caller's error.
 *   The scene calls take no result: their failures reach the session's callback, and their status is the return value.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <new>

#include "api/objects.h"

extern "C" {

OR_RSLS_API OrStatus orRslsSceneCreate(OrRslsSession *sessionHandle, OrRslsScene **out) {
    using namespace openrender::rsls::internal;
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsSceneCreate"))
            return OR_STATUS_ERROR;
        OrRslsSession *s = resolve(sessionHandle);
        if (s == nullptr || s->closed.load())
            return OR_STATUS_BAD_ARGUMENT; // a scene call has no result parameter and a destroyed session's callback is not called
        CCallScope scope(s, nullptr, "");
        std::unique_ptr<OrRslsScene> sc(new OrRslsScene());
        s->references.fetch_add(1); // the scene keeps the session alive, as a shader does
        sc->session = s;
        OrRslsScene *handle = makeHandle(sc.get());
        if (handle == nullptr) {
            freeScene(sc.release()); // gives the session reference back
            return OR_STATUS_OUT_OF_MEMORY;
        }
        sc.release();
        *out = handle;
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API OrStatus orRslsSceneAddLight(OrRslsScene *sceneHandle, OrRslsInstance *lightHandle) {
    using namespace openrender::rsls::internal;
    try {
        if (CCallScope::refuseReentry("orRslsSceneAddLight"))
            return OR_STATUS_ERROR;
        OrRslsScene *sc = resolve(sceneHandle);
        if (sc == nullptr || sc->session->closed.load())
            return OR_STATUS_BAD_ARGUMENT; // no result parameter, and the session's callback is not called once it is destroyed
        CCallScope scope(sc->session, nullptr, "");
        OrRslsInstance *light = resolve(lightHandle);
        if (light == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "orRslsSceneAddLight: the light is not an instance handle");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (light->role != OR_RSLS_ROLE_LIGHT || !light->share) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "orRslsSceneAddLight: " + light->shader->name + " is not a light instance (its role is not light)");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (light->shader->session != sc->session) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "orRslsSceneAddLight: " + light->shader->name + " belongs to another session than the scene");
            return OR_STATUS_BAD_ARGUMENT;
        }
        std::lock_guard<std::mutex> lock(sc->m);
        sc->lights.push_back(light->share);
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API void orRslsSceneClear(OrRslsScene *sceneHandle) {
    using namespace openrender::rsls::internal;
    OrRslsScene *sc = resolve(sceneHandle);
    if (sc == nullptr)
        return;
    try {
        if (CCallScope::refuseReentry("orRslsSceneClear"))
            return;
        std::vector<std::shared_ptr<SLightShare>> gone;
        {
            std::lock_guard<std::mutex> lock(sc->m);
            gone.swap(sc->lights);
        }
        // the shares are released outside the scene's lock: the last holder of a light frees its engine instance
    }
    catch (...) {
    }
}

OR_RSLS_API void orRslsSceneRelease(OrRslsScene *sceneHandle) {
    using namespace openrender::rsls::internal;
    OrRslsScene *sc = resolve(sceneHandle);
    if (sc == nullptr)
        return;
    try {
        if (CCallScope::refuseReentry("orRslsSceneRelease"))
            return;
        if (!dropHandle(sceneHandle))
            return; // another thread released it first
        freeScene(sc);
    }
    catch (...) {
    }
}

} // extern "C"
