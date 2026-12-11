/**
 * Project: openRender
 *
 * File: lightFrame.h
 *
 * Description:
 *   The light frame (spec 041, contracts/light-service.md "LightFrame", data-model.md): what the renderer core builds once per frame, on the main thread, after the world
 *   block is read and before the render threads start, and sets on every context with CShadingContext::setLightFrame(). Contexts read it between that build and the join
 *   of the render threads; the core clears it from every context before anything it points to is released.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTFRAME_H
#define LIGHTFRAME_H

#include <cstdint>

#include "lightSeam.h"

class CShaderInstance;
class CAttributes;

namespace openrender::shading {

    struct LightFrame {
            // The classic and bound light instances bound since the previous frame ended and those active at this frame's WorldBegin, each once, in binding order
            const CShaderInstance *const *lights = nullptr;
            int numLights = 0;
            // The attributes at WorldBegin (a counted reference of the core's, not the ones in force at WorldEnd)
            const CAttributes *worldAttributes = nullptr;
            // The world bound in camera space
            float worldMin[3] = {0, 0, 0}, worldMax[3] = {0, 0, 0};
            // The seam provider's lights (empty in production); the core has prepared every instance, once, before any render thread
            const SeamLight *seamLights = nullptr;
            int numSeamLights = 0;
            // Copies of the frame's sampling configuration
            uint32_t frame = 0, seed = 0;
    };

} // namespace openrender::shading

#endif
