# Direct_DocPaths_Mutation (spec 042, tasks.md T138, FR-041; the kind of LightService_DocPaths_Mutation). Run as
#   cmake -DSOURCE_DIR=<repo> -DSCRATCH_DIR=<a directory under the build tree> -P check_doc_paths_mutation.cmake
#
# Direct_DocPaths is only worth having if it fails when a document drifts. This script copies the files the check reads into a scratch tree (the guide, the three
# headers of the versions, the four headers of the names, the two contracts, the spec and the architecture reference; every other path the guide quotes becomes an empty
# placeholder, so the path check has something to find), runs the check on it unchanged (it must pass), then breaks ONE thing at a time in a fresh copy and requires the check to
# fail and to say what is wrong, in the words of that check:
#   a missing guide, a missing statement of each of the three versions, each of the three headers' versions moving, a history row the guide lacks, a wrong cell-rule row (in the
#   guide and a new row of the contract), a wrong measure row (in the guide and a new row of the contract), a name of misContract.h the guide lacks, a wrong and a missing site value,
#   a capability the guide lacks, the intensity sentence and the shadow-caster sentence gone from the guide, a moved existing test the record lacks, the section 13 row, a quoted path
#   that does not exist, a page of the documentation site and a 40-digit hexadecimal word.
# The scratch tree is under the build tree, never the system temporary directory, and is removed when every run behaved.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED SOURCE_DIR OR NOT DEFINED SCRATCH_DIR)
    message(FATAL_ERROR "check_doc_paths_mutation.cmake: SOURCE_DIR and SCRATCH_DIR are required")
