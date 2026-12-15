# GitHub #144: an implicit surface (Geometry "implicit") is evaluated in its own object space. The plug-in's field, its bounds and the hit
# normal are object-space quantities, so the raytrace hider carries the ray into the object's space (the way a DSO object does) before it
# marches the field, whatever the object's transform. Included from CMakeLists.txt.
#
# The surface is the plug-in fixture of tests/plugins/implicit (|P| - 1, a unit sphere, bounds +-1.2). Every scene is raytrace, 16 x 16,
# one thread, no jitter, one sample per pixel, Surface "constant" with Color 1 0 0, so a pixel is 1 0 0 with alpha 1 where the surface
# is hit and 0 0 0 with alpha 0 where it is not (fov 40, so a pixel is tan(20 deg) / 8 of the distance to the eye wide, at the centre).
#   translate  the camera is moved back by 5 and the object stays at the world origin: the unit sphere is 5 away. (8, 8) and (4, 8) are
#              inside its silhouette, (2, 8) and (0, 0) outside it.
#   scale      the world block is Translate 0 0 5, Scale 1.5 0.5 1: an ellipsoid with half axes 1.5, 0.5 and 1 (a transform with no single
#              scale factor). (8, 8), (12, 8) and (8, 9) hit; (15, 8) and (8, 11) are outside it.
#   motion     MotionBegin moves the sphere from x = -2 to x = 2 over the shutter, 5 away. With no jitter the centre ray's time is 0.5
#              (the sphere is at x = 0): (8, 8) hits, (1, 8), where the sphere is at the start of the shutter, does not.
set(IMPOBJ_SCRATCH ${CMAKE_BINARY_DIR}/tests/visual/implicitobjectspace)
file(MAKE_DIRECTORY ${IMPOBJ_SCRATCH})
set(_io_geom "Geometry \"implicit\" \"string file\" [\"$<TARGET_FILE_NAME:plugin_implicit_good>\"]")

# <case>:<camera lines>:<world transform lines>
set(_io_scene_translate_camera "Translate 0 0 5\n")
set(_io_scene_translate_world "")
set(_io_scene_translate_shutter "")
set(_io_scene_scale_camera "")
set(_io_scene_scale_world "    Translate 0 0 5\n    Scale 1.5 0.5 1\n")
set(_io_scene_scale_shutter "")
set(_io_scene_motion_camera "")
set(_io_scene_motion_world "    MotionBegin [0 1]\n      Translate -2 0 5\n      Translate 2 0 5\n    MotionEnd\n")
set(_io_scene_motion_shutter "Shutter 0 1\n")

# <case>:<x>:<y>:<hit 1|0>
set(_io_probes
    "translate:8:8:1" "translate:4:8:1" "translate:2:8:0" "translate:0:0:0"
    "scale:8:8:1" "scale:12:8:1" "scale:8:9:1" "scale:15:8:0" "scale:8:11:0"
    "motion:8:8:1" "motion:1:8:0")

foreach(_io_probe ${_io_probes})
    string(REPLACE ":" ";" _io_parts ${_io_probe})
    list(GET _io_parts 0 _io_case)
    list(GET _io_parts 1 _io_x)
    list(GET _io_parts 2 _io_y)
    list(GET _io_parts 3 _io_hit)
    if(_io_hit)
        set(_io_want 1 0 0 1)
    else()
        set(_io_want 0 0 0 0)
    endif()
    set(_io_name ImplicitObjectSpace_${_io_case}_${_io_x}_${_io_y})
    # one scene and one image per probe: the tests may run in parallel
    file(GENERATE OUTPUT ${IMPOBJ_SCRATCH}/${_io_name}.rib CONTENT
"##RenderMan RIB-Structure 1.0
# GitHub #144, written by implicit-objectspace-scenes.cmake.
version 3.03
Hider \"raytrace\" \"jitter\" [0]
Option \"searchpath\" \"procedural\" [\"$<TARGET_FILE_DIR:plugin_implicit_good>\"]
Option \"limits\" \"numthreads\" [1]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Quantize \"rgba\" 0 0 0 0
Display \"${_io_name}.tif\" \"file\" \"rgba\"
Format 16 16 1
Projection \"perspective\" \"fov\" [40]
Clipping 0.1 100
${_io_scene_${_io_case}_shutter}${_io_scene_${_io_case}_camera}WorldBegin
  AttributeBegin
    Surface \"constant\"
    Color 1 0 0
${_io_scene_${_io_case}_world}    ${_io_geom}
  AttributeEnd
WorldEnd
")
    add_test(NAME ${_io_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${IMPOBJ_SCRATCH}/${_io_name}.rib ${_io_name}.tif ${_io_x} ${_io_y} 0.001 ${_io_want}
        WORKING_DIRECTORY ${IMPOBJ_SCRATCH})
    set_tests_properties(${_io_name} PROPERTIES TIMEOUT 120 LABELS "visual;regression;implicit_hit" ENVIRONMENT "${VISUAL_ENV}"
        DEPENDS orender)
endforeach()
