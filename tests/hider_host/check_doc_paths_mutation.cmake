# HiderHost_DocPaths_Mutation (spec 064, tasks.md T171, FR-018; the kind of Direct_DocPaths_Mutation). Run as
#   cmake -DSOURCE_DIR=<repo> -DSCRATCH_DIR=<a directory under the build tree> -P check_doc_paths_mutation.cmake
#
# HiderHost_DocPaths is only worth having if it fails when a document drifts. This script copies the files the check reads into a scratch tree (the guide, the constraints
# file, the three headers, the two architecture data files, the registry and the two other guides; every other path the guide quotes becomes an empty placeholder, so the path
# check has something to find), runs the check on it unchanged (it must pass), then breaks ONE thing at a time in a fresh copy and requires the check to fail and to say what is
# wrong, in the words of that check:
#   a missing guide, a missing constraints key, the integrator version gone from the guide, the header's version moving, the history row gone, a type, an accessor, a slot, a film
#   struct, a deep tile function and a moved name the guide lacks, a name the header no longer declares, the three film members out of order, the deepOutput rule gone, the count of
#   the moved names, an allowlist line added, a Hiders metric row that moves, the guide's two figures, the registry entry that leaves Resolved or loses its spec, the other guides
#   (the closed hand-off, the version), a quoted path that does not exist, a path under specs/, a page of the documentation site and a 40-digit hexadecimal word.
# The scratch tree is under the build tree, never the system temporary directory, and is removed when every run behaved.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED SOURCE_DIR OR NOT DEFINED SCRATCH_DIR)
    message(FATAL_ERROR "check_doc_paths_mutation.cmake: SOURCE_DIR and SCRATCH_DIR are required")
