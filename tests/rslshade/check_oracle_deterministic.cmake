# Shade_OracleDeterministic (spec 052, T099): the engine oracle equals itself. Two runs of the same oracle on the same shaders write
# byte-identical files; the second run is in a fresh process, so nothing is carried over. A missing file or a differing byte is an error.
#
#   cmake -DORACLE=<engine_oracle> -DSHADERS=<dirs> -DWORK=<scratch> -P check_oracle_deterministic.cmake
cmake_minimum_required(VERSION 3.19)
foreach(_v ORACLE SHADERS WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Shade_OracleDeterministic: ${_v} is not set")
    endif()
endforeach()
file(MAKE_DIRECTORY "${WORK}")
foreach(_n a b)
    file(REMOVE "${WORK}/${_n}.bin")
    execute_process(COMMAND "${ORACLE}" "--shaders=${SHADERS}" "--out=${WORK}/${_n}.bin" "--only=rsls_surface_params,rsls_displace,rsls_presence,rsls_anchor,plastic,matte,paintedplastic,dented,emboss"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 600)
    if(NOT _rc EQUAL 0 OR NOT EXISTS "${WORK}/${_n}.bin")
        message(FATAL_ERROR "Shade_OracleDeterministic: run ${_n} failed (${_rc}): ${_out}${_err}")
    endif()
endforeach()
file(SHA256 "${WORK}/a.bin" _ha)
file(SHA256 "${WORK}/b.bin" _hb)
file(SIZE "${WORK}/a.bin" _size)
if(_size EQUAL 0)
    message(FATAL_ERROR "Shade_OracleDeterministic: the oracle file is empty")
endif()
if(NOT _ha STREQUAL _hb)
    message(FATAL_ERROR "Shade_OracleDeterministic: two runs differ (${_ha} against ${_hb})")
endif()
message(STATUS "Shade_OracleDeterministic: two runs, ${_size} bytes, sha256 ${_ha}")
