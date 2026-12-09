# Shared raster-path unit tests (spec 039, T144).
#
# Raster_QuadDepthRange: rasterQuadDepth() (src/ri/hiders/rasterEdge.h), the one depth
# interpolation the reyes and zbuffer quad paths share, never returns a depth outside the
# quad's vertex-depth range, and returns exactly the corners' depth on a constant-depth quad.
# Without the clamp, the bilinear form rounds one ulp below the corners on x86-64 (GCC 13), and
# the reyes opacity cull then drops a grid that would win an exact tie (GitHub #62 family,
# validation.md T143). Header-only: no library is linked.
add_executable(test_raster_depth test_raster_depth.cpp)
target_compile_features(test_raster_depth PRIVATE cxx_std_20)
target_include_directories(test_raster_depth PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/hiders)
add_test(NAME Raster_QuadDepthRange COMMAND test_raster_depth)
set_tests_properties(Raster_QuadDepthRange PROPERTIES TIMEOUT 60 LABELS "unit;determinism")

# Raster_OcclusionCullerMaxDepth: COcclusionCuller::touchNode() keeps every node at the maximum of
# its children, so the maximum opaque depth the reyes and zbuffer hiders cull against is never
# nearer than a live sample (GitHub #63). A first case where a group's last leaf to move nearer is
# not its farthest, then random nearer-only updates checked against the farthest leaf after each.
add_executable(test_occlusion_culler test_occlusion_culler.cpp)
target_compile_features(test_occlusion_culler PRIVATE cxx_std_20)
target_include_directories(test_occlusion_culler PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/hiders)
target_link_libraries(test_occlusion_culler PRIVATE ribRender openrendercommon)
add_test(NAME Raster_OcclusionCullerMaxDepth COMMAND test_occlusion_culler)
set_tests_properties(Raster_OcclusionCullerMaxDepth PROPERTIES TIMEOUT 60 LABELS "unit;determinism")

# Raster_QuadEdgeDegenerate: the quad coverage test of the reyes and zbuffer hiders accepts a sample
# inside a pole-like micropolygon whose two pole vertices are a few ulps apart (the sphere's pole row
# is not one point after projection), whichever way the gap points and the quad winds, and still
# rejects samples outside it, a needle's extension included (GitHub #57). Header-only.
add_executable(test_raster_edge test_raster_edge.cpp)
target_compile_features(test_raster_edge PRIVATE cxx_std_20)
target_include_directories(test_raster_edge PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/hiders)
add_test(NAME Raster_QuadEdgeDegenerate COMMAND test_raster_edge)
set_tests_properties(Raster_QuadEdgeDegenerate PROPERTIES TIMEOUT 60 LABELS "unit;determinism")

# Hiders_ReyesBucketBoundCoversCoC (spec 031, lens phase, FR-031): the depth-of-field expansion of the bucket bound and of a
# grid's bound (reyesLensBounds.h, the seam reyes.cpp and this test both call) covers every vertex scattered by the lens
# points on the unit circle, for boxes on both sides of the focal plane, spanning it, reaching the eye plane (the clamp)
# and reaching infinity. Renderer build (links ribRender like Raster_OcclusionCullerMaxDepth); state/camera.h is inline.
add_executable(test_reyes_lens_bounds test_reyes_lens_bounds.cpp)
target_compile_features(test_reyes_lens_bounds PRIVATE cxx_std_20)
target_include_directories(test_reyes_lens_bounds PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/state)
target_link_libraries(test_reyes_lens_bounds PRIVATE ribRender openrendercommon)
add_test(NAME Hiders_ReyesBucketBoundCoversCoC COMMAND test_reyes_lens_bounds)
set_tests_properties(Hiders_ReyesBucketBoundCoversCoC PROPERTIES TIMEOUT 60 LABELS "hiders;unit")

# Hiders_ReyesGridShadeRace (GitHub #127): ThreadSanitizer finds no data race on a REYES grid (its flags and vertex data)
# when several threads draw a grid one of them is shading. Only in an OPENRENDER_TSAN tree: elsewhere the test would pass
# without checking anything. Timing dependent (see the script): a pass is evidence, and it fails on the unfixed tree.
if(OPENRENDER_TSAN)
    add_test(NAME Hiders_ReyesGridShadeRace
        COMMAND ${CMAKE_COMMAND}
            -DORENDER=$<TARGET_FILE:orender>
            -DDISPLAYDIR=$<TARGET_FILE_DIR:file>
            -DSHADERDIR=${CMAKE_BINARY_DIR}/shaders
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/grid_race_work
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_reyes_grid_race.cmake)
    set_tests_properties(Hiders_ReyesGridShadeRace PROPERTIES TIMEOUT 600
        LABELS "hiders;tsan"
        ENVIRONMENT "ORENDERHOME=${CMAKE_SOURCE_DIR}")
endif()

# Hiders_ReyesShadedFlagsAtomic (GitHub #112): shadeGrid and shadeStrata never write RASTER_TRANSPARENT, RASTER_MATTE or
# RASTER_LOD into grid->flags while RASTER_UNSHADED is still set. A thread that dispatches on that intermediate value
# lands on a `break;` of the draw switch and the grid is missing from its bucket (a layer of alpha lost in a few
# pixels, only under thread contention). A source check: the window cannot be forced from a render.
add_test(NAME Hiders_ReyesShadedFlagsAtomic
    COMMAND ${CMAKE_COMMAND} -DREYES_CPP=${CMAKE_SOURCE_DIR}/src/ri/hiders/reyes.cpp -P ${CMAKE_CURRENT_SOURCE_DIR}/check_reyes_shade_flags.cmake)
set_tests_properties(Hiders_ReyesShadedFlagsAtomic PROPERTIES TIMEOUT 60 LABELS "hiders;unit")

# Raster_ShadedFlagsPublish (GitHub #112): CRasterGrid::publishShaded makes the result bits of shading visible in the same store that
# clears RASTER_UNSHADED, so a thread that dispatches on grid->flags never sees RASTER_UNSHADED with RASTER_TRANSPARENT, RASTER_MATTE or
# RASTER_LOD (a value the draw switch has no function for). A writer publishes 20000 grids against three unlocked readers. It
# cannot be built on the tree before the fix (no publishShaded); Hiders_ReyesShadedFlagsAtomic is the check that is red there.
add_executable(test_raster_shaded_flags test_raster_shaded_flags.cpp)
target_compile_features(test_raster_shaded_flags PRIVATE cxx_std_20)
target_include_directories(test_raster_shaded_flags PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/state)
target_link_libraries(test_raster_shaded_flags PRIVATE ribRender openrendercommon Threads::Threads)
add_test(NAME Raster_ShadedFlagsPublish COMMAND test_raster_shaded_flags)
set_tests_properties(Raster_ShadedFlagsPublish PROPERTIES TIMEOUT 120 LABELS "hiders;unit")