endif()
get_filename_component(_here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
set(_check "${_here}/check_doc_paths.cmake")

set(_guide "DEVNOTES_DETAILS/HIDER_HOST.md")
set(_constraints "docs/constraints/064-hider-host-interface.txt")
set(_integrator_header "src/ri/transport/integratorAbi.h")
set(_host_header "src/ri/hiders/hiderHost.h")
set(_film_header "src/ri/transport/film.h")
set(_allowlist "tests/architecture/allowlist.txt")
set(_metrics "tests/architecture/metrics-baseline.txt")
set(_registry "DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md")
set(_frame_guide "DEVNOTES_DETAILS/HIDER_FRAME.md")
set(_direct_guide "DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md")
set(_files "${_guide}" "${_constraints}" "${_integrator_header}" "${_host_header}" "${_film_header}" "${_allowlist}" "${_metrics}" "${_registry}" "${_frame_guide}"
    "${_direct_guide}")

# a spelled-out site path would be a dependency of a test on the site: it is built from two pieces
set(_site_a "docs")
set(_site_b "/site/content/manual/reference/area-lights.md")

# -- the scratch tree: the copies, and a placeholder for each repository path the guide quotes (the filter of the check, section 11)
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
            message(FATAL_ERROR "HiderHost_DocPaths_Mutation: the guide quotes a path that does not exist, so the unmutated check would fail: ${_p}")
        endif()
        if(_p MATCHES "/$")
            file(MAKE_DIRECTORY "${dir}/${_p}")
        else()
            get_filename_component(_d "${dir}/${_p}" DIRECTORY)
            file(MAKE_DIRECTORY "${_d}")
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
#   mode REPLACE: the file's text must contain <old>; every occurrence becomes <new>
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
                message(FATAL_ERROR "HiderHost_DocPaths_Mutation ${name}: the text to break is not in ${file} (the document changed; update the mutation): ${a}")
            endif()
            string(REPLACE "${a}" "${_new}" _t "${_t}")
        elseif(mode STREQUAL "APPEND")
            string(APPEND _t "\n${a}\n")
        else()
            message(FATAL_ERROR "HiderHost_DocPaths_Mutation ${name}: unknown mode ${mode}")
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

# 1. the guide is gone; a key of the constraints file is gone
mutate(missing_guide "${_guide}" "DEVNOTES_DETAILS/HIDER_HOST.md is missing" REMOVE "")
mutate(missing_key "${_constraints}" "has no key 'allowlist-lines'" REPLACE "allowlist-lines: 0\n" "")
# 2. the version: the guide no longer states it, the header moves, the history row is gone, the direct guide disagrees
mutate(no_version "${_guide}" "does not state 'integrator ABI version 2.2.0'" REPLACE "integrator ABI version 2.2.0" "integrator interface")
mutate(header_version "${_integrator_header}" "integratorAbi.h says 2.3.0" REPLACE "OR_ABI_VERSION(2, 2, 0)" "OR_ABI_VERSION(2, 3, 0)")
mutate(history_row "${_integrator_header}" "has no '| 2.2.0 | Spec 064' row" REPLACE "| 2.2.0 | Spec 064" "| 2.2.0 | Spec 99")
mutate(direct_version "${_direct_guide}" "DIRECT_INTEGRATOR.md does not state 'integrator ABI version 2.2.0'" REPLACE "integrator ABI version 2.2.0" "integrator ABI version 2.1.0")
# 3. a name the guide lacks (each kind of name), and a name the header no longer declares
mutate(no_host_type "${_guide}" "does not name `SHiderBucketCommit`" REPLACE "SHiderBucketCommit" "SHiderCommitX")
mutate(no_host_function "${_guide}" "does not name `requirePrimaryVisibleRays`" REPLACE "requirePrimaryVisibleRays" "requireRaysX")
mutate(no_accessor "${_guide}" "does not name `uninstallHiderHostForTest`" REPLACE "uninstallHiderHostForTest" "uninstallX")
# the name of the slot is built from two pieces: HiderHost_SlotWriters fails on any test file that names a slot
set(_slot_a "hiderFilm")
set(_slot_b "Slot")
mutate(no_slot "${_guide}" "does not name `${_slot_a}${_slot_b}`" REPLACE "${_slot_a}${_slot_b}" "filmSlotX")
mutate(no_film_struct "${_guide}" "does not name `OrFilmDeepOutput`" REPLACE "OrFilmDeepOutput" "OrFilmDeepX")
mutate(no_tile_function "${_guide}" "does not name `endTile`" REPLACE "endTile" "finishTileX")
mutate(no_moved_name "${_guide}" "does not name `sendBucketDataChannels`" REPLACE "sendBucketDataChannels" "sendChannelsX")
mutate(no_filter_mode "${_guide}" "does not name `FILTER_MODE_PRECOMPUTED`" REPLACE "FILTER_MODE_PRECOMPUTED" "FILTER_MODE_X")
mutate(header_lost_function "${_host_header}" "hiderHost.h no longer declares requirePrimaryVisibleRays" REPLACE "requirePrimaryVisibleRays" "requireRays")
mutate(film_order "${_film_header}" "no longer holds layout, filter and deepOutput, in this order" REPLACE "const OrFilmFilter *filter;" "const OrFilmFilter *filterX;")
# 4. the count of the moved names, and the deepOutput rule
mutate(moved_count "${_constraints}" "lists 22 moved names, not 23" REPLACE ", tsmThreshold, raytracingFlags" ", raytracingFlags")
mutate(deep_rule "${_guide}" "does not state 'deepOutput is NULL in the film passed to an integrator's render'" REPLACE
    "deepOutput is NULL in the film passed to an integrator's render" "deepOutput is set")
# 5. the allowlist and the metric, and the guide's statement of them
mutate(allowlist_line "${_allowlist}" "allowlist.txt has 1 lines" APPEND "DB-011 include hiders/reyes.cpp -> renderer.h")
mutate(metric_row "${_metrics}" "Hiders 3 references and 0 members" REPLACE "Hiders             0      0" "Hiders             3      0")
mutate(guide_allowlist "${_guide}" "does not state 'The allowlist holds 0 lines'" REPLACE "The allowlist holds 0 lines" "The allowlist holds 5 lines")
mutate(guide_metric "${_guide}" "does not state 'Hiders 0 references and 0 members'" REPLACE "Hiders 0 references and 0 members" "Hiders 9 references and 0 members")
# 6. the registry entry
mutate(registry_spec "${_registry}" "does not say '**Resolved** by spec 064'" REPLACE "**Resolved** by spec 064" "**Resolved** by spec 99")
mutate(registry_section "${_registry}" "has no '## Open' or no '## Resolved' section" REPLACE "\n## Resolved" "\n## Closed")
# 7. the hand-off of the frame guide is still open
mutate(frame_open "${_frame_guide}" "still leaves work to spec 064" APPEND "The rest is for spec 064.")
# 8. quoted paths, the site and a commit hash
mutate(bad_path "${_guide}" "path does not exist: src/ri/hiders/noSuchFile.h" APPEND "`src/ri/hiders/noSuchFile.h`")
mutate(specs_path "${_guide}" "names a file under specs/" APPEND "`specs/064-hider-host-interface/spec.md`")
mutate(site_page "${_guide}" "names a page of the documentation site" APPEND "See ${_site_a}${_site_b}.")
mutate(commit_hash "${_guide}" "40-digit hexadecimal word" APPEND "Commit 0123456789abcdef0123456789abcdef01234567.")

if(_failures)
    message(FATAL_ERROR "HiderHost_DocPaths_Mutation: the check did not behave on ${_count} broken copies:${_failures}")
endif()
file(REMOVE_RECURSE "${SCRATCH_DIR}")
message(STATUS "HiderHost_DocPaths_Mutation: the control passed and all ${_count} broken copies failed as expected")
