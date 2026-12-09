# Geometry_NoHiderShadingNames (spec 031, FR-001, SC-003, US2 AS1): no file under src/ri/geometry/ names a hider, the
# shading context, the renderer core or the Scene Interface context class, in code or in a comment.
#
#   cmake -DGEOMETRY_DIR=<src/ri/geometry> -P check_geometry_no_names.cmake
#
# The banned identifiers are matched as whole identifiers (so `CRendererContext` is not a `CRenderer` hit):
#   CReyes CStochastic CZbuffer CRaytracer CPhotonHider CHider CShadingContext IShadingProducer CRenderer
#   CRendererContext CRiInterface
# No exception: blobbyRepeller.cpp's depth-file lookup, the last one (spec 031 FR-016), goes through the Geometry
# host since GitHub #27. Every offending file:line is printed. Red on the starting tree: about 300
# lines in 44 files, most of them comments (tasks T084 rewrites those).
if(NOT GEOMETRY_DIR OR NOT IS_DIRECTORY "${GEOMETRY_DIR}")
    message(FATAL_ERROR "GEOMETRY_DIR is not a directory: '${GEOMETRY_DIR}'")
endif()

set(_banned CReyes CStochastic CZbuffer CRaytracer CPhotonHider CHider CShadingContext IShadingProducer CRenderer CRendererContext CRiInterface)

file(GLOB_RECURSE _files "${GEOMETRY_DIR}/*")
list(SORT _files)

set(_offences "")
set(_offending_lines 0)
foreach(_f IN LISTS _files)
    if(IS_DIRECTORY "${_f}")
        continue()
    endif()
    file(STRINGS "${_f}" _lines)
    set(_n 0)
    foreach(_line IN LISTS _lines)
        math(EXPR _n "${_n} + 1")
        string(REGEX MATCHALL "[A-Za-z_][A-Za-z0-9_]*" _words "${_line}")
        foreach(_w IN LISTS _words)
            list(FIND _banned "${_w}" _i)
            if(_i EQUAL -1)
                continue()
            endif()
            list(APPEND _offences "${_f}:${_n}: ${_w}")
            math(EXPR _offending_lines "${_offending_lines} + 1")
        endforeach()
    endforeach()
endforeach()

if(_offences)
    list(LENGTH _offences _count)
    foreach(_o IN LISTS _offences)
        message(STATUS "VIOLATION ${_o}")
    endforeach()
    message(FATAL_ERROR "Geometry_NoHiderShadingNames: ${_count} banned identifier(s) under ${GEOMETRY_DIR}")
endif()
message(STATUS "Geometry_NoHiderShadingNames: no banned identifier under ${GEOMETRY_DIR}")
