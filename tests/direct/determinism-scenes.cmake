# Spec 042 (tasks.md T139): the determinism sweep entries of the direct integrator, 6 scenes x 3 camera hiders x 2 light-shader formats = 36 entries,
# DeterminismSweep_direct-<scene>-<hider>-<format>, label `determinism-sweep` only (no `determinism`, `visual` or `regression` label: they are not in the default set, whose
# direct members are the thread-identity tests of Phases 3 and 5). Each renders at -t:1, the default thread count, -t:2, -t:4 and -P:2 (add_determinism_sweep of
# tests/visual/CMakeLists.txt) and requires its float image bit-identical across them. The scenes are generated (specs/042-direct-integrator/tools/gen_scenes.py, the sweep
# table, tests/direct/sweep/) and use shipped shaders and the built-in Bxdfs only; the light shaders run as .rslo or .slo as the scene's `shaderformat` says, and the -slo
# entries are disabled without the JIT by add_determinism_sweep itself (GitHub #281).
#
# add_determinism_sweep and the variables it reads (the sweep's sampler line, its default configurations, its label and the visual suite's environment) are tests/visual's,
# and a CMake function reads its caller's directory scope, which this directory does not share with tests/visual: they are taken from that directory by name. Nothing of
# tests/visual is edited (it is an existing test file); the entries are exactly what a call from there would register.
foreach(_name DETERMINISM_SWEEP_LINE DETERMINISM_DEFAULT_CONFIGS DETERMINISM_SWEEP_LABELS VISUAL_ENV)
    get_directory_property(${_name} DIRECTORY ${CMAKE_SOURCE_DIR}/tests/visual DEFINITION ${_name})
    if("${${_name}}" STREQUAL "")
        message(FATAL_ERROR "tests/direct/determinism-scenes.cmake: tests/visual defines no ${_name} (the sweep's entries would lose their label, sampler or environment)")
    endif()
endforeach()
if(NOT COMMAND add_determinism_sweep)
    message(FATAL_ERROR "tests/direct/determinism-scenes.cmake: add_determinism_sweep is not defined (tests/direct must be added after tests/visual)")
endif()

foreach(_scene diffuse plastic arealight emissive transparent motion)
    foreach(_hider reyes zbuffer raytrace)
        foreach(_format rslo slo)
            set(_entry direct-${_scene}-${_hider}-${_format})
            add_determinism_sweep(${_entry} tests/direct/sweep/${_entry}.rib ${_entry}.tif FLOAT)
        endforeach()
    endforeach()
endforeach()
