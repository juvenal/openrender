# Rsl2_ThreadIdentity (spec 044, FR-028, SC-004, tasks.md T156): one scene of the determinism sweep rendered at -t:1 and at -t:4 writes byte-identical files. The default
# thread count and -P:2 are the sweep's (DeterminismSweep_rsl2-*). A render that wrote an error (a shader that does not load renders black twice, and black equals black)
# fails here too: the log of each render must be empty of messages.
#
# -DORENDER=<orender> -DRIB=<scene> -DOUT=<image name> -DWORK=<scratch directory>; the shader search path comes from the environment of the test.
foreach(_v ORENDER RIB OUT WORK)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "check_thread_identity.cmake: -D${_v} is required")
    endif()
endforeach()

file(REMOVE_RECURSE ${WORK}/t1 ${WORK}/t4)
file(MAKE_DIRECTORY ${WORK}/t1 ${WORK}/t4)
foreach(_n 1 4)
    execute_process(COMMAND ${ORENDER} -t:${_n} ${RIB} WORKING_DIRECTORY ${WORK}/t${_n}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "orender -t:${_n} ${RIB} exited with ${_rc}: ${_out}${_err}")
    endif()
    string(STRIP "${_out}${_err}" _log)
    if(NOT "${_log}" STREQUAL "")
        message(FATAL_ERROR "orender -t:${_n} ${RIB} wrote messages: ${_log}")
    endif()
    if(NOT EXISTS ${WORK}/t${_n}/${OUT})
        message(FATAL_ERROR "orender -t:${_n} wrote no ${OUT}")
    endif()
endforeach()
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${WORK}/t1/${OUT} ${WORK}/t4/${OUT} RESULT_VARIABLE _same)
if(NOT _same EQUAL 0)
    message(FATAL_ERROR "${OUT} at -t:1 and at -t:4 differ")
endif()
file(SIZE ${WORK}/t1/${OUT} _size)
message(STATUS "Rsl2_ThreadIdentity: ${OUT} is identical at -t:1 and -t:4 (${_size} bytes)")
