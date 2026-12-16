# LightService_DocPaths_Mutation (spec 041, tasks.md T146, FR-029; the kind of Shade_DocPaths_Mutation). Run as
#   cmake -DSOURCE_DIR=<repo> -DSCRATCH_DIR=<a directory under the build tree> -P check_doc_paths_mutation.cmake
#
# LightService_DocPaths is only worth having if it fails when a document drifts. This script copies the six files the check reads into a scratch tree
# (the guide, the header, the contract, the architecture reference and the closures notes; every other path the guide quotes becomes an empty
# placeholder, so the path check has something to find), runs the check on it unchanged (it must pass), then breaks ONE thing at a time in a fresh copy
# and requires the check to fail and to say what is wrong, in the words of that check:
#   version, history row, measure-table line, section 4.3, section 13, each CLOSURES line (the 041 line, the old 041 wording, the 042 line), a missing
#   quoted path, a page of the documentation site, a 40-digit hexadecimal word, a missing guide, a missing "light ABI version" statement, a missing
#   row of the guide's own history table.
# The scratch tree is under the build tree, never the system temporary directory, and is removed when every run behaved.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED SOURCE_DIR OR NOT DEFINED SCRATCH_DIR)
    message(FATAL_ERROR "check_doc_paths_mutation.cmake: SOURCE_DIR and SCRATCH_DIR are required")
endif()
get_filename_component(_here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
set(_check "${_here}/check_doc_paths.cmake")

set(_header "src/libshader/lights/lightAbi.h")
set(_contract "specs/041-light-service/contracts/light-service.md")
set(_guide "DEVNOTES_DETAILS/LIGHT_SERVICE.md")
set(_arch "DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md")
set(_closures "DEVNOTES_DETAILS/CLOSURES.md")
set(_files "${_header}" "${_contract}" "${_guide}" "${_arch}" "${_closures}")

# a spelled-out site path would be a dependency of a test on the site: it is built from two pieces
set(_site_a "docs")
set(_site_b "/site/content/manual/reference/area-lights.md")

# -- the scratch tree: the copies, and a placeholder for each repository path the guide quotes (the filter of the check, section 6)
function(make_tree dir)
    file(REMOVE_RECURSE "${dir}")
    file(READ "${SOURCE_DIR}/${_guide}" _g)
    string(REGEX MATCHALL "`[^`\n]+`" _tokens "${_g}")
    list(REMOVE_DUPLICATES _tokens)
    foreach(_t IN LISTS _tokens)
        string(REGEX REPLACE "^`(.*)`$" "\\1" _p "${_t}")
        if(_p MATCHES "[ *{}<>$|(),;=]" OR NOT _p MATCHES "^(src|tests|specs|shaders|examples|DEVNOTES_DETAILS)/")
            continue()
        endif()
        if(NOT (_p MATCHES "/$" OR _p MATCHES "\\.[A-Za-z0-9]+$"))
            continue()
        endif()
        if(NOT EXISTS "${SOURCE_DIR}/${_p}")
            message(FATAL_ERROR "LightService_DocPaths_Mutation: the guide quotes a path that does not exist, so the unmutated check would fail: ${_p}")
        endif()
        if(_p MATCHES "/$")
            file(MAKE_DIRECTORY "${dir}/${_p}")
        else()
            file(WRITE "${dir}/${_p}" "")
        endif()
    endforeach()
    foreach(_f IN LISTS _files)
        get_filename_component(_d "${dir}/${_f}" DIRECTORY)
        file(MAKE_DIRECTORY "${_d}")
        file(COPY "${SOURCE_DIR}/${_f}" DESTINATION "${_d}")
    endforeach()
endfunction()

# the output of the check run on a tree: sets _rc and _out (whitespace folded)
function(run_check dir)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${dir}" -P "${_check}"
        RESULT_VARIABLE _r OUTPUT_VARIABLE _o ERROR_VARIABLE _e)
    string(REGEX REPLACE "[ \t\r\n]+" " " _all "${_o} ${_e}")
    set(_rc "${_r}" PARENT_SCOPE)
    set(_out "${_all}" PARENT_SCOPE)
endfunction()

set(_failures "")
set(_count 0)

# -- the control: the unmutated copies pass
make_tree("${SCRATCH_DIR}/control")
run_check("${SCRATCH_DIR}/control")
if(NOT _rc EQUAL 0)
    string(APPEND _failures "\n  control: the check fails on an unmutated copy (exit ${_rc}): ${_out}")
endif()

