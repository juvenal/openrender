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

#include <cstdlib>
#include <cstring>

#include "api/internal.h"
#include "common/algebra.h"
#include "common/riVocabulary.h"
#include "declarations.h"
#include "libshader/shading/dsoHandle.h"
#include "libshader/shading/shader.h"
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
        const SSpace kSpaces[] = {{"current", COORDINATE_CURRENT}, {"world", COORDINATE_WORLD}, {"shader", COORDINATE_SHADER}, {"camera", COORDINATE_CAMERA}, {"screen", COORDINATE_SCREEN}, {"raster", COORDINATE_RASTER}, {"NDC", COORDINATE_NDC}, {"light", COORDINATE_LIGHT}, {"rgb", COLOR_RGB}, {"hsv", COLOR_HSV}, {"hsl", COLOR_HSL}, {"xyz", COLOR_XYZ}, {"CIE", COLOR_CIE}, {"yiq", COLOR_YIQ}, {"xyY", COLOR_XYY}};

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
        if (space == nullptr) {
            answer.status = EQueryStatus::NotFound;
            return answer;
        }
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

} // namespace openrender::rsls::detail
