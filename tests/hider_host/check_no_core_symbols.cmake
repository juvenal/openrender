# HiderHost_NoCoreSymbols (spec 064, FR-002, R12): no hider object has an undefined CRenderer or CRendererContext symbol.
#
#   cmake -DOBJECT_DIR=<build/src/ri/CMakeFiles/ribRender_obj.dir/hiders> -P check_no_core_symbols.cmake
#
# `nm -u` over every object of OBJECT_DIR (the objects of src/ri/hiders/ in ribRender_obj; a header's references land in the including objects).
# A line names a core symbol when its mangled name begins `_ZN9CRenderer` (CRenderer's members and statics) or `_ZN16CRendererContext` (the context's); the
# match is on the length-prefixed class name, which is exact, and is the same on macOS (one more leading underscore) and on Linux. The same command is
# `nm -u <object> | grep -c '_ZN9CRenderer\|_ZN16CRendererContext'`; on the starting tree's objects it counts compositor 5, photon 2, raytracer 17, reyes 6,
# stochastic 12, zbuffer 1 (the record oracle/undefined-base-*.txt, B-8). A true core-free link needs spec 065 (DB-023): this is the check that the
# hiders' own objects name nothing of the core. An unreadable or empty OBJECT_DIR is an error, never a pass. Offences print as `VIOLATION <object>: <symbol>`.
if(NOT OBJECT_DIR OR NOT IS_DIRECTORY "${OBJECT_DIR}")
    message(FATAL_ERROR "HiderHost_NoCoreSymbols: OBJECT_DIR is not a directory (an incomplete build tree): '${OBJECT_DIR}'")
endif()
find_program(NM_EXECUTABLE nm)
if(NOT NM_EXECUTABLE)
    message(FATAL_ERROR "HiderHost_NoCoreSymbols: nm is required")
endif()
file(GLOB _objects "${OBJECT_DIR}/*.o")
list(SORT _objects)
list(LENGTH _objects _nobjects)
if(_nobjects EQUAL 0)
    message(FATAL_ERROR "HiderHost_NoCoreSymbols: no object under ${OBJECT_DIR} (an incomplete build tree)")
endif()

set(_hits 0)
set(_summary "")
foreach(_o IN LISTS _objects)
    execute_process(COMMAND ${NM_EXECUTABLE} -u "${_o}" OUTPUT_VARIABLE _undefined RESULT_VARIABLE _rc ERROR_QUIET)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "HiderHost_NoCoreSymbols: nm -u failed (${_rc}) on ${_o}")
    endif()
    string(REPLACE "\n" ";" _lines "${_undefined}")
    get_filename_component(_name "${_o}" NAME)
    set(_count 0)
    foreach(_l IN LISTS _lines)
        if(_l MATCHES "_ZN(9CRenderer|16CRendererContext)")
            string(STRIP "${_l}" _l)
            message(STATUS "VIOLATION ${_name}: ${_l}")
            math(EXPR _count "${_count} + 1")
        endif()
    endforeach()
    if(_count GREATER 0)
        math(EXPR _hits "${_hits} + ${_count}")
        string(APPEND _summary " ${_name} ${_count},")
    endif()
endforeach()
if(_hits GREATER 0)
    message(FATAL_ERROR "HiderHost_NoCoreSymbols: ${_hits} undefined CRenderer/CRendererContext symbol(s) in ${_nobjects} object(s):${_summary}")
endif()
message(STATUS "HiderHost_NoCoreSymbols: ${_nobjects} object(s) under ${OBJECT_DIR}, no undefined CRenderer or CRendererContext symbol")
