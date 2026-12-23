# MachineInterface_CapabilitiesCli (spec 067, T042; FR-013, FR-014).
#
# `orender --capabilities` and `orender --capabilities --json`:
#   - both exit 0, need no scene and no file, write no file, and leave stderr empty;
#   - the JSON is one object on one line on stdout and validates against capabilities.schema.json (mi_schema);
#   - `type` and `schema`, and `build` agrees with the CMake options of the tree (the JIT, LLVM, OpenImageIO, OpenEXR);
#   - the options may come in either order, and two runs print the same bytes;
#   - the text form is not empty and names the version and the built-in hiders;
#   - a signal during the query has the default effect (D3): a display module on the path raises SIGTERM from its initialiser, and the
#     process ends by that signal (status 143 under sh), which it could not if the query had installed a handler.
#
#   cmake -DORENDER=<exe> -DMI_SCHEMA=<exe> -DSCHEMA=<json> -DWORK=<dir> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -DSIGTERM_MODULE=<file>
#         -DJIT=ON|OFF -DLLVM=<major.minor>|none -DOIIO=<version>|none -DOPENEXR=<version>|none -P test_capabilities_cli.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER MI_SCHEMA SCHEMA WORK ORENDERHOME DISPLAYS SIGTERM_MODULE JIT LLVM OIIO OPENEXR)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "CapabilitiesCli: ${_v} is not set")
    endif()
endforeach()
foreach(_v ORENDER MI_SCHEMA SCHEMA SIGTERM_MODULE)
    if(NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "CapabilitiesCli: ${${_v}} does not exist")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(environment "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}")

file(GLOB before RELATIVE "${WORK}" "${WORK}/*")

# --- the JSON form ---------------------------------------------------------------------------------------------------------------------
caps_run(json "${environment}" --capabilities --json)
caps_check("json: status" "${json_RC}" "0")
caps_check("json: stderr" "${json_ERR}" "")
caps_nonempty("json: stdout is not empty" "${json_OUT}")
# one line: the text ends in a single newline and holds no other
string(REGEX MATCHALL "\n" json_newlines "${json_OUT}")
list(LENGTH json_newlines json_newline_count)
caps_check("json: one line" "${json_newline_count}" "1")
caps_validate(json "${json_OUT}" "${WORK}/capabilities.json")
caps_json(type "${json_OUT}" type)
caps_check("json: type" "${type}" "capabilities")
caps_json(schema "${json_OUT}" schema)
caps_check("json: schema" "${schema}" "1.0.0")
caps_json(version "${json_OUT}" version)
caps_nonempty("json: version is not empty" "${version}")

# build: the CMake options of the tree
caps_json(jit "${json_OUT}" build jit)
caps_check("build.jit" "${jit}" "${JIT}")
foreach(member llvm oiio openexr)
    string(TOUPPER ${member} option)
    string(JSON kind ERROR_VARIABLE kind_err TYPE "${json_OUT}" build ${member})
    if("${${option}}" STREQUAL "none")
        caps_check("build.${member} is null" "${kind}" "NULL")
    else()
        caps_check("build.${member} is a string" "${kind}" "STRING")
        caps_json(value "${json_OUT}" build ${member})
        caps_check("build.${member}" "${value}" "${${option}}")
    endif()
endforeach()

# the lists the report always holds
caps_names(hiders "${json_OUT}" hiders)
foreach(name reyes zbuffer raytrace photon)
    caps_listed("hiders lists ${name}" ${name} ${hiders})
endforeach()
caps_names(integrators "${json_OUT}" integrators)
caps_listed("integrators lists classic" classic ${integrators})
caps_names(bxdfs "${json_OUT}" bxdfs)
caps_listed("bxdfs lists plastic" plastic ${bxdfs})
caps_json(formats "${json_OUT}" shaderFormats 0)
caps_check("shaderFormats starts with rslo" "${formats}" "rslo")

# --- the options in the other order, and a second run: the same bytes -----------------------------------------------------------------------
caps_run(swapped "${environment}" --json --capabilities)
caps_check("swapped: status" "${swapped_RC}" "0")
caps_check("swapped: same output" "${swapped_OUT}" "${json_OUT}")
caps_run(again "${environment}" --capabilities --json)
caps_check("again: same output" "${again_OUT}" "${json_OUT}")

# --- the text form -----------------------------------------------------------------------------------------------------------------------
caps_run(text "${environment}" --capabilities)
caps_check("text: status" "${text_RC}" "0")
caps_check("text: stderr" "${text_ERR}" "")
caps_nonempty("text: stdout is not empty" "${text_OUT}")
caps_contains("text: names the version" "${text_OUT}" "${version}")
caps_contains("text: names a hider" "${text_OUT}" "raytrace")
string(SUBSTRING "${text_OUT}" 0 1 text_first)
if(text_first STREQUAL "{")
    caps_true("text: is not JSON" 0)
else()
    caps_true("text: is not JSON" 1)
endif()

# --- no file written ------------------------------------------------------------------------------------------------------------------------
# (the schema checker's copy above is the script's own; the work directory held nothing before the runs)
file(GLOB after RELATIVE "${WORK}" "${WORK}/*")
list(REMOVE_ITEM after capabilities.json)
caps_check("no file written by orender" "${after}" "${before}")

# --- a signal during the query has the default effect (D3) -----------------------------------------------------------------------------
# display_sigterm raises SIGTERM from its initialiser, while the report is being collected. Under sh a process that a signal ended has status 128 + n.
# The environment is set by env(1), which executes the program (cmake -E env would wait for it and answer 1 for a child a signal ended).
file(MAKE_DIRECTORY "${WORK}/sigdir")
file(COPY "${SIGTERM_MODULE}" DESTINATION "${WORK}/sigdir")
execute_process(
    COMMAND sh -c "\"$@\" > /dev/null 2>&1; echo \"status=$?\"" sh env "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${WORK}/sigdir" "${ORENDER}" --capabilities --json
    WORKING_DIRECTORY "${WORK}" OUTPUT_VARIABLE signal_out RESULT_VARIABLE signal_rc)
caps_check("signal: sh ran" "${signal_rc}" "0")
caps_check("signal: the default effect of SIGTERM" "${signal_out}" "status=143\n")

caps_finish()
