/**
 * Project: openRender
 *
 * File: situation.h
 *
 * Description:
 *   The derivation of a shading call's ray type, hit mode, transport and pass, as a pure function
 *   (spec 026, contracts/shader-globals.md, "Situation table"). It encodes the 14 rows of the table as the
 *   code at spec 026's starting tree has them, oddities included (research R13): a row that looks wrong is
 *   documented, not fixed.
 *
 *   Called by the producer (CHider::shadeSurface, spec 029) to fill ShaderGlobals, and by tests. Spec 058 (GitHub #267):
 *   the producer STATES why the batch exists (BatchOrigin) and the classifier reads that statement; it no longer
 *   infers the camera ray type from the batch's shape and from the kind of hider (a grid was None, a raytrace camera
 *   hit Camera). The same origin gives the same class on every shape and for every hider.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SITUATION_H
#define SITUATION_H

#include <cstdint>

#include "shaderGlobals.h"

namespace libshader {

    // Why a batch exists, as its producer states it (spec 058). Append-only vocabulary; internal (not part of ShaderGlobals or of the services).
    enum class BatchOrigin : uint8_t {
        None = 0,         // no ray: a bare execution, the imager, an undeclared batch (the default)
        CameraVisibility, // shaded because the camera sees the surface, with no ray of its own: a REYES or z-buffer grid or point set, a raytrace cell
        TracedRay,        // the hit of a traced ray: the raytrace hider's camera rays shaded per hit, a ray a shader spawned, a shadow or transmission ray
        Displacement      // a displacement pass: displace-only, the bound or grid-size estimate, the cell shader's layout capture
    };

    // What a shading call knows about itself (shade()'s arguments and the context's state), plus what its producer states (the origin) and the
    // hit-mode attributes. There is no input that names the hider or whether it rasterises (spec 058).
    struct ShadingSituation {
            int dim;                 // EShadingDim: SHADING_0D, SHADING_2D, SHADING_2D_GRID
            int displaceOnly;        // shade()'s argument: FALSE (0), TRUE, 3
            int inShadow;            // CShadingContext::inShadow
            int rayDepth;            // currentRayDepth
            bool illuminationHook;   // the photon pass: the illumination hook is on
            char cameraHitMode;      // camerahitmode, 's' or 'p'
            char specularHitMode;    // specularhitmode
            char transmissionHitMode; // transmissionhitmode
            BatchOrigin origin = BatchOrigin::None; // the producer's statement; left at its default, the batch is a no-ray one
    };

    struct ShadingClass {
            openrender::shading::RayType rayType;
            openrender::shading::HitMode hitMode;
            openrender::shading::TransportMode transport;
            openrender::shading::ShadingPass pass;
    };

    ShadingClass classifyShading(const ShadingSituation &s);

} // namespace libshader

#endif
