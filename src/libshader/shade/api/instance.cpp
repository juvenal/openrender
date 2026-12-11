/**
 * Project: openRender
 *
 * File: api/instance.cpp
 *
 * Description:
 *   Instances (spec 052, tasks T103; FR-017; data-model.md "Instance"): bound through ShadingSystem::bind with a transform of their own,
 *   parameter values set on them (checked against the shader's description, then applied by the engine's own parameter-list rule), a re-bind for
 *   a new transform, release.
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

#include "api/objects.h"
#include "api/parameters.h"
#include "common/algebra.h"
#include "common/sampling.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "ri/state/attributes.h"
#include "ri/state/xform.h"

namespace openrender::rsls::internal {

    namespace {

        // The key a bind takes is the one chosen here, never the host's counter
        class CFixedKeyHost final : public openrender::shading::IShaderBindHost {
            public:
                explicit CFixedKeyHost(uint64_t key) : key_(key) {}
                uint64_t takeInstanceKey() override { return key_; }
                void registerLight(CShaderInstance *) override {}

            private:
                uint64_t key_;
        };

        const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

        bool allZero(const float *m, int n) {
            for (int i = 0; i < n; ++i)
                if (m[i] != 0.0f)
                    return false;
            return true;
        }

        OrRslsShaderType typeOfRole(OrRslsRole role) {
            return role == OR_RSLS_ROLE_SURFACE ? OR_RSLS_TYPE_SURFACE : role == OR_RSLS_ROLE_DISPLACEMENT ? OR_RSLS_TYPE_DISPLACEMENT
                                                                                                           : OR_RSLS_TYPE_LIGHT;
        }

        const char *roleName(int role) {
            return role == OR_RSLS_ROLE_SURFACE ? "surface" : role == OR_RSLS_ROLE_DISPLACEMENT ? "displacement"
                                                          : role == OR_RSLS_ROLE_LIGHT          ? "light"
                                                                                                : "(not a role)";
        }

        const char *typeName(OrRslsShaderType type) {
            return type == OR_RSLS_TYPE_SURFACE ? "surface" : type == OR_RSLS_TYPE_DISPLACEMENT ? "displacement"
                                                                                                : "light";
        }

        const char *varName(OrRslsVarType type) {
            static const char *const names[] = {"float", "color", "point", "vector", "normal", "matrix", "string"};
            return (unsigned)type < 7 ? names[type] : "(not a type)";
        }

        // A new xform: `from` and its inverse, and a shutter-close key when one is given. Null when a matrix is singular.
        CXform *makeXform(const float *from, const float *from1) {
            std::unique_ptr<CXform> x(new CXform());
            x->attach();
            std::memcpy(x->from, from, sizeof(float) * 16);
            if (invertm(x->to, from) != 0) {
                x.release()->detach();
                return nullptr;
            }
            if (from1 != nullptr) {
                CXform *next = new CXform();
                std::memcpy(next->from, from1, sizeof(float) * 16);
                if (invertm(next->to, from1) != 0) {
                    delete next;
                    x.release()->detach();
                    return nullptr;
                }
                x->next = next;
            }
            return x.release();
        }

        // Applies one stored value through the engine's parameter-list rule (point, vector, normal values go through the instance's xform)
        void applyValue(CShaderInstance *instance, const SSetValue &v) {
            const char *name = v.name.c_str();
            if (v.isString) {
                std::vector<const char *> pointers;
                for (const std::string &s : v.strings)
                    pointers.push_back(s.c_str());
                const void *values = pointers.data();
                instance->setParameters(1, &name, &values);
            }
            else {
                const void *values = v.floats.data();
                instance->setParameters(1, &name, &values);
            }
        }

        // A light's categories are made again after its values are set (gotcha 40, GitHub #199): a __category given after the other parameters must be seen
        void makeCategories(const OrRslsInstance &in) {
            if (in.role == OR_RSLS_ROLE_LIGHT && in.instance != nullptr)
                in.instance->createCategories();
        }

        // Binds a new engine instance for `in` with `xform`, the values applied in order. Null (with the engine's records) when the bind failed.
        CShaderInstance *bindInstance(OrRslsInstance &in, CXform *xform) {
            OrRslsShader &sh = *in.shader;
            CFixedKeyHost host(in.key);
            std::unique_ptr<CAttributes> attributes(new CAttributes());
            attributes->attach();
            const openrender::shading::ShaderRequest request = {sh.description->name, sh.description->type, nullptr, nullptr, nullptr};
            CShaderInstance *instance = sh.system->bind(request, attributes.get(), xform, host);
            attributes.release()->detach();
            if (instance == nullptr)
                return nullptr;
            for (const SSetValue &v : in.values)
                applyValue(instance, v);
            if (in.role == OR_RSLS_ROLE_LIGHT)
                instance->createCategories();
            return instance;
        }

        // A parameter of the shader by name, or null
        const SParamInfo *findParameter(const OrRslsShader &sh, const char *name) {
            for (const SParamInfo &p : sh.parameters)
                if (p.name == name)
                    return &p;
            return nullptr;
        }

        // The instance is held for the length of a call that changes it, so that an evaluation cannot start inside it
        class CInUse {
            public:
                explicit CInUse(OrRslsInstance &in) : in_(in), held_(!in.inUse.exchange(true)) {}
                ~CInUse() {
                    if (held_)
                        in_.inUse.store(false);
                }
                bool held() const { return held_; }
                CInUse(const CInUse &) = delete;
                CInUse &operator=(const CInUse &) = delete;

            private:
                OrRslsInstance &in_;
                bool held_;
        };

        // What keeps a change of an instance out of an evaluation that uses it. A surface or displacement instance has one evaluation at a time (CInUse); a light
        // has any number (a scene's lights are shared), counted in its share: a change waits for none to be running and then holds the share's lock, so that none
        // starts inside it
        class CChangeGuard {
            public:
                explicit CChangeGuard(OrRslsInstance &in) {
                    if (in.share) {
                        lock_ = std::unique_lock<std::mutex>(in.share->m);
                        held_ = in.share->uses == 0;
                    }
                    else {
                        inUse_.reset(new CInUse(in));
                        held_ = inUse_->held();
                    }
                }
                bool held() const { return held_; }
                CChangeGuard(const CChangeGuard &) = delete;
                CChangeGuard &operator=(const CChangeGuard &) = delete;

            private:
                std::unique_lock<std::mutex> lock_;
                std::unique_ptr<CInUse> inUse_;
                bool held_ = false;
        };

        void freeInstance(OrRslsInstance *in) {
            if (in->share) {
                // a light: the share (the engine instance, the transform and the shader reference) goes with its last holder, a scene may hold it
                in->share.reset();
                delete in;
                return;
            }
            if (in->instance != nullptr) {
                // the engine's contexts key caches by this address: they forget it before an evaluation takes them (SEngine::retired)
                retireInstanceAddress(in->shader->session, in->instance);
                in->instance->detach();
            }
            if (in->xform != nullptr)
                in->xform->detach();
            OrRslsShader *shader = in->shader;
            delete in;
            releaseShaderReference(shader);
        }

    } // namespace

} // namespace openrender::rsls::internal

extern "C" {

OR_RSLS_API OrStatus orRslsInstanceCreate(OrRslsShader *shaderHandle, OrRslsRole role, const OrRslsBindOptions *options, OrRslsInstance **out, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsInstanceCreate"))
            return OR_STATUS_ERROR;
        OrRslsShader *sh = resolve(shaderHandle);
        if (sh == nullptr)
            return refuseHandle(result, "orRslsInstanceCreate", "the shader is not a live shader handle (released, or never one)");
        if (sh->session->closed.load())
            return refuseHandle(result, "orRslsInstanceCreate", "the session of the shader " + sh->name + " is destroyed");
        CCallScope scope(sh->session, result, sh->name.c_str());
        if ((int)role != OR_RSLS_ROLE_SURFACE && (int)role != OR_RSLS_ROLE_DISPLACEMENT && (int)role != OR_RSLS_ROLE_LIGHT) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "the role " + std::to_string((int)role) + " is not surface (1), displacement (2) or light (4)");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (typeOfRole(role) != sh->type) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND,
                         std::string("the role ") + roleName((int)role) + " does not match the shader " + sh->name + ", which is a " + typeName(sh->type) + " shader");
            return OR_STATUS_BAD_ARGUMENT;
        }

        OrRslsBindOptions o;
        std::memset(&o, 0, sizeof(o));
        o.structSize = sizeof(o);
        uint32_t optionBytes = 0;
        if (options != nullptr && !readStruct(options, o, optionBytes)) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_USAGE, "OrRslsBindOptions.structSize " + std::to_string(options->structSize) + " cannot hold structSize itself");
            return OR_STATUS_BAD_ARGUMENT;
        }
        if (o.features != 0) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "OrRslsBindOptions.features " + std::to_string(o.features) + " names a feature this version of the library does not have");
            return OR_STATUS_UNSUPPORTED;
        }
        const float *from = allZero(o.from, 16) ? kIdentity : o.from;
        CXform *xform = makeXform(from, o.from1);
        if (xform == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "OrRslsBindOptions.from (or from1) is a singular matrix");
            return OR_STATUS_BAD_ARGUMENT;
        }

        std::unique_ptr<OrRslsInstance> in(new OrRslsInstance());
        in->shader = sh;
        in->role = role;
        in->xform = xform;
        std::memcpy(in->from, from, sizeof(in->from));
        if (o.from1 != nullptr) {
            in->hasFrom1 = true;
            std::memcpy(in->from1, o.from1, sizeof(in->from1));
        }
        const uint32_t ordinal = sh->ordinal.fetch_add(1);
        in->key = o.instanceKey != 0 ? o.instanceKey : openrender::sampling::detail::mix(sh->session->settings.seed, sh->contentHash, (uint64_t)role, (uint64_t)ordinal);
        {
            CServicesGuard services(sh->session);
            in->instance = bindInstance(*in, xform);
        }
        if (in->instance == nullptr) {
            xform->detach();
            in->xform = nullptr;
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "the engine could not bind " + sh->name + " (see the records of the engine)");
            return OR_STATUS_ERROR;
        }
        sh->references.fetch_add(1);
        if (role == OR_RSLS_ROLE_LIGHT) {
            // the light's engine instance, transform and shader reference move to a share that a scene can hold too
            in->share = std::make_shared<SLightShare>(sh, in->instance, in->xform);
        }
        OrRslsInstance *handle = makeHandle(in.get());
        if (handle == nullptr) {
            freeInstance(in.release()); // gives back what the instance holds (the engine instance, the transform, the shader reference)
            return OR_STATUS_OUT_OF_MEMORY;
        }
        in.release();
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

static OrStatus setValues(OrRslsInstance *instanceHandle, const char *name, bool isString, OrRslsVarType type, uint32_t channels, uint32_t arrayLength, const float *floats, const char *const *strings, OrRslsResult **result, const char *entry) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    try {
        if (CCallScope::refuseReentry(entry))
            return OR_STATUS_ERROR;
        OrRslsInstance *in = resolve(instanceHandle);
        if (in == nullptr)
            return refuseHandle(result, entry, "the instance is not a live instance handle (released, or never one)");
        if (in->shader->session->closed.load())
            return refuseHandle(result, entry, "the session of the instance is destroyed");
        OrRslsShader &sh = *in->shader;
        CCallScope scope(sh.session, result, sh.name.c_str());
        auto refuse = [&](const std::string &message) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_PARAMETER, std::string(entry) + ": " + message);
            return OR_STATUS_BAD_ARGUMENT;
        };
        if (name == nullptr || *name == '\0')
            return refuse("the parameter name is empty");
        const SParamInfo *p = findParameter(sh, name);
        if (p == nullptr)
            return refuse(sh.name + " has no parameter named " + name);
        if (p->output)
            return refuse(sh.name + "." + name + " is an output parameter: it is read, never set");
        if (p->type != type)
            return refuse(sh.name + "." + name + " is a " + varName(p->type) + ", not a " + varName(type));
        if (!isString && channels != p->channels)
            return refuse(sh.name + "." + name + " takes " + std::to_string(p->channels) + " floats per item, not " + std::to_string(channels));
        if (arrayLength != p->arraySize)
            return refuse(sh.name + "." + name + " has an array length of " + std::to_string(p->arraySize) + ", not " + std::to_string(arrayLength));
        if ((isString ? (const void *)strings : (const void *)floats) == nullptr)
            return refuse("the values are NULL");
        const size_t items = p->arraySize == 0 ? 1 : p->arraySize;
        SSetValue v;
        v.name = name;
        v.isString = isString;
        if (isString) {
            for (size_t k = 0; k < items; ++k) {
                if (strings[k] == nullptr)
                    return refuse(sh.name + "." + name + ": string " + std::to_string(k) + " is NULL");
                v.strings.emplace_back(strings[k]);
            }
        }
        else
            v.floats.assign(floats, floats + items * p->channels);

        CChangeGuard guard(*in);
        if (!guard.held())
            return refuse(sh.name + " is in use by an evaluation: a value cannot be set now");
        {
            CServicesGuard services(sh.session);
            applyValue(in->instance, v);
            makeCategories(*in);
        }
        for (size_t k = 0; k < in->values.size(); ++k)
            if (in->values[k].name == v.name) {
                in->values.erase(in->values.begin() + (long)k);
                break;
            }
        in->values.push_back(std::move(v));
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API OrStatus orRslsInstanceSetFloats(OrRslsInstance *instanceHandle, const char *name, OrRslsVarType type, uint32_t channels, uint32_t arrayLength, const float *values, OrRslsResult **result) {
    return setValues(instanceHandle, name, false, type, channels, arrayLength, values, nullptr, result, "orRslsInstanceSetFloats");
}

OR_RSLS_API OrStatus orRslsInstanceSetStrings(OrRslsInstance *instanceHandle, const char *name, uint32_t arrayLength, const char *const *values, OrRslsResult **result) {
    return setValues(instanceHandle, name, true, OR_RSLS_VAR_STRING, 0, arrayLength, nullptr, values, result, "orRslsInstanceSetStrings");
}

OR_RSLS_API OrStatus orRslsInstanceSetTransform(OrRslsInstance *instanceHandle, const float from[16], const float *from1, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsInstanceSetTransform"))
            return OR_STATUS_ERROR;
        OrRslsInstance *in = resolve(instanceHandle);
        if (in == nullptr)
            return refuseHandle(result, "orRslsInstanceSetTransform", "the instance is not a live instance handle (released, or never one)");
        if (in->shader->session->closed.load())
            return refuseHandle(result, "orRslsInstanceSetTransform", "the session of the instance is destroyed");
        OrRslsShader &sh = *in->shader;
        CCallScope scope(sh.session, result, sh.name.c_str());
        if (from == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "orRslsInstanceSetTransform: the matrix is NULL");
            return OR_STATUS_BAD_ARGUMENT;
        }
        CChangeGuard guard(*in);
        if (!guard.held()) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "orRslsInstanceSetTransform: " + sh.name + " is in use by an evaluation: it cannot be re-bound now");
            return OR_STATUS_BAD_ARGUMENT;
        }
        CXform *xform = makeXform(allZero(from, 16) ? kIdentity : from, from1);
        if (xform == nullptr) {
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "orRslsInstanceSetTransform: the matrix is singular");
            return OR_STATUS_BAD_ARGUMENT;
        }
        CShaderInstance *instance = nullptr;
        {
            CServicesGuard services(sh.session);
            instance = bindInstance(*in, xform);
        }
        if (instance == nullptr) {
            xform->detach();
            scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_BIND, "the engine could not bind " + sh.name + " again (see the records of the engine)");
            return OR_STATUS_ERROR;
        }
        // the engine's contexts key caches by the old instance's address: they forget it before an evaluation takes them (SEngine::retired)
        retireInstanceAddress(sh.session, in->instance);
        in->instance->detach();
        in->xform->detach();
        in->instance = instance;
        in->xform = xform;
        if (in->share) {
            // the share's own references were the ones just given up (a light's instance and transform belong to the share): the share now holds the new ones
            in->share->instance = instance;
            in->share->xform = xform;
        }
        std::memcpy(in->from, allZero(from, 16) ? kIdentity : from, sizeof(in->from));
        in->hasFrom1 = from1 != nullptr;
        if (from1 != nullptr)
            std::memcpy(in->from1, from1, sizeof(in->from1));
        return OR_STATUS_OK;
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API void orRslsInstanceRelease(OrRslsInstance *instanceHandle) {
    using namespace openrender::rsls::internal;
    OrRslsInstance *in = resolve(instanceHandle);
    if (in == nullptr)
        return;
    try {
        if (CCallScope::refuseReentry("orRslsInstanceRelease"))
            return;
        if (!dropHandle(instanceHandle))
            return; // another thread released it first
        freeInstance(in);
    }
    catch (...) {
    }
}

} // extern "C"
