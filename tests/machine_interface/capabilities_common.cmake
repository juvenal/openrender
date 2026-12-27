# Spec 067 (T042 to T045): what the four capability report scripts share. Include it with
#   include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")   # a -P script: ${CMAKE_CURRENT_LIST_DIR} is this directory
# Needs ORENDER (the program) and MI_SCHEMA and SCHEMA (the schema checker and capabilities.schema.json) set by the script.
#
#   caps_check(<what> <actual> <expected>)    a failed check is counted and reported, the script goes on
#   caps_true(<what> <1 or 0>)
#   caps_finish()                             ends the script: fails when a check failed or none ran (CLAUDE.md gotcha 43)
#   caps_run(<label> <environment list> <arguments...>)
#                                             runs orender (standard input is /dev/null: a build without the option would wait for a scene) through `cmake -E env`: sets <label>_OUT, <label>_ERR and <label>_RC. The
#                                             environment list is NAME=value items, or --unset=NAME, as one `;` list in one argument
#   caps_json(<out> <json> <member or index>...)   the value, or <absent> when there is none
#   caps_validate(<label> <json> <file>)      writes the JSON to <file> and checks it with mi_schema: sets nothing, counts one check
#   caps_row(<out> <json> <array member> <name>)   the row of `displays` (or another array) whose `name` is <name>: its JSON text, or <absent>
#   mi_clear_directory(<dir>)                 empties the work directory and keeps it (clear_directory.cmake)
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/clear_directory.cmake")

set_property(GLOBAL PROPERTY CAPS_CHECKS 0)
set_property(GLOBAL PROPERTY CAPS_FAILURES 0)

function(caps_count property)
    get_property(n GLOBAL PROPERTY ${property})
    math(EXPR n "${n} + 1")
    set_property(GLOBAL PROPERTY ${property} ${n})
endfunction()

function(caps_check what actual expected)
    caps_count(CAPS_CHECKS)
    if(NOT "${actual}" STREQUAL "${expected}")
        caps_count(CAPS_FAILURES)
        message(STATUS "FAIL: ${what}: got [${actual}], wanted [${expected}]")
    endif()
endfunction()

function(caps_true what flag)
    caps_count(CAPS_CHECKS)
    if(NOT flag)
        caps_count(CAPS_FAILURES)
        message(STATUS "FAIL: ${what}")
    endif()
endfunction()

function(caps_finish)
    get_property(checks GLOBAL PROPERTY CAPS_CHECKS)
    get_property(failures GLOBAL PROPERTY CAPS_FAILURES)
    if(checks LESS 5)
        message(FATAL_ERROR "only ${checks} checks ran: a check that reads nothing fails")
    endif()
    if(failures GREATER 0)
        message(FATAL_ERROR "${failures} of ${checks} checks failed")
    endif()
    message(STATUS "${checks} checks passed")
endfunction()

function(caps_run label environment)
    execute_process(COMMAND ${CMAKE_COMMAND} -E env ${environment} "${ORENDER}" ${ARGN}
        WORKING_DIRECTORY "${WORK}"
        INPUT_FILE /dev/null
        OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
    set(${label}_OUT "${out}" PARENT_SCOPE)
    set(${label}_ERR "${err}" PARENT_SCOPE)
    set(${label}_RC "${rc}" PARENT_SCOPE)
endfunction()

function(caps_json out json)
    string(JSON value ERROR_VARIABLE err GET "${json}" ${ARGN})
    if(err)
        set(value "<absent>")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

function(caps_validate label json file)
    file(WRITE "${file}" "${json}")
    execute_process(COMMAND "${MI_SCHEMA}" "${SCHEMA}" "${file}" RESULT_VARIABLE rc ERROR_VARIABLE problems)
    caps_check("${label}: mi_schema status (${problems})" "${rc}" "0")
endfunction()

function(caps_row out json array name)
    set(found "<absent>")
    string(JSON count ERROR_VARIABLE err LENGTH "${json}" ${array})
    if(NOT err AND count GREATER 0)
        math(EXPR last "${count} - 1")
        foreach(i RANGE 0 ${last})
            string(JSON row GET "${json}" ${array} ${i})
            string(JSON rowName ERROR_VARIABLE err2 GET "${row}" name)
            if(NOT err2 AND "${rowName}" STREQUAL "${name}")
                set(found "${row}")
                break()
            endif()
        endforeach()
    endif()
    set(${out} "${found}" PARENT_SCOPE)
endfunction()

# caps_names(<out> <json> <array>): the `name` of every row of an array, as a `;` list
function(caps_names out json array)
    set(names "")
    string(JSON count ERROR_VARIABLE err LENGTH "${json}" ${array})
    if(NOT err AND count GREATER 0)
        math(EXPR last "${count} - 1")
        foreach(i RANGE 0 ${last})
            string(JSON row GET "${json}" ${array} ${i})
            string(JSON rowName ERROR_VARIABLE err2 GET "${row}" name)
            if(NOT err2)
                list(APPEND names "${rowName}")
            endif()
        endforeach()
    endif()
    set(${out} "${names}" PARENT_SCOPE)
endfunction()

# caps_nonempty(<what> <text>): the text holds something
function(caps_nonempty what text)
    if("${text}" STREQUAL "")
        caps_true("${what}" 0)
    else()
        caps_true("${what}" 1)
    endif()
endfunction()

# caps_contains(<what> <text> <part>): <part> occurs in <text>
function(caps_contains what text part)
    string(FIND "${text}" "${part}" at)
    if(at EQUAL -1)
        caps_true("${what}" 0)
    else()
        caps_true("${what}" 1)
    endif()
endfunction()

# caps_lacks(<what> <text> <part>): <part> does not occur in <text>
function(caps_lacks what text part)
    string(FIND "${text}" "${part}" at)
    if(at EQUAL -1)
        caps_true("${what}" 1)
    else()
        caps_true("${what}" 0)
    endif()
endfunction()

# caps_listed(<what> <item> <list items...>): the item is one of the rest
function(caps_listed what item)
    list(FIND ARGN "${item}" at)
    if(at EQUAL -1)
        caps_true("${what}" 0)
    else()
        caps_true("${what}" 1)
    endif()
endfunction()

# caps_unlisted(<what> <item> <list items...>): the item is none of the rest
function(caps_unlisted what item)
    list(FIND ARGN "${item}" at)
    if(at EQUAL -1)
        caps_true("${what}" 1)
    else()
        caps_true("${what}" 0)
    endif()
endfunction()
