/**
 * Project: openRender
 *
 * File: api/objects.h
 *
 * Description:
 *   The objects behind the loaded-shader and instance handles of the C API (spec 052), and the session's engine: the services adapter, the slot
 *   pool of shading contexts, the shadeop registry. Not installed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_API_OBJECTS_H
#define RSLSHADE_API_OBJECTS_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "RSLShade.h"
#include "adapter/shadeServices.h"
#include "api/internal.h"
#include "libshader/shading/shadingSystem.h"

class CRendererServices;
class CShader;
class CShaderInstance;
class CXform;
class CShadingContext;
struct CSloModule;

namespace openrender::rsls::internal {

    constexpr uint32_t kShaderMagic = 0x48535352u;   // "RSSH"
    constexpr uint32_t kInstanceMagic = 0x4E495352u; // "RSIN"
    constexpr uint32_t kSceneMagic = 0x4E435352u;    // "RSCN"

    // One parameter of a loaded shader, as the engine describes it: strings stay valid as long as the shader
    struct SParamInfo {
            std::string name;
            OrRslsVarType type = OR_RSLS_VAR_FLOAT;
            int32_t varying = 0;
            uint32_t arraySize = 0; // 0 scalar
            int32_t output = 0;
            std::string space;
            uint32_t channels = 1; // floats per item (3 for a colour, 16 for a matrix)
            std::vector<float> defaultFloats;
            std::vector<std::string> defaultStrings;
            std::vector<const char *> defaultStringPointers;
    };

    // A value the caller set on an instance, kept so that a re-bind applies the values again, in the order they were set
    struct SSetValue {
            std::string name;
            bool isString = false;
            std::vector<float> floats;
            std::vector<std::string> strings;
    };

    // One shading context of the session's pool
    struct SSlot {
            std::unique_ptr<CShadingContext> context;
            bool busy = false;
            size_t retiredSeen = 0;   // how much of SEngine::retired this context has forgotten
            bool forgetAll = false;   // the list was cleared while this context was behind: it forgets everything it keyed by an instance's address
    };

    // The surface a light is run through when it is evaluated alone (research R14, src/libshader/shade/probe/rsls_lightprobe.sl, embedded as bytes): its own
    // shading system, description and instance, made on first use. It holds no reference to the session (the session owns the engine that owns it).
    struct SLightProbe {
            SLightProbe() = default;
            ~SLightProbe();
            SLightProbe(const SLightProbe &) = delete;
            SLightProbe &operator=(const SLightProbe &) = delete;
            std::unique_ptr<openrender::shading::ShadingSystem> system;
            CShader *description = nullptr; // owned by the system
            CShaderInstance *instance = nullptr;
            CXform *xform = nullptr;
    };

    // What a session owns of the engine: the services every call installs, the pool of contexts (one per concurrent evaluation) and the
    // shadeop registry. Made with the session's first load; freed with the session's last reference.
    struct SEngine {
            explicit SEngine(const SSessionSettings &settings);
            ~SEngine();
            SEngine(const SEngine &) = delete;
            SEngine &operator=(const SEngine &) = delete;

            openrender::rsls::detail::CShadeServices services;
            std::mutex lock;
            std::condition_variable freed;
            std::vector<SSlot> slots;
            // The addresses of the engine instances this session has freed. A shading context keys caches by an instance's address (its texture handles,
            // its bound parameter lists, its shader key), and a later instance may be made at a freed one's address: each context forgets the retired
            // addresses when an evaluation takes it, before it runs anything (CShadingContext::forgetShaderInstances). Guarded by `lock`
            std::vector<const void *> retired;

            // the light probe, made by the first evaluation of a light alone
            std::mutex probeLock;
            std::unique_ptr<SLightProbe> probe;
    };

    // The most addresses SEngine::retired holds: a context that is behind when the list would grow past it is marked to forget everything instead,
    // and the list is cleared. So the list, and the work an idle context does when it wakes, are bounded whatever the churn (a burst that opens
    // several slots, then single-threaded create and release for the life of the session)
    constexpr size_t kMaxRetiredAddresses = 256;

    // Records that an engine instance was freed, so that no context keeps what it keyed by the address (see SEngine::retired)
    void retireInstanceAddress(OrRslsSession *session, const void *address);

    // The session's engine, made on first use
    SEngine &engineOf(OrRslsSession *session);

    // RAII: the session's services as this thread's services for the length of a call (E1)
    class CServicesGuard {
        public:
            explicit CServicesGuard(OrRslsSession *session);
            ~CServicesGuard();
            CServicesGuard(const CServicesGuard &) = delete;
            CServicesGuard &operator=(const CServicesGuard &) = delete;

        private:
            CRendererServices *previous_ = nullptr;
    };

} // namespace openrender::rsls::internal

// A loaded shader: one ShadingSystem of its own that adopted the description
struct OrRslsShader {
        OrRslsShader() = default;
        ~OrRslsShader(); // the system (the description), then the module
        OrRslsShader(const OrRslsShader &) = delete;
        OrRslsShader &operator=(const OrRslsShader &) = delete;
        uint32_t magic = openrender::rsls::internal::kShaderMagic;
        std::atomic<int> references{1}; // the caller's, then one per instance
        OrRslsSession *session = nullptr;
        std::unique_ptr<openrender::shading::ShadingSystem> system;
        CShader *description = nullptr; // owned by the system
        CSloModule *module = nullptr;   // a .slo's module, released after the system
        std::string name;
        OrRslsShaderType type = OR_RSLS_TYPE_SURFACE;
        OrRslsFormat format = OR_RSLS_FORMAT_RSLO;
        uint64_t contentHash = 0;
        std::atomic<uint32_t> ordinal{0}; // the number of instances created from it
        std::vector<openrender::rsls::internal::SParamInfo> parameters;
};

namespace openrender::rsls::internal {

    // The engine instance of a LIGHT, shared by the caller's handle and by every scene it was added to: a scene keeps its lights alive after the caller
    // releases its handle, and sees a later change of the light (a value, a transform). `uses` counts the evaluations running over it: a change is refused while
    // it is not zero (as for a surface instance in use), and an evaluation waits while one is being made. Owns one reference of the engine instance, of its
    // transform and of the loaded shader.
    struct SLightShare {
            SLightShare(OrRslsShader *shaderOwned, CShaderInstance *instanceOwned, CXform *xformOwned) : instance(instanceOwned), xform(xformOwned), shader(shaderOwned) {}
            ~SLightShare();
            SLightShare(const SLightShare &) = delete;
            SLightShare &operator=(const SLightShare &) = delete;
            std::mutex m;
            int uses = 0;
            CShaderInstance *instance;
            CXform *xform;
            OrRslsShader *shader;
    };

} // namespace openrender::rsls::internal

// An instance of a loaded shader, bound with a transform of its own
struct OrRslsInstance {
        uint32_t magic = openrender::rsls::internal::kInstanceMagic;
        OrRslsShader *shader = nullptr; // a reference is held
        OrRslsRole role = OR_RSLS_ROLE_SURFACE;
        uint64_t key = 0;
        CShaderInstance *instance = nullptr; // one reference held
        CXform *xform = nullptr;             // one reference held
        float from[16];
        bool hasFrom1 = false;
        float from1[16];
        std::vector<openrender::rsls::internal::SSetValue> values;
        std::atomic<bool> inUse{false};
        // a LIGHT: the engine instance, its transform and the shader reference belong to this (and to the scenes the light is in); instance and xform
        // above are then mirrors of the share's, kept in step by orRslsInstanceSetTransform
        std::shared_ptr<openrender::rsls::internal::SLightShare> share;
};

// A scene of lights: the lights in the order they were added, each shared with the instance handle it came from
struct OrRslsScene {
        uint32_t magic = openrender::rsls::internal::kSceneMagic;
        OrRslsSession *session = nullptr; // a reference is held
        std::vector<std::shared_ptr<openrender::rsls::internal::SLightShare>> lights;
        std::mutex m; // guards `lights` against a copy by a concurrent evaluation; changing a scene that is in use is the caller's error
};

namespace openrender::rsls::internal {

    bool isShader(const OrRslsShader *sh);
    bool isInstance(const OrRslsInstance *in);
    bool isScene(const OrRslsScene *sc);

    // The light probe of the session's engine, made on first use; null (and a record on `scope`) when it could not be made
    SLightProbe *lightProbeOf(OrRslsSession *session, CCallScope &scope);

    // Frees a scene: its light references, then its reference of the session
    void freeScene(OrRslsScene *sc);

    // Releases one reference of a shader (the last one frees it: the system, then the module, then the session reference)
    void releaseShaderReference(OrRslsShader *sh);

    // Writes a library-filled struct into the caller's: min(structSize, sizeof) bytes, and the caller's structSize is left as it was
    template <typename T>
    void writeStruct(T *out, const T &filled) {
        const uint32_t callerSize = out->structSize;
        const size_t n = callerSize < sizeof(T) ? callerSize : sizeof(T);
        std::memcpy(out, &filled, n);
        out->structSize = callerSize;
    }

} // namespace openrender::rsls::internal

#endif
