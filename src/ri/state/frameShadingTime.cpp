/**
 * Project: openRender
 *
 * File: frameShadingTime.cpp
 *
 * Description:
 *   The slot and the default value of the per-frame "static for shading" decision (spec 054, data-model.md section 10).
 *   See frameShadingTime.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "frameShadingTime.h"

namespace openrender {

    namespace detail {

        const FrameShadingTime *installedFrameShadingTime = nullptr;

        const FrameShadingTime &defaultFrameShadingTime() {
            static const FrameShadingTime value = {true, 1};
            return value;
        }

    } // namespace detail

    void installFrameShadingTime(const FrameShadingTime *value) {
        detail::installedFrameShadingTime = value;
    }

} // namespace openrender
