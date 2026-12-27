# Spec 044 (tasks.md T157, T159): the determinism sweep entries of the RSL 2.0 consumers, 4 scenes x 3 camera hiders x 2 shader formats = 24 entries,
# DeterminismSweep_rsl2-<scene>-<hider>-<format>, label `determinism-sweep` only (no `determinism`, `visual` or `regression` label: the default set is unchanged). Each renders at
# -t:1, the default thread count, -t:2, -t:4 and -P:2 (add_determinism_sweep of tests/visual/CMakeLists.txt) and requires its float image bit-identical across them. The scenes are
# generated (specs/044-rsl2-structs-arrays/tools/gen_scenes.py, tests/rsl2/sweep/): a struct round trip, an array of structs with member arrays, a pushing loop and a mixed one. The
# -slo entries are disabled without the JIT by add_determinism_sweep itself (GitHub #281).
#
# add_determinism_sweep and the variables it reads are tests/visual's, and a CMake function reads its caller's directory scope, which this directory does not share with tests/visual:
# they are taken from that directory by name (as tests/direct/determinism-scenes.cmake does). Nothing of tests/visual is edited. The sweep's shader search path is the visual
# suite's, which does not hold this directory's shaders: each entry's environment is replaced by the visual one with SHADERS set to the shipped shaders, the probes and the
# objects of this directory (the .slo directory alone for a -slo entry, so a scene that asks for `slo` is never answered by the .rslo of the same name).
foreach(_name DETERMINISM_SWEEP_LINE DETERMINISM_DEFAULT_CONFIGS DETERMINISM_SWEEP_LABELS VISUAL_ENV)
    get_directory_property(${_name} DIRECTORY ${CMAKE_SOURCE_DIR}/tests/visual DEFINITION ${_name})
    if("${${_name}}" STREQUAL "")
        message(FATAL_ERROR "tests/rsl2/determinism-scenes.cmake: tests/visual defines no ${_name} (the sweep's entries would lose their label, sampler or environment)")
    endif()
endforeach()
if(NOT COMMAND add_determinism_sweep)
    message(FATAL_ERROR "tests/rsl2/determinism-scenes.cmake: add_determinism_sweep is not defined (tests/rsl2 must be added after tests/visual)")
endif()

set(_rsl2_sweep_env ${VISUAL_ENV})
list(FILTER _rsl2_sweep_env EXCLUDE REGEX "^SHADERS=")

foreach(_scene struct structarray push mixed)
    foreach(_hider reyes zbuffer raytrace)
        foreach(_format ${_rsl2_formats})
            set(_entry rsl2-${_scene}-${_hider}-${_format})
            add_determinism_sweep(${_entry} tests/rsl2/sweep/${_entry}.rib ${_entry}.tif FLOAT)
            if("${_format}" STREQUAL "slo")
                set(_path "${RSL2_SLO_DIR}:${OPENRENDER_TEST_SHADERPATH}")
            else()
                set(_path "${RSL2_SHADER_DIR}:${OPENRENDER_TEST_SHADERPATH}")
            endif()
            set_property(TEST DeterminismSweep_${_entry} PROPERTY ENVIRONMENT "${_rsl2_sweep_env};SHADERS=${_path}")
        endforeach()
    endforeach()
endforeach()
