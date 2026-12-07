# GitHub #282: a ray that crossed a bilinear quad exactly on its edge missed the quad, and where two quads share the edge it
# missed both and passed through a closed surface. The three bilinear intersectors (CPolygonQuad, CBilinearPatch and the
# tessellation's intersectQuadsBilin) accepted a root only strictly inside the quad (0 < u, v < 1). The acceptance is now
# closed (0 <= u, v <= 1), as the triangle intersector and the CSG crossing counts already were: an edge belongs to the quads
# that own it, and a ray through a shared edge reports one hit (the nearer of the two equal ones). Included from CMakeLists.txt
# after zerodir-scenes.cmake, whose probe shader and SHADERS path it reuses.
#
#   SharedEdge282_<case>_<hider>_<fmt>   the frame, the receiver disk and the probe of ZeroDir156_*: one ray from the disk's P
#                                        along +x, at z = 0 exactly, and a half-opaque sheet (transmission visible) at x = 1
#                                        made of two quads whose shared edge is the line z = 0, which is where the ray crosses it.
#                                        One hit reads 0.5;
#                                        a miss reads 1; two hits counted would read 0.25.
#       pm-<r>          PointsPolygons of two quads (CPolygonQuad); the second quad's vertex list is started at its r-th corner
#                       (r = 0 to 3), and pm-rev<r> lists it in the opposite winding, so the shared edge takes every relative
#                       parametrisation the two quads can give it
#       poly-pair       two Polygon statements
#       bilinear-mesh   PatchMesh "bilinear" of two patches (CBilinearPatch) sharing the edge
#       bicubic-seam    Patch "bicubic" (a CTesselationPatch, intersectQuadsBilin) whose centre grid line is the ray's path
#       edge-lo         one quad that ends at the ray (z from -3 to 0): the boundary edge of an open surface belongs to it
#       edge-hi         one quad that starts at the ray (z from 0 to 3)
#       off-seam        controls: the same sheets with the ray at z = 0.5, 0.5 on every tree
#       visibility-seam the pm-0 sheet, opaque and flagged, visibility(): 0 (the ray is occluded)

set(SE282_DIR ${CMAKE_CURRENT_BINARY_DIR}/sharededge282)
file(MAKE_DIRECTORY ${SE282_DIR})

set(_s_env "${VISUAL_ENV}")
list(TRANSFORM _s_env REPLACE "^SHADERS=(.*)$" "SHADERS=${ZD156_DIR}:\\1")

# the sheets, in world space (the camera only translates in z); points 0 to 5 of the pointspolygons are
# (1,-3,-3) (1,-3,0) (1,3,0) (1,3,-3) (1,-3,3) (1,3,3)
set(_s_pm_pts "\"P\" [1 -3 -3  1 -3 0  1 3 0  1 3 -3  1 -3 3  1 3 3]")
# quad A is always 0 1 2 3; quad B is 1 4 5 2 started at corner r, or listed backwards
set(_s_pm_0 "PointsPolygons [4 4] [0 1 2 3  1 4 5 2] ${_s_pm_pts}")
set(_s_pm_1 "PointsPolygons [4 4] [0 1 2 3  4 5 2 1] ${_s_pm_pts}")
set(_s_pm_2 "PointsPolygons [4 4] [0 1 2 3  5 2 1 4] ${_s_pm_pts}")
set(_s_pm_3 "PointsPolygons [4 4] [0 1 2 3  2 1 4 5] ${_s_pm_pts}")
set(_s_pm_rev0 "PointsPolygons [4 4] [0 1 2 3  2 5 4 1] ${_s_pm_pts}")
set(_s_pm_rev1 "PointsPolygons [4 4] [0 1 2 3  1 2 5 4] ${_s_pm_pts}")
set(_s_pm_rev2 "PointsPolygons [4 4] [0 1 2 3  4 1 2 5] ${_s_pm_pts}")
set(_s_pm_rev3 "PointsPolygons [4 4] [0 1 2 3  5 4 1 2] ${_s_pm_pts}")
set(_s_poly_pair "Polygon \"P\" [1 -3 -3  1 -3 0  1 3 0  1 3 -3]\n    Polygon \"P\" [1 -3 0  1 -3 3  1 3 3  1 3 0]")
set(_s_bilinear_mesh "PatchMesh \"bilinear\" 3 \"nonperiodic\" 2 \"nonperiodic\" \"P\" [1 -3 -3  1 -3 0  1 -3 3  1 3 -3  1 3 0  1 3 3]")
set(_s_bicubic_seam "Patch \"bicubic\" \"P\" [1 -3 -3  1 -1 -3  1 1 -3  1 3 -3  1 -3 -1  1 -1 -1  1 1 -1  1 3 -1  1 -3 1  1 -1 1  1 1 1  1 3 1  1 -3 3  1 -1 3  1 1 3  1 3 3]")
set(_s_edge_lo "Polygon \"P\" [1 -3 -3  1 -3 0  1 3 0  1 3 -3]")
set(_s_edge_hi "Polygon \"P\" [1 -3 0  1 -3 3  1 3 3  1 3 0]")

