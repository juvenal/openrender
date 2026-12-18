/**
 * Project: openRender
 *
 * File: stateVocabulary.h
 *
 * Description:
 *   Graphics State's own vocabulary for values it stores but does not
 *   define (spec 025, FR-008 and FR-009): the type of a display parameter and
 *   the blobby opcode order; and, since spec 057, the area-light mode.
 *
 *   The display plug-in ABI (dsply.h) and the blobby header (blobbyField.h)
 *   stay unchanged and keep their C enums. These scoped enums carry the same
 *   values, so State needs neither header. State_VocabularyConsistency
 *   (tests/unit/state) compares each pair at run time and names the first one
 *   that drifts.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef STATEVOCABULARY_H
#define STATEVOCABULARY_H

#include <cstdint>
#include <cstring>

// Must equal OR_DISPLAY_PARAM_FLOAT ... OR_DISPLAY_PARAM_INTEGER of dsply.h.
enum class EDisplayParameterType : int {
    Float = 0,
    Vector = 1,
    Matrix = 2,
    String = 3,
    Integer = 4
};

// Must equal BLOBBY_ORDER_RISPEC and BLOBBY_ORDER_APPNOTE of blobbyField.h.
enum class EBlobbyOrder : int {
    RiSpec = 0,
    AppNote = 1
};

// The area-light mode of the "arealight" attribute and option (spec 057, FR-018). Unset means "no value at this level"
// (the next level decides); Off at any level wins. Must equal the mirror in libshader/shading/areaLightSampler.h
// (EAreaLightMode there, added with the sampler interface); State_AreaLightVocabularyMirror compares the two value for value.
enum class EAreaLightMode : uint8_t {
    Unset,
    Full,
    Fast,
    Off
};

// The closure mode of the "closuremode" attribute and option (spec 035, FR-017). Unset means "no value at this level" (the next level
// decides); the effective mode of an object is the attribute's, else the frame's scene mode, else Color. Must equal the mirror in
// libshader/closures/closureMode.h (ClosureMode there); State_ClosureModeVocabularyMirror compares the two value for value.
enum class EClosureMode : uint8_t {
    Unset = 0,
    Color = 1,
    Both = 2,
    Closures = 3
};

// The RIB spelling of a mode: "color", "both" or "closures"; nullptr for Unset (nothing to read back)
inline const char *closureModeName(EClosureMode mode) {
    switch (mode) {
        case EClosureMode::Color: return "color";
        case EClosureMode::Both: return "both";
        case EClosureMode::Closures: return "closures";
        case EClosureMode::Unset: break;
    }
    return nullptr;
}

// A mode from its RIB spelling; false (and `mode` untouched) for any other string. Unset has no spelling: it is the absence of the statement
inline bool closureModeFromName(const char *name, EClosureMode &mode) {
    if (name == nullptr)
        return false;
    if (strcmp(name, "color") == 0)
        mode = EClosureMode::Color;
    else if (strcmp(name, "both") == 0)
        mode = EClosureMode::Both;
    else if (strcmp(name, "closures") == 0)
        mode = EClosureMode::Closures;
    else
        return false;
    return true;
}

// What the direct integrator does with a Surface-governed batch (spec 042, FR-017, data-model.md "Fallback mode"): Emission lights it as classic does not (it keeps the colour the
// surface made as the Surface's own emission), Hybrid keeps the surface's colour and adds the integrator's direct light, Error refuses the frame at its first such batch. Unset means "no value
// at this level": the attribute's value wins when set, else the option's (the option's own default is Emission). Read only under the direct integrator; classic stores and never reads it.
enum class SurfaceFallback : uint8_t {
    Unset = 0,
    Emission = 1,
    Hybrid = 2,
    Error = 3
};

inline const char *surfaceFallbackName(SurfaceFallback mode) {
    switch (mode) {
        case SurfaceFallback::Emission: return "emission";
        case SurfaceFallback::Hybrid: return "hybrid";
        case SurfaceFallback::Error: return "error";
        case SurfaceFallback::Unset: break;
    }
    return nullptr;
}

inline bool surfaceFallbackFromName(const char *name, SurfaceFallback &mode) {
    if (name == nullptr)
        return false;
    if (strcmp(name, "emission") == 0)
        mode = SurfaceFallback::Emission;
    else if (strcmp(name, "hybrid") == 0)
        mode = SurfaceFallback::Hybrid;
    else if (strcmp(name, "error") == 0)
        mode = SurfaceFallback::Error;
    else
        return false;
    return true;
}

// The attribute's value if set, else the option's, else Emission
inline SurfaceFallback resolveSurfaceFallback(SurfaceFallback attribute, SurfaceFallback option) {
    if (attribute != SurfaceFallback::Unset)
        return attribute;
    return option != SurfaceFallback::Unset ? option : SurfaceFallback::Emission;
}

// The RIB spelling of a mode: "full", "fast" or "off"; nullptr for Unset (nothing to read back)
inline const char *areaLightModeName(EAreaLightMode mode) {
    switch (mode) {
        case EAreaLightMode::Full: return "full";
        case EAreaLightMode::Fast: return "fast";
        case EAreaLightMode::Off: return "off";
        case EAreaLightMode::Unset: break;
    }
    return nullptr;
}

// A mode from its RIB spelling; false (and `mode` untouched) for any other string. Unset has no spelling: it is the absence of the statement
inline bool areaLightModeFromName(const char *name, EAreaLightMode &mode) {
    if (name == nullptr)
        return false;
    if (strcmp(name, "full") == 0)
        mode = EAreaLightMode::Full;
    else if (strcmp(name, "fast") == 0)
        mode = EAreaLightMode::Fast;
    else if (strcmp(name, "off") == 0)
        mode = EAreaLightMode::Off;
    else
        return false;
    return true;
}

// Which implementation decodes and bakes images (spec 048). The core maps it to Texturing's EImageBackend with a switch
// and a static_assert that the two have the same enumerators and values (renderer.cpp).
enum class EImageIOBackend : int {
    Legacy = 0,
    OIIO = 1
};

// How a raytrace camera hit is shaded (spec 054): Hits shades each hit on its own, Cells shades it on the REYES grid that contains it and interpolates
// (Option "shadingrate" "camerahits"). The default is the one constant below; the flip phase changes that one line.
enum class CameraHitShading : int {
    Hits = 0,
    Cells = 1
};

inline constexpr CameraHitShading kDefaultCameraHits = CameraHitShading::Cells; // the flip (spec 054 T129, maintainer 2026-11-28)

// The RIB spelling: "hits" or "cells"
inline const char *cameraHitShadingName(CameraHitShading mode) {
    return mode == CameraHitShading::Cells ? "cells" : "hits";
}

// A value from its RIB spelling; false (and `mode` untouched) for any other string
inline bool cameraHitShadingFromName(const char *name, CameraHitShading &mode) {
    if (name == nullptr)
        return false;
    if (strcmp(name, "hits") == 0)
        mode = CameraHitShading::Hits;
    else if (strcmp(name, "cells") == 0)
        mode = CameraHitShading::Cells;
    else
        return false;
    return true;
}

#endif
