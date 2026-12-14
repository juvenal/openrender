/**
 * Project: openRender
 *
 * File: lightAbi.hpp
 *
 * Description:
 *   The C++ convenience header of the light-kind table (spec 041, contracts/light-abi.md "Registry"), internal. OR_REGISTER_LIGHT(getter) places a
 *   file-local static object whose constructor hands `getter` (a function that returns the kind's table) to orLightAddPending, defined once, out of
 *   line, in lightRegistry.cpp: the pending list must not be a header-reached static, or a shared-library consumer would register into its own copy
 *   (gotcha 22's class of defect). lightRegistry() takes the pending getters in append order after the built-in kinds.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTABI_HPP
#define LIGHTABI_HPP

#include "lightAbi.h"

typedef const OrLightKindTable *(*OrLightTableGetter)(void);

// Defined once, in lightRegistry.cpp.
void orLightAddPending(OrLightTableGetter getter);

#define OR_LIGHT_CONCAT_(a, b) a##b
#define OR_LIGHT_CONCAT(a, b) OR_LIGHT_CONCAT_(a, b)

#define OR_REGISTER_LIGHT(getter)                                                            \
    namespace {                                                                              \
        struct OR_LIGHT_CONCAT(SLightRegistrar_, __LINE__) {                                 \
                OR_LIGHT_CONCAT(SLightRegistrar_, __LINE__)() { orLightAddPending(getter); } \
        } OR_LIGHT_CONCAT(lightRegistrar_, __LINE__);                                        \
    }

#endif
