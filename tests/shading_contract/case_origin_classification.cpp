/**
 * tests/shading_contract/case_origin_classification.cpp
 *
 * ShadingContract_OriginClassification (spec 058, GitHub #267; FR-004 to FR-006, SC-003, SC-007; research R8.1).
 *
 * classifyShading() after the change reads the producer's STATED origin (libshader::BatchOrigin), not the hider kind: the same origin gives the
 * same class on every shape and for every hider, and the origin alone separates a camera grid from a displacement pass. This case calls the
 * classifier over the whole input space the contract names (contracts/classification.md) and compares each answer with the contract's rule table,
 * written out by hand below (expectedClass(): the test never computes an expectation with the function it tests). For each of the four origins,
 * the three shapes (SHADING_2D_GRID, SHADING_2D, SHADING_0D), the displacement passes (0, TRUE, 3), ray depth 0 and 1, in and out of a shadow,
 * hook on and off and both values of each of the three hit modes (3456 situations), it asserts:
 *   - the answer equals the table (rules 1 to 8);
 *   - invariant 1, shape independence: the grid and the 2-D span always agree, and the 0-D batch agrees with them except for rule 4 (a photon
 *     emission point) and rule 8's hit mode (a 0-D secondary hit reads no hit mode); CameraVisibility has no exception;
 *   - invariant 2, no hider-kind input: ShadingSituation has no `rasterHider` (a requires-expression);
 *   - invariant 3, origin dependence: a CameraVisibility grid is Camera/Full, a Displacement grid with displaceOnly TRUE or 3 is None/DisplaceOnly
 *     or DisplaceEstimate;
 *   - invariant 4, the default: a situation with its origin left at the default is None, Shade, Full, the transport from the hook, for every
 *     shape, depth, shadow state, hook state and hit mode with displaceOnly 0;
 *   - invariant 5, the unchanged rows: for a TracedRay (2-D or 0-D) and for a Displacement pass, the class equals what the classifier at the
 *     starting tree gave with rasterHider false (an in-test copy of its rules, oldClassify());
 *   - invariant 6, the values: (int)RayType::None == 0 and (int)BatchOrigin::None == 0.
 *
 * Red on the starting tree: a build failure (libshader::BatchOrigin and ShadingSituation::origin do not exist). Its target is registered only with
 * -DOPENRENDER_058_RED_TESTS=ON until the source change (it is registered unconditionally since).
 */
#include <cstdio>
#include <type_traits>

#include "case_common.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/situation.h"

using namespace openrender::shading;
using libshader::BatchOrigin;

// invariant 6
static_assert((int)RayType::None == 0, "RayType::None must stay 0: a batch the producer leaves alone is a no-ray batch");
static_assert((int)BatchOrigin::None == 0, "BatchOrigin::None must be 0: an undeclared batch is a no-ray batch");

// invariant 2: no member names the hider or whether it rasterises
template <class T> concept HasRasterHider = requires(T t) { t.rasterHider; };
static_assert(!HasRasterHider<libshader::ShadingSituation>, "ShadingSituation must not carry the hider kind (FR-005)");

namespace {

    HitMode modeOf(char c) { return c == 'p' ? HitMode::Primitive : HitMode::Shade; }

    // The contract's table (contracts/classification.md, "Rules, in order"), written out by hand
    libshader::ShadingClass expectedClass(const libshader::ShadingSituation &s) {
        libshader::ShadingClass c{RayType::None, HitMode::Shade, TransportMode::Radiance, ShadingPass::Full};
        // rule 1, 2: the displacement passes
        if (s.displaceOnly == 3) {
            c.pass = ShadingPass::DisplaceEstimate;
            return c;
        }
        if (s.displaceOnly != 0) {
            c.pass = ShadingPass::DisplaceOnly;
            return c;
        }
        c.transport = s.illuminationHook ? TransportMode::Importance : TransportMode::Radiance;
        // rule 3: no origin, or a displacement origin with no pass (never stated by the producer): a no-ray batch
        if (s.origin == BatchOrigin::None || s.origin == BatchOrigin::Displacement)
            return c;
        const bool zeroD = s.dim == (int)SHADING_0D;
        // rule 4: photon emission: a traced ray, the hook on, a 0-D point at depth 0 outside a shadow
        if (s.origin == BatchOrigin::TracedRay && s.illuminationHook && zeroD && s.rayDepth == 0 && !s.inShadow) {
            c.rayType = RayType::Photon;
            return c;
        }
        // rule 5: in a shadow
        if (s.inShadow) {
            c.rayType = RayType::Shadow;
            c.hitMode = modeOf(s.transmissionHitMode);
            return c;
        }
        // rule 6: the camera sees it with no ray of its own
        if (s.origin == BatchOrigin::CameraVisibility) {
            c.rayType = RayType::Camera;
            c.hitMode = modeOf(s.cameraHitMode);
            return c;
        }
        // rules 7, 8: a traced ray
        if (s.rayDepth == 0) {
            c.rayType = RayType::Camera;
            c.hitMode = modeOf(s.cameraHitMode);
            return c;
        }
        c.rayType = RayType::Secondary;
        c.hitMode = zeroD ? HitMode::Shade : modeOf(s.specularHitMode);
        return c;
    }

