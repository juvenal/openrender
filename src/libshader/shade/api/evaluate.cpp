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
                    // a failure after the slot is taken (an allocation below) gives it back: the destructor of a constructor that throws does not run
                    struct SGiveBack {
                            SEngine &engine;
                            std::unique_lock<std::mutex> &lock;
                            int index;
                            bool armed = true;
                            ~SGiveBack() {
                                if (!armed)
                                    return;
                                if (!lock.owns_lock())
                                    lock.lock();
                                engine.slots[(size_t)index].busy = false;
                                engine.freed.notify_one();
                            }
                    } giveBack{engine, lock, index_};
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
                    giveBack.armed = false;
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

        // A named output that passed the checks
        struct SNamedOutput {
                std::string name;
                float *dest;
                uint32_t channels;
        };

        // The values of a parameter of an instance bound as the surface, per point, from the shading state's locals (a uniform one is repeated for every point);
        // false when the instance has no such parameter (or not with that many floats). The locals are read AFTER shade() has returned, which has rewound the
        // thread's shaderStateMemory: they are still intact only because nothing allocates from that memory between the end of shade() and these reads (this
        // function, the other reads of an evaluation and the memcpy of the outputs allocate nothing from it), and the slot stays ours until the call returns, so
        // no other evaluation can reuse the context. A new allocation from the context between the two would overwrite them: keep these reads straight after shade()
        bool readParameter(CShaderInstance *instance, CShadingState *ss, const std::string &name, int n, float *dest, uint32_t channels) {
            CVariable *cv = nullptr;
            int global = -1;
            float scratch[64];
            if (instance->getParameter(name.c_str(), scratch, &cv, &global) == FALSE || cv == nullptr || (uint32_t)cv->numFloats != channels)
                return false;
            const float *src = ss->locals[ACCESSOR_SURFACE][cv->entry];
            const bool perPoint = cv->container != CONTAINER_UNIFORM && cv->container != CONTAINER_CONSTANT;
            for (int i = 0; i < n; ++i)
                for (uint32_t c = 0; c < channels; ++c)
                    dest[(size_t)i * channels + c] = perPoint ? src[(size_t)i * channels + c] : src[c];
            return true;
        }

        // Holds the evaluation over the lights it uses: while it lives no change of a light is made (SLightShare::uses), and each light stays alive
        class CLightUse {
            public:
                CLightUse() = default;
                ~CLightUse() {
                    for (const std::shared_ptr<SLightShare> &l : lights_) {
                        std::lock_guard<std::mutex> lock(l->m);
                        --l->uses;
                    }
                }
                void add(const std::shared_ptr<SLightShare> &l) {
                    std::lock_guard<std::mutex> lock(l->m);
                    ++l->uses;
                    lights_.push_back(l);
                }
                const std::vector<std::shared_ptr<SLightShare>> &lights() const { return lights_; }
                CLightUse(const CLightUse &) = delete;
                CLightUse &operator=(const CLightUse &) = delete;

            private:
                std::vector<std::shared_ptr<SLightShare>> lights_;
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

OR_RSLS_API OrStatus orRslsEvaluate(OrRslsSession *sessionHandle, const OrRslsEvaluation *whatIn, const OrRslsBatch *batchIn, OrRslsOutputs *outputsIn, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    using namespace openrender::rsls::detail;
    using namespace openrender::shading;
    if (result != nullptr)
        *result = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsEvaluate"))
            return OR_STATUS_ERROR;
        OrRslsSession *s = resolve(sessionHandle);
        if (s == nullptr)
            return refuseHandle(result, "orRslsEvaluate", "the session is not a live session handle (destroyed, or never one)");
        if (s->closed.load())
            return refuseHandle(result, "orRslsEvaluate", "the session is destroyed");
        CCallScope scope(s, result, "");

        // ---- the structs: only what the caller's structSize covers ----
        OrRslsEvaluation what;
        OrRslsBatch batch;
        OrRslsOutputs outputs;
        uint32_t whatBytes = 0, batchBytes = 0, outputBytes = 0;
        if (!readStruct(whatIn, what, whatBytes) || !readStruct(batchIn, batch, batchBytes) || !readStruct(outputsIn, outputs, outputBytes))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the evaluation, the batch and the outputs must each be given, with a structSize that holds structSize itself");

        // ---- what is evaluated ----
        // the handles the caller gave, turned into objects; one that is not a live handle of its kind is refused like one of another session
        if (what.surface == nullptr && what.displacement == nullptr && what.light == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "neither a surface, a displacement nor a light instance is given");
        OrRslsInstance *surface = resolve(what.surface), *displacement = resolve(what.displacement), *light = resolve(what.light);
        OrRslsScene *scene = resolve(what.scene);
        if (what.surface != nullptr && (surface == nullptr || surface->shader->session != s || surface->role != OR_RSLS_ROLE_SURFACE))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the surface is not a surface instance of this session");
        if (what.displacement != nullptr && (displacement == nullptr || displacement->shader->session != s || displacement->role != OR_RSLS_ROLE_DISPLACEMENT))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the displacement is not a displacement instance of this session");
        if (what.light != nullptr) {
            if (light == nullptr || light->shader->session != s || light->role != OR_RSLS_ROLE_LIGHT || !light->share)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the light is not a light instance of this session");
            if (surface != nullptr || displacement != nullptr)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "a light is evaluated alone: it is exclusive with a surface and a displacement");
            if (scene != nullptr)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, "a light is evaluated alone: it takes no scene");
        }
        if (what.scene != nullptr && (scene == nullptr || scene->session != s))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "the scene is not a scene of this session");

        // ---- the batch ----
        SBatchView view;
        std::string why;
        if (!validateBatch(batch, s->settings.maxGridSize, view, why))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, why);

        // ---- the outputs ----
        if (outputs.numExtra != 0 && outputs.extra == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "numExtra is " + std::to_string(outputs.numExtra) + " and extra is NULL");
        const bool wantsLight = outputs.L != nullptr || outputs.Cl != nullptr || outputs.Ol != nullptr;
        if (wantsLight && light == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "L, Cl and Ol are the outputs of a light evaluation, and no light instance is given");
        const bool wantsSurface = surface != nullptr && (outputs.Ci != nullptr || outputs.Oi != nullptr);
        const bool wantsDisplaced = outputs.P != nullptr || outputs.N != nullptr;
        if (light != nullptr && !wantsLight)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "no output is asked for: give L, Cl and Ol for a light");
        if (light == nullptr && ((surface != nullptr && !wantsSurface && !wantsDisplaced) || (surface == nullptr && !wantsDisplaced)))
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "no output is asked for: give Ci and Oi for a surface, P and N for a displacement");
        if ((outputs.Ci != nullptr || outputs.Oi != nullptr) && surface == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "Ci and Oi are the outputs of a surface, and no surface instance is given");
        if (wantsDisplaced && displacement == nullptr)
            return refuse(scope, OR_STATUS_BAD_ARGUMENT, "P and N are the outputs of a displacement, and no displacement instance is given");

        // the named outputs: output parameters of the surface, each checked before anything is run or written (a refused set writes nothing)
        std::vector<SNamedOutput> named;
        for (size_t k = 0; k < outputs.numExtra; ++k) {
            const OrRslsOutput &o = outputs.extra[k];
            const std::string label = "extra[" + std::to_string(k) + "]" + (o.name != nullptr ? std::string(" '") + o.name + "'" : std::string());
            if (o.name == nullptr || *o.name == '\0')
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": the name of the output is empty");
            if (surface == nullptr)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": named outputs are read from a surface instance, and none is given (a displacement or a light alone has none to read)");
            const SParamInfo *p = nullptr;
            for (const SParamInfo &q : surface->shader->parameters)
                if (q.name == o.name)
                    p = &q;
            if (p == nullptr)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": " + surface->shader->name + " has no parameter of that name");
            if (!p->output)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": " + surface->shader->name + "." + o.name + " is not an output parameter");
            if (p->type == OR_RSLS_VAR_STRING)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": " + surface->shader->name + "." + o.name + " is a string: only numeric outputs are read");
            if (p->arraySize != 0)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": " + surface->shader->name + "." + o.name + " is an array: only single values are read");
            if (o.floatsPerPoint != p->channels)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": " + surface->shader->name + "." + o.name + " has " + std::to_string(p->channels) + " floats per point and floatsPerPoint is " + std::to_string(o.floatsPerPoint));
            if (o.dest == nullptr)
                return refuse(scope, OR_STATUS_BAD_ARGUMENT, label + ": the buffer is NULL");
            named.push_back({o.name, o.dest, p->channels});
        }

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

        // the lights of the scene, or the one alone: counted as in use for the length of the evaluation
        CLightUse lightUse;
        if (scene != nullptr) {
            std::vector<std::shared_ptr<SLightShare>> copy;
            {
                std::lock_guard<std::mutex> lock(scene->m);
                copy = scene->lights;
            }
            for (const std::shared_ptr<SLightShare> &l : copy)
                lightUse.add(l);
        }
        if (light != nullptr)
            lightUse.add(light->share);
        SLightProbe *probe = nullptr;
        if (light != nullptr) {
            probe = lightProbeOf(s, scope);
            if (probe == nullptr)
                return refuse(scope, OR_STATUS_ERROR, "the light probe is not available (see the records)");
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
        if (probe != nullptr)
            attributes.a->bindSurface(ShaderGroupRef::retain(probe->instance)); // a light alone runs through the probe surface
        // the lights, in the order they were added: the engine's own light path runs them (iterateLights), as the renderer's lights are
        for (const std::shared_ptr<SLightShare> &l : lightUse.lights())
            attributes.a->addLight(l->instance);
        matrices.attributes = attributes.a; // what surface(), displacement(), lightsource() and shadername() read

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
        g.pass = surface == nullptr && probe == nullptr ? ShadingPass::DisplaceOnly : ShadingPass::Full;
        g.shutterOpen = s->settings.preview.shutterOpen;
        g.dtime = s->settings.preview.shutterClose - s->settings.preview.shutterOpen;
        ctx.shade(g, source);
        ss->pointKeysFromRays = FALSE;

        // the named outputs first: a parameter that cannot be read after the run (it was checked before it) is an internal failure of the call, OR_STATUS_ERROR,
        // and nothing else is written then
        for (const SNamedOutput &o : named)
            if (!readParameter(surface->instance, ss, o.name, n, o.dest, o.channels))
                return refuse(scope, OR_STATUS_ERROR, "the output '" + o.name + "' could not be read after the run");

        if (outputs.Ci != nullptr)
            std::memcpy(outputs.Ci, ss->varying[VARIABLE_CI], 3 * (size_t)n * sizeof(float));
        if (outputs.Oi != nullptr)
            std::memcpy(outputs.Oi, ss->varying[VARIABLE_OI], 3 * (size_t)n * sizeof(float));
        if (outputs.P != nullptr)
            std::memcpy(outputs.P, ss->varying[VARIABLE_P], 3 * (size_t)n * sizeof(float));
        if (outputs.N != nullptr)
            std::memcpy(outputs.N, ss->varying[VARIABLE_N], 3 * (size_t)n * sizeof(float));
        if (probe != nullptr) {
            // a light alone, from the probe's outputs. Where the probe's illuminance ran (`ran`): the light's own L, Cl and Ol; where it did not (an ambient
            // light, a point outside a spot's cone): L = 0, Cl = ambient() and Ol = (1, 1, 1), the opacity of a light whose shader never sets it
            std::vector<float> ran((size_t)n), cl(3 * (size_t)n), ol(3 * (size_t)n), lv(3 * (size_t)n), amb(3 * (size_t)n);
            bool ok = readParameter(probe->instance, ss, "ran", n, ran.data(), 1) && readParameter(probe->instance, ss, "outCl", n, cl.data(), 3) &&
                      readParameter(probe->instance, ss, "outOl", n, ol.data(), 3) && readParameter(probe->instance, ss, "outL", n, lv.data(), 3) &&
                      readParameter(probe->instance, ss, "outAmbient", n, amb.data(), 3);
            if (!ok)
                return refuse(scope, OR_STATUS_ERROR, "the light probe's outputs could not be read");
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < 3; ++c) {
                    const size_t k = (size_t)3 * i + c;
                    const bool lit = ran[(size_t)i] != 0.0f;
                    if (outputs.L != nullptr)
                        outputs.L[k] = lit ? lv[k] : 0.0f;
                    if (outputs.Cl != nullptr)
                        outputs.Cl[k] = lit ? cl[k] : amb[k];
                    if (outputs.Ol != nullptr)
                        outputs.Ol[k] = lit ? ol[k] : 1.0f;
                }
        }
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
