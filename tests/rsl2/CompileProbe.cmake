# CompileProbe.cmake: CompileShader.cmake with an optional language level (spec 044, tests/rsl2). The shared script is not changed.
# Run one oshader compile quietly (cmake -P script).
#
# Invoked by shaders/CMakeLists.txt once per shader and format:
#   cmake -DOSHADER=<oshader> -DSRC=<x.sl> -DOUT=<x.rslo|x.slo> -DINCDIR=<dir>
#         [-DJIT=ON] [-DSTD=rsl2] -P CompileProbe.cmake
#
# oshader prints two progress lines per shader ("Compiling x.sl" and
# "... compiled x.rslo") that its -q flag does not yet silence (GitHub #28).
# Across every shader and both formats that buried the build log, so this
# wrapper captures oshader's output and drops those two lines. Anything else
# on success (e.g. warnings) is passed through; on failure everything is
# printed, unfiltered.
# ShaderBuildSummary.cmake reports the per-format totals instead.

foreach(_var OSHADER SRC OUT INCDIR)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "CompileProbe.cmake: ${_var} is not set")
    endif()
endforeach()

set(ENV{SHADERS_INCLUDE} "${INCDIR}")

set(_std_flag "")
if(STD)
    set(_std_flag "-std=${STD}")
endif()

set(_jit_flag "")
if(JIT)
    set(_jit_flag "--jit")
endif()

execute_process(
    COMMAND "${OSHADER}" ${_jit_flag} ${_std_flag} -o "${OUT}" "${SRC}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _output
    ERROR_VARIABLE  _output)

if(NOT _result EQUAL 0)
    # Don't leave a partial object behind to look up to date next build.
    file(REMOVE "${OUT}")
    message(FATAL_ERROR "${_output}oshader failed (${_result}) compiling ${SRC}")
endif()

# CMake regexes have no multiline mode, so anchor each line on its leading
# newline instead of ^.
string(REGEX REPLACE "\n(Compiling [^\n]*|\\.\\.\\. compiled [^\n]*)" "" _output "\n${_output}")
string(STRIP "${_output}" _output)
if(NOT _output STREQUAL "")
    message("${_output}")
endif()
