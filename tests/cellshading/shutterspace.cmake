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
