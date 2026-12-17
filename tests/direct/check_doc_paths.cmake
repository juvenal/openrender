# Direct_DocPaths (spec 042, tasks.md T138, FR-041, SC-011; the LightService_DocPaths and Closure_DocPaths kind). Run as
#   cmake -DSOURCE_DIR=<repo> -P check_doc_paths.cmake
#
# Fails when the guide of the direct integrator has drifted from the code or from the contracts it quotes. It reads developer documents and headers only, and no path of the
# documentation site is named here or checked. For the guide DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md:
#   1. the guide exists and states the three interface versions in the wording "integrator ABI version M.m.p", "light ABI version M.m.p" and "renderer services version M.m.p"
#      (case, markup and line breaks ignored), each equal to the header's: OR_INTEGRATOR_ABI_VERSION (src/ri/transport/integratorAbi.h), OR_LIGHT_ABI_VERSION
#      (src/libshader/lights/lightAbi.h) and kRendererServicesVersion (src/libshader/shading/rendererServices.h);
#   2. the guide's integrator version-history table has a row "| M.m.p |" for every semantic-version row of the header's table;
#   3. the cell-rule table of specs/042-direct-integrator/contracts/estimator-and-cells.md section 2: every row of it is a line of the guide, cell for cell (whitespace folded);
#   4. the measure table of specs/042-direct-integrator/contracts/mis-pdf.md section 1: every row of it is a line of the guide, and the guide names every function and type of
#      src/libshader/lights/misContract.h (solidAngleFromArea, powerHeuristic, Weights, weights);
#   5. every spec 042 sample site of src/common/sampling.h (kDirect*Site) has a table line of the guide that holds its name and its value;
#   6. the guide names the three capabilities the integrator requires, with the values of src/ri/transport/capability.h (light-sampling, ray-occlusion, surface-closures);
#   7. the intensity convention (FR-012) and the shadow-caster rule (FR-011) are stated in the guide in the words of the spec, and those words are still in spec.md;
#   8. the guide records the existing tests that moved by construction (decisions M8 and M2, M3 and the pre-approved pin moves: every path of the list below);
#   9. DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md has a section 13 row for spec 042 that names the guide;
#  10. every backtick token of the guide that is a path into the repository (it starts at src/, tests/, specs/, shaders/, examples/ or DEVNOTES_DETAILS/, has no space, wildcard,
#      brace or placeholder, and either ends in '/' or has a file extension) exists;
#  11. the guide names no page of the documentation site and no commit hash (a 40-digit hexadecimal word).
# A missing document is a failure, not a skip.
cmake_minimum_required(VERSION 3.19) # IN_LIST (CMP0057) and string(JOIN): a script run with -P has no policy unless it asks
if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "check_doc_paths.cmake: SOURCE_DIR is not set")
endif()
set(_bad "")

# the existing tests this spec moved or wired (validation.md records each with its red evidence); the guide's "Existing tests that moved" table names every one
set(_moved
    "tests/unit/scene_interface/reference/declared_set.txt"
    "tests/lights/check_doc_paths_mutation.cmake"
    "tests/lights/light_layout_c17.c"
    "tests/lights/test_light_abi_layout.cpp"
    "tests/lights/test_light_no_services_step.cpp"
    "tests/unit/registry/integrator_doubles.cpp"
    "tests/lights/light_registry_testkind.cpp"
    "tests/lights/test_service_selection.cpp"
    "tests/lights/test_light_registry.cpp"
    "tests/unit/registry/test_registry_integrator_table.cpp"
    "tests/lights/test_service_purity.cpp"
    "tests/lights/test_service_thread_identity.cpp"
    "tests/link/static_consumer_registries.cpp"
    "tests/link/run_static_consumer_registries.cmake"
    "tests/closures/CMakeLists.txt"
    "tests/CMakeLists.txt")

# a text with the characters that CMake lists treat specially replaced, so that a line of a document survives being an element of a list
function(_protect out text)
    string(REPLACE ";" "@SEMI@" _t "${text}")
    string(REPLACE "[" "@LB@" _t "${_t}")
    string(REPLACE "]" "@RB@" _t "${_t}")
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

# a line with its whitespace folded and its ends stripped
function(_fold out line)
    string(REGEX REPLACE "[ \t\r]+" " " _l "${line}")
    string(STRIP "${_l}" _l)
    set(${out} "${_l}" PARENT_SCOPE)
endfunction()

# the folded lines of a document (a file's text, or a part of it) that start with '|': sets ${out} to a list, protected
function(_table_lines out text)
    _protect(_p "${text}")
    string(REPLACE "\n" ";" _lines "${_p}")
    set(_rows "")
    foreach(_l IN LISTS _lines)
        _fold(_f "${_l}")
        if(_f MATCHES "^\\|")
            list(APPEND _rows "${_f}")
        endif()
    endforeach()
    set(${out} "${_rows}" PARENT_SCOPE)
