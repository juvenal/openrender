/**
 * Project: openRender
 *
 * File: situation.cpp
 *
 * Description:
 *   classifyShading(): the situation table of contracts/shader-globals.md as a pure function (spec 026).
 *   Each branch names the table row and the code location it reproduces at spec 026's starting tree.
 *   Spec 058 (GitHub #267): the producer states the batch's origin (BatchOrigin) and the camera rows read it, so rows 1 and 2
 *   are Camera whatever the shape and the hider; the classifier has no input that names the hider.
 *   The seven oddities of research R13 that remain are encoded as the table has them. They are not fixed here:
 *     1  (GitHub #117: not an oddity any more) camerahitmode applies after the shaders, to every camera hit: REYES grids,
 *        0-D points and raytrace camera hits alike; "primitive" overwrites Oi with the attribute opacity
 *     2  (fixed by #117) a raytrace camera hit now reads camerahitmode, not specularhitmode
 *     3  (fixed by #119) an implicit-surface ray hit is shaded 2-D, with a local tangent frame and the ray's footprint, so the
 *        derivatives and specularhitmode apply; the 0-D ray hits are the DSO objects' (#234) and the points' (#195)
 *     4  diffusehitmode is parsed and never read (rendererContext.cpp:3701-3704)
 *     5  the atmosphere runs only at depth 0 and never on a matte object (shading.cpp:1361, :933-936)
 *     6  a shaded transmission hit skips the displacement shader
 *     7  (fixed by #117) camerahitmode was ignored for 0-D points and by the raytrace camera hit
 *   (A DSO-object ray hit used to pass vVertices = -1; #129 fixed it, was #116, so it is no longer an oddity.)
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "situation.h"

#include "shading.h" // EShadingDim

namespace libshader {

    using namespace openrender::shading;

    namespace {
        // 's' (shader) runs the surface; 'p' (primitive) reads the primitive's attributes instead
        HitMode modeOf(char c) { return c == 'p' ? HitMode::Primitive : HitMode::Shade; }
    } // namespace

    ShadingClass classifyShading(const ShadingSituation &s) {
        ShadingClass c{RayType::None, HitMode::Shade, TransportMode::Radiance, ShadingPass::Full};

        // Rows 8 and 9: the displacement passes run no shader of the surface, and read no hit mode.
        //   row 9: the displacement bound or grid-size estimate (displaceEstimate(), displaceOnly = 3):
        //          surface.cpp:304, :332, :334; geometryDispatch.cpp:455, :492
        //   row 8: the dicing and ray-tessellation passes (displace()): reyes.cpp:790, :870, :936, :1047, :1104;
        //          surface.cpp:1706-1794
        if (s.displaceOnly == 3) {
            c.pass = ShadingPass::DisplaceEstimate;
            return c;
        }
        if (s.displaceOnly != 0) {
            c.pass = ShadingPass::DisplaceOnly;
            return c;
        }

        const bool zeroD = (s.dim == (int)SHADING_0D);

        // The illumination hook decides the transport (rows 2 to 5 included) and the emission row: shade() never reads it
        // (spec 029, corrected from spec 026's function, which applied the hook before every other rule).
        c.transport = s.illuminationHook ? TransportMode::Importance : TransportMode::Radiance;

        // Rows 12 and 14, and a batch whose producer states nothing: no ray (spec 058, FR-006). The imager builds no classified batch and a bare
        // execution (the RSLShading::shade() facade) states no origin, so both are told apart from a ray by the default origin, not by the shape
        // or by the kind of hider. A Displacement origin with no pass is never stated by the producer (it asserts the pair): it is classified as
        // a no-ray batch rather than guessed.
        if (s.origin == BatchOrigin::None || s.origin == BatchOrigin::Displacement)
            return c;

        // Row 10: photon emission (light shaders), photon.cpp:166-230: a phony object, SHADING_0D, depth 0, the
        // illumination hook on. A shadow or secondary ray traced by a light shader during emission is not this row:
        // shade() tests its hit modes. Row 11 (a photon hits a surface, photon.cpp:609-700) runs no shader and
        // is not a shading situation. Only a traced ray is an emission: a camera point set is Camera with the hook on too.
        if (s.origin == BatchOrigin::TracedRay && s.illuminationHook && zeroD && s.rayDepth == 0 && !s.inShadow) {
            c.rayType = RayType::Photon;
            return c;
        }

        // Rows 5 and 6: a shaded shadow or transmission hit (traceTransmission sets inShadow, executeMisc.cpp:717).
        // transmissionhitmode (shading.cpp:889-898, no dimension test): "p" copies the attribute opacity and returns,
        // "s" runs the surface only.
        if (s.inShadow) {
            c.rayType = RayType::Shadow;
            c.hitMode = modeOf(s.transmissionHitMode);
            return c;
        }

        // Rows 1 and 2: the camera sees the surface and no ray of its own was traced for it (spec 058, #267): a REYES or z-buffer grid
        // (reyes.cpp, gridShading.cpp), REYES and z-buffer points and curves (SHADING_0D at depth 0), a raytrace cell (a grid of the cell shader).
        // The type is the camera's whatever the shape and whatever the hider (before 058 a grid was None, inferred from its shape, and a
        // 0-D point set from the hider kind). camerahitmode never skips the shaders (PRMan): "p" overwrites Oi with the attribute opacity
        // after them and keeps Ci (GitHub #117).
        if (s.origin == BatchOrigin::CameraVisibility) {
            c.rayType = RayType::Camera;
            c.hitMode = modeOf(s.cameraHitMode);
            return c;
        }

        // A traced ray's hit, 2-D or 0-D, at any depth and in any frame: rows 3, 4, 6 and 7
        //   row 3: a raytrace camera hit (raytracer.cpp:652, depth 0) reads camerahitmode (GitHub #117: it used to read
        //          specularhitmode)
        //   row 4: a secondary hit (depth >= 1, not in shadow), also one traced from a REYES grid, reads specularhitmode;
        //          diffusehitmode is never read (oddity 4)
        //   row 6: an implicit-surface hit is SHADING_2D since #119 (implicitSurface.cpp) and takes rows 3 and 4; the 0-D shape of this
        //          row is the DSO objects' and the points'
        //   row 7: a DSO-object hit (dlobject.cpp) is SHADING_0D since #234 (its interface has no parametrisation, so its u, v and
        //          derivatives are defined as 0): classified as row 6, specularhitmode does not apply to it
        c.rayType = (s.rayDepth == 0) ? RayType::Camera : RayType::Secondary;
        // depth 0 is the camera's: camerahitmode at every dimension (GitHub #117). Deeper: specularhitmode, 2-D only (a 0-D hit, a DSO
        // object's or a point's, reads none)
        if (s.rayDepth == 0)
            c.hitMode = modeOf(s.cameraHitMode);
        else
            c.hitMode = zeroD ? HitMode::Shade : modeOf(s.specularHitMode);
        return c;
    }

} // namespace libshader
