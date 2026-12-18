/*
 * Spec 042, Phase 2 (T036), Direct_LightAbi_1_1 (contracts/mis-pdf.md section 5, M3 A; labels direct, direct_mis): light ABI 1.1.0.
 *
 *   the version is 1.1.0 and lightAbi.h carries the history row of the contract; the slot `evalDirect` follows `evalEmission` and is the table's last member
 *   (112 bytes on LP64); the size floor of the registry stays at `evalEmission`: a table of that size registers, a table below it is refused
 *   rect, sphere, mesh, environment and boundarea implement evalDirect; point, spot, distant, classic and rsl2 leave it null
 *   a reader checks that structSize covers the slot before it reads it (a 1.0.0-sized table is never asked)
 *
 * Red on the Phase 1 tree: does not compile (OrLightKindTable::evalDirect).
 */
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

#include "common/diagnostics.h"
#include "directHarness.h"
#include "lightAbi.h"
#include "lightRegistry.h"

using namespace directtest;
using namespace openrender::shading;

namespace {

    int callsToEvalEmission = 0;
    void noEmission(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) { ++callsToEvalEmission; }

    void sectionLayout() {
        DR_CHECK(OR_LIGHT_ABI_VERSION == OR_ABI_VERSION(1, 1, 0));
        constexpr size_t evalEmissionEnd = offsetof(OrLightKindTable, evalEmission) + sizeof(((OrLightKindTable *)nullptr)->evalEmission);
        DR_CHECK_INT(offsetof(OrLightKindTable, evalDirect), evalEmissionEnd);
        DR_CHECK_INT(sizeof(OrLightKindTable), evalEmissionEnd + sizeof(void *)); // evalDirect is the last member
        if (sizeof(void *) == 8)
            DR_CHECK_INT(sizeof(OrLightKindTable), 112);
        const std::string header = readSourceFile("src/libshader/lights/lightAbi.h");
        DR_CHECK(header.find("| 1.1.0 | Spec 042.") != std::string::npos);
        DR_CHECK(header.find("the optional slot `evalDirect` after `evalEmission`") != std::string::npos);
        DR_CHECK(header.find("The `structSize` floor stays at `evalEmission`") != std::string::npos);
    }

    void sectionFloor() {
        // a 1.0.0-sized table (ending at evalEmission) registers; below it is refused
        constexpr uint32_t floorSize = (uint32_t)(offsetof(OrLightKindTable, evalEmission) + sizeof(((OrLightKindTable *)nullptr)->evalEmission));
        static OrLightKindTable old;
        std::memset(&old, 0, sizeof(old));
        old.header.structSize = floorSize;
        old.header.abiVersion = OR_ABI_VERSION(1, 0, 0);
        old.name = "dr_abi_old";
        old.create = [](int, const OrLightParam *) -> OrLightInstance * { return nullptr; };
        old.destroy = [](OrLightInstance *) {};
        old.prepare = [](OrLightInstance *, OrLightHost *, const OrLightFrameView *) {};
        old.classify = [](OrLightInstance *, OrLightHost *, const OrLightRefBatch *, uint8_t *) {};
        old.sampleDirect = [](OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *, OrDirectSamples *) {};
        old.pdfDirect = [](OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {};
        old.sampleEmission = [](OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {};
        old.pdfEmission = [](OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {};
        old.evalEmission = noEmission;
        CaptureSink sink;
        DR_CHECK(registerLightKind(&old, "test_light_abi_1_1"));
        DR_CHECK_INT(sink.total(), 0); // a 1.0.0 table is the host's own MAJOR and an older MINOR: no word
        DR_CHECK(findLightKind("dr_abi_old") == &old);
        DR_CHECK(!lightKindHasEvalDirect(&old)); // structSize does not cover the slot
        static OrLightKindTable below = old;
        below.name = "dr_abi_below";
        below.header.structSize = floorSize - 8;
        DR_CHECK(!registerLightKind(&below, "test_light_abi_1_1"));
    }

    void sectionBuiltins() {
        for (const char *name : {"rect", "sphere", "mesh", "environment", "boundarea"}) {
            const OrLightKindTable *t = findLightKind(name);
            DR_CHECK(t != nullptr);
            if (t != nullptr) {
                DR_CHECK(lightKindHasEvalDirect(t));
                DR_CHECK(t->evalDirect != nullptr);
                DR_CHECK_INT(t->header.structSize, sizeof(OrLightKindTable));
            }
        }
        for (const char *name : {"point", "spot", "distant", "classic", "rsl2"}) {
            const OrLightKindTable *t = findLightKind(name);
            DR_CHECK(t != nullptr);
            if (t != nullptr)
                DR_CHECK(!lightKindHasEvalDirect(t));
        }
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "all";
    if (which == "all" || which == "Layout")
        sectionLayout();
    if (which == "all" || which == "Floor")
        sectionFloor();
    if (which == "all" || which == "Builtins")
        sectionBuiltins();
    return DR_RESULT("Direct_LightAbi_1_1");
}
