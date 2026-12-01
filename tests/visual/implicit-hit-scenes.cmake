# GitHub #119: an implicit-surface (Geometry "implicit") ray hit is shaded 2-D with a local tangent frame: it has the ray's footprint as
# du, dv, Du(P), Dv(P) and area(P), its u, v, s, t are 0 (no global parametrisation, RISpec 3.2 section 5), its time is the ray's, and it
# honours specularhitmode at depth >= 1. Included from CMakeLists.txt. The probe shaders are test-only, compiled into the build tree for
# both formats and found through a SHADERS path that lists their directory first; the scenes are written into the build tree at generate
# time (the fixture's directory is a generator expression). Every scene is raytrace, 32 x 32, one thread, pixel (16, 16).
#
# The surface is the plug-in fixture of tests/plugins/implicit (|P| - 1, bounds +-1.2). The scenes put the eye INSIDE its unit sphere (no
# camera translate): the raytracer evaluates the field in camera space (GitHub #144), so a field surface elsewhere draws nothing. The
# centre ray meets the sphere at t = 1 with I parallel to N, so the footprint is da * t = 0.0625 (fov 90, 32 pixels, one pixel under
# camerahits "hits"; ShadingRate 1 under "cells", where an implicit surface has no cell and takes the per-hit fallback). A plastic sphere
# near the top-left corner is shaded before the implicit surface in the same frame, which leaves its u, v and derivatives in the shading
# state's buffers.
#   ImplicitHit_deriv_*   (length(Du(P)*du), length(Dv(P)*dv), area(P)) = (2.4 du, 2.4 du, (2.4 du)^2), alpha 1
#   ImplicitHit_width_*   (du, dv, u + v + s + t) = (du, du, 0), alpha 1
#                         du = k * f / 2.4 + C_EPSILON with f = 0.0625 and 2.4 the fixture's bound extent (the frame's length); the 2-D path
#                         builds du from the fast inverse square root isqrtf (algebra.h), 0.17% low per use: k = isqrtf(5.76 / (5.76 + 1e-6))
#                         * isqrtf(5.76) * 2.4 = 0.99831 * 0.41619 * 2.4, du = 0.0259689 (evaluated in float32), not the exact 0.0260427
#   ImplicitHit_time_*    (time, 0, 0) equal to the ray's time, alpha 1 (Shutter 0 1: the centre ray's time is 0.500101, as on a quadric)
#   ImplicitHit_mirror_primitive_*  the implicit surface reached by a mirror's secondary ray under specularhitmode "primitive": the
#                         attribute colour, 1 1 1, alpha 1
#   ImplicitHit_mirror_shader_*     the same under "shader": the shader runs, 0.25 0.5 0.75, alpha 1