    // The classifier of the starting tree (spec 029), copied: its inputs are the same plus `rasterHider`, which this case holds false
    struct SOld {
            int dim, displaceOnly, inShadow, rayDepth;
            bool illuminationHook, rasterHider;
            char cameraHitMode, specularHitMode, transmissionHitMode;
    };
    libshader::ShadingClass oldClassify(const SOld &s) {
        libshader::ShadingClass c{RayType::None, HitMode::Shade, TransportMode::Radiance, ShadingPass::Full};
        if (s.displaceOnly == 3) {
            c.pass = ShadingPass::DisplaceEstimate;
            return c;
        }
        if (s.displaceOnly != 0) {
            c.pass = ShadingPass::DisplaceOnly;
            return c;
        }
        const bool zeroD = (s.dim == (int)SHADING_0D);
        c.transport = s.illuminationHook ? TransportMode::Importance : TransportMode::Radiance;
        if (s.illuminationHook && zeroD && s.rayDepth == 0 && !s.inShadow) {
            c.rayType = RayType::Photon;
            return c;
        }
        if (s.inShadow) {
            c.rayType = RayType::Shadow;
            c.hitMode = modeOf(s.transmissionHitMode);
            return c;
        }
        if (s.dim == (int)SHADING_2D_GRID) {
            c.hitMode = modeOf(s.cameraHitMode);
            return c;
        }
        if (s.rasterHider && zeroD && s.rayDepth == 0) {
            c.hitMode = modeOf(s.cameraHitMode);
            return c;
        }
        c.rayType = (s.rayDepth == 0) ? RayType::Camera : RayType::Secondary;
        if (s.rayDepth == 0)
            c.hitMode = modeOf(s.cameraHitMode);
        else
            c.hitMode = zeroD ? HitMode::Shade : modeOf(s.specularHitMode);
        return c;
    }

    bool same(const libshader::ShadingClass &a, const libshader::ShadingClass &b) {
        return a.rayType == b.rayType && a.hitMode == b.hitMode && a.transport == b.transport && a.pass == b.pass;
    }

    const char *rayTypeName(RayType t) {
        switch (t) {
            case RayType::None: return "None";
            case RayType::Camera: return "Camera";
            case RayType::Secondary: return "Secondary";
            case RayType::Shadow: return "Shadow";
            case RayType::Photon: return "Photon";
        }
        return "?";
    }

    const BatchOrigin kOrigins[] = {BatchOrigin::None, BatchOrigin::CameraVisibility, BatchOrigin::TracedRay, BatchOrigin::Displacement};
    const char *originName(BatchOrigin o) {
        switch (o) {
            case BatchOrigin::None: return "None";
            case BatchOrigin::CameraVisibility: return "CameraVisibility";
            case BatchOrigin::TracedRay: return "TracedRay";
            case BatchOrigin::Displacement: return "Displacement";
        }
        return "?";
    }
    const int kDims[] = {(int)SHADING_2D_GRID, (int)SHADING_2D, (int)SHADING_0D};
    const char kModes[] = {'s', 'p'};

    libshader::ShadingSituation make(BatchOrigin origin, int dim, int displaceOnly, int inShadow, int depth, bool hook, char cam, char spec, char trans) {
        libshader::ShadingSituation s{};
        s.dim = dim;
        s.displaceOnly = displaceOnly;
        s.inShadow = inShadow;
        s.rayDepth = depth;
        s.illuminationHook = hook;
        s.cameraHitMode = cam;
        s.specularHitMode = spec;
        s.transmissionHitMode = trans;
        s.origin = origin;
        return s;
    }

} // namespace

