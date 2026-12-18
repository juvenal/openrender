/*
 * Spec 041, Phase 3 (T023), LightAbi_Layout (labels light_service, shading): contracts/light-abi.md "Types" and FR-022.
 *
 * lightAbi.h is strict C17 and also compiles as C++20 (light_layout_c17.c is the C17 side). Checked here:
 *   - the version constant is 1.0.0 and the C17 side agrees;
 *   - the sizes and offsets of OrLightPoint, OrLightRefBatch, OrLightFrameView, OrDirectSamples, OrEmissionSamples and OrLightKindTable are the
 *     figures of the contract (LP64) and equal what the C17 translation unit measured;
 *   - the enumerators are pinned (status, class, measure, flags, visibility quality) and the parameter-type constants exist and are distinct;
 *   - the header carries the version-history table (1.0.0, Spec 041) as its single source, and names no C++ construct (no std::, namespace or template, no C++ standard header).
 *
 * Red on the starting tree: does not build (lightAbi.h does not exist).
 */
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include "lightAbi.h"
#include "lightHarness.h"

extern "C" {
uint32_t lt_c17_abi_version(void);
size_t lt_c17_sizeof_point(void), lt_c17_offsetof_point_N(void), lt_c17_offsetof_point_Ng(void), lt_c17_offsetof_point_dPdu(void), lt_c17_offsetof_point_dPdv(void),
    lt_c17_offsetof_point_u(void), lt_c17_offsetof_point_t(void);
size_t lt_c17_sizeof_ref(void), lt_c17_offsetof_ref_P(void), lt_c17_offsetof_ref_cosAngle(void), lt_c17_offsetof_ref_time(void);
size_t lt_c17_sizeof_frameview(void), lt_c17_offsetof_frameview_numChannels(void);
size_t lt_c17_sizeof_direct(void), lt_c17_offsetof_direct_flags(void), lt_c17_offsetof_direct_pdf(void), lt_c17_offsetof_direct_point(void), lt_c17_offsetof_direct_first(void),
    lt_c17_offsetof_direct_capacity(void);
size_t lt_c17_sizeof_emission(void), lt_c17_offsetof_emission_Le(void), lt_c17_offsetof_emission_point(void);
size_t lt_c17_sizeof_table(void), lt_c17_offsetof_table_name(void), lt_c17_offsetof_table_numAliases(void), lt_c17_offsetof_table_create(void),
    lt_c17_offsetof_table_sampleDirect(void), lt_c17_offsetof_table_evalEmission(void);
size_t lt_c17_sizeof_visibility(void);
}

namespace {

    // the figures of contracts/light-abi.md on an LP64 host (every supported target: macOS arm64, Linux x86-64 and arm64)
    static_assert(sizeof(void *) == 8, "the contract's figures are LP64's");

    void version() {
        // spec 042 steps the light ABI to 1.1.0 by decision M3, 2026-12-15 (evalDirect after evalEmission)
        LT_CHECK(OR_LIGHT_ABI_VERSION == OR_ABI_VERSION(1, 1, 0));
        LT_CHECK_INT(lt_c17_abi_version(), OR_ABI_VERSION(1, 1, 0));
        LT_CHECK_INT(OR_ABI_MAJOR(OR_LIGHT_ABI_VERSION), 1);
        LT_CHECK_INT(OR_ABI_MINOR(OR_LIGHT_ABI_VERSION), 1);
        LT_CHECK_INT(OR_ABI_PATCH(OR_LIGHT_ABI_VERSION), 0);
    }

