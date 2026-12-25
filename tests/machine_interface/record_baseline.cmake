# Spec 067 (research R20 T-e, tasks T012): records the text of the starting tree before any edit of src/. This is the recording tool, not a
# test: MachineInterface_InertText compares a later build with what this writes. It is run through cpujob, never by hand:
#
#   cpujob 067-record-text cmake -DORENDER=<orender> -DSCENES=<scenes dir> -DOUT=<directory to write> -DWORK=<scratch directory>
#          -DSHADERS=<shader path> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -P record_baseline.cmake
#
# Each file holds the standard output, the standard error and the exit status of one run, with the fields of mask_text.cmake replaced:
#   version.txt        orender -v
#   help.txt           orender --help
#   stats-t.txt        orender -t -t:1 -x 3 one_frame.rib       (the statistics report; it prints nothing without -x 3)
#   progress-p.txt     orender -p -t:1 -x 3 one_frame.rib       (the progress text)
#   error-scene.txt    orender -t:1 syntax_error.rib            (a syntax error: status 255)
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/mask_text.cmake")

foreach(_v ORENDER SCENES OUT WORK SHADERS ORENDERHOME DISPLAYS)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "record_baseline: ${_v} is not set")
    endif()
endforeach()
if(NOT EXISTS "${ORENDER}")
    message(FATAL_ERROR "record_baseline: ${ORENDER} does not exist: build the tree first")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}" "${OUT}")
file(COPY "${SCENES}/one_frame.rib" "${SCENES}/syntax_error.rib" DESTINATION "${WORK}")

function(record name)
    mi_run_orender(text rc "${WORK}" ${ARGN})
    string(LENGTH "${text}" len)
    if(len LESS 40)
        message(FATAL_ERROR "record_baseline: ${name}: the run gave no text")
    endif()
    file(WRITE "${OUT}/${name}.txt" "${text}")
    message(STATUS "recorded ${name}.txt (status ${rc}, ${len} characters)")
endfunction()

record(version -v)
record(help --help)
record(stats-t -t -t:1 -x 3 one_frame.rib)
record(progress-p -p -t:1 -x 3 one_frame.rib)
record(error-scene -t:1 syntax_error.rib)

file(REMOVE_RECURSE "${WORK}")