int caseOriginClassification() {
    // the default of the new member
    {
        libshader::ShadingSituation s{};
        CT_EXPECT(s.origin == BatchOrigin::None);
    }

    long situations = 0;
    for (const BatchOrigin origin : kOrigins)
        for (const int displaceOnly : {0, 1, 3})
            for (const int inShadow : {0, 1})
                for (const int depth : {0, 1})
                    for (const bool hook : {false, true})
                        for (const char cam : kModes)
                            for (const char spec : kModes)
                                for (const char trans : kModes) {
                                    libshader::ShadingClass byDim[3];
                                    int d = 0;
                                    for (const int dim : kDims) {
                                        const libshader::ShadingSituation s = make(origin, dim, displaceOnly, inShadow, depth, hook, cam, spec, trans);
                                        const libshader::ShadingClass got = libshader::classifyShading(s);
                                        const libshader::ShadingClass want = expectedClass(s);
                                        ++situations;
                                        if (!same(got, want))
                                            fprintf(stderr, "  origin %s dim %d displaceOnly %d shadow %d depth %d hook %d modes %c%c%c: got %s/%d/%d/%d, expected %s/%d/%d/%d\n", originName(origin), dim,
                                                    displaceOnly, inShadow, depth, (int)hook, cam, spec, trans, rayTypeName(got.rayType), (int)got.hitMode, (int)got.transport, (int)got.pass,
                                                    rayTypeName(want.rayType), (int)want.hitMode, (int)want.transport, (int)want.pass);
                                        CT_EXPECT(same(got, want));
                                        byDim[d++] = got;

                                        // invariant 4: the default origin is a no-ray batch
                                        if (origin == BatchOrigin::None && displaceOnly == 0) {
                                            CT_EXPECT(got.rayType == RayType::None && got.hitMode == HitMode::Shade && got.pass == ShadingPass::Full);
                                            CT_EXPECT(got.transport == (hook ? TransportMode::Importance : TransportMode::Radiance));
                                        }
                                        // invariant 5: the rows that do not change
                                        if ((origin == BatchOrigin::TracedRay && dim != (int)SHADING_2D_GRID) || (origin == BatchOrigin::Displacement && displaceOnly != 0)) {
                                            const libshader::ShadingClass old = oldClassify({dim, displaceOnly, inShadow, depth, hook, false, cam, spec, trans});
                                            CT_EXPECT(same(got, old));
                                        }
                                    }
                                    // invariant 1: shape independence (displaceOnly 0: a pass is the same for every shape by construction)
                                    CT_EXPECT(same(byDim[0], byDim[1])); // the grid and the 2-D span always agree
                                    const bool photonPoint = origin == BatchOrigin::TracedRay && hook && depth == 0 && !inShadow && displaceOnly == 0;
                                    const bool secondaryZeroD = origin == BatchOrigin::TracedRay && depth >= 1 && !inShadow && displaceOnly == 0;
                                    if (!photonPoint && !secondaryZeroD)
                                        CT_EXPECT(same(byDim[0], byDim[2])); // the 0-D batch agrees except for rule 4 and rule 8's hit mode
                                    else if (photonPoint)
                                        CT_EXPECT(byDim[2].rayType == RayType::Photon && byDim[0].rayType == RayType::Camera);
                                    else {
                                        CT_EXPECT(byDim[2].rayType == byDim[0].rayType && byDim[2].transport == byDim[0].transport && byDim[2].pass == byDim[0].pass);
                                        CT_EXPECT(byDim[2].hitMode == HitMode::Shade); // a 0-D secondary hit reads no hit mode
                                    }
                                }
    printf("  %ld situations classified\n", situations);

    // invariant 3: origin dependence: the origin alone separates a camera grid from a displacement pass
    for (const bool hook : {false, true}) {
        const libshader::ShadingClass cam = libshader::classifyShading(make(BatchOrigin::CameraVisibility, (int)SHADING_2D_GRID, 0, 0, 0, hook, 's', 's', 'p'));
        CT_EXPECT(cam.rayType == RayType::Camera && cam.pass == ShadingPass::Full);
        const libshader::ShadingClass disp = libshader::classifyShading(make(BatchOrigin::Displacement, (int)SHADING_2D_GRID, 1, 0, 0, hook, 's', 's', 'p'));
        CT_EXPECT(disp.rayType == RayType::None && disp.pass == ShadingPass::DisplaceOnly);
        const libshader::ShadingClass est = libshader::classifyShading(make(BatchOrigin::Displacement, (int)SHADING_2D_GRID, 3, 0, 0, hook, 's', 's', 'p'));
        CT_EXPECT(est.rayType == RayType::None && est.pass == ShadingPass::DisplaceEstimate);
        // with the hook on a camera point set is Camera with Importance, never Photon (CameraVisibility has no exception to shape independence)
        const libshader::ShadingClass pts = libshader::classifyShading(make(BatchOrigin::CameraVisibility, (int)SHADING_0D, 0, 0, 0, hook, 's', 's', 'p'));
        CT_EXPECT(pts.rayType == RayType::Camera);
        CT_EXPECT(pts.transport == (hook ? TransportMode::Importance : TransportMode::Radiance));
    }
    return contract_test::finish();
}
