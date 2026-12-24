# GitHub #403: compile SRC to .rslo and check that the code section holds FIRST before SECOND, where FIRST is the assignment
# of the variable a void builtin (debug(), printf()) reads from its result slot, and SECOND is the builtin's own instruction.
# Dead-code elimination used to drop the assignment, leaving the builtin to read an uninitialised variable.
set(ENV{SHADERS_INCLUDE} "${INCDIR}")
execute_process(COMMAND "${OSHADER}" -o "${OUT}" "${SRC}" RESULT_VARIABLE _r OUTPUT_VARIABLE _o ERROR_VARIABLE _e)
if(NOT _r EQUAL 0)
    message(FATAL_ERROR "oshader failed (${_r}): ${_o}${_e}")
endif()
file(READ "${OUT}" _all)
string(FIND "${_all}" "#!Code:" _c)
if(_c EQUAL -1)
    message(FATAL_ERROR "no code section in the compiled shader:\n${_all}")
endif()
string(SUBSTRING "${_all}" ${_c} -1 _code)
string(FIND "${_code}" "${FIRST}" _a)
string(FIND "${_code}" "${SECOND}" _b)
if(_a EQUAL -1 OR _b EQUAL -1 OR _a GREATER _b)
    message(FATAL_ERROR "'${FIRST}' is not before '${SECOND}' in the code (at ${_a} and ${_b}):\n${_code}")
endif()