# mutate(<name> <file> <expected message> <mode> <old-or-text> [<new>])
#   mode REPLACE: the file's text must contain <old> once or more; every occurrence becomes <new>
#   mode APPEND:  <text> is added at the end of the file
#   mode REMOVE:  the file is deleted
function(mutate name file expected mode a)
    set(_new "${ARGV5}")
    set(_dir "${SCRATCH_DIR}/${name}")
    make_tree("${_dir}")
    if(mode STREQUAL "REMOVE")
        file(REMOVE "${_dir}/${file}")
    else()
        file(READ "${_dir}/${file}" _t)
        if(mode STREQUAL "REPLACE")
            string(FIND "${_t}" "${a}" _at)
            if(_at LESS 0)
                message(FATAL_ERROR "LightService_DocPaths_Mutation ${name}: the text to break is not in ${file} (the document changed; update the mutation): ${a}")
            endif()
            string(REPLACE "${a}" "${_new}" _t "${_t}")
        elseif(mode STREQUAL "APPEND")
            string(APPEND _t "\n${a}\n")
        else()
            message(FATAL_ERROR "LightService_DocPaths_Mutation ${name}: unknown mode ${mode}")
        endif()
        file(WRITE "${_dir}/${file}" "${_t}")
    endif()
    run_check("${_dir}")
    set(_fail "")
    if(_rc EQUAL 0)
        set(_fail "the check passed on the broken copy")
    else()
        string(FIND "${_out}" "${expected}" _p)
        if(_p LESS 0)
            set(_fail "the check failed (exit ${_rc}) but not with \"${expected}\": ${_out}")
        endif()
    endif()
    if(_fail)
        set(_failures "${_failures}\n  ${name}: ${_fail}" PARENT_SCOPE)
    endif()
    math(EXPR _n "${_count} + 1")
    set(_count ${_n} PARENT_SCOPE)
endfunction()

# 1. the version of the header moves, the guide does not
# (spec 042 steps the light ABI to 1.1.0 by decision M3, 2026-12-15: the mutations name the next version, 1.2.0)
mutate(version "${_header}" "the header's version is 1.2.0"
    REPLACE "OR_ABI_VERSION(1, 1, 0)" "OR_ABI_VERSION(1, 2, 0)")
# 2. the header's history table gains a row the guide has not
mutate(history_row "${_header}" "its version-history table has no row for 1.2.0"
    REPLACE "\n *   |---|---|" "\n *   |---|---|\n *   | 1.2.0 | A row the guide does not have. |")
# 3. a line of the guide's measure table changes its measure
mutate(measure_line "${_guide}" "no table line holds the measure row `pdfSelect` / probability"
    REPLACE "| `pdfSelect` | probability |" "| `pdfSelect` | likelihood |")
# 3b. a row of the contract's measure table that the guide does not quote
mutate(measure_row "${_contract}" "no table line holds the measure row `newfield` / newmeasure"
    REPLACE "**Conventions that need a sentence.**" "| `newfield` | newmeasure | unit | notes |\n\n**Conventions that need a sentence.**")
# 4. section 4.3 stops naming the guide
mutate(section_4_3 "${_arch}" "section 4.3 does not name LIGHT_SERVICE.md"
    REPLACE "(the guide is `DEVNOTES_DETAILS/LIGHT_SERVICE.md`)" "(the guide)")
# 5. the section 13 row of 041 stops naming the guide
mutate(section_13 "${_arch}" "the section 13 row of spec 041 does not name LIGHT_SERVICE.md"
    REPLACE "see `DEVNOTES_DETAILS/LIGHT_SERVICE.md`. |" "see the guide. |")
# 6. CLOSURES: the 041 line is the old one, the old wording is back, the 042 line is not the settled one
mutate(closures_041_new "${_closures}" "the 041 line does not read '**041** (the light service'"
    REPLACE "**041** (the light service" "**041** (the integrator")
mutate(closures_041_old "${_closures}" "the 041 line still reads '**041** (the direct integrator'"
    REPLACE "**041** (the light service" "**041** (the direct integrator")
mutate(closures_042 "${_closures}" "the 042 line does not read '**042** (the direct integrator'"
    REPLACE "**042** (the direct integrator" "**042** (the integrator")
# 7. a quoted path that does not exist
mutate(missing_path "${_guide}" "path does not exist: src/libshader/lights/doesNotExist.cpp"
    APPEND "`src/libshader/lights/doesNotExist.cpp`")
# 8. a page of the documentation site
mutate(site_page "${_guide}" "names a page of the documentation site"
    APPEND "See ${_site_a}${_site_b}.")
# 9. a commit hash
mutate(commit_hash "${_guide}" "holds a 40-digit hexadecimal word"
    APPEND "abcdef0123456789abcdef0123456789abcdef01")
# 10. the guide is gone
mutate(missing_guide "${_guide}" "missing document: DEVNOTES_DETAILS/LIGHT_SERVICE.md"
    REMOVE "")
# 11. the guide no longer states its version
mutate(no_version "${_guide}" "does not state 'light ABI version M.m.p'"
    REPLACE "The light ABI version 1.1.0 is the current one" "The interface is at its first version") # 1.1.0 since spec 042 (decision M3, 2026-12-15)
# 12. a row of the guide's own history table is gone
mutate(guide_history_row "${_guide}" "its version-history table has no row for 1.0.0"
    REPLACE "| 1.0.0 | Spec 041." "| one | Spec 041.")

if(_failures)
    message(FATAL_ERROR "LightService_DocPaths_Mutation:${_failures}")
endif()
file(REMOVE_RECURSE "${SCRATCH_DIR}")
message(STATUS "LightService_DocPaths_Mutation: the unmutated copies pass and each of the ${_count} broken copies fails with its own message")
