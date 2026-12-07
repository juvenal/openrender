# Spec 034 (tasks.md T024), Pattern_Bindings_SameText (SC-005): the Python and the Lua helper write the same RIB text for the same scene (a Pattern, a
# Pattern with a reference entry, a Bxdf and a Surface with a reference entry). Each test script takes the output path as its argument and keeps the file.
# The two files are compared byte for byte except for the ##CreationDate header line, which carries the wall-clock time in each language's own format
# (the writer tests of GitHub #284 skip the same line). A cmake -P script: no git call.
#
#   cmake -DPYTHON=<python3> -DLUA=<lua> -DSRC=<source root> -P check_bindings_same.cmake
foreach(_v PYTHON LUA SRC)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "check_bindings_same.cmake: ${_v} is not set")
    endif()
endforeach()

set(ENV{PRMAN_PYTHON_DIR} "${SRC}/src/python")
set(ENV{PRMAN_LUA_DIR} "${SRC}/src/lua")
file(REMOVE same_python.rib same_lua.rib)
execute_process(COMMAND "${PYTHON}" "${SRC}/tests/python/test_prman_pattern.py" same_python.rib RESULT_VARIABLE _py OUTPUT_QUIET ERROR_VARIABLE _pyerr)
execute_process(COMMAND "${LUA}" "${SRC}/tests/lua/test_prman_pattern.lua" same_lua.rib RESULT_VARIABLE _lu OUTPUT_QUIET ERROR_VARIABLE _luerr)
if(NOT _py EQUAL 0)
    message(FATAL_ERROR "the Python helper test failed (${_py}):\n${_pyerr}")
endif()
if(NOT _lu EQUAL 0)
    message(FATAL_ERROR "the Lua helper test failed (${_lu}):\n${_luerr}")
endif()
foreach(_f same_python.rib same_lua.rib)
    if(NOT EXISTS ${_f})
        message(FATAL_ERROR "${_f} was not written")
    endif()
    file(READ ${_f} _text)
    string(REGEX REPLACE "##CreationDate[^\n]*\n" "" _text "${_text}")
    if(_text STREQUAL "")
        message(FATAL_ERROR "${_f} is empty")
    endif()
    set(_text_${_f} "${_text}")
endforeach()
if(NOT "${_text_same_python.rib}" STREQUAL "${_text_same_lua.rib}")
    message(FATAL_ERROR "the Python and Lua helpers wrote different RIB text:\n--- python ---\n${_text_same_python.rib}\n--- lua ---\n${_text_same_lua.rib}")
endif()
message("the Python and Lua helpers wrote the same RIB text (${_f})")
