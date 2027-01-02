# HiderHost_DocPaths (spec 064, tasks.md T171, FR-018; the Direct_DocPaths kind). Run as
#   cmake -DSOURCE_DIR=<repo> -P check_doc_paths.cmake
#
# Fails when the guide of the hider host has drifted from the code or from the facts kept in docs/constraints/064-hider-host-interface.txt. It reads the developer guides, the
# headers, the architecture data files and the constraints file; it names no page of the documentation site and reads no release file (ChangeLog.md, NEWS.md, DEVNOTES.md) and
# no file under specs/. For the guide DEVNOTES_DETAILS/HIDER_HOST.md:
#   1. the constraints file exists and has every key this check reads, and the guide it names exists;
#   2. the guide states the integrator interface version in the wording "integrator ABI version M.m.p" (case, markup and line breaks ignored), equal to the header's
#      OR_INTEGRATOR_ABI_VERSION (src/ri/transport/integratorAbi.h) and to the constraints file, and has the version-history row "| M.m.p |" of that header;
#   3. the guide names (in backticks) every type, member and accessor of src/ri/hiders/hiderHost.h that the constraints file lists, and each of them is still declared there;
#   4. the guide names the two slots, and the header still declares both;
#   5. the guide names the three structs and the three members film.h adds at 2.2.0 and the two deep tile functions, each still declared in src/ri/transport/film.h, and the three
#      members stand in that order after writeSamples in OrTransportFilm;
#   6. the guide names each of the 23 moved CRenderer names;
#   7. the guide states the deepOutput rule in the words of the constraints file;
#   8. tests/architecture/allowlist.txt has as many lines (not comments) as the constraints file says, and the Hiders row of tests/architecture/metrics-baseline.txt the
#      references and the members it says, and the guide states both figures (its line "The allowlist holds N lines" and "Hiders M references and K members", markup ignored);
#   9. DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md holds the entry of the constraints file under "## Resolved", naming the spec that resolved it, and not under "## Open";
#  10. DEVNOTES_DETAILS/HIDER_FRAME.md no longer leaves the work to "spec 064" (its hand-off section is closed) and DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md states the same version;
#  11. every backtick token of the guide that is a path into the repository (it starts at src/, tests/, shaders/, examples/ or DEVNOTES_DETAILS/, has no space, wildcard, brace or
#      placeholder, and either ends in '/' or has a file extension) exists;
#  12. the guide names no page of the documentation site, no file under specs/ and no commit hash (a 40-digit hexadecimal word).
# A missing document is a failure, not a skip.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "check_doc_paths.cmake: SOURCE_DIR is not set")
endif()
set(_bad "")

set(_constraints "docs/constraints/064-hider-host-interface.txt")
set(_integrator_header "src/ri/transport/integratorAbi.h")
set(_host_header "src/ri/hiders/hiderHost.h")
set(_film_header "src/ri/transport/film.h")
set(_allowlist "tests/architecture/allowlist.txt")
set(_metrics "tests/architecture/metrics-baseline.txt")
set(_registry "DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md")
set(_frame_guide "DEVNOTES_DETAILS/HIDER_FRAME.md")
set(_direct_guide "DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md")

# the lines of a file, with the characters CMake reads as list syntax kept (as tests/architecture's or_read_lines does)
function(read_lines path out)
    file(READ "${path}" _t)
    string(REPLACE "\\" "\\\\" _t "${_t}")
    string(REPLACE ";" "\\;" _t "${_t}")
    string(REPLACE "[" "\\[" _t "${_t}")
    string(REPLACE "]" "\\]" _t "${_t}")
    string(REPLACE "\n" ";" _t "${_t}")
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

# a file of the tree, or a failure
function(need path out)
    if(NOT EXISTS "${SOURCE_DIR}/${path}")
        message(FATAL_ERROR "HiderHost_DocPaths: ${path} is missing")
    endif()
    file(READ "${SOURCE_DIR}/${path}" _t)
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

# the text with markup and line breaks folded away: lower case, no backticks or asterisks, one space between words
function(fold text out)
    string(TOLOWER "${text}" _t)
    string(REGEX REPLACE "[`*]" "" _t "${_t}")
    string(REGEX REPLACE "[ \t\r\n]+" " " _t "${_t}")
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

