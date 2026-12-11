/**
 * Project: openRender
 *
 * File: lightCategory.h
 *
 * Description:
 *   The category rule of the light loops (spec 041, FR-008; contracts/classic-adapter.md "The shared helpers"). One function, the `validLight` block of
 *   CShadingContext::iterateLights moved here unchanged, so that iterateLights and the light service's eligibleLights apply the same rule:
 *     - a zero category matches every light;
 *     - a light with no category list matches only an inverted (negative) category;
 *     - otherwise the light matches when abs(saveCat) is in its list, and an inverted category negates that (an empty list matches nothing, so only the inverted
 *       category matches it).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTCATEGORY_H
#define LIGHTCATEGORY_H

#include <stdlib.h>

#include "shader.h"

namespace libshader {

    inline int lightMatchesCategory(const CShaderInstance *light, int saveCat) {
        const int runCat = abs(saveCat);
        const int invertCatMatch = (saveCat < 0);

        int validLight = (saveCat == 0);
        if (!validLight) {
            if (light->categories != NULL) {
                for (const int *cCat = light->categories; (*cCat != 0); cCat++) {
                    if (*cCat == runCat) {
                        validLight = TRUE;
                        break;
                    }
                }
                if (invertCatMatch)
                    validLight = !validLight;
            }
            else {
                validLight = invertCatMatch;
            }
        }
        return validLight;
    }

} // namespace libshader

#endif