# case: name | sheet | receiver height | mode | opacity | want
set(_s_cases
    "pm-0|pm_0|0|transmission|0.5|0.5"
    "pm-1|pm_1|0|transmission|0.5|0.5"
    "pm-2|pm_2|0|transmission|0.5|0.5"
    "pm-3|pm_3|0|transmission|0.5|0.5"
    "pm-rev0|pm_rev0|0|transmission|0.5|0.5"
    "pm-rev1|pm_rev1|0|transmission|0.5|0.5"
    "pm-rev2|pm_rev2|0|transmission|0.5|0.5"
    "pm-rev3|pm_rev3|0|transmission|0.5|0.5"
    "poly-pair|poly_pair|0|transmission|0.5|0.5"
    "bilinear-mesh|bilinear_mesh|0|transmission|0.5|0.5"
    "bicubic-seam|bicubic_seam|0|transmission|0.5|0.5"
    "edge-lo|edge_lo|0|transmission|0.5|0.5"
    "edge-hi|edge_hi|0|transmission|0.5|0.5"
    "visibility-seam|pm_0|0|visibility|1|0"
    "off-seam-pm|pm_0|0.5|transmission|0.5|0.5"
    "off-seam-bicubic|bicubic_seam|0.5|transmission|0.5|0.5")

foreach(_h raytrace reyes)
    foreach(_f ${_z_formats})
        foreach(_c ${_s_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _sheet)
            list(GET _p 2 _zoff)
            list(GET _p 3 _mode)
            list(GET _p 4 _opacity)
            list(GET _p 5 _want)
            set(_scene ${_name}_${_h}_${_f})
            # an off-seam control lifts the receiver disk (and so the ray's start) to z = zoff; the sheets keep their exact seams
            file(WRITE ${SE282_DIR}/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #282, written by shared-edge-scenes.cmake.
version 3.03
Hider \"${_h}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 8 8 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Surface \"zerodir156_probe\" \"float dx\" [3] \"float dy\" [0] \"float dz\" [0] \"string mode\" [\"${_mode}\"]
    Disk ${_zoff} 30 360
  AttributeEnd
  AttributeBegin
    Attribute \"visibility\" \"int transmission\" [1]
    Opacity ${_opacity} ${_opacity} ${_opacity}
    Surface \"constant\"
    ${_s_${_sheet}}
  AttributeEnd
WorldEnd
")
            set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/sharededge282/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME SharedEdge282_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${SE282_DIR}/${_scene}.rib ${_scene}.tif 4 4 0.000001 ${_want} ${_want} ${_want}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(SharedEdge282_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120
                LABELS "visual;regression;shading_parity;sharededge282" ENVIRONMENT "${_s_env}" DEPENDS orender)
            if(_f STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
                set_tests_properties(SharedEdge282_${_name}_${_h}_${_f} PROPERTIES DISABLED TRUE)
            endif()
        endforeach()
    endforeach()
endforeach()
