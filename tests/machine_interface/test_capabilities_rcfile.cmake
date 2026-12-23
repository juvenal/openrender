# MachineInterface_CapabilitiesRcFile (spec 067, T043; FR-016, M4).
#
# The report shows the search paths a render starts with and names the `.orenderrc` a render would read; it never parses that file. ORENDERHOME is
# a fixture directory here:
#   - with an `.orenderrc` that sets a shader search path and then has a syntax error: `rcFile` names it, `searchPaths` equal the paths of a
#     run with no such file (the file was not read), and stderr is empty (a parse would have reported the syntax error);
#   - with an ORENDERHOME that holds no `.orenderrc`, and with no ORENDERHOME at all: there is no `rcFile`.
#
#   cmake -DORENDER=<exe> -DMI_SCHEMA=<exe> -DSCHEMA=<json> -DWORK=<dir> -DDISPLAYS=<dir> -P test_capabilities_rcfile.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER MI_SCHEMA SCHEMA WORK DISPLAYS)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "CapabilitiesRcFile: ${_v} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/with" "${WORK}/without")
# A valid statement that would move the shader path, then a syntax error: if the file were read, the path would change and the parser would speak.
file(WRITE "${WORK}/with/.orenderrc"
    "Option \"searchpath\" \"string shader\" [\"/mi_rcfile_marker_shaders\"]\n@@@ this is not RIB (\n")

set(base "DISPLAYS=${DISPLAYS}")

caps_run(with "${base};ORENDERHOME=${WORK}/with" --capabilities --json)
caps_check("with: status" "${with_RC}" "0")
caps_check("with: stderr (a parse of the file would report its syntax error)" "${with_ERR}" "")
caps_validate(with "${with_OUT}" "${WORK}/with.json")
caps_json(with_rc "${with_OUT}" rcFile)
caps_check("with: rcFile names the file" "${with_rc}" "${WORK}/with/.orenderrc")

caps_run(without "${base};ORENDERHOME=${WORK}/without" --capabilities --json)
caps_check("without: status" "${without_RC}" "0")
caps_check("without: stderr" "${without_ERR}" "")
caps_validate(without "${without_OUT}" "${WORK}/without.json")
caps_json(without_rc "${without_OUT}" rcFile)
caps_check("without: no rcFile" "${without_rc}" "<absent>")

caps_run(nohome "${base};--unset=ORENDERHOME" --capabilities --json)
caps_check("no ORENDERHOME: status" "${nohome_RC}" "0")
caps_check("no ORENDERHOME: stderr" "${nohome_ERR}" "")
caps_validate(nohome "${nohome_OUT}" "${WORK}/nohome.json")
caps_json(nohome_rc "${nohome_OUT}" rcFile)
caps_check("no ORENDERHOME: no rcFile" "${nohome_rc}" "<absent>")

# the file was not read: the search paths are the defaults, the same with and without it
foreach(kind shader texture display procedural)
    caps_json(a "${with_OUT}" searchPaths ${kind})
    caps_json(b "${without_OUT}" searchPaths ${kind})
    caps_nonempty("searchPaths.${kind} is reported" "${a}")
    caps_check("searchPaths.${kind}: the file did not change it" "${a}" "${b}")
endforeach()
caps_lacks("the shader path holds no entry from the file" "${with_OUT}" "mi_rcfile_marker_shaders")

caps_finish()
