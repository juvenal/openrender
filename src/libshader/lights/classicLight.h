/**
 * Project: openRender
 *
 * File: classicLight.h
 *
 * Description:
 *   The classic adapter's collected run (spec 041, contracts/classic-adapter.md "Samples of a classic light"): what one run of a classic LightSource shader over a reference batch
 *   leaves, as the light service's samples, in storage of its own (the thread arena the entries were saved in is released before this returns). Internal to the service and the classic
 *   kind: not part of the plug-in ABI (lightAbi.h is unchanged).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CLASSICLIGHT_H
#define CLASSICLIGHT_H

#include <cstdint>
#include <vector>

#include "lightAbi.h"

class CShadingContext;
class CShaderInstance;

namespace openrender::shading {

    // One entry (one execution of an illuminate or solar construct) at one point
    struct ClassicEntry {
            uint8_t status = OR_LIGHT_STATUS_NO_SAMPLE, lightClass = OR_LIGHT_DELTA_POSITION, measure = OR_LIGHT_MEASURE_NONE;
            uint32_t flags = 0;
            float wi[3] = {0, 0, 0}, contribution[3] = {0, 0, 0}, opacity[3] = {1, 1, 1}, distance = 0.0f, pdf = 0.0f;
            OrLightPoint point{};
            int category = 0;
            float nonDiffuse = 0.0f, nonSpecular = 0.0f;
    };

    // What one run of a light left over a batch of n points. Every point has the same number of entries (an entry exists when any point was active at the end of its construct; a
    // point the construct culled has a NO_SAMPLE entry there), so entry `ordinal` of point `p` is entries[ordinal * n + p].
    struct ClassicRun {
            bool available = false; // false: no shading state, or the batch is not the state's (UNAVAILABLE)
            bool ambient = false;   // a light without illuminate or solar: decided from the flags, never run (AMBIENT)
            int n = 0;
            int numEntries = 0;                         // entries per point
            uint8_t lightClass = OR_LIGHT_DELTA_POSITION; // the class of the light: its first entry's, AMBIENT when `ambient`, DELTA_POSITION when it left no entry
            std::vector<ClassicEntry> entries;
            const ClassicEntry &at(int ordinal, int p) const { return entries[(size_t)ordinal * (size_t)n + (size_t)p]; }
    };

    // The boundarea kind's instance of a light bound by AreaLightSource (the table's create with the "shader" handle)
    OrLightInstance *makeBoundAreaInstance(const CShaderInstance *shader);

    // The classic kind instance of a shader instance (the table's create with the "shader" handle), and the shader instance an instance wraps (nullptr for another kind or a null handle)
    OrLightInstance *makeClassicInstance(const CShaderInstance *shader);
    CShaderInstance *classicShaderOf(const OrLightInstance *instance);

    // The identity a `boundarea` instance stands for (the bound light's shader instance: what the emitters registry and the probes' exclusion know it by); nullptr for another kind
    const CShaderInstance *boundAreaShaderOf(const OrLightInstance *instance);

    // Runs the light once (never for an ambient one) through CShadingContext::serviceRunClassicLight, copies every entry into the result and gives the thread arena back
    ClassicRun runClassic(CShadingContext &context, OrLightInstance *instance, const OrLightRefBatch &ref);

} // namespace openrender::shading

#endif
