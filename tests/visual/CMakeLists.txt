# Visual regression tests for openRender.
#
# Each test:
#   1. Runs orender on a RIB scene from examples/rib/tests/
#   2. Compares the output TIF against a reference in examples/rib/tests/references/
#   3. Fails if any RGB pixel channel differs by more than VISUAL_THRESHOLD (default 3/255)
#
# Tests are labelled "visual;regression" so they can be run separately:
#   ctest -L visual --output-on-failure
#
# Reference images must already exist in examples/rib/tests/references/.
# To regenerate references, render each scene manually and copy the output there.

# No cmake_minimum_required() here on purpose: this file is only ever reached
# through add_subdirectory(), and a subdirectory call would reset the policy
# stack, overriding the tiered floor set in the top-level CMakeLists.txt.

# Block-average threshold (0–255).
# Each 8×8 block's average color is compared; a block fails if any RGB channel
# average differs by more than this value. Stochastic edge noise of ±100 per pixel
# averages down to ±100/64 ≈ ±1.6 per block.
# Complex scenes (spotlight, camera-dof, motion blur) exhibit higher inter-run
# variance (up to ~19 per block) due to stochastic sampling of cone lights and DoF.
# Threshold of 20 catches real shading regressions (50+ block diff) while
# tolerating observed stochastic noise across all test scenes.
set(VISUAL_THRESHOLD 20)

# ---------------------------------------------------------------------------
# Comparison tool
# ---------------------------------------------------------------------------
find_package(TIFF REQUIRED)

add_executable(test_visual_render test_visual_render.cpp)
target_link_libraries(test_visual_render PRIVATE TIFF::TIFF)
target_compile_features(test_visual_render PRIVATE cxx_std_20)

# Radial-energy-histogram CLI tool (FR-009): validates depth-of-field lens
# sampling uniformity. Not wired into ctest — invoked manually against
# rendered DoF scenes (see quickstart.md).
add_executable(test_radial_histogram test_radial_histogram.cpp)
target_link_libraries(test_radial_histogram PRIVATE TIFF::TIFF)
target_compile_features(test_radial_histogram PRIVATE cxx_std_20)

# Seam-metric CLI tool (spec 021, deferred CSG evaluation): measures rendered
# solids against analytic expectations -- clear/solid regions and seam radii,
# edge and region comparisons, chromaticity, projected intersection curves,
# enclosed see-through holes and luminance ratios. Run by add_csg_metric_test()
# below; `test_csg_seam_metric --help` documents every mode.
add_executable(test_csg_seam_metric test_csg_seam_metric.cpp)
target_link_libraries(test_csg_seam_metric PRIVATE TIFF::TIFF PNG::PNG)
target_compile_features(test_csg_seam_metric PRIVATE cxx_std_20)

# Cross-hider (reyes vs. raytrace) parity test driver (spec 008). Renders
# both hider variants of a scene and diffs their fresh outputs against each
# other (no static reference — see test_hider_parity.cpp header comment).
add_executable(test_hider_parity test_hider_parity.cpp)
target_link_libraries(test_hider_parity PRIVATE TIFF::TIFF)
target_compile_features(test_hider_parity PRIVATE cxx_std_20)

# Depth-output determinism driver (fix/stochastic-depthfilter-race): renders a
# scene several times and requires its float z output to be bit-identical across
# runs, with no pixel above C_INFINITY. Run by add_depth_determinism_test().
add_executable(test_depth_determinism test_depth_determinism.cpp)
target_link_libraries(test_depth_determinism PRIVATE TIFF::TIFF)
target_compile_features(test_depth_determinism PRIVATE cxx_std_20)

# Exact pixel read-back driver for probe shaders that encode a query result in
# their colour (spec 039, SamplingOption_Rsl*).
add_executable(test_pixel_probe test_pixel_probe.cpp)
target_link_libraries(test_pixel_probe PRIVATE TIFF::TIFF)
target_compile_features(test_pixel_probe PRIVATE cxx_std_20)

# Surface orientation driver (GitHub #228): counts the opaque green, red and blue pixels of an orient_probe render.
add_executable(test_orient_probe test_orient_probe.cpp)
target_link_libraries(test_orient_probe PRIVATE TIFF::TIFF)
target_compile_features(test_orient_probe PRIVATE cxx_std_20)

# ShadingInterpolation driver (GitHub #204): plateaus of "constant" and the ramp of "smooth".
add_executable(test_dof_shading_rate test_dof_shading_rate.cpp)
target_compile_features(test_dof_shading_rate PRIVATE cxx_std_20)

# Pixel filter support driver (GitHub #383): nothing beyond the filter's radius reaches a pixel.
add_executable(test_filter_support test_filter_support.cpp)
target_link_libraries(test_filter_support PRIVATE TIFF::TIFF)
target_compile_features(test_filter_support PRIVATE cxx_std_20)

add_executable(test_shading_interpolation test_shading_interpolation.cpp)
target_link_libraries(test_shading_interpolation PRIVATE TIFF::TIFF)
target_compile_features(test_shading_interpolation PRIVATE cxx_std_20)

# Two-render comparison driver (spec 039, Phase 5): bit-identical or different.
add_executable(test_render_compare test_render_compare.cpp)
target_link_libraries(test_render_compare PRIVATE TIFF::TIFF)
target_compile_features(test_render_compare PRIVATE cxx_std_20)

add_executable(test_depth_analytic test_depth_analytic.cpp)
target_link_libraries(test_depth_analytic PRIVATE TIFF::TIFF)
target_compile_features(test_depth_analytic PRIVATE cxx_std_20)

# FR-011/SC-006 manual-only JIT-vs-interpreter performance comparison driver
# (spec 011-jit-opcode-parity, research.md D4). No TIFF dependency — timing
# only, no pixel comparison.
# Photon-map driver for the photon hider's no-argument solar() form
# (fix/photon-solar0-stale, GitHub #52): renders three light orders and checks
# the global maps they write. No image comparison. Run by the PhotonSolar0_*
# tests below.
add_executable(test_photon_solar0 test_photon_solar0.cpp)
target_compile_features(test_photon_solar0 PRIVATE cxx_std_20)

add_executable(test_perf_compare test_perf_compare.cpp)
target_compile_features(test_perf_compare PRIVATE cxx_std_20)

# ---------------------------------------------------------------------------
# Environment common to all visual tests
# ---------------------------------------------------------------------------
# Every path below resolves inside the source tree or the build tree. Nothing
# points at openrender/ -- that is the gitignored deploy tree, populated only by
# `cmake --install`, so on a fresh clone it does not exist. The suite used to
# depend on it for three things, and failed wholesale without it:
#
#   .orenderrc  supplied Format 640 480 1 and PixelSamples 2 2. 47 of 206 scenes
#               declare no Format and 155 no PixelSamples, so they inherited
#               these -- and rendered at the wrong size or sampling without them.
#               Now served from tests/visual/orenderrc, which is tracked, via a
#               private ORENDERHOME below.
#   displays/   held the .dsply display drivers. Those are built in the build
#               tree, four separate target directories; addressed by generator
#               expression so it works under any generator and any platform's
#               module naming.
#   geometry/   an install-time copy of the tracked geometry/ at the source root
#               (verified identical, 8 files). No test scene uses a Geometry
#               statement today, so this only keeps the search path well formed.
#
# A deploy tree built on one platform also carries that platform's binaries, so
# pointing tests at it made a macOS checkout unusable on Linux even when present.
set(VISUAL_RC_HOME ${CMAKE_BINARY_DIR}/tests/visual/_home)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/orenderrc
               ${VISUAL_RC_HOME}/.orenderrc COPYONLY)

set(VISUAL_DISPLAY_PATH "$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>")
if(HAVE_OPENEXR)
    set(VISUAL_DISPLAY_PATH "${VISUAL_DISPLAY_PATH}:$<TARGET_FILE_DIR:openexr>")
endif()

# The build tree, and only the build tree. shaders/CMakeLists.txt compiles every
# .sl into ${CMAKE_BINARY_DIR}/shaders as part of the normal build, so the suite
# runs from a clean clone after `cmake --build` alone -- no `cmake --install`,
# and no dependency on the gitignored openrender/ deploy tree, whose objects
# also carried whichever platform produced them.
set(VISUAL_ENV
    "SHADERS=${OPENRENDER_TEST_SHADERPATH}"
    "ORENDERHOME=${VISUAL_RC_HOME}"
    "DISPLAYS=${VISUAL_DISPLAY_PATH}"
    "GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry"
    # Where a scene's own texture and depth-file fixtures live, alongside
    # the .rib that uses them. Added for spec 015's repelling-ground-plane
    # scenes, which read examples/rib/tests/blobby-ground.z; it only
    # extends a search path, so no existing scene changes behaviour.
    # tests/unit/image_input/fixtures is also searched -- spec 020's
    # unbaked-source parity scenes reference spec 018's fixtures
    # (large_rgb8.png/large_rgb.exr/large.hdr) directly, with no bake
    # step and thus no copy under examples/rib/tests; a fresh
    # /speckit.analyze pass (spec 020, findings F1/F2) found this
    # directory was never searched by any suite before, which would have
    # made every one of those scenes fail on a search-path miss, not a
    # real feature regression. tests/unit/texture_tile/fixtures is
    # searched too -- T011's unbaked-nonpot parity test references
    # nonpot_rgb.png (T002b), which lives there, not under
    # tests/unit/image_input/fixtures.
    "TEXTURES=${CMAKE_SOURCE_DIR}/examples/rib/tests:${CMAKE_SOURCE_DIR}/tests/unit/image_input/fixtures:${CMAKE_SOURCE_DIR}/tests/unit/texture_tile/fixtures"
)

# ---------------------------------------------------------------------------
# Helper macro: register one visual regression test
#
# Arguments:
#   SCENE_NAME   — test identifier (used as CTest name suffix and for scratch dir)
#   RIB_FILE     — path to the .rib scene (relative to CMAKE_SOURCE_DIR)
#   OUTPUT_TIF   — filename the RIB's Display statement writes (relative to CWD)
#   REF_TIF      — reference filename in examples/rib/tests/references/
#   THRESHOLD    — (optional) per-scene threshold override; defaults to VISUAL_THRESHOLD
#   EXTRA_ARGS   — (optional) extra orender CLI flags (e.g. "-t:1"), for a
#                  scene that can't take Option "limits" "numthreads" [1]
#                  itself because it must stay byte-identical to an existing
#                  example scene (spec 017 quadlight/spherelight closure)
# ---------------------------------------------------------------------------
macro(add_visual_test SCENE_NAME RIB_FILE OUTPUT_TIF REF_TIF)
    if(${ARGC} GREATER 4)
        set(_thresh ${ARGV4})
    else()
        set(_thresh ${VISUAL_THRESHOLD})
    endif()
    if(${ARGC} GREATER 5)
        set(_extra_args ${ARGV5})
    else()
        set(_extra_args "")
    endif()

    # The list of the scenes this macro registers, for tests/rib_binary (spec 073, RibBinary_Visual_<scene>): names only, read back there
    set_property(GLOBAL APPEND PROPERTY OPENRENDER_VISUAL_SCENES "${SCENE_NAME}")

    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${SCENE_NAME})
    file(MAKE_DIRECTORY ${_scratch})

    add_test(NAME Visual_${SCENE_NAME}
        COMMAND test_visual_render
            $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/${RIB_FILE}
            ${OUTPUT_TIF}
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/references/${REF_TIF}
            ${_thresh}
            ${_extra_args}
        WORKING_DIRECTORY ${_scratch}
    )

    set_tests_properties(Visual_${SCENE_NAME} PROPERTIES
        TIMEOUT        360
        LABELS         "visual;regression"
        ENVIRONMENT    "${VISUAL_ENV}"
        DEPENDS        orender
    )

    # Collect the JIT scenes so the end of this file can disable them when the
    # build has no LLVM JIT.  Those scenes set
    #   Attribute "shade" "shaderformat" ["slo"]
    # and compare against their .rslo counterpart's reference image.  Without
    # the JIT, getShader() (src/ri/render/rendererFiles.cpp) falls back to .rslo, so
    # the test renders through the interpreter and matches that same reference
    # exactly -- a guaranteed pass that exercises no JIT code at all.  Keyed off
    # the name suffix rather than a hand-kept list so a newly added -slo scene
    # is covered automatically.
    if("${SCENE_NAME}" MATCHES "-slo$")
        list(APPEND OPENRENDER_SLO_VISUAL_TESTS Visual_${SCENE_NAME})
        # the list is consumed once, below; a scene registered after that point (an included file) is gated here instead (GitHub #281)
        if(NOT OPENRENDER_HAVE_LLVM)
            set_tests_properties(Visual_${SCENE_NAME} PROPERTIES DISABLED TRUE)
        endif()
    endif()
endmacro()

# ---------------------------------------------------------------------------
# Helper macro: register one cross-hider parity test (spec 008)
#
# Renders both RIB_A and RIB_B with orender, then diffs the two fresh
# outputs against each other (no static reference — both hiders' outputs
# are compared to each other, not to a "ground truth" image).
#
# Arguments:
#   SCENE_NAME   — test identifier (used as CTest name suffix and for scratch dir)
#   RIB_A        — path to the first hider's .rib scene (relative to CMAKE_SOURCE_DIR)
#   OUTPUT_A     — filename RIB_A's Display statement writes (relative to CWD)
#   RIB_B        — path to the second hider's .rib scene (relative to CMAKE_SOURCE_DIR)
#   OUTPUT_B     — filename RIB_B's Display statement writes (relative to CWD)
#   THRESHOLD    — (optional) per-scene threshold override; defaults to VISUAL_THRESHOLD
#   ENV_LIST     — (optional) environment override; defaults to VISUAL_ENV.
#                  (VISUAL_ENV_CORRELATED, Option B's correlated table, was
#                  deleted in spec 039 Phase 9: both hiders take their camera
#                  samples from the same sampler slots.)
# ---------------------------------------------------------------------------
macro(add_parity_test SCENE_NAME RIB_A OUTPUT_A RIB_B OUTPUT_B)
    if(${ARGC} GREATER 5)
        set(_thresh ${ARGV5})
    else()
        set(_thresh ${VISUAL_THRESHOLD})
    endif()

    if(${ARGC} GREATER 6)
        set(_env ${ARGV6})
    else()
        set(_env ${VISUAL_ENV})
    endif()

    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/parity-${SCENE_NAME})
    file(MAKE_DIRECTORY ${_scratch})

    add_test(NAME Parity_${SCENE_NAME}
        COMMAND test_hider_parity
            $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/${RIB_A}
            ${OUTPUT_A}
            ${CMAKE_SOURCE_DIR}/${RIB_B}
            ${OUTPUT_B}
            ${_thresh}
        WORKING_DIRECTORY ${_scratch}
    )

    set_tests_properties(Parity_${SCENE_NAME} PROPERTIES
        TIMEOUT        360
        LABELS         "parity;regression"
        ENVIRONMENT    "${_env}"
        DEPENDS        orender
    )
endmacro()

# ---------------------------------------------------------------------------
# Helper function: register one render-and-measure test (spec 021, deferred
# CSG evaluation)
#
# Renders one or more scenes in a scratch directory, then runs any mix of
# test_csg_seam_metric checks, log regexes and end-of-frame statistics
# comparisons. The checks are run by tests/visual/csg_metric_test.cmake,
# which applies the log regexes itself, so CTest's PASS_REGULAR_EXPRESSION
# never overrides the exit code.
#
#   add_csg_metric_test(NAME <name>
#       RENDERS <rib>[:<output.tif>]...      scene paths relative to the root;
#                                            the optional :<output.tif> must exist
#       [METRIC "<test_csg_seam_metric arguments>"]...
#       [LOG_PASS <regex>]...                must match the combined output
#       [LOG_FAIL <regex>]...                must not match it
#       [STATS <render> <label> <op> <value|[factor*]render>]...
#                                            op is ==, <= or >; <render> and the
#                                            right-hand render are RIB paths
#       [COPY <dir>]...                      copied into the scratch directory
#       [LABELS <labels>]                    default "csg;visual"
#       [TEST_NAME <name>]                   the ctest name; default Csg_<NAME>
#       [ALLOW_RENDER_ERROR])                a non-zero orender exit is accepted;
#                                            only a crash fails
#
# Each METRIC string is split like a shell command line and its image paths
# are relative to the scratch directory, where the renders write.
# ---------------------------------------------------------------------------
function(add_csg_metric_test)
    cmake_parse_arguments(PARSE_ARGV 0 _csg "ALLOW_RENDER_ERROR" "NAME;TEST_NAME"
        "RENDERS;METRIC;LOG_PASS;LOG_FAIL;STATS;COPY;LABELS")
    if(NOT _csg_NAME OR NOT _csg_RENDERS)
        message(FATAL_ERROR "add_csg_metric_test: NAME and RENDERS are required")
    endif()
    if(NOT _csg_LABELS)
        set(_csg_LABELS "csg;visual")
    endif()

    # The ctest name is Csg_<NAME> unless TEST_NAME gives it
    if(NOT _csg_TEST_NAME)
        set(_csg_TEST_NAME Csg_${_csg_NAME})
    endif()

    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/csg-${_csg_NAME})
    file(MAKE_DIRECTORY ${_scratch})

    # Bracket arguments keep regexes, spaces and semicolons intact.
    set(_config "set(CSG_SOURCE_DIR [==[${CMAKE_SOURCE_DIR}]==])\n")
    foreach(_var RENDERS METRIC LOG_PASS LOG_FAIL STATS COPY)
        string(APPEND _config "set(CSG_${_var}")
        foreach(_item IN LISTS _csg_${_var})
            string(APPEND _config " [==[${_item}]==]")
        endforeach()
        string(APPEND _config ")\n")
    endforeach()
    string(APPEND _config "set(CSG_METRICS \${CSG_METRIC})\n")
    if(_csg_ALLOW_RENDER_ERROR)
        string(APPEND _config "set(CSG_ALLOW_RENDER_ERROR TRUE)\n")
    endif()
    set(_config_file ${_scratch}/csg_metric_config.cmake)
    file(WRITE ${_config_file} "${_config}")

    add_test(NAME ${_csg_TEST_NAME}
        COMMAND ${CMAKE_COMMAND}
            -DCONFIG=${_config_file}
            -DORENDER=$<TARGET_FILE:orender>
            -DMETRIC_TOOL=$<TARGET_FILE:test_csg_seam_metric>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/csg_metric_test.cmake
        WORKING_DIRECTORY ${_scratch}
    )
    set_tests_properties(${_csg_TEST_NAME} PROPERTIES
        TIMEOUT        600
        LABELS         "${_csg_LABELS}"
        ENVIRONMENT    "${VISUAL_ENV}"
    )
endfunction()

# ---------------------------------------------------------------------------
# Helper macro: register a "not-required" smoke test (spec
# 010-full-subdivision-support, T064/T069)
#
# Some hider/scene combinations are pre-existing, documented gaps that this
# project's test suite authors as deliverables but explicitly does not gate
# on: the photon hider has no motion-blur-aware tracing path (spec.md's
# Clarifications). There was no pre-existing "authored-not-required" CMake
# convention in this file before spec 010 to copy (only "visual;regression"
# and "parity;regression" existed), so this macro establishes one: register
# the scene as a plain orender smoke run (no reference-image comparison --
# correctness of the photon+motion combination is explicitly out of scope)
# under the "not-required" label, which `ctest -L visual` and
# `ctest -L parity` never select. Run explicitly via `ctest -L not-required`
# to smoke-test these by hand.
#
# Arguments:
#   SCENE_NAME   — test identifier (used as CTest name suffix and for scratch dir)
#   RIB_FILE     — path to the .rib scene (relative to CMAKE_SOURCE_DIR)
# ---------------------------------------------------------------------------
macro(add_not_required_test SCENE_NAME RIB_FILE)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/notreq-${SCENE_NAME})
    file(MAKE_DIRECTORY ${_scratch})

    add_test(NAME NotRequired_${SCENE_NAME}
        COMMAND $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/${RIB_FILE}
        WORKING_DIRECTORY ${_scratch}
    )

    set_tests_properties(NotRequired_${SCENE_NAME} PROPERTIES
        TIMEOUT        360
        LABELS         "not-required"
        ENVIRONMENT    "${VISUAL_ENV}"
        DEPENDS        orender
    )
endmacro()

# ---------------------------------------------------------------------------
# Helper macro: register one FR-011/SC-006 manual-only perf comparison
# (spec 011-jit-opcode-parity, research.md D4)
#
# Renders RIB_RSLO and RIB_SLO (same scene/shader, pinned to each backend)
# several times each via test_perf_compare and compares median wall-clock
# time; fails if the JIT (slo) render exceeds MAX_RATIO of the interpreter
# (rslo) render's time.
#
# Labelled "perf-manual" ONLY (no "visual"/"regression"/"libshader") so
# `ctest -L visual` / `ctest -L libshader` / a bare CI `ctest` run never
# selects it — timing assertions are sensitive to machine load and must be
# run explicitly and by hand: `ctest --test-dir build -L perf-manual
# --output-on-failure`.
#
# Arguments:
#   SCENE_NAME   — test identifier (used as CTest name suffix and for scratch dir)
#   RIB_RSLO     — path to the .rslo-pinned .rib scene (relative to CMAKE_SOURCE_DIR)
#   RIB_SLO      — path to the .slo-pinned .rib scene (relative to CMAKE_SOURCE_DIR)
#   MAX_RATIO    — (optional) max allowed slo/rslo time ratio; defaults to 1000.0
#                  (spec 012-jit-parity-followups, T003a: SC-005 states the
#                  90% bar is "a reported outcome, not a pass/fail gate", so
#                  the default is set high enough that no plausible ratio
#                  trips it — test_perf_compare.cpp still prints the actual
#                  ratio and a PASS/FAIL line either way, it just no longer
#                  fails the ctest run over a scene that hasn't yet met the
#                  stretch goal. Does not affect SC-003: perf-manual is its
#                  own label, outside -L libshader and -L visual.)
# ---------------------------------------------------------------------------
macro(add_perf_manual_test SCENE_NAME RIB_RSLO RIB_SLO)
    if(${ARGC} GREATER 3)
        set(_maxratio ${ARGV3})
    else()
        set(_maxratio 1000.0)
    endif()

    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/perf-${SCENE_NAME})
    file(MAKE_DIRECTORY ${_scratch})

    add_test(NAME Perf_${SCENE_NAME}
        COMMAND test_perf_compare
            $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/${RIB_RSLO}
            ${CMAKE_SOURCE_DIR}/${RIB_SLO}
            ${_maxratio}
        WORKING_DIRECTORY ${_scratch}
    )

    set_tests_properties(Perf_${SCENE_NAME} PROPERTIES
        TIMEOUT        360
        LABELS         "perf-manual"
        ENVIRONMENT    "${VISUAL_ENV}"
        DEPENDS        orender
    )
endmacro()

# ---------------------------------------------------------------------------
# Test registrations
# (SCENE_NAME, RIB, output TIF from Display stmt, reference TIF filename)
# ---------------------------------------------------------------------------

# --- Teapot material variants ---
add_visual_test(teapot-matte-reyes
    examples/rib/tests/teapot-matte-reyes.rib
    teapot-matte-reyes.tif  teapot-matte-reyes.tif)

add_visual_test(teapot-matte-raytrace
    examples/rib/tests/teapot-matte-raytrace.rib
    teapot-matte-raytrace.tif  teapot-matte-raytrace.tif)

add_visual_test(teapot-blue_marble-reyes
    examples/rib/tests/teapot-blue_marble-reyes.rib
    teapot-blue_marble-reyes.tif  teapot-blue_marble-reyes.tif)

add_visual_test(teapot-blue_marble-raytrace
    examples/rib/tests/teapot-blue_marble-raytrace.rib
    teapot-blue_marble-raytrace.tif  teapot-blue_marble-raytrace.tif)

add_visual_test(teapot-brushedmetal-reyes
    examples/rib/tests/teapot-brushedmetal-reyes.rib
    teapot-brushedmetal-reyes.tif  teapot-brushedmetal-reyes.tif)

add_visual_test(teapot-brushedmetal-raytrace
    examples/rib/tests/teapot-brushedmetal-raytrace.rib
    teapot-brushedmetal-raytrace.tif  teapot-brushedmetal-raytrace.tif)

add_visual_test(teapot-wood-reyes
    examples/rib/tests/teapot-wood-reyes.rib
    teapot-wood-reyes.tif  teapot-wood-reyes.tif)

add_visual_test(teapot-wood-raytrace
    examples/rib/tests/teapot-wood-raytrace.rib
    teapot-wood-raytrace.tif  teapot-wood-raytrace.tif)

# --- .slo (LLVM JIT) variants — compare against same references as .rslo counterparts ---
add_visual_test(teapot-wood-reyes-slo
    examples/rib/tests/teapot-wood-reyes-slo.rib
    teapot-wood-reyes-slo.tif  teapot-wood-reyes.tif)

add_visual_test(teapot-wood-raytrace-slo
    examples/rib/tests/teapot-wood-raytrace-slo.rib
    teapot-wood-raytrace-slo.tif  teapot-wood-raytrace.tif)

add_visual_test(teapot-blue_marble-reyes-slo
    examples/rib/tests/teapot-blue_marble-reyes-slo.rib
    teapot-blue_marble-reyes-slo.tif  teapot-blue_marble-reyes.tif)

add_visual_test(teapot-blue_marble-raytrace-slo
    examples/rib/tests/teapot-blue_marble-raytrace-slo.rib
    teapot-blue_marble-raytrace-slo.tif  teapot-blue_marble-raytrace.tif)

add_visual_test(teapot-brushedmetal-reyes-slo
    examples/rib/tests/teapot-brushedmetal-reyes-slo.rib
    teapot-brushedmetal-reyes-slo.tif  teapot-brushedmetal-reyes.tif)

add_visual_test(teapot-brushedmetal-raytrace-slo
    examples/rib/tests/teapot-brushedmetal-raytrace-slo.rib
    teapot-brushedmetal-raytrace-slo.tif  teapot-brushedmetal-raytrace.tif)

# --- somewood (.rslo reference + .slo JIT variants) ---
add_visual_test(teapot-somewood-reyes
    examples/rib/tests/teapot-somewood-reyes.rib
    teapot-somewood-reyes.tif  teapot-somewood-reyes.tif)

add_visual_test(teapot-somewood-raytrace
    examples/rib/tests/teapot-somewood-raytrace.rib
    teapot-somewood-raytrace.tif  teapot-somewood-raytrace.tif)

add_visual_test(teapot-somewood-reyes-slo
    examples/rib/tests/teapot-somewood-reyes-slo.rib
    teapot-somewood-reyes-slo.tif  teapot-somewood-reyes.tif)

add_visual_test(teapot-somewood-raytrace-slo
    examples/rib/tests/teapot-somewood-raytrace-slo.rib
    teapot-somewood-raytrace-slo.tif  teapot-somewood-raytrace.tif)

# --- somewood aliasing stress test (elevated grain/swirlfreq to push filter
# width fw well past the fade threshold; guards against vein/turbulence
# aliasing regressing back in) ---
add_visual_test(teapot-somewood-aliasing
    examples/rib/tests/teapot-somewood-aliasing.rib
    teapot-somewood-aliasing.tif  teapot-somewood-aliasing.tif)

# --- JIT opcode-coverage parity (spec 011-jit-opcode-parity): cfrom/ctransform ---
# Bare sphere + diagnostic shader, .rslo reference vs. .slo JIT variant.
add_visual_test(sphere-cfrom-reyes
    examples/rib/tests/sphere-cfrom-reyes.rib
    sphere-cfrom-reyes.tif  sphere-cfrom-reyes.tif)

add_visual_test(sphere-cfrom-reyes-slo
    examples/rib/tests/sphere-cfrom-reyes-slo.rib
    sphere-cfrom-reyes-slo.tif  sphere-cfrom-reyes.tif)

add_visual_test(sphere-ctransform-reyes
    examples/rib/tests/sphere-ctransform-reyes.rib
    sphere-ctransform-reyes.tif  sphere-ctransform-reyes.tif)

add_visual_test(sphere-ctransform-reyes-slo
    examples/rib/tests/sphere-ctransform-reyes-slo.rib
    sphere-ctransform-reyes-slo.tif  sphere-ctransform-reyes.tif)

# --- JIT opcode-coverage parity (spec 011-jit-opcode-parity), Phase 6/US3a:
# matrix arithmetic, comparison/logic, and array move-op opcodes.
# .rslo reference vs. .slo JIT variant, bare sphere + diagnostic shader, per
# category (array_ops_probe.sl / matrix_ops_probe.sl /
# comparison_logic_probe.sl — see each shader's header comment for the exact
# opcode list exercised). Measured MaxBlockAvgDiff: arrayops 6.89, matrixops
# 0.05, comparisonlogic 11.48 (all well under the default 20 threshold; the
# comparison-logic figure is higher because its result value has hard
# step-function boundaries at u==v across the sphere, where interpreter vs.
# JIT float-rounding differences land on opposite sides of the threshold at
# a sparse set of pixels — the same class of residual as the spotlight
# scene's sharp cone edge above, not a correctness gap).
add_visual_test(sphere-arrayops-reyes
    examples/rib/tests/sphere-arrayops-reyes.rib
    sphere-arrayops-reyes.tif  sphere-arrayops-reyes.tif)

add_visual_test(sphere-arrayops-reyes-slo
    examples/rib/tests/sphere-arrayops-reyes-slo.rib
    sphere-arrayops-reyes-slo.tif  sphere-arrayops-reyes.tif)

add_visual_test(sphere-matrixops-reyes
    examples/rib/tests/sphere-matrixops-reyes.rib
    sphere-matrixops-reyes.tif  sphere-matrixops-reyes.tif)

add_visual_test(sphere-matrixops-reyes-slo
    examples/rib/tests/sphere-matrixops-reyes-slo.rib
    sphere-matrixops-reyes-slo.tif  sphere-matrixops-reyes.tif)

add_visual_test(sphere-comparisonlogic-reyes
    examples/rib/tests/sphere-comparisonlogic-reyes.rib
    sphere-comparisonlogic-reyes.tif  sphere-comparisonlogic-reyes.tif)

add_visual_test(sphere-comparisonlogic-reyes-slo
    examples/rib/tests/sphere-comparisonlogic-reyes-slo.rib
    sphere-comparisonlogic-reyes-slo.tif  sphere-comparisonlogic-reyes.tif)

# --- usfroma coverage (spec 012-jit-parity-followups, T019/T020): a varying
# float index (`mod(u*3,3)`) read against a *uniform* string array
# (`usarr[findex]`, opcode `usfroma`). The JIT emitter's uffroma/uvfroma/
# umfroma/usfroma dispatch case previously forced BOTH the array operand's
# stride AND the index operand's stride to 0 — correct for the array (that's
# what the "u" prefix means) but wrong for the index, which is a normal,
# usually-varying expression result. Every vertex read idx[0] instead of its
# own index, producing coherent-block misclassification across a large
# fraction of the sphere (MaxBlockAvgDiff 116.81 pre-fix). Fixed by threading
# the index's actual stride through to op_sfroma, which already supported it.
# Measured MaxBlockAvgDiff post-fix: 8.0 (in line with the sibling probes
# above; remaining diff is ordinary silhouette-edge AA noise).
add_visual_test(sphere-usfroma-reyes
    examples/rib/tests/sphere-usfroma-reyes.rib
    sphere-usfroma-reyes.tif  sphere-usfroma-reyes.tif)

add_visual_test(sphere-usfroma-reyes-slo
    examples/rib/tests/sphere-usfroma-reyes-slo.rib
    sphere-usfroma-reyes-slo.tif  sphere-usfroma-reyes.tif)

# --- random()/urandom() coverage (GitHub issue #1): random"/"urandom" were
# missing from kHandledOpcodes, so emitFunction()'s coverage gate silently
# skipped the call -- zero IR emitted, destination buffer never written.
# CShadingContext::urand() is seeded purely from the thread index
# (randomInit(5489 * (thread + 1)), shading.cpp), no time/entropy component,
# and both backends draw the exact same urand() sequence in the same
# per-vertex, per-instruction order for this probe, so the .slo render is
# expected to match the .rslo reference at the same tight threshold as the
# other spec-011/012 probes above, not a loosened/statistical one.
add_visual_test(sphere-random-reyes
    examples/rib/tests/sphere-random-reyes.rib
    sphere-random-reyes.tif  sphere-random-reyes.tif)

add_visual_test(sphere-random-reyes-slo
    examples/rib/tests/sphere-random-reyes-slo.rib
    sphere-random-reyes-slo.tif  sphere-random-reyes.tif)

# --- visibility()/transmission()/trace()/occlusion()/indirectdiffuse()/
# comp() coverage (GitHub issue #3, spec 017-jit-builtin-function-coverage,
# US1): same silent-skip root cause as random()/urandom() above -- these
# six builtin functions were missing from kHandledOpcodes, so
# emitFunction()'s coverage gate silently skipped each call. visibility()
# is a raytraced, RNG-adjacent lookup (trace-parameter defaults draw from
# the same per-thread urand() stream as random()), so numthreads 1 is
# required in both RIB scenes for the same thread-scheduling-determinism
# reason as sphere-random-reyes above.
add_visual_test(sphere-visibility-reyes
    examples/rib/tests/sphere-visibility-reyes.rib
    sphere-visibility-reyes.tif  sphere-visibility-reyes.tif)

add_visual_test(sphere-visibility-reyes-slo
    examples/rib/tests/sphere-visibility-reyes-slo.rib
    sphere-visibility-reyes-slo.tif  sphere-visibility-reyes.tif)

add_visual_test(sphere-transmission-reyes
    examples/rib/tests/sphere-transmission-reyes.rib
    sphere-transmission-reyes.tif  sphere-transmission-reyes.tif)

add_visual_test(sphere-transmission-reyes-slo
    examples/rib/tests/sphere-transmission-reyes-slo.rib
    sphere-transmission-reyes-slo.tif  sphere-transmission-reyes.tif)

add_visual_test(sphere-trace-reyes
    examples/rib/tests/sphere-trace-reyes.rib
    sphere-trace-reyes.tif  sphere-trace-reyes.tif)

add_visual_test(sphere-trace-reyes-slo
    examples/rib/tests/sphere-trace-reyes-slo.rib
    sphere-trace-reyes-slo.tif  sphere-trace-reyes.tif)

add_visual_test(sphere-comp-reyes
    examples/rib/tests/sphere-comp-reyes.rib
    sphere-comp-reyes.tif  sphere-comp-reyes.tif)

add_visual_test(sphere-comp-reyes-slo
    examples/rib/tests/sphere-comp-reyes-slo.rib
    sphere-comp-reyes-slo.tif  sphere-comp-reyes.tif)

# occlusion()/indirectdiffuse() need a nearby occluder with
# Attribute "visibility" "diffuse" [1] set (ray-visibility categories
# default OFF, CAttributes::CAttributes() attributes.cpp:87-93) -- see
# sphere-occlusion-reyes.rib's header comment. indirectdiffuse() needs a
# baked global photon map to return anything but zero (irradianceDispatch.cpp
# ~449: attributes->globalMap must be non-NULL on the hit object) that this
# single-pass scene doesn't bake -- its reference is legitimately, exactly
# black; the pair still validates real JIT/interpreter parity (a genuine
# bit-exact match, not skipped), just not a visually discriminating one.
add_visual_test(sphere-occlusion-reyes
    examples/rib/tests/sphere-occlusion-reyes.rib
    sphere-occlusion-reyes.tif  sphere-occlusion-reyes.tif  7)

add_visual_test(sphere-occlusion-reyes-slo
    examples/rib/tests/sphere-occlusion-reyes-slo.rib
    sphere-occlusion-reyes-slo.tif  sphere-occlusion-reyes.tif  7)

# Ray-origin self-hits (fix/ray-origin-self-hit): a lone sphere's gather()
# and occlusion() rays must all miss, a convex surface not seeing itself, so
# the image is exactly black and the threshold is 0 (any self-hit saturates
# its sample; see tests/shaders/probes/ray_self_hit_probe.sl). Before the fix, origins
# jittered along a grid edge's secant dPdu started inside the sphere, and
# occlusion() built its hemisphere on that dPdu.
add_visual_test(sphere-ray-self-hit-reyes
    examples/rib/tests/sphere-ray-self-hit-reyes.rib
    sphere-ray-self-hit-reyes.tif  sphere-ray-self-hit.tif  0)

add_visual_test(sphere-ray-self-hit-reyes-slo
    examples/rib/tests/sphere-ray-self-hit-reyes-slo.rib
    sphere-ray-self-hit-reyes-slo.tif  sphere-ray-self-hit.tif  0)

add_visual_test(sphere-ray-self-hit-raytrace
    examples/rib/tests/sphere-ray-self-hit-raytrace.rib
    sphere-ray-self-hit-raytrace.tif  sphere-ray-self-hit.tif  0)

add_visual_test(sphere-indirectdiffuse-reyes
    examples/rib/tests/sphere-indirectdiffuse-reyes.rib
    sphere-indirectdiffuse-reyes.tif  sphere-indirectdiffuse-reyes.tif  1)

add_visual_test(sphere-indirectdiffuse-reyes-slo
    examples/rib/tests/sphere-indirectdiffuse-reyes-slo.rib
    sphere-indirectdiffuse-reyes-slo.tif  sphere-indirectdiffuse-reyes.tif  1)

# --- User Story 5 (GitHub issue #3, spec 017-jit-builtin-function-coverage):
# 18 previously-uninventoried builtin functions, found by actually running
# US2's coverage guard mid-implementation (research.md D9). Not
# raytraced/stochastic (deterministic table/parameter lookups), so none of
# these need numthreads 1 unless individually noted otherwise.
add_visual_test(sphere-shader-parameter-reyes
    examples/rib/tests/sphere-shader-parameter-reyes.rib
    sphere-shader-parameter-reyes.tif  sphere-shader-parameter-reyes.tif)

