/**
 * Project: openRender
 *
 * File: shadingSystem.h
 *
 * Description:
 *   The facade of the shading engine's shaders (spec 033, FR-001, FR-004 to FR-006, FR-008, contracts/shading-system.md). It owns
 *   the cache of loaded shader descriptions, the format precedence over the registered backends (shaderBackend.h) and the whole
 *   binding of one shader layer: find or load, type check, instance, key, light registration, the backend's init. The renderer
 *   core asks for a shader by name and a request; it names no backend.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SHADINGSYSTEM_H
#define SHADINGSYSTEM_H

#include <mutex>
#include <string>
#include <unordered_map>

#include "common/containers.h"
#include "common/fileResource.h"
#include "shaderBackend.h"

class CShader;
class CShaderInstance;
class CAttributes;
class CXform;

namespace openrender::shading {

    class ShadingSystem {
        public:
            ShadingSystem(); // takes the entries of the backend registry
            ~ShadingSystem(); // destroys the cache and every description

            ShadingSystem(const ShadingSystem &) = delete;
            ShadingSystem &operator=(const ShadingSystem &) = delete;

            // Find or load; no instance. nullptr when no registered backend found and loaded the name. The cache is keyed by name and
            // format: a request is answered by the first format of its order (the preferred one, then the others by priority) that is
            // cached or loads, so one name asked for in two formats is two descriptions (GitHub #167). An adopted description answers its
            // name whatever the preference says
            CShader *find(const ShaderRequest &request);

            // The whole binding of one layer (order in contracts/shading-system.md). nullptr, with today's diagnostics, on failure.
            // The RIB's parameters are set by the caller afterwards.
            CShaderInstance *bind(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host);

            // Insert a description a caller loaded itself (spec 052, E8: the shading runtime library loads from bytes, with its own loader),
            // under its own name. Refused (false, desc untouched and still the caller's) when the name is present in any format: the first
            // description of a name wins. After a true the system owns desc, as it owns a loaded one: find() and bind() answer it
            // with no backend load(), and the system's destruction frees it. The renderer never calls it.
            bool adopt(CShader *desc);

            // The attribute, else the option, else OPENRENDER_DEFAULT_FORMAT
            static const char *resolvePreference(const char *attributeFormat, const char *optionFormat);

        private:
            std::vector<SShaderBackendEntry> backends;          // the registry at construction, by priority
            std::unordered_map<std::string, CShader *> loaded;  // loaded descriptions (owned), keyed by name, '\x1f' and the format key (#167)
            std::unordered_map<std::string, CShader *> served;  // not owned: the answer of a (name, preference): a fallback is not located again
            std::unordered_map<std::string, CShader *> adopted; // owned: adopted descriptions by name, answered whatever the preference
            std::mutex cacheMutex;                              // held across find, load and insert only
    };

} // namespace openrender::shading

#endif
