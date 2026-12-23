/**
 * Project: openRender
 *
 * File: shadingSystem.cpp
 *
 * Description:
 *   The facade of the shading engine's shaders (spec 033, contracts/shading-system.md): the cache, the format precedence and the
 *   binding, moved out of the renderer core (CRenderer::getShader and CRendererContext::getShader).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "shadingSystem.h"

#include <algorithm>
#include <cassert>
#include <string.h>

#include "common/diagnostics.h"
#include "common/memory.h"
#include "common/os.h"
#include "config.h" // OPENRENDER_DEFAULT_FORMAT
#include "include/logging.hpp"
#include "shader.h"

namespace openrender::shading {

    ShadingSystem::ShadingSystem() : backends(shaderBackendEntries()) {
        // The order the formats are tried in once the preferred one is out: by priority (a stable sort keeps registration order for equals)
        std::stable_sort(backends.begin(), backends.end(), [](const SShaderBackendEntry &a, const SShaderBackendEntry &b) { return a.priority < b.priority; });
    }

    ShadingSystem::~ShadingSystem() {
        // Destroys every cached description with the cache, as the renderer's global file cache did
        for (auto &entry : loaded)
            delete entry.second;
        for (auto &entry : adopted)
            delete entry.second;
    }

    const char *ShadingSystem::resolvePreference(const char *attributeFormat, const char *optionFormat) {
        return attributeFormat != nullptr ? attributeFormat : (optionFormat != nullptr ? optionFormat : OPENRENDER_DEFAULT_FORMAT);
    }

    // The cache keys: a copy of the requested name (never the request's pointer: the RIB parser's arena is rewound per statement), a
    // separator no shader name holds, and the format key (loaded) or the preference (served)
    static std::string cacheKey(const char *name, const std::string &suffix) {
        return std::string(name) + '\x1f' + suffix;
    }

    bool ShadingSystem::adopt(CShader *desc) {
        assert(desc != nullptr);

        std::lock_guard<std::mutex> guard(cacheMutex);

        // Present in any form: the first description of a name wins
        if (adopted.count(desc->name) != 0)
            return false;
        for (const SShaderBackendEntry &e : backends)
            if (loaded.count(cacheKey(desc->name, e.key)) != 0)
                return false;

        adopted.emplace(desc->name, desc);
        return true;
    }

    CShader *ShadingSystem::find(const ShaderRequest &request) {
        assert(request.name != nullptr);

        std::lock_guard<std::mutex> guard(cacheMutex);

        // An adopted description answers its name whatever the preference says
        auto ad = adopted.find(request.name);
        if (ad != adopted.end())
            return ad->second;

        const char *preference = resolvePreference(request.attributeFormat, request.optionFormat);

        // This preference was answered before (a fallback included): no format is located again
        const std::string servedKey = cacheKey(request.name, preference);
        auto sv = served.find(servedKey);
        if (sv != served.end())
            return sv->second;

        // The order: the entry whose key is the preference, then the others by priority
        std::vector<const SShaderBackendEntry *> order;
        for (const SShaderBackendEntry &e : backends)
            if (e.key == preference)
                order.push_back(&e);
        for (const SShaderBackendEntry &e : backends)
            if (e.key != preference)
                order.push_back(&e);

        for (const SShaderBackendEntry *entry : order) {
            if (entry->backend == nullptr) {
                // A format this build cannot offer. The scene asked for it only when it is the preferred one: say so, once per
                // uncached request; the next format loads the shader (a build with a JIT that simply has no .slo on disk falls back silently)
                if (entry->key == preference)
                    warning(CODE_INCAPABLE, entry->unavailableWarning.c_str(), request.name);
                continue;
            }

            // A format this name was already loaded in answers here, before any file is looked for (#167: the key holds the format)
            const std::string loadedKey = cacheKey(request.name, entry->key);
            auto hit = loaded.find(loadedKey);
            if (hit != loaded.end()) {
                served.emplace(servedKey, hit->second);
                return hit->second;
            }

            char shaderLocation[OS_MAX_PATH_LENGTH];
            if (request.resolver->locate(shaderLocation, request.name, entry->backend->extension()) != TRUE)
                continue;

            CShader *desc = entry->backend->load(request.name, shaderLocation);
            if (desc == nullptr)
                continue; // refused by its loader (the loader gave its diagnostics): the next format

            log_debug("getShader: loaded shader '{}' from '{}'", request.name, shaderLocation);
            // The keys are std::strings built from the request's name (copied), so the RIB parser's per-statement arena, rewound
            // before the next statement is lexed, cannot alias them
            loaded.emplace(loadedKey, desc);
            served.emplace(servedKey, desc);
            return desc;
        }

        return nullptr;
    }

    CShaderInstance *ShadingSystem::bind(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host) {
        // 1. find or load; the cache lock is released before the instance is made
        CShader *desc = find(request);
        if (desc == nullptr) {
            error(CODE_NOSHADER, "Failed to find shader \"%s\"\n", request.name);
            return nullptr;
        }

        // 2. the type
        if (request.type != kAnyShaderType && desc->type != request.type) {
            error(CODE_NOSHADER, "Shader \"%s\" is not of the expected type\n", request.name);
            return nullptr;
        }

        // 3.
        log_info("getShader: loading shader '{}', type '{}', in format '{}'", request.name, desc->type, resolvePreference(request.attributeFormat, request.optionFormat));

        // 4. the instance, with one reference
        CShaderInstance *instance = desc->backend->instantiate(desc, attributes, xform);

        // 5. the key: only now, after a successful load and type check
        instance->instanceKey = host.takeInstanceKey();

        // 6. a light: the categories (from the default __category: the RIB's parameters are not set yet; ShaderGroupBuilder rebuilds them from the
        //    RIB's __category after setParameters, GitHub #199), then the frame's light list
        if (desc->type == SL_LIGHTSOURCE) {
            instance->createCategories();
            host.registerLight(instance);
        }

        // 7. the bind-time init, inside a region of the global arena, under the arena lock (spec 052, E3: with no renderer the
        //    library's threads are the only ones that serialise the arena's users; the guard is declared before arenaBegin because
        //    arenaBegin/arenaEnd are brace-matched macros)
        {
            CArenaLockGuard arenaLock;
            arenaBegin(globalArena);
            desc->backend->initialise(*instance);
            arenaEnd(globalArena);
        }

        // 8.
        return instance;
    }

} // namespace openrender::shading