endfunction()

function(_read_required out path)
    if(NOT EXISTS "${SOURCE_DIR}/${path}")
        set(_bad "${_bad}\n  missing document: ${path}" PARENT_SCOPE)
        set(${out} "" PARENT_SCOPE)
        return()
    endif()
    file(READ "${SOURCE_DIR}/${path}" _text)
    set(${out} "${_text}" PARENT_SCOPE)
endfunction()

# a header that must exist: an unreadable input is a hard failure (a check that reads nothing passes: CLAUDE.md gotcha 43)
function(_read_header out path)
    if(NOT EXISTS "${SOURCE_DIR}/${path}")
        message(FATAL_ERROR "Direct_DocPaths: ${path} is missing")
    endif()
    file(READ "${SOURCE_DIR}/${path}" _text)
    set(${out} "${_text}" PARENT_SCOPE)
endfunction()

# ---- the headers: the three versions, the history table, the names ------------------------------------------------------------------------------------------------
set(_integrator_header "src/ri/transport/integratorAbi.h")
_read_header(_ih "${_integrator_header}")
if(NOT _ih MATCHES "#define OR_INTEGRATOR_ABI_VERSION OR_ABI_VERSION\\(([0-9]+), ([0-9]+), ([0-9]+)\\)")
    message(FATAL_ERROR "${_integrator_header}: no '#define OR_INTEGRATOR_ABI_VERSION OR_ABI_VERSION(M, m, p)'")
