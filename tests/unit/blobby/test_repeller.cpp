/**
 * Project: openRender
 *
 * File: test_repeller.cpp
 *
 * Description:
 *   Unit tests (T078, T079, T080; spec 015-blobby-implicit-surfaces) for
 *   opcode 1003, the repelling ground plane (FR-010).
 *
 *   The profile functions are asserted at every anchor their published
 *   definitions state, and bump() at all three of them, because the C
 *   Application Note #31 serves for that function is corrupted: it reads
 *   `if(r=2.) return 0.;`, an assignment rather than a comparison, so it is
 *   always true and the function would return zero unconditionally --
 *   deleting the bulge term entirely and compiling without a diagnostic. A
 *   transcription that copied the published line would pass a test that
 *   only checked bump(0) and bump(2).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "blobbyRepeller.h"
#include "blobbyTestUtils.h"
#include "geometryHost.h"

#include <string>

using namespace blobbytest;

static const float kEps = 1e-5f;

// ---------------------------------------------------------------------
// T078: bump()
// ---------------------------------------------------------------------
TEST(bump_matches_all_three_of_its_published_anchors) {
    // The polynomial is the lowest-degree one with bump(0) = bump'(0) =
    // bump"(0) = 0, bump(1) = 1 and bump(2) = bump'(2) = bump"(2) = 0.
    ASSERT(fabsf(blobbyBumpProfile(0.0f)) < kEps);
    ASSERT(fabsf(blobbyBumpProfile(1.0f) - 1.0f) < kEps);
    ASSERT(fabsf(blobbyBumpProfile(2.0f)) < kEps);

    // The middle anchor is the one the corrupted guard would break: an
    // implementation that always returned zero passes the outer two.
    ASSERT(blobbyBumpProfile(1.0f) > 0.9f);
}

TEST(bump_is_exactly_zero_outside_zero_to_two) {
    ASSERT(blobbyBumpProfile(-0.5f) == 0.0f);
    ASSERT(blobbyBumpProfile(-100.0f) == 0.0f);
    ASSERT(blobbyBumpProfile(2.5f) == 0.0f);
    ASSERT(blobbyBumpProfile(100.0f) == 0.0f);
}

TEST(bump_is_positive_and_single_peaked_across_its_support) {
    // Rises to its peak at 1 and falls back, with no sign change: the
    // bulge is a bulge.
    float previous = 0;

    for (int i = 1; i <= 100; i++) {
        const float r = i / 100.0f;
        const float value = blobbyBumpProfile(r);

        ASSERT(value >= previous - kEps);
        ASSERT(value >= 0);
        previous = value;
    }

    for (int i = 100; i <= 200; i++) {
        const float r = i / 100.0f;
        const float value = blobbyBumpProfile(r);

        ASSERT(value <= previous + kEps);
        ASSERT(value >= 0);
        previous = value;
    }
}

// ---------------------------------------------------------------------
// T078: ease()
// ---------------------------------------------------------------------
TEST(ease_clamps_at_both_ends_and_is_smooth_between) {
    ASSERT(blobbyEase(-1.0f) == 0.0f);
    ASSERT(blobbyEase(0.0f) == 0.0f);
    ASSERT(fabsf(blobbyEase(0.5f) - 0.5f) < kEps);
    ASSERT(fabsf(blobbyEase(1.0f) - 1.0f) < kEps);
    ASSERT(blobbyEase(2.0f) == 1.0f);
    ASSERT(blobbyEase(100.0f) == 1.0f);

    // Monotone across the interval.
    float previous = 0;

    for (int i = 0; i <= 100; i++) {
        const float value = blobbyEase(i / 100.0f);

        ASSERT(value >= previous - kEps);
        previous = value;
    }
}

// ---------------------------------------------------------------------
// T079: repulsion()
// ---------------------------------------------------------------------
TEST(repulsion_is_zero_at_and_above_the_cutoff_height) {
    const float A = 2.0f, B = 0.05f, C = 0.6f, D = 0.4f;

    ASSERT(blobbyRepulsion(A, A, B, C, D) == 0.0f);
    ASSERT(blobbyRepulsion(A + 0.5f, A, B, C, D) == 0.0f);
    ASSERT(blobbyRepulsion(100.0f, A, B, C, D) == 0.0f);

    // ... and non-zero just below it, so the cut-off is where it is said
    // to be rather than somewhere convenient.
    ASSERT(blobbyRepulsion(A - 0.01f, A, B, C, D) != 0.0f);
}

TEST(repulsion_stays_finite_as_the_height_goes_to_zero) {
    const float A = 2.0f, B = 0.05f, C = 0.6f, D = 0.4f;

    // The barrier term behaves like -B/z, so without the ZCLAMP guard the
    // field would be an infinity right at the ground -- and every vertex
    // downstream of it would inherit that.
    const float probes[] = {0.0f, -1.0f, 1e-9f, 1e-12f};

    for (int i = 0; i < 4; i++) {
        const float value = blobbyRepulsion(probes[i], A, B, C, D);

        ASSERT(value == value);
        ASSERT(value > -1e30f && value < 1e30f);
    }

    // It is a *barrier*: strongly negative near the ground, which is what
    // pushes a blob away from it.
    ASSERT(blobbyRepulsion(1e-9f, A, B, C, D) < -1.0f);
}

TEST(each_shaping_parameter_moves_the_profile_in_its_documented_direction) {
    const float A = 2.0f, B = 0.05f, C = 0.6f, D = 0.4f;

    // A is the cut-off height: raising it extends the field further up.
    ASSERT(blobbyRepulsion(2.5f, A, B, C, D) == 0.0f);
    ASSERT(blobbyRepulsion(2.5f, 3.0f, B, C, D) != 0.0f);

    // B is the barrier sharpness: the field behaves like -B/z, so a larger
    // B is a stronger barrier close to the ground.
    ASSERT(blobbyRepulsion(0.05f, A, 0.2f, C, D) < blobbyRepulsion(0.05f, A, B, C, D));

    // D is the bulge's maximum value: a larger D lifts the field where the
    // bulge lives.
    ASSERT(blobbyRepulsion(C, A, B, C, 1.0f) > blobbyRepulsion(C, A, B, C, D));

    // C is the bulge's peak position: moving it moves where the lift is.
    // At a height that is the peak for one C and off-peak for another, the
    // two differ.
    ASSERT(fabsf(blobbyRepulsion(1.2f, A, B, 1.2f, D) - blobbyRepulsion(1.2f, A, B, 0.4f, D)) > 1e-3f);
}

TEST(the_bulge_actually_appears_in_the_profile) {
    // With a large D and a small B the profile must go positive somewhere:
    // that positive region is the bulge, and it is exactly what the
    // corrupted bump() would delete. Without this the whole repeller would
    // still look plausible -- just a barrier with no lip.
    const float A = 2.0f, B = 0.005f, C = 0.7f, D = 1.0f;
    int sawPositive = 0;

    for (int i = 1; i < 200; i++) {
        if (blobbyRepulsion(i * 0.01f, A, B, C, D) > 0.05f)
            sawPositive = 1;
    }

    ASSERT(sawPositive);
}

TEST(an_invalid_cutoff_height_yields_no_field) {
    // A zero or negative A has no interior, and dividing by it would be
    // the only other outcome.
    ASSERT(blobbyRepulsion(0.5f, 0.0f, 0.05f, 0.6f, 0.4f) == 0.0f);
    ASSERT(blobbyRepulsion(0.5f, -1.0f, 0.05f, 0.6f, 0.4f) == 0.0f);
}

TEST(a_zero_bulge_position_yields_only_the_barrier) {
    // C = 0 would divide by zero inside bump(); the bulge simply drops out
    // and the barrier remains.
    const float value = blobbyRepulsion(0.5f, 2.0f, 0.05f, 0.0f, 0.4f);

    ASSERT(value == value);
    ASSERT(value < 0);
}

// ---------------------------------------------------------------------
// T080: a missing or unreadable depth file
// ---------------------------------------------------------------------
TEST(a_missing_depth_file_is_diagnosed_by_name_and_contributes_nothing) {
    beginCapture();

    CBlobbyRepeller repeller("this-file-does-not-exist.z", NULL, 2.0f, 0.05f, 0.6f, 0.4f);

    ASSERT(!repeller.isValid());

    // The message has to name the file: in a scene with several repellers,
    // "could not read a depth file" is not something an author can act on
    // (FR-031). It also has to be the *opcode's* message -- locateFile
    // reports every path it tries through the same handler, and its trace
    // contains the file name too, so "something was printed that mentions
    // the file" is satisfied even when CODE_NOFILE never fires.
    ASSERT(diagnosticMentions("could not find the repeller's depth file"));
    ASSERT(diagnosticMentions("this-file-does-not-exist.z"));

    float g[3];
    const float P[3] = {0, 1, 0};

    ASSERT(repeller.evaluate(P, g) == 0.0f);
    ASSERT(g[0] == 0 && g[1] == 0 && g[2] == 0);
}

TEST(an_empty_depth_file_name_is_diagnosed_rather_than_searched_for) {
    beginCapture();

    CBlobbyRepeller repeller("", NULL, 2.0f, 0.05f, 0.6f, 0.4f);

    ASSERT(!repeller.isValid());
    ASSERT(diagnosticMentions("has no depth file name"));
    ASSERT(diagnosticMentions("contribute nothing"));
}

TEST(a_file_that_is_not_a_depth_image_is_diagnosed_and_contributes_nothing) {
    beginCapture();

    // A real file that is not a depth map at all. The failure has to be a
    // diagnostic, not a wild read of whatever the header happened to say.
    CBlobbyRepeller repeller("blobbyref.sl", NULL, 2.0f, 0.05f, 0.6f, 0.4f);

    ASSERT(!repeller.isValid());

    // locateFile *succeeds* here and logs the resolution, so a bare
    // "something was printed" check would pass without the opcode ever
    // rejecting the file. Name the rejection.
    ASSERT(diagnosticMentions("blobbyref.sl"));
    ASSERT(diagnosticMentions("contribute nothing"));

    float g[3];
    const float P[3] = {0, 1, 0};

    ASSERT(repeller.evaluate(P, g) == 0.0f);
}

TEST(a_program_containing_an_unloadable_repeller_still_renders) {
    beginCapture();

    // The whole primitive must survive: the repeller contributes zero and
    // the blob it was meant to push is still there (US7 scenario 4).
    CBuilder b;
    const int blob = b.sphere(0, 0, 0);
    const int ground = b.repeller("this-file-does-not-exist.z", 2.0f, 0.05f, 0.6f, 0.4f);
    b.add(std::vector<int>{blob, ground});

    CBlobbyProgram *p = b.build();

    ASSERT(p->isValid());
    ASSERT(diagnosticMentions("could not find the repeller's depth file"));

    const float centre[3] = {0, 0, 0};

    // The blob alone, undisturbed.
    ASSERT(fabsf(p->evaluate(centre) - 1.0f) < 1e-4f);

    CBlobbyMesh *mesh = blobbyPolygonize(p, 0.06f, FALSE);

    ASSERT(mesh != NULL);
    ASSERT(mesh->numTriangles > 0);
    ASSERT(maxSphereDeviation(mesh, 0, 0, 0, (float)lonelyBlobRadius()) < 0.02);

    delete mesh;
    delete p;
}

TEST(a_repeller_makes_the_program_unbounded_even_when_it_did_not_load) {
    beginCapture();

    // The extent rule is about the *declaration*, not about whether the
    // file happened to be there: a program that would be unbounded with a
    // working depth file must not be treated as bounded because the file
    // was missing, or the two cases would extract over different domains.
    CBuilder b;
    const int blob = b.sphere(0, 0, 0);
    const int ground = b.repeller("this-file-does-not-exist.z", 2.0f, 0.05f, 0.6f, 0.4f);
    b.add(std::vector<int>{blob, ground});

    CBlobbyProgram *p = b.build();

    ASSERT(p->hasUnboundedField());

    delete p;
}

// ---------------------------------------------------------------------
// T080: the opcode, evaluated through a program against a real depth file
// ---------------------------------------------------------------------
//
// Every other opcode is exercised through CBlobbyProgram::evaluate. Opcode
// 1003 was not, and that is precisely the seam where both of this feature's
// silent bugs lived: view matrices composed after TIFFClose (a read of
// freed libtiff storage) and an object-to-*camera* transform used where
// object-to-world was meant. Both made every point project outside the map,
// both made the repeller contribute nothing at all, and neither produced a
// diagnostic -- the render just looked like an ordinary blob. An assertion
// that the field is non-zero somewhere kills either one.
//
// The fixture is examples/rib/tests/blobby-ground.z, generated by
// blobby-ground-zfile.rib beside it: an orthographic camera looking
// straight down (camera z = 10 - y) at a ridged ground whose control mesh
// is at y = 0 directly under the world origin. With an identity
// object-to-world a point at object (0, h, 0) is therefore h above the
// ground -- up to the depth map's own quantisation, which the second test
// measures rather than assumes.
// ---------------------------------------------------------------------

static const char *kGroundFile = BLOBBY_TEST_DATA_DIR "/blobby-ground.z";

TEST(a_repeller_evaluated_through_a_program_contributes_a_real_field) {
    beginCapture();

    const float A = 1.5f, B = 0.25f, C = 0.5f, D = 0.6f;

    CBuilder b;
    b.repeller(kGroundFile, A, B, C, D);

    CBlobbyProgram *p = b.build();

    ASSERT(p->isValid());
    // The fixture must actually load. This cannot be "no diagnostics at
    // all": locateFile reports every path it resolves through the same
    // handler, so a successful load is not a silent one. Every failure path
    // in the opcode ends "it will contribute nothing", and that is what has
    // to be absent.
    ASSERT(!diagnosticMentions("contribute nothing"));

    // Above the cut-off the field is exactly zero ...
    const float high[3] = {0, A + 0.5f, 0};
    ASSERT(p->evaluate(high) == 0.0f);

    // ... close to the ground it is the barrier, strongly negative ...
    const float low[3] = {0, 0.05f, 0};
    ASSERT(p->evaluate(low) < -1.0f);

    // ... and between them the bulge lifts it positive. A repeller that
    // contributed nothing could produce none of these three.
    int sawPositive = 0;

    for (int i = 1; i < 60; i++) {
        const float q[3] = {0, i * 0.025f, 0};

        if (p->evaluate(q) > 0.01f)
            sawPositive = 1;
    }

    ASSERT(sawPositive);

    delete p;
}

TEST(the_field_a_repeller_contributes_is_its_profile_at_the_measured_height) {
    beginCapture();

    const float A = 1.5f, B = 0.25f, C = 0.5f, D = 0.6f;

    CBuilder b;
    b.repeller(kGroundFile, A, B, C, D);

    CBlobbyProgram *p = b.build();

    ASSERT(p->isValid());

    // Recover the ground height under the origin from the field itself: the
    // profile is exactly zero at and above A, so the topmost non-zero point
    // sits A above the ground. Bisecting for it calibrates out the depth
    // map's pixel quantisation instead of assuming it away, and the cut-off
    // being findable at all is itself evidence the file was read and
    // projected.
    float lo = -1.0f, hi = 4.0f;

    for (int i = 0; i < 60; i++) {
        const float mid = 0.5f * (lo + hi);
        const float q[3] = {0, mid, 0};

        if (p->evaluate(q) != 0.0f)
            lo = mid;
        else
            hi = mid;
    }

    const float ground = lo - A;

    // The control mesh is at y = 0 under the origin, so the recovered
    // ground must be there too, to within the fixture's own resolution.
    ASSERT(fabsf(ground) < 0.02f);

    // And the field really is the profile, term for term, down through the
    // bulge and into the barrier.
    // The recovered ground is low by a known, tiny amount, and the reason is
    // worth stating because it is not the fixture. The profile ends in
    // 1 - ease(z/A) with ease the cubic smoothstep, and at z = A(1 - d) that
    // factor is 3d^2 - 2d^3. Once 3d^2 falls below float32's gap at 1.0
    // (~6e-8) the factor rounds to exactly zero, so the field cuts off at
    // d ~ 1e-4 *below* A and the bisection above inherits that as an offset
    // of A*d ~ 2e-4. A perfect depth map would show it too.
    //
    // The barrier's own slope B/z^2 then amplifies that offset without bound
    // as the height goes to zero -- 2e-2 by h = 0.05 -- so the sweep starts
    // clear of the ground. The tolerance is set well above the residual it
    // leaves rather than at it: a real defect in this opcode is O(0.1), so
    // nothing is lost by not sitting on a float32 rounding threshold.
    for (int i = 5; i <= 28; i++) {
        const float h = i * 0.05f;
        const float q[3] = {0, ground + h, 0};

        ASSERT(fabsf(p->evaluate(q) - blobbyRepulsion(h, A, B, C, D)) < 3e-3f);
    }

    delete p;
}

TEST(a_repeller_added_to_a_blob_carves_its_underside) {
    beginCapture();

    // What the opcode is for: added to a blob resting on the ground, the
    // barrier removes field underneath and leaves the top untouched, so the
    // blob flattens against the ground rather than sinking through it
    // (US7 scenarios 1 and 2).
    const float A = 0.6f, B = 0.4f, C = 0.25f, D = 0.4f;

    CBuilder b;
    const int blob = b.sphere(0, 0.55f, 0);
    const int ground = b.repeller(kGroundFile, A, B, C, D);
    b.add(std::vector<int>{blob, ground});

    CBlobbyProgram *p = b.build();

    CBuilder plain;
    plain.sphere(0, 0.55f, 0);
    CBlobbyProgram *bare = plain.build();

    ASSERT(p->isValid());
    ASSERT(!diagnosticMentions("contribute nothing"));

    // Underneath, the field is driven well below the plain blob's, and what
    // was inside the surface is now outside it.
    const float below[3] = {0, 0.15f, 0};

    ASSERT(p->evaluate(below) < bare->evaluate(below) - 0.5f);
    ASSERT(bare->evaluate(below) >= BLOBBY_THRESHOLD);
    ASSERT(p->evaluate(below) < BLOBBY_THRESHOLD);

    // Higher up the repeller has faded out, so the two agree exactly -- at
    // a point where the blob's own field is substantial, not merely where
    // both happen to be zero.
    const float above[3] = {0, 0.8f, 0};

    ASSERT(bare->evaluate(above) > 0.5f);
    ASSERT(fabsf(p->evaluate(above) - bare->evaluate(above)) < 1e-6f);

    delete p;
    delete bare;
}

// ---------------------------------------------------------------------
// GitHub #27: the depth file is found through the Geometry host
// ---------------------------------------------------------------------
//
// Geometry may not reach the renderer core (constitution Principle VIII), so the
// repeller asks the installed CGeometryHost for its depth file, as the renderer
// finds a texture. A host that maps a name the file system does not know onto the
// fixture proves the lookup goes through the host; the cases above run with no
// host installed and keep testing the fallback (the name as written).
namespace {
    class CMappingHost : public CGeometryHost {
        public:
            std::string asked;
            CObject *capture(const CObject *, CAttributes *, CXform *) override { return NULL; }
            CObject *expand(const CObject *, CAttributes *) override { return NULL; }
            void releaseAtFrameEnd(CFrameResource *) override {}
            void expandDelayedObject(CDelayedObject *) override {}
            void expandDelayedInstance(CDelayedInstance *) override {}
            int findCoordinateSystem(const char *, const float *&, const float *&, ECoordinateSystem &) override { return FALSE; }
            int locateTextureFile(char *result, const char *name) override {
                asked = name;
                if (strcmp(name, "ground-on-the-texture-path.z") != 0)
                    return FALSE;
                strcpy(result, BLOBBY_TEST_DATA_DIR "/blobby-ground.z");
                return TRUE;
            }
    };
} // namespace

TEST(the_depth_file_is_found_through_the_geometry_host) {
    beginCapture();

    CMappingHost host;
    setGeometryHost(&host);
    CBlobbyRepeller found("ground-on-the-texture-path.z", NULL, 1.5f, 0.25f, 0.5f, 0.6f);
    CBlobbyRepeller missing("not-on-the-texture-path.z", NULL, 1.5f, 0.25f, 0.5f, 0.6f);
    setGeometryHost(NULL);

    ASSERT(found.isValid());
    ASSERT(!missing.isValid());
    ASSERT(host.asked == "not-on-the-texture-path.z");
    ASSERT(diagnosticMentions("could not find the repeller's depth file \"not-on-the-texture-path.z\""));
}

int main() {
    printf("=== Blobby Repelling Ground Plane Tests (T078, T079, T080) ===\n\n");

    run_test_bump_matches_all_three_of_its_published_anchors();
    run_test_bump_is_exactly_zero_outside_zero_to_two();
    run_test_bump_is_positive_and_single_peaked_across_its_support();
    run_test_ease_clamps_at_both_ends_and_is_smooth_between();
    run_test_repulsion_is_zero_at_and_above_the_cutoff_height();
    run_test_repulsion_stays_finite_as_the_height_goes_to_zero();
    run_test_each_shaping_parameter_moves_the_profile_in_its_documented_direction();
    run_test_the_bulge_actually_appears_in_the_profile();
    run_test_an_invalid_cutoff_height_yields_no_field();
    run_test_a_zero_bulge_position_yields_only_the_barrier();
    run_test_a_missing_depth_file_is_diagnosed_by_name_and_contributes_nothing();
    run_test_an_empty_depth_file_name_is_diagnosed_rather_than_searched_for();
    run_test_a_file_that_is_not_a_depth_image_is_diagnosed_and_contributes_nothing();
    run_test_a_program_containing_an_unloadable_repeller_still_renders();
    run_test_a_repeller_makes_the_program_unbounded_even_when_it_did_not_load();
    run_test_a_repeller_evaluated_through_a_program_contributes_a_real_field();
    run_test_the_field_a_repeller_contributes_is_its_profile_at_the_measured_height();
    run_test_a_repeller_added_to_a_blob_carves_its_underside();
    run_test_the_depth_file_is_found_through_the_geometry_host();

    REPORT("Results");

    return tests_failed > 0 ? 1 : 0;
}