    void layout() {
        // OrLightPoint: nine light-surface globals, 19 floats
        LT_CHECK_INT(sizeof(OrLightPoint), 76);
        LT_CHECK_INT(offsetof(OrLightPoint, N), 12);
        LT_CHECK_INT(offsetof(OrLightPoint, Ng), 24);
        LT_CHECK_INT(offsetof(OrLightPoint, dPdu), 36);
        LT_CHECK_INT(offsetof(OrLightPoint, dPdv), 48);
        LT_CHECK_INT(offsetof(OrLightPoint, u), 60);
        LT_CHECK_INT(offsetof(OrLightPoint, t), 72);
        LT_CHECK_INT(lt_c17_sizeof_point(), sizeof(OrLightPoint));
        LT_CHECK_INT(lt_c17_offsetof_point_N(), offsetof(OrLightPoint, N));
        LT_CHECK_INT(lt_c17_offsetof_point_Ng(), offsetof(OrLightPoint, Ng));
        LT_CHECK_INT(lt_c17_offsetof_point_dPdu(), offsetof(OrLightPoint, dPdu));
        LT_CHECK_INT(lt_c17_offsetof_point_dPdv(), offsetof(OrLightPoint, dPdv));
        LT_CHECK_INT(lt_c17_offsetof_point_u(), offsetof(OrLightPoint, u));
        LT_CHECK_INT(lt_c17_offsetof_point_t(), offsetof(OrLightPoint, t));

        // OrLightRefBatch: n, six pointers
        LT_CHECK_INT(sizeof(OrLightRefBatch), 56);
        LT_CHECK_INT(offsetof(OrLightRefBatch, P), 8);
        LT_CHECK_INT(offsetof(OrLightRefBatch, Ns), 16);
        LT_CHECK_INT(offsetof(OrLightRefBatch, Ng), 24);
        LT_CHECK_INT(offsetof(OrLightRefBatch, wo), 32);
        LT_CHECK_INT(offsetof(OrLightRefBatch, cosAngle), 40);
        LT_CHECK_INT(offsetof(OrLightRefBatch, time), 48);
        LT_CHECK_INT(lt_c17_sizeof_ref(), sizeof(OrLightRefBatch));
        LT_CHECK_INT(lt_c17_offsetof_ref_P(), offsetof(OrLightRefBatch, P));
        LT_CHECK_INT(lt_c17_offsetof_ref_cosAngle(), offsetof(OrLightRefBatch, cosAngle));
        LT_CHECK_INT(lt_c17_offsetof_ref_time(), offsetof(OrLightRefBatch, time));

        // OrLightFrameView: the world bound, the sampling frame and seed, the channel count
        LT_CHECK_INT(sizeof(OrLightFrameView), 36);
        LT_CHECK_INT(offsetof(OrLightFrameView, worldMax), 12);
        LT_CHECK_INT(offsetof(OrLightFrameView, frame), 24);
        LT_CHECK_INT(offsetof(OrLightFrameView, seed), 28);
        LT_CHECK_INT(offsetof(OrLightFrameView, numChannels), 32);
        LT_CHECK_INT(lt_c17_sizeof_frameview(), sizeof(OrLightFrameView));
        LT_CHECK_INT(lt_c17_offsetof_frameview_numChannels(), offsetof(OrLightFrameView, numChannels));

        // OrDirectSamples: sixteen pointers and the capacity
        LT_CHECK_INT(sizeof(OrDirectSamples), 136);
        LT_CHECK_INT(offsetof(OrDirectSamples, lightClass), 8);
        LT_CHECK_INT(offsetof(OrDirectSamples, measure), 16);
        LT_CHECK_INT(offsetof(OrDirectSamples, flags), 24);
        LT_CHECK_INT(offsetof(OrDirectSamples, wi), 32);
        LT_CHECK_INT(offsetof(OrDirectSamples, contribution), 40);
        LT_CHECK_INT(offsetof(OrDirectSamples, opacity), 48);
        LT_CHECK_INT(offsetof(OrDirectSamples, distance), 56);
        LT_CHECK_INT(offsetof(OrDirectSamples, pdf), 64);
        LT_CHECK_INT(offsetof(OrDirectSamples, point), 72);
        LT_CHECK_INT(offsetof(OrDirectSamples, ordinal), 80);
        LT_CHECK_INT(offsetof(OrDirectSamples, category), 88);
        LT_CHECK_INT(offsetof(OrDirectSamples, nonDiffuse), 96);
        LT_CHECK_INT(offsetof(OrDirectSamples, nonSpecular), 104);
        LT_CHECK_INT(offsetof(OrDirectSamples, first), 112);
        LT_CHECK_INT(offsetof(OrDirectSamples, count), 120);
        LT_CHECK_INT(offsetof(OrDirectSamples, capacity), 128);
        LT_CHECK_INT(lt_c17_sizeof_direct(), sizeof(OrDirectSamples));
        LT_CHECK_INT(lt_c17_offsetof_direct_flags(), offsetof(OrDirectSamples, flags));
        LT_CHECK_INT(lt_c17_offsetof_direct_pdf(), offsetof(OrDirectSamples, pdf));
        LT_CHECK_INT(lt_c17_offsetof_direct_point(), offsetof(OrDirectSamples, point));
        LT_CHECK_INT(lt_c17_offsetof_direct_first(), offsetof(OrDirectSamples, first));
        LT_CHECK_INT(lt_c17_offsetof_direct_capacity(), offsetof(OrDirectSamples, capacity));

        // OrEmissionSamples: ten pointers
        LT_CHECK_INT(sizeof(OrEmissionSamples), 80);
        LT_CHECK_INT(offsetof(OrEmissionSamples, positionMeasure), 8);
        LT_CHECK_INT(offsetof(OrEmissionSamples, directionMeasure), 16);
        LT_CHECK_INT(offsetof(OrEmissionSamples, flags), 24);
        LT_CHECK_INT(offsetof(OrEmissionSamples, origin), 32);
        LT_CHECK_INT(offsetof(OrEmissionSamples, direction), 40);
        LT_CHECK_INT(offsetof(OrEmissionSamples, Le), 48);
        LT_CHECK_INT(offsetof(OrEmissionSamples, pdfPosition), 56);
        LT_CHECK_INT(offsetof(OrEmissionSamples, pdfDirection), 64);
        LT_CHECK_INT(offsetof(OrEmissionSamples, point), 72);
        LT_CHECK_INT(lt_c17_sizeof_emission(), sizeof(OrEmissionSamples));
        LT_CHECK_INT(lt_c17_offsetof_emission_Le(), offsetof(OrEmissionSamples, Le));
        LT_CHECK_INT(lt_c17_offsetof_emission_point(), offsetof(OrEmissionSamples, point));

        // OrLightKindTable: the header, the name, the aliases, then nine entry points in the contract's order
        LT_CHECK_INT(sizeof(OrLightKindTable), 112); // 104 before evalDirect (spec 042, decision M3, 2026-12-15)
        LT_CHECK_INT(offsetof(OrLightKindTable, header), 0);
        LT_CHECK_INT(offsetof(OrLightKindTable, name), 8);
        LT_CHECK_INT(offsetof(OrLightKindTable, aliases), 16);
        LT_CHECK_INT(offsetof(OrLightKindTable, numAliases), 24);
        LT_CHECK_INT(offsetof(OrLightKindTable, create), 32);
        LT_CHECK_INT(offsetof(OrLightKindTable, destroy), 40);
        LT_CHECK_INT(offsetof(OrLightKindTable, prepare), 48);
        LT_CHECK_INT(offsetof(OrLightKindTable, classify), 56);
        LT_CHECK_INT(offsetof(OrLightKindTable, sampleDirect), 64);
        LT_CHECK_INT(offsetof(OrLightKindTable, pdfDirect), 72);
        LT_CHECK_INT(offsetof(OrLightKindTable, sampleEmission), 80);
        LT_CHECK_INT(offsetof(OrLightKindTable, pdfEmission), 88);
        LT_CHECK_INT(offsetof(OrLightKindTable, evalEmission), 96);
        LT_CHECK_INT(lt_c17_sizeof_table(), sizeof(OrLightKindTable));
        LT_CHECK_INT(lt_c17_offsetof_table_name(), offsetof(OrLightKindTable, name));
        LT_CHECK_INT(lt_c17_offsetof_table_numAliases(), offsetof(OrLightKindTable, numAliases));
        LT_CHECK_INT(lt_c17_offsetof_table_create(), offsetof(OrLightKindTable, create));
        LT_CHECK_INT(lt_c17_offsetof_table_sampleDirect(), offsetof(OrLightKindTable, sampleDirect));
        LT_CHECK_INT(lt_c17_offsetof_table_evalEmission(), offsetof(OrLightKindTable, evalEmission));

        LT_CHECK_INT(sizeof(OrVisibilityResult), 20);
        LT_CHECK_INT(lt_c17_sizeof_visibility(), sizeof(OrVisibilityResult));
        LT_CHECK_INT(sizeof(OrLightAlias), 16);
        LT_CHECK_INT(sizeof(OrLightParam), 24);
    }

