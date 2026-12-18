/*
 * Spec 042, Phase 7 (T124): the test Bxdf tables of US6. See test_tree_vehicle.h.
 */
#include "test_tree_vehicle.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>

#include "bxdfAbi.h"
#include "bxdfRegistry.h"
#include "closureAbi.h"
#include "closureBuiltins.h"

namespace directtest {

    namespace {

        using namespace openrender::shading;

        enum class Kind { Edf, DiffuseEdf, HalfPresent, HoldoutFull, HoldoutHalf };

        struct VehicleData {
                Kind kind;
                float Kd;
                float emittance[3];
        };

        float scalarAt(const void *const *values, int i) { return *static_cast<const float *>(values[i]); }
        const float *colourAt(const void *const *values, int i) { return static_cast<const float *>(values[i]); }

        // ---- raw tree construction through the allocator (the batch arena) ----------------------------------------------------------

        const OrClosureNode *component(const OrClosureAllocator *alloc, int32_t id, const float w[3], const void *block, size_t blockSize) {
            void *memory = alloc->allocate(alloc->context, sizeof(OrClosureComponent) + blockSize, alignof(OrClosureComponent));
            if (memory == nullptr)
                return nullptr;
            OrClosureComponent *c = new (memory) OrClosureComponent;
            c->id = id;
            c->w[0] = w[0];
            c->w[1] = w[1];
            c->w[2] = w[2];
            if (blockSize > 0)
                std::memcpy(c + 1, block, blockSize);
            return reinterpret_cast<const OrClosureNode *>(c);
        }

        const OrClosureNode *add(const OrClosureAllocator *alloc, const OrClosureNode *a, const OrClosureNode *b) {
            if (a == nullptr)
                return b;
            if (b == nullptr)
                return a;
            void *memory = alloc->allocate(alloc->context, sizeof(OrClosureAdd), alignof(OrClosureAdd));
            if (memory == nullptr)
                return nullptr;
            OrClosureAdd *n = new (memory) OrClosureAdd;
            n->id = OR_CLOSURE_ADD;
            n->closureA = a;
            n->closureB = b;
            return reinterpret_cast<const OrClosureNode *>(n);
        }

        const OrClosureNode *diffuse(const OrClosureAllocator *alloc, float Kd, const OrBxdfPoint *p) {
            const float w[3] = {Kd * p->Cs[0], Kd * p->Cs[1], Kd * p->Cs[2]};
            const ClosureDiffuseBlock block = {{p->N[0], p->N[1], p->N[2]}};
            return component(alloc, kClosureDiffuse, w, &block, sizeof(block));
        }

        const OrClosureNode *edf(const OrClosureAllocator *alloc, const float emittance[3]) {
            const float one[3] = {1.0f, 1.0f, 1.0f};
            const ClosureUniformEdfBlock block = {{emittance[0], emittance[1], emittance[2]}};
            return component(alloc, kClosureUniformEdf, one, &block, sizeof(block));
        }

        const OrClosureNode *signal(const OrClosureAllocator *alloc, int32_t id, float weight) {
            const float w[3] = {weight, weight, weight};
            return component(alloc, id, w, nullptr, 0);
        }

        const OrClosureNode *build(const OrBxdfData *data, const OrBxdfPoint *p, const OrClosureAllocator *alloc) {
            const VehicleData *d = reinterpret_cast<const VehicleData *>(data);
            switch (d->kind) {
            case Kind::Edf:
                return edf(alloc, d->emittance);
            case Kind::DiffuseEdf:
                return add(alloc, diffuse(alloc, d->Kd, p), edf(alloc, d->emittance));
            case Kind::HalfPresent:
                return add(alloc, diffuse(alloc, d->Kd, p), signal(alloc, kClosureTransparent, 0.5f));
            case Kind::HoldoutFull:
                return add(alloc, diffuse(alloc, d->Kd, p), signal(alloc, kClosureHoldout, 1.0f));
            case Kind::HoldoutHalf:
                return add(alloc, diffuse(alloc, d->Kd, p), signal(alloc, kClosureHoldout, 0.5f));
            }
            return nullptr;
        }