add_visual_test(sphere-shader-parameter-reyes-slo
    examples/rib/tests/sphere-shader-parameter-reyes-slo.rib
    sphere-shader-parameter-reyes-slo.tif  sphere-shader-parameter-reyes.tif)

add_visual_test(sphere-scene-state-reyes
    examples/rib/tests/sphere-scene-state-reyes.rib
    sphere-scene-state-reyes.tif  sphere-scene-state-reyes.tif)

add_visual_test(sphere-scene-state-reyes-slo
    examples/rib/tests/sphere-scene-state-reyes-slo.rib
    sphere-scene-state-reyes-slo.tif  sphere-scene-state-reyes.tif)

# shadername() (T057/T069): both overloads, disambiguated by ARITY not
# result type (both return a string). Uses `if` rather than `?:` to turn
# the string-equality results into floats -- ternary conditions built from
# a string comparison silently evaluate false under --jit, a separate
# pre-existing JIT bug found while writing this probe (GitHub issue #6),
# unrelated to shadername() coverage itself and worked around here rather
# than fixed (out of scope for this spec).
add_visual_test(sphere-shadername-reyes
    examples/rib/tests/sphere-shadername-reyes.rib
    sphere-shadername-reyes.tif  sphere-shadername-reyes.tif)

add_visual_test(sphere-shadername-reyes-slo
    examples/rib/tests/sphere-shadername-reyes-slo.rib
    sphere-shadername-reyes-slo.tif  sphere-shadername-reyes.tif)

# clearlighting() (T062/T073): forces a full light-loop re-execution
# between two diffuse() calls; deterministic light source (distantlight)
# so this mainly proves memory safety of the JIT wrapper, not the exact
# cache-bypass semantic (see tests/shaders/probes/debug_clearlighting_probe.sl header).
# debug() is exercised by this same probe file's comment but not callable
# from RSL yet (GitHub issue #5, a compiler-registration gap) -- its JIT
# side (jitDebug/op_debug) is implemented ahead of that fix regardless.
add_visual_test(sphere-clearlighting-reyes
    examples/rib/tests/sphere-clearlighting-reyes.rib
    sphere-clearlighting-reyes.tif  sphere-clearlighting-reyes.tif)

add_visual_test(sphere-clearlighting-reyes-slo
    examples/rib/tests/sphere-clearlighting-reyes-slo.rib
    sphere-clearlighting-reyes-slo.tif  sphere-clearlighting-reyes.tif)

# texture3d()/bake3d() (T058/T067/T068): reuses US1's occlusion/
# indirectdiffuse point-cloud architecture; only the base positional
# arguments are supported (no user-bound channels), so both calls just
# report their fixed success flag -- see tests/shaders/probes/texture3d_bake3d_probe.sl
# header for the full scoping rationale. Writes a small .ptc point-cloud
# file into the CWD at render time (017_texture3d_bake3d_probe.ptc,
# gitignored/untracked, harmless to regenerate on every run).
add_visual_test(sphere-texture3d-bake3d-reyes
    examples/rib/tests/sphere-texture3d-bake3d-reyes.rib
    sphere-texture3d-bake3d-reyes.tif  sphere-texture3d-bake3d-reyes.tif)

add_visual_test(sphere-texture3d-bake3d-reyes-slo
    examples/rib/tests/sphere-texture3d-bake3d-reyes-slo.rib
    sphere-texture3d-bake3d-reyes-slo.tif  sphere-texture3d-bake3d-reyes.tif)

# phong()/specularbrdf() (T060/T070/T071): phong's JIT wrapper
# (callPhong) reuses callSpecular's already-shipped light-iteration
# shape; specularbrdf is pure math with the same halfway-vector NaN guard
# specular() already needed. Deterministic light + math, not stochastic.
add_visual_test(sphere-phong-specularbrdf-reyes
    examples/rib/tests/sphere-phong-specularbrdf-reyes.rib
    sphere-phong-specularbrdf-reyes.tif  sphere-phong-specularbrdf-reyes.tif)

add_visual_test(sphere-phong-specularbrdf-reyes-slo
    examples/rib/tests/sphere-phong-specularbrdf-reyes-slo.rib
    sphere-phong-specularbrdf-reyes-slo.tif  sphere-phong-specularbrdf-reyes.tif)

# pnoise() (T061/T072): exercises the 1D and 3D float forms; the 2D/4D
# and vector-result forms share the same dispatch mechanism (operand
# count + stride) and are implemented but not separately probed.
add_visual_test(sphere-pnoise-reyes
    examples/rib/tests/sphere-pnoise-reyes.rib
    sphere-pnoise-reyes.tif  sphere-pnoise-reyes.tif)

add_visual_test(sphere-pnoise-reyes-slo
    examples/rib/tests/sphere-pnoise-reyes-slo.rib
    sphere-pnoise-reyes-slo.tif  sphere-pnoise-reyes.tif)

# textureinfo() (T057/T066): queries a NONEXISTENT texture file, not a
# real one -- loading a real otexmake-produced .tex currently hits an
# unrelated, separately-filed fatal-warning bug (GitHub issue #7). Uses a
# sentinel-preset-then-overwrite pattern to still distinguish "correctly
# computed not-found" from "opcode silently no-op'd" -- see
# tests/shaders/probes/textureinfo_probe.sl header for the full rationale.
add_visual_test(sphere-textureinfo-reyes
    examples/rib/tests/sphere-textureinfo-reyes.rib
    sphere-textureinfo-reyes.tif  sphere-textureinfo-reyes.tif)

add_visual_test(sphere-textureinfo-reyes-slo
    examples/rib/tests/sphere-textureinfo-reyes-slo.rib
    sphere-textureinfo-reyes-slo.tif  sphere-textureinfo-reyes.tif)

# Deriv() (T063/T074): float form with a genuinely varying numerator
# (real gradient across the grid) and a uniform-numerator case exercising
# the uniform-stride guard (T010-T012) -- a uniform operand's du/dv must
# come out exactly zero, not read out of bounds.
add_visual_test(sphere-deriv-reyes
    examples/rib/tests/sphere-deriv-reyes.rib
    sphere-deriv-reyes.tif  sphere-deriv-reyes.tif)

add_visual_test(sphere-deriv-reyes-slo
    examples/rib/tests/sphere-deriv-reyes-slo.rib
    sphere-deriv-reyes-slo.tif  sphere-deriv-reyes.tif)

# --- User Story 3 (GitHub issue #3, spec 017-jit-builtin-function-
# coverage): the original 5-function raytracing/GI-adjacent inventory,
# no shipped callers today.

# ptlined() (T027/T032): pure geometry, exercises all 3 branches of
# PTLINEDEXP -- see tests/shaders/probes/ptlined_probe.sl header for the important
# caveat that ptlined() is not true segment-clamped distance in general.
add_visual_test(sphere-ptlined-reyes
    examples/rib/tests/sphere-ptlined-reyes.rib
    sphere-ptlined-reyes.tif  sphere-ptlined-reyes.tif)

add_visual_test(sphere-ptlined-reyes-slo
    examples/rib/tests/sphere-ptlined-reyes-slo.rib
    sphere-ptlined-reyes-slo.tif  sphere-ptlined-reyes.tif)

# raylabel()/raydepth() (T025/T026/T030/T031): trivial single
# private-field reads, mirroring the already-shipped "depth" opcode's
# shape. Deterministic, not stochastic.
add_visual_test(sphere-raylabel-reyes
    examples/rib/tests/sphere-raylabel-reyes.rib
    sphere-raylabel-reyes.tif  sphere-raylabel-reyes.tif)

add_visual_test(sphere-raylabel-reyes-slo
    examples/rib/tests/sphere-raylabel-reyes-slo.rib
    sphere-raylabel-reyes-slo.tif  sphere-raylabel-reyes.tif)

add_visual_test(sphere-raydepth-reyes
    examples/rib/tests/sphere-raydepth-reyes.rib
    sphere-raydepth-reyes.tif  sphere-raydepth-reyes.tif)

add_visual_test(sphere-raydepth-reyes-slo
    examples/rib/tests/sphere-raydepth-reyes-slo.rib
    sphere-raydepth-reyes-slo.tif  sphere-raydepth-reyes.tif)

# rayinfo() (T024/T029): all 5 query strings ("label"/"depth"/"origin"/
# "direction"/"length"); the compiler's own destination-type resolution
# (VarDesc::isString, a new field added specifically for this function --
# its "f=s." prototype gives no static result-type hint) is exercised by
# using both a string destination (label) and numeric ones (the other 4).
add_visual_test(sphere-rayinfo-reyes
    examples/rib/tests/sphere-rayinfo-reyes.rib
    sphere-rayinfo-reyes.tif  sphere-rayinfo-reyes.tif)

add_visual_test(sphere-rayinfo-reyes-slo
    examples/rib/tests/sphere-rayinfo-reyes-slo.rib
    sphere-rayinfo-reyes-slo.tif  sphere-rayinfo-reyes.tif)

# photonmap() (T023/T028): queries a NONEXISTENT .pm file --
# CRenderer::getPhotonMap() always constructs a (dummy, empty) map
# regardless of file existence, so this is a deterministic, portable
# equivalence test rather than needing a real fixture file (same
# rationale as textureinfo's own nonexistent-file probe, GitHub issue
# #7). Sentinel-preset-then-overwrite pattern distinguishes "correctly
# computed" from "silently skipped" -- see tests/shaders/probes/photonmap_probe.sl.
add_visual_test(sphere-photonmap-reyes
    examples/rib/tests/sphere-photonmap-reyes.rib
    sphere-photonmap-reyes.tif  sphere-photonmap-reyes.tif  12)

add_visual_test(sphere-photonmap-reyes-slo
    examples/rib/tests/sphere-photonmap-reyes-slo.rib
    sphere-photonmap-reyes-slo.tif  sphere-photonmap-reyes.tif  12)

# --- User Story 4 (GitHub issue #3, spec 017-jit-builtin-function-
# coverage): the 14 remaining pure math/string functions, no shipped
# callers today.

# degrees()/round() (T034/T044): same SIMPLEFUNCTION shape as
# radians()/floor()/etc. round() rounds to the nearest integer, halves
# away from zero (GitHub #208); the reference holds those values.
add_visual_test(sphere-degrees-round-reyes
    examples/rib/tests/sphere-degrees-round-reyes.rib
    sphere-degrees-round-reyes.tif  sphere-degrees-round-reyes.tif)

add_visual_test(sphere-degrees-round-reyes-slo
    examples/rib/tests/sphere-degrees-round-reyes-slo.rib
    sphere-degrees-round-reyes-slo.tif  sphere-degrees-round-reyes.tif)

# determinant()/distance() (T035/T045): op_reflect-shape scalar-output pure
# math. Probe writes raw computed values into Ci rather than an if-gated
# boolean flag -- GitHub issue #8 (a separate, pre-existing JIT bug found
# while first writing this probe) makes an assignment inside an `if` body
# execute unconditionally whenever both the condition and the assigned
# variable are uniform, which would make a boolean-flag check pass
# regardless of whether these functions compute the right value.
add_visual_test(sphere-determinant-distance-reyes
    examples/rib/tests/sphere-determinant-distance-reyes.rib
    sphere-determinant-distance-reyes.tif  sphere-determinant-distance-reyes.tif)

add_visual_test(sphere-determinant-distance-reyes-slo
    examples/rib/tests/sphere-determinant-distance-reyes-slo.rib
    sphere-determinant-distance-reyes-slo.tif  sphere-determinant-distance-reyes.tif)

# refract() (T036/T046): same op_reflect-shape multi-operand template,
# plus a 4th scalar eta operand.
add_visual_test(sphere-refract-reyes
    examples/rib/tests/sphere-refract-reyes.rib
    sphere-refract-reyes.tif  sphere-refract-reyes.tif)

add_visual_test(sphere-refract-reyes-slo
    examples/rib/tests/sphere-refract-reyes-slo.rib
    sphere-refract-reyes-slo.tif  sphere-refract-reyes.tif)

# match() (T037/T047): plain strcmp equality in the interpreter today
# (documented FIXME, not real subpattern matching) -- aliases directly
# to op_seql.
add_visual_test(sphere-match-reyes
    examples/rib/tests/sphere-match-reyes.rib
    sphere-match-reyes.tif  sphere-match-reyes.tif)

add_visual_test(sphere-match-reyes-slo
    examples/rib/tests/sphere-match-reyes-slo.rib
    sphere-match-reyes-slo.tif  sphere-match-reyes.tif)

# min() (T038/T048): float 2-argument form only, matching max/maxf's own
# JIT coverage level (FR-017).
add_visual_test(sphere-min-reyes
    examples/rib/tests/sphere-min-reyes.rib
    sphere-min-reyes.tif  sphere-min-reyes.tif)

add_visual_test(sphere-min-reyes-slo
    examples/rib/tests/sphere-min-reyes-slo.rib
    sphere-min-reyes-slo.tif  sphere-min-reyes.tif)

# step() (T039/T049): aliases directly to op_filterstep (formulas are
# provably identical, no flip needed).
add_visual_test(sphere-step-reyes
    examples/rib/tests/sphere-step-reyes.rib
    sphere-step-reyes.tif  sphere-step-reyes.tif)

add_visual_test(sphere-step-reyes-slo
    examples/rib/tests/sphere-step-reyes-slo.rib
    sphere-step-reyes-slo.tif  sphere-step-reyes.tif)

# setcomp() (T040/T050): runtime-indexed vector- and matrix-form writes,
# generalizing setxcomp/setycomp/setzcomp. GitHub issue #9 (found here,
# fixed): comp()/setcomp() used to disagree on matrix indexing convention
# -- see setcomp_probe.sl's header comment.
add_visual_test(sphere-setcomp-reyes
    examples/rib/tests/sphere-setcomp-reyes.rib
    sphere-setcomp-reyes.tif  sphere-setcomp-reyes.tif)

add_visual_test(sphere-setcomp-reyes-slo
    examples/rib/tests/sphere-setcomp-reyes-slo.rib
    sphere-setcomp-reyes-slo.tif  sphere-setcomp-reyes.tif)

# rotate()/scale()/translate() (T041/T051): matrix-builder overloads only
# (Rotatem/Scalem/Translatem, not Rotatep). GitHub issue #10 (pre-existing,
# orthogonal, found here): transform()'s matrix-argument overload is
# dispatched as if it were the string-space overload -- see
# matrixbuilder_probe.sl's header comment; probe reads back via comp()
# instead of transform() to sidestep it.
add_visual_test(sphere-matrixbuilder-reyes
    examples/rib/tests/sphere-matrixbuilder-reyes.rib
    sphere-matrixbuilder-reyes.tif  sphere-matrixbuilder-reyes.tif)

add_visual_test(sphere-matrixbuilder-reyes-slo
    examples/rib/tests/sphere-matrixbuilder-reyes-slo.rib
    sphere-matrixbuilder-reyes-slo.tif  sphere-matrixbuilder-reyes.tif)

# concat() (T042/T052): N-ary string concatenation. Needs a real
# CShadingContext member (jitConcat), not a plain rslOps.cpp free
# function, since it allocates a genuinely new string at runtime.
add_visual_test(sphere-concat-reyes
    examples/rib/tests/sphere-concat-reyes.rib
    sphere-concat-reyes.tif  sphere-concat-reyes.tif)

add_visual_test(sphere-concat-reyes-slo
    examples/rib/tests/sphere-concat-reyes-slo.rib
    sphere-concat-reyes-slo.tif  sphere-concat-reyes.tif)

# format() (T043/T053): %f/%d/%c/%n/%p/%s/%m token scanning, transcribed
# directly from PRINTEXPR (scriptFunctions.h) -- printf()'s own JIT
# dispatch turned out to be a silent no-op, not reusable machinery
# (research.md correction). Last function in spec 017's inventory.
add_visual_test(sphere-format-reyes
    examples/rib/tests/sphere-format-reyes.rib
    sphere-format-reyes.tif  sphere-format-reyes.tif)

add_visual_test(sphere-format-reyes-slo
    examples/rib/tests/sphere-format-reyes-slo.rib
    sphere-format-reyes-slo.tif  sphere-format-reyes.tif)

# --- Show-stopper closure (GitHub issue #3, spec 017-jit-builtin-function-
# coverage, US1, FR-019): quadlight.sl/spherelight.sl (the RSL area-light
# replacements for the old hardcoded CQuadLight/CSphereLight) use
# visibility() for their per-sample soft-shadow test -- the exact function
# whose missing kHandledOpcodes[] entry was issue #1's original motivating
# repro. The .rib scenes stay unchanged (examples/rib/quadlight.rib /
# spherelight.rib); the -slo copies under examples/rib/tests/ add only
# Attribute "shade" "shaderformat" ["slo"]. Both are stochastic (16-sample
# raytraced soft shadows) and, unlike every other scene in this file, can't
# take Option "limits" "numthreads" [1] themselves without diverging from
# the unchanged original -- so "-t:1" is passed as an extra orender CLI arg
# instead (confirmed needed: two default-multithreaded interpreter renders
# of quadlight.rib differed by a full 255 before pinning to one thread).
# Spec 039 (T099) removed that pin: every area-light sample is keyed by the
# sample's identity, so the render is bit-identical at any thread count.
add_visual_test(quadlight
    examples/rib/quadlight.rib
    quadlight.tif  quadlight.tif
    ${VISUAL_THRESHOLD})

add_visual_test(quadlight-slo
    examples/rib/tests/quadlight-slo.rib
    quadlight-slo.tif  quadlight.tif
    ${VISUAL_THRESHOLD})

add_visual_test(spherelight
    examples/rib/spherelight.rib
    spherelight.tif  spherelight.tif
    ${VISUAL_THRESHOLD})

add_visual_test(spherelight-slo
    examples/rib/tests/spherelight-slo.rib
    spherelight-slo.tif  spherelight.tif
    ${VISUAL_THRESHOLD})

# --- Backend parity of the illumination hook (spec 024-shading-services-
# routing, US1, FR-012 and FR-019).
#
# photon-parity: a photon pass (point, spot and distant lights) followed by a
# raytrace of the global map it wrote. The -slo variant pins the three Frame 1
# lights to the JIT; everything else, including Frame 2, stays on the
# interpreter, so the light backend is the only difference. Before the fix the
# JIT variant crashed in jitIlluminateBegin (the photon hider leaves costheta
# unset) and the image never existed.
#
# Threshold 6 and -t:1 come from research R4: the macOS run-to-run diff at
# -t:1 is 0.00, the Linux render differs from the macOS one by a constant
# D = 2.91 (30/30 runs), so the threshold is max(1, ceil(2 * D)) = 6, while an
# empty map misses the reference by 255.00. At the default thread count the
# photon pass crashed 4/30 times (the CPhotonHider race, BUGS.md), hence -t:1 until spec 040 fixed the race (no crash in 30 runs at the default thread count).
# A photon map is only written when something is stored, so a stale one would
# be read instead of the missing one: the setup tests delete it first.
#
# solar0: a light whose only construct is solar() with no arguments. The JIT
# emitted no begin call for it, so L was never set (red diff 201.62 before the
# fix). Default threshold.
add_visual_test(photon-parity
    examples/rib/tests/photon-parity.rib
    photon-parity.tif  photon-parity.tif
    1)

add_visual_test(photon-parity-slo
    examples/rib/tests/photon-parity-slo.rib
    photon-parity-slo.tif  photon-parity.tif
    1)

add_visual_test(solar0
    examples/rib/tests/solar0.rib
    solar0.tif  solar0.tif)

add_visual_test(solar0-slo
    examples/rib/tests/solar0-slo.rib
    solar0-slo.tif  solar0.tif)

add_test(NAME VisualSetup_photon-parity-clean
    COMMAND ${CMAKE_COMMAND} -E rm -f photon-parity.gpm
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/photon-parity)
set_tests_properties(VisualSetup_photon-parity-clean PROPERTIES FIXTURES_SETUP photon_parity_clean)
set_tests_properties(Visual_photon-parity PROPERTIES FIXTURES_REQUIRED photon_parity_clean)

add_test(NAME VisualSetup_photon-parity-slo-clean
    COMMAND ${CMAKE_COMMAND} -E rm -f photon-parity-slo.gpm
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/photon-parity-slo)
set_tests_properties(VisualSetup_photon-parity-slo-clean PROPERTIES FIXTURES_SETUP photon_parity_slo_clean)
set_tests_properties(Visual_photon-parity-slo PROPERTIES FIXTURES_REQUIRED photon_parity_slo_clean)

