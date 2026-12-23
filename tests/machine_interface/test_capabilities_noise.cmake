# MachineInterface_CapabilitiesNoise (spec 067, T045; FR-013, FR-014, D12, D13, O4).
#
#   - D12: a module that prints on standard output from its initialiser must not reach the report: the JSON on stdout is one valid object, the
#     text form holds no line of the module either, and what the module printed is on standard error in both forms;
#   - D13: a directory of the display path that exists and cannot be read gives one message on standard error that names it; the report holds the
#     rows of the other directories and the status is 0 (skipped, with a stated reason, when the test runs as root: root reads any directory);
#   - O4: a directory of the path that does not exist is skipped in silence.
#
#   cmake -DORENDER=<exe> -DMI_SCHEMA=<exe> -DSCHEMA=<json> -DWORK=<dir> -DORENDERHOME=<dir> -DMODULES=<dir of the fixture modules>
#         -P test_capabilities_noise.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER MI_SCHEMA SCHEMA WORK ORENDERHOME MODULES)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "CapabilitiesNoise: ${_v} is not set")
    endif()
endforeach()

# a directory a failed earlier run left unreadable cannot be removed
if(EXISTS "${WORK}/unreadable")
    file(CHMOD "${WORK}/unreadable" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/noisy" "${WORK}/plain" "${WORK}/unreadable")
file(COPY "${MODULES}/display_noisy.dsply" DESTINATION "${WORK}/noisy")
file(COPY "${MODULES}/display_v2.dsply" DESTINATION "${WORK}/plain")
set(noise "display_noisy: the module was loaded")

# --- D12: the module's text goes to stderr, in both forms -----------------------------------------------------------------------------------
caps_run(json "ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/noisy" --capabilities --json)
caps_check("json: status" "${json_RC}" "0")
caps_validate(json "${json_OUT}" "${WORK}/capabilities.json")
caps_lacks("json: the module's text is not on stdout" "${json_OUT}" "${noise}")
caps_contains("json: the module's text is on stderr" "${json_ERR}" "${noise}")
caps_json(type "${json_OUT}" type)
caps_check("json: stdout is the report" "${type}" "capabilities")
string(REGEX MATCHALL "\n" newlines "${json_OUT}")
list(LENGTH newlines newline_count)
caps_check("json: one line" "${newline_count}" "1")
caps_row(noisy_row "${json_OUT}" displays display_noisy)
if("${noisy_row}" STREQUAL "<absent>")
    caps_true("json: the noisy module is listed" 0)
endif()

caps_run(text "ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/noisy" --capabilities)
caps_check("text: status" "${text_RC}" "0")
caps_lacks("text: the module's text is not on stdout" "${text_OUT}" "${noise}")
caps_contains("text: the module's text is on stderr" "${text_ERR}" "${noise}")
caps_nonempty("text: stdout is the report" "${text_OUT}")

# --- O4: a directory that does not exist is skipped in silence --------------------------------------------------------------------------------
caps_run(missing "ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/missing_067:${WORK}/plain" --capabilities --json)
caps_check("missing: status" "${missing_RC}" "0")
caps_check("missing: no message" "${missing_ERR}" "")
caps_validate(missing "${missing_OUT}" "${WORK}/missing.json")
caps_row(plain_row "${missing_OUT}" displays display_v2)
if("${plain_row}" STREQUAL "<absent>")
    caps_true("missing: the other directory's row is there" 0)
else()
    caps_true("missing: the other directory's row is there" 1)
endif()

# --- D13: a directory that exists and cannot be read ------------------------------------------------------------------------------------------
execute_process(COMMAND id -u OUTPUT_VARIABLE uid OUTPUT_STRIP_TRAILING_WHITESPACE)
if("${uid}" STREQUAL "0")
    message(STATUS "SKIPPED: the unreadable directory row: this test runs as root, which reads any directory")
else()
    execute_process(COMMAND chmod 000 "${WORK}/unreadable")
    caps_run(denied "ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/unreadable:${WORK}/plain" --capabilities --json)
    file(CHMOD "${WORK}/unreadable" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    caps_check("denied: status" "${denied_RC}" "0")
    caps_validate(denied "${denied_OUT}" "${WORK}/denied.json")
    caps_contains("denied: the message names the directory" "${denied_ERR}" "${WORK}/unreadable")
    string(REGEX MATCHALL "[^\n]+" lines "${denied_ERR}")
    list(LENGTH lines line_count)
    caps_check("denied: one message" "${line_count}" "1")
    caps_row(plain_row "${denied_OUT}" displays display_v2)
    if("${plain_row}" STREQUAL "<absent>")
        caps_true("denied: the other directory's row is there" 0)
    else()
        caps_true("denied: the other directory's row is there" 1)
    endif()
endif()

caps_finish()
