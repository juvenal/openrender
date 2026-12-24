# GitHub #107: `time` is shutterOpen + fraction * (shutterClose - shutterOpen), not shutterOpen + fraction / (shutterClose - shutterOpen).
# The frame's shutter is 1 to 1.5 (length 0.5, so the two agree only at length 1) and a plane sweeps it; cell_shutter_time_surface writes
# (time, dtime, time - 1) and the pixel is the time average, (1.25, 0.5, 0.25); the unfixed conversion gives (2, 0.5, 1). Tolerance 0.05:
# the shutter-time sampling noise is about 0.04 at 16 x 16 samples. Reyes and raytrace, cells and hits, the interpreter and the JIT.
set(_cell_st_dir ${CMAKE_CURRENT_BINARY_DIR}/work/shuttertime)
file(MAKE_DIRECTORY ${_cell_st_dir})
set(_cell_st_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _cell_st_formats slo)
endif()
foreach(_fmt ${_cell_st_formats})
    foreach(_mode reyes-cells reyes-hits raytrace-cells raytrace-hits)
        set(_t ShutterTime107_${_mode}_${_fmt})
        set(_scene shutter-time-${_mode}-${_fmt})
        file(MAKE_DIRECTORY ${_cell_st_dir}/${_t})
        add_test(NAME ${_t}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${_scene}.rib ${_scene}.tif 0 0 0.05 1.25 0.5 0.25
            WORKING_DIRECTORY ${_cell_st_dir}/${_t})
        set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "cellshading;shading_parity;visual" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
    endforeach()
endforeach()
