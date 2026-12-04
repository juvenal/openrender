# GitHub #291: shading must not depend on the scene's scale. The fallback of Ng to N = (0,1,0) (and the area-light sampler's) tested |Ng|^2
# against an absolute 1e-12, and |Ng|^2 = |dPdu x dPdv|^2 grows with the fourth power of the size, so a patch under about 1 mm fell back
# and a small object rendered in two flat tones. Included from CMakeLists.txt after probe-maxdepth-scenes.cmake.
#
# Every test renders one scene at two scales, the camera distance scaled with it, and compares the two images with test_hider_parity (the
# 8 x 8 block-average metric, threshold SMALLSCALE_THRESHOLD): the images must be the same. The scenes are written into the build tree.
#   SmallScale_<shape>_<hider>    shape: sphere (a quadric), octahedron (PointsPolygons without N) or subdiv (the octahedron as a
#                                 Catmull-Clark SubdivisionMesh); hider: reyes, zbuffer, raytrace. The small object has radius 1e-4.

set(SMALLSCALE_THRESHOLD 3)
set(_ss_dir ${CMAKE_BINARY_DIR}/tests/visual/smallscale)
file(MAKE_DIRECTORY ${_ss_dir})

set(_ss_octa_points "0 0 1  1 0 0  0 1 0  -1 0 0  0 -1 0  0 0 -1")

function(_ss_points scale out)
    string(REPLACE " " ";" _l "${_ss_octa_points}")
    set(_r "")
    foreach(_v IN LISTS _l)
        if(_v STREQUAL "")
            continue()
        endif()
        # the scale is a decimal literal: 1 or 0.0001, so a product of 0, 1 or -1 with it is spelled by hand
        if(_v STREQUAL "0")
            list(APPEND _r "0")
        elseif(_v STREQUAL "1")
            list(APPEND _r "${scale}")
        else()
            list(APPEND _r "-${scale}")
        endif()
    endforeach()
    string(REPLACE ";" " " _r "${_r}")
    set(${out} "${_r}" PARENT_SCOPE)
endfunction()

foreach(_ss_shape sphere octahedron subdiv)
    foreach(_ss_hider reyes zbuffer raytrace)
        foreach(_ss_size ref tiny)
            if(_ss_size STREQUAL "tiny")
                set(_scale 0.0001)
                set(_dist 0.0005)
            else()
                set(_scale 1)
                set(_dist 5)
            endif()
            _ss_points(${_scale} _pts)
            if(_ss_shape STREQUAL "sphere")
                set(_geo "Sphere ${_scale} -${_scale} ${_scale} 360")
            endif()
            if(_ss_shape STREQUAL "octahedron")
                set(_geo "PointsPolygons [3 3 3 3 3 3 3 3] [0 1 2  0 2 3  0 3 4  0 4 1  5 2 1  5 3 2  5 4 3  5 1 4] \"P\" [${_pts}]")
            elseif(_ss_shape STREQUAL "subdiv")
                set(_geo "SubdivisionMesh \"catmull-clark\" [3 3 3 3 3 3 3 3] [0 1 2  0 2 3  0 3 4  0 4 1  5 2 1  5 3 2  5 4 3  5 1 4] [\"interpolateboundary\"] [0 0] [] [] \"P\" [${_pts}]")
            endif()
            set(_name ${_ss_shape}_${_ss_hider}_${_ss_size})
            file(GENERATE OUTPUT ${_ss_dir}/${_name}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #291, written by small-scale-scenes.cmake.
version 3.03
Hider \"${_ss_hider}\"
Option \"limits\" \"numthreads\" [1]
Display \"${_name}.tif\" \"file\" \"rgb\"
Format 128 128 1
PixelSamples 2 2
Projection \"perspective\" \"fov\" [30]
Translate 0 0 ${_dist}
WorldBegin
  LightSource \"distantlight\" 1 \"from\" [1 1 -1] \"to\" [0 0 0] \"intensity\" [1]
  Surface \"plastic\"
  ${_geo}
WorldEnd
")
        endforeach()
        set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/smallscale-${_ss_shape}-${_ss_hider})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME SmallScale_${_ss_shape}_${_ss_hider}
            COMMAND test_hider_parity $<TARGET_FILE:orender>
                ${_ss_dir}/${_ss_shape}_${_ss_hider}_ref.rib ${_ss_shape}_${_ss_hider}_ref.tif
                ${_ss_dir}/${_ss_shape}_${_ss_hider}_tiny.rib ${_ss_shape}_${_ss_hider}_tiny.tif
                ${SMALLSCALE_THRESHOLD}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(SmallScale_${_ss_shape}_${_ss_hider} PROPERTIES
            TIMEOUT 120
            LABELS "smallscale;regression"
            ENVIRONMENT "${VISUAL_ENV}"
            DEPENDS orender)
    endforeach()
endforeach()

# A bound area light's emitter point takes N = Ng (CHider::sampleEmitters, areaLights.cpp) and that had the same absolute test, so the emitter's
# normal, which the shader's cosine reads (spec 057: the shader owns the cosine and 1/r^2, intensity is per unit area), was (0,1,0) for an
# emitter under about 1 mm. The scene: a quad emitter facing a receiver plane, the camera at the origin; a `Scale` after WorldBegin multiplies
# every length by the scale about the camera, so the picture is the same at any scale (the irradiance, intensity * area / r^2, is scale-free).
#   SmallScale_arealight_reyes
foreach(_ss_size ref tiny)
    if(_ss_size STREQUAL "tiny")
        set(_ss_scale "Scale 0.0001 0.0001 0.0001")
    else()
        set(_ss_scale "")
    endif()
    set(_name arealight_reyes_${_ss_size})
    file(GENERATE OUTPUT ${_ss_dir}/${_name}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #291, written by small-scale-scenes.cmake.
version 3.03
Hider \"reyes\"
Option \"limits\" \"numthreads\" [1]
Display \"${_name}.tif\" \"file\" \"rgb\"
Format 128 128 1
PixelSamples 2 2
Projection \"perspective\" \"fov\" [30]
WorldBegin
  ${_ss_scale}
  AttributeBegin
    Attribute \"arealight\" \"int samples\" [16]
    AreaLightSource \"arealight\" 1 \"float intensity\" [6]
    Surface \"constant\"
    Polygon \"P\" [-0.4 0.6 3  0.4 0.6 3  0.4 1.4 3  -0.4 1.4 3]
  AttributeEnd
  Illuminate 1 1
  Surface \"plastic\"
  Polygon \"P\" [-4 -4 5  4 -4 5  4 4 5  -4 4 5]
WorldEnd
")
endforeach()
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/smallscale-arealight-reyes)
add_test(NAME SmallScale_arealight_reyes
    COMMAND test_hider_parity $<TARGET_FILE:orender>
        ${_ss_dir}/arealight_reyes_ref.rib arealight_reyes_ref.tif
        ${_ss_dir}/arealight_reyes_tiny.rib arealight_reyes_tiny.tif
        ${SMALLSCALE_THRESHOLD}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/visual/smallscale-arealight-reyes)
set_tests_properties(SmallScale_arealight_reyes PROPERTIES
    TIMEOUT 120
    LABELS "smallscale;regression"
    ENVIRONMENT "${VISUAL_ENV}"
    DEPENDS orender)