endif()
get_filename_component(_here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
set(_check "${_here}/check_doc_paths.cmake")

set(_guide "DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md")
set(_integrator_header "src/ri/transport/integratorAbi.h")
set(_light_header "src/libshader/lights/lightAbi.h")
set(_services_header "src/libshader/shading/rendererServices.h")
set(_mis_header "src/libshader/lights/misContract.h")
set(_sampling_header "src/common/sampling.h")
set(_capability_header "src/ri/transport/capability.h")
set(_cells_contract "specs/042-direct-integrator/contracts/estimator-and-cells.md")
set(_mis_contract "specs/042-direct-integrator/contracts/mis-pdf.md")
set(_spec "specs/042-direct-integrator/spec.md")
set(_arch "DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md")
set(_files "${_guide}" "${_integrator_header}" "${_light_header}" "${_services_header}" "${_mis_header}" "${_sampling_header}" "${_capability_header}" "${_cells_contract}"
    "${_mis_contract}" "${_spec}" "${_arch}")

# a spelled-out site path would be a dependency of a test on the site: it is built from two pieces
set(_site_a "docs")
set(_site_b "/site/content/manual/reference/area-lights.md")

# -- the scratch tree: the copies, and a placeholder for each repository path the guide quotes (the filter of the check, section 10)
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
            message(FATAL_ERROR "Direct_DocPaths_Mutation: the guide quotes a path that does not exist, so the unmutated check would fail: ${_p}")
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
                message(FATAL_ERROR "Direct_DocPaths_Mutation ${name}: the text to break is not in ${file} (the document changed; update the mutation): ${a}")
            endif()
            string(REPLACE "${a}" "${_new}" _t "${_t}")
        elseif(mode STREQUAL "APPEND")
            string(APPEND _t "\n${a}\n")
        else()
            message(FATAL_ERROR "Direct_DocPaths_Mutation ${name}: unknown mode ${mode}")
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

# 1. the guide is gone
mutate(missing_guide "${_guide}" "missing document: DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md" REMOVE "")
# 2. the guide no longer states a version (each of the three)
mutate(no_integrator_version "${_guide}" "does not state 'integrator abi version M.m.p'"
    REPLACE "The integrator ABI version 2.1.0" "The integrator interface")
mutate(no_light_version "${_guide}" "does not state 'light abi version M.m.p'"
    REPLACE "The light ABI version 1.1.0" "The light interface")
mutate(no_services_version "${_guide}" "does not state 'renderer services version M.m.p'"
    REPLACE "The renderer services version 2.10.0" "The renderer services interface")
# 3. a header's version moves, the guide does not (each of the three)
mutate(integrator_version "${_integrator_header}" "the header's integrator abi version is 2.2.0"
    REPLACE "OR_ABI_VERSION(2, 1, 0)" "OR_ABI_VERSION(2, 2, 0)")
mutate(light_version "${_light_header}" "the header's light abi version is 1.2.0"
    REPLACE "#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION(1, 1, 0)" "#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION(1, 2, 0)")
mutate(services_version "${_services_header}" "the header's renderer services version is 2.11.0"
    REPLACE "kRendererServicesVersion{2, 10, 0}" "kRendererServicesVersion{2, 11, 0}")
# 4. the header's history table gains a row the guide has not
mutate(history_row "${_integrator_header}" "its version-history table has no row for 2.2.0"
    REPLACE "\n *   |---|---|" "\n *   |---|---|\n *   | 2.2.0 | A row the guide does not have. |")
# 5. a cell-rule row: the guide's text changes, then the contract gains a row
mutate(cell_rule_guide "${_guide}" "no line holds the cell-rule row `direct` / `Bxdf` / ignored"
    REPLACE "| `direct` | `Bxdf` | ignored | trees built and delivered (capture or frame consumer); lit by the integrator |" "| `direct` | `Bxdf` | ignored | trees built and thrown away |")
mutate(cell_rule_contract "${_cells_contract}" "no line holds the cell-rule row `direct` / `Volume` / any"
    REPLACE "`closuremode` on a `Surface` object under `direct`" "| `direct` | `Volume` | any | a row the guide does not have |\n\n`closuremode` on a `Surface` object under `direct`")
# 6. a measure row: the guide's text changes, then the contract gains a row
mutate(measure_guide "${_guide}" "no line holds the measure row BSDF / a lobe that is not delta / `SOLID_ANGLE`"
    REPLACE "| BSDF | a lobe that is not delta | `OrBsdfTable::sample`'s `pdfForward` | `SOLID_ANGLE` | none |" "| BSDF | a lobe that is not delta | `OrBsdfTable::sample`'s `pdfForward` | `AREA` | none |")
mutate(measure_contract "${_mis_contract}" "no line holds the measure row light / `newkind` / `NEWMEASURE`"
    REPLACE "\nRadiance-equivalent of a `boundarea` contribution" "| light | `newkind` | the answer's `pdf` | `NEWMEASURE` | none |\n\nRadiance-equivalent of a `boundarea` contribution")
# 7. a name of misContract.h the guide does not have
mutate(mis_name "${_mis_header}" "does not name `luminanceWeight`"
    REPLACE "inline float powerHeuristic(" "inline float luminanceWeight(")
# 8. a site value the header changes, a site the guide does not know
mutate(site_value "${_sampling_header}" "no table line holds the site kDirectBsdfSite / 0xFF5A"
    REPLACE "kDirectBsdfSite = 0xFF50;" "kDirectBsdfSite = 0xFF5A;")
mutate(site_name "${_sampling_header}" "no table line holds the site kDirectExtraSite / 0xFF5B"
    REPLACE "inline constexpr uint16_t kDirectLayerSite = 0xFF53;" "inline constexpr uint16_t kDirectLayerSite = 0xFF53;\n    inline constexpr uint16_t kDirectExtraSite = 0xFF5B;")
# 9. a capability value the header changes
mutate(capability "${_capability_header}" "does not name the capability `ray-occluder`"
    REPLACE "#define OR_CAP_RAY_OCCLUSION \"ray-occlusion\"" "#define OR_CAP_RAY_OCCLUSION \"ray-occluder\"")
# 10. the two sentences leave the guide, and one leaves the spec
mutate(intensity_sentence "${_guide}" "does not state 'multiplies every light contribution by pi, for every light kind'"
    REPLACE "multiplies every light contribution by pi, for every light kind" "scales its light terms")
mutate(shadow_sentence "${_guide}" "does not state 'an occluder casts a shadow only if it carries"
    REPLACE "An occluder casts a shadow only if it carries" "Some occluders cast shadows")
mutate(spec_sentence "${_spec}" "spec.md no longer holds the sentence 'emission is added unscaled'"
    REPLACE "Emission is added unscaled" "Emission is added")
# 11. the record of a moved existing test loses a path
mutate(moved_record "${_guide}" "does not record the moved existing test tests/lights/test_light_registry.cpp"
    REPLACE "`tests/lights/test_light_registry.cpp`" "the light registry test")
# 12. the section 13 row of 042 stops naming the guide
mutate(section_13 "${_arch}" "the section 13 row of spec 042 does not name DIRECT_INTEGRATOR.md"
    REPLACE "`DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`" "the guide")
# 13. a quoted path that does not exist
mutate(missing_path "${_guide}" "path does not exist: src/ri/transport/doesNotExist.cpp"
    APPEND "`src/ri/transport/doesNotExist.cpp`")
# 14. a page of the documentation site
mutate(site_page "${_guide}" "names a page of the documentation site"
    APPEND "See ${_site_a}${_site_b}.")
# 15. a commit hash
mutate(commit_hash "${_guide}" "holds a 40-digit hexadecimal word"
    APPEND "abcdef0123456789abcdef0123456789abcdef01")

if(_failures)
    message(FATAL_ERROR "Direct_DocPaths_Mutation:${_failures}")
endif()
file(REMOVE_RECURSE "${SCRATCH_DIR}")
message(STATUS "Direct_DocPaths_Mutation: the unmutated copies pass and each of the ${_count} broken copies fails with its own message")
