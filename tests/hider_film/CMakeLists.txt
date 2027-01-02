# Spec 064 (hider host interface): the tests of the film (label `hider_film`: ctest -L '^hider_film$'); the everyday run also carries `unit`.
#
#   HiderFilm_Default            a film with no layout, filter or deep output (the 2.1.0 shape) is legal; the default film of no frame has a zero layout and a filter with a function
#   HiderFilm_Layout             the layout the hiders read equals the CRenderer statics in six AOV configurations
#   HiderFilm_Filter             the filter the hiders read (width, height, mode, kernel, function) equals the CRenderer statics in both modes (spec 064 phase 4)
#   HiderFilm_IntegratorFrame    the OrIntegratorFrame an integrator is given equals what the film's layout says; rendererTransport.cpp reads no layout static
#   HiderFilm_Deep_Tile          the hiders' film has a deep output only with a deep shadow file; beginTile locks and answers the position, endTile writes, records the index and unlocks (spec 064 phase 5)
#   HiderFilm_Deep_FailedWrite   a failed endTile reports one CODE_SYSTEM error, records no index entry and releases the lock
#   HiderFilm_Deep_NullInRender  the film an integrator's render is given has no deep output, the hiders' film of a deep-shadow frame has one
#   FilmAbi_C17                  film.h compiles as strict C17; the sizes and offsets of the appended structs and pointers (the 2.2.0 members only)
#
# A test renders a real reyes frame through the C API with a double integrator ("hftest-integrator", filmDouble.cpp) that snapshots what the core gave it
# and what the hiders read (hiderFilm(), the CRenderer statics) at prepare, which runs after the hiders are built. The tests name CRenderer statics, as a
# test may; nothing in src/ names them here. Every test runs in its own working directory (build/tests/hider_film/work/<ctest name>). The three
# deep-output tests (phase 5) call the film's deep output over a file double (a temporary file and a zeroed index in the CRenderer statics, the
# core's mutex made by the test) or render a frame through a second double, "hftest-render-integrator", that has a `render` slot and records the
# film it is given.

set(HF_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../unit/registry)
set(HF_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

add_executable(test_hider_film test_hider_film.cpp filmDouble.cpp)
target_compile_features(test_hider_film PRIVATE cxx_std_20)
target_include_directories(test_hider_film PRIVATE ${HF_INCLUDES})
target_compile_definitions(test_hider_film PRIVATE HF_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")
target_link_libraries(test_hider_film PRIVATE ribRender libshader_shading openrendercommon)
add_dependencies(test_hider_film openrender_shaders)

# hf_test(<ctest name> [ARGS ...])
function(hf_test name)
    cmake_parse_arguments(ARG "" "" "ARGS" ${ARGN})
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND test_hider_film ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300 LABELS "hider_film;unit" ENVIRONMENT "${HF_ENV}")
endfunction()

hf_test(HiderFilm_Default ARGS default)
hf_test(HiderFilm_Layout ARGS layout)
hf_test(HiderFilm_Filter ARGS filter)
hf_test(HiderFilm_IntegratorFrame ARGS integrator)
hf_test(HiderFilm_Deep_Tile ARGS deeptile)
hf_test(HiderFilm_Deep_FailedWrite ARGS deepfailed)
hf_test(HiderFilm_Deep_NullInRender ARGS deepnull)

# FilmAbi_C17: a C program, strict C17 (the film header names no C++ type and is not included as C++ here)
add_executable(film_abi_c17 film_abi_c17.c)
set_target_properties(film_abi_c17 PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(film_abi_c17 PRIVATE -std=c17 -Wall -Wextra -Wpedantic -Werror)
target_include_directories(film_abi_c17 PRIVATE ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include)
add_test(NAME FilmAbi_C17 COMMAND film_abi_c17)
set_tests_properties(FilmAbi_C17 PROPERTIES TIMEOUT 60 LABELS "hider_film;unit")
