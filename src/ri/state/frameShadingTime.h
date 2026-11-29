/**
 * Project: openRender
 *
 * File: frameShadingTime.h
 *
 * Description:
 *   Spec 054 (ShadingRate in every hider), data-model.md section 10, tasks.md T098. The per-frame "static for shading" value.
 *
 *   When the Option "shadingrate" "camerahits" is "cells" (the raytrace cell path) or a REYES frame asks for the time strata, one
 *   question decides how many times a surface is shaded: does anything in the frame change with the shutter time? If not, every
 *   hider shades at time 0 only (the starting tree's model, byte for byte); if it does, the shading is repeated at the K + 1 = 17
 *   strata k / 16 (kCellTimeStrata). The renderer core decides it ONCE per frame, at render start (after the world block is read,
 *   before any render thread exists), from facts it gathered while the objects were added, and installs the result here for the length
 *   of the frame, the way FrameParams is installed. Nothing decides it during rendering, so it does not depend on thread order.
 *
 *   A frame is static for shading when the shutter is closed or motion sampling is off; otherwise only when it has no camera motion, no
 *   object that moves, no bound shader whose used parameters include time, dtime or dPdtime (displacement, surface, atmosphere,
 *   interior, exterior and every bound light), and no unexpanded procedural. A classic light has no motion in this tree (RISpec 6:
 *   lights move through moving coordinate systems and the renderer reads no motion keys on a light), a bound area light moves with its
 *   emitter, an object.
 *
 *   Reads are lock-free. With nothing installed the accessor returns the default value (static, one time), so a call outside a frame
 *   reads a defined value. The zbuffer hider never reads it (RQ5: zbuffer shades at time 0 in every frame).
 *
 *   Includes nothing: the type is two plain fields, so this header sits in Graphics State with no dependency.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef FRAMESHADINGTIME_H
#define FRAMESHADINGTIME_H

namespace openrender {

    // K: a frame that is not static for shading is shaded at the K + 1 times k / K, k = 0 .. K (data-model.md section 6; approved Q3)
    constexpr int kFrameTimeStrata = 16;

    struct FrameShadingTime {
            bool staticForShading; // TRUE: every hider shades at time 0 only (the starting tree's model)
            int numTimes;          // 1 when static, otherwise the number of strata, K + 1 = 17
    };

    // Installed by the renderer core for the length of a frame, after the threads' inputs are final and before they start; nullptr uninstalls.
    void installFrameShadingTime(const FrameShadingTime *value);

    namespace detail {
        extern const FrameShadingTime *installedFrameShadingTime; // the installed value, or nullptr
        const FrameShadingTime &defaultFrameShadingTime();         // static, one time
    } // namespace detail

    // The installed value, or the default one when none is installed. Never null.
    inline const FrameShadingTime &frameShadingTime() {
        const FrameShadingTime *v = detail::installedFrameShadingTime;
        return v != nullptr ? *v : detail::defaultFrameShadingTime();
    }

} // namespace openrender

#endif