    void enumerators() {
        LT_CHECK_INT(OR_LIGHT_STATUS_OK, 0);
        LT_CHECK_INT(OR_LIGHT_STATUS_NO_SAMPLE, 1);
        LT_CHECK_INT(OR_LIGHT_STATUS_UNSUPPORTED, 2);
        LT_CHECK_INT(OR_LIGHT_STATUS_UNAVAILABLE, 3);
        LT_CHECK_INT(OR_LIGHT_STATUS_NOT_WIRED, 4);
        LT_CHECK_INT(OR_LIGHT_DELTA_POSITION, 0);
        LT_CHECK_INT(OR_LIGHT_DELTA_DIRECTION, 1);
        LT_CHECK_INT(OR_LIGHT_AREA, 2);
        LT_CHECK_INT(OR_LIGHT_INFINITE, 3);
        LT_CHECK_INT(OR_LIGHT_AMBIENT, 4);
        LT_CHECK_INT(OR_LIGHT_CONE, 5);
        LT_CHECK_INT(OR_LIGHT_NOT_WIRED_CLASS, 6);
        LT_CHECK_INT(OR_LIGHT_MEASURE_NONE, 0);
        LT_CHECK_INT(OR_LIGHT_MEASURE_DELTA, 1);
        LT_CHECK_INT(OR_LIGHT_MEASURE_SOLID_ANGLE, 2);
        LT_CHECK_INT(OR_LIGHT_MEASURE_AREA, 3);
        LT_CHECK_INT(OR_LIGHT_FLAG_DELTA, 1);
        LT_CHECK_INT(OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION, 2);
        LT_CHECK_INT(OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY, 4);
        LT_CHECK_INT(OR_VISIBILITY_EXACT, 0);
        LT_CHECK_INT(OR_VISIBILITY_APPROXIMATE, 1);
        LT_CHECK_INT(OR_LIGHT_MAX_CHANNELS, 4);
        // the parameter-type constants exist and are distinct (their values are the implementation's to choose)
        const std::set<int> types = {OR_LIGHT_PARAM_FLOAT, OR_LIGHT_PARAM_COLOR, OR_LIGHT_PARAM_POINT, OR_LIGHT_PARAM_VECTOR, OR_LIGHT_PARAM_STRING, OR_LIGHT_PARAM_HANDLE};
        LT_CHECK_INT(types.size(), 6);
    }

    void header() {
        const std::string text = lighttest::readSourceFile("src/libshader/lights/lightAbi.h");
        LT_CHECK(!text.empty());
        // the version-history table is the single source of the numbers (the guide quotes it and LightService_DocPaths compares them)
        LT_CHECK(text.find("Version history") != std::string::npos);
        LT_CHECK(text.find("| 1.0.0 |") != std::string::npos);
        LT_CHECK(text.find("Spec 041") != std::string::npos);
        LT_CHECK(text.find("OR_LIGHT_ABI_VERSION") != std::string::npos);
        // strict C17: no C++ type, namespace or standard header in a public C header
        for (const char *forbidden : {"std::", "namespace ", "template<", "template <", "#include <string>", "#include <vector>", "#include <memory>", "#include <functional>", "#include <cstdint>"})
            if (text.find(forbidden) != std::string::npos)
                lighttest::fail(__FILE__, __LINE__, std::string("lightAbi.h names a C++ construct: ") + forbidden);
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    version();
    layout();
    enumerators();
    header();
    (void)cl;
    return LT_RESULT("LightAbi_Layout");
}
