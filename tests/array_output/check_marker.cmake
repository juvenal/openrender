# ArrayOutput407_Marker (GitHub #407): an object whose only unusual construct is an array element given to an `output` formal says language "1.0", in both formats;
# an object that uses a struct says "2.0".
#
# -DOSHADER=<oshader> -DSLOINFO=<sloinfo> -DSOURCES=<dir> -DINCLUDES=<dir> -DWORK=<scratch directory> -DHAVE_JIT=0|1
foreach(_v OSHADER SLOINFO SOURCES INCLUDES WORK)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "check_marker.cmake: -D${_v} is required")
    endif()
endforeach()
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})

# <shader>|<extension>|<language>
set(_cases
    "out_elem_varying|sl|1.0"
    "out_elem_uniform|sl|1.0"
    "out_elem_struct_member|sl2|2.0"
    "out_elem_resizable|sl2|2.0")
set(_formats rslo)
if(HAVE_JIT)
    list(APPEND _formats slo)
endif()

foreach(_fmt IN LISTS _formats)
    foreach(_c IN LISTS _cases)
        string(REPLACE "|" ";" _f "${_c}")
        list(GET _f 0 _name)
        list(GET _f 1 _ext)
        list(GET _f 2 _want)
        set(_args -q)
        if("${_fmt}" STREQUAL "slo")
            list(APPEND _args --jit)
        endif()
        set(_obj ${WORK}/${_name}.${_fmt})
        execute_process(COMMAND ${OSHADER} ${_args} -I${INCLUDES} -o ${_obj} ${SOURCES}/${_name}.${_ext} RESULT_VARIABLE _rc OUTPUT_VARIABLE _o ERROR_VARIABLE _e)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "${_name}.${_fmt}: oshader exited with ${_rc}: ${_o}${_e}")
        endif()
        execute_process(COMMAND ${SLOINFO} ${_obj} RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "${_name}.${_fmt}: sloinfo exited with ${_rc}: ${_err}")
        endif()
        if(NOT _out MATCHES "\tlanguage \"${_want}\"")
            message(FATAL_ERROR "${_name}.${_fmt}: sloinfo says\n${_out}\nwant language \"${_want}\"")
        endif()
        if("${_fmt}" STREQUAL "rslo")
            file(STRINGS ${_obj} _head LIMIT_COUNT 6)
            string(FIND "${_head}" "#!format ${_want}" _at)
            if(_at LESS 0)
                message(FATAL_ERROR "${_name}.rslo: the header ${_head} has no '#!format ${_want}'")
            endif()
        endif()
    endforeach()
endforeach()
message(STATUS "ArrayOutput407_Marker: ${_formats} objects say the language of what the source uses")
