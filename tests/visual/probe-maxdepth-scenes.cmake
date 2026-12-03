# GitHub #288: Option "trace" "maxdepth" limits the single-ray probes (the float trace(), visibility(), the probes of occlusion() and
# indirectdiffuse(), ITracer::occluded) as it limits the bundles. Included from CMakeLists.txt after light-globals-scenes.cmake. The probe
# shaders are test-only, compiled into the build tree for both formats and found through a SHADERS path that lists their directory
# first; the scenes are written into the build tree. Every scene is raytrace, one thread, camerahits "hits".
#   ProbeDepth_total_*   a 2 x 2 frame inside a mirror sphere (radius 3), a surface calling every probe and the bundle forms; the rays
#                        traced ("Total Traced") at maxdepth 0, 1 and 2. At maxdepth 0 only the 4 camera rays are traced: the camera's
#                        rays are not probes of a shader and are never refused.
#   ProbeDepth_cache_*   an occlusion() lookup with the irradiance cache on (maxerror 0.6, the default) at maxdepth 0, where its probes are refused: the
#                        samples it takes equal those of the same scene with the cache off, so no record was kept (a kept record would
#                        answer the later points of the batch).

set(PROBEDEPTH_DIR ${CMAKE_CURRENT_BINARY_DIR}/probedepth)
file(MAKE_DIRECTORY ${PROBEDEPTH_DIR})
set(_pd_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _pd_formats slo)
endif()
set(_pd_outputs "")
foreach(_pd_name probe_depth_mix probe_depth_occ)
    set(_pd_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_pd_name}.sl)
    foreach(_pd_fmt ${_pd_formats})
        set(_pd_jit "")
        if(_pd_fmt STREQUAL "slo")
            set(_pd_jit -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${PROBEDEPTH_DIR}/${_pd_name}.${_pd_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_pd_sl} -DOUT=${PROBEDEPTH_DIR}/${_pd_name}.${_pd_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_pd_jit}
                    -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_pd_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${PROBEDEPTH_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _pd_outputs ${PROBEDEPTH_DIR}/${_pd_name}.${_pd_fmt})
    endforeach()
endforeach()
add_custom_target(probedepth_shaders ALL DEPENDS ${_pd_outputs})
add_dependencies(probedepth_shaders openrender_shaders)

set(_pd_env "${VISUAL_ENV}")
list(TRANSFORM _pd_env REPLACE "^SHADERS=(.*)$" "SHADERS=${PROBEDEPTH_DIR}:\\1")

set(_pd_scratch ${CMAKE_BINARY_DIR}/tests/visual/probedepth)
file(MAKE_DIRECTORY ${_pd_scratch})

# The rays traced ("Total Traced") by maxdepth, the same for .rslo and .slo: at maxdepth 0 the 4 camera rays only; at 1 and 2 the camera
# rays, the bundle rays and the probes of the shading levels the limit admits (a probe made at the maximum depth is refused)
set(_pd_expect_0 4)
set(_pd_expect_1 44)
set(_pd_expect_2 158)

foreach(_pd_fmt ${_pd_formats})
    foreach(_pd_md 0 1 2)
        set(_pd_tag total_${_pd_fmt}_md${_pd_md})
        file(GENERATE OUTPUT ${_pd_scratch}/${_pd_tag}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #288, written by probe-maxdepth-scenes.cmake.
version 3.03
Hider \"raytrace\" \"jitter\" [0]
Option \"shadingrate\" \"string camerahits\" [\"hits\"]
Option \"shaderformat\" \"default\" [\"${_pd_fmt}\"]
Option \"limits\" \"numthreads\" [1]
Option \"trace\" \"int maxdepth\" [${_pd_md}]
Option \"statistics\" \"endofframe\" [2]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Display \"${_pd_tag}.tif\" \"file\" \"rgba\"
Format 2 2 1
Projection \"perspective\" \"fov\" 30
WorldBegin
  Attribute \"visibility\" \"int specular\" [1]
  Attribute \"visibility\" \"int transmission\" [1]
  Attribute \"visibility\" \"int diffuse\" [1]
  Surface \"probe_depth_mix\"
  Sphere 3 -3 3 360
WorldEnd
")
        add_test(NAME ProbeDepth_${_pd_tag}
            COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DMODE=total -DRIB=${_pd_scratch}/${_pd_tag}.rib -DEXPECT=${_pd_expect_${_pd_md}}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/probe_maxdepth_check.cmake
            WORKING_DIRECTORY ${_pd_scratch})
        set_tests_properties(ProbeDepth_${_pd_tag} PROPERTIES TIMEOUT 120 LABELS "visual;regression;probe_depth" ENVIRONMENT "${_pd_env}" DEPENDS orender)
    endforeach()

    foreach(_pd_cache on off)
        # the cache is on by default (maxerror 0.6); "off" is maxerror 0, where every lookup takes a sample
        set(_pd_maxerror 0.6)
        if(_pd_cache STREQUAL "off")
            set(_pd_maxerror 0)
        endif()
        set(_pd_irr "  Attribute \"irradiance\" \"float maxerror\" [${_pd_maxerror}]
")
        file(GENERATE OUTPUT ${_pd_scratch}/cache_${_pd_fmt}_${_pd_cache}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #288, written by probe-maxdepth-scenes.cmake: occlusion() at maxdepth 0, cache ${_pd_cache}.
version 3.03
Hider \"raytrace\" \"jitter\" [0]
Option \"shadingrate\" \"string camerahits\" [\"hits\"]
Option \"shaderformat\" \"default\" [\"${_pd_fmt}\"]
Option \"limits\" \"numthreads\" [1]
Option \"trace\" \"int maxdepth\" [0]
Option \"statistics\" \"endofframe\" [3]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Display \"cache_${_pd_fmt}_${_pd_cache}.tif\" \"file\" \"rgba\"
Format 16 16 1
Projection \"perspective\" \"fov\" 30
Translate 0 0 6
WorldBegin
  Attribute \"visibility\" \"int diffuse\" [1]
  AttributeBegin
${_pd_irr}    Surface \"probe_depth_occ\"
    Patch \"bilinear\" \"P\" [-4 -4 0  4 -4 0  -4 4 0  4 4 0]
  AttributeEnd
  AttributeBegin
    Surface \"constant\"
    Translate 0 0 -1.5
    Sphere 0.8 -0.8 0.8 360
  AttributeEnd
WorldEnd
")
    endforeach()
    add_test(NAME ProbeDepth_cache_${_pd_fmt}
        COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DMODE=samples_equal -DRIB=${_pd_scratch}/cache_${_pd_fmt}_on.rib
                -DRIB2=${_pd_scratch}/cache_${_pd_fmt}_off.rib -P ${CMAKE_CURRENT_SOURCE_DIR}/probe_maxdepth_check.cmake
        WORKING_DIRECTORY ${_pd_scratch})
    set_tests_properties(ProbeDepth_cache_${_pd_fmt} PROPERTIES TIMEOUT 120 LABELS "visual;regression;probe_depth" ENVIRONMENT "${_pd_env}" DEPENDS orender)
endforeach()
