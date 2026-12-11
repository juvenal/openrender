/*
 * Spec 041, Phase 3 (T022): a light kind defined OUTSIDE the core, in a test file, for LightRegistry_TestKind. It is registered the way a kind
 * outside Shading's built-in list registers: one table defined in the kind's own source file, handed to the registry by OR_REGISTER_LIGHT
 * (lightAbi.hpp), with no edit of the registry. The table has an alias, so the alias lookup is checked too. Its entry points answer nothing: the
 * registry level is all this phase has (the sampling half is LightRegistry_TestKindSampled, Phase 5).
 */
#include "lightAbi.hpp"

namespace {

    OrLightInstance *createNone(int, const OrLightParam *) { return nullptr; }
    void destroyNone(OrLightInstance *) {}
    void prepareNone(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}
    void classifyNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, uint8_t *) {}
    void sampleDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *, OrDirectSamples *) {}
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {}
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
                                        evalEmissionNone};

    const OrLightKindTable *testKindGetter() { return &kTestKind; }

} // namespace

// The table, for the test that looks it up (declared in test_light_registry.cpp)
const OrLightKindTable *ltTestKindTable() { return &kTestKind; }

OR_REGISTER_LIGHT(testKindGetter)
