/*
 * Spec 041, Phase 3 (T022): a light kind defined OUTSIDE the core, in a test file, for LightRegistry_TestKind. It is registered the way a kind
 * outside Shading's built-in list registers: one table defined in the kind's own source file, handed to the registry by OR_REGISTER_LIGHT
 * (lightAbi.hpp), with no edit of the registry. The table has an alias, so the alias lookup is checked too. Its entry points answer fixed values
 * (Phase 5, T056a: LightRegistry_TestKindSampled reads them through CLightService); the registry tests of T022 never call them.
 */
#include <atomic>

#include "lightAbi.hpp"
#include "lightKindSupport.h"

namespace {

    // Phase 5 (T056a): the kind answers fixed values through the service (LightRegistry_TestKindSampled); the registry level (T022) is unchanged
    std::atomic<int> g_prepares{0};

    OrLightInstance *createNone(int, const OrLightParam *) { return openrender::shading::lightkind::makeInstance("lt_testkind"); }
    void destroyNone(OrLightInstance *i) { delete i; }
    void prepareNone(OrLightInstance *, OrLightHost *, const OrLightFrameView *) { ++g_prepares; }
    void classifyNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, uint8_t *c) {
        for (int p = 0; p < ref->n; ++p)
            c[p] = OR_LIGHT_AREA;
    }
    void sampleDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const float *u, OrDirectSamples *out) {
        for (int p = 0; p < ref->n; ++p) {
            out->first[p] = p;
            out->count[p] = 1;
            out->status[p] = OR_LIGHT_STATUS_OK;
            out->lightClass[p] = OR_LIGHT_AREA;
            out->measure[p] = OR_LIGHT_MEASURE_SOLID_ANGLE;
            out->flags[p] = 0;
            out->wi[3 * p + 0] = u[2 * p + 0];
            out->wi[3 * p + 1] = u[2 * p + 1];
            out->wi[3 * p + 2] = 1.0f;
            out->contribution[3 * p + 0] = 0.25f;
            out->contribution[3 * p + 1] = 0.5f;
            out->contribution[3 * p + 2] = 0.75f;
            for (int c = 0; c < 3; ++c)
                out->opacity[3 * p + c] = 1.0f;
            out->distance[p] = 4.5f;
            out->pdf[p] = 0.375f;
            out->point[p] = OrLightPoint{};
            out->point[p].P[0] = 1.0f;
            out->point[p].P[1] = 2.0f;
            out->point[p].P[2] = 3.0f;
            out->point[p].N[2] = -1.0f;
            out->ordinal[p] = 0;
            out->category[p] = 0;
            out->nonDiffuse[p] = 0.0f;
            out->nonSpecular[p] = 0.0f;
        }
    }
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const OrLightPoint *, const float *, float *pdf, uint8_t *measure) {
        for (int p = 0; p < ref->n; ++p) {
            pdf[p] = 0.375f;
            measure[p] = OR_LIGHT_MEASURE_SOLID_ANGLE;
        }
    }
    void sampleEmissionNone(OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {}
    void pdfEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {}
    void evalEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) {}

    const OrLightAlias kAliases[] = {{"lt_testkind_alias", 0}};

    const OrLightKindTable kTestKind = {{sizeof(OrLightKindTable), OR_LIGHT_ABI_VERSION},
                                        "lt_testkind",
                                        kAliases,
                                        1,
                                        createNone,
                                        destroyNone,
                                        prepareNone,
                                        classifyNone,
                                        sampleDirectNone,
                                        pdfDirectNone,
                                        sampleEmissionNone,
                                        pdfEmissionNone,
                                        evalEmissionNone,
                                        nullptr}; // evalDirect: spec 042 steps the light ABI by decision M3, 2026-12-15 (the 1.1.0 slot after evalEmission)

    const OrLightKindTable *testKindGetter() { return &kTestKind; }

} // namespace

// The table, for the test that looks it up (declared in test_light_registry.cpp)
const OrLightKindTable *ltTestKindTable() { return &kTestKind; }
int ltTestKindPrepareCalls() { return g_prepares.load(); }

OR_REGISTER_LIGHT(testKindGetter)
