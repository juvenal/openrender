# Spec 067 (FR-001, FR-024, SC-003): MachineInterface_InertText. With none of the new options, the text orender prints stays what it was on the
# starting tree. Five runs are compared with the files of reference/ (recorded on the starting tree by record_baseline.cmake, T012):
#   -v, --help, `-t -t:1 -x 3` and `-p -t:1 -x 3` on one_frame.rib (the statistics report and the progress text), and a syntax error
#   (syntax_error.rib: the text on both streams and the status 255).
# Before the comparison the fields of "Masked fields" in contracts/checks-and-tests.md are replaced (mask_text.cmake): the times, the memory
# figures and the version string of the banner, and nothing else.
#
# --help equals reference/help.txt plus the lines of reference/help-additions.txt, which starts empty and gains one block per phase (the
# phases that add a line to the help text: 3, 4 and 7), so the test is red when a new line is missing. The format of that file is in its
# own header.
#
# An unreadable or empty reference fails the test: a check that reads nothing fails (CLAUDE.md gotcha 43).
#
#   cmake -DORENDER=<exe> -DSCENES=<dir> -DREF=<dir> -DWORK=<dir> -DSHADERS=<path> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -P test_inert_text.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/mask_text.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/clear_directory.cmake")

foreach(_v ORENDER SCENES REF WORK SHADERS ORENDERHOME DISPLAYS)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "InertText: ${_v} is not set")
    endif()
endforeach()
if(NOT EXISTS "${ORENDER}")
    message(FATAL_ERROR "InertText: ${ORENDER} does not exist")
endif()

# mi_read_reference(<file> <out variable>): the text of a file that must exist and hold something
function(mi_read_reference file out)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "InertText: the reference ${file} does not exist")
    endif()
    file(READ "${file}" text)
    string(LENGTH "${text}" len)
    if(len LESS 40)
        message(FATAL_ERROR "InertText: the reference ${file} is empty or nearly (${len} characters)")
    endif()
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

# mi_add_help_lines(<reference text> <additions file> <out variable>): the expected help text. The additions file holds blocks of
#   after: <a line of the reference text>
#   + <a line to insert after it, written after the plus and one space>   (one or more)
# Lines that start with `#` and empty lines are comments. A block whose anchor line is not in the text is an error in the file.
function(mi_add_help_lines reference file out)
    set(expected "${reference}")
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "InertText: ${file} does not exist (it may be empty, but it must be there)")
    endif()
    file(READ "${file}" adds)
    set(anchor "")
    set(block "")
    set(pending FALSE)
    set(rest "${adds}")
    while(NOT "${rest}" STREQUAL "")
        string(FIND "${rest}" "\n" eol)
        if(eol EQUAL -1)
            set(line "${rest}")
            set(rest "")
        else()
            string(SUBSTRING "${rest}" 0 ${eol} line)
            math(EXPR next "${eol} + 1")
            string(SUBSTRING "${rest}" ${next} -1 rest)
        endif()
        set(flush FALSE)
        if(line MATCHES "^after: (.*)$")
            set(flush TRUE)
            set(newAnchor "${CMAKE_MATCH_1}")
        elseif(line MATCHES "^\\+ (.*)$")
            if(NOT pending)
                message(FATAL_ERROR "InertText: ${file}: a `+` line before any `after:` line")
            endif()
            string(APPEND block "${CMAKE_MATCH_1}\n")
        elseif(line STREQUAL "" OR line MATCHES "^#")
            # a comment
        else()
            message(FATAL_ERROR "InertText: ${file}: a line that is none of `after:`, `+ `, a comment or empty: ${line}")
        endif()
        if(flush OR "${rest}" STREQUAL "")
            if(pending)
                string(FIND "${expected}" "\n${anchor}\n" at)
                if(at EQUAL -1)
                    message(FATAL_ERROR "InertText: ${file}: the line `${anchor}` is not in reference/help.txt")
                endif()
                string(LENGTH "${anchor}" alen)
                math(EXPR cut "${at} + 1 + ${alen} + 1")
                string(SUBSTRING "${expected}" 0 ${cut} head)
                string(SUBSTRING "${expected}" ${cut} -1 tail)
                set(expected "${head}${block}${tail}")
            endif()
            if(flush)
                set(anchor "${newAnchor}")
                set(block "")
                set(pending TRUE)
            endif()
        endif()
    endwhile()
    set(${out} "${expected}" PARENT_SCOPE)
endfunction()

mi_clear_directory("${WORK}")
file(COPY "${SCENES}/one_frame.rib" "${SCENES}/syntax_error.rib" DESTINATION "${WORK}")

set(failures 0)
set(checked 0)

# check(<name> <expected text> <run arguments...>)
function(check name expected)
    mi_run_orender(actual rc "${WORK}" ${ARGN})
    if("${actual}" STREQUAL "${expected}")
        message(STATUS "${name}: equal to the recorded text")
        set(ok TRUE)
    else()
        file(WRITE "${WORK}/${name}.expected.txt" "${expected}")
        file(WRITE "${WORK}/${name}.actual.txt" "${actual}")
        message(SEND_ERROR "InertText: ${name} differs from the recorded text\n--- expected ---\n${expected}\n--- actual ---\n${actual}")
        set(ok FALSE)
    endif()
    set(MI_LAST_OK ${ok} PARENT_SCOPE)
endfunction()

mi_read_reference("${REF}/version.txt" version)
check(version "${version}" -v)

mi_read_reference("${REF}/help.txt" help)
mi_add_help_lines("${help}" "${REF}/help-additions.txt" helpExpected)
check(help "${helpExpected}" --help)

mi_read_reference("${REF}/stats-t.txt" stats)
check(stats-t "${stats}" -t -t:1 -x 3 one_frame.rib)

mi_read_reference("${REF}/progress-p.txt" progress)
check(progress-p "${progress}" -p -t:1 -x 3 one_frame.rib)

mi_read_reference("${REF}/error-scene.txt" errorScene)
check(error-scene "${errorScene}" -t:1 syntax_error.rib)
if(NOT "${errorScene}" MATCHES "--- status ---\n255\n")
    message(SEND_ERROR "InertText: the recorded error scene does not end with status 255")
endif()

file(REMOVE_RECURSE "${WORK}/one_frame.tif" "${WORK}/syntax_error.tif")