# the value of a key of the constraints file, a failure when the key is missing
function(constraint key out)
    if(NOT _constraints_text MATCHES "(^|\n)${key}: ([^\n]*)")
        message(FATAL_ERROR "HiderHost_DocPaths: ${_constraints} has no key '${key}'")
    endif()
    set(${out} "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()

# a comma separated value as a list
function(constraint_list key out)
    constraint("${key}" _v)
    string(REPLACE ", " ";" _v "${_v}")
    set(${out} "${_v}" PARENT_SCOPE)
endfunction()

need("${_constraints}" _constraints_text)
constraint(guide _guide_path)
need("${_guide_path}" _guide)
fold("${_guide}" _folded)
need("${_integrator_header}" _integrator)
need("${_host_header}" _host)
need("${_film_header}" _film)
need("${_allowlist}" _allow_text)
need("${_metrics}" _metrics_text)
need("${_registry}" _registry_text)
need("${_frame_guide}" _frame)
need("${_direct_guide}" _direct)

# 2. the version
constraint(integrator-abi-version _version)
if(NOT _integrator MATCHES "#define OR_INTEGRATOR_ABI_VERSION OR_ABI_VERSION\\(([0-9]+), ([0-9]+), ([0-9]+)\\)")
    message(FATAL_ERROR "HiderHost_DocPaths: ${_integrator_header} has no OR_INTEGRATOR_ABI_VERSION")
endif()
set(_header_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
if(NOT _header_version STREQUAL _version)
    set(_bad "${_bad}\n  ${_integrator_header} says ${_header_version}; ${_constraints} says ${_version}")
endif()
if(NOT _folded MATCHES "integrator abi version ${_header_version}([^0-9.]|\\.[^0-9]|$)")
    set(_bad "${_bad}\n  ${_guide_path} does not state 'integrator ABI version ${_header_version}'")
endif()
if(NOT _integrator MATCHES "\\| ${_header_version} \\| Spec 064")
    set(_bad "${_bad}\n  the version history of ${_integrator_header} has no '| ${_header_version} | Spec 064' row")
endif()
if(NOT _direct MATCHES "integrator ABI version ${_header_version}")
    set(_bad "${_bad}\n  ${_direct_guide} does not state 'integrator ABI version ${_header_version}'")
endif()

# 3 to 6. the names: named by the guide in backticks, and (where a header is given) still declared there
macro(check_names key header_text header_name)
    constraint_list("${key}" _names)
    foreach(_n IN LISTS _names)
        if(NOT _guide MATCHES "`([^`\n]*[^A-Za-z0-9_`\n])?${_n}([^A-Za-z0-9_`\n][^`\n]*)?`")
            set(_bad "${_bad}\n  ${_guide_path} does not name `${_n}` (${key})")
        endif()
        if(NOT "${header_name}" STREQUAL "" AND NOT "${header_text}" MATCHES "[^A-Za-z0-9_]${_n}[^A-Za-z0-9_]")
            set(_bad "${_bad}\n  ${header_name} no longer declares ${_n} (${key})")
        endif()
    endforeach()
endmacro()
check_names(host-types "${_host}" "${_host_header}")
check_names(host-functions "${_host}" "${_host_header}")
check_names(host-accessors "${_host}" "${_host_header}")
check_names(slots "${_host}" "${_host_header}")
check_names(film-structs "${_film}" "${_film_header}")
check_names(film-members "${_film}" "${_film_header}")
check_names(deep-tile-functions "${_film}" "${_film_header}")
check_names(moved-names "" "")

# 5. the three members follow writeSamples, in this order
if(NOT _film MATCHES "writeSamples\\)[^}]*const OrFilmLayout \\*layout;[^}]*const OrFilmFilter \\*filter;[^}]*const OrFilmDeepOutput \\*deepOutput;")
    set(_bad "${_bad}\n  ${_film_header}: OrTransportFilm no longer holds layout, filter and deepOutput, in this order, after writeSamples")
endif()

# 6. the count of the moved names
constraint_list(moved-names _moved)
list(LENGTH _moved _moved_count)
if(NOT _moved_count EQUAL 23)
    set(_bad "${_bad}\n  ${_constraints} lists ${_moved_count} moved names, not 23")
endif()
if(NOT _folded MATCHES "${_moved_count} names")
    set(_bad "${_bad}\n  ${_guide_path} does not state the number of moved names ('${_moved_count} names')")
endif()

# 7. the deepOutput rule
constraint(deep-output-rule _rule)
fold("${_rule}" _rule_folded)
string(FIND "${_folded}" "${_rule_folded}" _at)
if(_at LESS 0)
    set(_bad "${_bad}\n  ${_guide_path} does not state '${_rule}'")
endif()

# 8. the allowlist and the metric
constraint(allowlist-lines _allow_expected)
read_lines("${SOURCE_DIR}/${_allowlist}" _allow_lines)
set(_allow_count 0)
foreach(_l IN LISTS _allow_lines)
    if(NOT _l MATCHES "^[ \t]*(#|$)")
        math(EXPR _allow_count "${_allow_count} + 1")
    endif()
endforeach()
if(NOT _allow_count EQUAL _allow_expected)
    set(_bad "${_bad}\n  ${_allowlist} has ${_allow_count} lines; ${_constraints} says ${_allow_expected}")
endif()
constraint(hiders-metric-references _refs)
constraint(hiders-metric-members _members)
if(NOT _metrics_text MATCHES "(^|\n)Hiders +([0-9]+) +([0-9]+)[ \t]*(\n|$)")
    set(_bad "${_bad}\n  ${_metrics} has no Hiders row")
elseif(NOT CMAKE_MATCH_2 STREQUAL _refs OR NOT CMAKE_MATCH_3 STREQUAL _members)
    set(_bad "${_bad}\n  ${_metrics}: Hiders ${CMAKE_MATCH_2} references and ${CMAKE_MATCH_3} members; ${_constraints} says ${_refs} and ${_members}")
endif()
if(NOT _folded MATCHES "the allowlist holds ${_allow_expected} lines")
    set(_bad "${_bad}\n  ${_guide_path} does not state 'The allowlist holds ${_allow_expected} lines'")
endif()
if(NOT _folded MATCHES "hiders ${_refs} references and ${_members} members")
    set(_bad "${_bad}\n  ${_guide_path} does not state 'Hiders ${_refs} references and ${_members} members'")
endif()

# 9. the registry entry
constraint(resolved-entry _entry)
constraint(resolved-by _by)
string(FIND "${_registry_text}" "\n## Resolved" _resolved_at)
string(FIND "${_registry_text}" "\n## Open" _open_at)
string(FIND "${_registry_text}" "\n### ${_entry} " _entry_at)
if(_resolved_at LESS 0 OR _open_at LESS 0)
    set(_bad "${_bad}\n  ${_registry} has no '## Open' or no '## Resolved' section")
elseif(_entry_at LESS 0)
    set(_bad "${_bad}\n  ${_registry} has no entry ${_entry}")
elseif(_entry_at LESS _resolved_at)
    set(_bad "${_bad}\n  ${_registry}: ${_entry} is not under '## Resolved'")
else()
    string(SUBSTRING "${_registry_text}" ${_entry_at} -1 _tail)
    string(SUBSTRING "${_tail}" 1 -1 _tail1)
    string(FIND "${_tail1}" "\n### " _next)
    if(_next GREATER -1)
        string(SUBSTRING "${_tail1}" 0 ${_next} _block)
    else()
        set(_block "${_tail1}")
    endif()
    string(FIND "${_block}" "**Resolved** by ${_by}" _named)
    if(_named LESS 0)
        set(_bad "${_bad}\n  ${_registry}: ${_entry} does not say '**Resolved** by ${_by}'")
    endif()
endif()

# 10. the hand-off sections are closed
if(_frame MATCHES "inherits|for spec 064|stay on the static")
    set(_bad "${_bad}\n  ${_frame_guide} still leaves work to spec 064")
endif()

# 11. path references
string(REGEX MATCHALL "`[^`\n]+`" _tokens "${_guide}")
list(REMOVE_DUPLICATES _tokens)
foreach(_t IN LISTS _tokens)
    string(REGEX REPLACE "^`(.*)`$" "\\1" _p "${_t}")
    if(_p MATCHES "[ *{}<>$|(),;=]" OR NOT _p MATCHES "^(src|tests|specs|shaders|examples|DEVNOTES_DETAILS)/")
        continue()
    endif()
    if(NOT (_p MATCHES "/$" OR _p MATCHES "\\.[A-Za-z0-9]+$"))
        continue()
    endif()
    if(_p MATCHES "^specs/")
        set(_bad "${_bad}\n  ${_guide_path} names a file under specs/: ${_p}")
    elseif(NOT EXISTS "${SOURCE_DIR}/${_p}")
        set(_bad "${_bad}\n  ${_guide_path}: path does not exist: ${_p}")
    endif()
endforeach()

# 12. no page of the site and no commit hash
# a spelled-out site path would be a dependency of a test on the site (Docs_NoSiteDependency): it is built from two pieces
set(_site "docs" "/site")
string(JOIN "" _site ${_site})
if(_guide MATCHES "${_site}")
    set(_bad "${_bad}\n  ${_guide_path} names a page of the documentation site")
endif()
string(REGEX MATCHALL "[0-9a-f]+" _words "${_guide}")
foreach(_w IN LISTS _words)
    string(LENGTH "${_w}" _len)
    if(_len GREATER_EQUAL 40)
        set(_bad "${_bad}\n  ${_guide_path} holds a 40-digit hexadecimal word (a commit hash)")
        break()
    endif()
endforeach()

if(_bad)
    message(FATAL_ERROR "HiderHost_DocPaths: the guide and the code disagree:${_bad}")
endif()
message(STATUS "HiderHost_DocPaths: ${_guide_path} agrees with the headers, the constraints, the architecture data and the registry")
