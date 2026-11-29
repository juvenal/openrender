# Spec 054 (ShadingRate in every hider), Cell_DocPaths (tasks.md T111; FR-052, US7): the maintained pages and the CLAUDE.md draft tell the truth about the
# cell-shaded camera hits. A cmake -P script (no git call, no build tree): cmake -DROOT=<source root> -P check_doc_paths.cmake. Prints one FAIL line per item and fails at the
# end if any item failed; with every document written it prints "Cell_DocPaths: OK". Modelled on tests/arealight/check_doc_paths.cmake.
#
# The documents: docs/site/content/manual/reference/hiders.md, DEVNOTES_DETAILS/HIDER_PARITY.md, DEVNOTES_DETAILS/RIB_GUIDE.md and
# specs/054-shading-rate-all-hiders/claude-md-draft.md (the draft of the CLAUDE.md edit: the maintainer applies it, no task does).
#
# Items:
#   P1  each of the four documents exists
#   P2  each document cites what it must (the table below: the Option, the legacy value, the shading-time rule, the symbols the draft names, the parity tests)
#   P3  every path a document cites in backticks (src/, tests/, specs/, docs/, DEVNOTES_DETAILS/, examples/, shaders/, man/) exists under ROOT
#   P4  every symbol the documents cite (the list below) is defined under src/ (a name that is not in the tree is a stale or invented citation)
#   P5  hiders.md carries no advice to use the raytrace hider as shading ground truth, and HIDER_PARITY.md no longer says as a standing fact that raytrace "ignores ShadingRate"
#       (it says the gap is closable by the Option and closed at the flip)

if(NOT DEFINED ROOT)
    message(FATAL_ERROR "check_doc_paths.cmake: pass -DROOT=<source root>")
endif()

set(_failed 0)
macro(doc_fail _msg)
    message("FAIL: ${_msg}")
    set(_failed 1)
endmacro()

set(_hiders "docs/site/content/manual/reference/hiders.md")
set(_parity "DEVNOTES_DETAILS/HIDER_PARITY.md")
set(_ribguide "DEVNOTES_DETAILS/RIB_GUIDE.md")
set(_draft "specs/054-shading-rate-all-hiders/claude-md-draft.md")
set(_docs ${_hiders} ${_parity} ${_ribguide} ${_draft})

# page text with newlines folded to spaces
function(page_text _rel _out)
    file(READ "${ROOT}/${_rel}" _t)
    string(REGEX REPLACE "[\r\n]+" " " _t "${_t}")
    set(${_out} "${_t}" PARENT_SCOPE)
endfunction()

# P1
foreach(_d IN LISTS _docs)
    if(NOT EXISTS "${ROOT}/${_d}")
        doc_fail("P1: ${_d} does not exist")
    endif()
endforeach()

# P2: what each document must say (a literal string each)
set(_must_${_hiders} "camerahits" "\"cells\"" "\"hits\"" "static for shading" "frameShadingTime" "Parity_flatshade-cells" "#195" "#196" "shadeGridStratum")
set(_must_${_parity} "camerahits" "cells" "Parity_flatshade-cells" "Parity_aov-cells" "Parity_hifreq-cells")
set(_must_${_ribguide} "camerahits" "cells" "hits")
set(_must_${_draft} "camerahits" "CCellShader" "shadeGridStratum" "frameShadingTime" "hitParameters" "kFrameTimeStrata" "-L cellshading" "Recent Changes" "gotcha 46" "REYES shading vs. sampling trap")
foreach(_d IN LISTS _docs)
    if(NOT EXISTS "${ROOT}/${_d}")
        continue()
    endif()
    page_text("${_d}" _t)
    foreach(_needle IN LISTS _must_${_d})
        string(FIND "${_t}" "${_needle}" _at)
        if(_at EQUAL -1)
            doc_fail("P2: ${_d} does not mention `${_needle}`")
        endif()
    endforeach()
endforeach()

# P3: every cited path exists
foreach(_d IN LISTS _docs)
    if(NOT EXISTS "${ROOT}/${_d}")
        continue()
    endif()
    file(READ "${ROOT}/${_d}" _raw)
    string(REGEX MATCHALL "`[^` \t\r\n]+`" _ticks "${_raw}")
    foreach(_tick IN LISTS _ticks)
        string(REGEX REPLACE "^`(.*)`$" "\\1" _p "${_tick}")
        if(_p MATCHES "^(src|tests|specs|docs|DEVNOTES_DETAILS|examples|shaders|man)/[A-Za-z0-9_./+-]+$" AND NOT _p MATCHES "[*<>]" AND NOT _p MATCHES "/$")
            # a trailing :line or a wildcard is not a path; a cited file with an extension must exist
            if(_p MATCHES "\\.[A-Za-z0-9]+$" AND NOT EXISTS "${ROOT}/${_p}")
                doc_fail("P3: ${_d} cites ${_p}, which does not exist")
            endif()
        endif()
    endforeach()
endforeach()

# P4: every cited symbol is defined under src/
set(_symbols CCellShader CCellDicer CCellLeaf shadeGridStratum shadeGridVertices frameShadingTime kFrameTimeStrata hitParameters setGridShadeObserver prepareToRender shadesOverShutter
    CameraHitShading numCellGridsShaded)
file(GLOB_RECURSE _src_files "${ROOT}/src/ri/*.h" "${ROOT}/src/ri/*.cpp" "${ROOT}/src/common/*.h" "${ROOT}/src/common/*.cpp")
set(_src_text "")
foreach(_f IN LISTS _src_files)
    file(READ "${_f}" _c)
    string(APPEND _src_text "${_c}")
endforeach()
foreach(_d IN LISTS _docs)
    if(NOT EXISTS "${ROOT}/${_d}")
        continue()
    endif()
    page_text("${_d}" _t)
    foreach(_sym IN LISTS _symbols)
        string(FIND "${_t}" "${_sym}" _cited)
        if(NOT _cited EQUAL -1)
            string(FIND "${_src_text}" "${_sym}" _defined)
            if(_defined EQUAL -1)
                doc_fail("P4: ${_d} cites the symbol ${_sym}, which is not in src/")
            endif()
        endif()
    endforeach()
endforeach()

# P5: the stale advice and the stale gap
if(EXISTS "${ROOT}/${_hiders}")
    page_text("${_hiders}" _t)
    if(_t MATCHES "[Uu]se the \\*\\*raytrace hider\\*\\* for shading ground-truth" OR _t MATCHES "raytrace hider for shading ground[- ]truth")
        doc_fail("P5: ${_hiders} still advises the raytrace hider as shading ground truth")
    endif()
endif()
if(EXISTS "${ROOT}/${_parity}")
    page_text("${_parity}" _t)
    if((_t MATCHES "raytrace ignores ShadingRate" OR _t MATCHES "raytrace ignore it entirely") AND NOT _t MATCHES "closed at the flip")
        doc_fail("P5: ${_parity} still lists the raytrace-ignores-ShadingRate gap without the cells account (closed at the flip)")
    endif()
endif()

if(_failed)
    message(FATAL_ERROR "Cell_DocPaths: FAILED")
endif()
message("Cell_DocPaths: OK")
