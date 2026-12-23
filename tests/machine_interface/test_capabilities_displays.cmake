# MachineInterface_CapabilitiesDisplays (spec 067, T044; FR-014, Q6).
#
# Display modules are loaded, read and unloaded to learn their version. A path of two directories holds
#   a/display_v2.dsply        version 2.0.0                          -> a row, status `ok`, version "2.0.0", versioned
#   a/display_noversion.dsply no version symbol, but displayStart    -> a row, status `unversioned`, version "1.0.0", not versioned
#   a/display_v9.dsply        version 9.0.0                          -> a row, status `unsupported`
#   a/shadeop_like.dsply      a module of another family             -> no row
#   a/x.dsply                 a text file (no module magic)          -> no row
#   a/display_corrupt.dsply   the first 64 bytes of display_v2: it has the header of a module and dlopen refuses it
#                                                                    -> a row, status `load-failed`, no version, not versioned (the maintainer, 2026-12-22)
#   a/dup.dsply (= display_v2) and b/dup.dsply (= display_v9)        -> one row, from a/: the first file of a name wins
# and nothing reaches stderr. The rows of the compiled-in default path may be there as well: only the named rows are looked at.
#
#   cmake -DORENDER=<exe> -DMI_SCHEMA=<exe> -DSCHEMA=<json> -DWORK=<dir> -DORENDERHOME=<dir> -DMODULES=<dir of the fixture modules>
#         -P test_capabilities_displays.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER MI_SCHEMA SCHEMA WORK ORENDERHOME MODULES)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "CapabilitiesDisplays: ${_v} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/a" "${WORK}/b")
foreach(name display_v2 display_noversion display_v9 shadeop_like)
    if(NOT EXISTS "${MODULES}/${name}.dsply")
        message(FATAL_ERROR "CapabilitiesDisplays: ${MODULES}/${name}.dsply does not exist")
    endif()
    file(COPY "${MODULES}/${name}.dsply" DESTINATION "${WORK}/a")
endforeach()
file(WRITE "${WORK}/a/x.dsply" "this is a text file, not a module\n")
# a truncated module: valid ELF or Mach-O magic, and a file the loader refuses (head is on every platform the tests run on)
execute_process(COMMAND head -c 64 "${MODULES}/display_v2.dsply" OUTPUT_FILE "${WORK}/a/display_corrupt.dsply" RESULT_VARIABLE head_rc)
caps_check("the corrupt fixture was made" "${head_rc}" "0")
execute_process(COMMAND ${CMAKE_COMMAND} -E copy "${MODULES}/display_v2.dsply" "${WORK}/a/dup.dsply")
execute_process(COMMAND ${CMAKE_COMMAND} -E copy "${MODULES}/display_v9.dsply" "${WORK}/b/dup.dsply")

caps_run(run "ORENDERHOME=${ORENDERHOME};DISPLAYS=${WORK}/a:${WORK}/b" --capabilities --json)
caps_check("status" "${run_RC}" "0")
caps_check("stderr" "${run_ERR}" "")
caps_validate(run "${run_OUT}" "${WORK}/capabilities.json")

function(expect_row name status version versioned)
    caps_row(row "${run_OUT}" displays ${name})
    if("${row}" STREQUAL "<absent>")
        caps_true("row ${name} is there" 0)
        return()
    endif()
    caps_json(got_status "${row}" status)
    caps_check("${name}: status" "${got_status}" "${status}")
    caps_json(got_version "${row}" version)
    caps_check("${name}: version" "${got_version}" "${version}")
    caps_json(got_versioned "${row}" versioned)
    caps_check("${name}: versioned" "${got_versioned}" "${versioned}")
    caps_json(got_path "${row}" path)
    caps_check("${name}: path" "${got_path}" "${WORK}/a/${name}.dsply")
endfunction()

expect_row(display_v2 ok "2.0.0" ON)
expect_row(display_noversion unversioned "1.0.0" OFF)
expect_row(display_v9 unsupported "9.0.0" ON)
expect_row(display_corrupt load-failed "<absent>" OFF)
expect_row(dup ok "2.0.0" ON)

# what is not a display is not listed
caps_names(names "${run_OUT}" displays)
caps_unlisted("the shadeop module is not listed" shadeop_like ${names})
caps_unlisted("the text file is not listed" x ${names})
# one row per name
list(LENGTH names count)
set(unique ${names})
list(REMOVE_DUPLICATES unique)
list(LENGTH unique unique_count)
caps_check("one row per name" "${count}" "${unique_count}")
caps_listed("the other rows are the other files" display_v2 ${names})

caps_finish()
