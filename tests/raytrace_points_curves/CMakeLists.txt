# GitHub #195: the raytrace hider intersects Points and Curves (camera rays and shadow probes), like the other hiders draw them.
# Each test renders one 8 x 8 float scene (orthographic, one sample per pixel, no jitter) and reads exact pixels back with
# test_pixel_probe (tests/visual). The reyes scenes pin the value the raytrace image must reach (green on every tree); the raytrace
# camera scenes and the flagged shadow scenes are red on a tree whose raytrace hider skips points and curves. The unflagged shadow
# scenes and the sphere are green characterizations: an occluder without Attribute "visibility" "string transmission" ["opaque"]
# does not shadow, a flagged one does. Label: points_curves.
set(PC_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${PC_SHADER_DIR})
set(PC_ENV "SHADERS=${PC_SHADER_DIR}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

add_custom_command(
    OUTPUT ${PC_SHADER_DIR}/pc_trans_light.rslo
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/pc_trans_light.sl
            -DOUT=${PC_SHADER_DIR}/pc_trans_light.rslo -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/pc_trans_light.sl oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${PC_SHADER_DIR}
    COMMENT ""
    VERBATIM)
add_custom_target(points_curves_shaders ALL DEPENDS ${PC_SHADER_DIR}/pc_trans_light.rslo)

# pc_probe(<ctest name> <scene> <x> <y> <tolerance> <value>...)
function(pc_probe name scene x y tol)
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${scene}.rib ${scene}.tif ${x} ${y} ${tol} ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "points_curves;shading_parity" ENVIRONMENT "${PC_ENV}")
    add_dependencies(points_curves_shaders orender test_pixel_probe)
endfunction()

# Camera visibility: a lit matte disc (radius 0.75 about the centre) and a strip (|x| <= 0.75). Pixel (3,3) is inside, (2,1) is
# inside a disc of radius 0.75 (centre of that pixel is 0.73 from the origin), (1,1) (0.88) and the corner are outside.
foreach(hider reyes raytrace)
    pc_probe(PointsCurves_PointsCamera-${hider}_inside_x3y3 pc-points-${hider} 3 3 1e-4 1.0)
    pc_probe(PointsCurves_PointsCamera-${hider}_edge_x2y1 pc-points-${hider} 2 1 1e-4 1.0)
    pc_probe(PointsCurves_PointsCamera-${hider}_outside_x1y1 pc-points-${hider} 1 1 1e-4 0.0)
    pc_probe(PointsCurves_PointsCamera-${hider}_outside_x0y0 pc-points-${hider} 0 0 1e-4 0.0)
    pc_probe(PointsCurves_CurvesCamera-${hider}_inside_x3y3 pc-curves-${hider} 3 3 1e-4 1.0)
    pc_probe(PointsCurves_CurvesCamera-${hider}_inside_x1y6 pc-curves-${hider} 1 6 1e-4 1.0)
    pc_probe(PointsCurves_CurvesCamera-${hider}_outside_x0y3 pc-curves-${hider} 0 3 1e-4 0.0)
    pc_probe(PointsCurves_CurvesCamera-${hider}_outside_x7y3 pc-curves-${hider} 7 3 1e-4 0.0)
endforeach()

# Shadows: the receiver's irradiance through the light's transmission() probe. The unoccluded values (x3y3, x1y2, x6y5) are the
# analytic ones of the scene with no occluder; a flagged occluder blocks every pixel (a width 3 disc or strip at x = 1.5, z = 3).
set(_pc_x 3 1 6)
set(_pc_y 3 2 5)
set(_pc_open 3.919600 2.790974 6.552828)
foreach(scene none points-unflagged curves-unflagged sphere points-flagged curves-flagged)
    foreach(i RANGE 0 2)
        list(GET _pc_x ${i} _x)
        list(GET _pc_y ${i} _y)
        list(GET _pc_open ${i} _open)
        if(scene STREQUAL "sphere" OR scene STREQUAL "points-flagged" OR scene STREQUAL "curves-flagged")
            set(_want 0.0)
        else()
            set(_want ${_open})
        endif()
        pc_probe(PointsCurves_Shadow-${scene}_x${_x}y${_y} pc-shadow-${scene} ${_x} ${_y} 1e-4 ${_want})
    endforeach()
endforeach()

# CPoints::prep() scaled a moving Points' shutter-close varying widths through parameters[numPoints] (a loop index reused): on a tree that has
# the defect the close key is not scaled and the radius never reaches the probed pixel (it reads 0; it should read about 0.19).
pc_probe(PointsCurves_PointsPrep_MovingVaryingWidth_x6y4 pc-points-motion-width 6 4 0.08 0.1875)
pc_probe(PointsCurves_PointsPrep_MovingVaryingWidth_x1y4 pc-points-motion-width 1 4 0.08 0.2031)

# GitHub #258: a Curves primitive with neither "width" nor "constantwidth" renders as "constantwidth" [1] (RISpec 3.2) instead of crashing, on
# the three camera hiders, linear and cubic.
foreach(hider reyes zbuffer raytrace)
    foreach(shape linear cubic)
        set(name PointsCurves_CurvesDefaultWidth-${hider}-${shape})
        add_test(NAME ${name}
            COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/${name}
                    -DHIDER=${hider} -DSHAPE=${shape} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_curve_default_width.cmake)
        set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "points_curves" ENVIRONMENT "${PC_ENV}")
        add_dependencies(points_curves_shaders orender file openrender_shaders)
    endforeach()
endforeach()
