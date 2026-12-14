/**
 * Project: openRender
 *
 * File: api/parameters.h
 *
 * Description:
 *   The parameter list of a loaded shader, built from the engine's own description of it (spec 052, tasks T101).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_API_PARAMETERS_H
#define RSLSHADE_API_PARAMETERS_H

#include <vector>

#include "api/objects.h"

namespace openrender::rsls::internal {

    // Fills `out` from the parameters of `description` (the settable ones and the outputs), in the order of the shader's declaration
    void buildParameters(const CShader &description, std::vector<SParamInfo> &out);

    // The number of floats a value of this type has per item, 0 for a string
    uint32_t channelsOf(OrRslsVarType type);

} // namespace openrender::rsls::internal

#endif
