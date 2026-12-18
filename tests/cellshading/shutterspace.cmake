# GitHub #278 (coordinate systems at the shading time): analytic pixel probes. One pixel of an orthographic frame covers x in [-1, 1]; a plane (object
# motion) or the camera (camera motion) sweeps 2 units over the shutter, and cell_space_surface writes the x of the shaded point in "object", "shader" and
# "world" space (plus 10) into R, G and B. A moving space carries its pattern with it, so the pixel is the time average:
#   object motion: R = G = 9 (-1 + 10), B = 10 (the world is static)      camera motion: R = G = B = 11 (+1 + 10)
# Tolerance 0.2: the shutter-time sampling noise is about 0.04 at 16 x 16 samples; the unfixed value differs by 1. Reyes `hits` is not a control: a moving grid is
# shaded at time 0 and at time 1 (CReyes::shadeGrid's second stage) and the rasterizer interpolates the colour, so on the unfixed tree the time-1 stage reads the
# time-0 matrices and the pattern stays fixed in the world (10), exactly as on the other three; the fix changes reyes `hits` for such frames too.
set(_cell_sp_dir ${CMAKE_CURRENT_BINARY_DIR}/work/shutterspace)
file(MAKE_DIRECTORY ${_cell_sp_dir})
set(_cell_sp_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _cell_sp_formats slo)
endif()
foreach(_motion object camera)
    if(_motion STREQUAL "object")
        set(_want 9 9 10)
    else()
        set(_want 11 11 11)
    endif()
    foreach(_fmt ${_cell_sp_formats})
        foreach(_mode reyes-cells reyes-hits raytrace-cells raytrace-hits)
            set(_t ShutterSpace_${_motion}_${_mode}_${_fmt})
            set(_scene space-${_motion}-${_mode}-${_fmt})
            file(MAKE_DIRECTORY ${_cell_sp_dir}/${_t})
            add_test(NAME ${_t}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${_scene}.rib ${_scene}.tif 0 0 0.2 ${_want}
                WORKING_DIRECTORY ${_cell_sp_dir}/${_t})
            set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "cellshading;shading_parity;visual" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
        endforeach()
    endforeach()
endforeach()

# GitHub #285: the same frames, with the origin of each space written as a parameter default (cell_space_default_surface). The origin of a moving space moves
# the other way from a point that is fixed in the frame, so the pixel is the time average of +-1 (the surface's x is 0 at the pixel centre):
#   object motion: G = 11 (0 + 1 + 10), B = 10 (the world is static)      camera motion: G = B = 9 (-1 + 10)
# R is the "object" default, which is not in this test's scope: an object does not exist when a shader is bound, so the renderer converts it with
# the identity and R stays 10 in every frame (a separate issue, #292). The control is the same quantity written in the body with transform()
# (the ShutterSpace_ tests above, which pass since #278).
foreach(_motion object camera)
    if(_motion STREQUAL "object")
        set(_want 10 11 10)
    else()
        set(_want 10 9 9)
    endif()
    foreach(_fmt ${_cell_sp_formats})
        foreach(_mode reyes-cells reyes-hits raytrace-cells raytrace-hits)
            set(_t ShutterSpaceDefault_${_motion}_${_mode}_${_fmt})
            set(_scene space-default-${_motion}-${_mode}-${_fmt})
            file(MAKE_DIRECTORY ${_cell_sp_dir}/${_t})
            add_test(NAME ${_t}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${_scene}.rib ${_scene}.tif 0 0 0.2 ${_want}
                WORKING_DIRECTORY ${_cell_sp_dir}/${_t})
            set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "cellshading;shading_parity;visual" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
        endforeach()
    endforeach()
endforeach()

# GitHub #285, a light: the position of a light is a default in its own "shader" space. A light has no transform motion in this tree (it reads only
# its xform's `from`), so only camera motion moves it: it sits at the world origin, which is at x = -2 t in camera space, and the pixel is 9 (the
# same frame as the camera tests above; the light's Cl carries the x of the default, plus 10).
foreach(_fmt ${_cell_sp_formats})
    foreach(_mode reyes-cells reyes-hits raytrace-cells raytrace-hits)
        set(_t ShutterSpaceLight_camera_${_mode}_${_fmt})
        set(_scene space-light-camera-${_mode}-${_fmt})
        file(MAKE_DIRECTORY ${_cell_sp_dir}/${_t})
        add_test(NAME ${_t}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${_scene}.rib ${_scene}.tif 0 0 0.2 9 9 9
            WORKING_DIRECTORY ${_cell_sp_dir}/${_t})
        set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "cellshading;shading_parity;visual" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
    endforeach()
endforeach()

# GitHub #294, an ambient light: the frame is the one of the light tests above (camera motion, the light at the world origin, which is at x = -2 t in camera space),
# and the light's Cl carries the x of the default plus 10, so the pixel read by ambient() is the time average, 9 (10 when the default is read at shutter open).
foreach(_fmt ${_cell_sp_formats})
    foreach(_mode reyes-cells reyes-hits raytrace-cells raytrace-hits)
        set(_t ShutterSpaceLight294_ambient_${_mode}_${_fmt})
        set(_scene ambient-camera-${_mode}-${_fmt})
        file(MAKE_DIRECTORY ${_cell_sp_dir}/${_t})
        add_test(NAME ${_t}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${_scene}.rib ${_scene}.tif 0 0 0.2 9 9 9
            WORKING_DIRECTORY ${_cell_sp_dir}/${_t})
        set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "cellshading;shading_parity;visual" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
    endforeach()
endforeach()
