# Rsl2_DocPaths_Mutation (spec 044, tasks.md T164): Rsl2_DocPaths must fail, with the failure each mutant names, when one input of it is broken.
#   cmake -DSOURCE_DIR=<repo> -DCHECK=<check_doc_paths.cmake> -DWORK=<scratch directory> -P check_doc_paths_mutation.cmake
# One test replaces a WILL_FAIL run per mutant: a mutant that fails for another reason than the one it is meant to cause (a missing file, a typo
# in the copy) would pass a WILL_FAIL test, so each run is checked for its own expected fragment of the output, and the unmodified inputs must pass first.
# Each mutant is a copy of one input under WORK with one change; the real files are never edited. A change that does not apply (the text it replaces
# is not in the input) fails this test, so a document that is reworded cannot make a mutant a no-op.
foreach(_v SOURCE_DIR CHECK WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Rsl2_DocPaths_Mutation: -D${_v}= is required")
    endif()
endforeach()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

set(_defaults
    "GUIDE=DEVNOTES_DETAILS/RSL2_LAYER1.md"
    "COMPILER_DOC=DEVNOTES_DETAILS/COMPILER_LIBRARY.md"
    "STRUCTS_DOC=DEVNOTES_DETAILS/RSL2_STRUCTS.md"
    "LIMITS_H=src/common/rslArrayLimits.h"
    "CONSTRAINTS=docs/constraints/044-rsl2-structs-arrays.txt"
    "CONSTRAINTS_README=docs/constraints/README.md")

# The documentation site's folder is spelled in pieces: Docs_NoSiteDependency scans this file for the literal.
string(CONCAT _site "do" "cs/si" "te")
set(_n_run 0)
set(_problems "")

function(_run _label _extra _fragment _expect_ok)
    execute_process(COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${SOURCE_DIR} ${_extra} -P ${CHECK}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    set(_all "${_out}${_err}")
    # CMake wraps a long message at the width of the terminal: compare with the white space collapsed
    string(REGEX REPLACE "[ \t\r\n]+" " " _all "${_all}")
    set(_p "")
    if(_expect_ok)
        if(NOT _rc EQUAL 0)
            set(_p "${_label}: the unmodified inputs fail: ${_all}")
        endif()
    else()
        if(_rc EQUAL 0)
            set(_p "${_label}: the check passed on the broken input")
        else()
            string(FIND "${_all}" "${_fragment}" _at)
            if(_at EQUAL -1)
                set(_p "${_label}: the check failed, but not with \"${_fragment}\": ${_all}")
            endif()
        endif()
    endif()
    set(_problems "${_problems}" PARENT_SCOPE)
    if(NOT _p STREQUAL "")
        message("FAIL: ${_p}")
        set(_bad 1 PARENT_SCOPE)
    endif()
endfunction()

set(_bad 0)

# the unmodified inputs pass first
_run(unmodified "" "" TRUE)

# mutant(<label> <variable> <old> <new> <expected fragment>): one input with <old> replaced by <new> (every occurrence)
function(mutant _label _var _old _new _fragment)
    set(_rel "")
    foreach(_d IN LISTS _defaults)
        if(_d MATCHES "^${_var}=(.*)$")
            set(_rel "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    if(_rel STREQUAL "")
        message(FATAL_ERROR "Rsl2_DocPaths_Mutation: no input ${_var}")
    endif()
    file(READ "${SOURCE_DIR}/${_rel}" _text)
    string(FIND "${_text}" "${_old}" _at)
    if(_at EQUAL -1)
        message("FAIL: ${_label}: the text \"${_old}\" is not in ${_rel}, so the mutant changes nothing")
        set(_bad 1 PARENT_SCOPE)
        return()
    endif()
    string(REPLACE "${_old}" "${_new}" _text "${_text}")
    get_filename_component(_name "${_rel}" NAME)
    file(MAKE_DIRECTORY "${WORK}/${_label}")
    file(WRITE "${WORK}/${_label}/${_name}" "${_text}")
    _run("${_label}" "-D${_var}=${WORK}/${_label}/${_name}" "${_fragment}" FALSE)
    if(_bad)
        set(_bad 1 PARENT_SCOPE)
    endif()
endfunction()

mutant(limit            GUIDE "limit of 4,096" "limit of 4,097" "states a limit of 4097")
mutant(rslo_format      GUIDE ".rslo format 2.1.0" ".rslo format 2.1.1" "states .rslo format 2.1.1")
mutant(slo_format       GUIDE ".slo format 2.3.0" ".slo format 2.3.1" "states .slo format 2.3.1")
mutant(compiler_api     GUIDE "compiler API 1.2.0" "compiler API 1.0.0" "states compiler API 1.0.0")
mutant(refusal_removed  GUIDE "`not supported by this library version yet: a class shader (planned for spec 045)`" "a class shader"
       "does not quote the text `not supported by this library version yet: a class shader (planned for spec 045)`")
mutant(refusal_invented GUIDE "limit of 4,096" "limit of 4,096 (`not supported by this library version yet: a thing (planned for spec 044)`)"
       "quotes a refusal that is not in the contract")
mutant(record_removed   GUIDE "`<shader>: pop of an empty array`" "pop of an empty array"
       "does not quote the text `<shader>: pop of an empty array`")
mutant(missing_path     GUIDE "limit of 4,096" "limit of 4,096 (see `src/libshader/shading/noSuchFile.cpp`)" "noSuchFile.cpp")
mutant(site_link        GUIDE "limit of 4,096" "limit of 4,096 (see ${_site}/content)" "links to the documentation site")
mutant(heading_removed  GUIDE "## Bounds guard" "## Something else" "has no section about \"Bounds guard\"")
mutant(constraints_limit CONSTRAINTS "max-resizable-length: 4096" "max-resizable-length: 4095" "max-resizable-length: 4095")
mutant(constraints_closes CONSTRAINTS "closes: #83, #421, #422, #423" "closes: #83" "closes: #83")
mutant(structs_pointer  STRUCTS_DOC "RSL2_LAYER1.md" "RSL2_LAYERX.md" "RSL2_STRUCTS.md does not point to RSL2_LAYER1.md")
mutant(compiler_pointer COMPILER_DOC "RSL2_LAYER1.md" "RSL2_LAYERX.md" "COMPILER_LIBRARY.md does not point to RSL2_LAYER1.md")
mutant(compiler_old_lock COMPILER_DOC "compile lock stays" "lock is dropped" "does not say that the compile lock stays")
mutant(readme_row       CONSTRAINTS_README "044-rsl2-structs-arrays.txt" "044-other.txt" "does not list 044-rsl2-structs-arrays.txt")
# the header says another limit: the guide is right and the code moved
mutant(header_limit     LIMITS_H "kMaxResizableLength = 4096" "kMaxResizableLength = 4097" "the header says 4097")

# an empty guide
file(MAKE_DIRECTORY "${WORK}/empty_guide")
file(WRITE "${WORK}/empty_guide/RSL2_LAYER1.md" "")
_run(empty_guide "-DGUIDE=${WORK}/empty_guide/RSL2_LAYER1.md" "is empty or unreadable" FALSE)

# a sweep with one scene missing: the constraints file's count no longer matches the tree
file(GLOB _scenes "${SOURCE_DIR}/tests/rsl2/sweep/rsl2-*.rib")
list(LENGTH _scenes _n_scenes)
if(_n_scenes LESS 2)
    message("FAIL: sweep_scene: tests/rsl2/sweep holds ${_n_scenes} scenes")
    set(_bad 1)
else()
    list(GET _scenes 0 _dropped)
    list(REMOVE_ITEM _scenes "${_dropped}")
    file(MAKE_DIRECTORY "${WORK}/sweep")
    foreach(_s IN LISTS _scenes)
        get_filename_component(_n "${_s}" NAME)
        file(WRITE "${WORK}/sweep/${_n}" "")
    endforeach()
    _run(sweep_scene "-DSWEEP_DIR=${WORK}/sweep" "sweep-entries: 24" FALSE)
endif()

if(_bad)
    message(FATAL_ERROR "Rsl2_DocPaths_Mutation: at least one mutant was not caught as expected")
endif()
message(STATUS "Rsl2_DocPaths_Mutation: the unmodified inputs pass and 19 broken copies are each refused with their own failure")
