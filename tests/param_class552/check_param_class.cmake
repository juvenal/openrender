# GitHub #552: compile shaders/pc552.sl in the format FORMAT (rslo or slo) and check the storage class sloinfo reports for every parameter.
foreach(_var OSHADER SLOINFO SRC FORMAT OUTDIR)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "check_param_class.cmake: ${_var} is not set")
    endif()
endforeach()
file(MAKE_DIRECTORY ${OUTDIR})
set(_jit "")
if("${FORMAT}" STREQUAL "slo")
    set(_jit --jit)
endif()
set(ENV{SHADERS_INCLUDE} "${INCLUDE_DIR}")
execute_process(COMMAND ${OSHADER} ${_jit} -o ${OUTDIR}/pc552.${FORMAT} ${SRC}
    RESULT_VARIABLE _r OUTPUT_VARIABLE _o ERROR_VARIABLE _o)
if(NOT _r EQUAL 0)
    message(FATAL_ERROR "oshader failed (${_r}): ${_o}")
endif()
execute_process(COMMAND ${SLOINFO} ${OUTDIR}/pc552.${FORMAT}
    RESULT_VARIABLE _r OUTPUT_VARIABLE _info ERROR_VARIABLE _e)
if(NOT _r EQUAL 0)
    message(FATAL_ERROR "sloinfo failed (${_r}): ${_e}")
endif()
set(_expect
    "out_once|output varying color"
    "in_once|varying float"
    "out_twice|output varying float"
    "in_twice|varying float"
    "uni|uniform float")
set(_bad "")
foreach(_e ${_expect})
    string(REPLACE "|" ";" _p "${_e}")
    list(GET _p 0 _name)
    list(GET _p 1 _class)
    if(NOT _info MATCHES "\"${_name}\" \"${_class}\"")
        list(APPEND _bad "${_name}: expected \"${_class}\"")
    endif()
endforeach()
if(_bad)
    string(REPLACE ";" "\n  " _bad "${_bad}")
    message(FATAL_ERROR "#552: a parameter lost its declared class in ${FORMAT}:\n  ${_bad}\n${_info}")
endif()
