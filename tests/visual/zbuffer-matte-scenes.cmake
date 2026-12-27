# GitHub #364: the zbuffer hider's matte branch (zbufferQuad.h's recordPixel, zbufferPoint.h) zeroed the sample's depth, red and
# green and left blue stale. Two separate claims, each for quads and for points, read back as one pixel of a 8 x 8 float image
# (examples/rib/tests/zbuffer-matte-*.rib; the zbuffer hider is opaque-only: a covered pixel has alpha 1, a matte one alpha 0 since GitHub #367, as matte-points-zbuffer):
#   *-blue:  a matte primitive drawn over a blue one must leave (0 0 0), not the blue the sample held before
#   *-depth: a nearer green primitive drawn after a matte one must still be visible: the matte must keep its depth, not zero it
#   quad-depth-reverse: the control, the same two primitives in the other draw order (green in either order)
# Included from CMakeLists.txt after camerahitmode-scenes.cmake, which defines VISUAL_ENV and test_pixel_probe's scratch rule.
macro(add_zbuffer_matte_probe NAME R G B A)
    set(_zm_scratch ${CMAKE_BINARY_DIR}/tests/visual/zbuffer-matte-${NAME})
    file(MAKE_DIRECTORY ${_zm_scratch})
    add_test(NAME ZbufferMatte_${NAME}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/zbuffer-matte-${NAME}.rib
                zbuffer-matte-${NAME}.tif 4 4 0.00001 ${R} ${G} ${B} ${A}
        WORKING_DIRECTORY ${_zm_scratch})
    set_tests_properties(ZbufferMatte_${NAME} PROPERTIES
        TIMEOUT 30 LABELS "visual;regression" ENVIRONMENT "${VISUAL_ENV}" DEPENDS orender)
endmacro()
add_zbuffer_matte_probe(quad-blue 0 0 0 0)
add_zbuffer_matte_probe(quad-depth 0 1 0 1)
add_zbuffer_matte_probe(quad-depth-reverse 0 1 0 1)
add_zbuffer_matte_probe(points-blue 0 0 0 0)
add_zbuffer_matte_probe(points-depth 0 1 0 1)
