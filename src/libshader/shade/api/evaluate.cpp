/**
 * Project: openRender
 *
 * File: api/evaluate.cpp
 *
 * Description:
 *   orRslsEvaluate (spec 052, tasks T105; research R9; data-model.md "Evaluation"): validates the call before the engine sees any of it, takes one
 *   of the session's shading contexts (a caller beyond maxConcurrentEvaluations waits), writes what the producer writes (u, v, time, the sample
 *   keys, and I, du, dv when the batch gives them), runs the engine's shade(ShaderGlobals, IPointSource) as a hider does for a camera batch, and
 *   copies Ci and Oi (a surface) or the displaced P and N (a displacement) into the caller's arrays.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstring>
#include <memory>
#include <new>

#include "adapter/batchSource.h"
#include "api/objects.h"
#include "common/algebra.h"
#include "common/memory.h"
#include "common/rendererc.h"
#include "common/sampling.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderGlobals.h"
#include "libshader/shading/shaderRefs.h"
#include "libshader/shading/shading.h"
#include "ri/state/attributes.h"

namespace openrender::rsls::internal {

    namespace {

        // One of the session's shading contexts for the length of an evaluation. A caller beyond the limit waits for one to come back.
        class CSlot {
            public:
                CSlot(OrRslsSession *session, SEngine &engine) : engine_(engine) {
                    std::unique_lock<std::mutex> lock(engine.lock);
                    for (;;) {
                        for (size_t k = 0; k < engine.slots.size(); ++k)
                            if (!engine.slots[k].busy) {
                                engine.slots[k].busy = true;
                                index_ = (int)k;
                                break;
                            }
                        if (index_ >= 0)
                            break;
                        if (engine.slots.size() < session->settings.maxConcurrentEvaluations) {
                            index_ = (int)engine.slots.size();
                            engine.slots.emplace_back();
                            engine.slots.back().busy = true;
                            break;
                        }
                        engine.freed.wait(lock);
                    }
                    if (!engine.slots[index_].context) {
                        // made here, under this thread's services: the state it allocates is sized by them
                        lock.unlock();
                        try {
                            std::unique_ptr<CShadingContext> context(new CShadingContext(index_));
                            context->updateState();
                            lock.lock();
                            engine.slots[index_].context = std::move(context);
                        }
                        catch (...) {
                            lock.lock();
                            engine.slots[index_].busy = false;
                            engine.freed.notify_one();
                            throw;
                        }
                    }
                    context_ = engine.slots[index_].context.get();
                    // before it runs anything, the context forgets what it keyed by the address of an instance that has been freed since: the retired
                    // addresses it has not seen, or everything when the list was cleared while it was behind (SEngine::retired, kMaxRetiredAddresses)
                    std::vector<const void *> fresh;
                    bool forgetAll = false;
                    if (!lock.owns_lock())
                        lock.lock();
                    SSlot &slot = engine.slots[index_];
                    forgetAll = slot.forgetAll;
                    slot.forgetAll = false;
                    if (slot.retiredSeen < engine.retired.size()) {
                        fresh.assign(engine.retired.begin() + (std::ptrdiff_t)slot.retiredSeen, engine.retired.end());
                        slot.retiredSeen = engine.retired.size();
                    }
                    // every context has forgotten the list: it starts again (a context made later has nothing to forget)
                    bool all = true;
                    for (const SSlot &other : engine.slots)
                        if (other.context && other.retiredSeen != engine.retired.size())
                            all = false;
                    if (all) {
                        engine.retired.clear();
                        for (SSlot &other : engine.slots)
                            other.retiredSeen = 0;
                    }
                    lock.unlock();
                    if (forgetAll)
                        context_->forgetAllShaderInstances();
                    else if (!fresh.empty())
                        context_->forgetShaderInstances(fresh.data(), fresh.size());
                }
                ~CSlot() {
                    std::lock_guard<std::mutex> lock(engine_.lock);
                    engine_.slots[index_].busy = false;
                    engine_.freed.notify_one();
                }
                CSlot(const CSlot &) = delete;
                CSlot &operator=(const CSlot &) = delete;
                CShadingContext *context() const { return context_; }

            private:
                SEngine &engine_;
                int index_ = -1;
                CShadingContext *context_ = nullptr;
        };

        OrStatus refuse(CCallScope &scope, OrStatus status, const std::string &message) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_EVALUATE, "orRslsEvaluate: " + message);
            return status;
        }

        bool allZero(const float *m, int n) {
            for (int i = 0; i < n; ++i)
                if (m[i] != 0.0f)
                    return false;
            return true;
        }

        // The caller's matrices, copied with their inverses; false when one is singular
        bool setMatrix(const float *m, float *from, float *to) {
            std::memcpy(from, m, sizeof(float) * 16);
            return invertm(to, from) == 0;
        }

    } // namespace

} // namespace openrender::rsls::internal

extern "C" {

OR_RSLS_API OrStatus orRslsEvaluate(OrRslsSession *s, const OrRslsEvaluation *whatIn, const OrRslsBatch *batchIn, OrRslsOutputs *outputsIn, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    using namespace openrender::rsls::detail;
    using namespace openrender::shading;
    if (result != nullptr)
        *result = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsEvaluate"))
            return OR_STATUS_ERROR;
        if (!isSession(s) || s->closed.load())
            return OR_STATUS_BAD_ARGUMENT;
        CCallScope scope(s, result, "");

        // ---- the structs: only what the caller's structSize covers ----
        OrRslsEvaluation what;
        OrRslsBatch batch;
        OrRslsOutputs outputs;
        uint32_t whatBytes = 0, batchBytes = 0, outputBytes = 0;
        if (!readStruct(whatIn, what, whatBytes) || !readStruct(batchIn, batch, batchBytes) || !readStruct(outputsIn, outputs, outputBytes))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the evaluation, the batch and the outputs must each be given, with a structSize that holds structSize itself");

        // ---- what is evaluated ----
        if (what.light != nullptr)
            return refuse(scope, OR_STATUS_UNSUPPORTED, "evaluating a light is not available in this version of the library");
        if (what.scene != nullptr)
            return refuse(scope, OR_STATUS_UNSUPPORTED, "a scene of lights is not available in this version of the library");
        if (what.surface == nullptr && what.displacement == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "neither a surface nor a displacement instance is given");
        OrRslsInstance *surface = what.surface, *displacement = what.displacement;
        if (surface != nullptr && (!isInstance(surface) || surface->shader->session != s || surface->role != OR_RSLS_ROLE_SURFACE))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the surface is not a surface instance of this session");
        if (displacement != nullptr && (!isInstance(displacement) || displacement->shader->session != s || displacement->role != OR_RSLS_ROLE_DISPLACEMENT))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the displacement is not a displacement instance of this session");

        // ---- the batch ----
        SBatchView view;
        std::string why;
        if (!validateBatch(batch, s->settings.maxGridSize, view, why))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, why);

        // ---- the outputs ----
        if (outputs.numExtra != 0 || outputs.extra != nullptr)
            return refuse(scope, OR_STATUS_UNSUPPORTED, "named output parameters are not read in this version of the library");
        if (outputs.L != nullptr || outputs.Cl != nullptr || outputs.Ol != nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "L, Cl and Ol are the outputs of a light evaluation");
        const bool wantsSurface = surface != nullptr && (outputs.Ci != nullptr || outputs.Oi != nullptr);
        const bool wantsDisplaced = outputs.P != nullptr || outputs.N != nullptr;
        if ((surface != nullptr && !wantsSurface && !wantsDisplaced) || (surface == nullptr && !wantsDisplaced))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "no output is asked for: give Ci and Oi for a surface, P and N for a displacement");
        if ((outputs.Ci != nullptr || outputs.Oi != nullptr) && surface == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "Ci and Oi are the outputs of a surface, and no surface instance is given");
        if (wantsDisplaced && displacement == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "P and N are the outputs of a displacement, and no displacement instance is given");

        // ---- the instances are this evaluation's alone ----
        struct SHold {
                OrRslsInstance *in = nullptr;
                ~SHold() {
                    if (in != nullptr)
                        in->inUse.store(false);
                }
        } holdSurface, holdDisplacement;
        if (surface != nullptr) {
            if (surface->inUse.exchange(true))
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the surface instance is in use by another evaluation");
            holdSurface.in = surface;
        }
        if (displacement != nullptr) {
            if (displacement->inUse.exchange(true))
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the displacement instance is in use by another evaluation");
            holdDisplacement.in = displacement;
        }

        // ---- the matrices of this evaluation ----
        SEvaluationMatrices matrices{}; // value-initialised: every matrix zero
        if (!allZero(batch.objectToCamera, 16)) {
            if (!setMatrix(batch.objectToCamera, matrices.object, matrices.objectInverse))
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "OrRslsBatch.objectToCamera is a singular matrix");
            matrices.hasObject = true;
            if (batch.objectToCamera1 != nullptr) {
                if (!setMatrix(batch.objectToCamera1, matrices.object1, matrices.object1Inverse))
                    return refuse(scope, OR_STATUS_BAD_ARGUMENT, "OrRslsBatch.objectToCamera1 is a singular matrix");
                matrices.hasObject1 = true;
            }
        }
        if (allZero(batch.worldToCamera, 16)) {
            identitym(matrices.world);
            identitym(matrices.worldInverse);
        }
        else if (!setMatrix(batch.worldToCamera, matrices.world, matrices.worldInverse))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "OrRslsBatch.worldToCamera is a singular matrix");

        // ---- the run ----
        SEngine &engine = engineOf(s);
        CServicesGuard services(s);
        CSlot slot(s, engine);
        CShadingContext &ctx = *slot.context();
        CShadingState *ss = ctx.currentShadingState;
        if (ss == nullptr)
            return refuse(scope, OR_STATUS_ERROR, "the shading state could not be made (see the records of the engine)");
        CEvaluationScope evaluation(&matrices);

        // the attributes of the call: the displacement, then the surface, bound as a primitive carries them
        struct SAttributes {
                CAttributes *a;
                SAttributes() : a(new CAttributes()) { a->attach(); }
                ~SAttributes() { a->detach(); }
        } attributes;
        if (surface != nullptr)
            attributes.a->bindSurface(ShaderGroupRef::retain(surface->instance));
        if (displacement != nullptr)
            attributes.a->bindDisplacement(ShaderGroupRef::retain(displacement->instance));
        matrices.attributes = attributes.a; // what surface(), displacement() and shadername() read

        CBatchSource source(attributes.a, view);
        const int n = (int)view.numPoints;
        for (int i = 0; i < n; ++i) {
            const uint32_t k = (uint32_t)i;
            ss->varying[VARIABLE_U][i] = source.resolvedU(k);
            ss->varying[VARIABLE_V][i] = source.resolvedV(k);
            // a point set has no du and dv of its own; a grid's are the engine's unless the batch gives them (providedParameters)
            if (view.du.present())
                ss->varying[VARIABLE_DU][i] = *view.du.at(k);
            else if (!view.grid)
                ss->varying[VARIABLE_DU][i] = 0.0f;
            if (view.dv.present())
                ss->varying[VARIABLE_DV][i] = *view.dv.at(k);
            else if (!view.grid)
                ss->varying[VARIABLE_DV][i] = 0.0f;
            ss->varying[VARIABLE_TIME][i] = view.time.present() ? *view.time.at(k) : 0.0f;
            if (view.I.present())
                std::memcpy(ss->varying[VARIABLE_I] + 3 * i, view.I.at(k), 3 * sizeof(float));
            // the sample identities (research R12): the caller's, else mix(seed, batchId, point index)
            openrender::sampling::SampleKey key;
            std::memset(&key, 0, sizeof(key));
            key.full = key.path = view.keys != nullptr ? view.keys[(size_t)k * view.keyStride] : openrender::sampling::detail::mix(view.seed, view.batchId, (uint64_t)k);
            key.pixelSampleIndex = -1; // a key of the cell kind, as the batch key is: the engine draws from `full`, not from a ray's `path`
            key.kind = static_cast<uint8_t>(openrender::sampling::SampleKind::Cell);
            ss->pointKeys[i] = key;
        }
        ss->batchKey = openrender::sampling::detail::mix(view.seed, view.batchId);
        ss->pointKeysFromRays = TRUE;

        ShaderGlobals g;
        g.numPoints = n;
        g.shape = view.grid ? BatchShape::Grid : BatchShape::PointSet;
        g.gridU = (int)view.gridU;
        g.gridV = (int)view.gridV;
        g.rayType = RayType::Camera;
        g.hitMode = HitMode::Shade;
        g.pass = surface == nullptr ? ShadingPass::DisplaceOnly : ShadingPass::Full;
        g.shutterOpen = s->settings.preview.shutterOpen;
        g.dtime = s->settings.preview.shutterClose - s->settings.preview.shutterOpen;
        ctx.shade(g, source);
        ss->pointKeysFromRays = FALSE;

        if (outputs.Ci != nullptr)
            std::memcpy(outputs.Ci, ss->varying[VARIABLE_CI], 3 * (size_t)n * sizeof(float));
        if (outputs.Oi != nullptr)
            std::memcpy(outputs.Oi, ss->varying[VARIABLE_OI], 3 * (size_t)n * sizeof(float));
        if (outputs.P != nullptr)
            std::memcpy(outputs.P, ss->varying[VARIABLE_P], 3 * (size_t)n * sizeof(float));
        if (outputs.N != nullptr)
            std::memcpy(outputs.N, ss->varying[VARIABLE_N], 3 * (size_t)n * sizeof(float));
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

} // extern "C"