endif()
set(_integrator_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
# the semantic-version rows of the history table ("| 1 |" is not one)
string(REGEX MATCHALL "\n \\*   \\| [0-9]+\\.[0-9]+\\.[0-9]+ \\|" _rows "${_ih}")
set(_integrator_versions "")
foreach(_r IN LISTS _rows)
    string(REGEX REPLACE ".*\\| ([0-9.]+) \\|" "\\1" _v "${_r}")
    list(APPEND _integrator_versions "${_v}")
endforeach()
if(NOT _integrator_version IN_LIST _integrator_versions)
    set(_bad "${_bad}\n  ${_integrator_header}: the history table has no row for ${_integrator_version}")
endif()

set(_light_header "src/libshader/lights/lightAbi.h")
_read_header(_lh "${_light_header}")
if(NOT _lh MATCHES "#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION\\(([0-9]+), ([0-9]+), ([0-9]+)\\)")
    message(FATAL_ERROR "${_light_header}: no '#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION(M, m, p)'")
endif()
set(_light_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")

set(_services_header "src/libshader/shading/rendererServices.h")
_read_header(_sh "${_services_header}")
if(NOT _sh MATCHES "kRendererServicesVersion\\{([0-9]+), ([0-9]+), ([0-9]+)\\}")
    message(FATAL_ERROR "${_services_header}: no kRendererServicesVersion{M, m, p}")
endif()
set(_services_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")

# misContract.h: the functions and the type of the weight
set(_mis_header "src/libshader/lights/misContract.h")
_read_header(_mh "${_mis_header}")
set(_mis_names "")
string(REGEX MATCHALL "inline [A-Za-z]+ ([A-Za-z]+)\\(" _fns "${_mh}")
foreach(_f IN LISTS _fns)
    string(REGEX REPLACE "inline [A-Za-z]+ ([A-Za-z]+)\\(" "\\1" _n "${_f}")
    list(APPEND _mis_names "${_n}")
endforeach()
string(REGEX MATCHALL "struct ([A-Za-z]+) " _structs "${_mh}")
foreach(_s IN LISTS _structs)
    string(REGEX REPLACE "struct ([A-Za-z]+) " "\\1" _n "${_s}")
    list(APPEND _mis_names "${_n}")
endforeach()
list(LENGTH _mis_names _num_mis_names)
if(_num_mis_names LESS 4)
    message(FATAL_ERROR "${_mis_header}: expected the four names of the pdf contract, found ${_num_mis_names}")
endif()

# sampling.h: the spec 042 sites
set(_sampling_header "src/common/sampling.h")
_read_header(_sampling "${_sampling_header}")
string(REGEX MATCHALL "inline constexpr uint16_t kDirect[A-Za-z]+Site = 0x[0-9A-Fa-f]+" _site_decls "${_sampling}")
list(LENGTH _site_decls _num_sites)
if(_num_sites LESS 4)
    message(FATAL_ERROR "${_sampling_header}: expected the four kDirect*Site constants of spec 042, found ${_num_sites}")
endif()

# capability.h: the three capabilities the integrator requires
set(_capability_header "src/ri/transport/capability.h")
_read_header(_caps "${_capability_header}")
set(_capability_values "")
foreach(_c LIGHT_SAMPLING RAY_OCCLUSION SURFACE_CLOSURES)
    if(NOT _caps MATCHES "#define OR_CAP_${_c} \"([a-z-]+)\"")
        message(FATAL_ERROR "${_capability_header}: no '#define OR_CAP_${_c} \"...\"'")
    endif()
    list(APPEND _capability_values "${CMAKE_MATCH_1}")
endforeach()

# ---- the contracts -----------------------------------------------------------------------------------------------------------------------------------------
set(_cells_contract "specs/042-direct-integrator/contracts/estimator-and-cells.md")
_read_header(_cells "${_cells_contract}")
string(FIND "${_cells}" "## 2. The cell rules" _c0)
string(FIND "${_cells}" "`closuremode` on a `Surface` object under `direct`" _c1)
if(_c0 LESS 0 OR _c1 LESS _c0)
    message(FATAL_ERROR "${_cells_contract}: the cell-rule table (from '## 2. The cell rules' to the sentence on closuremode) was not found")
endif()
math(EXPR _len "${_c1} - ${_c0}")
string(SUBSTRING "${_cells}" ${_c0} ${_len} _cells_section)
_table_lines(_cell_lines "${_cells_section}")
set(_cell_rows "")
foreach(_l IN LISTS _cell_lines)
    if(_l MATCHES "^\\| `(classic|direct)` \\|")
        list(APPEND _cell_rows "${_l}")
    endif()
endforeach()
list(LENGTH _cell_rows _num_cell_rows)
if(_num_cell_rows LESS 7)
    message(FATAL_ERROR "${_cells_contract}: the cell-rule table has ${_num_cell_rows} rows, expected at least 7")
endif()

set(_mis_contract "specs/042-direct-integrator/contracts/mis-pdf.md")
_read_header(_mis "${_mis_contract}")
string(FIND "${_mis}" "## 1. The densities" _m0)
string(FIND "${_mis}" "## 2. The weight" _m1)
if(_m0 LESS 0 OR _m1 LESS _m0)
    message(FATAL_ERROR "${_mis_contract}: the measure table (from '## 1. The densities' to '## 2. The weight') was not found")
endif()
math(EXPR _len "${_m1} - ${_m0}")
string(SUBSTRING "${_mis}" ${_m0} ${_len} _mis_section)
_table_lines(_measure_lines "${_mis_section}")
set(_measure_rows "")
foreach(_l IN LISTS _measure_lines)
    if(_l MATCHES "^\\| (light|BSDF) \\|")
        list(APPEND _measure_rows "${_l}")
    endif()
endforeach()
list(LENGTH _measure_rows _num_measure_rows)
if(_num_measure_rows LESS 6)
    message(FATAL_ERROR "${_mis_contract}: the measure table has ${_num_measure_rows} rows, expected at least 6")
endif()

# the two sentences of the spec the guide repeats (FR-012, FR-011): fragments, folded and case-insensitive
set(_spec "specs/042-direct-integrator/spec.md")
_read_header(_spec_text "${_spec}")
set(_sentences
    "multiplies every light contribution by pi, for every light kind"
    "emission is added unscaled"
    "an occluder casts a shadow only if it carries `attribute \"visibility\" \"int transmission\" [1]`")

# ---- the guide ---------------------------------------------------------------------------------------------------------------------------------------------
set(_guide_path "DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md")
_read_required(_guide "${_guide_path}")
if(NOT _guide STREQUAL "")
    string(REPLACE "`" "" _plain "${_guide}")
    string(REPLACE "*" "" _plain "${_plain}")
    string(REGEX REPLACE "[ \t\r\n]+" " " _plain "${_plain}")
    string(TOLOWER "${_plain}" _plain)
    # the same fold for the sentences, but keeping the backticks that the spec sentence carries around the attribute
    string(REGEX REPLACE "[ \t\r\n]+" " " _ticked "${_guide}")
    string(TOLOWER "${_ticked}" _ticked)
    string(REGEX REPLACE "[ \t\r\n]+" " " _spec_folded "${_spec_text}")
    string(TOLOWER "${_spec_folded}" _spec_folded)

    # 1. the three versions
    foreach(_kind "integrator abi:${_integrator_version}" "light abi:${_light_version}" "renderer services:${_services_version}")
        string(REPLACE ":" ";" _parts "${_kind}")
        list(GET _parts 0 _what)
        list(GET _parts 1 _expected)
        string(REGEX MATCHALL "${_what} version [0-9]+\\.[0-9]+\\.[0-9]+" _stated "${_plain}")
        if(NOT _stated)
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md does not state '${_what} version M.m.p'")
        endif()
        foreach(_s IN LISTS _stated)
            string(REGEX REPLACE ".* version ([0-9.]+)$" "\\1" _v "${_s}")
            if(NOT _v STREQUAL _expected)
                set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md states '${_s}', the header's ${_what} version is ${_expected}")
            endif()
        endforeach()
    endforeach()
    # 2. the history table of the integrator
    foreach(_v IN LISTS _integrator_versions)
        if(NOT _guide MATCHES "\n\\| ${_v} \\|")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md: its version-history table has no row for ${_v} (the header has one)")
        endif()
    endforeach()

    _table_lines(_guide_rows "${_guide}")

    # 3. the cell-rule table, row for row
    foreach(_row IN LISTS _cell_rows)
        if(NOT _row IN_LIST _guide_rows)
            string(REGEX REPLACE "^\\| ([^|]*) \\| ([^|]*) \\| ([^|]*) \\|.*" "\\1 / \\2 / \\3" _ident "${_row}")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md: no line holds the cell-rule row ${_ident}")
        endif()
    endforeach()
    # 4. the measure table, row for row, and the names of the weight
    foreach(_row IN LISTS _measure_rows)
        if(NOT _row IN_LIST _guide_rows)
            string(REGEX REPLACE "^\\| ([^|]*) \\| ([^|]*) \\| ([^|]*) \\| ([^|]*) \\|.*" "\\1 / \\2 / \\4" _ident "${_row}")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md: no line holds the measure row ${_ident}")
        endif()
    endforeach()
    foreach(_n IN LISTS _mis_names)
        if(NOT _guide MATCHES "`${_n}`")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md does not name `${_n}` of ${_mis_header}")
        endif()
    endforeach()
    # 5. the sample sites
    foreach(_d IN LISTS _site_decls)
        string(REGEX REPLACE "inline constexpr uint16_t (kDirect[A-Za-z]+Site) = (0x[0-9A-Fa-f]+)" "\\1;\\2" _site "${_d}")
        list(GET _site 0 _site_name)
        list(GET _site 1 _site_value)
        set(_site_found FALSE)
        foreach(_gl IN LISTS _guide_rows)
            string(FIND "${_gl}" "${_site_name}" _pn)
            string(FIND "${_gl}" "${_site_value}" _pv)
            if(NOT _pn LESS 0 AND NOT _pv LESS 0)
                set(_site_found TRUE)
                break()
            endif()
        endforeach()
        if(NOT _site_found)
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md: no table line holds the site ${_site_name} / ${_site_value}")
        endif()
    endforeach()
    # 6. the capabilities
    foreach(_c IN LISTS _capability_values)
        if(NOT _guide MATCHES "`${_c}`")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md does not name the capability `${_c}`")
        endif()
    endforeach()
    # 7. the two sentences
    foreach(_s IN LISTS _sentences)
        string(FIND "${_spec_folded}" "${_s}" _in_spec)
        if(_in_spec LESS 0)
            set(_bad "${_bad}\n  spec.md no longer holds the sentence '${_s}': update this check with the spec")
        endif()
        string(FIND "${_ticked}" "${_s}" _in_guide)
        if(_in_guide LESS 0)
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md does not state '${_s}'")
        endif()
    endforeach()
    # 8. the record of the moved tests
    foreach(_m IN LISTS _moved)
        if(NOT _guide MATCHES "`${_m}`")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md does not record the moved existing test ${_m}")
        endif()
    endforeach()
    # 10. path references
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
        if(NOT EXISTS "${SOURCE_DIR}/${_p}")
            set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md: path does not exist: ${_p}")
        endif()
    endforeach()
    # 11. no site page, no commit hash
    set(_site "docs" "/site")
    string(JOIN "" _site ${_site})
    if(_guide MATCHES "${_site}")
        set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md names a page of the documentation site")
    endif()
    if(_guide MATCHES "[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]")
        set(_bad "${_bad}\n  DIRECT_INTEGRATOR.md holds a 40-digit hexadecimal word (a commit hash)")
    endif()
endif()

# 9. the architecture reference
_read_required(_arch "DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md")
if(NOT _arch STREQUAL "")
    string(REGEX MATCH "\n\\| 042 direct-integrator[^\n]*" _row13 "${_arch}")
    if(NOT _row13)
        set(_bad "${_bad}\n  RENDER_ARCHITECTURE_REFERENCES.md: no section 13 row for spec 042")
    elseif(NOT _row13 MATCHES "DIRECT_INTEGRATOR\\.md")
        set(_bad "${_bad}\n  RENDER_ARCHITECTURE_REFERENCES.md: the section 13 row of spec 042 does not name DIRECT_INTEGRATOR.md")
    endif()
endif()

if(_bad)
    message(FATAL_ERROR "Direct_DocPaths:${_bad}")
endif()
message(STATUS "Direct_DocPaths: integrator ${_integrator_version}, light ABI ${_light_version}, services ${_services_version}; the guide, the cell-rule table, the measure table, the sample sites and the architecture reference agree")
