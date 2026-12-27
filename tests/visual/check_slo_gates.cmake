# Checks that every -slo test is DISABLED exactly when the build has no JIT (GitHub #281). An -slo scene loads its shaders as .slo;
# without the JIT the loader falls back to the .rslo, so the test would run the interpreter and pass, which proves nothing.
# Three registration macros (add_arealight_probe, add_lightcategory_probe, add_lightsource_probe) never disabled theirs, because a macro
# parameter in a bare if() is not a variable; other registrations had no gate or ran it too early.
#
# The rule is by name: a test whose name ends in -slo or _slo, or contains -slo- or -slo_, is an -slo test ("rslo" never matches). The check
# reads the registered tests back from ctest itself (--show-only=json-v1), so it sees what the gates really did; no git, no source scan.
#   -DCTEST=<ctest> -DBUILD_DIR=<build tree> -DHAVE_LLVM=<ON|OFF>
# Optional, for a mutation run: -DGENERIC=<regex> replaces the name rule, -DFAMILIES="<name>=<regex>;..." replaces the families.
#
# Every family below must match at least one test, so a pattern or a rename that matches nothing fails instead of passing (a check
# that reads nothing passes). A test the rule matches that no family names is still checked; the families only guard the pattern.
if(NOT GENERIC)
    set(GENERIC "(-slo|_slo)$|-slo-|-slo_")
endif()
if(NOT FAMILIES)
    set(FAMILIES
        "AreaLightProbe=^AreaLightProbe_.*-slo_"
        "AreaLightControls=^AreaLight_Controls_Render_.*-slo_"
        "AreaLightPairs=^AreaLight_Controls_Render_Pairs-slo$"
        "LightCategory=^LightCategory_.*-slo-"
        "LightSource=^LightSource_.*-slo-"
        "VisualSoftshadow=^Visual_arealight-softshadow-.*-slo$"
        "SamplingOption=^SamplingOption_RslQuery_.*_slo$"
        "SamplingJitParity=^SamplingJitParity_RandomProbe.*_slo$"
        "GiDet=^GiDet_.*_slo$"
        "LightGlobals=^LightGlobals_.*-slo$"
        "DeterminismSweep=^DeterminismSweep_.*-slo$")
endif()
# Allowed to stay enabled without the JIT, with the reason:
#   VisualSetup_*-slo-clean   a `cmake -E rm -f` of a stale photon-map file before the photon scene, no render and no shader
set(ALLOWED "^VisualSetup_.*-slo-clean$")

execute_process(COMMAND ${CTEST} -R "${GENERIC}" --show-only=json-v1
    WORKING_DIRECTORY ${BUILD_DIR}
    OUTPUT_VARIABLE _json ERROR_VARIABLE _err RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "ctest --show-only failed (${_rc}): ${_err}")
endif()
string(JSON _n LENGTH "${_json}" tests)
if(_n EQUAL 0)
    message(FATAL_ERROR "no test matches ${GENERIC}; the check reads nothing")
endif()

set(_names "")
set(_wrong 0)
math(EXPR _last "${_n} - 1")
foreach(_i RANGE ${_last})
    # One lookup in the whole list per test: every later read is from this test's own small entry. A lookup that names a path from
    # the root reads the whole list again, and the name and each property were read that way, so the time grew with the number
    # of tests times the size of the list (it passed in 95 s on 5280 tests and timed out at 300 s on 6963).
    string(JSON _entry GET "${_json}" tests ${_i})
    string(JSON _tname GET "${_entry}" name)
    list(APPEND _names "${_tname}")
    if(_tname MATCHES "${ALLOWED}")
        continue()
    endif()
    set(_disabled FALSE)
    string(JSON _np LENGTH "${_entry}" properties)
    if(_np GREATER 0)
        math(EXPR _plast "${_np} - 1")
        foreach(_j RANGE ${_plast})
            string(JSON _pname GET "${_entry}" properties ${_j} name)
            if(_pname STREQUAL "DISABLED")
                string(JSON _pval GET "${_entry}" properties ${_j} value)
                if(_pval)
                    set(_disabled TRUE)
                endif()
            endif()
        endforeach()
    endif()
    if(HAVE_LLVM AND _disabled)
        message(SEND_ERROR "${_tname} is DISABLED although the build has the JIT")
        math(EXPR _wrong "${_wrong} + 1")
    elseif(NOT HAVE_LLVM AND NOT _disabled)
        message(SEND_ERROR "${_tname} is enabled in a build without the JIT (it would run the interpreter and pass)")
        math(EXPR _wrong "${_wrong} + 1")
    endif()
endforeach()

set(_failed FALSE)
foreach(_fam ${FAMILIES})
    string(REGEX MATCH "^([^=]+)=(.*)$" _unused "${_fam}")
    set(_fname "${CMAKE_MATCH_1}")
    set(_fre "${CMAKE_MATCH_2}")
    set(_count 0)
    foreach(_t ${_names})
        if(_t MATCHES "${_fre}")
            math(EXPR _count "${_count} + 1")
        endif()
    endforeach()
    message(STATUS "${_fname}: ${_count} tests")
    if(_count EQUAL 0)
        message(SEND_ERROR "${_fname}: no test matches ${_fre}; the family reads nothing")
        set(_failed TRUE)
    endif()
endforeach()
message(STATUS "${_n} -slo tests read, ${_wrong} wrong (HAVE_LLVM=${HAVE_LLVM})")
if(_failed OR _wrong GREATER 0)
    message(FATAL_ERROR "SloGates: failed")
endif()