# --- The photon hider's no-argument solar() (fix/photon-solar0-stale, GitHub
# #52). CPhotonHider::solarBegin() did nothing for solar() without a
# direction, so solarEnd() traced from stale L, Ps and powerScale: zeros for
# the first light (no photon stored, no map written), or the preceding solar
# light's axis, disc and power (distantlight's photons traced a second time).
# Both backends reach the same hooks (spec 024).
#
# PhotonSolar0_<backend>: test_photon_solar0 renders solar0_light alone,
# after distantlight and before it, and checks the maps it writes. The photon
# hider produces no image of its own, so the maps are checked directly;
# there is no reference and no hider comparison. -t:1 for the CPhotonHider
# race (BUGS.md). The driver deletes each map before rendering it.
foreach(_variant rslo slo)
    if(_variant STREQUAL "slo")
        set(_sfx "-slo")
    else()
        set(_sfx "")
    endif()
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/photon-solar0-maps${_sfx})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME PhotonSolar0_${_variant}
        COMMAND test_photon_solar0 $<TARGET_FILE:orender> ""
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/photon-solar0-alone${_sfx}.rib
            photon-solar0-alone${_sfx}.gpm
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/photon-solar0-after-distant${_sfx}.rib
            photon-solar0-after-distant${_sfx}.gpm
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/photon-solar0-before-distant${_sfx}.rib
            photon-solar0-before-distant${_sfx}.gpm
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(PhotonSolar0_${_variant} PROPERTIES
        TIMEOUT     360
        LABELS      "visual;regression;photon"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()
# Without the JIT the slo scenes fall back to .rslo and test nothing new.
list(APPEND OPENRENDER_SLO_VISUAL_TESTS PhotonSolar0_slo)
unset(_sfx)
unset(_scratch)

# Visual_photon-solar0-{alone,after-distant}[-slo]: the Frame 2 raytrace of
# those maps against references rendered by the fixed code (the -slo variants
# use the .rslo reference). They lock the absolute photon power, which the
# map checks above compare only relatively. Default threshold, -t:1. On
# macOS the run-to-run diff of both scenes is 0.00 and each -slo variant
# matches the .rslo reference at 0.00; before the fix the alone scenes (empty
# map) missed by 255.00 and the after-distant ones by 239.45. Each map is
# deleted before the run, as for photon-parity. The references were re-rendered
# when spec 039 merged, because the photon pass now draws from the sampler: the
# images are dominated by photon noise (two sampling seeds differ by 57-60 and
# 76-80), so any change of random stream needs new references, not a threshold.
foreach(_scene alone alone-slo after-distant after-distant-slo)
    string(REPLACE "-slo" "" _ref ${_scene})
    if(_scene MATCHES "after-distant")
        set(_solar0_threshold 7) # the Linux image differs from the macOS one by 3.42
    else()
        set(_solar0_threshold 1)
    endif()
    add_visual_test(photon-solar0-${_scene}
        examples/rib/tests/photon-solar0-${_scene}.rib
        photon-solar0-${_scene}.tif  photon-solar0-${_ref}.tif
        ${_solar0_threshold})
    add_test(NAME VisualSetup_photon-solar0-${_scene}-clean
        COMMAND ${CMAKE_COMMAND} -E rm -f photon-solar0-${_scene}.gpm
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/photon-solar0-${_scene})
    set_tests_properties(VisualSetup_photon-solar0-${_scene}-clean PROPERTIES
        FIXTURES_SETUP photon_solar0_${_scene}_clean)
    set_tests_properties(Visual_photon-solar0-${_scene} PROPERTIES
        FIXTURES_REQUIRED photon_solar0_${_scene}_clean)
endforeach()
unset(_scene)
unset(_ref)

# --- FR-006 discrimination coverage (spec 012-jit-parity-followups, T008b):
# a uniform-classified instruction (`bias = bias + 1`) lexically nested inside
# a varying conditional (`if (u > 0)`, `u > 0.05` until #51 diced a grid
# entirely below 0.05) that is false at the sphere's leading (u = 0) shading
# points. Reference generated from the unchanged (pre-collapse) binary — see
# uniform_in_conditional_probe.sl for the full rationale and the op_addff IR
# evidence this test targets.
add_visual_test(sphere-uniform-conditional-reyes
    examples/rib/tests/sphere-uniform-conditional-reyes.rib
    sphere-uniform-conditional-reyes.tif  sphere-uniform-conditional-reyes.tif)

add_visual_test(sphere-uniform-conditional-reyes-slo
    examples/rib/tests/sphere-uniform-conditional-reyes-slo.rib
    sphere-uniform-conditional-reyes-slo.tif  sphere-uniform-conditional-reyes.tif)

# --- JIT opcode-coverage parity (spec 011-jit-opcode-parity), Phase 7/US3b:
# gather()/gatherElse/gatherEnd/gatherHeader. .rslo reference vs. .slo JIT
# variant; a lit sphere over a ground plane using gather_named_probe.sl
# (full-RSL-parity gatherHeader operand surface: fixed operands, all five
# named-parameter overrides, and all surface:/ray: output bindings) so the
# construct has something illuminated to sample. T035a Red baseline
# (measured, pre-T037/T038/T039 fix): the JIT currently silently drops
# gather/gatherHeader entirely (kHandledOpcodes has no case for them), so Ci
# collapses toward the shader's flat 0.05 ambient floor across most of the
# sphere. Pixel-diff analysis confirmed the divergence is concentrated on
# the sphere's own screen-space footprint (not scene-wide noise): center-crop
# mean 78.6 (rslo) vs 65.1 (slo), max abs channel diff 226, ~2.15% of pixels
# differing by >20 (raw-pixel measure; the ctest block-average metric below
# is expected to differ from this raw figure). This test is expected to FAIL
# until T037-T039 land.
add_visual_test(sphere-gather-reyes
    examples/rib/tests/sphere-gather-reyes.rib
    sphere-gather-reyes.tif  sphere-gather-reyes.tif)

add_visual_test(sphere-gather-reyes-slo
    examples/rib/tests/sphere-gather-reyes-slo.rib
    sphere-gather-reyes-slo.tif  sphere-gather-reyes.tif)

# teapot-full-metal uses the "teapot-full-*" reference images
add_visual_test(teapot-full-metal-reyes
    examples/rib/tests/teapot-full-metal-reyes.rib
    teapot-full-reyes.tif  teapot-full-reyes.tif)

add_visual_test(teapot-full-metal-raytrace
    examples/rib/tests/teapot-full-metal-raytrace.rib
    teapot-full-raytrace.tif  teapot-full-raytrace.tif)

# --- Killeroo ---
add_visual_test(killeroo-reyes
    examples/rib/tests/killeroo-reyes.rib
    killeroo-reyes.tif  killeroo-reyes.tif)

add_visual_test(killeroo-raytrace
    examples/rib/tests/killeroo-raytrace.rib
    killeroo-raytrace.tif  killeroo-raytrace.tif)

# --- Bunny ---
add_visual_test(bunny-reyes
    examples/rib/tests/bunny-reyes.rib
    bunny-reyes.tif  bunny-reyes.tif)

add_visual_test(bunny-raytrace
    examples/rib/tests/bunny-raytrace.rib
    bunny-raytrace.tif  bunny-raytrace.tif)

# --- Cubes ---
# Note: cubes-raytrace.rib outputs cubes-raytracer.tif (historical name in Display stmt)
add_visual_test(cubes-reyes
    examples/rib/tests/cubes-reyes.rib
    cubes-reyes.tif  cubes-reyes.tif)

add_visual_test(cubes-raytrace
    examples/rib/tests/cubes-raytrace.rib
    cubes-raytracer.tif  cubes-raytracer.tif)

# --- Spotlight ---
# Spotlight: sharp cone boundary causes high inter-run variance (27/block observed).
add_visual_test(spotlight-reyes
    examples/rib/tests/spotlight-reyes.rib
    spotlight-reyes.tif  spotlight-reyes.tif  40)

add_visual_test(spotlight-raytrace
    examples/rib/tests/spotlight-raytrace.rib
    spotlight-raytrace.tif  spotlight-raytrace.tif  40)

# --- Motion blur ---
add_visual_test(motion-1-reyes
    examples/rib/tests/motion-1-reyes.rib
    motion-1-reyes.tif  motion-1-reyes.tif)

add_visual_test(motion-1-raytrace
    examples/rib/tests/motion-1-raytrace.rib
    motion-1-raytrace.tif  motion-1-raytrace.tif)

add_visual_test(motion-2-reyes
    examples/rib/tests/motion-2-reyes.rib
    motion-2-reyes.tif  motion-2-reyes.tif)

add_visual_test(motion-2-raytrace
    examples/rib/tests/motion-2-raytrace.rib
    motion-2-raytrace.tif  motion-2-raytrace.tif)

# motion-3-reyes: 90° camera rotation with PixelSamples 3 3, 800x600.
# The extreme-blur bands are sparse speckle whose realization depends on the
# thread->bucket assignment of the per-thread jitter streams: two runs of the
# same binary measure up to ~79/255 max block diff. Threshold 100 stays above
# that variance while still catching gross regressions in solid regions.
add_visual_test(motion-3-reyes
    examples/rib/tests/motion-3-reyes.rib
    motion-3-reyes.tif  motion-3-reyes.tif  100)
set_tests_properties(Visual_motion-3-reyes PROPERTIES
    TIMEOUT 900
    LABELS  "visual;regression;slow")

add_visual_test(motion-3-raytrace
    examples/rib/tests/motion-3-raytrace.rib
    motion-3-raytrace.tif  motion-3-raytrace.tif)

# --- Teapot motion ---
# Spec 054 (the flip, 2026-11-28): the reference was re-rendered with camera hits on cells (the default), approved by the maintainer. A rotating
# teapot: its lighting over the shutter is the time-varying shading of GitHub #196 (the reyes strata; reyes with `hits` shaded it at time 0 only), and
# its blue_marble pattern not blurring with the rotation was GitHub #278 (coordinate systems taken at shutter open). Re-rendered again for #278 (2026-12-01,
# approved by the maintainer): the object-space pattern now blurs with the motion (it was 23.84 against the previous reference, threshold 20 unchanged).
# The raytrace twin below was re-rendered for the same reason (25.86). Earlier: specs/054-shading-rate-all-hiders/rerendered-references.md.
add_visual_test(teapot-motion-reyes
    examples/rib/tests/teapot-motion-reyes.rib
    teapot-motion-reyes.tif  teapot-motion-reyes.tif)

# Re-rendered for GitHub #278 (2026-12-01, approved): the object-space marble now blurs with the rotation, as on the reyes twin above.
add_visual_test(teapot-motion-raytrace
    examples/rib/tests/teapot-motion-raytrace.rib
    teapot-motion-raytrace.tif  teapot-motion-raytrace.tif)

# --- Camera DoF ---
add_visual_test(camera-dof-reyes
    examples/rib/tests/camera-dof-reyes.rib
    camera-dof-reyes.tif  camera-dof-reyes.tif)

add_visual_test(camera-dof-raytrace
    examples/rib/tests/camera-dof-raytrace.rib
    camera-dof-raytrace.tif  camera-dof-raytrace.tif  30)

# --- Camera motion (small shift) ---
add_visual_test(camera-motion-small-reyes
    examples/rib/tests/camera-motion-small-reyes.rib
    camera-motion-small-reyes.tif  camera-motion-small-reyes.tif)

add_visual_test(camera-motion-small-raytrace
    examples/rib/tests/camera-motion-small-raytrace.rib
    camera-motion-small-raytrace.tif  camera-motion-small-raytrace.tif)

# DoF+motion sampling is realization-sensitive: two runs of the same binary
# measure up to ~64/255 (reyes) and ~97/255 (raytrace) max block diff, so the
# thresholds must sit above that run-to-run variance.
add_visual_test(camera-motion-small-dof-reyes
    "examples/rib/tests/camera-motion-small+dof-reyes.rib"
    camera-motion-small+dof-reyes.tif  camera-motion-small+dof-reyes.tif  90)

add_visual_test(camera-motion-small-dof-raytrace
    "examples/rib/tests/camera-motion-small+dof-raytrace.rib"
    camera-motion-small+dof-raytrace.tif  camera-motion-small+dof-raytrace.tif  110)

# camera-motion-huge: only the reyes variant is tested.
# Like motion-3-reyes, the huge-blur bands are thread-schedule-sensitive
# speckle: two runs of the same binary measure up to ~70/255 max block diff,
# so the threshold must sit above that run-to-run variance.
add_visual_test(camera-motion-huge-reyes
    examples/rib/tests/camera-motion-huge-reyes.rib
    camera-motion-huge-reyes.tif  camera-motion-huge-reyes.tif  100)

# --- NURBS (NuPatch) untrimmed baseline — spec 009, locks in current
# (pre-trim-curve) rendering behavior before any RiTrimCurve code lands ---
add_visual_test(nupatch-vase-untrimmed
    examples/rib/tests/nupatch-vase-untrimmed.rib
    nupatch-vase-untrimmed.tif  nupatch-vase-untrimmed.tif)

# --- NURBS (NuPatch) trimmed hole — spec 009 US1, RiTrimCurve cutting a
# rectangular hole through the vase body, straddling a non-origin u-knot
# span boundary to exercise multi-span trim classification (reyes hider) ---
add_visual_test(nupatch-vase-trimmed-hole
    examples/rib/tests/nupatch-vase-trimmed-hole.rib
    nupatch-vase-trimmed-hole.tif  nupatch-vase-trimmed-hole.tif)

# --- Same scene, raytrace hider — spec 009 US1 SC-008 cross-hider trim
# parity: exercises CTesselationPatch's trim integration (T017) rather than
# CPatch::dice()'s (T016) ---
add_visual_test(nupatch-vase-trimmed-hole-raytrace
    examples/rib/tests/nupatch-vase-trimmed-hole-raytrace.rib
    nupatch-vase-trimmed-hole-raytrace.tif  nupatch-vase-trimmed-hole-raytrace.tif)

# --- NURBS (NuPatch) trim attribute scoping — spec 009 US2, four vase copies
# demonstrating RiTrimCurve as attribute state: scoped inside
# AttributeBegin/End (popped on End), a sibling untrimmed copy outside that
# scope, and one TrimCurve call whose trim persists across two subsequent
# NuPatch calls with no intervening TrimCurve ---
add_visual_test(nupatch-vase-trimmed-scoping
    examples/rib/tests/nupatch-vase-trimmed-scoping.rib
    nupatch-vase-trimmed-scoping.tif  nupatch-vase-trimmed-scoping.tif)

# --- NURBS (NuPatch) trimcurve/sense attribute — spec 009 US3, left vase
# uses the default "inside" sense (same hole as nupatch-vase-trimmed-hole),
# right vase sets Attribute "trimcurve" "sense" ["outside"] to invert which
# side of the loop is kept ---
add_visual_test(nupatch-vase-trimmed-sense
    examples/rib/tests/nupatch-vase-trimmed-sense.rib
    nupatch-vase-trimmed-sense.tif  nupatch-vase-trimmed-sense.tif)

# --- NURBS (NuPatch) multi-loop composition — spec 009 US5, one TrimCurve
# call defining three disjoint rectangular holes (reusing the
# nupatch-vase-trimmed-hole loop plus two more near the neck) to exercise
# the even-odd/XOR composition across independently-toggling loops ---
add_visual_test(nupatch-vase-trimmed-multiloop
    examples/rib/tests/nupatch-vase-trimmed-multiloop.rib
    nupatch-vase-trimmed-multiloop.tif  nupatch-vase-trimmed-multiloop.tif)

# --- NURBS (NuPatch) malformed trim-loop diagnostics — spec 009 Polish phase,
# T031/T032. Same rectangular loop as nupatch-vase-trimmed-hole but perturbed
# to exercise the two malformed-loop paths: an unclosed loop (implicit-closure
# warning, loop still used) and a non-positive weight (loop rejected, warning,
# fallback to untrimmed rendering). Each must emit exactly one diagnostic and
# must not crash ---
add_visual_test(nupatch-vase-trimmed-malformed-unclosed
    examples/rib/tests/nupatch-vase-trimmed-malformed-unclosed.rib
    nupatch-vase-trimmed-malformed-unclosed.tif  nupatch-vase-trimmed-malformed-unclosed.tif)

add_visual_test(nupatch-vase-trimmed-malformed-badweight
    examples/rib/tests/nupatch-vase-trimmed-malformed-badweight.rib
    nupatch-vase-trimmed-malformed-badweight.tif  nupatch-vase-trimmed-malformed-badweight.tif)

# T033 (FR-020): both malformed loops above, each captured once inside
# ObjectBegin/ObjectEnd and referenced by three ObjectInstance calls apiece —
# verifies the per-loop diagnostic dedup applies to the loop *definition*,
# not to each instantiated copy (six rendered vases, two diagnostics total).
add_visual_test(nupatch-vase-trimmed-malformed-instanced
    examples/rib/tests/nupatch-vase-trimmed-malformed-instanced.rib
    nupatch-vase-trimmed-malformed-instanced.tif  nupatch-vase-trimmed-malformed-instanced.tif)

# ---------------------------------------------------------------------------
# Cross-hider parity tests (spec 008, US1/Phase 3)
#
# Same-scene reyes-vs-raytrace comparisons — see test_hider_parity.cpp
# header and specs/008-hider-parity-convergence/tasks.md T007-T013.
# Thresholds and rationale are documented in tests/visual/parity-thresholds.md.
# ---------------------------------------------------------------------------

# --- Flat-shading (no DOF, no transparency): matte teapot under 3 lights ---
add_parity_test(flatshade
    examples/rib/tests/parity/flatshade-reyes.rib
    flatshade-reyes.tif
    examples/rib/tests/parity/flatshade-raytrace.rib
    flatshade-raytrace.tif  20)

# --- Depth of field: three cones at staggered depths through a wide lens ---
# D2 (pixel-jitter-constant drift, 0.5001011 vs 0.5) is not yet fixed —
# threshold stays loose until Phase 4/T021 unifies jitter via CSampler.
add_parity_test(dof
    examples/rib/tests/parity/dof-reyes.rib
    dof-reyes.tif
    examples/rib/tests/parity/dof-raytrace.rib
    dof-raytrace.tif  60)

# --- Depth of field, orthographic camera (GitHub #155): three spheres in front of, at and behind the focal plane.
# The zbuffer hider has no depth of field, so the pair is reyes and raytrace.
add_parity_test(dof-ortho
    examples/rib/tests/parity/dof-ortho-reyes.rib
    dof-ortho-reyes.tif
    examples/rib/tests/parity/dof-ortho-raytrace.rib
    dof-ortho-raytrace.tif  4)

# DofOrtho_<scene>-<hider> (GitHub #155): an orthographic camera with DepthOfField renders differently from the same scene
# without it, on reyes and on raytrace (float output; at least DOF_ORTHO_MIN_DIFFERING values differ). "float" has three
# spheres in front of, at and behind the focal plane; "unbounded" has a ground plane receding to 1e20 (an object with a very
# far bound), which must render. Red before the fix, where the orthographic aperture is forced to 0.
# Measured (GitHub #155): 5582 and 95939 values of 120000 differ on reyes, 5596 and 1313 on raytrace.
set(DOF_ORTHO_MIN_DIFFERING 500)
foreach(_hider reyes raytrace)
    foreach(_kind float unbounded)
        set(_a dof-ortho-${_kind}-${_hider})
        set(_b dof-ortho-${_kind}-none-${_hider})
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/dof-ortho-${_kind}-${_hider})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME DofOrtho_${_kind}-${_hider}
            COMMAND test_render_compare $<TARGET_FILE:orender> differ
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/parity/${_a}.rib ${_a}.tif
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/parity/${_b}.rib ${_b}.tif
                --threshold=${DOF_ORTHO_MIN_DIFFERING}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(DofOrtho_${_kind}-${_hider} PROPERTIES TIMEOUT 240 LABELS "visual;regression;dof_ortho"
            ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    endforeach()
endforeach()

# --- AOV capture without transparency: single-file "N" (surface normal) ---
add_parity_test(aov
    examples/rib/tests/parity/aov-reyes.rib
    aov-reyes.tif
    examples/rib/tests/parity/aov-raytrace.rib
    aov-raytrace.tif  20)

# --- Depth-filter default mode: raw float32 "z" AOV, teapot scene ---
# Threshold is dominated by a known raytrace gap (D7): raytrace has no
# depth-filter/zvisibilityThreshold logic yet, so it blends the background
# sentinel into silhouette-edge pixels' averaged z (observed worst-case
# ~437496 block-avg diff in world-space depth units, vs. sub-unit agreement
# everywhere else). Phase 6/S3 implements shared depth-filter modes and
# T045 re-measures/tightens this threshold once that lands.
add_parity_test(depthdefault
    examples/rib/tests/parity/depthdefault-reyes.rib
    depthdefault-reyes.tif
    examples/rib/tests/parity/depthdefault-raytrace.rib
    depthdefault-raytrace.tif  500000)

# --- Transparency: three overlapping semi-transparent spheres (front-to-back
# "over" compositing) — spec 008 Phase 5/US3/R3. Measured ~1.19 pre-refactor;
# plain color/opacity compositing is already shared behavior between hiders,
# so this threshold is not expected to move much after CCompositor lands.
add_parity_test(transparency
    examples/rib/tests/parity/transparency-reyes.rib
    transparency-reyes.tif
    examples/rib/tests/parity/transparency-raytrace.rib
    transparency-raytrace.tif  20)

# --- Matte: a Matte 1 (holdout) sphere partially covering a background
# sphere, plus a normal (non-matte) sphere as a control — spec 008 Phase
# 5/US3/R3. Measured ~3.94 pre-refactor in the rgba channel; matte holdout
# semantics already agree between hiders here (D8 only manifests in the AOV
# channel — see transparency-matte-aov below).
add_parity_test(matte
    examples/rib/tests/parity/matte-reyes.rib
    matte-reyes.tif
    examples/rib/tests/parity/matte-raytrace.rib
    matte-raytrace.tif  20)

# --- Combined effect: an "N" AOV surface behind a semi-transparent sphere,
# plus a separate Matte 1 sphere — spec 008 Phase 5/US3/R3/S4. This is the
# TDD Red gate for T028: measured ~255.00 (maxed out) pre-refactor because
# raytrace's CPrimaryBundle::postShade only copies extra AOV channels on the
# first hit (D6) and doesn't apply the matte holdout to the AOV channel (D8)
# — both spheres show up as separate uncomposited "ghost" layers instead of
# being properly over-composited/held-out the way reyes's rasterEnd already
# does. Threshold set tight (matches the plain "aov" scene) so it fails now
# and is expected to go green once CCompositor (T029-T032) lands; re-measure
# and tighten further at T035.
add_parity_test(transparency-matte-aov
    examples/rib/tests/parity/transparency-matte-aov-reyes.rib
    transparency-matte-aov-reyes.tif
    examples/rib/tests/parity/transparency-matte-aov-raytrace.rib
    transparency-matte-aov-raytrace.tif  25)

# --- Pixel filter support (GitHub #383): an edge at x = 10.3 under a gaussian 2 2 (radius 1 pixel); a pixel
# more than the radius from the edge reads exactly 0, in colour and in the non-composited "N" AOV, under
# both hiders and both filter modes. The raytrace hider used to give a pixel past the support the weight
# of the filter's outermost cell (colour 0.048 at x = 11, N 4.8 percent of its plateau).
foreach(_hider reyes raytrace)
    foreach(_mode precomputed continuous)
        foreach(_disp rgb N)
            if(_disp STREQUAL "N")
                set(_chan 2)
            else()
                set(_chan 0)
            endif()
            set(_name FilterSupport_${_hider}_${_mode}_${_disp})
            set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/filter-support-${_hider}-${_mode}-${_disp})
            file(MAKE_DIRECTORY ${_scratch})
            set(FS_HIDER ${_hider})
            set(FS_MODE ${_mode})
            set(FS_DISPLAY ${_disp})
            set(FS_OUT ${_name}.tif)
            configure_file(${CMAKE_CURRENT_SOURCE_DIR}/filter-support/edge.rib.in ${_scratch}/edge.rib @ONLY)
            add_test(NAME ${_name}
                COMMAND test_filter_support $<TARGET_FILE:orender> ${_scratch}/edge.rib ${_name}.tif ${_chan} 10.3 1.0
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(${_name} PROPERTIES
                TIMEOUT     120
                LABELS      "parity;regression"
                ENVIRONMENT "${VISUAL_ENV}"
                DEPENDS     orender)
        endforeach()
    endforeach()
endforeach()

# --- Depth-filter modes: same three overlapping semi-transparent spheres as
# "transparency" above, but rendered with PixelSamples 4 4 (so min/max/avg
# diverge across a pixel's subsample grid, not just within one fragment
# list) and a "z" AOV output. A zthreshold of 0.4 excludes the back sphere
# (opacity 0.35) from z-visibility, exercising FR-013 alongside the mode
# dispatch. This is the TDD Red gate for T039/T040-T043: raytrace has
# neither depth-filter-mode dispatch nor zvisibilityThreshold logic yet
# (raytracer.cpp always emits the first hit's z, D7), so threshold is left
# loose until CCompositor::evaluateDepth lands; T045 re-measures/tightens.
add_parity_test(depthfilter-min
    examples/rib/tests/parity/depthfilter-min-reyes.rib
    depthfilter-min-reyes.tif
    examples/rib/tests/parity/depthfilter-min-raytrace.rib
    depthfilter-min-raytrace.tif  500000)

add_parity_test(depthfilter-max
    examples/rib/tests/parity/depthfilter-max-reyes.rib
    depthfilter-max-reyes.tif
    examples/rib/tests/parity/depthfilter-max-raytrace.rib
    depthfilter-max-raytrace.tif  500000)

add_parity_test(depthfilter-avg
    examples/rib/tests/parity/depthfilter-avg-reyes.rib
    depthfilter-avg-reyes.tif
    examples/rib/tests/parity/depthfilter-avg-raytrace.rib
    depthfilter-avg-raytrace.tif  500000)

add_parity_test(depthfilter-mid
    examples/rib/tests/parity/depthfilter-mid-reyes.rib
    depthfilter-mid-reyes.tif
    examples/rib/tests/parity/depthfilter-mid-raytrace.rib
    depthfilter-mid-raytrace.tif  500000)

# --- Depth-filter determinism (fix/stochastic-depthfilter-race). The reyes
# hider writes C_INFINITY directly for a bucket with nothing queued, while the
# average/midpoint filters used to sum sixteen C_INFINITY subsamples in float
# for a bucket that had objects queued but no visible surface, landing one
# rounding step above it. Which buckets have objects queued depends on thread
# timing, so multi-threaded renders differed run to run.
#   DepthFilter_BackgroundExact_*: one single-threaded render; no z above
#     C_INFINITY (fails deterministically without the fix).
#   DepthFilter_Determinism_*: six renders at the default thread count, jitter
#     off; z bit-identical across runs.
#
# Spec 039: add_determinism_sweep() below runs every non-GI scene under each
# orender configuration (FR-030); the scenes are listed in determinism-scenes.cmake.
macro(add_depth_determinism_test NAME RIB OUTPUT RUNS)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/determinism-${NAME})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME ${NAME}
        COMMAND test_depth_determinism $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/${RIB} ${OUTPUT} ${RUNS} ${ARGN}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(${NAME} PROPERTIES
        TIMEOUT     360
        LABELS      "visual;regression;determinism"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endmacro()

# Spec 039 (T082): each of these scenes is also run once per thread count, -t:1 against -t:2
# against -t:4, bit for bit (the cross-configuration mode of test_depth_determinism). The
# scenes are jitter 0 and unpinned, so the sampler is not involved: no prepended option.
macro(add_thread_configs_test NAME RIB OUTPUT)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/determinism-${NAME})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME ${NAME}
        COMMAND test_depth_determinism --configs "-t:1|-t:2|-t:4" --outputs ${OUTPUT}
            $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/${RIB}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(${NAME} PROPERTIES
        TIMEOUT     360
        LABELS      "visual;regression;determinism"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endmacro()

foreach(_mode avg mid)
    add_depth_determinism_test(DepthFilter_BackgroundExact_${_mode}
        examples/rib/tests/depthfilter-determinism-${_mode}-reyes.rib
        depthfilter-determinism-${_mode}.tif 1 -t:1)
    add_depth_determinism_test(DepthFilter_Determinism_${_mode}
        examples/rib/tests/depthfilter-determinism-${_mode}-reyes.rib
        depthfilter-determinism-${_mode}.tif 6)
    add_thread_configs_test(DepthFilter_DeterminismThreads_${_mode}
        examples/rib/tests/depthfilter-determinism-${_mode}-reyes.rib
        depthfilter-determinism-${_mode}.tif)
endforeach()

# --- Colour determinism (fix/reyes-ulp-determinism, GitHub #48): the same
# spheres, jitter off, float RGBA; twelve renders at the default thread count
# must be bit-identical (before the fix, about one render in eight differed). A pixel centre on a micropolygon edge shared by two grids
# used to be counted by both (#50), and the two equal-depth fragments reached
# the pixel in thread-dependent order: compositing them either way moved one
# channel by a float ULP. Fixed by #50's watertight edge test.
foreach(_variant transparent opaque)
    add_depth_determinism_test(ColorDeterminism_${_variant}
        examples/rib/tests/color-determinism-${_variant}-reyes.rib
        color-determinism-${_variant}.tif 12)
    add_thread_configs_test(ColorDeterminism_Threads_${_variant}
        examples/rib/tests/color-determinism-${_variant}-reyes.rib
        color-determinism-${_variant}.tif)
endforeach()

# --- Determinism sweep (spec 039, FR-030, FR-031) -------------------------------------------
# add_determinism_sweep(<name> <rib> <outputs...> [CONFIGS <list>] [COPY <dir>...] [FILES <file>...] [FLOAT] [DEPTH])
#
# Renders the scene once per orender configuration and requires every listed output to be
# bit-identical across them. The scene is rendered with a sampler forced on (a prepended
# option line: DETERMINISM_SWEEP_SAMPLER, sobol by default, so that T103 can run the sweep once
# per backend with -DDETERMINISM_SWEEP_SAMPLER=pmj02 or independent) and without its
# numthreads pin, so that a pinned scene really runs multithreaded. 8-bit outputs are compared
# with their dither on: since T095 the dither is a hash of pixel and channel (until then
# `--no-dither` turned it off). The default configurations are one thread, the default
# thread count, two threads, four threads, and two processes; the `-P` entry never carries
# `-t`, because orender then turns threads off in the children (research M1, caveat a).
#
#   <rib>      relative to the source directory
#   <outputs>  every file the scene's Displays write (a "z" display included)
#   CONFIGS    a '|'-separated list overriding the default
#   COPY       directories (relative to the source directory) copied to the scratch
#              directory, for scenes that read relative archive paths
#   FILES      (spec 040) files the scene writes, relative to the scratch directory (a photon map, an
#              irradiance cache): `--files`, removed before each configuration and compared byte for
#              byte across them
#   FLOAT      (spec 040) `--float`: colour and alpha are written as float whatever the scene's Quantize
#   DEPTH      (spec 040) `--depth <name>-z.tif`: a depth display is added after the scene's first Display
#              line, and <name>-z.tif is compared with the outputs
#
# The tests are DeterminismSweep_<name>, labelled `determinism-sweep` (the default set also gets `determinism`)
# (see determinism-scenes.cmake for the scenes and for what the label set is, per research M3).
set(DETERMINISM_SOBOL_LINE "Option \"sampling\" \"sampler\" [\"sobol\"]")
set(DETERMINISM_SWEEP_SAMPLER "sobol" CACHE STRING "Sampler the determinism sweep forces on (sobol, pmj02 or independent)")
set(DETERMINISM_SWEEP_LINE "Option \"sampling\" \"sampler\" [\"${DETERMINISM_SWEEP_SAMPLER}\"]")
set(DETERMINISM_DEFAULT_CONFIGS "-t:1||-t:2|-t:4|-P:2")
# `determinism-sweep` is the opt-in label of the full sweep: the tests carry no `visual` or `regression`
# label, so `-L visual` and `-L regression` do not select them. determinism-scenes.cmake adds `determinism`
# to the scenes of the default set. A full run without the sweep is `ctest -LE determinism-sweep`.
set(DETERMINISM_SWEEP_LABELS "determinism-sweep")
function(add_determinism_sweep NAME RIB)
    cmake_parse_arguments(ARG "FLOAT;DEPTH" "CONFIGS" "COPY;FILES" ${ARGN})
    set(_outputs ${ARG_UNPARSED_ARGUMENTS})
    if(NOT _outputs)
        message(FATAL_ERROR "add_determinism_sweep(${NAME}): no outputs listed")
    endif()
    set(_extra "")
    if(ARG_FLOAT)
        list(APPEND _extra --float)
    endif()
    if(ARG_DEPTH)
        list(APPEND _outputs ${NAME}-z.tif)
        list(APPEND _extra --depth ${NAME}-z.tif)
    endif()
    if(ARG_FILES)
        list(JOIN ARG_FILES "," _files_arg)
        list(APPEND _extra --files ${_files_arg})
    endif()
    list(JOIN _outputs "," _outputs_arg)
    if(ARG_CONFIGS)
        set(_configs "${ARG_CONFIGS}")
    else()
        set(_configs "${DETERMINISM_DEFAULT_CONFIGS}")
    endif()
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/determinism-sweep/${NAME})
    file(MAKE_DIRECTORY ${_scratch})
    foreach(_dir IN LISTS ARG_COPY)
        file(COPY ${CMAKE_SOURCE_DIR}/${_dir} DESTINATION ${_scratch})
    endforeach()
    add_test(NAME DeterminismSweep_${NAME}
        COMMAND test_depth_determinism --configs "${_configs}" --outputs ${_outputs_arg}
            --prepend "${DETERMINISM_SWEEP_LINE}" ${_extra}
            $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/${RIB}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(DeterminismSweep_${NAME} PROPERTIES
        TIMEOUT     1800
        LABELS      "${DETERMINISM_SWEEP_LABELS}"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
    # an -slo scene without the JIT would silently run the interpreter: disabled then (GitHub #281)
    if(("${NAME}" MATCHES "-slo$" OR "${RIB}" MATCHES "-slo\\.rib$") AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(DeterminismSweep_${NAME} PROPERTIES DISABLED TRUE)
    endif()
endfunction()

# --- Depth accuracy (fix/raytrace-midpoint-depth, GitHub #47 and #49). Three
# opaque spheres, one sample at each pixel centre; test_depth_analytic checks
# every pixel's z against the exact ray-sphere depths, so neither hider is the
# other's reference.
#   DepthAnalytic_min_*: the nearest surface's camera-space depth. Raytrace
#     used to write the distance along the ray (#49).
#   DepthAnalytic_mid_*: Sides 2, the midpoint of a sphere's front and back.
#     Raytrace stopped at the first opaque hit and never saw the back (#47).
#   DepthAnalytic_mid-sides1_*: Sides 1, the midpoint of the small sphere and
#     the large one behind it, or 0.5 * (z + clipMax) with one surface (the
#     single-surface convention both hiders keep).
set(_depth_analytic_spheres 0,0,6,1.5 0.5,0.3,3,0.5 1.9,-1,4.5,0.6)
foreach(_config min:min:2 mid:mid:2 mid-sides1:mid:1)
    string(REPLACE ":" ";" _parts ${_config})
    list(GET _parts 0 _name)
    list(GET _parts 1 _filter)
    list(GET _parts 2 _sides)
    foreach(_hider reyes raytrace)
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/depth-analytic-${_name}-${_hider})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME DepthAnalytic_${_name}_${_hider}
            COMMAND test_depth_analytic $<TARGET_FILE:orender>
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/depth-analytic-${_name}-${_hider}.rib
                depth-analytic-${_name}-${_hider}.tif ${_filter} 45 ${_sides}
                ${_depth_analytic_spheres}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(DepthAnalytic_${_name}_${_hider} PROPERTIES
            TIMEOUT     120
            LABELS      "visual;regression;depth"
            ENVIRONMENT "${VISUAL_ENV}"
            DEPENDS     orender)
    endforeach()
endforeach()

# --- Coverage accuracy (fix/reyes-watertight-coverage, GitHub #50). The same
# three spheres, transparent (opacity 0.5, constant shader): every covered
# pixel's alpha must be 1 - 0.5^k for the k surfaces along the ray. A sample
# exactly on a micropolygon edge shared by two quads used to be counted by both
# (one surface too many) or by neither (one too few); with jitter off, pixel
# centres land on the centred sphere's diagonal meridians. The same defect made
# DepthAnalytic_mid*_reyes read the front depth or lose the back surface.
foreach(_sides 1 2)
    foreach(_hider reyes raytrace)
        set(_name alpha-sides${_sides}_${_hider})
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/coverage-${_name})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME CoverageAnalytic_${_name}
            COMMAND test_depth_analytic $<TARGET_FILE:orender>
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/coverage-alpha-sides${_sides}-${_hider}.rib
                coverage-alpha-sides${_sides}-${_hider}.tif alpha=0.5 45 ${_sides}
                ${_depth_analytic_spheres}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(CoverageAnalytic_${_name} PROPERTIES
            TIMEOUT     120
            LABELS      "visual;regression;depth"
            ENVIRONMENT "${VISUAL_ENV}"
            DEPENDS     orender)
    endforeach()
endforeach()
# --- Grid T-junction cracks (fix/reyes-tjunction-cracks, GitHub #51). The
# same transparent spheres with default dicing at five shading rates: where two
# grids diced at different rates meet, their boundary polylines differ and
# leave overlap and gap slivers, so a pixel centre counts a surface twice or
# misses it. The binary-dicing scenes above pass only because no pixel centre
# falls on such a sliver; binary dicing does not close the crack. The zbuffer
# hider dices the same way but keeps no transparency, so its scenes check
# depth: a gap shows the sphere's back surface. Rate 1 is the scene without a
# rate tag.
foreach(_rate "" -r0.25 -r0.5 -r2 -r4)
    set(_name alpha-sides2-tjunction${_rate}_reyes)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/coverage-${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME CoverageAnalytic_${_name}
        COMMAND test_depth_analytic $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/coverage-alpha-sides2-tjunction${_rate}-reyes.rib
            coverage-alpha-sides2-tjunction${_rate}-reyes.tif alpha=0.5 45 2 ${_depth_analytic_spheres}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(CoverageAnalytic_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;depth"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()
foreach(_rate -r0.5 -r2)
    set(_name min-tjunction${_rate}_zbuffer)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/depth-analytic-${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME DepthAnalytic_${_name}
        COMMAND test_depth_analytic $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/depth-analytic-min-tjunction${_rate}-zbuffer.rib
            depth-analytic-min-tjunction${_rate}-zbuffer.tif min 45 2 ${_depth_analytic_spheres}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(DepthAnalytic_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;depth"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()

# --- Oi default (fix/shader-parameter-thread-race, GitHub #60). The surface
# shader writes Ci only and the Interior/Exterior shader references Oi, which
# used to make shade() skip the Os default: Oi kept whatever the thread's
# varying buffer last held, so the sphere's front went transparent. Without a
# displacement shader no displacement-only pass refills that buffer, so the
# stale Oi shows at any thread count. The probe reads one pixel back exactly,
# RGBA = 0.3 0.3 0.5 (min_probe's Ci) and Os = 1, under the interpreter and the
# JIT. The scenes are also in the determinism sweep.
foreach(_format rslo slo)
    set(_name sphere-volume-oi-default-reyes-${_format})
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME ShaderDefaults_VolumeOi_${_format}
        COMMAND test_pixel_probe $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_name}.rib
            ${_name}.tif 16 16 0.00001 0.3 0.3 0.5 1
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(ShaderDefaults_VolumeOi_${_format} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
    if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(ShaderDefaults_VolumeOi_${_format} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- Ci default (GitHub #60), the twin of the Oi test above: empty_surface_probe
# writes neither Ci nor Oi, so the pixel must be Cs and Os exactly (0.2 0.4 0.6
# with opacity 1). The Interior/Exterior shader references Ci; without a shader
# that does, the Cs default was always filled and the test could not fail.
foreach(_format rslo slo)
    set(_name sphere-volume-ci-default-reyes-${_format})
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME ShaderDefaults_VolumeCi_${_format}
        COMMAND test_pixel_probe $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_name}.rib
            ${_name}.tif 16 16 0.00001 0.2 0.4 0.6 1
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(ShaderDefaults_VolumeCi_${_format} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
    if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(ShaderDefaults_VolumeCi_${_format} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- Dynamic-load object under the raytrace hider (GitHub #129). CDLObject::shade()
# passed -1 vertices to CShadingContext::shade(), so every DLO hit ended in a
# negative-size copy and a crash. The scene shades tests/unit/motion's dlo_sphere
# fixture with the constant shader through a real display, and the probe reads the
# centre pixel back exactly, RGBA = Cs, Os = 0.2 0.4 0.6 1, under the interpreter and
# the JIT. The dlo branch of RiGeometry loads the name it is given unchanged, so the
# scene names the fixture by its absolute path: configure_file fills the format and
# the output, then file(GENERATE) resolves the fixture's path at generate time.
foreach(_format rslo slo)
    set(_name dlo-sphere-raytrace-${_format})
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${_name})
    file(MAKE_DIRECTORY ${_scratch})
    set(FORMAT ${_format})
    set(OUTPUT ${_name}.tif)
    set(DLO_PLUGIN "$<TARGET_FILE:dlo_sphere>")
    configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/dlo-sphere-raytrace.rib.in
        ${_scratch}/${_name}.rib.genex @ONLY)
    file(GENERATE OUTPUT ${_scratch}/${_name}.rib INPUT ${_scratch}/${_name}.rib.genex)
    add_test(NAME DloShade_Raytrace_${_format}
        COMMAND test_pixel_probe $<TARGET_FILE:orender>
            ${_scratch}/${_name}.rib
            ${_name}.tif 16 16 0.00001 0.2 0.4 0.6 1
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(DloShade_Raytrace_${_format} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
    if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(DloShade_Raytrace_${_format} PROPERTIES DISABLED TRUE)
    endif()
endforeach()
unset(FORMAT)
unset(OUTPUT)
unset(DLO_PLUGIN)

# --- Displacement parity: a single sphere with the "bump_lowfreq"
# displacement shader bound (no "trace"/"displacements" attribute set on
# the raytrace side). This is the TDD Red gate for T047/T048-T051 (spec
# 008-hider-parity-convergence, Phase 7/S2): today raytrace requires an
# explicit `Attribute "trace" "displacements" [1]` opt-in to displace at all
# (ATTRIBUTES_FLAGS_DISPLACEMENTS defaults off), so its shading stays on the
# undisplaced sphere while reyes always displaces when a displacement shader
# is bound.
#
# Originally used the "dented" shader (6-octave 1/f turbulence), but that
# shader's high-frequency content aliased into each hider's independently
# adaptive dicing/tessellation grid -- reyes dices by ShadingRate, raytrace
# by ray-differential screen footprint, so the two grids sample the same
# noise field at different parametric points and produce a hairline
# ridge-vs-ridge diff that swamped the real "is this side displaced at all"
# signal (measured ~2.7/255 for both-displaced vs ~2.6/255 for the pre-fix
# one-side-disabled bug -- the metric could not tell the two apart).
# Switched to "bump_lowfreq" (single-octave, large-period noise, see
# tests/shaders/probes/bump_lowfreq.sl) so the two grids converge to nearly the same
# displaced surface; residual diff is now dominated by ordinary silhouette
# antialiasing (measured MaxBlockAvgDiff ~2.3-2.7/255, 48-53/1200 blocks
# fail across repeated runs -- some run-to-run jitter is expected from
# PixelSamples). A simulated regression (raytrace displacement forced off
# again) measures MaxBlockAvgDiff ~204/255, 240/1200 blocks fail -- an ~80x
# gap that a threshold of 6 cleanly separates: passes real parity, still
# fails the pre-fix bug.
add_parity_test(displacement
    examples/rib/tests/parity/displacement-reyes.rib
    displacement-reyes.tif
    examples/rib/tests/parity/displacement-raytrace.rib
    displacement-raytrace.tif  6)

# --- Object motion blur (spec 008 Phase 8/US6/S5, closes D10): verifies the
# raytracer's tessellation-path ray-time interpolation (cRay->time for
# patches/polygons, rv->time for quadrics) against reyes on a per-primitive
# basis, for both transform-motion (MotionBegin wraps a Translate) and
# deform-motion (MotionBegin wraps two different geometry snapshots — a
# repeated Patch/Polygon/Sphere with different data). No pre-existing example
# scene exercised object (non-camera) motion through the raytracer before
# this; all six pairs measured genuinely converged (both hiders agree on
# silhouette, streak/interpolated shape, and shading) with no correctness
# fix required — residual diff is ordinary silhouette antialiasing on a
# curved/moving edge. Thresholds set at the standard 20 used for
# flatshade/transparency/matte, except motion-patches-deform (measured
# ~16.8-17.1 across repeated runs, a curved bicubic patch flattening over
# the shutter interval produces more silhouette-edge shading gradient than
# the other five) which got a slightly looser 25 for run-to-run margin.
# Spec 039 (T100): with the sampler the renders are deterministic; the
# worst diffs over 5 runs (parity-thresholds.md) are 0.77 (patches-translate,
# now 8), 1.75 (quadrics-translate, now 6) and 11.11 (patches-deform, now 20).
add_parity_test(motion-patches-translate
    examples/rib/tests/parity/motion-patches-translate-reyes.rib
    motion-patches-translate-reyes.tif
    examples/rib/tests/parity/motion-patches-translate-raytrace.rib
    motion-patches-translate-raytrace.tif  8)

add_parity_test(motion-patches-deform
    examples/rib/tests/parity/motion-patches-deform-reyes.rib
    motion-patches-deform-reyes.tif
    examples/rib/tests/parity/motion-patches-deform-raytrace.rib
    motion-patches-deform-raytrace.tif  20)

add_parity_test(motion-polygons-translate
    examples/rib/tests/parity/motion-polygons-translate-reyes.rib
    motion-polygons-translate-reyes.tif
    examples/rib/tests/parity/motion-polygons-translate-raytrace.rib
    motion-polygons-translate-raytrace.tif  20)

add_parity_test(motion-polygons-deform
    examples/rib/tests/parity/motion-polygons-deform-reyes.rib
    motion-polygons-deform-reyes.tif
    examples/rib/tests/parity/motion-polygons-deform-raytrace.rib
    motion-polygons-deform-raytrace.tif  20)

add_parity_test(motion-quadrics-translate
    examples/rib/tests/parity/motion-quadrics-translate-reyes.rib
    motion-quadrics-translate-reyes.tif
    examples/rib/tests/parity/motion-quadrics-translate-raytrace.rib
    motion-quadrics-translate-raytrace.tif  6)

add_parity_test(motion-quadrics-deform
    examples/rib/tests/parity/motion-quadrics-deform-reyes.rib
    motion-quadrics-deform-reyes.tif
    examples/rib/tests/parity/motion-quadrics-deform-raytrace.rib
    motion-quadrics-deform-raytrace.tif  20)

# --- Combined effect: FR-002's DOF+motion scene for this story (spec 008
# Phase 8/US6/S5) — three spheres at staggered depths through the same lens
# as the "dof" scene above (DepthOfField 2 1 5), with the middle sphere also
# translate-motion-blurred. Measured ~26.50, stable across repeated runs,
# well under the standalone "dof" scene's own residual (~45.94, threshold
# 60) — the combined scene's divergence is dominated by DOF's own D9
# residual (screen-space scatter vs true lens rays, explicitly documented
# as a bounded, not-closable-by-refactor residual, not this story's motion
# blur — motion alone converges to ~5-17 per the six scenes above).
# Threshold set at 40 (~1.5x measured, matching the margin convention used
# elsewhere in this file). Spec 039 (T100): 22.72 in 5 of 5 deterministic
# runs under the sampler, so the same convention gives ceil(1.5 x 22.72) = 35.
add_parity_test(dof-motion
    examples/rib/tests/parity/dof-motion-reyes.rib
    dof-motion-reyes.tif
    examples/rib/tests/parity/dof-motion-raytrace.rib
    dof-motion-raytrace.tif  35)

# --- Subdivision surfaces (spec 010-full-subdivision-support, US1) — same
# generic tessellation-path mechanism as the six patches/polygons/quadrics
# scenes above, exercised on CSubdivMesh/CSubdivision instead; confirms the
# mechanism needs zero subdivision-specific code (research.md R1/R2). The
# translate scene (transform-motion via MotionBegin-wrapped Translate)
# measured ~4.48, in line with the standard-threshold scenes above, so it
# keeps the default 20. The rotate scene (transform-motion via
# MotionBegin-wrapped Rotate, 75 degrees) measured ~37.8-38.3 across runs
# (confirmed stable, not an undersampling artifact -- doubling PixelSamples
# to 8x8 moved it by <0.5) -- a genuinely rotating Catmull-Clark limit
# surface's silhouette sweeps more screen area per shutter than the
# translate/deform cases above, producing more REYES-dicing-vs-raytrace-
# tessellation antialiasing residual on the edge. Threshold set at 45
# (~1.2x measured), the same margin-based convention used for dof-motion.
add_parity_test(motion-subdiv-translate
    examples/rib/tests/parity/motion-subdiv-translate-reyes.rib
    motion-subdiv-translate-reyes.tif
    examples/rib/tests/parity/motion-subdiv-translate-raytrace.rib
    motion-subdiv-translate-raytrace.tif  20)

add_parity_test(motion-subdiv-rotate
    examples/rib/tests/parity/motion-subdiv-rotate-reyes.rib
    motion-subdiv-rotate-reyes.tif
    examples/rib/tests/parity/motion-subdiv-rotate-raytrace.rib
    motion-subdiv-rotate-raytrace.tif  45)

# --- Subdivision surfaces facevarying seam (spec 010-full-subdivision-support,
# US2/T017-T020) — a 2x2-quad Catmull-Clark mesh whose center vertex is shared
# by all 4 faces, each carrying a distinct "facevarying float[2] st" corner
# value ((1.0,0.0)/(0.0,1.0)/(1.0,1.0)/(0.3,0.3)); show_st.sl colors each
# fragment by its (s,t), so a correctly-preserved seam renders 4 visibly
# distinct colors meeting at the vertex instead of collapsing to one (the
# T011-T016 bug this locks in a fix for). Both scenes pin
# Option "shaderformat" "default" ["rslo"] — the JIT (.slo) backend has an
# unrelated, pre-existing gap that drops show_st's explicit-colorspace
# "color \"rgb\" (s,t,0)" constructor entirely (see DEVNOTES_DETAILS/BUGS.md);
# pinning rslo sidesteps it and keeps this scene's result independent of the
# local machine's default shader-format configuration. ---
add_visual_test(subdiv-facevarying-seam-raytrace
    examples/rib/tests/subdiv-facevarying-seam-raytrace.rib
    subdiv-facevarying-seam-raytrace.tif  subdiv-facevarying-seam-raytrace.tif)

add_visual_test(subdiv-facevarying-seam-reyes
    examples/rib/tests/subdiv-facevarying-seam-reyes.rib
    subdiv-facevarying-seam-reyes.tif  subdiv-facevarying-seam-reyes.tif)

add_parity_test(subdiv-facevarying-seam
    examples/rib/tests/subdiv-facevarying-seam-reyes.rib
    subdiv-facevarying-seam-reyes.tif
    examples/rib/tests/subdiv-facevarying-seam-raytrace.rib
    subdiv-facevarying-seam-raytrace.tif  20)

# --- JIT/interpreter usedParameters parity (spec 014-jit-shading-parity,
# T032, SC-001's durable regression guard) --- a sphere shaded by
# parity_never_ci_oi.sl, which deliberately never assigns Ci or Oi, with
# explicit Color/Opacity attributes bound so CShadingContext::complete()'s
# default-fill fallback has a distinctive (red, opaque) value to interpolate
# into Ci/Oi. Before the T011 fix, the JIT backend's usedParameters always
# had PARAMETER_CI/PARAMETER_OI set regardless of shader content, so the
# fallback never ran under .slo and the render read uninitialized varying
# storage instead of the bound red color. Reference image is the .rslo
# render (the interpreter's default-fill path was already correct); the
# .slo variant is diffed against that same reference.
add_visual_test(sphere-parity-ci-oi-reyes
    examples/rib/tests/sphere-parity-ci-oi-reyes.rib
    sphere-parity-ci-oi-reyes.tif  sphere-parity-ci-oi-reyes.tif)

add_visual_test(sphere-parity-ci-oi-reyes-slo
    examples/rib/tests/sphere-parity-ci-oi-reyes-slo.rib
    sphere-parity-ci-oi-reyes-slo.tif  sphere-parity-ci-oi-reyes.tif)

# --- Subdivision surfaces: new tags (spec 010-full-subdivision-support,
# US3/T021-T028) — facevaryinginterpolateboundary, facevaryingpropagatecorners,
# and creasemethod, previously unsupported (any unrecognized tag hit
# CODE_BADTOKEN). Raytrace-only: these are geometry/tag-parsing correctness
# checks, not cross-hider parity checks, and the raytrace hider is this
# project's shading-correctness ground truth for facevarying/crease scenes
# (only per-ray shading, not REYES micropolygon dicing, genuinely
# supersamples shading detail). ---
add_visual_test(subdiv-new-tags-raytrace
    examples/rib/tests/subdiv-new-tags-raytrace.rib
    subdiv-new-tags-raytrace.tif  subdiv-new-tags-raytrace.tif)

# Single-tag isolation scenes (T025a) — each isolates one new tag's visible
# effect against an otherwise-identical mesh with the tag absent/defaulted.
# The facevaryingpropagatecorners scene requires "interpolateboundary" to be
# present: on this coarse 2x2-face mesh, omitting it lets the Catmull-Clark
# limit surface collapse to geometry no raytraced ray intersects at all
# (byte-identical blank renders regardless of the tag under test) -- a
# test-scene authoring pitfall, not a renderer defect.
add_visual_test(subdiv-tag-facevaryinginterpolateboundary-raytrace
    examples/rib/tests/subdiv-tag-facevaryinginterpolateboundary-raytrace.rib
    subdiv-tag-facevaryinginterpolateboundary-raytrace.tif
    subdiv-tag-facevaryinginterpolateboundary-raytrace.tif)

add_visual_test(subdiv-tag-facevaryingpropagatecorners-raytrace
    examples/rib/tests/subdiv-tag-facevaryingpropagatecorners-raytrace.rib
    subdiv-tag-facevaryingpropagatecorners-raytrace.tif
    subdiv-tag-facevaryingpropagatecorners-raytrace.tif)

add_visual_test(subdiv-tag-creasemethod-raytrace
    examples/rib/tests/subdiv-tag-creasemethod-raytrace.rib
    subdiv-tag-creasemethod-raytrace.tif
    subdiv-tag-creasemethod-raytrace.tif)

# Out-of-range tag value (T026) — facevaryinginterpolateboundary=99 must warn
# and fall back to the documented default (2), not error out.
add_visual_test(subdiv-new-tags-badvalue-raytrace
    examples/rib/tests/subdiv-new-tags-badvalue-raytrace.rib
    subdiv-new-tags-badvalue-raytrace.tif  subdiv-new-tags-badvalue-raytrace.tif)

# New tag combined with the existing hole/interpolateboundary tags (T027).
add_visual_test(subdiv-new-tags-with-hole-raytrace
    examples/rib/tests/subdiv-new-tags-with-hole-raytrace.rib
    subdiv-new-tags-with-hole-raytrace.tif  subdiv-new-tags-with-hole-raytrace.tif)

# --- Subdivision surfaces: crease-quality reproduction (spec
# 010-full-subdivision-support, US4/T029-T033). DEVNOTES.md:42-43 lists two
# open, previously-unreproduced crease-quality/efficiency reports. These four
# scenes isolate sharpness magnitude from convergence count (single low-sharpness
# crease / three low-sharpness creases converging at one vertex / a single
# high-sharpness crease / three high-sharpness creases converging at one
# vertex) so the reproduction attempt is documented as coverage regardless of
# outcome (see HIDER_PARITY.md's "Crease Quality" subsection: not reproduced —
# no code fix landed here). Raytrace-only, per this project's shading-ground-truth
# convention for crease/facevarying scenes. Registered for regression coverage
# of a previously-untested primitive configuration, not as proof of a fixed
# bug. ---
add_visual_test(subdiv-crease-convergence-control-raytrace
    examples/rib/tests/subdiv-crease-convergence-control-raytrace.rib
    subdiv-crease-convergence-control-raytrace.tif
    subdiv-crease-convergence-control-raytrace.tif)

add_visual_test(subdiv-crease-shallow-convergence-raytrace
    examples/rib/tests/subdiv-crease-shallow-convergence-raytrace.rib
    subdiv-crease-shallow-convergence-raytrace.tif
    subdiv-crease-shallow-convergence-raytrace.tif)

add_visual_test(subdiv-crease-deep-single-raytrace
    examples/rib/tests/subdiv-crease-deep-single-raytrace.rib
    subdiv-crease-deep-single-raytrace.tif
    subdiv-crease-deep-single-raytrace.tif)

add_visual_test(subdiv-crease-convergence-raytrace
    examples/rib/tests/subdiv-crease-convergence-raytrace.rib
    subdiv-crease-convergence-raytrace.tif
    subdiv-crease-convergence-raytrace.tif)

# --- Subdivision surfaces: hierarchical edits (spec 010-full-subdivision-support,
# US5/T034-T051) — RiHierarchicalSubdivisionMesh, the RISpec per-face/per-level
# tag-override primitive layered on top of a base subdivision mesh. Override-
# resolution logic lives entirely in the geometry layer (subdivisionCreator.cpp);
# no hider file gained any hierarchical-specific branch. ---

# Base valid hierarchical mesh: a 3x3-quad grid with one "hole" override on
# face 4 (the center face) and a base-level "interpolateboundary" tag. Locks
# in the T034-T045 grammar/RI-entry-point/geometry-resolution work.
add_visual_test(subdiv-hierarchical-override-raytrace
    examples/rib/tests/subdiv-hierarchical-override-raytrace.rib
    subdiv-hierarchical-override-raytrace.tif
    subdiv-hierarchical-override-raytrace.tif)

# Out-of-range override face index (T047) — an override targeting face 99 on
# a 4-face mesh must warn ("targets nonexistent face 99; skipped") and fall
# back to rendering the base mesh unmodified, not crash or corrupt state.
# Also regression-locks the nargs (nint,nfloat)-per-tag out-of-bounds-read
# fix discovered during T048 (see that task's RESULT note above).
add_visual_test(subdiv-hierarchical-override-invalid-raytrace
    examples/rib/tests/subdiv-hierarchical-override-invalid-raytrace.rib
    subdiv-hierarchical-override-invalid-raytrace.tif
    subdiv-hierarchical-override-invalid-raytrace.tif)

# Override-precedence scene (T046a) — a face carrying both a base-level tag
# and a higher-level override of the same tag; the override must win.
add_visual_test(subdiv-hierarchical-tag-override-precedence-raytrace
    examples/rib/tests/subdiv-hierarchical-tag-override-precedence-raytrace.rib
    subdiv-hierarchical-tag-override-precedence-raytrace.tif
    subdiv-hierarchical-tag-override-precedence-raytrace.tif)

# Cross-hider parity (T049) — same base hierarchical mesh/hole override,
# reyes vs. raytrace. Threshold 20 matches flatshade/aov (plain "matte"
# surface, no DOF/motion confound); measured MaxBlockAvgDiff 0.81/0.83/0.59
# across 3 runs, well inside the documented D3/D4 shading-interpolation
# residual band (tests/visual/parity-thresholds.md) — hole-face culling and
# base-topology dicing agree cleanly across hiders.
add_parity_test(subdiv-hierarchical-override
    examples/rib/tests/parity/subdiv-hierarchical-override-reyes.rib
    subdiv-hierarchical-override-reyes.tif
    examples/rib/tests/parity/subdiv-hierarchical-override-raytrace.rib
    subdiv-hierarchical-override-raytrace.tif  20)

# --- Subdivision surfaces: Loop scheme (spec 010-full-subdivision-support,
# US6/T052-T059). "loop" is accepted as a second scheme value alongside
# "catmullclark" (CLoopSubdivMesh, subdivisionLoop.{h,cpp}), sharing the same
# CObject/CSurface integration seam. An all-triangle octahedron exercises the
# scheme on both REYES (dicing) and raytrace (tessellation fallback); a mixed
# triangle/quad mesh exercises the CODE_RANGE rejection path (Edge Cases). ---
add_visual_test(subdiv-loop-reyes
    examples/rib/tests/subdiv-loop-reyes.rib
    subdiv-loop-reyes.tif
    subdiv-loop-reyes.tif)

add_visual_test(subdiv-loop-raytrace
    examples/rib/tests/subdiv-loop-raytrace.rib
    subdiv-loop-raytrace.tif
    subdiv-loop-raytrace.tif)

# Mixed triangle/quad topology under scheme="loop" must be rejected with a
# CODE_RANGE diagnostic and fall back to an empty mesh, not crash or
# silently mis-tessellate the quad face.
add_visual_test(subdiv-loop-mixed-invalid-raytrace
    examples/rib/tests/subdiv-loop-mixed-invalid-raytrace.rib
    subdiv-loop-mixed-invalid-raytrace.tif
    subdiv-loop-mixed-invalid-raytrace.tif)

# GitHub #194: a SubdivisionMesh above ~2,000 faces spilled CSubdivMesh::buildSurfaces'
# scratch memory past its first page and crashed (SIGSEGV). Each scene is a flat 50x50
# catmull-clark grid (2,500 faces); a crash fails the test (test_visual_render reports
# a non-zero orender exit) before any image comparison.
add_visual_test(subdiv-large-mesh-reyes
    examples/rib/tests/subdiv-large-mesh-reyes.rib
    subdiv-large-mesh-reyes.tif
    subdiv-large-mesh-reyes.tif)

add_visual_test(subdiv-large-mesh-raytrace
    examples/rib/tests/subdiv-large-mesh-raytrace.rib
    subdiv-large-mesh-raytrace.tif
    subdiv-large-mesh-raytrace.tif)

# The mesh that exposed #194: two Rolling Teapot parts (3,486 and 1,800 faces, open
# boundaries, mixed quads and triangles, facevarying st) that crashed buildSurfaces.
# Model by Brice Laville, CC BY 4.0 (attribution in the scene's header).
add_visual_test(subdiv-rolling-teapot-large
    examples/rib/tests/subdiv-rolling-teapot-large.rib
    subdiv-rolling-teapot-large.tif
    subdiv-rolling-teapot-large.tif)

# --- Subdivision surfaces: photon hider (spec 010-full-subdivision-support,
# Phase 9 Polish, T065-T068, FR-014). CPhotonHider never produces an image on
# its own (CPhotonHider::preDisplaySetup() sets HIDER_NODISPLAY --
# doc/Documentation/Hiders.html: "This hider does not create an image"), so
# each scene below is a two-Frame RIB: Frame 1 runs Hider "photon" against
# the story's subdivision mesh (with Attribute "photon" "string globalmap"
# set, so photons actually get traced/stored via the generic tracePhoton()
# CObject/CSurface dispatch -- confirming no subdivision-specific branch was
# needed, per FR-012/FR-013); Frame 2 is a byte-for-byte copy of the
# corresponding "-raytrace" scene's own Hider "raytrace" + Display pass. Since
# Frame 2 renders identically to the existing raytrace scene (same geometry,
# same lights, same PixelSamples), each test below reuses that scene's
# already-captured reference TIFF rather than a new one (measured: max block
# diff 0.22-1.97 across all four, well under threshold 20 -- see
# subdiv-*-photon.rib's header comments for details). Required to pass, like
# any other hider, per FR-014 ("photon-hider scenes for every other
# capability in this feature MUST pass like any other hider").
add_visual_test(subdiv-facevarying-seam-photon
    examples/rib/tests/subdiv-facevarying-seam-photon.rib
    subdiv-facevarying-seam-photon.tif
    subdiv-facevarying-seam-raytrace.tif  4)

add_visual_test(subdiv-new-tags-photon
    examples/rib/tests/subdiv-new-tags-photon.rib
    subdiv-new-tags-photon.tif
    subdiv-new-tags-raytrace.tif  4)

add_visual_test(subdiv-hierarchical-override-photon
    examples/rib/tests/subdiv-hierarchical-override-photon.rib
    subdiv-hierarchical-override-photon.tif
    subdiv-hierarchical-override-photon.tif  1)

add_visual_test(subdiv-loop-photon
    examples/rib/tests/subdiv-loop-photon.rib
    subdiv-loop-photon.tif
    subdiv-loop-raytrace.tif  2)

# --- Subdivision surfaces: authored-but-not-required scene (spec
# 010-full-subdivision-support, Phase 9 Polish, T064/T069; six sibling
# scenes formerly registered here, targeting the removed debug-visualization
# hider, were repointed at orender-wire instead by a later spec and no
# longer need this "not-required" treatment). See add_not_required_test()'s
# definition above for why this scene is registered under the
# "not-required" label instead of "visual"/"parity": it documents the one
# capability (subdivision + motion blur under the photon hider) this
# feature explicitly does not extend to the photon hider (FR-017).
# Confirmed by direct execution: the scene runs to completion (exit 0),
# just with no motion blur applied.
add_not_required_test(motion-subdiv-translate-photon
    examples/rib/tests/parity/motion-subdiv-translate-photon.rib)

# --- JIT opcode-coverage parity (spec 011-jit-opcode-parity), Phase 10/T050-T051:
# FR-011/SC-006 manual-only JIT-vs-interpreter performance comparison, one
# per US1/US3 opcode category fixed by this feature, reusing the same
# .rib/.rslo-vs-.slo pairs already registered above under "visual". `mfrom`
# has no entry here for the same reason it has no dedicated visual-parity
# fixture (see T019a's evidence note): no shader can isolate an
# `op_mfrom`-constructed matrix's value without also exercising matrix
# arithmetic (`mulmm`/`transform()`), so its performance profile is exercised
# indirectly via sphere-matrixops below rather than measured standalone.
# `gather` is included since it landed (not descoped) in Phase 7.
# Never selected by `ctest -L visual`/`-L libshader` or a bare `ctest` run —
# run explicitly: `ctest --test-dir build -L perf-manual --output-on-failure`.
add_perf_manual_test(sphere-cfrom
    examples/rib/tests/sphere-cfrom-reyes.rib
    examples/rib/tests/sphere-cfrom-reyes-slo.rib)

add_perf_manual_test(sphere-ctransform
    examples/rib/tests/sphere-ctransform-reyes.rib
    examples/rib/tests/sphere-ctransform-reyes-slo.rib)

add_perf_manual_test(sphere-matrixops
    examples/rib/tests/sphere-matrixops-reyes.rib
    examples/rib/tests/sphere-matrixops-reyes-slo.rib)

add_perf_manual_test(sphere-comparisonlogic
    examples/rib/tests/sphere-comparisonlogic-reyes.rib
    examples/rib/tests/sphere-comparisonlogic-reyes-slo.rib)

add_perf_manual_test(sphere-arrayops
    examples/rib/tests/sphere-arrayops-reyes.rib
    examples/rib/tests/sphere-arrayops-reyes-slo.rib)

add_perf_manual_test(sphere-gather
    examples/rib/tests/sphere-gather-reyes.rib
    examples/rib/tests/sphere-gather-reyes-slo.rib)

# --- Solid CSG operations (spec 013-solid-csg-operations, US1, T026): a
# sphere/cube boolean combination ("union"/"intersection"/"difference")
# across all three geometry-domain-resolved hiders (raytrace, reyes,
# zbuffer), exercising SC-001/SC-002 hider-identical CSG resolution. The box
# operand is built from 6 raw "Patch \"bilinear\"" statements rather than
# Polygon/Geometry "cube" -- CPolygonMesh leaf operands are an explicitly
# deferred follow-up outside this feature's scope (csgTree.cpp's
# csgTessellateOperand diagnostic), while CBilinearPatch is a CSurface
# subclass and tessellates through the same supported quadric-operand path.
# The camera is deliberately rotated in every scene (matching the rotated
# bounding-box regression discovered during this feature's own
# implementation) so this suite doubles as permanent coverage for that bug
# class, not just a fresh-feature smoke test.
add_visual_test(csg-sphere-cube-union-raytrace
    examples/rib/tests/csg-sphere-cube-union-raytrace.rib
    csg-sphere-cube-union-raytrace.tif
    csg-sphere-cube-union-raytrace.tif)

add_visual_test(csg-sphere-cube-union-reyes
    examples/rib/tests/csg-sphere-cube-union-reyes.rib
    csg-sphere-cube-union-reyes.tif
    csg-sphere-cube-union-reyes.tif)

add_visual_test(csg-sphere-cube-union-zbuffer
    examples/rib/tests/csg-sphere-cube-union-zbuffer.rib
    csg-sphere-cube-union-zbuffer.tif
    csg-sphere-cube-union-zbuffer.tif)

add_visual_test(csg-sphere-cube-intersection-raytrace
    examples/rib/tests/csg-sphere-cube-intersection-raytrace.rib
    csg-sphere-cube-intersection-raytrace.tif
    csg-sphere-cube-intersection-raytrace.tif)

add_visual_test(csg-sphere-cube-intersection-reyes
    examples/rib/tests/csg-sphere-cube-intersection-reyes.rib
    csg-sphere-cube-intersection-reyes.tif
    csg-sphere-cube-intersection-reyes.tif)

add_visual_test(csg-sphere-cube-intersection-zbuffer
    examples/rib/tests/csg-sphere-cube-intersection-zbuffer.rib
    csg-sphere-cube-intersection-zbuffer.tif
    csg-sphere-cube-intersection-zbuffer.tif)

add_visual_test(csg-sphere-cube-difference-raytrace
    examples/rib/tests/csg-sphere-cube-difference-raytrace.rib
    csg-sphere-cube-difference-raytrace.tif
    csg-sphere-cube-difference-raytrace.tif)

add_visual_test(csg-sphere-cube-difference-reyes
    examples/rib/tests/csg-sphere-cube-difference-reyes.rib
    csg-sphere-cube-difference-reyes.tif
    csg-sphere-cube-difference-reyes.tif)

add_visual_test(csg-sphere-cube-difference-zbuffer
    examples/rib/tests/csg-sphere-cube-difference-zbuffer.rib
    csg-sphere-cube-difference-zbuffer.tif
    csg-sphere-cube-difference-zbuffer.tif)

# Spec 021 T056: a single open quadric operand closed by its implied caps
# (FR-021). References approved from 4x crops; see
# specs/021-deferred-csg-evaluation/reference-regeneration.md.

add_visual_test(csg-open-quadric-caps-raytrace
    examples/rib/tests/csg-open-quadric-caps-raytrace.rib
    csg-open-quadric-caps-raytrace.tif
    csg-open-quadric-caps-raytrace.tif)

add_visual_test(csg-open-quadric-caps-reyes
    examples/rib/tests/csg-open-quadric-caps-reyes.rib
    csg-open-quadric-caps-reyes.tif
    csg-open-quadric-caps-reyes.tif)

add_visual_test(csg-open-quadric-caps-zbuffer
    examples/rib/tests/csg-open-quadric-caps-zbuffer.rib
    csg-open-quadric-caps-zbuffer.tif
    csg-open-quadric-caps-zbuffer.tif)

# Spec 013 T027: two spheres unioned with a tight vs. loose "solid"
# "tessellationtolerance" attribute (inert since spec 021, FR-023), plus a
# NURBS (RiNuPatch) and a Catmull-Clark subdivision operand, each unioned
# with a sphere primitive.
add_visual_test(csg-sphere-sphere-tight-tolerance-raytrace
    examples/rib/tests/csg-sphere-sphere-tight-tolerance-raytrace.rib
    csg-sphere-sphere-tight-tolerance-raytrace.tif
    csg-sphere-sphere-tight-tolerance-raytrace.tif)

add_visual_test(csg-sphere-sphere-loose-tolerance-raytrace
    examples/rib/tests/csg-sphere-sphere-loose-tolerance-raytrace.rib
    csg-sphere-sphere-loose-tolerance-raytrace.tif
    csg-sphere-sphere-loose-tolerance-raytrace.tif)

add_visual_test(csg-nurbs-sphere-union-raytrace
    examples/rib/tests/csg-nurbs-sphere-union-raytrace.rib
    csg-nurbs-sphere-union-raytrace.tif
    csg-nurbs-sphere-union-raytrace.tif)

add_visual_test(csg-subdivision-sphere-union-raytrace
    examples/rib/tests/csg-subdivision-sphere-union-raytrace.rib
    csg-subdivision-sphere-union-raytrace.tif
    csg-subdivision-sphere-union-raytrace.tif)

# T030 (US2, SC-003): a solid tree four operation levels deep --
# difference(union(intersection(sphereA, sphereB), sphereC), sphereD) --
# exercising bottom-up nested resolution (csgResolveNode) with all three
# operation types mixed in one tree, not just two-operand single-op trees.
add_visual_test(csg-nested-tree-4-level-raytrace
    examples/rib/tests/csg-nested-tree-4-level-raytrace.rib
    csg-nested-tree-4-level-raytrace.tif
    csg-nested-tree-4-level-raytrace.tif)

# T031 (US2): a SolidBegin/SolidEnd CSG block declared inside
# ObjectBegin/ObjectEnd resolves exactly once at ObjectEnd time; each of the
# three ObjectInstance replays below reuses that one resolved boolean result
# under its own transform (two plain translations show the same notch
# orientation; the third, additionally rotated 90 degrees, shows the notch
# reoriented -- proving per-instance transforms apply independently, not a
# cached image).
add_visual_test(csg-object-instance-reuse-raytrace
    examples/rib/tests/csg-object-instance-reuse-raytrace.rib
    csg-object-instance-reuse-raytrace.tif
    csg-object-instance-reuse-raytrace.tif)

# T036 (US3, SC-004), rewritten by spec 056 (FR-011, FR-012): a "difference" solid (sphere minus sphere) with both Interior and Exterior fog
# shaders and a mirror surface. Interior and Exterior are the volumes of the surface a ray leaves, CSG or not, so the camera hits carry no fog
# and the fog is on the reflected rays that leave a fragment, by the side they enter (the Exterior, blue, off the outside of the solid). The
# scene is viewed from an angle that also reveals the cut-away notch. The reference is approved image by image (spec 056, T100).
add_visual_test(csg-sphere-sphere-difference-interior-raytrace
    examples/rib/tests/csg-sphere-sphere-difference-interior-raytrace.rib
    csg-sphere-sphere-difference-interior-raytrace.tif
    csg-sphere-sphere-difference-interior-raytrace.tif)

# T036 companion (US3, SC-004), rewritten by spec 056 (FR-011, FR-012): same solid with the camera inside the solid's own material (world
# origin, inside the outer sphere and outside the bite sphere). The reflected rays leave into the interior side, so the Interior fog (red)
# tints the reflections throughout, while the camera hits themselves carry none. Paired with the scene above it shows the two sides.
add_visual_test(csg-sphere-sphere-difference-interior-raytrace-inside
    examples/rib/tests/csg-sphere-sphere-difference-interior-raytrace-inside.rib
    csg-sphere-sphere-difference-interior-raytrace-inside.tif
    csg-sphere-sphere-difference-interior-raytrace-inside.tif)

# ---------------------------------------------------------------------------
# Deferred CSG evaluation (spec 021-deferred-csg-evaluation)
# ---------------------------------------------------------------------------

# T013: diagnostic guards for the malformed solid scenes (FR-019). Each pins
# today's diagnostic text, so a later change cannot silently alter it. orender
# exits non-zero after a RIB error, so only a crash fails the render step.
add_csg_metric_test(NAME malformed-bogus-operation
    RENDERS examples/rib/tests/csg-malformed-bogus-operation.rib
    LOG_PASS "Unknown solid operation: bogus"
    ALLOW_RENDER_ERROR)
add_csg_metric_test(NAME malformed-nested-in-primitive
    RENDERS examples/rib/tests/csg-malformed-nested-in-primitive.rib
    LOG_PASS "SolidBegin/SolidEnd cannot be nested inside a \"primitive\" solid block"
    ALLOW_RENDER_ERROR)
add_csg_metric_test(NAME malformed-unmatched-solidend
    RENDERS examples/rib/tests/csg-malformed-unmatched-solidend.rib
    LOG_PASS "Bad scope for \"RiSolidEnd\""
    ALLOW_RENDER_ERROR)
# T063 (spec 021, formerly malformed-procedural-in-primitive): a procedural
# operand whose archive is missing is accepted at capture (FR-024); its
# expansion reports exactly one archive-open diagnostic and contributes
# nothing, so the block's sphere renders, solid and without gaps.
add_csg_metric_test(NAME procedural-missing-archive
    RENDERS examples/rib/tests/csg-procedural-missing-archive.rib:csg-procedural-missing-archive.tif
    METRIC
        "--enclosed-holes csg-procedural-missing-archive.tif"
        "--annuli csg-procedural-missing-archive.tif --center 100,100 --solid disc:100,100,40"
    LOG_PASS "Failed to (find|open) \"nonexistent\\.rib"
    LOG_FAIL "nonexistent\\.rib.*nonexistent\\.rib"
    LOG_FAIL "RiProcedural cannot be declared inside a SolidBegin block"
    ALLOW_RENDER_ERROR)

# GitHub #193: a solid under transform motion renders where the same primitive renders without
# the solid (the shutter-close key of the rebase used to be applied a second time), and Reyes
# raises no "Too many eye splits". Each hider's solid render is compared with its no-solid control.
foreach(_hider reyes raytrace)
    add_csg_metric_test(NAME Motion_torus_solid_${_hider}
        RENDERS
            examples/rib/tests/csg-motion-torus-solid-${_hider}.rib:csg-motion-torus-solid-${_hider}.tif
            examples/rib/tests/csg-motion-torus-nosolid-${_hider}.rib:csg-motion-torus-nosolid-${_hider}.tif
        METRIC
            "--region-compare csg-motion-torus-solid-${_hider}.tif csg-motion-torus-nosolid-${_hider}.tif --include frame --threshold 2"
        LOG_FAIL "Too many eye splits")
endforeach()

# GitHub #212: Reyes under an orthographic camera needs no perspective divide, so a primitive
# crossing the eye plane is diced, not split to the eye-split limit (317,440 warnings for one
# polygon). The third scene genuinely runs out of eye splits: one warning for the primitive.
add_csg_metric_test(NAME EyeSplit_ortho_plane_reyes TEST_NAME EyeSplit_ortho_plane_reyes
    RENDERS examples/rib/tests/eyesplit-ortho-plane-reyes.rib:eyesplit-ortho-plane-reyes.tif
    LOG_FAIL "Too many eye splits"
    LABELS "eye_splits;visual")
add_csg_metric_test(NAME EyeSplit_ortho_sphere_reyes TEST_NAME EyeSplit_ortho_sphere_reyes
    RENDERS examples/rib/tests/eyesplit-ortho-sphere-reyes.rib:eyesplit-ortho-sphere-reyes.tif
    LOG_FAIL "Too many eye splits" "\\(null\\)"
    LABELS "eye_splits;visual")
add_csg_metric_test(NAME EyeSplit_limit_warns_once TEST_NAME EyeSplit_limit_warns_once
    RENDERS examples/rib/tests/eyesplit-limit-persp-reyes.rib:eyesplit-limit-persp-reyes.tif
    LOG_PASS "Too many eye splits for primitive \"plane\""
    LOG_FAIL "Too many eye splits.*Too many eye splits"
    LABELS "eye_splits;visual")

# --- Phase 3, User Story 1 (T034-T042): render-and-measure checks ----------
# Arguments mirror specs/021-deferred-csg-evaluation/tools/baseline.py, which ran
# them on master; baseline-timings.md records which legs were red there and
# which are guards (T036, T041 and several T038 legs pass on master).

# T034: the hero scene (sphere minus open cylinder): clear hole, solid ring, the far
# rim, near seam (a colour step: the operands have their own colours, since the
# lit hole wall and the sphere shade to the same brightness at some angles) and
# silhouette within 1 px of their analytic radii, and no see-through gaps.
add_csg_metric_test(NAME Seam_hero_raytrace_800
    RENDERS
        examples/rib/tests/csg-hero-raytrace-800.rib:csg-hero-raytrace-800.tif
    METRIC
        "--annuli csg-hero-raytrace-800.tif --center 400,250 --clear disc:400,250,45.6 --solid annulus:400,250,45.6,122.7 --seam 45.6 --seam 61.7:rgb --seam 122.7 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-raytrace-800.tif --exclude disc:400,250,45.6")

add_csg_metric_test(NAME Seam_hero_raytrace_1600
    RENDERS
        examples/rib/tests/csg-hero-raytrace-1600.rib:csg-hero-raytrace-1600.tif
    METRIC
        "--annuli csg-hero-raytrace-1600.tif --center 800,500 --clear disc:800,500,91.2 --solid annulus:800,500,91.2,245.4 --seam 91.2 --seam 123.4:rgb --seam 245.4 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-raytrace-1600.tif --exclude disc:800,500,91.2")

add_csg_metric_test(NAME Seam_hero_reyes_800
    RENDERS
        examples/rib/tests/csg-hero-reyes-800.rib:csg-hero-reyes-800.tif
    METRIC
        "--annuli csg-hero-reyes-800.tif --center 400,250 --clear disc:400,250,45.6 --solid annulus:400,250,45.6,122.7 --seam 45.6 --seam 61.7:rgb --seam 122.7 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-reyes-800.tif --exclude disc:400,250,45.6")

add_csg_metric_test(NAME Seam_hero_reyes_1600
    RENDERS
        examples/rib/tests/csg-hero-reyes-1600.rib:csg-hero-reyes-1600.tif
    METRIC
        "--annuli csg-hero-reyes-1600.tif --center 800,500 --clear disc:800,500,91.2 --solid annulus:800,500,91.2,245.4 --seam 91.2 --seam 123.4:rgb --seam 245.4 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-reyes-1600.tif --exclude disc:800,500,91.2")

add_csg_metric_test(NAME Seam_hero_zbuffer_800
    RENDERS
        examples/rib/tests/csg-hero-zbuffer-800.rib:csg-hero-zbuffer-800.tif
    METRIC
        "--annuli csg-hero-zbuffer-800.tif --center 400,250 --clear disc:400,250,45.6 --solid annulus:400,250,45.6,122.7 --seam 45.6 --seam 61.7:rgb --seam 122.7 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-zbuffer-800.tif --exclude disc:400,250,45.6")

add_csg_metric_test(NAME Seam_hero_zbuffer_1600
    RENDERS
        examples/rib/tests/csg-hero-zbuffer-1600.rib:csg-hero-zbuffer-1600.tif
    METRIC
        "--annuli csg-hero-zbuffer-1600.tif --center 800,500 --clear disc:800,500,91.2 --solid annulus:800,500,91.2,245.4 --seam 91.2 --seam 123.4:rgb --seam 245.4 --tolerance 1 --margin 2"
        "--enclosed-holes csg-hero-zbuffer-1600.tif --exclude disc:800,500,91.2")

# T035: sphere minus cube: every seam within 1 px of the exact sphere/cube-face
# circles (from the scene headers), in every hider; edges are colour steps
# between the differently coloured operands (--edge-mode rgb).
add_csg_metric_test(NAME Seam_spherecube_raytrace_800
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-raytrace-800.rib:csg-sphere-cube-difference-raytrace-800.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-raytrace-800.tif --camera 40 800 500 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-raytrace-800.tif")

add_csg_metric_test(NAME Seam_spherecube_raytrace_1600
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-raytrace-1600.rib:csg-sphere-cube-difference-raytrace-1600.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-raytrace-1600.tif --camera 40 1600 1000 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-raytrace-1600.tif")

add_csg_metric_test(NAME Seam_spherecube_reyes_800
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-reyes-800.rib:csg-sphere-cube-difference-reyes-800.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-reyes-800.tif --camera 40 800 500 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-reyes-800.tif")

add_csg_metric_test(NAME Seam_spherecube_reyes_1600
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-reyes-1600.rib:csg-sphere-cube-difference-reyes-1600.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-reyes-1600.tif --camera 40 1600 1000 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-reyes-1600.tif")

add_csg_metric_test(NAME Seam_spherecube_zbuffer_800
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-zbuffer-800.rib:csg-sphere-cube-difference-zbuffer-800.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-zbuffer-800.tif --camera 40 800 500 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-zbuffer-800.tif")

add_csg_metric_test(NAME Seam_spherecube_zbuffer_1600
    RENDERS
        examples/rib/tests/csg-sphere-cube-difference-zbuffer-1600.rib:csg-sphere-cube-difference-zbuffer-1600.tif
    METRIC
        "--projected-curve csg-sphere-cube-difference-zbuffer-1600.tif --camera 40 1600 1000 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0,0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,-0.5,0,0,1,0,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --circle 0,0,-0.5,0,0,1,0.866025 --clip-box 0.1,-0.5,-0.5,1.1,0.5,0.5 --facing 0,0,0 --tolerance 1 --edge-mode rgb"
        "--enclosed-holes csg-sphere-cube-difference-zbuffer-1600.tif")

# T036 (guard on master): flush and coincident faces leave no internal or leftover
# skin (FR-022).
add_csg_metric_test(NAME Seam_coincident_union_raytrace
    RENDERS
        examples/rib/tests/csg-coincident-union-raytrace.rib:csg-coincident-union-raytrace.tif
        examples/rib/tests/csg-coincident-union-expected-raytrace.rib:csg-coincident-union-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-union-raytrace.tif"
        "--region-compare csg-coincident-union-raytrace.tif csg-coincident-union-expected-raytrace.tif --include frame --threshold 20")

add_csg_metric_test(NAME Seam_coincident_union_reyes
    RENDERS
        examples/rib/tests/csg-coincident-union-reyes.rib:csg-coincident-union-reyes.tif
        examples/rib/tests/csg-coincident-union-expected-raytrace.rib:csg-coincident-union-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-union-reyes.tif"
        "--region-compare csg-coincident-union-reyes.tif csg-coincident-union-expected-raytrace.tif --include frame --threshold 20")

add_csg_metric_test(NAME Seam_coincident_union_zbuffer
    RENDERS
        examples/rib/tests/csg-coincident-union-zbuffer.rib:csg-coincident-union-zbuffer.tif
        examples/rib/tests/csg-coincident-union-expected-raytrace.rib:csg-coincident-union-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-union-zbuffer.tif"
        "--region-compare csg-coincident-union-zbuffer.tif csg-coincident-union-expected-raytrace.tif --include frame --threshold 20")

add_csg_metric_test(NAME Seam_coincident_difference_raytrace
    RENDERS
        examples/rib/tests/csg-coincident-difference-raytrace.rib:csg-coincident-difference-raytrace.tif
        examples/rib/tests/csg-coincident-difference-expected-raytrace.rib:csg-coincident-difference-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-difference-raytrace.tif"
        "--region-compare csg-coincident-difference-raytrace.tif csg-coincident-difference-expected-raytrace.tif --include frame --threshold 20")

add_csg_metric_test(NAME Seam_coincident_difference_reyes
    RENDERS
        examples/rib/tests/csg-coincident-difference-reyes.rib:csg-coincident-difference-reyes.tif
        examples/rib/tests/csg-coincident-difference-expected-raytrace.rib:csg-coincident-difference-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-difference-reyes.tif"
        "--region-compare csg-coincident-difference-reyes.tif csg-coincident-difference-expected-raytrace.tif --include frame --threshold 20")

add_csg_metric_test(NAME Seam_coincident_difference_zbuffer
    RENDERS
        examples/rib/tests/csg-coincident-difference-zbuffer.rib:csg-coincident-difference-zbuffer.tif
        examples/rib/tests/csg-coincident-difference-expected-raytrace.rib:csg-coincident-difference-expected-raytrace.tif
    METRIC
        "--enclosed-holes csg-coincident-difference-zbuffer.tif"
        "--region-compare csg-coincident-difference-zbuffer.tif csg-coincident-difference-expected-raytrace.tif --include frame --threshold 20")

# T037 (guard): faces keep their operand's shader: the hole wall is the blue
# cylinder's, the outer surface the red sphere's (FR-016).
add_csg_metric_test(NAME PerOperandShader_hero_raytrace
    RENDERS
        examples/rib/tests/csg-hero-two-shaders-raytrace.rib:csg-hero-two-shaders-raytrace.tif
    METRIC
        "--region-chroma csg-hero-two-shaders-raytrace.tif --include annulus:400,250,45.6,61.7 --min-share b=0.4 --max-share r=0.3"
        "--region-chroma csg-hero-two-shaders-raytrace.tif --include annulus:400,250,62,122 --min-share r=0.45 --max-share b=0.15")

add_csg_metric_test(NAME PerOperandShader_hero_reyes
    RENDERS
        examples/rib/tests/csg-hero-two-shaders-reyes.rib:csg-hero-two-shaders-reyes.tif
    METRIC
        "--region-chroma csg-hero-two-shaders-reyes.tif --include annulus:400,250,45.6,61.7 --min-share b=0.4 --max-share r=0.3"
        "--region-chroma csg-hero-two-shaders-reyes.tif --include annulus:400,250,62,122 --min-share r=0.45 --max-share b=0.15")

# T038: free-form and mesh operands. The rational NURBS sphere represents a sphere
# exactly, so its seam must sit within 1 px of the exact circle (red on master); the
# holes, REYES-vs-raytrace edges and untouched areas are guards.
add_csg_metric_test(NAME Seam_freeform_nurbs
    RENDERS
        examples/rib/tests/csg-nurbs-rational-sphere-union-raytrace.rib:csg-nurbs-rational-sphere-union-raytrace.tif
        examples/rib/tests/csg-nurbs-rational-sphere-union-reyes.rib:csg-nurbs-rational-sphere-union-reyes.tif
        examples/rib/tests/csg-nurbs-rational-sphere-alone-raytrace.rib:csg-nurbs-rational-sphere-alone-raytrace.tif
    METRIC
        "--enclosed-holes csg-nurbs-rational-sphere-union-raytrace.tif"
        "--enclosed-holes csg-nurbs-rational-sphere-union-reyes.tif"
        "--edge-compare csg-nurbs-rational-sphere-union-reyes.tif csg-nurbs-rational-sphere-union-raytrace.tif --tolerance 1"
        "--region-compare csg-nurbs-rational-sphere-union-raytrace.tif csg-nurbs-rational-sphere-alone-raytrace.tif --margin 0 --include mask:${CMAKE_SOURCE_DIR}/examples/rib/tests/masks/csg-nurbs-rational-untouched.png"
        "--projected-curve csg-nurbs-rational-sphere-union-raytrace.tif --camera 40 400 400 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0.391154,0.000000,-0.304231,0.789352,0.000000,-0.613941,0.494411 --facing 0,0,0 --facing 0.45,0.0,-0.35 --tolerance 1"
        "--projected-curve csg-nurbs-rational-sphere-union-reyes.tif --camera 40 400 400 0.866025 -0.211309 -0.453154 0.000000 0.000000 0.906308 -0.422618 0.000000 0.500000 0.365998 0.784886 0.000000 0.000000 0.000000 5.000000 1.000000 --circle 0.391154,0.000000,-0.304231,0.789352,0.000000,-0.613941,0.494411 --facing 0,0,0 --facing 0.45,0.0,-0.35 --tolerance 1")

add_csg_metric_test(NAME Seam_freeform_subdiv
    RENDERS
        examples/rib/tests/csg-subdivision-sphere-union-raytrace.rib:csg-subdivision-sphere-union-raytrace.tif
        examples/rib/tests/csg-subdivision-sphere-union-reyes.rib:csg-subdivision-sphere-union-reyes.tif
        examples/rib/tests/csg-subdivision-sphere-alone-raytrace.rib:csg-subdivision-sphere-alone-raytrace.tif
    METRIC
        "--enclosed-holes csg-subdivision-sphere-union-raytrace.tif"
        "--enclosed-holes csg-subdivision-sphere-union-reyes.tif"
        "--edge-compare csg-subdivision-sphere-union-reyes.tif csg-subdivision-sphere-union-raytrace.tif --tolerance 1"
        "--region-compare csg-subdivision-sphere-union-raytrace.tif csg-subdivision-sphere-alone-raytrace.tif --margin 0 --include mask:${CMAKE_SOURCE_DIR}/examples/rib/tests/masks/csg-subdivision-untouched.png")

add_csg_metric_test(NAME Seam_polymesh_box
    RENDERS
        examples/rib/tests/csg-polymesh-box-difference-raytrace.rib:csg-polymesh-box-difference-raytrace.tif
        examples/rib/tests/csg-polymesh-box-difference-reyes.rib:csg-polymesh-box-difference-reyes.tif
    METRIC
        "--enclosed-holes csg-polymesh-box-difference-raytrace.tif"
        "--enclosed-holes csg-polymesh-box-difference-reyes.tif"
        "--edge-compare csg-polymesh-box-difference-reyes.tif csg-polymesh-box-difference-raytrace.tif --tolerance 1")

# T038 closedness (FR-021): the closed NURBS sphere draws no warning (guard); an open
# sheet is an empty operand with exactly one warning per frame, however many instances.
add_csg_metric_test(NAME Closedness_nurbs_closed
    RENDERS
        examples/rib/tests/csg-nurbs-rational-sphere-union-raytrace.rib:csg-nurbs-rational-sphere-union-raytrace.tif
    LOG_FAIL
        "operand is not closed")

add_csg_metric_test(NAME Closedness_nurbs_open
    RENDERS
        examples/rib/tests/csg-nurbs-sphere-union-raytrace.rib:csg-nurbs-sphere-union-raytrace.tif
        examples/rib/tests/csg-nurbs-sheet-expected-raytrace.rib:csg-nurbs-sheet-expected-raytrace.tif
    METRIC
        "--region-compare csg-nurbs-sphere-union-raytrace.tif csg-nurbs-sheet-expected-raytrace.tif --include frame"
    LOG_PASS
        "operand is not closed"
    LOG_FAIL
        "operand is not closed.*operand is not closed")

add_csg_metric_test(NAME Closedness_nurbs_instanced
    RENDERS
        examples/rib/tests/csg-nurbs-sheet-instanced-raytrace.rib:csg-nurbs-sheet-instanced-raytrace.tif
    LOG_PASS
        "operand is not closed"
    LOG_FAIL
        "operand is not closed.*operand is not closed")

add_csg_metric_test(NAME Closedness_polymesh_open
    RENDERS
        examples/rib/tests/csg-polymesh-open-raytrace.rib:csg-polymesh-open-raytrace.tif
    LOG_PASS
        "operand is not closed"
    LOG_FAIL
        "operand is not closed.*operand is not closed")

# T039: displaced leaf: membership follows the undisplaced shape, so the alpha seams
# stay within 1 px plus the projected displacement (4.7 px) of the analytic radii.
add_csg_metric_test(NAME Seam_hero_displaced_raytrace
    RENDERS
        examples/rib/tests/csg-hero-displaced-raytrace.rib:csg-hero-displaced-raytrace.tif
    METRIC
        "--enclosed-holes csg-hero-displaced-raytrace.tif --exclude disc:400,250,45.6"
        "--annuli csg-hero-displaced-raytrace.tif --center 400,250 --clear disc:400,250,40.9 --seam 45.6 --seam 122.7 --tolerance 5.7")

# T040: seam splits happen at a REYES seam and never for a single-operand solid; a
# solid defined outside the world block and instanced inside still prints its counters.
add_csg_metric_test(NAME SeamSplitCounter
    RENDERS
        examples/rib/tests/csg-hero-stats-800-reyes.rib:csg-hero-stats-800-reyes.tif
        examples/rib/tests/csg-hero-single-operand-stats-800-reyes.rib:csg-hero-single-operand-stats-800-reyes.tif
        examples/rib/tests/csg-hero-instanced-outside-world-reyes.rib:csg-hero-instanced-outside-world-reyes.tif
    STATS
        csg-hero-stats-800-reyes "CSG seam splits:" ">" 0
        csg-hero-single-operand-stats-800-reyes "CSG seam splits:" "==" 0
        csg-hero-instanced-outside-world-reyes "CSG instances resolved:" ">" 0)

# T041 (guard): each ObjectInstance of a solid renders whole, with no gaps.
add_csg_metric_test(NAME Instance_seams
    RENDERS
        examples/rib/tests/csg-object-instance-reuse-raytrace.rib:csg-object-instance-reuse-raytrace.tif
    METRIC
        "--annuli csg-object-instance-reuse-raytrace.tif --center 0,0 --solid disc:184.6,110.0,22.9"
        "--annuli csg-object-instance-reuse-raytrace.tif --center 0,0 --solid disc:300.0,110.0,21.8"
        "--annuli csg-object-instance-reuse-raytrace.tif --center 0,0 --solid disc:392.5,110.0,18.7"
        "--enclosed-holes csg-object-instance-reuse-raytrace.tif")

# T042: an open quadric operand is closed by implied caps that render with its
# shader (FR-021): each visible cap region is the cylinder's blue.
add_csg_metric_test(NAME Caps_raytrace
    RENDERS
        examples/rib/tests/csg-open-quadric-caps-raytrace.rib:csg-open-quadric-caps-raytrace.tif
    METRIC
        "--enclosed-holes csg-open-quadric-caps-raytrace.tif"
        "--region-chroma csg-open-quadric-caps-raytrace.tif --include disc:267.7,139.2,24.9 --min-share b=0.5"
        "--region-chroma csg-open-quadric-caps-raytrace.tif --include disc:300.0,225.0,24.5 --min-share b=0.5")

add_csg_metric_test(NAME Caps_reyes
    RENDERS
        examples/rib/tests/csg-open-quadric-caps-reyes.rib:csg-open-quadric-caps-reyes.tif
    METRIC
        "--enclosed-holes csg-open-quadric-caps-reyes.tif"
        "--region-chroma csg-open-quadric-caps-reyes.tif --include disc:267.7,139.2,24.9 --min-share b=0.5"
        "--region-chroma csg-open-quadric-caps-reyes.tif --include disc:300.0,225.0,24.5 --min-share b=0.5")

add_csg_metric_test(NAME Caps_zbuffer
    RENDERS
        examples/rib/tests/csg-open-quadric-caps-zbuffer.rib:csg-open-quadric-caps-zbuffer.tif
    METRIC
        "--enclosed-holes csg-open-quadric-caps-zbuffer.tif"
        "--region-chroma csg-open-quadric-caps-zbuffer.tif --include disc:267.7,139.2,24.9 --min-share b=0.5"
        "--region-chroma csg-open-quadric-caps-zbuffer.tif --include disc:300.0,225.0,24.5 --min-share b=0.5")

# ---------------------------------------------------------------------------
# Spec 021 Phase 4 (US2): the same solid looks the same in every visibility
# method (FR-013, FR-015, SC-004, SC-008).
#
# T058: cross-hider parity at the default threshold (VISUAL_THRESHOLD, see
# parity-thresholds.md). Three-hider scenes pair raytrace with REYES and with
# Z-buffer; two-hider scenes pair raytrace with REYES. blobby-csg-difference keeps
# its existing reyes<->raytrace and reyes<->zbuffer pairs (spec 015) below.
add_parity_test(csg-sphere-cube-union-raytrace-reyes
    examples/rib/tests/csg-sphere-cube-union-raytrace.rib  csg-sphere-cube-union-raytrace.tif
    examples/rib/tests/csg-sphere-cube-union-reyes.rib  csg-sphere-cube-union-reyes.tif)
add_parity_test(csg-sphere-cube-union-raytrace-zbuffer
    examples/rib/tests/csg-sphere-cube-union-raytrace.rib  csg-sphere-cube-union-raytrace.tif
    examples/rib/tests/csg-sphere-cube-union-zbuffer.rib  csg-sphere-cube-union-zbuffer.tif)
add_parity_test(csg-sphere-cube-difference-raytrace-reyes
    examples/rib/tests/csg-sphere-cube-difference-raytrace.rib  csg-sphere-cube-difference-raytrace.tif
    examples/rib/tests/csg-sphere-cube-difference-reyes.rib  csg-sphere-cube-difference-reyes.tif)
add_parity_test(csg-sphere-cube-difference-raytrace-zbuffer
    examples/rib/tests/csg-sphere-cube-difference-raytrace.rib  csg-sphere-cube-difference-raytrace.tif
    examples/rib/tests/csg-sphere-cube-difference-zbuffer.rib  csg-sphere-cube-difference-zbuffer.tif)
add_parity_test(csg-sphere-cube-intersection-raytrace-reyes
    examples/rib/tests/csg-sphere-cube-intersection-raytrace.rib  csg-sphere-cube-intersection-raytrace.tif
    examples/rib/tests/csg-sphere-cube-intersection-reyes.rib  csg-sphere-cube-intersection-reyes.tif)
add_parity_test(csg-sphere-cube-intersection-raytrace-zbuffer
    examples/rib/tests/csg-sphere-cube-intersection-raytrace.rib  csg-sphere-cube-intersection-raytrace.tif
    examples/rib/tests/csg-sphere-cube-intersection-zbuffer.rib  csg-sphere-cube-intersection-zbuffer.tif)
add_parity_test(csg-sphere-cube-difference-800-raytrace-reyes
    examples/rib/tests/csg-sphere-cube-difference-raytrace-800.rib  csg-sphere-cube-difference-raytrace-800.tif
    examples/rib/tests/csg-sphere-cube-difference-reyes-800.rib  csg-sphere-cube-difference-reyes-800.tif)
add_parity_test(csg-sphere-cube-difference-800-raytrace-zbuffer
    examples/rib/tests/csg-sphere-cube-difference-raytrace-800.rib  csg-sphere-cube-difference-raytrace-800.tif
    examples/rib/tests/csg-sphere-cube-difference-zbuffer-800.rib  csg-sphere-cube-difference-zbuffer-800.tif)
add_parity_test(csg-hero-800-raytrace-reyes
    examples/rib/tests/csg-hero-raytrace-800.rib  csg-hero-raytrace-800.tif
    examples/rib/tests/csg-hero-reyes-800.rib  csg-hero-reyes-800.tif)
add_parity_test(csg-hero-800-raytrace-zbuffer
    examples/rib/tests/csg-hero-raytrace-800.rib  csg-hero-raytrace-800.tif
    examples/rib/tests/csg-hero-zbuffer-800.rib  csg-hero-zbuffer-800.tif)
add_parity_test(csg-sphere-cube-difference-1600-raytrace-reyes
    examples/rib/tests/csg-sphere-cube-difference-raytrace-1600.rib  csg-sphere-cube-difference-raytrace-1600.tif
    examples/rib/tests/csg-sphere-cube-difference-reyes-1600.rib  csg-sphere-cube-difference-reyes-1600.tif)
add_parity_test(csg-sphere-cube-difference-1600-raytrace-zbuffer
    examples/rib/tests/csg-sphere-cube-difference-raytrace-1600.rib  csg-sphere-cube-difference-raytrace-1600.tif
    examples/rib/tests/csg-sphere-cube-difference-zbuffer-1600.rib  csg-sphere-cube-difference-zbuffer-1600.tif)
add_parity_test(csg-hero-1600-raytrace-reyes
    examples/rib/tests/csg-hero-raytrace-1600.rib  csg-hero-raytrace-1600.tif
    examples/rib/tests/csg-hero-reyes-1600.rib  csg-hero-reyes-1600.tif)
add_parity_test(csg-hero-1600-raytrace-zbuffer
    examples/rib/tests/csg-hero-raytrace-1600.rib  csg-hero-raytrace-1600.tif
    examples/rib/tests/csg-hero-zbuffer-1600.rib  csg-hero-zbuffer-1600.tif)
add_parity_test(csg-coincident-union-raytrace-reyes
    examples/rib/tests/csg-coincident-union-raytrace.rib  csg-coincident-union-raytrace.tif
    examples/rib/tests/csg-coincident-union-reyes.rib  csg-coincident-union-reyes.tif)
add_parity_test(csg-coincident-union-raytrace-zbuffer
    examples/rib/tests/csg-coincident-union-raytrace.rib  csg-coincident-union-raytrace.tif
    examples/rib/tests/csg-coincident-union-zbuffer.rib  csg-coincident-union-zbuffer.tif)
add_parity_test(csg-coincident-difference-raytrace-reyes
    examples/rib/tests/csg-coincident-difference-raytrace.rib  csg-coincident-difference-raytrace.tif
    examples/rib/tests/csg-coincident-difference-reyes.rib  csg-coincident-difference-reyes.tif)
add_parity_test(csg-coincident-difference-raytrace-zbuffer
    examples/rib/tests/csg-coincident-difference-raytrace.rib  csg-coincident-difference-raytrace.tif
    examples/rib/tests/csg-coincident-difference-zbuffer.rib  csg-coincident-difference-zbuffer.tif)
add_parity_test(csg-open-quadric-caps-raytrace-reyes
    examples/rib/tests/csg-open-quadric-caps-raytrace.rib  csg-open-quadric-caps-raytrace.tif
    examples/rib/tests/csg-open-quadric-caps-reyes.rib  csg-open-quadric-caps-reyes.tif)
add_parity_test(csg-open-quadric-caps-raytrace-zbuffer
    examples/rib/tests/csg-open-quadric-caps-raytrace.rib  csg-open-quadric-caps-raytrace.tif
    examples/rib/tests/csg-open-quadric-caps-zbuffer.rib  csg-open-quadric-caps-zbuffer.tif)
add_parity_test(csg-hero-two-shaders-raytrace-reyes
    examples/rib/tests/csg-hero-two-shaders-raytrace.rib  csg-hero-two-shaders-raytrace.tif
    examples/rib/tests/csg-hero-two-shaders-reyes.rib  csg-hero-two-shaders-reyes.tif)
add_parity_test(csg-hero-displaced-raytrace-reyes
    examples/rib/tests/csg-hero-displaced-raytrace.rib  csg-hero-displaced-raytrace.tif
    examples/rib/tests/csg-hero-displaced-reyes.rib  csg-hero-displaced-reyes.tif)
add_parity_test(csg-hero-translucent-raytrace-reyes
    examples/rib/tests/csg-hero-translucent-raytrace.rib  csg-hero-translucent-raytrace.tif
    examples/rib/tests/csg-hero-translucent-reyes.rib  csg-hero-translucent-reyes.tif)
add_parity_test(csg-secondary-rays-raytrace-reyes
    examples/rib/tests/csg-secondary-rays-raytrace.rib  csg-secondary-rays-raytrace.tif
    examples/rib/tests/csg-secondary-rays-reyes.rib  csg-secondary-rays-reyes.tif)
add_parity_test(csg-polymesh-box-difference-raytrace-reyes
    examples/rib/tests/csg-polymesh-box-difference-raytrace.rib  csg-polymesh-box-difference-raytrace.tif
    examples/rib/tests/csg-polymesh-box-difference-reyes.rib  csg-polymesh-box-difference-reyes.tif)
add_parity_test(csg-nurbs-rational-sphere-union-raytrace-reyes
    examples/rib/tests/csg-nurbs-rational-sphere-union-raytrace.rib  csg-nurbs-rational-sphere-union-raytrace.tif
    examples/rib/tests/csg-nurbs-rational-sphere-union-reyes.rib  csg-nurbs-rational-sphere-union-reyes.tif)
add_parity_test(csg-subdivision-sphere-union-raytrace-reyes
    examples/rib/tests/csg-subdivision-sphere-union-raytrace.rib  csg-subdivision-sphere-union-raytrace.tif
    examples/rib/tests/csg-subdivision-sphere-union-reyes.rib  csg-subdivision-sphere-union-reyes.tif)

# T058: no see-through gaps in the translucent and displaced heroes in either
# hider. The through-hole (the far rim disc, r = 45.6 px) is a real opening; the
# translucent sphere's own alpha is 0.5, so only pixels below 0.45 count.
add_csg_metric_test(NAME EnclosedHoles_hero_translucent_raytrace
    RENDERS
        examples/rib/tests/csg-hero-translucent-raytrace.rib:csg-hero-translucent-raytrace.tif
    METRIC
        "--enclosed-holes csg-hero-translucent-raytrace.tif --opaque 0.45 --exclude disc:400,250,45.6"
    LABELS "csg;visual;parity")

add_csg_metric_test(NAME EnclosedHoles_hero_translucent_reyes
    RENDERS
        examples/rib/tests/csg-hero-translucent-reyes.rib:csg-hero-translucent-reyes.tif
    METRIC
        "--enclosed-holes csg-hero-translucent-reyes.tif --opaque 0.45 --exclude disc:400,250,45.6"
    LABELS "csg;visual;parity")

add_csg_metric_test(NAME EnclosedHoles_hero_displaced_raytrace
    RENDERS
        examples/rib/tests/csg-hero-displaced-raytrace.rib:csg-hero-displaced-raytrace.tif
    METRIC
        "--enclosed-holes csg-hero-displaced-raytrace.tif --exclude disc:400,250,45.6"
    LABELS "csg;visual;parity")

add_csg_metric_test(NAME EnclosedHoles_hero_displaced_reyes
    RENDERS
        examples/rib/tests/csg-hero-displaced-reyes.rib:csg-hero-displaced-reyes.tif
    METRIC
        "--enclosed-holes csg-hero-displaced-reyes.tif --exclude disc:400,250,45.6"
    LABELS "csg;visual;parity")

# T059: secondary rays respect the solid (FR-013). Alpha cannot tell lit, shadowed
# and reflected pixels apart, so these compare luminance between the regions
# recorded in the scene header: light passes through the hole into the shadow,
# the shadow body is dark, and the reflected hole shows the shadow, not sphere.
add_csg_metric_test(NAME SecondaryRays_raytrace
    RENDERS
        examples/rib/tests/csg-secondary-rays-raytrace.rib:csg-secondary-rays-raytrace.tif
    METRIC
        "--luminance-ratio csg-secondary-rays-raytrace.tif --numerator disc:400,250,30.7 --denominator annulus:400,250,137.7,182.7 --min 0.8"
        "--luminance-ratio csg-secondary-rays-raytrace.tif --numerator annulus:400,250,36.7,42.6 --denominator annulus:400,250,137.7,182.7 --max 0.5"
        "--luminance-ratio csg-secondary-rays-raytrace.tif --numerator annulus:400,250,36.7,42.6 --denominator annulus:400,250,65.7,118.7 --max 0.3"
    LABELS "csg;visual;parity")

add_csg_metric_test(NAME SecondaryRays_reyes
    RENDERS
        examples/rib/tests/csg-secondary-rays-reyes.rib:csg-secondary-rays-reyes.tif
    METRIC
        "--luminance-ratio csg-secondary-rays-reyes.tif --numerator disc:400,250,30.7 --denominator annulus:400,250,137.7,182.7 --min 0.8"
        "--luminance-ratio csg-secondary-rays-reyes.tif --numerator annulus:400,250,36.7,42.6 --denominator annulus:400,250,137.7,182.7 --max 0.5"
        "--luminance-ratio csg-secondary-rays-reyes.tif --numerator annulus:400,250,36.7,42.6 --denominator annulus:400,250,65.7,118.7 --max 0.3"
    LABELS "csg;visual;parity")

# T060: outside the seams the solid is the untouched sphere (SC-008): compare the
# hero with a plain Sphere everywhere beyond the near seam ring (r = 61.7 px)
# plus a 2 px margin.
add_csg_metric_test(NAME UntouchedRegion_hero
    RENDERS
        examples/rib/tests/csg-hero-raytrace-800.rib:csg-hero-raytrace-800.tif
        examples/rib/tests/csg-hero-plain-sphere-raytrace.rib:csg-hero-plain-sphere-raytrace.tif
    METRIC
        "--region-compare csg-hero-raytrace-800.tif csg-hero-plain-sphere-raytrace.tif --exclude disc:400,250,64"
    LABELS "csg;visual;parity")

# ---------------------------------------------------------------------------
# Spec 021 Phase 5 (US3): everything solids could already do keeps working.
#
# T064: procedural operands render exactly like their inline twins (SC-010).
# The scenes reference their archives by relative path, so the archives are
# copied into the scratch directory.
add_csg_metric_test(NAME Procedural_sphere
    RENDERS
        examples/rib/tests/csg-procedural-operand-raytrace.rib:csg-procedural-operand-raytrace.tif
        examples/rib/tests/csg-procedural-operand-inline-raytrace.rib:csg-procedural-operand-inline-raytrace.tif
    COPY examples/rib/tests/archives
    METRIC
        "--region-compare csg-procedural-operand-raytrace.tif csg-procedural-operand-inline-raytrace.tif --include frame")

add_csg_metric_test(NAME Procedural_open_cylinder
    RENDERS
        examples/rib/tests/csg-procedural-open-cylinder-raytrace.rib:csg-procedural-open-cylinder-raytrace.tif
        examples/rib/tests/csg-procedural-open-cylinder-inline-raytrace.rib:csg-procedural-open-cylinder-inline-raytrace.tif
    COPY examples/rib/tests/archives
    METRIC
        "--region-compare csg-procedural-open-cylinder-raytrace.tif csg-procedural-open-cylinder-inline-raytrace.tif --include frame")

# T065: the retired tessellation tolerance is accepted, has no effect, and prints
# exactly one notice per frame however often it appears (FR-023).
add_csg_metric_test(NAME ToleranceInert
    RENDERS
        examples/rib/tests/csg-tolerance-inert-raytrace.rib:csg-tolerance-inert-raytrace.tif
        examples/rib/tests/csg-hero-raytrace-800.rib:csg-hero-raytrace-800.tif
    METRIC
        "--region-compare csg-tolerance-inert-raytrace.tif csg-hero-raytrace-800.tif --include frame"
    LOG_PASS "The \"solid\" \"tessellationtolerance\" attribute no longer has any effect"
    LOG_FAIL "tessellationtolerance\" attribute no longer has any effect.*tessellationtolerance\" attribute no longer has any effect")

# ---------------------------------------------------------------------------
# Spec 021 Phase 6 (US4): solids only cost work where they are actually seen
# (FR-001 to FR-004, SC-006). The CSG counters print whenever a frame holds a
# solid, zeros included.
#
# T071: a solid behind the camera (its sphere a procedural) is never resolved,
# classified, split or expanded.
add_csg_metric_test(NAME OffscreenStats_raytrace
    RENDERS
        examples/rib/tests/csg-offscreen-stats-raytrace.rib:csg-offscreen-stats-raytrace.tif
    COPY examples/rib/tests/archives
    STATS
        csg-offscreen-stats-raytrace "CSG instances resolved:" "==" 0
        csg-offscreen-stats-raytrace "CSG classifications:" "==" 0
        csg-offscreen-stats-raytrace "CSG seam splits:" "==" 0
        csg-offscreen-stats-raytrace "CSG procedural expansions:" "==" 0)

add_csg_metric_test(NAME OffscreenStats_reyes
    RENDERS
        examples/rib/tests/csg-offscreen-stats-reyes.rib:csg-offscreen-stats-reyes.tif
    COPY examples/rib/tests/archives
    STATS
        csg-offscreen-stats-reyes "CSG instances resolved:" "==" 0
        csg-offscreen-stats-reyes "CSG classifications:" "==" 0
        csg-offscreen-stats-reyes "CSG seam splits:" "==" 0
        csg-offscreen-stats-reyes "CSG procedural expansions:" "==" 0)

# T072: rendering only the left half of the hero's frame (CropWindow) splits at
# most three quarters as many seam patches as the whole frame (US4 scenario 2).
add_csg_metric_test(NAME PartialVisibilityStats
    RENDERS
        examples/rib/tests/csg-hero-partial-stats-reyes.rib:csg-hero-partial-stats-reyes.tif
        examples/rib/tests/csg-hero-stats-800-reyes.rib:csg-hero-stats-800-reyes.tif
    STATS
        csg-hero-partial-stats-reyes "CSG seam splits:" "<=" 0.75*csg-hero-stats-800-reyes)

# T073: refinement follows the view: twice the resolution splits more seam patches
# (FR-003).
add_csg_metric_test(NAME ResolutionScaling
    RENDERS
        examples/rib/tests/csg-hero-stats-1600-reyes.rib:csg-hero-stats-1600-reyes.tif
        examples/rib/tests/csg-hero-stats-800-reyes.rib:csg-hero-stats-800-reyes.tif
    STATS
        csg-hero-stats-1600-reyes "CSG seam splits:" ">" csg-hero-stats-800-reyes)

# T074: a solid under 4x4 pixels stays cheap: at most 16 seam splits.
add_csg_metric_test(NAME TinySolidStats
    RENDERS
        examples/rib/tests/csg-tiny-solid-stats-reyes.rib:csg-tiny-solid-stats-reyes.tif
    STATS
        csg-tiny-solid-stats-reyes "CSG seam splits:" "<=" 16)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces (spec 015-blobby-implicit-surfaces)
# ---------------------------------------------------------------------------

# T013: parse smoke test. Asserts only that both RIB forms of the Blobby
# statement -- with and without the strings array -- plus the fidelity
# attribute and the opcode-order option reach the renderer without a
# diagnostic (FR-001, FR-002, FR-003). Registered as a plain orender run
# rather than through add_not_required_test: that macro's "not-required"
# label is selected by neither `ctest -L visual` nor `-L parity`, so the
# test would never run in a normal suite.
add_test(NAME Visual_blobby-parse-smoke
    COMMAND $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/blobby-parse-smoke.rib
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/blobby-parse-smoke)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/blobby-parse-smoke)
set_tests_properties(Visual_blobby-parse-smoke PROPERTIES
    TIMEOUT     360
    LABELS      "blobby;regression"
    ENVIRONMENT "${VISUAL_ENV}"
    DEPENDS     orender)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US1 (T039/T040)
#
# Each scene is registered three times with add_visual_test, once per camera
# hider, and twice with add_parity_test. Both kinds are needed and they
# assert different things: the visual tests prove each hider still matches
# its own frozen image, while only the parity tests prove the hiders agree
# with *each other*, which is what SC-004 asks for. Spec 013's CSG scenes
# used the visual half alone, so the parity half is new here.
#
# The references are frozen from a surface whose correctness was established
# analytically first, not by eye: tests/unit/blobby/test_polygonize_analytic
# asserts that a lone field resolves to exactly the sphere
# sqrt(1 - T^(1/3)) predicts, that two coincident fields give the
# analytically larger one, and that the normals match the analytic surface
# normal. A frozen image proves repeatability; those tests are what prove
# the thing being repeated is right (SC-003).
# ---------------------------------------------------------------------------
# Two unit-sphere fields 2.4 apart -- beyond each other's support, so
# they cannot blend at any threshold (US1 scenario 1).
add_visual_test(blobby-blend-far-reyes
    examples/rib/tests/blobby-blend-far-reyes.rib
    blobby-blend-far-reyes.tif
    blobby-blend-far-reyes.tif)

add_visual_test(blobby-blend-far-raytrace
    examples/rib/tests/blobby-blend-far-raytrace.rib
    blobby-blend-far-raytrace.tif
    blobby-blend-far-raytrace.tif)

add_visual_test(blobby-blend-far-zbuffer
    examples/rib/tests/blobby-blend-far-zbuffer.rib
    blobby-blend-far-zbuffer.tif
    blobby-blend-far-zbuffer.tif)

add_parity_test(blobby-blend-far-reyes-raytrace
    examples/rib/tests/blobby-blend-far-reyes.rib     blobby-blend-far-reyes.tif
    examples/rib/tests/blobby-blend-far-raytrace.rib  blobby-blend-far-raytrace.tif)

add_parity_test(blobby-blend-far-reyes-zbuffer
    examples/rib/tests/blobby-blend-far-reyes.rib     blobby-blend-far-reyes.tif
    examples/rib/tests/blobby-blend-far-zbuffer.rib   blobby-blend-far-zbuffer.tif)

# The same pair at 1.2, where the summed field at the midpoint is 0.524,
# just over the threshold: joined through a narrow waist (US1 scenario 2).
add_visual_test(blobby-blend-influencing-reyes
    examples/rib/tests/blobby-blend-influencing-reyes.rib
    blobby-blend-influencing-reyes.tif
    blobby-blend-influencing-reyes.tif)

add_visual_test(blobby-blend-influencing-raytrace
    examples/rib/tests/blobby-blend-influencing-raytrace.rib
    blobby-blend-influencing-raytrace.tif
    blobby-blend-influencing-raytrace.tif)

add_visual_test(blobby-blend-influencing-zbuffer
    examples/rib/tests/blobby-blend-influencing-zbuffer.rib
    blobby-blend-influencing-zbuffer.tif
    blobby-blend-influencing-zbuffer.tif)

add_parity_test(blobby-blend-influencing-reyes-raytrace
    examples/rib/tests/blobby-blend-influencing-reyes.rib     blobby-blend-influencing-reyes.tif
    examples/rib/tests/blobby-blend-influencing-raytrace.rib  blobby-blend-influencing-raytrace.tif)

add_parity_test(blobby-blend-influencing-reyes-zbuffer
    examples/rib/tests/blobby-blend-influencing-reyes.rib     blobby-blend-influencing-reyes.tif
    examples/rib/tests/blobby-blend-influencing-zbuffer.rib   blobby-blend-influencing-zbuffer.tif)

# The same pair at 0.8: a wide waist and one smooth shape, no crease
# (US1 scenario 2).
add_visual_test(blobby-blend-merged-reyes
    examples/rib/tests/blobby-blend-merged-reyes.rib
    blobby-blend-merged-reyes.tif
    blobby-blend-merged-reyes.tif)

add_visual_test(blobby-blend-merged-raytrace
    examples/rib/tests/blobby-blend-merged-raytrace.rib
    blobby-blend-merged-raytrace.tif
    blobby-blend-merged-raytrace.tif)

add_visual_test(blobby-blend-merged-zbuffer
    examples/rib/tests/blobby-blend-merged-zbuffer.rib
    blobby-blend-merged-zbuffer.tif
    blobby-blend-merged-zbuffer.tif)

add_parity_test(blobby-blend-merged-reyes-raytrace
    examples/rib/tests/blobby-blend-merged-reyes.rib     blobby-blend-merged-reyes.tif
    examples/rib/tests/blobby-blend-merged-raytrace.rib  blobby-blend-merged-raytrace.tif)

add_parity_test(blobby-blend-merged-reyes-zbuffer
    examples/rib/tests/blobby-blend-merged-reyes.rib     blobby-blend-merged-reyes.tif
    examples/rib/tests/blobby-blend-merged-zbuffer.rib   blobby-blend-merged-zbuffer.tif)

# Identical geometry to blobby-blend-merged but combined by maximum --
# the contrast AppNote #31's blend.rib draws. The two spheres touch and
# crease rather than swelling into one another (US1 scenario 3).
add_visual_test(blobby-max-union-reyes
    examples/rib/tests/blobby-max-union-reyes.rib
    blobby-max-union-reyes.tif
    blobby-max-union-reyes.tif)

add_visual_test(blobby-max-union-raytrace
    examples/rib/tests/blobby-max-union-raytrace.rib
    blobby-max-union-raytrace.tif
    blobby-max-union-raytrace.tif)

add_visual_test(blobby-max-union-zbuffer
    examples/rib/tests/blobby-max-union-zbuffer.rib
    blobby-max-union-zbuffer.tif
    blobby-max-union-zbuffer.tif)

add_parity_test(blobby-max-union-reyes-raytrace
    examples/rib/tests/blobby-max-union-reyes.rib     blobby-max-union-reyes.tif
    examples/rib/tests/blobby-max-union-raytrace.rib  blobby-max-union-raytrace.tif)

add_parity_test(blobby-max-union-reyes-zbuffer
    examples/rib/tests/blobby-max-union-reyes.rib     blobby-max-union-reyes.tif
    examples/rib/tests/blobby-max-union-zbuffer.rib   blobby-max-union-zbuffer.tif)

# A blobby entirely outside the frustum: built and handed to addObject()
# like any other primitive, then discarded by the renderer's ordinary
# bounding-box culling (US1 scenario 5, FR-028).
#
# Visual registrations only, deliberately. Its reference is an empty frame,
# so a parity test between two empty frames would pass whatever happened to
# blobby rendering -- coverage that looks like coverage while asserting
# nothing. The visual tests do assert something: that the scene renders
# without a diagnostic and puts no geometry on screen.
add_visual_test(blobby-offscreen-reyes
    examples/rib/tests/blobby-offscreen-reyes.rib
    blobby-offscreen-reyes.tif
    blobby-offscreen-reyes.tif)

add_visual_test(blobby-offscreen-raytrace
    examples/rib/tests/blobby-offscreen-raytrace.rib
    blobby-offscreen-raytrace.tif
    blobby-offscreen-raytrace.tif)

add_visual_test(blobby-offscreen-zbuffer
    examples/rib/tests/blobby-offscreen-zbuffer.rib
    blobby-offscreen-zbuffer.tif
    blobby-offscreen-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US2 -- the full operation set (T047/T048)
# ---------------------------------------------------------------------------
# AppNote #31's hand model as the note itself declares it: five
# overlapping groups of fields, each summed, combined by one maximum.
# Adjacent fingers do not web together, yet each blends into the palm
# (US2 scenario 1). The declaration keeps the note's own nleaf of 21
# against 22 emitted fields, so this is also permanent coverage for
# FR-017: it renders with a diagnostic rather than failing.
add_visual_test(blobby-hand-selective-reyes
    examples/rib/tests/blobby-hand-selective-reyes.rib
    blobby-hand-selective-reyes.tif
    blobby-hand-selective-reyes.tif)

add_visual_test(blobby-hand-selective-raytrace
    examples/rib/tests/blobby-hand-selective-raytrace.rib
    blobby-hand-selective-raytrace.tif
    blobby-hand-selective-raytrace.tif)

add_visual_test(blobby-hand-selective-zbuffer
    examples/rib/tests/blobby-hand-selective-zbuffer.rib
    blobby-hand-selective-zbuffer.tif
    blobby-hand-selective-zbuffer.tif)

add_parity_test(blobby-hand-selective-reyes-raytrace
    examples/rib/tests/blobby-hand-selective-reyes.rib     blobby-hand-selective-reyes.tif
    examples/rib/tests/blobby-hand-selective-raytrace.rib  blobby-hand-selective-raytrace.tif)

add_parity_test(blobby-hand-selective-reyes-zbuffer
    examples/rib/tests/blobby-hand-selective-reyes.rib     blobby-hand-selective-reyes.tif
    examples/rib/tests/blobby-hand-selective-zbuffer.rib   blobby-hand-selective-zbuffer.tif)

# The same 22 fields all added together: everything merges and the hand
# becomes a mitten. Half of what makes the selective version worth
# doing.
add_visual_test(blobby-hand-summed-reyes
    examples/rib/tests/blobby-hand-summed-reyes.rib
    blobby-hand-summed-reyes.tif
    blobby-hand-summed-reyes.tif)

add_visual_test(blobby-hand-summed-raytrace
    examples/rib/tests/blobby-hand-summed-raytrace.rib
    blobby-hand-summed-raytrace.tif
    blobby-hand-summed-raytrace.tif)

add_visual_test(blobby-hand-summed-zbuffer
    examples/rib/tests/blobby-hand-summed-zbuffer.rib
    blobby-hand-summed-zbuffer.tif
    blobby-hand-summed-zbuffer.tif)

add_parity_test(blobby-hand-summed-reyes-raytrace
    examples/rib/tests/blobby-hand-summed-reyes.rib     blobby-hand-summed-reyes.tif
    examples/rib/tests/blobby-hand-summed-raytrace.rib  blobby-hand-summed-raytrace.tif)

add_parity_test(blobby-hand-summed-reyes-zbuffer
    examples/rib/tests/blobby-hand-summed-reyes.rib     blobby-hand-summed-reyes.tif
    examples/rib/tests/blobby-hand-summed-zbuffer.rib   blobby-hand-summed-zbuffer.tif)

# The same 22 fields under a single maximum: nothing blends at all and
# the hand is 22 separate creased lumps. The other half.
add_visual_test(blobby-hand-maxed-reyes
    examples/rib/tests/blobby-hand-maxed-reyes.rib
    blobby-hand-maxed-reyes.tif
    blobby-hand-maxed-reyes.tif)

add_visual_test(blobby-hand-maxed-raytrace
    examples/rib/tests/blobby-hand-maxed-raytrace.rib
    blobby-hand-maxed-raytrace.tif
    blobby-hand-maxed-raytrace.tif)

add_visual_test(blobby-hand-maxed-zbuffer
    examples/rib/tests/blobby-hand-maxed-zbuffer.rib
    blobby-hand-maxed-zbuffer.tif
    blobby-hand-maxed-zbuffer.tif)

add_parity_test(blobby-hand-maxed-reyes-raytrace
    examples/rib/tests/blobby-hand-maxed-reyes.rib     blobby-hand-maxed-reyes.tif
    examples/rib/tests/blobby-hand-maxed-raytrace.rib  blobby-hand-maxed-raytrace.tif)

add_parity_test(blobby-hand-maxed-reyes-zbuffer
    examples/rib/tests/blobby-hand-maxed-reyes.rib     blobby-hand-maxed-reyes.tif
    examples/rib/tests/blobby-hand-maxed-zbuffer.rib   blobby-hand-maxed-zbuffer.tif)

# AppNote #31's figures.31/dent.rib. Two ellipsoid fields combined four
# ways: maximum gives a bump and a spike, opcode 4 gives a crater and a
# bored-through tunnel (US2 scenario 2). This scene is the evidence
# that opcode 4 is subtract in the shipping renderer -- the note's own
# table calls it divide, and division produces nothing like these
# shapes -- and it was also what exposed the single-direction seed
# search: the bored sphere's field is below the threshold along the
# whole of the rod's own axis, so the primitive used to vanish.
add_visual_test(blobby-dent-reyes
    examples/rib/tests/blobby-dent-reyes.rib
    blobby-dent-reyes.tif
    blobby-dent-reyes.tif)

add_visual_test(blobby-dent-raytrace
    examples/rib/tests/blobby-dent-raytrace.rib
    blobby-dent-raytrace.tif
    blobby-dent-raytrace.tif)

add_visual_test(blobby-dent-zbuffer
    examples/rib/tests/blobby-dent-zbuffer.rib
    blobby-dent-zbuffer.tif
    blobby-dent-zbuffer.tif)

add_parity_test(blobby-dent-reyes-raytrace
    examples/rib/tests/blobby-dent-reyes.rib     blobby-dent-reyes.tif
    examples/rib/tests/blobby-dent-raytrace.rib  blobby-dent-raytrace.tif)

add_parity_test(blobby-dent-reyes-zbuffer
    examples/rib/tests/blobby-dent-reyes.rib     blobby-dent-reyes.tif
    examples/rib/tests/blobby-dent-zbuffer.rib   blobby-dent-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US3 -- segment fields (T054/T055)
# ---------------------------------------------------------------------------
# A ten-segment tube along a curved path, the segments sharing endpoints
# and combined by add, exactly as AppNote #31's 480-segment spiral does.
# The joints must be invisible: opcode 1002 is the convolution of the
# segment with the spherical bump, so abutting segments sum to the field
# of the single longer path. A distance-to-segment bump would double the
# field at every joint and this scene would render as a string of beads
# (US3 scenario 2).
add_visual_test(blobby-tube-reyes
    examples/rib/tests/blobby-tube-reyes.rib
    blobby-tube-reyes.tif
    blobby-tube-reyes.tif)

add_visual_test(blobby-tube-raytrace
    examples/rib/tests/blobby-tube-raytrace.rib
    blobby-tube-raytrace.tif
    blobby-tube-raytrace.tif)

add_visual_test(blobby-tube-zbuffer
    examples/rib/tests/blobby-tube-zbuffer.rib
    blobby-tube-zbuffer.tif
    blobby-tube-zbuffer.tif)

add_parity_test(blobby-tube-reyes-raytrace
    examples/rib/tests/blobby-tube-reyes.rib     blobby-tube-reyes.tif
    examples/rib/tests/blobby-tube-raytrace.rib  blobby-tube-raytrace.tif)

add_parity_test(blobby-tube-reyes-zbuffer
    examples/rib/tests/blobby-tube-reyes.rib     blobby-tube-reyes.tif
    examples/rib/tests/blobby-tube-zbuffer.rib   blobby-tube-zbuffer.tif)

# One blobby mixing a segment, two ellipsoids and a constant. The constant
# has no position and contributes nothing to the field extent, yet it
# lifts the whole field and thickens the surface -- which is why the
# extent rule for it had to be decided in one place (US3 scenario 4).
add_visual_test(blobby-mixed-fields-reyes
    examples/rib/tests/blobby-mixed-fields-reyes.rib
    blobby-mixed-fields-reyes.tif
    blobby-mixed-fields-reyes.tif)

add_visual_test(blobby-mixed-fields-raytrace
    examples/rib/tests/blobby-mixed-fields-raytrace.rib
    blobby-mixed-fields-raytrace.tif
    blobby-mixed-fields-raytrace.tif)

add_visual_test(blobby-mixed-fields-zbuffer
    examples/rib/tests/blobby-mixed-fields-zbuffer.rib
    blobby-mixed-fields-zbuffer.tif
    blobby-mixed-fields-zbuffer.tif)

add_parity_test(blobby-mixed-fields-reyes-raytrace
    examples/rib/tests/blobby-mixed-fields-reyes.rib     blobby-mixed-fields-reyes.tif
    examples/rib/tests/blobby-mixed-fields-raytrace.rib  blobby-mixed-fields-raytrace.tif)

add_parity_test(blobby-mixed-fields-reyes-zbuffer
    examples/rib/tests/blobby-mixed-fields-reyes.rib     blobby-mixed-fields-reyes.tif
    examples/rib/tests/blobby-mixed-fields-zbuffer.rib   blobby-mixed-fields-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US4 -- per-blob shading values (T062/T063)
# ---------------------------------------------------------------------------
# AppNote #31's coloured octahedron, verbatim: six unit-sphere fields at
# +-0.89 on each axis, summed, each carrying its own Cs. One connected
# surface with the colours blending across every join. This is also one
# of the two published constraints that calibrate the surface threshold,
# so the scene is the visual counterpart of that derivation (FR-015).
add_visual_test(blobby-coloured-octahedron-reyes
    examples/rib/tests/blobby-coloured-octahedron-reyes.rib
    blobby-coloured-octahedron-reyes.tif
    blobby-coloured-octahedron-reyes.tif)

add_visual_test(blobby-coloured-octahedron-raytrace
    examples/rib/tests/blobby-coloured-octahedron-raytrace.rib
    blobby-coloured-octahedron-raytrace.tif
    blobby-coloured-octahedron-raytrace.tif)

add_visual_test(blobby-coloured-octahedron-zbuffer
    examples/rib/tests/blobby-coloured-octahedron-zbuffer.rib
    blobby-coloured-octahedron-zbuffer.tif
    blobby-coloured-octahedron-zbuffer.tif)

add_parity_test(blobby-coloured-octahedron-reyes-raytrace
    examples/rib/tests/blobby-coloured-octahedron-reyes.rib     blobby-coloured-octahedron-reyes.tif
    examples/rib/tests/blobby-coloured-octahedron-raytrace.rib  blobby-coloured-octahedron-raytrace.tif)

add_parity_test(blobby-coloured-octahedron-reyes-zbuffer
    examples/rib/tests/blobby-coloured-octahedron-reyes.rib     blobby-coloured-octahedron-reyes.tif
    examples/rib/tests/blobby-coloured-octahedron-zbuffer.rib   blobby-coloured-octahedron-zbuffer.tif)

# The same six coloured fields at +-1.4, beyond each other's support: six
# separate flat-coloured surfaces. The control that shows the blending in
# the scene above is real rather than smooth shading (US4 scenario 2).
add_visual_test(blobby-coloured-octahedron-apart-reyes
    examples/rib/tests/blobby-coloured-octahedron-apart-reyes.rib
    blobby-coloured-octahedron-apart-reyes.tif
    blobby-coloured-octahedron-apart-reyes.tif)

add_visual_test(blobby-coloured-octahedron-apart-raytrace
    examples/rib/tests/blobby-coloured-octahedron-apart-raytrace.rib
    blobby-coloured-octahedron-apart-raytrace.tif
    blobby-coloured-octahedron-apart-raytrace.tif)

add_visual_test(blobby-coloured-octahedron-apart-zbuffer
    examples/rib/tests/blobby-coloured-octahedron-apart-zbuffer.rib
    blobby-coloured-octahedron-apart-zbuffer.tif
    blobby-coloured-octahedron-apart-zbuffer.tif)

add_parity_test(blobby-coloured-octahedron-apart-reyes-raytrace
    examples/rib/tests/blobby-coloured-octahedron-apart-reyes.rib     blobby-coloured-octahedron-apart-reyes.tif
    examples/rib/tests/blobby-coloured-octahedron-apart-raytrace.rib  blobby-coloured-octahedron-apart-raytrace.tif)

add_parity_test(blobby-coloured-octahedron-apart-reyes-zbuffer
    examples/rib/tests/blobby-coloured-octahedron-apart-reyes.rib     blobby-coloured-octahedron-apart-reyes.tif
    examples/rib/tests/blobby-coloured-octahedron-apart-zbuffer.rib   blobby-coloured-octahedron-apart-zbuffer.tif)

# A blue blob with a red one subtracted from it. The subtrahend carves the
# surface but contributes no colour, so the crater walls stay blue and
# not one lit pixel in the frame is red-dominant. A flat field-strength
# average over all leaves would tint them (US4 scenario 5, FR-019).
add_visual_test(blobby-carved-colour-reyes
    examples/rib/tests/blobby-carved-colour-reyes.rib
    blobby-carved-colour-reyes.tif
    blobby-carved-colour-reyes.tif)

add_visual_test(blobby-carved-colour-raytrace
    examples/rib/tests/blobby-carved-colour-raytrace.rib
    blobby-carved-colour-raytrace.tif
    blobby-carved-colour-raytrace.tif)

add_visual_test(blobby-carved-colour-zbuffer
    examples/rib/tests/blobby-carved-colour-zbuffer.rib
    blobby-carved-colour-zbuffer.tif
    blobby-carved-colour-zbuffer.tif)

add_parity_test(blobby-carved-colour-reyes-raytrace
    examples/rib/tests/blobby-carved-colour-reyes.rib     blobby-carved-colour-reyes.tif
    examples/rib/tests/blobby-carved-colour-raytrace.rib  blobby-carved-colour-raytrace.tif)

add_parity_test(blobby-carved-colour-reyes-zbuffer
    examples/rib/tests/blobby-carved-colour-reyes.rib     blobby-carved-colour-reyes.tif
    examples/rib/tests/blobby-carved-colour-zbuffer.rib   blobby-carved-colour-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US5 -- per-blob reference space (T071/T072)
# ---------------------------------------------------------------------------
# Three blobs in a straight chain under a solid stripe pattern read in a
# per-blob reference space (`vertex mpoint Pref`, tests/shaders/probes/blobbyref.sl).
# Each blob's reference matrix places it at its rest position in a space
# the three share.
add_visual_test(blobby-solid-texture-straight-reyes
    examples/rib/tests/blobby-solid-texture-straight-reyes.rib
    blobby-solid-texture-straight-reyes.tif
    blobby-solid-texture-straight-reyes.tif)

add_visual_test(blobby-solid-texture-straight-raytrace
    examples/rib/tests/blobby-solid-texture-straight-raytrace.rib
    blobby-solid-texture-straight-raytrace.tif
    blobby-solid-texture-straight-raytrace.tif)

add_visual_test(blobby-solid-texture-straight-zbuffer
    examples/rib/tests/blobby-solid-texture-straight-zbuffer.rib
    blobby-solid-texture-straight-zbuffer.tif
    blobby-solid-texture-straight-zbuffer.tif)

add_parity_test(blobby-solid-texture-straight-reyes-raytrace
    examples/rib/tests/blobby-solid-texture-straight-reyes.rib     blobby-solid-texture-straight-reyes.tif
    examples/rib/tests/blobby-solid-texture-straight-raytrace.rib  blobby-solid-texture-straight-raytrace.tif)

add_parity_test(blobby-solid-texture-straight-reyes-zbuffer
    examples/rib/tests/blobby-solid-texture-straight-reyes.rib     blobby-solid-texture-straight-reyes.tif
    examples/rib/tests/blobby-solid-texture-straight-zbuffer.rib   blobby-solid-texture-straight-zbuffer.tif)

# The same three blobs with the middle one displaced and the *same*
# reference matrices. The stripes ride the chain as it bends, because an
# mpoint carries each surface point back through its own blob's inverse
# before mapping it into the shared space. A shader-space or
# object-space pattern would stay put and let the surface slide through
# it -- the failure this pair is here to catch (US5, FR-020).
add_visual_test(blobby-solid-texture-bent-reyes
    examples/rib/tests/blobby-solid-texture-bent-reyes.rib
    blobby-solid-texture-bent-reyes.tif
    blobby-solid-texture-bent-reyes.tif)

add_visual_test(blobby-solid-texture-bent-raytrace
    examples/rib/tests/blobby-solid-texture-bent-raytrace.rib
    blobby-solid-texture-bent-raytrace.tif
    blobby-solid-texture-bent-raytrace.tif)

add_visual_test(blobby-solid-texture-bent-zbuffer
    examples/rib/tests/blobby-solid-texture-bent-zbuffer.rib
    blobby-solid-texture-bent-zbuffer.tif
    blobby-solid-texture-bent-zbuffer.tif)

add_parity_test(blobby-solid-texture-bent-reyes-raytrace
    examples/rib/tests/blobby-solid-texture-bent-reyes.rib     blobby-solid-texture-bent-reyes.tif
    examples/rib/tests/blobby-solid-texture-bent-raytrace.rib  blobby-solid-texture-bent-raytrace.tif)

add_parity_test(blobby-solid-texture-bent-reyes-zbuffer
    examples/rib/tests/blobby-solid-texture-bent-reyes.rib     blobby-solid-texture-bent-reyes.tif
    examples/rib/tests/blobby-solid-texture-bent-zbuffer.rib   blobby-solid-texture-bent-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US6 -- the fidelity control (T076/T077)
# ---------------------------------------------------------------------------
# One blobby at typical framing with no tolerance set: the cell size comes
# from the primitive's own extent and its smallest field. FR-025's
# promise, and SC-006's first half.
add_visual_test(blobby-tolerance-default-reyes
    examples/rib/tests/blobby-tolerance-default-reyes.rib
    blobby-tolerance-default-reyes.tif
    blobby-tolerance-default-reyes.tif)

add_visual_test(blobby-tolerance-default-raytrace
    examples/rib/tests/blobby-tolerance-default-raytrace.rib
    blobby-tolerance-default-raytrace.tif
    blobby-tolerance-default-raytrace.tif)

add_visual_test(blobby-tolerance-default-zbuffer
    examples/rib/tests/blobby-tolerance-default-zbuffer.rib
    blobby-tolerance-default-zbuffer.tif
    blobby-tolerance-default-zbuffer.tif)

add_parity_test(blobby-tolerance-default-reyes-raytrace
    examples/rib/tests/blobby-tolerance-default-reyes.rib     blobby-tolerance-default-reyes.tif
    examples/rib/tests/blobby-tolerance-default-raytrace.rib  blobby-tolerance-default-raytrace.tif)

add_parity_test(blobby-tolerance-default-reyes-zbuffer
    examples/rib/tests/blobby-tolerance-default-reyes.rib     blobby-tolerance-default-reyes.tif
    examples/rib/tests/blobby-tolerance-default-zbuffer.rib   blobby-tolerance-default-zbuffer.tif)

# The same blobby as a full-frame close-up with the tolerance tightened.
# SC-006's second half. Deliberately not paired against the same close-up
# at the default: the default turns out good enough at that framing that
# the two images differ by 36 pixels out of 22,000, below what the 8x8
# block-averaged comparison can see, so such a pair would read as
# coverage while asserting nothing. The measurable improvement is
# asserted in test_tolerance.cpp against the analytic sphere, and shown
# in an image by the scene below.
add_visual_test(blobby-tolerance-tight-reyes
    examples/rib/tests/blobby-tolerance-tight-reyes.rib
    blobby-tolerance-tight-reyes.tif
    blobby-tolerance-tight-reyes.tif)

add_visual_test(blobby-tolerance-tight-raytrace
    examples/rib/tests/blobby-tolerance-tight-raytrace.rib
    blobby-tolerance-tight-raytrace.tif
    blobby-tolerance-tight-raytrace.tif)

add_visual_test(blobby-tolerance-tight-zbuffer
    examples/rib/tests/blobby-tolerance-tight-zbuffer.rib
    blobby-tolerance-tight-zbuffer.tif
    blobby-tolerance-tight-zbuffer.tif)

add_parity_test(blobby-tolerance-tight-reyes-raytrace
    examples/rib/tests/blobby-tolerance-tight-reyes.rib     blobby-tolerance-tight-reyes.tif
    examples/rib/tests/blobby-tolerance-tight-raytrace.rib  blobby-tolerance-tight-raytrace.tif)

add_parity_test(blobby-tolerance-tight-reyes-zbuffer
    examples/rib/tests/blobby-tolerance-tight-reyes.rib     blobby-tolerance-tight-reyes.tif
    examples/rib/tests/blobby-tolerance-tight-zbuffer.rib   blobby-tolerance-tight-zbuffer.tif)

# Three identical blobbies under a scene-level tolerance of 0.5, the
# middle one tightened to 0.05 inside its own attribute scope and the
# third after the AttributeEnd. Measured on the render, the outer two
# deviate from a circle by 2.1% and 1.8% of their radius against the
# middle one's 1.1%, and are visibly polygonal where it is round. A
# tolerance that leaked out of its scope would make the third smooth
# too (US6 scenario 3).
add_visual_test(blobby-tolerance-inherited-reyes
    examples/rib/tests/blobby-tolerance-inherited-reyes.rib
    blobby-tolerance-inherited-reyes.tif
    blobby-tolerance-inherited-reyes.tif)

add_visual_test(blobby-tolerance-inherited-raytrace
    examples/rib/tests/blobby-tolerance-inherited-raytrace.rib
    blobby-tolerance-inherited-raytrace.tif
    blobby-tolerance-inherited-raytrace.tif)

add_visual_test(blobby-tolerance-inherited-zbuffer
    examples/rib/tests/blobby-tolerance-inherited-zbuffer.rib
    blobby-tolerance-inherited-zbuffer.tif
    blobby-tolerance-inherited-zbuffer.tif)

add_parity_test(blobby-tolerance-inherited-reyes-raytrace
    examples/rib/tests/blobby-tolerance-inherited-reyes.rib     blobby-tolerance-inherited-reyes.tif
    examples/rib/tests/blobby-tolerance-inherited-raytrace.rib  blobby-tolerance-inherited-raytrace.tif)

add_parity_test(blobby-tolerance-inherited-reyes-zbuffer
    examples/rib/tests/blobby-tolerance-inherited-reyes.rib     blobby-tolerance-inherited-reyes.tif
    examples/rib/tests/blobby-tolerance-inherited-zbuffer.rib   blobby-tolerance-inherited-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US7 -- the repelling ground plane (T085/T086)
# ---------------------------------------------------------------------------
# One blob at three heights above an irregular ground, each carrying the
# same repelling ground plane. Low down the barrier term carves the
# underside away and the blob flattens against the ridge; higher up the
# field has faded out at the cut-off height and the blob is a sphere
# again. The visible ground is the same surface blobby-ground.z was
# rendered from, so the repulsion can be read against what it repels
# from (US7 scenarios 1 and 2).
add_visual_test(blobby-repeller-heights-reyes
    examples/rib/tests/blobby-repeller-heights-reyes.rib
    blobby-repeller-heights-reyes.tif
    blobby-repeller-heights-reyes.tif)

add_visual_test(blobby-repeller-heights-raytrace
    examples/rib/tests/blobby-repeller-heights-raytrace.rib
    blobby-repeller-heights-raytrace.tif
    blobby-repeller-heights-raytrace.tif)

add_visual_test(blobby-repeller-heights-zbuffer
    examples/rib/tests/blobby-repeller-heights-zbuffer.rib
    blobby-repeller-heights-zbuffer.tif
    blobby-repeller-heights-zbuffer.tif)

add_parity_test(blobby-repeller-heights-reyes-raytrace
    examples/rib/tests/blobby-repeller-heights-reyes.rib     blobby-repeller-heights-reyes.tif
    examples/rib/tests/blobby-repeller-heights-raytrace.rib  blobby-repeller-heights-raytrace.tif)

add_parity_test(blobby-repeller-heights-reyes-zbuffer
    examples/rib/tests/blobby-repeller-heights-reyes.rib     blobby-repeller-heights-reyes.tif
    examples/rib/tests/blobby-repeller-heights-zbuffer.rib   blobby-repeller-heights-zbuffer.tif)

# Four blobs at one height, differing in one shaping parameter each: the
# reference profile, a lower cut-off A, a sharper barrier B, and a taller
# bulge D. Each is visibly a different shape, which is what US7 scenario
# 3 asks. The bulge in particular is what AppNote #31's corrupted bump()
# would have silently deleted -- its published guard is an assignment
# rather than a comparison, so the function would return zero always.
add_visual_test(blobby-repeller-shaping-reyes
    examples/rib/tests/blobby-repeller-shaping-reyes.rib
    blobby-repeller-shaping-reyes.tif
    blobby-repeller-shaping-reyes.tif)

add_visual_test(blobby-repeller-shaping-raytrace
    examples/rib/tests/blobby-repeller-shaping-raytrace.rib
    blobby-repeller-shaping-raytrace.tif
    blobby-repeller-shaping-raytrace.tif)

add_visual_test(blobby-repeller-shaping-zbuffer
    examples/rib/tests/blobby-repeller-shaping-zbuffer.rib
    blobby-repeller-shaping-zbuffer.tif
    blobby-repeller-shaping-zbuffer.tif)

add_parity_test(blobby-repeller-shaping-reyes-raytrace
    examples/rib/tests/blobby-repeller-shaping-reyes.rib     blobby-repeller-shaping-reyes.tif
    examples/rib/tests/blobby-repeller-shaping-raytrace.rib  blobby-repeller-shaping-raytrace.tif)

add_parity_test(blobby-repeller-shaping-reyes-zbuffer
    examples/rib/tests/blobby-repeller-shaping-reyes.rib     blobby-repeller-shaping-reyes.tif
    examples/rib/tests/blobby-repeller-shaping-zbuffer.rib   blobby-repeller-shaping-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, US8 -- motion blur (T093/T094)
# ---------------------------------------------------------------------------
# The unblurred control: a blobby and an ordinary sphere of the same
# rendered radius, side by side. It fixes what the pair looks like
# without motion, so the blur below is measured against something.
add_visual_test(blobby-motion-still-reyes
    examples/rib/tests/blobby-motion-still-reyes.rib
    blobby-motion-still-reyes.tif
    blobby-motion-still-reyes.tif)

add_visual_test(blobby-motion-still-raytrace
    examples/rib/tests/blobby-motion-still-raytrace.rib
    blobby-motion-still-raytrace.tif
    blobby-motion-still-raytrace.tif)

add_visual_test(blobby-motion-still-zbuffer
    examples/rib/tests/blobby-motion-still-zbuffer.rib
    blobby-motion-still-zbuffer.tif
    blobby-motion-still-zbuffer.tif)

add_parity_test(blobby-motion-still-reyes-raytrace
    examples/rib/tests/blobby-motion-still-reyes.rib     blobby-motion-still-reyes.tif
    examples/rib/tests/blobby-motion-still-raytrace.rib  blobby-motion-still-raytrace.tif)

add_parity_test(blobby-motion-still-reyes-zbuffer
    examples/rib/tests/blobby-motion-still-reyes.rib     blobby-motion-still-reyes.tif
    examples/rib/tests/blobby-motion-still-zbuffer.rib   blobby-motion-still-zbuffer.tif)

# The same pair under identical motion in one shutter. Measured on the
# render they blur alike: 3793 against 3784 covered pixels, the same row
# span, and the same width. That is SC-010, and it comes for free --
# the blobby reaches the hiders as a CPolygonMesh whose CPl carries two
# vertex samples, the representation every other primitive already blurs
# through, so no hider contains blobby-specific motion code.
#
# Parity is reyes-raytrace only for the two *moving* scenes. The z-buffer
# hider does no time sampling, so it renders both objects unblurred -- the
# ordinary sphere in the same frame just as much as the blobby, which is
# what shows this is the hider's own long-standing limitation rather than
# anything to do with blobbies. Every pre-existing motion parity pairing in
# this file is reyes-raytrace for the same reason; asserting reyes-zbuffer
# agreement here would be asserting something the renderer does not claim.
# The zbuffer *visual* registrations stay: the unblurred image is still
# worth freezing.
add_visual_test(blobby-motion-translate-reyes
    examples/rib/tests/blobby-motion-translate-reyes.rib
    blobby-motion-translate-reyes.tif
    blobby-motion-translate-reyes.tif)

add_visual_test(blobby-motion-translate-raytrace
    examples/rib/tests/blobby-motion-translate-raytrace.rib
    blobby-motion-translate-raytrace.tif
    blobby-motion-translate-raytrace.tif)

add_visual_test(blobby-motion-translate-zbuffer
    examples/rib/tests/blobby-motion-translate-zbuffer.rib
    blobby-motion-translate-zbuffer.tif
    blobby-motion-translate-zbuffer.tif)

add_parity_test(blobby-motion-translate-reyes-raytrace
    examples/rib/tests/blobby-motion-translate-reyes.rib     blobby-motion-translate-reyes.tif
    examples/rib/tests/blobby-motion-translate-raytrace.rib  blobby-motion-translate-raytrace.tif)

# A blobby whose *field parameters* change across the shutter -- the blob
# grows rather than moving, with no transform animated at all. Motion a
# transform-only path could not express: each vertex is advected onto the
# shutter-close level set along the gradient, so it ends up where that
# part of the surface actually went (US8 scenario 3, FR-026).
add_visual_test(blobby-motion-grow-reyes
    examples/rib/tests/blobby-motion-grow-reyes.rib
    blobby-motion-grow-reyes.tif
    blobby-motion-grow-reyes.tif)

add_visual_test(blobby-motion-grow-raytrace
    examples/rib/tests/blobby-motion-grow-raytrace.rib
    blobby-motion-grow-raytrace.tif
    blobby-motion-grow-raytrace.tif)

add_visual_test(blobby-motion-grow-zbuffer
    examples/rib/tests/blobby-motion-grow-zbuffer.rib
    blobby-motion-grow-zbuffer.tif
    blobby-motion-grow-zbuffer.tif)

add_parity_test(blobby-motion-grow-reyes-raytrace
    examples/rib/tests/blobby-motion-grow-reyes.rib     blobby-motion-grow-reyes.tif
    examples/rib/tests/blobby-motion-grow-raytrace.rib  blobby-motion-grow-raytrace.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, integration and scale (T095/T096)
# ---------------------------------------------------------------------------
# A blobby as a CSG operand. This needed no integration code at all --
# addObject() already chains into currentSolid->leafObjects when a solid
# block is open, and csgTessellateOperand already handles a CPolygonMesh
# leaf. What the scene really tests is that the extracted mesh is
# watertight, because BSP boolean resolution over a leaky mesh produces a
# subtly wrong solid rather than an error (FR-027, SC-008).
add_visual_test(blobby-csg-difference-reyes
    examples/rib/tests/blobby-csg-difference-reyes.rib
    blobby-csg-difference-reyes.tif
    blobby-csg-difference-reyes.tif)

add_visual_test(blobby-csg-difference-raytrace
    examples/rib/tests/blobby-csg-difference-raytrace.rib
    blobby-csg-difference-raytrace.tif
    blobby-csg-difference-raytrace.tif)

add_visual_test(blobby-csg-difference-zbuffer
    examples/rib/tests/blobby-csg-difference-zbuffer.rib
    blobby-csg-difference-zbuffer.tif
    blobby-csg-difference-zbuffer.tif)

add_parity_test(blobby-csg-difference-reyes-raytrace
    examples/rib/tests/blobby-csg-difference-reyes.rib     blobby-csg-difference-reyes.tif
    examples/rib/tests/blobby-csg-difference-raytrace.rib  blobby-csg-difference-raytrace.tif)

add_parity_test(blobby-csg-difference-reyes-zbuffer
    examples/rib/tests/blobby-csg-difference-reyes.rib     blobby-csg-difference-reyes.tif
    examples/rib/tests/blobby-csg-difference-zbuffer.rib   blobby-csg-difference-zbuffer.tif)

# One declaration inside ObjectBegin/ObjectEnd, instantiated twice at
# different transforms and scales. This is what blobbyCreate's retained
# CXform exists to make work: vertices stay in the primitive's own object
# space rather than being baked to world, so each instance resolves at its
# own transform with no special-casing (Edge Case 13).
add_visual_test(blobby-object-instance-reyes
    examples/rib/tests/blobby-object-instance-reyes.rib
    blobby-object-instance-reyes.tif
    blobby-object-instance-reyes.tif)

add_visual_test(blobby-object-instance-raytrace
    examples/rib/tests/blobby-object-instance-raytrace.rib
    blobby-object-instance-raytrace.tif
    blobby-object-instance-raytrace.tif)

add_visual_test(blobby-object-instance-zbuffer
    examples/rib/tests/blobby-object-instance-zbuffer.rib
    blobby-object-instance-zbuffer.tif
    blobby-object-instance-zbuffer.tif)

add_parity_test(blobby-object-instance-reyes-raytrace
    examples/rib/tests/blobby-object-instance-reyes.rib     blobby-object-instance-reyes.tif
    examples/rib/tests/blobby-object-instance-raytrace.rib  blobby-object-instance-raytrace.tif)

add_parity_test(blobby-object-instance-reyes-zbuffer
    examples/rib/tests/blobby-object-instance-reyes.rib     blobby-object-instance-reyes.tif
    examples/rib/tests/blobby-object-instance-zbuffer.rib   blobby-object-instance-zbuffer.tif)

# A 480-segment toroidal spiral, the scene SC-012 exists for. Rendered
# here the walk visits 2.77% of the cells a dense grid over the same
# extent would have had, while emitting 278,024 triangles from 480
# fields -- extraction cost tracking the surface rather than the volume,
# measured rather than asserted. The blobby statistics print that
# percentage, so a walk that had degenerated into sweeping shows up as a
# number climbing towards 100 rather than as an unexplained slow test.
add_visual_test(blobby-spiral-reyes
    examples/rib/tests/blobby-spiral-reyes.rib
    blobby-spiral-reyes.tif
    blobby-spiral-reyes.tif)

add_visual_test(blobby-spiral-raytrace
    examples/rib/tests/blobby-spiral-raytrace.rib
    blobby-spiral-raytrace.tif
    blobby-spiral-raytrace.tif)

add_visual_test(blobby-spiral-zbuffer
    examples/rib/tests/blobby-spiral-zbuffer.rib
    blobby-spiral-zbuffer.tif
    blobby-spiral-zbuffer.tif)

add_parity_test(blobby-spiral-reyes-raytrace
    examples/rib/tests/blobby-spiral-reyes.rib     blobby-spiral-reyes.tif
    examples/rib/tests/blobby-spiral-raytrace.rib  blobby-spiral-raytrace.tif)

add_parity_test(blobby-spiral-reyes-zbuffer
    examples/rib/tests/blobby-spiral-reyes.rib     blobby-spiral-reyes.tif
    examples/rib/tests/blobby-spiral-zbuffer.rib   blobby-spiral-zbuffer.tif)

# ---------------------------------------------------------------------------
# Blobby implicit surfaces, RIB round trip (T097)
#
# blobby-roundtrip-reyes.rib declares the same blended pair as
# blobby-blend-influencing-reyes.rib but routes it through
# ArchiveBegin/ArchiveEnd and back -- through the very RIB writer a
# distributed render uses to hand geometry to its servers -- so the two must
# render identically. Measured, they do: 5508 against 5507 lit pixels and a
# mean absolute difference of 0.19 out of 255.
#
# This is a parity pairing in the mechanical sense (two renders compared
# directly, no frozen reference) but not a cross-hider one: the round trip
# is a property of the writer, which sits upstream of every hider, so
# repeating it per hider would assert the same thing three times.
add_parity_test(blobby-roundtrip-vs-direct
    examples/rib/tests/blobby-blend-influencing-reyes.rib  blobby-blend-influencing-reyes.tif
    examples/rib/tests/blobby-roundtrip-reyes.rib          blobby-roundtrip-reyes.tif)

# --- spec 018 (multi-format texture source decoding): textured sphere, ---
# --- texture baked (via otexmake) from a PNG source (T014, US1) ---
add_parity_test(texture-png
    examples/rib/tests/parity/texture-png-reyes.rib
    texture-png-reyes.tif
    examples/rib/tests/parity/texture-png-raytrace.rib
    texture-png-raytrace.tif  20)

# --- spec 018 (multi-format texture source decoding): textured sphere, ---
# --- texture baked (via otexmake) from an OpenEXR source (T020, US2) ---
if(HAVE_OPENEXR)
    add_parity_test(texture-exr
        examples/rib/tests/parity/texture-exr-reyes.rib
        texture-exr-reyes.tif
        examples/rib/tests/parity/texture-exr-raytrace.rib
        texture-exr-raytrace.tif  20)
endif()

# --- spec 018 (multi-format texture source decoding): RGBE source (T026, US3) ---
# Was withheld at spec-018 time: RGBE (always exactly 3-channel RGB, unlike
# PNG's grayscale or OpenEXR's luminance escape hatch) unconditionally hit
# a pre-existing appendLayer()/TIFFTAG_PHOTOMETRIC gap (GitHub issue #18),
# which predated spec 018 entirely (confirmed via the plain TIFF reference
# texture from T006 too). Fixed separately, on fix/texmake-photometric-tag
# -- appendLayer() now sets TIFFTAG_PHOTOMETRIC (and TIFFTAG_EXTRASAMPLES
# for a trailing alpha channel) for its 8-bit and float branches, based on
# channel count. (Its 16-bit branch is deliberately left unchanged --
# readMadeTexture<unsigned short>() in texture.cpp has a pre-existing,
# unrelated heuristic that reads PHOTOMETRIC_RGB on a 16-bit texture as a
# signal to apply a 2x value scale, modeling a pixar-txmake half-range
# encoding this codebase's own 16-bit bakes don't use -- setting
# PHOTOMETRIC_RGB there would silently double-scale pixel values on read.
# 16-bit multi-channel bakes still warn until that's addressed separately.)
add_parity_test(texture-rgbe
    examples/rib/tests/parity/texture-rgbe-reyes.rib
    texture-rgbe-reyes.tif
    examples/rib/tests/parity/texture-rgbe-raytrace.rib
    texture-rgbe-raytrace.tif  20)

# --- spec 020 (runtime bake-on-load for non-TIFF sources): textured ---
# --- sphere referencing a raw PNG source DIRECTLY -- no otexmake bake ---
# --- step, no .tex intermediate at all (T011, US1). Validates ---
# --- CRenderer::textureLoad()'s new fallback (reached only on ---
# --- TIFFOpen() failure) end to end: CImageInput decode -> ---
# --- CSynthesizedTileSource -> render, identically across camera ---
# --- hiders. Manually verified (T010b) pixel-identical (MaxBlockAvgDiff
# --- 0.00) against the equivalent baked-texture render before being
# --- registered here.
add_parity_test(unbaked-png
    examples/rib/tests/parity/unbaked-png-reyes.rib
    unbaked-png-reyes.tif
    examples/rib/tests/parity/unbaked-png-raytrace.rib
    unbaked-png-raytrace.tif  20)

# --- spec 020: same as above, but the source is deliberately ---
# --- non-power-of-two (500x300) -- exercises FR-012's resize path ---
# --- (adjustSize<T>/filterScaleImage<T>, relocated to texmake.h by ---
# --- T006) end to end, closing analysis finding C1. Manually verified
# --- (T010b) pixel-identical against the equivalent baked render.
add_parity_test(unbaked-nonpot
    examples/rib/tests/parity/unbaked-nonpot-reyes.rib
    unbaked-nonpot-reyes.tif
    examples/rib/tests/parity/unbaked-nonpot-raytrace.rib
    unbaked-nonpot-raytrace.tif  20)

# --- spec 020: same as unbaked-png above, but an OpenEXR RGB float ---
# --- source (T011, US1) -- HAVE_OPENEXR-gated, same as texture-exr ---
# --- above. Manually verified (T010b) pixel-identical against the
# --- equivalent baked render.
if(HAVE_OPENEXR)
    add_parity_test(unbaked-exr
        examples/rib/tests/parity/unbaked-exr-reyes.rib
        unbaked-exr-reyes.tif
        examples/rib/tests/parity/unbaked-exr-raytrace.rib
        unbaked-exr-raytrace.tif  20)
endif()

# --- spec 020: same as unbaked-png above, but a Radiance HDR (RGBE) ---
# --- source (T011, US1). Manually verified (T010b) pixel-identical
# --- against the equivalent baked render.
add_parity_test(unbaked-rgbe
    examples/rib/tests/parity/unbaked-rgbe-reyes.rib
    unbaked-rgbe-reyes.tif
    examples/rib/tests/parity/unbaked-rgbe-raytrace.rib
    unbaked-rgbe-raytrace.tif  20)

# --- spec 019 (runtime tile-fetch abstraction): sphere/plane lit by a ---
# --- shadowspot light source through a baked shadow map (T008). No ---
# --- scene anywhere in this repo exercised shadow()/a baked shadow map ---
# --- before this spec -- confirmed by repo-wide grep during task ---
# --- planning -- so this closes a real, pre-existing coverage gap, not ---
# --- just spec 019's own byte-identical regression bar. Smoke-tested ---
# --- single-threaded (-t:1) against a shadowname="" render to confirm ---
# --- shadow() has a real, deterministic effect before registering. ---
add_parity_test(shadow
    examples/rib/tests/parity/shadow-reyes.rib
    shadow-reyes.tif
    examples/rib/tests/parity/shadow-raytrace.rib
    shadow-raytrace.tif  20)

# --- spec 019 (runtime tile-fetch abstraction): mirror-shaded sphere ---
# --- reflecting a baked lat-long/cylindrical environment map (T008). ---
# --- Same pre-existing coverage gap as the shadow pair above -- no ---
# --- scene exercised environment()/a baked environment map before this ---
# --- spec. "texname" is deliberately not mirror.sl's "raytrace" ---
# --- sentinel, which bypasses environment() lookups entirely. ---
# --- Smoke-tested single-threaded against a texname="raytrace" render ---
# --- to confirm the baked map has a real, deterministic effect. ---
add_parity_test(env
    examples/rib/tests/parity/env-reyes.rib
    env-reyes.tif
    examples/rib/tests/parity/env-raytrace.rib
    env-raytrace.tif  20)

# --- Raytraced torus (GitHub #22): no scene rendered a torus before, so ---
# --- CToroid::intersect() went untested -- and on master it renders ---
# --- nothing: its quartic is set up about the y axis (the torus's axis is ---
# --- z), and solveQuartic() loses its roots through an unparenthesized ---
# --- cbrt macro. The REYES scenes (CToroid::sample(), correct) are the ---
# --- reference; the parity pairs gate the raytrace intersector against ---
# --- them (and the raytrace references were rendered only once those ---
# --- pairs passed). torus-* adds a sphere in front of the torus (ray-interval ---
# --- check) and a torus behind the camera (t > 0 check); torus-partial-* ---
# --- covers phimin/phimax/thetamax and one-sided back-face culling. ---
add_visual_test(torus-reyes
    examples/rib/tests/torus-reyes.rib
    torus-reyes.tif
    torus-reyes.tif)

add_visual_test(torus-partial-reyes
    examples/rib/tests/torus-partial-reyes.rib
    torus-partial-reyes.tif
    torus-partial-reyes.tif)

add_visual_test(torus-raytrace
    examples/rib/tests/torus-raytrace.rib
    torus-raytrace.tif
    torus-raytrace.tif)

add_visual_test(torus-partial-raytrace
    examples/rib/tests/torus-partial-raytrace.rib
    torus-partial-raytrace.tif
    torus-partial-raytrace.tif)

add_parity_test(torus
    examples/rib/tests/torus-reyes.rib
    torus-reyes.tif
    examples/rib/tests/torus-raytrace.rib
    torus-raytrace.tif)

add_parity_test(torus-partial
    examples/rib/tests/torus-partial-reyes.rib
    torus-partial-reyes.tif
    examples/rib/tests/torus-partial-raytrace.rib
    torus-partial-raytrace.tif)

# ---------------------------------------------------------------------------
message(STATUS "  - Visual regression tests (${VISUAL_THRESHOLD}/255 threshold):")
message(STATUS "      189 scenes registered under label 'visual'")
message(STATUS "  - Cross-hider parity tests: 81 scene pairs registered under label 'parity'")
message(STATUS "  - Blobby RIB round-trip parity: 1 pairing (writer vs. direct declaration)")
message(STATUS "  - FR-011 manual-only perf comparisons: 6 scenes registered under label 'perf-manual' (never run by default/CI ctest)")
message(STATUS "  - Authored-but-not-required tests: 7 scenes registered under label 'not-required'")

# ---------------------------------------------------------------------------
# .slo (LLVM JIT) scenes in a build without the JIT.
#
# Registered either way, so the suite's total never quietly shrinks, but marked
# DISABLED when there is no JIT behind them -- ctest then reports them as
# skipped instead of passing them on the interpreter's output.  See the
# collection site in add_visual_test() above for why they would otherwise pass.
# ---------------------------------------------------------------------------
if(OPENRENDER_SLO_VISUAL_TESTS)
    list(LENGTH OPENRENDER_SLO_VISUAL_TESTS _n_slo_tests)
    if(OPENRENDER_HAVE_LLVM)
        message(STATUS "  - .slo (LLVM JIT) variants: ${_n_slo_tests} scenes enabled")
    else()
        set_tests_properties(${OPENRENDER_SLO_VISUAL_TESTS} PROPERTIES DISABLED TRUE)
        message(STATUS "  - .slo (LLVM JIT) variants: ${_n_slo_tests} scenes DISABLED (no LLVM JIT in this build)")
    endif()
    unset(_n_slo_tests)
endif()

# --- Spec 039, Phase 3: RSL option("sampling:sampler") / option("sampling:seed") ---
# A probe shader encodes the two query results in its colour (see
# tests/shaders/probes/sampling_option_probe.sl) and test_pixel_probe reads the centre pixel
# back exactly, under the interpreter (.rslo) and the LLVM JIT (.slo).
#   pmj02, seed -7:  R 1 (found, "pmj02"), G 1 (found), B (-7 + 1000) / 2000
#   no option:       R 0.5 (found, not "pmj02": the internal default), G 1, B 0.5
foreach(_format rslo slo)
    foreach(_case pmj02 default)
        if(_case STREQUAL "pmj02")
            set(_want "1" "1" "0.4965")
        else()
            set(_want "0.5" "1" "0.5")
        endif()
        set(_name sampling-option-${_case}-${_format})
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${_name})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME SamplingOption_RslQuery_${_case}_${_format}
            COMMAND test_pixel_probe $<TARGET_FILE:orender>
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_name}.rib
                ${_name}.tif 16 16 0.00001 ${_want}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(SamplingOption_RslQuery_${_case}_${_format} PROPERTIES
            TIMEOUT     120
            LABELS      "visual;regression;sampling"
            ENVIRONMENT "${VISUAL_ENV}"
            DEPENDS     orender)
        # an slo scene without the JIT would silently run the interpreter, a guaranteed pass: disabled then (GitHub #281)
        if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
            set_tests_properties(SamplingOption_RslQuery_${_case}_${_format} PROPERTIES DISABLED TRUE)
        endif()
    endforeach()
endforeach()

# --- Camera samples (spec 039, Phase 5, US3) --------------------------------------
# Written before the camera samples come from the sampler's slots.
#   CameraSamples_JitterZeroUnchanged_*: with "jitter" [0] the film, time and
#     importance positions do not depend on the sampler, so a render under sobol
#     must equal one under independent bit for bit. The scenes have no motion
#     blur and no depth of field. Each side renders the original scene with its
#     option line prepended (test_render_compare --prepend-a/--prepend-b). Until
#     Phase 9 side A was the Legacy default, which no longer exists.
#   CameraSamples_SobolEngaged_*: the control for the test above. With
#     "jitter" [1] the samples sit at the sampler's positions, so the sobol
#     render must differ from the independent one; a sobol option the hiders ignore
#     would pass the "unchanged" test for the wrong reason.
foreach(_hider reyes raytrace)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/camera-samples-${_hider})
    file(MAKE_DIRECTORY ${_scratch})
endforeach()
set(_camera_samples_cases
    JitterZeroUnchanged_reyes same
        color-determinism-opaque-reyes.rib color-determinism-opaque.tif
        color-determinism-opaque-reyes.rib color-determinism-opaque.tif
    JitterZeroUnchanged_raytrace same
        depth-analytic-min-raytrace.rib depth-analytic-min-raytrace.tif
        depth-analytic-min-raytrace.rib depth-analytic-min-raytrace.tif
    SobolEngaged_reyes differ
        sampling-camera-jitter1-reyes-independent.rib sampling-camera-jitter1-reyes-independent.tif
        sampling-camera-jitter1-reyes-sobol.rib sampling-camera-jitter1-reyes-sobol.tif
    SobolEngaged_raytrace differ
        sampling-camera-jitter1-raytrace-independent.rib sampling-camera-jitter1-raytrace-independent.tif
        sampling-camera-jitter1-raytrace-sobol.rib sampling-camera-jitter1-raytrace-sobol.tif)
list(LENGTH _camera_samples_cases _n)
math(EXPR _last "${_n} - 1")
foreach(_i RANGE 0 ${_last} 6)
    math(EXPR _i1 "${_i} + 1")
    math(EXPR _i2 "${_i} + 2")
    math(EXPR _i3 "${_i} + 3")
    math(EXPR _i4 "${_i} + 4")
    math(EXPR _i5 "${_i} + 5")
    list(GET _camera_samples_cases ${_i} _name)
    list(GET _camera_samples_cases ${_i1} _mode)
    list(GET _camera_samples_cases ${_i2} _ribA)
    list(GET _camera_samples_cases ${_i3} _tifA)
    list(GET _camera_samples_cases ${_i4} _ribB)
    list(GET _camera_samples_cases ${_i5} _tifB)
    string(REGEX REPLACE ".*_" "" _hider ${_name})
    set(_prepend "")
    if(_name MATCHES "^JitterZeroUnchanged_")
        set(_prepend "--prepend-a:Option \"sampling\" \"sampler\" [\"independent\"]" "--prepend-b:${DETERMINISM_SOBOL_LINE}")
    endif()
    add_test(NAME CameraSamples_${_name}
        COMMAND test_render_compare $<TARGET_FILE:orender> ${_mode}
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_ribA} ${_tifA}
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_ribB} ${_tifB} -t:1 ${_prepend}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/camera-samples-${_hider})
    set_tests_properties(CameraSamples_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;sampling"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()

# --- Consumers of the sampler: transport, shading draws, threads (spec 039, Phase 6) ---
# Written before the shading draws come from the sampler (tests first). The
# scenes under examples/rib/tests/sampling-*.rib.in are templates: the
# generated copies live in the build tree.
#
#   SamplingJitParity_<function>: tests/shaders/probes/sampling_jit_probe.sl fills Ci with
#     one stochastic value (random(), trace(), transmission(), visibility(),
#     occlusion(), indirectdiffuse() or gather()). The same scene under the
#     interpreter (.rslo) and the LLVM JIT (.slo), under sobol, must be
#     bit-identical (SC-008). Today each backend draws from the context's
#     stream in its own order, so they differ. visibility(P, Q) in its plain
#     form does not depend on the draws in this scene: that test is a guard.
#   SamplingJitDeterminism_<function>: the same scene rendered twice, bit-identical.
#     Today the shading draws come from a per-context stream that two worker
#     threads share out between them, so even a -t:1 render varies run to run;
#     that noise is also what makes the Parity tests above fail today.
#   SamplingJitEngaged_<function>: the control. The same rslo scene under sobol
#     with seed 0 and with seed 1 must differ once the draws come from the
#     sampler (today the seed does not reach the shading draws). A comparison
#     with legacy would pass for the wrong reason: under sobol the camera no
#     longer consumes the context's stream, so the shading draws already differ.
#   SamplingJitParity_RandomProbe_<format>: sampling_random_probe.sl, read back
#     exactly: Du() of a draw is 0, the draws at different call sites and loop
#     iterations are distinct, and every draw is in [0, 1).
#   Sampling_ShaderDrawIndependence_*: sampling_independence_probe.sl; adding
#     iterations to the first trace loop leaves the second loop and the
#     illuminance loop unchanged (US6-1).
#   Sampling_ThreadSweep_*: under sobol, -t:1 against -t:4, bit for bit. The
#     scenes are the originals with the option line prepended and without the
#     scene's numthreads pin (test_depth_determinism --prepend).
#   Sampling_ProbeIndependence: the midpoint probe's draw shifts no other value.
# The tests below share one scratch directory and several write the same TIFF names, so
# they hold a ctest resource lock and never run side by side (-j).
set(_phase6_dir ${CMAKE_BINARY_DIR}/tests/visual/sampling-phase6)
file(MAKE_DIRECTORY ${_phase6_dir})
set(_phase6_scenes ${CMAKE_SOURCE_DIR}/examples/rib/tests)

set(_jit_functions random_loop random_urandom random_vector trace_transmission visibility occlusion indirectdiffuse gather)
set(_channel 0)
foreach(_function IN LISTS _jit_functions)
    set(CHANNEL ${_channel})
    foreach(_variant rslo:0 slo:0 rslo:1)
        string(REPLACE ":" ";" _parts ${_variant})
        list(GET _parts 0 FORMAT)
        list(GET _parts 1 SEED)
        set(OUTPUT jit-${_function}-${FORMAT}-seed${SEED}.tif)
        configure_file(${_phase6_scenes}/sampling-jit-probe.rib.in
            ${_phase6_dir}/jit-${_function}-${FORMAT}-seed${SEED}.rib @ONLY)
    endforeach()
    add_test(NAME SamplingJitParity_${_function}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_phase6_dir}/jit-${_function}-rslo-seed0.rib jit-${_function}-rslo-seed0.tif
            ${_phase6_dir}/jit-${_function}-slo-seed0.rib jit-${_function}-slo-seed0.tif
        WORKING_DIRECTORY ${_phase6_dir})
    add_test(NAME SamplingJitDeterminism_${_function}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_phase6_dir}/jit-${_function}-rslo-seed0.rib jit-${_function}-rslo-seed0.tif
            ${_phase6_dir}/jit-${_function}-rslo-seed0.rib jit-${_function}-rslo-seed0.tif
        WORKING_DIRECTORY ${_phase6_dir})
    set(_tests SamplingJitParity_${_function} SamplingJitDeterminism_${_function})
    if(NOT _function STREQUAL "visibility")
        add_test(NAME SamplingJitEngaged_${_function}
            COMMAND test_render_compare $<TARGET_FILE:orender> differ
                ${_phase6_dir}/jit-${_function}-rslo-seed0.rib jit-${_function}-rslo-seed0.tif
                ${_phase6_dir}/jit-${_function}-rslo-seed1.rib jit-${_function}-rslo-seed1.tif
            WORKING_DIRECTORY ${_phase6_dir})
        list(APPEND _tests SamplingJitEngaged_${_function})
    endif()
    set_tests_properties(${_tests} PROPERTIES TIMEOUT 120 LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch
        ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    math(EXPR _channel "${_channel} + 1")
endforeach()

# sampling_random_probe.sl on a sphere, read back exactly. R: Du()/Dv() of a draw is 0, which holds for
# ray-hit shading only (the derivative-offset vertices mirror their real vertex); G: four draws are
# distinct; B: urandom draws distinct and every draw in [0, 1).
#   RandomProbe_<format>       the raytrace hider: all three channels
#   RandomProbeReyes_<format>  the reyes hider: G and B only (on a reyes grid Du() is a difference
#                              between neighbouring vertices, which draw independent values)
foreach(_format rslo slo)
    set(FORMAT ${_format})
    set(HIDER reyes)
    configure_file(${_phase6_scenes}/sampling-random-probe.rib.in ${_phase6_dir}/random-probe-reyes-${_format}.rib @ONLY)
    add_test(NAME SamplingJitParity_RandomProbeReyes_${_format}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${_phase6_dir}/random-probe-reyes-${_format}.rib
            sampling-random-probe-reyes-${_format}.tif 16 16 0 --channels=1,2 1 1
        WORKING_DIRECTORY ${_phase6_dir})
    set_tests_properties(SamplingJitParity_RandomProbeReyes_${_format} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    set(HIDER raytrace)
    configure_file(${_phase6_scenes}/sampling-random-probe.rib.in ${_phase6_dir}/random-probe-${_format}.rib @ONLY)
    add_test(NAME SamplingJitParity_RandomProbe_${_format}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${_phase6_dir}/random-probe-${_format}.rib
            sampling-random-probe-raytrace-${_format}.tif 16 16 0 0 1 1
        WORKING_DIRECTORY ${_phase6_dir})
    set_tests_properties(SamplingJitParity_RandomProbe_${_format} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    # an slo scene without the JIT would silently run the interpreter, a guaranteed pass: disabled then (GitHub #281)
    if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(SamplingJitParity_RandomProbeReyes_${_format} SamplingJitParity_RandomProbe_${_format} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

foreach(_n 2 3)
    set(N1 ${_n})
    configure_file(${_phase6_scenes}/sampling-independence.rib.in ${_phase6_dir}/independence-${_n}.rib @ONLY)
endforeach()
foreach(_case second_loop:1:same illuminance:2:same first_loop_changes:0:differ)
    string(REPLACE ":" ";" _parts ${_case})
    list(GET _parts 0 _name)
    list(GET _parts 1 _channels)
    list(GET _parts 2 _mode)
    add_test(NAME Sampling_ShaderDrawIndependence_${_name}
        COMMAND test_render_compare $<TARGET_FILE:orender> ${_mode}
            ${_phase6_dir}/independence-2.rib sampling-independence-2.tif
            ${_phase6_dir}/independence-3.rib sampling-independence-3.tif --channels=${_channels}
        WORKING_DIRECTORY ${_phase6_dir})
    set_tests_properties(Sampling_ShaderDrawIndependence_${_name} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

# Each runs the original scene with the sobol option and a float Quantize line prepended, and
# without the scene's numthreads pin (--prepend), so that -t:4 really runs on four threads.
set(_threadsweep_quadlight       ${CMAKE_SOURCE_DIR}/examples/rib/quadlight.rib quadlight.tif)
set(_threadsweep_sphere-random   ${_phase6_scenes}/sphere-random-reyes.rib sphere-random-reyes.tif)
set(_threadsweep_sphere-trace    ${_phase6_scenes}/sphere-trace-reyes.rib sphere-trace-reyes.tif)
set(_threadsweep_sphere-gather   ${_phase6_scenes}/sphere-gather-reyes.rib sphere-gather-reyes.tif)
foreach(_scene quadlight sphere-random sphere-trace sphere-gather)
    list(GET _threadsweep_${_scene} 0 _sweep_rib)
    list(GET _threadsweep_${_scene} 1 _sweep_tif)
    add_test(NAME Sampling_ThreadSweep_${_scene}
        COMMAND test_depth_determinism --configs "-t:1|-t:4" --outputs ${_sweep_tif}
            --prepend "${DETERMINISM_SOBOL_LINE}\nQuantize \"rgba\" 0 0 0 0"
            $<TARGET_FILE:orender> ${_sweep_rib}
        WORKING_DIRECTORY ${_phase6_dir})
    set_tests_properties(Sampling_ThreadSweep_${_scene} PROPERTIES TIMEOUT 300
        LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

add_test(NAME Sampling_ProbeIndependence
    COMMAND test_render_compare $<TARGET_FILE:orender> same
        ${_phase6_scenes}/sampling-probe-independence-mid.rib sampling-probe-independence-mid.tif
        ${_phase6_scenes}/sampling-probe-independence-min.rib sampling-probe-independence-min.tif -t:1
    WORKING_DIRECTORY ${_phase6_dir})
set_tests_properties(Sampling_ProbeIndependence PROPERTIES TIMEOUT 120
    LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)

# --- occlusion() takes its hemisphere directions from the sampler (spec 039, T076a) -------------
# Written before the change. occlusion() builds an nt x np grid of cells and draws only the point
# inside each cell from the backend, so every backend, Independent included, stratifies the
# hemisphere the same way, and the ray count (3, 3, 12, 80, 252 for samples 1, 4, 16, 64, 256) is
# not the number asked for.
#   OcclusionSampler_NetCount_<sampler>_<n>_<format>: examples/rib/tests/sampling-occlusion-cap.rib.in.
#     A disc over the shaded point blocks a quarter of the cosine-weighted hemisphere (the strip
#     u < 1/4 of the unit square). A (0,2) net of n points, n a power of 4, has exactly n/4 points
#     in the strip, so under sobol and pmj02 the centre pixel reads exactly 0.25 for n = 4, 16, 64
#     (and only if the ray count is n). Seed 1: with seed 0, 2, 4 or 5 one of these combinations
#     reads 0.25 today by coincidence. The same scene gives 1/3, 5/12 or 21/80 now.
#   OcclusionGolden_<case>: examples/rib/tests/sampling-occlusion-golden.rib.in against a golden
#     render made before the change, bit for bit (test_golden_compare). sobol_cache: with the
#     irradiance cache on (maxerror > 0) the grid stays, because the cache's gradients are
#     computed on it. (The legacy and legacy_cache cases pinned the Legacy sampler and were
#     retired with it in Phase 9.) The golden is bit-exact per platform: Linux reads its own,
#     golden/linux/ (rendered on Ubuntu 24.04 with GCC 13, spec 039 T141; provenance next to it),
#     since cross-platform renders differ by about one ulp (spec.md, Assumptions). No tolerance.
add_executable(test_golden_compare test_golden_compare.cpp)
target_link_libraries(test_golden_compare PRIVATE TIFF::TIFF)
target_compile_features(test_golden_compare PRIVATE cxx_std_20)

set(_occlusion_dir ${CMAKE_BINARY_DIR}/tests/visual/sampling-occlusion)
file(MAKE_DIRECTORY ${_occlusion_dir})
set(_occlusion_tests "")
foreach(_format rslo slo)
    foreach(_sampler sobol pmj02)
        foreach(_n 4 16 64)
            set(SAMPLER ${_sampler})
            set(FORMAT ${_format})
            set(SAMPLES ${_n})
            set(SEED 1)
            set(OUTPUT occlusion-cap-${_sampler}-${_n}-${_format}.tif)
            configure_file(${_phase6_scenes}/sampling-occlusion-cap.rib.in
                ${_occlusion_dir}/occlusion-cap-${_sampler}-${_n}-${_format}.rib @ONLY)
            add_test(NAME OcclusionSampler_NetCount_${_sampler}_${_n}_${_format}
                COMMAND test_pixel_probe $<TARGET_FILE:orender>
                    ${_occlusion_dir}/occlusion-cap-${_sampler}-${_n}-${_format}.rib
                    ${OUTPUT} 16 16 0.000001 0.25 0.25 0.25
                WORKING_DIRECTORY ${_occlusion_dir})
            list(APPEND _occlusion_tests OcclusionSampler_NetCount_${_sampler}_${_n}_${_format})
            if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
                set_tests_properties(OcclusionSampler_NetCount_${_sampler}_${_n}_${_format} PROPERTIES DISABLED TRUE)
            endif()
        endforeach()
    endforeach()
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_occlusion_golden_dir ${CMAKE_CURRENT_SOURCE_DIR}/golden/linux)
else()
    set(_occlusion_golden_dir ${CMAKE_CURRENT_SOURCE_DIR}/golden)
endif()
foreach(_case sobol_cache:sobol:0.4)
    string(REPLACE ":" ";" _parts ${_case})
    list(GET _parts 0 _name)
    list(GET _parts 1 SAMPLER)
    list(GET _parts 2 MAXERROR)
    set(OUTPUT occlusion-golden-${_name}.tif)
    configure_file(${_phase6_scenes}/sampling-occlusion-golden.rib.in ${_occlusion_dir}/occlusion-golden-${_name}.rib @ONLY)
    add_test(NAME OcclusionGolden_${_name}
        COMMAND test_golden_compare $<TARGET_FILE:orender>
            ${_occlusion_dir}/occlusion-golden-${_name}.rib ${OUTPUT}
            ${_occlusion_golden_dir}/occlusion-${_name}.tif
        WORKING_DIRECTORY ${_occlusion_dir})
    list(APPEND _occlusion_tests OcclusionGolden_${_name})
endforeach()
set_tests_properties(${_occlusion_tests} PROPERTIES TIMEOUT 120
    LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_occlusion_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)

# --- The correlated sample table is gone (spec 039, T093, US3-3) ---------------------------------
#   SamplingEnv_CorrelatedTableIgnored: one parity scene (motion-quadrics-translate-raytrace, with
#   the default sampler) rendered without and with OPENRENDER_CORRELATED_SAMPLE_TABLE=1 must be bit
#   identical: once the table is deleted the variable is read by nobody. The copy renders float and
#   single-threaded, so the variable is the only difference between the two renders. Written before
#   T090/T093: today the default sampler is Legacy, whose camera consumes the table, so it fails.
set(_correlated_dir ${CMAKE_BINARY_DIR}/tests/visual/sampling-correlated)
file(MAKE_DIRECTORY ${_correlated_dir})
file(READ ${CMAKE_SOURCE_DIR}/examples/rib/tests/parity/motion-quadrics-translate-raytrace.rib _correlated_scene)
file(WRITE ${_correlated_dir}/correlated-table.rib
    "Quantize \"rgba\" 0 0 0 0\nOption \"limits\" \"numthreads\" [1]\n${_correlated_scene}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/examples/rib/tests/parity/motion-quadrics-translate-raytrace.rib)
add_test(NAME SamplingEnv_CorrelatedTableIgnored
    COMMAND sh -c "\"$0\" \"$1\" correlated-table.rib motion-quadrics-translate-raytrace.tif without-table.tif --write && OPENRENDER_CORRELATED_SAMPLE_TABLE=1 \"$0\" \"$1\" correlated-table.rib motion-quadrics-translate-raytrace.tif without-table.tif"
        $<TARGET_FILE:test_golden_compare> $<TARGET_FILE:orender>
    WORKING_DIRECTORY ${_correlated_dir})
set_tests_properties(SamplingEnv_CorrelatedTableIgnored PROPERTIES TIMEOUT 300
    LABELS "visual;regression;sampling" ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)

# --- Frames (spec 039, T103, SC-001 edge case) ------------------------------------------------
#   Sampling_FrameReproducible: examples/rib/tests/sampling-frames.rib has two frames, jittered,
#     with depth of field and random() shading. Frame 2 rendered alone (orender -f 2) must be
#     bit-identical to frame 2 of the full render: the draws are keyed by the frame number, not
#     by what was rendered before.
#   Sampling_FrameReproducible_control: frames 1 and 2 of the full render differ, so the test
#     above is not comparing a frame that ignores its number.
set(_frames_dir ${CMAKE_BINARY_DIR}/tests/visual/sampling-frames)
file(MAKE_DIRECTORY ${_frames_dir})
add_test(NAME Sampling_FrameReproducible
    COMMAND test_render_compare $<TARGET_FILE:orender> same
        ${CMAKE_SOURCE_DIR}/examples/rib/tests/sampling-frames.rib sampling-frames-2.tif
        ${CMAKE_SOURCE_DIR}/examples/rib/tests/sampling-frames.rib sampling-frames-2.tif "--b:-f 2"
    WORKING_DIRECTORY ${_frames_dir})
add_test(NAME Sampling_FrameReproducible_control
    COMMAND test_render_compare $<TARGET_FILE:orender> differ
        ${CMAKE_SOURCE_DIR}/examples/rib/tests/sampling-frames.rib sampling-frames-1.tif
        ${CMAKE_SOURCE_DIR}/examples/rib/tests/sampling-frames.rib sampling-frames-2.tif
    WORKING_DIRECTORY ${_frames_dir})
set_tests_properties(Sampling_FrameReproducible Sampling_FrameReproducible_control PROPERTIES TIMEOUT 300
    LABELS "visual;regression;sampling;determinism" RESOURCE_LOCK sampling_frames_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)

# --- Crop (spec 039, T103, SC-001 edge case) --------------------------------------------------
#   Sampling_CropConsistent_raytrace: examples/rib/tests/sampling-crop.rib.in rendered in full and
#     with CropWindow 0.25 0.75 0.25 0.75; the crop rectangle's pixels (x 16..47, y 12..35) must be
#     bit-identical (test_crop_compare). The hiders key a subpixel by its position in the full
#     image (T116), and raytrace projects from the full image's origin (T117). It uses a 1 x 1
#     box filter, because with the default filter the raytrace hider's four crop-corner pixels
#     differ from the full render through its filter weighting, independently of the sampler:
#     GitHub #70, not fixed in spec 039. There is no reyes case: under a crop reyes dices its
#     grids differently, so its point keys (object, u, v) and its P differ (GitHub #72, a
#     recorded limitation of spec 039).
#   Sampling_CropConsistent_raytrace_position: the same scene, jitter on, with
#     tests/shaders/probes/sampling_position_probe.sl (Ci = P): each pixel's rays must start from the same
#     raster position in a crop as in the full frame, to the last bit (T124).
add_executable(test_crop_compare test_crop_compare.cpp)
target_link_libraries(test_crop_compare PRIVATE TIFF::TIFF)
target_compile_features(test_crop_compare PRIVATE cxx_std_20)
set(_crop_dir ${CMAKE_BINARY_DIR}/tests/visual/sampling-crop)
file(MAKE_DIRECTORY ${_crop_dir})
foreach(_case raytrace:box:random_probe: raytrace:box:sampling_position_probe:_position)
    string(REPLACE ":" ";" _parts ${_case})
    list(GET _parts 0 HIDER)
    list(GET _parts 1 _filter)
    list(GET _parts 2 SURFACE)
    list(LENGTH _parts _nparts)
    set(_suffix "")
    if(_nparts GREATER 3)
        list(GET _parts 3 _suffix)
    endif()
    if(_filter STREQUAL "box")
        set(FILTER "PixelFilter \"box\" 1 1")
    else()
        set(FILTER "")
    endif()
    set(CROP "")
    set(OUTPUT crop-${HIDER}${_suffix}-full.tif)
    configure_file(${_phase6_scenes}/sampling-crop.rib.in ${_crop_dir}/crop-${HIDER}${_suffix}-full.rib @ONLY)
    set(CROP "CropWindow 0.25 0.75 0.25 0.75")
    set(OUTPUT crop-${HIDER}${_suffix}-crop.tif)
    configure_file(${_phase6_scenes}/sampling-crop.rib.in ${_crop_dir}/crop-${HIDER}${_suffix}-crop.rib @ONLY)
    add_test(NAME Sampling_CropConsistent_${HIDER}${_suffix}
        COMMAND test_crop_compare $<TARGET_FILE:orender>
            ${_crop_dir}/crop-${HIDER}${_suffix}-full.rib crop-${HIDER}${_suffix}-full.tif
            ${_crop_dir}/crop-${HIDER}${_suffix}-crop.rib crop-${HIDER}${_suffix}-crop.tif 16 47 12 35
        WORKING_DIRECTORY ${_crop_dir})
    set_tests_properties(Sampling_CropConsistent_${HIDER}${_suffix} PROPERTIES TIMEOUT 300
        LABELS "visual;regression;sampling;determinism" ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

# SC-007 (spec 039): no randomness outside the sampler library and CKeyedStream.
# Registered at Phase 6 with an explicit allowlist (no_global_randomness_allowlist.txt)
# that holds only the legacy generators Phase 9 deletes. It fails today: it lists
# the call sites Phase 6 (T070-T077) converts, and it goes green when they are
# gone. A stale allowlist line also fails it. At T104 the allowlist is empty.
add_test(NAME Sampling_NoGlobalRandomness
    COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/check_no_global_randomness.sh ${CMAKE_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/no_global_randomness_allowlist.txt)
set_tests_properties(Sampling_NoGlobalRandomness PROPERTIES TIMEOUT 60 LABELS "sampling;unit")

# Two instances of one light shader at one point (spec 039, Phase 6 follow-up). The sampler's
# sub-stream key must tell the instances apart: what the light with id 2 draws at a point must
# not depend on whether another instance of the same shader is declared before or after it.
foreach(_order after before)
    add_test(NAME Sampling_InstanceIndependence_${_order}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_phase6_scenes}/sampling-instance-alone.rib sampling-instance-alone.tif
            ${_phase6_scenes}/sampling-instance-${_order}.rib sampling-instance-${_order}.tif --channels=0
        WORKING_DIRECTORY ${_phase6_dir})
    set_tests_properties(Sampling_InstanceIndependence_${_order} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

# The displacement-only passes (spec 039, Phase 6 follow-up). A displacement shader's random() must
# not depend on which thread dices the surface: the dicer's bounding and grid-size probes run the
# displacement shader in displacement-only passes that gave no points a sample identity, so they drew
# from whatever the thread's state held from its previous grid.
#   Sampling_DisplaceThreadSweep: -t:1 against -t:4, bit for bit.
#   Sampling_DisplaceRepeat:      -t:4 against -t:4.
# (Sampling_DisplacePassConsistency, tests/unit/sampling, checks the two passes against each other.)
add_test(NAME Sampling_DisplaceThreadSweep
    COMMAND test_render_compare $<TARGET_FILE:orender> same
        ${_phase6_scenes}/sampling-displace-sphere.rib sampling-displace-sphere.tif
        ${_phase6_scenes}/sampling-displace-sphere.rib sampling-displace-sphere.tif --a:-t:1 --b:-t:4
    WORKING_DIRECTORY ${_phase6_dir})
add_test(NAME Sampling_DisplaceRepeat
    COMMAND test_render_compare $<TARGET_FILE:orender> same
        ${_phase6_scenes}/sampling-displace-sphere.rib sampling-displace-sphere.tif
        ${_phase6_scenes}/sampling-displace-sphere.rib sampling-displace-sphere.tif -t:4
    WORKING_DIRECTORY ${_phase6_dir})
set_tests_properties(Sampling_DisplaceThreadSweep Sampling_DisplaceRepeat PROPERTIES TIMEOUT 120
    LABELS "visual;regression;sampling" RESOURCE_LOCK sampling_phase6_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)

# --- Determinism harness self-tests (spec 039, Phase 7, T079) ----------------------------------
# test_depth_determinism's cross-configuration mode (--configs, --outputs, --prepend,
# --keep-pins, --no-dither, --print-scene). Written before the flags exist; see
# check_determinism_harness.sh for what each case checks. Spec 040 adds FilesDiffer and FilesSame
# (--files); --float and --depth are exercised by the GI sweep entries.
set(_harness_dir ${CMAKE_BINARY_DIR}/tests/visual/determinism-harness)
file(MAKE_DIRECTORY ${_harness_dir})
foreach(_case identical detects render_failure multiple_outputs print_prepend print_keep_pins print_no_dither usage_unchanged FilesDiffer FilesSame)
    add_test(NAME DeterminismHarness_${_case}
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/check_determinism_harness.sh
            $<TARGET_FILE:test_depth_determinism> $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests ${_case}
        WORKING_DIRECTORY ${_harness_dir})
    set_tests_properties(DeterminismHarness_${_case} PROPERTIES TIMEOUT 300
        LABELS "visual;regression;sampling;determinism" RESOURCE_LOCK determinism_harness_scratch
        ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

# --- Determinism sweep scenes (spec 039, Phase 7, T081) ---------------------------------------
# Every non-GI visual and parity scene under each orender configuration (FR-031).
include(${CMAKE_CURRENT_SOURCE_DIR}/determinism-scenes.cmake)
# Spec 054 (T079): the determinism sweep entries of the raytrace cells path, generated by specs/054-shading-rate-all-hiders/tools/gen_scenes.py
include(${CMAKE_SOURCE_DIR}/tests/cellshading/determinism-scenes.cmake)

# --- Volume shader segments (spec 056): the scenes, probes, goldens, differ and parity tests, in a file of their own ---
include(${CMAKE_CURRENT_SOURCE_DIR}/volume-scenes.cmake)

# --- Area-light geometry (spec 057): the closed-form probes and AreaLightBinding_Illuminate, in a file of their own ---
include(${CMAKE_CURRENT_SOURCE_DIR}/arealight-scenes.cmake)

# --- camerahitmode on every camera hider and primitive kind (GitHub #117), in a file of its own ---
include(${CMAKE_CURRENT_SOURCE_DIR}/camerahitmode-scenes.cmake)

# --- The zbuffer matte branch's sample (GitHub #364), in a file of its own ---
include(${CMAKE_CURRENT_SOURCE_DIR}/zbuffer-matte-scenes.cmake)

# --- A light's __category from the RIB (GitHub #199), in a file of its own ---
include(${CMAKE_CURRENT_SOURCE_DIR}/lightcategory-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/lightsource-scenes.cmake)

# --- the -slo gates of the three macro-registered probe families (GitHub #281) ---
include(${CMAKE_CURRENT_SOURCE_DIR}/slo-gate-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/shadow-nolight-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/msgout-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/round-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/atan2-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/callsite-last-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/dlo-uv-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/implicit-hit-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/implicit-objectspace-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/visibility-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/zerodir-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/gatherzero-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/gathercategory-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/shared-edge-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/light-globals-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/probe-maxdepth-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/small-scale-scenes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/network-scenes.cmake)

# --- Equal-depth ties (spec 039, Phase 7, T084c) ---------------------------------------------
# Two coincident opaque triangles of different colour: every sample of the overlap receives two
# fragments at exactly the same depth. The hiders keep the fragment that arrives first
# (`z < pixel->z`), and the order in which the two grids reach a bucket depends on thread
# scheduling, so the image varies with the thread count. A tie must be broken by a
# deterministic key, in the reyes and the zbuffer hider alike. The scenes have 8x8 buckets of
# 16x16 pixels; the first configuration is the reference, the others run eight times at -t:4.
foreach(_hider reyes zbuffer)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/determinism-ties-${_hider})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME DeterminismTies_${_hider}
        COMMAND test_depth_determinism --configs "-t:1|-t:4|-t:4|-t:4|-t:4|-t:4|-t:4|-t:4|-t:4"
            --outputs ties-coincident-${_hider}.tif
            $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/ties-coincident-${_hider}.rib
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(DeterminismTies_${_hider} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;determinism" ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endforeach()

# --- Other determinism tests in the default `determinism` set ----------------------------------
# These compare renders across thread counts or repeat a render; they only gain the label.
set_property(TEST Sampling_ThreadSweep_quadlight Sampling_ThreadSweep_sphere-random Sampling_ThreadSweep_sphere-trace
    Sampling_ThreadSweep_sphere-gather Sampling_DisplaceThreadSweep Sampling_DisplaceRepeat
    SamplingJitDeterminism_random_loop SamplingJitDeterminism_random_urandom SamplingJitDeterminism_random_vector
    SamplingJitDeterminism_trace_transmission SamplingJitDeterminism_visibility SamplingJitDeterminism_occlusion
    SamplingJitDeterminism_indirectdiffuse SamplingJitDeterminism_gather
    APPEND PROPERTY LABELS determinism)

# --- Optional parameter lists under the LLVM JIT (GitHub #55) ------------------------------------
# trace(), transmission(), occlusion() and indirectdiffuse() used to ignore their optional
# parameter lists under the JIT (.slo): jitTraceBatch hardcoded one coneless sample and
# jitOcclusionBatch applied COcclusionLookup::init()'s defaults, so a call that passed any
# parameter rendered differently from the interpreter (.rslo), with no diagnostic. The scenes are
# generated from examples/rib/tests/jit-paramlist-probe.rib.in; the probes are
# tests/shaders/probes/jit_pl_trace_probe.sl (red trace, green transmission, blue gather + a plain trace) and
# tests/shaders/probes/jit_pl_occlusion_probe.sl (red occlusion, green indirectdiffuse, blue the
# "environmentdir" channel). Every value of a parameter list is a shader parameter set in the
# RIB, so a case changes a value without moving a call site.
#   ShadingParity_JitPL_<probe>_<case>: the case under .rslo and .slo, bit-identical.
#   ShadingParity_JitPLLabel_explicit: trace(..., "label", "pl55"), seen by the hit shader
#     (tests/shaders/probes/jit_pl_label_probe.sl shades a hit by its ray's label).
#   ShadingParity_JitPLLabel_stale: the base scene. The plain trace() after the gather() must
#     carry the default label "", not the "gather" label the gather() left in the shading scratch.
#   ShadingParity_JitPLEngaged_<probe>_<case>_<format>: the control. The base scene against the
#     case, same format, on the channels the case affects, must differ: a "same" test above
#     passes for the wrong reason when both backends ignore the parameter. Not registered for
#     the parameters the interpreter itself ignores (trace() "maxdist": traceReflection never
#     reads it; occlusion() "coneangle"), nor for "coordsystem" and "handle", which change where
#     the irradiance cache lives but not what it returns, nor for "maxBrightness", which does
#     not change this scene under the interpreter either.
set(_jitpl_dir ${CMAKE_BINARY_DIR}/tests/visual/jit-paramlist)
file(MAKE_DIRECTORY ${_jitpl_dir})
# <probe>|<case>|<RIB parameter list>|<engaged channels, or - for none>
set(_jitpl_cases
    "trace|base||-"
    "trace|samples_cone|\"samples\" [8] \"samplecone\" [0.3]|0,1"
    "trace|bias|\"bias\" [0.6]|0,1"
    "trace|samplebase|\"sampleBase\" [3]|0"
    "trace|maxdist|\"maxdist\" [0.3]|1"
    "trace|label|\"label\" [\"pl55\"]|0"
    "trace|gather|\"gmaxdist\" [0.5] \"gbias\" [0.3] \"gsamplebase\" [0.5] \"gdistribution\" [\"uniform\"] \"glabel\" [\"pl55\"]|2"
    "occlusion|base||-"
    "occlusion|maxdist|\"maxdist\" [0.3]|0,1"
    "occlusion|bias|\"bias\" [0.4]|0"
    "occlusion|samplebase|\"samplebase\" [3]|0"
    "occlusion|maxerror|\"maxerror\" [0]|0"
    "occlusion|coordsystem|\"coordsys\" [\"camera\"]|-"
    "occlusion|handle|\"ohandle\" [\"pl55other\"] \"ihandle\" [\"pl55other2\"]|-"
    "occlusion|envcolor|\"envcolor\" [1 0.5 0.25]|1"
    "occlusion|maxbrightness|\"maxbrightness\" [0.05]|-")
foreach(_entry IN LISTS _jitpl_cases)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _probe)
    list(GET _parts 1 _case)
    list(GET _parts 2 PARAMS)
    list(GET _parts 3 _channels)
    set(PROBE jit_pl_${_probe}_probe)
    if(_probe STREQUAL "trace")
        set(HITSURFACE jit_pl_label_probe)
    else()
        set(HITSURFACE matte)
    endif()
    foreach(FORMAT rslo slo)
        set(OUTPUT jitpl-${_probe}-${_case}-${FORMAT}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/jit-paramlist-probe.rib.in
            ${_jitpl_dir}/jitpl-${_probe}-${_case}-${FORMAT}.rib @ONLY)
    endforeach()

    if(_probe STREQUAL "trace" AND _case STREQUAL "base")
        set(_parity ShadingParity_JitPLLabel_stale)
    elseif(_probe STREQUAL "trace" AND _case STREQUAL "label")
        set(_parity ShadingParity_JitPLLabel_explicit)
    else()
        set(_parity ShadingParity_JitPL_${_probe}_${_case})
    endif()
    add_test(NAME ${_parity}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_jitpl_dir}/jitpl-${_probe}-${_case}-rslo.rib jitpl-${_probe}-${_case}-rslo.tif
            ${_jitpl_dir}/jitpl-${_probe}-${_case}-slo.rib jitpl-${_probe}-${_case}-slo.tif
        WORKING_DIRECTORY ${_jitpl_dir})
    set(_tests ${_parity})
    set(_slo_tests ${_parity})

    if(NOT _channels STREQUAL "-")
        foreach(_format rslo slo)
            set(_engaged ShadingParity_JitPLEngaged_${_probe}_${_case}_${_format})
            add_test(NAME ${_engaged}
                COMMAND test_render_compare $<TARGET_FILE:orender> differ
                    ${_jitpl_dir}/jitpl-${_probe}-base-${_format}.rib jitpl-${_probe}-base-${_format}.tif
                    ${_jitpl_dir}/jitpl-${_probe}-${_case}-${_format}.rib jitpl-${_probe}-${_case}-${_format}.tif
                    --channels=${_channels}
                WORKING_DIRECTORY ${_jitpl_dir})
            list(APPEND _tests ${_engaged})
            if(_format STREQUAL "slo")
                list(APPEND _slo_tests ${_engaged})
            endif()
        endforeach()
    endif()

    set_tests_properties(${_tests} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_paramlist_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    if(NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(${_slo_tests} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- texture(), environment() and shadow() under the LLVM JIT (spec 027, FR-022) -------------------
# Written first, RED until Phase 9: the JIT's texture(), environment() and shadow() take no optional
# parameter list (the emitter passes only the positional operands), request a point or zero-width
# lookup and leave the options to whatever an earlier call put in the scratch (research R10, R22).
# The same mechanism as the #55 table above: scenes generated from examples/rib/tests/
# jit-texture-probe.rib.in, probes tests/shaders/probes/jit_pl_texture_probe.sl (red texture() color, green
# texture()[1] float, blue the eight-coordinate form) and tests/shaders/probes/jit_pl_envshadow_probe.sl (red
# environment() color, green environment() float, blue shadow()); every value of a parameter list is a
# shader parameter set in the RIB, and the map names are parameters too.
#   ShadingParity_JitPL_<probe>_<case>: the case under .rslo and .slo, bit-identical.
#   ShadingParity_JitPL_envshadow_raytrace_<case>: the same with the map names "raytrace" (the traced
#     forms of environment() and shadow(), clarification Q7).
#   ShadingParity_JitPLEngaged_<probe>_<case>_<format>: the control. The base scene (for the raytrace
#     cases: raytrace_base) against the case, same format, on the channels the case affects, must
#     differ: a "same" test passes for the wrong reason when both backends ignore the parameter.
# No control is registered for a parameter the interpreter itself ignores for that builtin
# (decided from shaderFunctions.h and recorded here):
#   width, swidth, twidth on the eight-coordinate texture() (blue channel): its footprint is the eight
#     given coordinates, no derivative scaling, so the channels listed for those cases exclude blue;
#   bias outside shadow(): only the shadow channel is listed for the bias case; and the traced form of shadow() ignores the call's "bias"
#     (decision 2, FR-014; Attribute "trace" "bias" is its bias), so raytrace_bias lists the two environment() channels only and the new
#     raytrace_tracebias case, which sets the attribute, engages the shadow channel;
#   maxdist on shadow("raytrace"): the probe calls shadow() inside an illuminance(P) loop and sums it over the lights (spec 060, FR-030), so the call
#     has a light to trace toward and the blue channel engages it: "maxdist" 0.3 ends the ray before the occluder (Shadow236_maxdist_* is a second
#     control of it, in a light's own block). That case is also the proof that the occluder of the scene shadows part of the sphere;
#   maxdist on the reflection trace of environment("raytrace"): traceReflection never reads it, only
#     the shadow channel is listed (as #55 does for trace());
#   "samples" cannot be isolated from "blur" in a base-against-case control, so the samples cases
#     carry a blur as well and their control shows only that the case differs from the base.
# The T035 run decided which cases and _rslo controls are green on the starting tree; the ones dropped
# are recorded here with the reason:
#   fill (texture and envshadow): DROPPED. The only way the interpreter ever returns "fill" is a missing
#     map (the dummy texture or environment), and a failed open is a CODE_NOFILE error that makes orender
#     exit non-zero (65280) in BOTH backends, before and after Phase 9, so test_render_compare, which
#     requires a clean exit, can never go green on it. (A texture baked with the "black" wrap mode does
#     not help: the interpreter's lookup4 returns 0 outside [0,1], only the point lookup the JIT uses
#     returns "fill".) "fill" is covered at the services boundary instead: T026's no-system cases and
#     the JIT's sentinel scratch (a missing system returns the fill value of each backend), and by
#     T-K1's substitute lookups. Needs the maintainer's sign-off (it was listed in the plan's table).
# <probe>|<case>|<RIB parameter list>|<engaged channels, or - for none>|<base case the control uses>|<attribute lines of the case, or ->
set(_jittex_dir ${CMAKE_BINARY_DIR}/tests/visual/jit-texture)
file(MAKE_DIRECTORY ${_jittex_dir})
set(_jittex_cases
    "texture|base||-|base|-"
    "texture|blur|\"blur\" [0.05]|0,1,2|base|-"
    "texture|width|\"width\" [4]|0,1|base|-"
    "texture|swidth_twidth|\"width\" [0] \"swidth\" [4] \"twidth\" [1]|0,1|base|-"
    "texture|samples|\"blur\" [0.05] \"samples\" [8]|0,1,2|base|-"
    "texture|filter|\"blur\" [0.05] \"filter\" [\"gaussian\"]|0,1,2|base|-"
    "envshadow|base||-|base|-"
    "envshadow|blur|\"blur\" [0.05]|0,1,2|base|-"
    "envshadow|width|\"width\" [4]|0,1,2|base|-"
    "envshadow|samples|\"blur\" [0.05] \"samples\" [8]|0,1,2|base|-"
    "envshadow|bias|\"bias\" [0.3]|2|base|-"
    "envshadow|filter|\"blur\" [0.05] \"filter\" [\"gaussian\"]|0,1,2|base|-"
    "envshadow|raytrace_base|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"]|-|raytrace_base|-"
    "envshadow|raytrace_samples_cone|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"] \"samples\" [8] \"samplecone\" [0.3]|0,1,2|raytrace_base|-"
    "envshadow|raytrace_bias|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"] \"bias\" [0.6]|0,1|raytrace_base|-"
    "envshadow|raytrace_maxdist|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"] \"maxdist\" [0.3]|2|raytrace_base|-"
    "envshadow|raytrace_blur|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"] \"blur\" [0.3]|0,1,2|raytrace_base|-"
    "envshadow|raytrace_tracebias|\"envmap\" [\"raytrace\"] \"shadowmap\" [\"raytrace\"]|2|raytrace_base|  Attribute \"trace\" \"float bias\" [2]\n")
foreach(_entry IN LISTS _jittex_cases)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _probe)
    list(GET _parts 1 _case)
    list(GET _parts 2 PARAMS)
    list(GET _parts 3 _channels)
    list(GET _parts 4 _basecase)
    list(GET _parts 5 CASE_ATTRIBUTES)
    if(CASE_ATTRIBUTES STREQUAL "-")
        set(CASE_ATTRIBUTES "")
    endif()
    # the envshadow scenes hold a point light and a camera-invisible, transmission-visible occluder that cuts the point light's rays to the upper left of the sphere
    # (spec 060, FR-030: a surface's traced shadow() traces toward a light, so the probe calls it inside illuminance); the texture scenes are unchanged
    set(EXTRA_SCENE "")
    if(_probe STREQUAL "envshadow")
        set(EXTRA_SCENE "  LightSource \"pointlight\" 2 \"intensity\" [1] \"from\" [-1.5 2.5 -3]\n  AttributeBegin\n    Attribute \"visibility\" \"int camera\" [0]\n    Attribute \"visibility\" \"int transmission\" [1]\n    Attribute \"visibility\" \"string transmission\" [\"opaque\"]\n    Surface \"matte\"\n    Polygon \"P\" [-1.6 0.9 -1.8  -0.4 0.9 -1.8  -0.4 2.2 -1.8  -1.6 2.2 -1.8]\n  AttributeEnd\n")
    endif()
    set(PROBE jit_pl_${_probe}_probe)
    foreach(FORMAT rslo slo)
        set(OUTPUT jittex-${_probe}-${_case}-${FORMAT}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/jit-texture-probe.rib.in
            ${_jittex_dir}/jittex-${_probe}-${_case}-${FORMAT}.rib @ONLY)
    endforeach()

    set(_parity ShadingParity_JitPL_${_probe}_${_case}) # raytrace cases: ..._envshadow_raytrace_<case>
    add_test(NAME ${_parity}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_jittex_dir}/jittex-${_probe}-${_case}-rslo.rib jittex-${_probe}-${_case}-rslo.tif
            ${_jittex_dir}/jittex-${_probe}-${_case}-slo.rib jittex-${_probe}-${_case}-slo.tif
        WORKING_DIRECTORY ${_jittex_dir})
    set(_tests ${_parity})
    set(_slo_tests ${_parity})

    if(NOT _channels STREQUAL "-")
        foreach(_format rslo slo)
            set(_engaged ShadingParity_JitPLEngaged_${_probe}_${_case}_${_format})
            add_test(NAME ${_engaged}
                COMMAND test_render_compare $<TARGET_FILE:orender> differ
                    ${_jittex_dir}/jittex-${_probe}-${_basecase}-${_format}.rib jittex-${_probe}-${_basecase}-${_format}.tif
                    ${_jittex_dir}/jittex-${_probe}-${_case}-${_format}.rib jittex-${_probe}-${_case}-${_format}.tif
                    --channels=${_channels}
                WORKING_DIRECTORY ${_jittex_dir})
            list(APPEND _tests ${_engaged})
            if(_format STREQUAL "slo")
                list(APPEND _slo_tests ${_engaged})
            endif()
        endforeach()
    endif()

    set_tests_properties(${_tests} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_paramlist_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    if(NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(${_slo_tests} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- specular() under the LLVM JIT (GitHub #111) ----------------------------------------------------
# The JIT's callSpecular normalized in float, ignored each light's __nonspecular, read the roughness of
# the first point only and had guards of its own; it now calls the interpreter's per-point term
# (libshader::specularAccumulate, specularTerm.h). Scenes generated from examples/rib/tests/
# jit-specular-probe.rib.in, probe tests/shaders/probes/jit_specular_probe.sl (Ci = specular() alone), one
# distantlight plus the case's extra light.
#   ShadingParity_JitSpecular_<case>: the case under .rslo and .slo, bit-identical.
#   ShadingParity_JitSpecularEngaged_<control>_<format>: two cases, same format, must differ: the second
#     light reaches the sphere (light), and its __nonspecular is honoured (nonspecular).
# roughzero and guard (V + L = (0, 0, 0) at every point: an orthographic camera and a light straight
# behind the sphere) were already green on the starting tree; they keep the guards of the two backends
# equal (CLAUDE.md gotcha 2).
# <case>|<hider>|<projection: perspective or orthographic>|<probe parameters>|<extra light shader, or ->|<its parameters>
set(_jitspec_dir ${CMAKE_BINARY_DIR}/tests/visual/jit-specular)
file(MAKE_DIRECTORY ${_jitspec_dir})
set(_jitspec_extra_from "\"from\" [-3 1 -2] \"to\" [0 0 0]")
set(_jitspec_cases
    "base|reyes|perspective||-|"
    "raytrace|raytrace|perspective||-|"
    "varyrough|reyes|perspective|\"roughnessvary\" [1]|-|"
    "roughzero|reyes|perspective|\"roughness\" [0]|-|"
    "ns_off|reyes|perspective||jit_nonspecular_light|\"intensity\" [1] ${_jitspec_extra_from} \"nonspecular\" [0]"
    "ns_on|reyes|perspective||jit_nonspecular_light|\"intensity\" [1] ${_jitspec_extra_from} \"nonspecular\" [1]"
    "ns_half|reyes|perspective||jit_nonspecular_light|\"intensity\" [1] ${_jitspec_extra_from} \"nonspecular\" [0.5]"
    "ns_uniform|reyes|perspective||jit_nonspecular_uniform_light|\"intensity\" [1] ${_jitspec_extra_from}"
    "guard|reyes|orthographic||distantlight|\"intensity\" [1] \"from\" [0 0 10] \"to\" [0 0 0]")
foreach(_entry IN LISTS _jitspec_cases)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _case)
    list(GET _parts 1 HIDER)
    list(GET _parts 2 _projection)
    list(GET _parts 3 PARAMS)
    list(GET _parts 4 _extra)
    list(GET _parts 5 _extraParams)
    if(_projection STREQUAL "orthographic")
        set(PROJECTION "Projection \"orthographic\"\nScreenWindow -1.2 1.2 -1.2 1.2")
    else()
        set(PROJECTION "Projection \"perspective\"")
    endif()
    if(_extra STREQUAL "-")
        set(LIGHTS "")
    else()
        set(LIGHTS "  LightSource \"${_extra}\" 2 ${_extraParams}")
    endif()
    foreach(FORMAT rslo slo)
        set(OUTPUT jitspec-${_case}-${FORMAT}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/jit-specular-probe.rib.in
            ${_jitspec_dir}/jitspec-${_case}-${FORMAT}.rib @ONLY)
    endforeach()

    set(_parity ShadingParity_JitSpecular_${_case})
    add_test(NAME ${_parity}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_jitspec_dir}/jitspec-${_case}-rslo.rib jitspec-${_case}-rslo.tif
            ${_jitspec_dir}/jitspec-${_case}-slo.rib jitspec-${_case}-slo.tif
        WORKING_DIRECTORY ${_jitspec_dir})
    set_tests_properties(${_parity} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_specular_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
    if(NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(${_parity} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# <control>|<case A>|<case B>
set(_jitspec_controls
    "light|base|ns_off"
    "nonspecular|ns_off|ns_on")
foreach(_entry IN LISTS _jitspec_controls)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _control)
    list(GET _parts 1 _caseA)
    list(GET _parts 2 _caseB)
    foreach(_format rslo slo)
        set(_engaged ShadingParity_JitSpecularEngaged_${_control}_${_format})
        add_test(NAME ${_engaged}
            COMMAND test_render_compare $<TARGET_FILE:orender> differ
                ${_jitspec_dir}/jitspec-${_caseA}-${_format}.rib jitspec-${_caseA}-${_format}.tif
                ${_jitspec_dir}/jitspec-${_caseB}-${_format}.rib jitspec-${_caseB}-${_format}.tif
            WORKING_DIRECTORY ${_jitspec_dir})
        set_tests_properties(${_engaged} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
            RESOURCE_LOCK jit_specular_scratch ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
        if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
            set_tests_properties(${_engaged} PROPERTIES DISABLED TRUE)
        endif()
    endforeach()
endforeach()

# --- phong() under the LLVM JIT (GitHub #113) ------------------------------------------------------
# The JIT's op_phong_batch read the first point's size only; the interpreter reads it per point. Scenes
# generated from examples/rib/tests/jit-phong-probe.rib.in, probe tests/visual/shaders/jit_phong_probe.sl
# (Ci = phong() alone; a test-only shader, compiled into the build tree like the transmission probe
# below, so no shipped-shader reference moves), one distantlight plus the case's extra light.
#   ShadingParity_JitPhong_<case>: the case under .rslo and .slo, bit-identical.
#   ShadingParity_JitPhongEngaged_<format>: base and varysize, same format, must differ (the varying
#     size reaches the image).
# <case>|<hider>|<probe parameters>|<extra light shader, or ->|<its parameters>
set(_jitphong_dir ${CMAKE_BINARY_DIR}/tests/visual/jit-phong)
file(MAKE_DIRECTORY ${_jitphong_dir})
set(_jitphong_shader_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${_jitphong_shader_dir})
set(_jitphong_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/jit_phong_probe.sl)
set(_jitphong_outputs ${_jitphong_shader_dir}/jit_phong_probe.rslo)
add_custom_command(
    OUTPUT ${_jitphong_shader_dir}/jit_phong_probe.rslo
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_jitphong_sl}
            -DOUT=${_jitphong_shader_dir}/jit_phong_probe.rslo
            -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    DEPENDS ${_jitphong_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${_jitphong_shader_dir}
    COMMENT ""
    VERBATIM)
if(OPENRENDER_HAVE_LLVM)
    add_custom_command(
        OUTPUT ${_jitphong_shader_dir}/jit_phong_probe.slo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_jitphong_sl}
                -DOUT=${_jitphong_shader_dir}/jit_phong_probe.slo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON
                -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_jitphong_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${_jitphong_shader_dir}
        COMMENT ""
        VERBATIM)
    list(APPEND _jitphong_outputs ${_jitphong_shader_dir}/jit_phong_probe.slo)
endif()
add_custom_target(jit_phong_probe_shader ALL DEPENDS ${_jitphong_outputs})
add_dependencies(jit_phong_probe_shader openrender_shaders)

set(_jitphong_env "${VISUAL_ENV}")
list(TRANSFORM _jitphong_env REPLACE "^SHADERS=(.*)$" "SHADERS=${_jitphong_shader_dir}:\\1")
set(_jitphong_extra_from "\"from\" [-3 1 -2] \"to\" [0 0 0]")
set(_jitphong_cases
    "base|reyes||-|"
    "varysize|reyes|\"sizevary\" [3]|-|"
    "raytrace|raytrace|\"sizevary\" [3]|-|"
    "ns_half|reyes|\"sizevary\" [3]|jit_nonspecular_light|\"intensity\" [1] ${_jitphong_extra_from} \"nonspecular\" [0.5]")
foreach(_entry IN LISTS _jitphong_cases)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _case)
    list(GET _parts 1 HIDER)
    list(GET _parts 2 PARAMS)
    list(GET _parts 3 _extra)
    list(GET _parts 4 _extraParams)
    set(PROJECTION "Projection \"perspective\"")
    if(_extra STREQUAL "-")
        set(LIGHTS "")
    else()
        set(LIGHTS "  LightSource \"${_extra}\" 2 ${_extraParams}")
    endif()
    foreach(FORMAT rslo slo)
        set(OUTPUT jitphong-${_case}-${FORMAT}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/jit-phong-probe.rib.in
            ${_jitphong_dir}/jitphong-${_case}-${FORMAT}.rib @ONLY)
    endforeach()

    set(_parity ShadingParity_JitPhong_${_case})
    add_test(NAME ${_parity}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_jitphong_dir}/jitphong-${_case}-rslo.rib jitphong-${_case}-rslo.tif
            ${_jitphong_dir}/jitphong-${_case}-slo.rib jitphong-${_case}-slo.tif
        WORKING_DIRECTORY ${_jitphong_dir})
    set_tests_properties(${_parity} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_phong_scratch ENVIRONMENT "${_jitphong_env}" DEPENDS orender)
    if(NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(${_parity} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

foreach(_format rslo slo)
    set(_engaged ShadingParity_JitPhongEngaged_${_format})
    add_test(NAME ${_engaged}
        COMMAND test_render_compare $<TARGET_FILE:orender> differ
            ${_jitphong_dir}/jitphong-base-${_format}.rib jitphong-base-${_format}.tif
            ${_jitphong_dir}/jitphong-varysize-${_format}.rib jitphong-varysize-${_format}.tif
        WORKING_DIRECTORY ${_jitphong_dir})
    set_tests_properties(${_engaged} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_phong_scratch ENVIRONMENT "${_jitphong_env}" DEPENDS orender)
    if(_format STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(${_engaged} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- Message and query builtins into a varying destination under the LLVM JIT (GitHub #203) ------
# incident(), opposite(), attribute() and option() answer a found value with no variable; the JIT filled only
# point 0 of a varying destination, the interpreter every point. The probe tests/visual/shaders/jit_param_finish_probe.sl
# (test-only, compiled into the build tree, so no shipped-shader reference moves) reads each into a varying
# float that starts as 5 + 10 * s; scenes come from examples/rib/tests/jit-param-finish-probe.rib.in.
#   JitParamFinish_<call>_<format>: the pixel (3, 3), a point other than point 0, holds the answer, exactly.
#   ShadingParity_JitParamFinish_<call>: the .rslo and .slo renders are bit-identical.
set(_jpf_dir ${CMAKE_BINARY_DIR}/tests/visual/jit-param-finish)
file(MAKE_DIRECTORY ${_jpf_dir})
set(_jpf_shader_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${_jpf_shader_dir})
set(_jpf_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/jit_param_finish_probe.sl)
set(_jpf_outputs ${_jpf_shader_dir}/jit_param_finish_probe.rslo)
add_custom_command(
    OUTPUT ${_jpf_shader_dir}/jit_param_finish_probe.rslo
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_jpf_sl}
            -DOUT=${_jpf_shader_dir}/jit_param_finish_probe.rslo
            -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    DEPENDS ${_jpf_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${_jpf_shader_dir}
    COMMENT ""
    VERBATIM)
if(OPENRENDER_HAVE_LLVM)
    add_custom_command(
        OUTPUT ${_jpf_shader_dir}/jit_param_finish_probe.slo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_jpf_sl}
                -DOUT=${_jpf_shader_dir}/jit_param_finish_probe.slo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON
                -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_jpf_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${_jpf_shader_dir}
        COMMENT ""
        VERBATIM)
    list(APPEND _jpf_outputs ${_jpf_shader_dir}/jit_param_finish_probe.slo)
endif()
add_custom_target(jit_param_finish_probe_shader ALL DEPENDS ${_jpf_outputs})
add_dependencies(jit_param_finish_probe_shader openrender_shaders)

set(_jpf_env "${VISUAL_ENV}")
list(TRANSFORM _jpf_env REPLACE "^SHADERS=(.*)$" "SHADERS=${_jpf_shader_dir}:\\1")
# <call>|<mode>|<answer>
foreach(_entry "incident|0|0.9" "opposite|1|0.2" "attribute|2|1" "option|3|7")
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _call)
    list(GET _parts 1 MODE)
    list(GET _parts 2 _want)
    foreach(FORMAT rslo slo)
        set(OUTPUT jpf-${_call}-${FORMAT}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/jit-param-finish-probe.rib.in
            ${_jpf_dir}/jpf-${_call}-${FORMAT}.rib @ONLY)
        add_test(NAME JitParamFinish_${_call}_${FORMAT}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${_jpf_dir}/jpf-${_call}-${FORMAT}.rib
                jpf-${_call}-${FORMAT}.tif 3 3 0.00001 --channels=0,1 ${_want} 1
            WORKING_DIRECTORY ${_jpf_dir})
        set_tests_properties(JitParamFinish_${_call}_${FORMAT} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
            RESOURCE_LOCK jit_param_finish_scratch ENVIRONMENT "${_jpf_env}" DEPENDS orender)
        if(FORMAT STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
            set_tests_properties(JitParamFinish_${_call}_${FORMAT} PROPERTIES DISABLED TRUE)
        endif()
    endforeach()
    add_test(NAME ShadingParity_JitParamFinish_${_call}
        COMMAND test_render_compare $<TARGET_FILE:orender> same
            ${_jpf_dir}/jpf-${_call}-rslo.rib jpf-${_call}-rslo.tif
            ${_jpf_dir}/jpf-${_call}-slo.rib jpf-${_call}-slo.tif
        WORKING_DIRECTORY ${_jpf_dir})
    set_tests_properties(ShadingParity_JitParamFinish_${_call} PROPERTIES TIMEOUT 120 LABELS "shading_parity;visual;regression"
        RESOURCE_LOCK jit_param_finish_scratch ENVIRONMENT "${_jpf_env}" DEPENDS orender)
    if(NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(ShadingParity_JitParamFinish_${_call} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# --- GitHub #153: a continued transmission ray keeps its end point -----------
# tests/visual/shaders/transmission_destination_probe.sl shoots one transmission ray
# (the machinery behind shadow(), transmission() and a light's shadow rays) from the
# probe patch toward a target, through a half-opaque sheet, with an opaque wall
# placed beyond the ray's end point. The ray is continued after the transparent
# hit; it must stay bounded by its original end point (the target, or "maxdist"),
# so the wall is never seen and the centre pixel reads the sheet's 0.5. Cases:
#   beyond-target:  the end is the target point;
#   beyond-maxdist: the end is set by "maxdist", the target is farther still;
#   past-end:       the sheet is hit so close to the end that the continuation
#                   starts (hit + C_EPSILON) at or past it, so nothing may be traced;
#   control:        the wall is behind the probe, off the ray: reads 0.5 with or
#                   without the fix, which shows the others fail on the wall.
# Exact read-back of the float output under the reyes and raytrace hiders.
#
# The probe is a test-only shader: it is compiled into the build tree (never into
# shaders/, whose objects are installed as product shaders) and found through a
# SHADERS path that lists its directory before the shipped one.
set(TRANSMISSION_DEST_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${TRANSMISSION_DEST_SHADER_DIR})
set(_tdest_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/transmission_destination_probe.sl)
set(_tdest_outputs ${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.rslo)
add_custom_command(
    OUTPUT ${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.rslo
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_tdest_sl}
            -DOUT=${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.rslo
            -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    DEPENDS ${_tdest_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${TRANSMISSION_DEST_SHADER_DIR}
    COMMENT ""
    VERBATIM)
if(OPENRENDER_HAVE_LLVM)
    add_custom_command(
        OUTPUT ${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.slo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_tdest_sl}
                -DOUT=${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.slo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON
                -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_tdest_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${TRANSMISSION_DEST_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    list(APPEND _tdest_outputs ${TRANSMISSION_DEST_SHADER_DIR}/transmission_destination_probe.slo)
endif()
add_custom_target(transmission_destination_probe_shader ALL DEPENDS ${_tdest_outputs})
add_dependencies(transmission_destination_probe_shader openrender_shaders)

set(_tdest_env "${VISUAL_ENV}")
list(TRANSFORM _tdest_env REPLACE "^SHADERS=(.*)$"
     "SHADERS=${TRANSMISSION_DEST_SHADER_DIR}:\\1")
foreach(_case control beyond-target beyond-maxdist past-end)
    foreach(_hider reyes raytrace)
        set(_name transmission-dest-${_case}-${_hider})
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/${_name})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME TransmissionDestination_${_case}_${_hider}
            COMMAND test_pixel_probe $<TARGET_FILE:orender>
                ${CMAKE_SOURCE_DIR}/examples/rib/tests/${_name}.rib
                ${_name}.tif 16 16 0.00001 0.5 0.5 0.5
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(TransmissionDestination_${_case}_${_hider} PROPERTIES
            TIMEOUT     120
            LABELS      "visual;regression"
            ENVIRONMENT "${_tdest_env}"
            DEPENDS     orender)
    endforeach()
endforeach()

# --- GitHub #204: ShadingInterpolation "constant" ------------------------------------
# RISpec 3.2 section 4.2.8: with "constant" every pixel of a micropolygon has the colour and
# opacity of one value, with "smooth" they are interpolated. The value is the quad's v0 corner,
# grid vertex (i, j), the corner with the lowest u and v, so a patch whose shaded value is v0 + (v1 - v0) s
# shows plateaus of the micropolygon's width that hold the value at the plateau's low-s edge.
# test_shading_interpolation reads one row back exactly (ShadingRate 16 dices a 64 pixel patch into
# 4 pixel micropolygons). Default and "smooth" are a ramp; "constant" is scoped by AttributeBegin/End.
set(_si_dir ${CMAKE_SOURCE_DIR}/examples/rib/tests)
set(_si_cases
    # name                    hider    channel v0  v1  segments
    "constant-reyes           reyes    0 0 1 flat:0:64:4"
    "constant-zbuffer         zbuffer  0 0 1 flat:0:64:4"
    "smooth-reyes             reyes    0 0 1 ramp:0:64"
    "smooth-zbuffer           zbuffer  0 0 1 ramp:0:64"
    "scoped-reyes             reyes    0 0 1 flat:0:32:4 ramp:32:64"
    "scoped-zbuffer           zbuffer  0 0 1 flat:0:32:4 ramp:32:64"
    "opacity-reyes            reyes    0 0.2 1 flat:0:64:4"
    "opacity-reyes-alpha      reyes    3 0.2 1 flat:0:64:4"
    "aov-reyes                reyes    0 0 1 flat:0:64:4"
    "aov-smooth-reyes         reyes    0 0 1 ramp:0:64"
    "aov-points-reyes         reyes    1 0.5 1 flat:12:21:9 flat:44:53:9"
    "motion-reyes             reyes    0 0 1 flat:0:64:4"
    "motion-opacity-reyes     reyes    0 0.2 1 flat:0:64:4"
    "motion-aov-reyes         reyes    0 0 1 flat:0:64:4"
    "dof-reyes                reyes    0 0 1 flat:0:64:4")
foreach(_case IN LISTS _si_cases)
    separate_arguments(_args UNIX_COMMAND "${_case}")
    list(POP_FRONT _args _name _hider _channel _v0 _v1)
    # opacity-reyes-alpha shares its scene with opacity-reyes
    string(REPLACE "-alpha" "" _scene ${_name})
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/shading-interpolation-${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME ShadingInterpolation_${_name}
        COMMAND test_shading_interpolation $<TARGET_FILE:orender>
            ${_si_dir}/shading-interpolation-${_scene}.rib
            shading-interpolation-${_scene}.tif 32 ${_channel} ${_v0} ${_v1} ${_args}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(ShadingInterpolation_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;shading_interpolation"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()
unset(_si_cases)

# --- GitHub #230: an output variable named P is P in camera space for every primitive and hider ------------
# Application Note 24: an output variable named after a global is that global as the surface shader sees it. Reyes wrote the
# raster-space P for a quad grid (the extra samples were copied after the projection to sample space), camera space for a point
# and for the raytrace hider. test_pixel_probe reads pixel (16, 16) of the float P image (a 64 x 64 image over a patch; the
# sample may sit anywhere in the pixel, hence the tolerance). The raytrace, points and moving cases are controls or other
# paths of the same copy.
#   <name>             x      y      z   tolerance  (channels)
set(_aovp_cases
    "quad-reyes        0.2578 0.7422 1   0.01  0,1,2"
    "quad-raytrace     0.2578 0.7422 1   0.01  0,1,2"
    "points-reyes      0.25   0.75   1   0.001 0,1,2"
    "moving-reyes      0.2578 0.7422 0   0.01  0,1"
    "persp-reyes      -0.9688 0.9688 2   0.04  0,1,2"
    "persp-raytrace   -0.9688 0.9688 2   0.04  0,1,2")
foreach(_case IN LISTS _aovp_cases)
    separate_arguments(_args UNIX_COMMAND "${_case}")
    list(POP_FRONT _args _name _x _y _z _tol _chan)
    if(_chan STREQUAL "0,1")
        set(_vals ${_x} ${_y})
    else()
        set(_vals ${_x} ${_y} ${_z})
    endif()
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/aov-p-space-${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME AovPSpace_${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/aov-p-space-${_name}.rib
            aov-p-space-${_name}.tif 16 16 ${_tol} --channels=${_chan} ${_vals}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(AovPSpace_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;aov_p_space"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()
unset(_aovp_cases)

# --- GitHub #205: the shading rate under depth of field -------------------------------
# RISpec 3.2 section 4.2.7: a renderer shades at least at ShadingRate. Depth of field relaxes the
# rate only where a scene asks for it with GeometricApproximation "focusfactor" (the rate is
# multiplied by max(1, focusfactor * circle of confusion in pixels); 0, the default, is no relaxation).
# test_dof_shading_rate counts the vertices the rasterizer shades (-t -x 3, one thread) over a 10 x 6
# polygon far from the focal plane: without a focusfactor the count is the count of the same scene
# without depth of field (26624), with 0.5 it is the count the rule gave before the attribute existed (198);
# in the scoped scene the left half is in an AttributeBegin/End block with 0.5 (99) and the right half has none (13312).
set(_dsr_cases
    # name                scene                      vertices
    "nodof-reyes          nodof-reyes                26624"
    "default-reyes        default-reyes              26624"
    "default-zbuffer      default-zbuffer            26624"
    "focusfactor-reyes    focusfactor-reyes          198"
    "focusfactor-zbuffer  focusfactor-zbuffer        198"
    "scoped-reyes         scoped-reyes               13411")
foreach(_case IN LISTS _dsr_cases)
    separate_arguments(_args UNIX_COMMAND "${_case}")
    list(GET _args 0 _name)
    list(GET _args 1 _scene)
    list(GET _args 2 _vertices)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/dof-shading-rate-${_name})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME DofShadingRate_${_name}
        COMMAND test_dof_shading_rate $<TARGET_FILE:orender>
            ${CMAKE_SOURCE_DIR}/examples/rib/tests/dof-shading-rate-${_scene}.rib ${_vertices}
        WORKING_DIRECTORY ${_scratch})
    set_tests_properties(DofShadingRate_${_name} PROPERTIES
        TIMEOUT     120
        LABELS      "visual;regression;dof_shading_rate"
        ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS     orender)
endforeach()
unset(_dsr_cases)

# --- GitHub #228: the teapot's patches face outward -----------------------------------------------------
# geometry/teapot.rib was wound inside out (its control points had y and z swapped, a mirror), so shaders that read
# the sign of N or Ng (glass.sl, Sides 1, displacement along N) saw the inside; faceforward() shaders hid it.
# tests/visual/shaders/orient_probe.sl (test-only, compiled into the build tree so no shipped-shader reference moves)
# is green where Ng faces the camera and red where it faces away; test_orient_probe counts the fully opaque pixels.
#   TeapotOrientation_<view>_<hider>: no opaque pixel is red or blue and at least 15000 are green (the teapot is
#   about 30000 pixels, the control sphere about 4400), seen from the front and from below, under raytrace and reyes.
set(_orient_dir ${CMAKE_BINARY_DIR}/tests/visual/teapot-orientation)
file(MAKE_DIRECTORY ${_orient_dir})
set(_orient_shader_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${_orient_shader_dir})
set(_orient_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/orient_probe.sl)
add_custom_command(
    OUTPUT ${_orient_shader_dir}/orient_probe.rslo
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_orient_sl}
            -DOUT=${_orient_shader_dir}/orient_probe.rslo
            -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    DEPENDS ${_orient_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${_orient_shader_dir}
    COMMENT ""
    VERBATIM)
add_custom_target(orient_probe_shader ALL DEPENDS ${_orient_shader_dir}/orient_probe.rslo)
add_dependencies(orient_probe_shader openrender_shaders)

set(_orient_env "${VISUAL_ENV}")
list(TRANSFORM _orient_env REPLACE "^SHADERS=(.*)$" "SHADERS=${_orient_shader_dir}:\\1")
# <view>|<tilt of the camera about x>. The front view stays at 10 degrees above the horizon: from higher up the camera sees
# through the hairline seam between the lid and the rim into the open body (Newell's body has no inner wall), and those
# interior faces are rightly red (37 pixels at 20 degrees, 229 at 30, 1723 at 60).
foreach(_view "front|-10" "below|35")
    string(REPLACE "|" ";" _parts "${_view}")
    list(GET _parts 0 VIEW)
    list(GET _parts 1 TILT)
    foreach(HIDER reyes raytrace)
        set(OUTPUT orient-${VIEW}-${HIDER}.tif)
        configure_file(${CMAKE_SOURCE_DIR}/examples/rib/tests/teapot-orientation-probe.rib.in
            ${_orient_dir}/orient-${VIEW}-${HIDER}.rib @ONLY)
        add_test(NAME TeapotOrientation_${VIEW}_${HIDER}
            COMMAND test_orient_probe $<TARGET_FILE:orender> ${_orient_dir}/orient-${VIEW}-${HIDER}.rib
                orient-${VIEW}-${HIDER}.tif 15000
            WORKING_DIRECTORY ${_orient_dir})
        set_tests_properties(TeapotOrientation_${VIEW}_${HIDER} PROPERTIES TIMEOUT 120
            LABELS "visual;regression;teapot_orientation"
            RESOURCE_LOCK teapot_orientation_scratch ENVIRONMENT "${_orient_env}" DEPENDS orender)
    endforeach()
endforeach()