set(IMPHIT_DIR ${CMAKE_CURRENT_BINARY_DIR}/implicithit)
file(MAKE_DIRECTORY ${IMPHIT_DIR})
set(_ih_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _ih_formats slo)
endif()
set(_ih_outputs "")
foreach(_ih_name implicit_hit_deriv implicit_hit_width implicit_hit_time implicit_hit_marked implicit_hit_mirror)
    set(_ih_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_ih_name}.sl)
    foreach(_ih_fmt ${_ih_formats})
        set(_ih_jit "")
        if(_ih_fmt STREQUAL "slo")
            set(_ih_jit -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${IMPHIT_DIR}/${_ih_name}.${_ih_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_ih_sl} -DOUT=${IMPHIT_DIR}/${_ih_name}.${_ih_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_ih_jit}
                    -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_ih_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${IMPHIT_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _ih_outputs ${IMPHIT_DIR}/${_ih_name}.${_ih_fmt})
    endforeach()
endforeach()
add_custom_target(implicithit_shaders ALL DEPENDS ${_ih_outputs})
add_dependencies(implicithit_shaders openrender_shaders)

set(_ih_env "${VISUAL_ENV}")
list(TRANSFORM _ih_env REPLACE "^SHADERS=(.*)$" "SHADERS=${IMPHIT_DIR}:\\1")

set(_ih_scratch ${CMAKE_BINARY_DIR}/tests/visual/implicithit)
file(MAKE_DIRECTORY ${_ih_scratch})
set(_ih_geom "Geometry \"implicit\" \"string file\" [\"$<TARGET_FILE_NAME:plugin_implicit_good>\"]")
foreach(_ih_fmt ${_ih_formats})
    # <case>: the probe shader, <mode>: the Option "shadingrate" "camerahits" value
    set(_ih_cases "")
    foreach(_ih_case deriv width time)
        foreach(_ih_mode cells hits)
            list(APPEND _ih_cases "${_ih_case}:${_ih_mode}")
        endforeach()
    endforeach()
    list(APPEND _ih_cases "mirror_primitive:cells" "mirror_shader:cells")
    foreach(_ih_entry ${_ih_cases})
        string(REPLACE ":" ";" _ih_parts ${_ih_entry})
        list(GET _ih_parts 0 _ih_case)
        list(GET _ih_parts 1 _ih_mode)
        if(_ih_case MATCHES "^mirror")
            set(_ih_tag ${_ih_case}_${_ih_fmt})
            if(_ih_case STREQUAL "mirror_primitive")
                set(_ih_hitmode primitive)
            else()
                set(_ih_hitmode shader)
            endif()
            # the disk at z = 0.5 reflects the centre pixel back, past the eye, to the far side of the field sphere
            set(_ih_body "  Attribute \"visibility\" \"int specular\" [1]
  AttributeBegin
    Surface \"implicit_hit_mirror\"
    Translate 0 0 0.5
    Disk 0 0.3 360
  AttributeEnd
  AttributeBegin
    Surface \"implicit_hit_marked\"
    Attribute \"shade\" \"string specularhitmode\" [\"${_ih_hitmode}\"]
    ${_ih_geom}
  AttributeEnd
")
        else()
            set(_ih_tag ${_ih_case}_${_ih_mode}_${_ih_fmt})
            set(_ih_body "  AttributeBegin
    Surface \"plastic\"
    Translate -0.45 0.45 0.7
    Sphere 0.2 -0.2 0.2 360
  AttributeEnd
  AttributeBegin
    Surface \"implicit_hit_${_ih_case}\"
    ${_ih_geom}
  AttributeEnd
")
        endif()
        set(_ih_shutter "")
        if(_ih_case STREQUAL "time")
            set(_ih_shutter "Shutter 0 1
")
        endif()
        file(GENERATE OUTPUT ${_ih_scratch}/${_ih_tag}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #119, written by implicit-hit-scenes.cmake.
version 3.03
Hider \"raytrace\" \"jitter\" [0]
Option \"shadingrate\" \"string camerahits\" [\"${_ih_mode}\"]
Option \"searchpath\" \"procedural\" [\"$<TARGET_FILE_DIR:plugin_implicit_good>\"]
Option \"shaderformat\" \"default\" [\"${_ih_fmt}\"]
Option \"limits\" \"numthreads\" [1]
Option \"trace\" \"int maxdepth\" [2]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Quantize \"rgba\" 0 0 0 0
Display \"${_ih_tag}.tif\" \"file\" \"rgba\"
Format 32 32 1
Projection \"perspective\"
Clipping 0.01 100
${_ih_shutter}WorldBegin
${_ih_body}WorldEnd
")
        # du = 0.0259689 (see the header), 2.4 du = 0.0623254, (2.4 du)^2 = 0.00388446
        if(_ih_case STREQUAL "deriv")
            set(_ih_want 0.0623254 0.0623254 0.00388446 1)
        elseif(_ih_case STREQUAL "width")
            set(_ih_want 0.0259689 0.0259689 0 1)
        elseif(_ih_case STREQUAL "time")
            set(_ih_want 0.500101 0 0 1)
        elseif(_ih_case STREQUAL "mirror_primitive")
            set(_ih_want 1 1 1 1)
        else()
            set(_ih_want 0.25 0.5 0.75 1)
        endif()
        add_test(NAME ImplicitHit_${_ih_tag}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${_ih_scratch}/${_ih_tag}.rib ${_ih_tag}.tif 16 16 0.000005 ${_ih_want}
            WORKING_DIRECTORY ${_ih_scratch})
        set_tests_properties(ImplicitHit_${_ih_tag} PROPERTIES TIMEOUT 120 LABELS "visual;regression;implicit_hit" ENVIRONMENT "${_ih_env}"
            DEPENDS orender)
        if(_ih_fmt STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
            set_tests_properties(ImplicitHit_${_ih_tag} PROPERTIES DISABLED TRUE)
        endif()
    endforeach()
endforeach()
