# Network_DocPaths (spec 034, tasks.md T103, FR-005 in part, FR-025; the kind of Closure_DocPaths and AreaLight_DocPaths). Run as
#   cmake -DSOURCE_DIR=<repo> -P check_doc_paths.cmake
# No git, no build tree: it reads the maintained pages only. Fails when:
#   1. DEVNOTES_DETAILS/RIB_GUIDE.md does not name `Pattern` and the connection string ("reference" and the handle:output form);
#   2. DEVNOTES_DETAILS/BINDINGS_GUIDE.md does not name `Pattern`;
#   3. docs/site/content/manual/reference/patterns.md is missing or does not name `Pattern` and `reference`;
#   4. docs/site/content/manual/_index.md does not link reference/patterns;
#   5. DEVNOTES_DETAILS/CLOSURES.md does not name the connected Bxdf parameters and `connectable`;
#   6. a backticked repository path of the new documentation (the site page, the Pattern section of the RIB guide, the networks section of CLOSURES.md) does not exist:
#      a path starts at src/, tests/, specs/, docs/, shaders/, examples/ or DEVNOTES_DETAILS/, has no space, wildcard, brace or placeholder, and ends in '/' or has an extension.
# A missing document is a failure, not a skip.
if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "check_doc_paths.cmake: SOURCE_DIR is not set")
endif()
set(_bad "")

function(_read_required out path)
    if(NOT EXISTS "${SOURCE_DIR}/${path}")
        set(_bad "${_bad}\n  missing document: ${path}" PARENT_SCOPE)
        set(${out} "" PARENT_SCOPE)
        return()
    endif()
    file(READ "${SOURCE_DIR}/${path}" _text)
    set(${out} "${_text}" PARENT_SCOPE)
endfunction()

# the repository paths a text names in backticks that do not exist
function(_missing_paths out label text)
    set(_missing "")
    string(REGEX MATCHALL "`[^`\n]+`" _tokens "${text}")
    list(REMOVE_DUPLICATES _tokens)
    foreach(_t IN LISTS _tokens)
        string(REGEX REPLACE "^`(.*)`$" "\\1" _p "${_t}")
        if(_p MATCHES "[ *{}<>$|(),;=]" OR NOT _p MATCHES "^(src|tests|specs|docs|shaders|examples|DEVNOTES_DETAILS)/")
            continue()
        endif()
        if(NOT (_p MATCHES "/$" OR _p MATCHES "\\.[A-Za-z0-9]+$"))
            continue()
        endif()
        if(NOT EXISTS "${SOURCE_DIR}/${_p}")
            set(_missing "${_missing}\n  ${label}: path does not exist: ${_p}")
        endif()
    endforeach()
    set(${out} "${_missing}" PARENT_SCOPE)
endfunction()

# 1. the RIB guide
_read_required(_rib "DEVNOTES_DETAILS/RIB_GUIDE.md")
if(NOT _rib STREQUAL "")
    if(NOT _rib MATCHES "Pattern")
        set(_bad "${_bad}\n  RIB_GUIDE.md does not name Pattern")
    endif()
    if(NOT _rib MATCHES "\"reference " OR NOT _rib MATCHES "handle:output")
        set(_bad "${_bad}\n  RIB_GUIDE.md does not state the connection string (\"reference <type> <name>\" [\"handle:output\"])")
    endif()
    string(FIND "${_rib}" "## `Pattern`" _at)
    if(_at EQUAL -1)
        set(_bad "${_bad}\n  RIB_GUIDE.md has no '## `Pattern`' section")
    else()
        string(SUBSTRING "${_rib}" ${_at} -1 _section)
        string(SUBSTRING "${_section}" 3 -1 _rest)
        string(FIND "${_rest}" "\n## " _end)
        if(NOT _end EQUAL -1)
            string(SUBSTRING "${_section}" 0 ${_end} _section)
        endif()
        _missing_paths(_m "RIB_GUIDE.md" "${_section}")
        set(_bad "${_bad}${_m}")
    endif()
endif()

# 2. the bindings guide
_read_required(_bindings "DEVNOTES_DETAILS/BINDINGS_GUIDE.md")
if(NOT _bindings STREQUAL "" AND NOT _bindings MATCHES "Pattern")
    set(_bad "${_bad}\n  BINDINGS_GUIDE.md does not name Pattern")
endif()

# 3. the site page
_read_required(_page "docs/site/content/manual/reference/patterns.md")
if(NOT _page STREQUAL "")
    foreach(_name Pattern reference)
        if(NOT _page MATCHES "${_name}")
            set(_bad "${_bad}\n  the site page patterns.md does not name ${_name}")
        endif()
    endforeach()
    _missing_paths(_m "patterns.md" "${_page}")
    set(_bad "${_bad}${_m}")
endif()

# 4. the manual index links it
_read_required(_index "docs/site/content/manual/_index.md")
if(NOT _index STREQUAL "" AND NOT _index MATCHES "reference/patterns")
    set(_bad "${_bad}\n  docs/site/content/manual/_index.md does not link the patterns page (reference/patterns)")
endif()

# 5. the closure guide: connected Bxdf parameters
_read_required(_closures "DEVNOTES_DETAILS/CLOSURES.md")
if(NOT _closures STREQUAL "")
    foreach(_name connectable buildPoint)
        if(NOT _closures MATCHES "${_name}")
            set(_bad "${_bad}\n  CLOSURES.md does not name ${_name}")
        endif()
    endforeach()
    string(FIND "${_closures}" "## Connected Bxdf parameters" _cat)
    if(_cat EQUAL -1)
        set(_bad "${_bad}\n  CLOSURES.md has no '## Connected Bxdf parameters' section")
    else()
        string(SUBSTRING "${_closures}" ${_cat} -1 _csection)
        string(SUBSTRING "${_csection}" 3 -1 _crest)
        string(FIND "${_crest}" "\n## " _cend)
        if(NOT _cend EQUAL -1)
            string(SUBSTRING "${_csection}" 0 ${_cend} _csection)
        endif()
        _missing_paths(_m "CLOSURES.md (connected parameters)" "${_csection}")
        set(_bad "${_bad}${_m}")
    endif()
endif()

if(_bad)
    message(FATAL_ERROR "Network_DocPaths:${_bad}")
endif()
message(STATUS "Network_DocPaths: the RIB and bindings guides, the closure guide, the site page and the manual index agree")
