/*
 * Spec 041, Phase 3, LightAbi_Layout: lightAbi.h compiled as strict C17 (-std=c17 -Wall -Wextra -Wpedantic -Werror, no extensions), the way
 * tests/closures/bxdf_layout_c17.c compiles bxdfAbi.h. The functions report what this translation unit measured; test_light_abi_layout.cpp compares
 * them with what C++20 measured and with the figures of contracts/light-abi.md (LP64: 8-byte pointers).
 */
#include <stddef.h>
#include <stdint.h>

#include "lightAbi.h"

_Static_assert(OR_LIGHT_ABI_VERSION == OR_ABI_VERSION(1, 1, 0), "the light interface starts at 1.0.0 (maintainer, 2026-12-10); spec 042 steps it to 1.1.0 by decision M3, 2026-12-15 (evalDirect)");
_Static_assert(OR_LIGHT_MAX_CHANNELS == 4, "a boundary array carries up to 4 colour channels");
_Static_assert(OR_LIGHT_STATUS_OK == 0 && OR_LIGHT_STATUS_NO_SAMPLE == 1 && OR_LIGHT_STATUS_UNSUPPORTED == 2 && OR_LIGHT_STATUS_UNAVAILABLE == 3 &&
                   OR_LIGHT_STATUS_NOT_WIRED == 4,
               "the status values are the ABI");
_Static_assert(OR_LIGHT_DELTA_POSITION == 0 && OR_LIGHT_DELTA_DIRECTION == 1 && OR_LIGHT_AREA == 2 && OR_LIGHT_INFINITE == 3 && OR_LIGHT_AMBIENT == 4 &&
                   OR_LIGHT_CONE == 5 && OR_LIGHT_NOT_WIRED_CLASS == 6,
               "the class values are the ABI");
_Static_assert(OR_LIGHT_MEASURE_NONE == 0 && OR_LIGHT_MEASURE_DELTA == 1 && OR_LIGHT_MEASURE_SOLID_ANGLE == 2 && OR_LIGHT_MEASURE_AREA == 3,
               "the measure values are the ABI");
_Static_assert(OR_LIGHT_FLAG_DELTA == 1u && OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION == 2u && OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY == 4u, "the flag bits are the ABI");
_Static_assert(OR_VISIBILITY_EXACT == 0 && OR_VISIBILITY_APPROXIMATE == 1, "the visibility qualities are the ABI");
#if defined(__LP64__) || defined(_LP64)
_Static_assert(sizeof(OrLightPoint) == 76, "OrLightPoint: 19 floats");
_Static_assert(sizeof(OrLightRefBatch) == 56, "OrLightRefBatch: n, then six pointers");
_Static_assert(sizeof(OrLightFrameView) == 36, "OrLightFrameView: bound, frame, seed, channel count");
_Static_assert(sizeof(OrDirectSamples) == 136, "OrDirectSamples: sixteen pointers and the capacity");
_Static_assert(sizeof(OrEmissionSamples) == 80, "OrEmissionSamples: ten pointers");
_Static_assert(sizeof(OrLightKindTable) == 112, "OrLightKindTable: the header, name, aliases, nine entry points and evalDirect (1.1.0, spec 042 decision M3, 2026-12-15)");
#endif

uint32_t lt_c17_abi_version(void) { return OR_LIGHT_ABI_VERSION; }
size_t lt_c17_sizeof_point(void) { return sizeof(OrLightPoint); }
size_t lt_c17_offsetof_point_N(void) { return offsetof(OrLightPoint, N); }
size_t lt_c17_offsetof_point_Ng(void) { return offsetof(OrLightPoint, Ng); }
size_t lt_c17_offsetof_point_dPdu(void) { return offsetof(OrLightPoint, dPdu); }
size_t lt_c17_offsetof_point_dPdv(void) { return offsetof(OrLightPoint, dPdv); }
size_t lt_c17_offsetof_point_u(void) { return offsetof(OrLightPoint, u); }
size_t lt_c17_offsetof_point_t(void) { return offsetof(OrLightPoint, t); }
size_t lt_c17_sizeof_ref(void) { return sizeof(OrLightRefBatch); }
size_t lt_c17_offsetof_ref_P(void) { return offsetof(OrLightRefBatch, P); }
size_t lt_c17_offsetof_ref_cosAngle(void) { return offsetof(OrLightRefBatch, cosAngle); }
size_t lt_c17_offsetof_ref_time(void) { return offsetof(OrLightRefBatch, time); }
size_t lt_c17_sizeof_frameview(void) { return sizeof(OrLightFrameView); }
size_t lt_c17_offsetof_frameview_numChannels(void) { return offsetof(OrLightFrameView, numChannels); }
size_t lt_c17_sizeof_direct(void) { return sizeof(OrDirectSamples); }
size_t lt_c17_offsetof_direct_flags(void) { return offsetof(OrDirectSamples, flags); }
size_t lt_c17_offsetof_direct_pdf(void) { return offsetof(OrDirectSamples, pdf); }
size_t lt_c17_offsetof_direct_point(void) { return offsetof(OrDirectSamples, point); }
size_t lt_c17_offsetof_direct_first(void) { return offsetof(OrDirectSamples, first); }
size_t lt_c17_offsetof_direct_capacity(void) { return offsetof(OrDirectSamples, capacity); }
size_t lt_c17_sizeof_emission(void) { return sizeof(OrEmissionSamples); }
size_t lt_c17_offsetof_emission_Le(void) { return offsetof(OrEmissionSamples, Le); }
size_t lt_c17_offsetof_emission_point(void) { return offsetof(OrEmissionSamples, point); }
size_t lt_c17_sizeof_table(void) { return sizeof(OrLightKindTable); }
size_t lt_c17_offsetof_table_name(void) { return offsetof(OrLightKindTable, name); }
size_t lt_c17_offsetof_table_numAliases(void) { return offsetof(OrLightKindTable, numAliases); }
size_t lt_c17_offsetof_table_create(void) { return offsetof(OrLightKindTable, create); }
size_t lt_c17_offsetof_table_sampleDirect(void) { return offsetof(OrLightKindTable, sampleDirect); }
size_t lt_c17_offsetof_table_evalEmission(void) { return offsetof(OrLightKindTable, evalEmission); }
size_t lt_c17_sizeof_visibility(void) { return sizeof(OrVisibilityResult); }
