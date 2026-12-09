/**
 * Project: openRender
 *
 * File: shaderBind.cpp
 *
 * Description:
 *   What a shader instance needs at bind time from the renderer, asked through the services (spec 033, FR-009, GitHub #134):
 *   the named coordinate systems of its parameter defaults (bindCoordinateSystem), and the dispatch to the init of its format
 *   (initialiseInstance). The core no longer holds the init; since Phase 5 the shading system's bind() runs the backend's init itself,
 *   and initialiseInstance() stays as the one-line entry the approved ShadingSystem_BindUnknownSpace test calls.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <atomic>

#include "common/algebra.h"
#include "common/diagnostics.h"
#include "rendererServices.h"
#include "serviceLookup.h"
#include "serviceTypes.h"
#include "shader.h"
#include "shaderBackend.h"
#include "shading.h" // CShadingContext::defaultServices(), shaderHandle()
#include "spaceCursor.h"

namespace libshader {

    namespace {
        // GitHub #285: this thread's bind-time lookups (see BindTimeScope)
        thread_local float t_bindTime = 0.0f;
        thread_local bool t_sawMoving = false;
        // The blends the lookups of one init run hand out: a ring, since the matrices are used by the instruction that asked for them
        constexpr int kBindCursors = 8;
        thread_local CSpaceCursor t_bindCursors[kBindCursors];
        thread_local int t_nextBindCursor = 0;
    } // namespace

    BindTimeScope::BindTimeScope(float time) : savedTime(t_bindTime), savedSaw(t_sawMoving) {
        t_bindTime = time;
        t_sawMoving = false;
    }
    BindTimeScope::~BindTimeScope() {
        t_bindTime = savedTime;
        t_sawMoving = savedSaw;
    }
    bool BindTimeScope::sawMovingSystem() const { return t_sawMoving; }

    int bindCoordinateSystem(const char *name, const CShaderInstance *instance, const float *&from, const float *&to, ECoordinateSystem &kind) {
        using namespace openrender::shading;

        // The answer for a name nobody knows, and the default while the question is open
        from = identityMatrix;
        to = identityMatrix;
        kind = COORDINATE_CUSTOM;

        // One "service unavailable" warning per process for this kind of lookup (the pattern of serviceLookup.cpp)
        static std::atomic<bool> s_warnedUnavailable{false};

        CRendererServices *svc = CShadingContext::defaultServices();
        MatrixAnswer answer;
        CSpaceCursor &cursor = t_bindCursors[t_nextBindCursor % kBindCursors];
        if (svc != nullptr) {
            MatrixRequest request{name, ObjectHandle{}, CShadingContext::shaderHandle(instance), ShaderHandle{}, 0.0f};
            request.phase = EMatrixPhase::Bind;
            request.scratch = cursor.keyScratch; // the key the renderer synthesizes for a system that moves with the camera (2.8.0)
            answer = svc->getMatrix(request);
        }

        if ((svc == nullptr || answer.status == EQueryStatus::Unavailable) && !s_warnedUnavailable.exchange(true))
            warning(CODE_NOTSTARTED, "renderer services do not provide coordinate systems: getMatrix() lookup of \"%s\" returns not found\n", name);

        if (answer.status != EQueryStatus::Found || answer.from == nullptr || answer.to == nullptr)
            return FALSE; // NotFound (and Unavailable, NoObject): the identity, silently (P-Q2)

        from = answer.from;
        to = answer.to;
        kind = answer.kind;

        if (answer.from1 != nullptr && answer.to1 != nullptr) {
            t_sawMoving = true;
            if (t_bindTime != 0.0f) { // a re-run for points at a time inside the shutter: the two keys, blended (GitHub #285)
                t_nextBindCursor = (t_nextBindCursor + 1) % kBindCursors;
                cursor.reset();
                cursor.from0 = answer.from;
                cursor.to0 = answer.to;
                cursor.from1 = answer.from1;
                cursor.to1 = answer.to1;
                cursor.fraction = &t_bindTime;
                cursor.moving = true;
                from = cursor.from(0);
                to = cursor.to(0);
            }
        }
        return TRUE;
    }

    void initialiseInstance(CProgrammableShaderInstance &instance) {
        instance.parent->backend->initialise(instance);
    }

} // namespace libshader