        void destroy(OrBxdfData *data) { delete reinterpret_cast<VehicleData *>(data); }

        OrBxdfData *createEdf(const void *const *values, const OrBxdfDiagnostics *) {
            VehicleData *d = new VehicleData{Kind::Edf, 0.0f, {0, 0, 0}};
            std::memcpy(d->emittance, colourAt(values, 0), sizeof(d->emittance));
            return reinterpret_cast<OrBxdfData *>(d);
        }
        OrBxdfData *createDiffuseEdf(const void *const *values, const OrBxdfDiagnostics *) {
            VehicleData *d = new VehicleData{Kind::DiffuseEdf, scalarAt(values, 0), {0, 0, 0}};
            std::memcpy(d->emittance, colourAt(values, 1), sizeof(d->emittance));
            return reinterpret_cast<OrBxdfData *>(d);
        }
        template <Kind K> OrBxdfData *createKdOnly(const void *const *values, const OrBxdfDiagnostics *) {
            return reinterpret_cast<OrBxdfData *>(new VehicleData{K, scalarAt(values, 0), {0, 0, 0}});
        }

        const OrBxdfParam kEdfParams[] = {{"emittance", OR_BXDF_COLOR, {0.2f, 0.4f, 0.6f}, 0.0f, -1.0f, OR_BXDF_CLAMP, "radiance emitted"}};
        const OrBxdfParam kDiffuseEdfParams[] = {{"Kd", OR_BXDF_FLOAT, {0.8f, 0.0f, 0.0f}, 0.0f, -1.0f, OR_BXDF_CLAMP, "diffuse reflectance"},
                                                 {"emittance", OR_BXDF_COLOR, {0.1f, 0.2f, 0.3f}, 0.0f, -1.0f, OR_BXDF_CLAMP, "radiance emitted"}};
        const OrBxdfParam kKdParams[] = {{"Kd", OR_BXDF_FLOAT, {0.8f, 0.0f, 0.0f}, 0.0f, -1.0f, OR_BXDF_CLAMP, "diffuse reflectance"}};

        OrBxdfTable table(const char *name, const OrBxdfParam *params, int numParams, OrBxdfData *(*create)(const void *const *, const OrBxdfDiagnostics *)) {
            OrBxdfTable t;
            std::memset(&t, 0, sizeof(t));
            t.header.structSize = sizeof(OrBxdfTable);
            t.header.abiVersion = OR_BXDF_ABI_VERSION;
            t.name = name;
            t.params = params;
            t.numParams = numParams;
            t.create = create;
            t.destroy = destroy;
            t.build = build;
            return t; // no connectable array and no buildPoint: the table takes literals only
        }

        OrBxdfTable g_edf = table("dr_edf", kEdfParams, 1, createEdf);
        OrBxdfTable g_diffuseEdf = table("dr_diffuse_edf", kDiffuseEdfParams, 2, createDiffuseEdf);
        OrBxdfTable g_halfPresent = table("dr_half_present", kKdParams, 1, createKdOnly<Kind::HalfPresent>);
        OrBxdfTable g_holdoutFull = table("dr_holdout_full", kKdParams, 1, createKdOnly<Kind::HoldoutFull>);
        OrBxdfTable g_holdoutHalf = table("dr_holdout_half", kKdParams, 1, createKdOnly<Kind::HoldoutHalf>);

    } // namespace

    bool registerTreeVehicle() {
        static const bool ok = [] {
            bool all = true;
            for (OrBxdfTable *t : {&g_edf, &g_diffuseEdf, &g_halfPresent, &g_holdoutFull, &g_holdoutHalf})
                all = registerBxdf(t, "test_tree_vehicle") && all;
            return all;
        }();
        return ok;
    }

} // namespace directtest
