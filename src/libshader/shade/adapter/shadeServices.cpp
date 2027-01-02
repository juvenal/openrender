/**
 * Project: openRender
 *
 * File: adapter/shadeServices.cpp
 *
 * Description:
 *   The services adapter (spec 052, tasks T102). See shadeServices.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "adapter/shadeServices.h"

#include <climits>
#include <cstdlib>
#include <cstring>

#include "api/internal.h"
#include "common/algebra.h"
#include "common/riVocabulary.h"
#include "declarations.h"
#include "libshader/shading/dsoHandle.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderRefs.h"
#include "ri/state/attributes.h"
#include "shadeop/shadeopModule.h"
#include "xform.h"

static_assert(openrender::shading::kRendererServicesVersion.major == 2, "the adapter implements CRendererServices MAJOR 2");

namespace openrender::rsls::detail {

    namespace {

        thread_local const SEvaluationMatrices *t_matrices = nullptr;

        const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

        struct SSpace {
                const char *name;
                ECoordinateSystem kind;
        };

        // The systems the renderer names itself (CRenderer::findCoordinateSystem's built-in ones) and the colour spaces
        const SSpace kSpaces[] = {{"current", COORDINATE_CURRENT}, {"world", COORDINATE_WORLD}, {"shader", COORDINATE_SHADER}, {"camera", COORDINATE_CAMERA}, {"screen", COORDINATE_SCREEN}, {"raster", COORDINATE_RASTER}, {"NDC", COORDINATE_NDC}, {"light", COORDINATE_LIGHT}, {"rgb", COLOR_RGB}, {"hsv", COLOR_HSV}, {"hsl", COLOR_HSL}, {"xyz", COLOR_XYZ}, {"CIE", COLOR_CIE}, {"yiq", COLOR_YIQ}, {"xyY", COLOR_XYY}, {"XYZ", COLOR_XYZ}, {"YIQ", COLOR_YIQ}, {"xyy", COLOR_XYY}};

        using openrender::rsls::internal::CCallScope;
        using openrender::rsls::internal::CHostCallbackGuard;

        // What a host answered for a named coordinate system, kept so that the engine's pointers stay valid "until the end of the shading call"
        // (a bind's init and an evaluation both ask). One store per thread, refreshed on every request of a name: a node of the map keeps its address.
        struct SHostMatrix {
                float from[16], to[16], from1[16], to1[16];
        };
        thread_local std::map<std::string, SHostMatrix> t_hostMatrices;

        // The stored value cannot be copied safely into a destination of the expected type (FR-013, spec 026's rule). A float destination is one float
        // and a string destination one pointer, so a host value with more or fewer of them is refused too (GitHub #504: the size is exact)
        bool copyIsUnsafe(bool storedIsString, int count, openrender::shading::QueryType expected) {
            using openrender::shading::QueryType;
            switch (expected) {
                case QueryType::String:
                    return !storedIsString || count != 1;
                case QueryType::Triple:
                    return storedIsString || count != 3;
                case QueryType::Matrix:
                    return storedIsString || count != 16;
                case QueryType::Float:
                default:
                    return storedIsString || count != 1;
            }
        }

        // The instance a message source selects: the surface or the displacement bound to the evaluation's attributes, or, for the Light source, the light the
        // loop is on (lightsource(), the engine's own handle). The library binds no atmosphere, interior or exterior shader, so those answer "not found"
        CShaderInstance *selectMessageInstance(openrender::shading::MessageSource source, const openrender::shading::ShaderHandle &light) {
            using openrender::shading::MessageSource;
            if (source == MessageSource::Light)
                return light ? const_cast<CShaderInstance *>(static_cast<const CShaderInstance *>(light.ptr)) : nullptr; // the light the loop is on
            const SEvaluationMatrices *m = t_matrices;
            if (m == nullptr || m->attributes == nullptr)
                return nullptr;
            const CAttributes *a = m->attributes;
            switch (source) {
                case MessageSource::Surface:
                    return a->surface() ? shaderInstanceOf(a->surface()) : nullptr;
                case MessageSource::Displacement:
                    return a->displacement() ? shaderInstanceOf(a->displacement()) : nullptr;
                case MessageSource::Atmosphere:
                    return a->atmosphere() ? shaderInstanceOf(a->atmosphere()) : nullptr;
                case MessageSource::Interior:
                    return a->interior() ? shaderInstanceOf(a->interior()) : nullptr;
                case MessageSource::Exterior:
                    return a->exterior() ? shaderInstanceOf(a->exterior()) : nullptr;
                default:
                    return nullptr;
            }
        }

    } // namespace

    CEvaluationScope::CEvaluationScope(const SEvaluationMatrices *matrices) : previous_(t_matrices) {
        t_matrices = matrices;
    }

    CEvaluationScope::~CEvaluationScope() {
        t_matrices = previous_;
    }

    CShadeServices::CShadeServices(const openrender::rsls::internal::SSessionSettings &settings) : settings_(settings) {
        // the shadeop module takes directories that end with a separator
        for (const std::string &dir : settings.shadeopDirs) {
            std::string d = dir;
            if (d.empty() || d.back() != '/')
                d += '/';
            shadeopDirectories_.push_back(d);
        }
        shadeops_.reset(new CShadeopRegistry);
        shadeops_->beginFrame((int)settings.maxConcurrentEvaluations);
        textures_.reset(new CSessionTextures(settings.host, (int)settings.maxConcurrentEvaluations, settings.textureMemory));
    }

    CShadeServices::~CShadeServices() = default;

    void CShadeServices::sizeForThreads(int threads) {
        std::lock_guard<std::mutex> lock(dsoLock_);
        shadeops_->beginFrame(threads);
    }

    int CShadeServices::maxGridSize() const {
        return (int)settings_.maxGridSize;
    }

    int CShadeServices::numGlobalVariables() const {
        return CDeclarations::numGlobals();
    }

    CVariable *CShadeServices::globalVariable(int i) const {
        return CDeclarations::global(i);
    }

    float CShadeServices::shutterOpen() const {
        return settings_.preview.shutterOpen;
    }

    float CShadeServices::shutterClose() const {
        return settings_.preview.shutterClose;
    }

    float CShadeServices::invShutterTime() const {
        const float length = settings_.preview.shutterClose - settings_.preview.shutterOpen;
        return length > 0.0f ? 1.0f / length : 1.0f;
    }

    float CShadeServices::dxdPixel() const {
        return settings_.preview.dxdPixel;
    }

    float CShadeServices::imagePlane() const {
        return settings_.preview.imagePlane;
    }

    int CShadeServices::projection() const {
        // OPTIONS_PROJECTION_PERSPECTIVE is 0 and OPTIONS_PROJECTION_ORTHOGRAPHIC 1 (rendererServices.h)
        return settings_.preview.perspective != 0 ? 0 : 1;
    }

    float CShadeServices::clipMin() const {
        return settings_.preview.clipNear;
    }

    float CShadeServices::clipMax() const {
        return settings_.preview.clipFar;
    }

    const float *CShadeServices::worldBmin() const {
        return settings_.preview.worldBmin;
    }

    const float *CShadeServices::worldBmax() const {
        return settings_.preview.worldBmax;
    }

    int CShadeServices::getGlobalID(const char *name) {
        std::lock_guard<std::mutex> lock(idLock_);
        auto it = globalIds_.find(name);
        if (it == globalIds_.end())
            it = globalIds_.emplace(name, (int)globalIds_.size() + 1).first;
        return it->second;
    }

    RtFilterFunc CShadeServices::getFilter(const char *name) const {
        if (strcmp(name, "box") == 0)
            return RiBoxFilter;
        if (strcmp(name, "triangle") == 0)
            return RiTriangleFilter;
        if (strcmp(name, "catmull-rom") == 0)
            return RiCatmullRomFilter;
        if (strcmp(name, "mitchell") == 0)
            return RiMitchellFilter;
        return RiGaussianFilter;
    }

    RtStepFilterFunc CShadeServices::getStepFilter(const char *name) const {
        if (strcmp(name, "box") == 0)
            return RiBoxStepFilter;
        if (strcmp(name, "triangle") == 0)
            return RiTriangleStepFilter;
        if (strcmp(name, "catmull-rom") == 0)
            return RiCatmullRomStepFilter;
        if (strcmp(name, "mitchell") == 0)
            return RiMitchellStepFilter;
        return RiGaussianStepFilter;
    }

    CVariable *CShadeServices::retrieveVariable(const char *name) const {
        return CDeclarations::find(name);
    }

    CDSO *CShadeServices::getDSO(const char *name, const char *prototype) {
        if (name == nullptr || prototype == nullptr)
            return nullptr;
        std::vector<const char *> directories;
        for (const std::string &d : shadeopDirectories_)
            directories.push_back(d.c_str());
        const SShadeopSearchPath path = {directories.data(), (int)directories.size()};
        std::lock_guard<std::mutex> lock(dsoLock_);
        CShadeopOperand *operand = shadeops_->acquire(path, name, prototype);
        if (operand == nullptr)
            return nullptr;
        CDSO *dso = (CDSO *)shadeopOperandHostObject(operand);
        if (dso == nullptr) {
            dso = new CDSO{operand, strdup(name), strdup(prototype)};
            setShadeopOperandHostObject(operand, dso, [](void *object) {
                CDSO *released = (CDSO *)object;
                free(released->name);
                free(released->prototype);
                delete released;
            });
        }
        return dso;
    }

    openrender::shading::MatrixAnswer CShadeServices::getMatrix(const openrender::shading::MatrixRequest &request) const {
        using namespace openrender::shading;
        MatrixAnswer answer;
        if (request.name == nullptr) {
            answer.status = EQueryStatus::NotFound;
            return answer;
        }
        // the object system is the batch's: its objectToCamera, the identity when the batch gave none (never "no object")
        if (strcmp(request.name, "object") == 0) {
            answer.kind = COORDINATE_OBJECT;
            answer.status = EQueryStatus::Found;
            const SEvaluationMatrices *m = t_matrices;
            if (m == nullptr || !m->hasObject) {
                answer.from = kIdentity;
                answer.to = kIdentity;
                return answer;
            }
            answer.from = m->object;
            answer.to = m->objectInverse;
            if (m->hasObject1) {
                answer.from1 = m->object1;
                answer.to1 = m->object1Inverse;
            }
            return answer;
        }
        const SSpace *space = nullptr;
        for (const SSpace &s : kSpaces)
            if (strcmp(s.name, request.name) == 0) {
                space = &s;
                break;
            }
        if (space == nullptr)
            return hostMatrix(request.name);
        const bool bind = request.phase == EMatrixPhase::Bind;
        const float *from = kIdentity, *to = kIdentity;
        const CXform *moving = nullptr;
        switch (space->kind) {
            case COORDINATE_SHADER:
                if (request.shader) {
                    moving = static_cast<const CShaderInstance *>(request.shader.ptr)->xform;
                    from = moving->from;
                    to = moving->to;
                }
                break;
            case COORDINATE_LIGHT:
                if (request.light) {
                    moving = static_cast<const CShaderInstance *>(request.light.ptr)->xform;
                    from = moving->from;
                    to = moving->to;
                }
                break;
            case COORDINATE_CURRENT:
                if (bind && request.shader) { // the transform the instance was bound with
                    moving = static_cast<const CShaderInstance *>(request.shader.ptr)->xform;
                    from = moving->from;
                    to = moving->to;
                }
                break;
            case COORDINATE_WORLD:
                if (t_matrices != nullptr) {
                    from = t_matrices->world;
                    to = t_matrices->worldInverse;
                }
                break;
            default: // camera, screen, raster, NDC and the colour spaces
                break;
        }
        answer.status = EQueryStatus::Found;
        answer.kind = space->kind;
        answer.from = from;
        answer.to = to;
        if (moving != nullptr && moving->next != nullptr) {
            answer.from1 = moving->next->from;
            answer.to1 = moving->next->to;
        }
        return answer;
    }

    // The named systems the library does not answer itself are the host's (c-api.md rule 6): at shade time and at bind time alike
    openrender::shading::MatrixAnswer CShadeServices::hostMatrix(const char *name) const {
        using namespace openrender::shading;
        MatrixAnswer answer;
        const OrRslsHostServices &host = settings_.host;
        if (host.getMatrix == nullptr) {
            answer.status = EQueryStatus::Unavailable; // the engine's one warning per kind, and the identity
            return answer;
        }
        OrRslsMatrixAnswer given;
        std::memset(&given, 0, sizeof(given));
        given.structSize = sizeof(given);
        given.status = OR_RSLS_NOT_FOUND;
        try {
            CHostCallbackGuard guard;
            host.getMatrix(host.user, name, &given);
        }
        catch (...) {
            CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_SERVICE, std::string("the host's getMatrix threw an exception for \"") + name + "\"; answered as unavailable");
            answer.status = EQueryStatus::Unavailable;
            return answer;
        }
        if (given.status == OR_RSLS_UNAVAILABLE) {
            answer.status = EQueryStatus::Unavailable;
            return answer;
        }
        if (given.status != OR_RSLS_FOUND) {
            answer.status = EQueryStatus::NotFound;
            return answer;
        }
        SHostMatrix &store = t_hostMatrices[name];
        std::memcpy(store.from, given.from, sizeof(store.from));
        std::memcpy(store.to, given.to, sizeof(store.to));
        answer.status = EQueryStatus::Found;
        answer.kind = COORDINATE_CUSTOM;
        answer.from = store.from;
        answer.to = store.to;
        if (given.hasShutterClose != 0) {
            std::memcpy(store.from1, given.from1, sizeof(store.from1));
            std::memcpy(store.to1, given.to1, sizeof(store.to1));
            answer.from1 = store.from1;
            answer.to1 = store.to1;
        }
        return answer;
    }

    // attribute(), option(), rendererinfo(): the host's getAttribute, one request per call (spec 026)
    void CShadeServices::getAttribute(const openrender::shading::AttributeRequest &request, openrender::shading::AttributeValue &answer) const {
        using namespace openrender::shading;
        answer.status = EQueryStatus::Unavailable;
        const OrRslsHostServices &host = settings_.host;
        if (host.getAttribute == nullptr || request.name == nullptr)
            return;
        OrRslsValue given;
        std::memset(&given, 0, sizeof(given));
        given.structSize = sizeof(given);
        given.status = OR_RSLS_NOT_FOUND;
        try {
            CHostCallbackGuard guard;
            host.getAttribute(host.user, static_cast<OrRslsScope>(request.scope), request.name, static_cast<OrRslsValueType>(request.expected), &given);
        }
        catch (...) {
            CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_SERVICE, std::string("the host's getAttribute threw an exception for \"") + request.name + "\"; answered as unavailable");
            answer.status = EQueryStatus::Unavailable;
            return;
        }
        switch (given.status) {
            case OR_RSLS_UNAVAILABLE:
                answer.status = EQueryStatus::Unavailable;
                return;
            case OR_RSLS_TYPE_MISMATCH:
                answer.status = EQueryStatus::TypeMismatch;
                return;
            case OR_RSLS_FOUND:
                break;
            default:
                answer.status = EQueryStatus::NotFound;
                return;
        }
        const bool isString = given.type == OR_RSLS_VALUE_STRING;
        const int count = given.count > (uint32_t)INT_MAX ? INT_MAX : (int)given.count;
        if (count < 1 || (isString ? given.strings == nullptr || given.strings[0] == nullptr : given.floats == nullptr)) {
            answer.status = EQueryStatus::NotFound; // "found" with nothing in it is not an answer
            return;
        }
        answer.type = isString ? TYPE_STRING : TYPE_FLOAT;
        answer.count = count;
        if (copyIsUnsafe(isString, count, request.expected)) {
            answer.status = EQueryStatus::TypeMismatch; // the destination stays untouched, nothing was copied
            return;
        }
        // At most 16 floats or one string pointer are kept, in the answer's own storage; the strings stay the host's, valid until the evaluation returns
        if (isString) {
            const char *first = given.strings[0];
            std::memcpy(answer.inlineValue, &first, sizeof(first));
        }
        else {
            std::memcpy(answer.inlineValue, given.floats, sizeof(float) * (size_t)count);
        }
        answer.data = answer.inlineValue;
        answer.status = EQueryStatus::Found;
    }

    // surface(), displacement(), atmosphere(), incident(), opposite(), lightsource(): the instances of the evaluation answer (spec 026, FR-006)
    openrender::shading::MessageAnswer CShadeServices::getMessage(const openrender::shading::MessageRequest &request) const {
        using namespace openrender::shading;
        MessageAnswer answer;
        answer.status = EQueryStatus::NotFound;
        CShaderInstance *instance = selectMessageInstance(request.source, request.light);
        if (instance == nullptr)
            return answer;
        EVariableType type = TYPE_FLOAT;
        int numFloats = 0;
        const bool shaped = instance->getParameterShape(request.name, type, numFloats);
        if (shaped) {
            if (request.destBytes != 0) {
                const size_t bytes = (type == TYPE_STRING) ? (size_t)numFloats * sizeof(char *) : (size_t)numFloats * sizeof(float);
                if (bytes != request.destBytes) {
                    answer.status = EQueryStatus::TypeMismatch;
                    return answer;
                }
            }
            bool unsafe = false;
            const bool storedIsString = type == TYPE_STRING;
            if (request.source == MessageSource::Light && request.destBytes != 0) {
                // lightsource() into an array (GitHub #505): the size matched above, so the class decides, as for the other sources
                unsafe = (request.expected == QueryType::String) ? !storedIsString : storedIsString;
            }
            else if (request.source == MessageSource::Light) {
                // lightsource(): RISpec 3.2 section 15.8, the parameter must have the destination's type (GitHub #115); a color, point, vector or normal is 3
                // floats, a matrix 16, a float 1
                switch (request.expected) {
                    case QueryType::String:
                        unsafe = !storedIsString;
                        break;
                    case QueryType::Triple:
                        unsafe = storedIsString || numFloats != 3;
                        break;
                    case QueryType::Matrix:
                        unsafe = storedIsString || numFloats != 16;
                        break;
                    case QueryType::Float:
                    default:
                        unsafe = storedIsString || numFloats != 1;
                        break;
                }
            }
            else {
                switch (request.expected) {
                    case QueryType::String:
                        unsafe = !storedIsString;
                        break;
                    case QueryType::Triple:
                        unsafe = storedIsString || numFloats > 3;
                        break;
                    case QueryType::Matrix:
                        unsafe = storedIsString || numFloats > 16;
                        break;
                    case QueryType::Float:
                    default:
                        unsafe = storedIsString;
                        break;
                }
            }
            if (unsafe) {
                answer.status = EQueryStatus::TypeMismatch;
                return answer;
            }
        }
        CVariable *variable = nullptr;
        int globalIndex = -1;
        if (instance->getParameter(request.name, request.dest, request.wantVariable ? &variable : nullptr, request.wantVariable ? &globalIndex : nullptr) != FALSE) {
            answer.status = EQueryStatus::Found;
            answer.variable = variable;
            answer.globalIndex = request.wantVariable ? globalIndex : -1;
        }
        return answer;
    }

    openrender::shading::ShaderNameAnswer CShadeServices::getShaderName(const openrender::shading::ShaderNameRequest &request) const {
        using namespace openrender::shading;
        ShaderNameAnswer answer;
        answer.status = EQueryStatus::NotFound;
        CShaderInstance *instance = selectMessageInstance(request.source, request.light);
        if (instance == nullptr)
            return answer;
        answer.status = EQueryStatus::Found;
        answer.name = instance->getName();
        return answer;
    }

} // namespace openrender::rsls::detail
