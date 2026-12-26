/**
 * Project: openRender
 *
 * File: hiderFrameValue.cpp
 *
 * Description:
 *   See hiderFrameValue.h. The slot is the one object the three install functions write.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "hiderFrameValue.h"

namespace detail {

    // Not const (it is written) and constant-initialised to zero
    CHiderFrameValue hiderFrameSlot = {};

} // namespace detail

void installHiderFrameValue(const CHiderFrameValue &value) {
    detail::hiderFrameSlot = value;
    // The late members belong to the second install: whatever the caller left in them, they are the default until then
    initv(detail::hiderFrameSlot.worldBmin, 0, 0, 0);
    initv(detail::hiderFrameSlot.worldBmax, 0, 0, 0);
    detail::hiderFrameSlot.allLights = nullptr;
}

void installHiderFrameScene(const float *worldBmin, const float *worldBmax, CArray<CShaderInstance *> *allLights) {
    movvv(detail::hiderFrameSlot.worldBmin, worldBmin);
    movvv(detail::hiderFrameSlot.worldBmax, worldBmax);
    detail::hiderFrameSlot.allLights = allLights;
}

void uninstallHiderFrameValue() {
    detail::hiderFrameSlot = CHiderFrameValue();
}
