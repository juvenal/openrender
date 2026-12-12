# The first-scene samples of examples/bindings, which docs/RI_API.md shows, and the call table of that document (label bindings).
#
#   Bindings_FirstScene_C          the C sample renders in its own process (RiBegin(RI_NULL)) and writes first_scene.tif
#   Bindings_FirstScene_CRib       the C sample writes RIB (RiBegin("first_scene.rib")) and orender renders that file
#   Bindings_FirstScene_Python     the Python sample writes RIB equal to first_scene.rib here (the "##" header lines aside)
#   Bindings_FirstScene_Lua        the same for the Lua sample: Python and Lua write the same scene, byte for byte
#   Bindings_FirstScene_RenderRib  orender renders the reference RIB, so the text the bindings write is a scene that renders
#   Docs_RiApiTable                docs/RI_API.md's generated parts (the call table and the samples) match their sources
#
# The Python and Lua tests are registered only when the interpreter is found; a host without one records a skip message.
set(_work ${CMAKE_CURRENT_BINARY_DIR}/work)
set(_env "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
set(_run ${CMAKE_CURRENT_SOURCE_DIR}/run_first_scene.cmake)
set(_reference ${CMAKE_CURRENT_SOURCE_DIR}/first_scene.rib)
set(_samples ${CMAKE_SOURCE_DIR}/examples/bindings)

# The C sample is compiled as the documentation shows it: C, ri.h, the renderer library and libRIBCommon (the RI_* tokens;
# only macOS re-exports it through libRIBRender)
add_executable(bindings_first_scene ${_samples}/c-c++/first_scene.c)
set_target_properties(bindings_first_scene PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
target_include_directories(bindings_first_scene PRIVATE ${CMAKE_SOURCE_DIR}/src/ri/parse)
target_link_libraries(bindings_first_scene PRIVATE openrender_common_flags ribRender openrendercommon)
add_dependencies(bindings_first_scene openrender_shaders file)

foreach(_name C CRib RenderRib)
    file(MAKE_DIRECTORY ${_work}/${_name})
endforeach()
add_test(NAME Bindings_FirstScene_C
    COMMAND ${CMAKE_COMMAND} -DMODE=render "-DCOMMAND=$<TARGET_FILE:bindings_first_scene>" -P ${_run}
    WORKING_DIRECTORY ${_work}/C)
add_test(NAME Bindings_FirstScene_CRib
    COMMAND ${CMAKE_COMMAND} -DMODE=ribrender "-DCOMMAND=$<TARGET_FILE:bindings_first_scene>|first_scene.rib"
            "-DRENDERER=$<TARGET_FILE:orender>" -P ${_run}
    WORKING_DIRECTORY ${_work}/CRib)
add_test(NAME Bindings_FirstScene_RenderRib
    COMMAND ${CMAKE_COMMAND} -DMODE=ribrender "-DCOMMAND=${CMAKE_COMMAND}|-E|copy|${_reference}|first_scene.rib"
            "-DRENDERER=$<TARGET_FILE:orender>" -P ${_run}
    WORKING_DIRECTORY ${_work}/RenderRib)
set(_tests Bindings_FirstScene_C Bindings_FirstScene_CRib Bindings_FirstScene_RenderRib)

find_program(OR_BINDINGS_PYTHON NAMES python3 python)
find_program(OR_BINDINGS_LUA NAMES lua lua5.4 lua5.3 luajit)
if(OR_BINDINGS_PYTHON)
    file(MAKE_DIRECTORY ${_work}/Python)
    add_test(NAME Bindings_FirstScene_Python
        COMMAND ${CMAKE_COMMAND} -DMODE=rib "-DCOMMAND=${OR_BINDINGS_PYTHON}|${_samples}/python/first_scene.py|first_scene.rib"
                "-DREFERENCE=${_reference}" -P ${_run}
        WORKING_DIRECTORY ${_work}/Python)
    add_test(NAME Docs_RiApiTable
        COMMAND ${OR_BINDINGS_PYTHON} ${CMAKE_SOURCE_DIR}/docs/tools/ri-api-table.py --check --root ${CMAKE_SOURCE_DIR})
    list(APPEND _tests Bindings_FirstScene_Python Docs_RiApiTable)
else()
    message(STATUS "Bindings_FirstScene_Python and Docs_RiApiTable skipped: no python3 found")
endif()
if(OR_BINDINGS_LUA)
    file(MAKE_DIRECTORY ${_work}/Lua)
    add_test(NAME Bindings_FirstScene_Lua
        COMMAND ${CMAKE_COMMAND} -DMODE=rib "-DCOMMAND=${OR_BINDINGS_LUA}|${_samples}/lua/first_scene.lua|first_scene.rib"
                "-DREFERENCE=${_reference}" -P ${_run}
        WORKING_DIRECTORY ${_work}/Lua)
    list(APPEND _tests Bindings_FirstScene_Lua)
else()
    message(STATUS "Bindings_FirstScene_Lua skipped: no lua interpreter found")
endif()

set_tests_properties(${_tests} PROPERTIES TIMEOUT 120 LABELS "bindings" ENVIRONMENT "${_env}")
