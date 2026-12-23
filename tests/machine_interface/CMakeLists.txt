# Spec 067 (a machine interface for orender and sloinfo): the tests of label `machine_interface`.
#
# `ctest --test-dir build -L '^machine_interface$'` runs every test registered here (a `-L` is a regular expression). Common_JsonWriter lives in
# tests/unit/common and carries this label too.
#
# The red-first convention of the other specs: a new test is registered inside `if(OPENRENDER_067_RED_TESTS)` (the GUARDED option of mi_test)
# until the code it tests lands, so the tree stays buildable and green at every checkpoint. The option is ON only in a red-evidence configure
# (and by hand), then back OFF; the last code task of each phase moves that phase's tests out of the guard. A test that is green on arrival
# (MachineInterface_InertText) is registered outright. Phase 1's four tests are all outside the guard now.
option(OPENRENDER_067_RED_TESTS "Spec 067: configure the machine interface tests that are red until their phase" OFF)

# The working directory of every test of this directory: <build>/tests/machine_interface/work/<ctest name>. No test writes under /tmp.
set(MI_WORK_ROOT ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${MI_WORK_ROOT})

# The directory of the shipped shaders of the build: the scenes of this spec use these and tests/machine_interface/shaders/ only
set(MI_SHADERPATH "${CMAKE_BINARY_DIR}/shaders")

# mi_program(<target> <kind> <sources...>)
# A program or a library of the tests (the schema checker, the driver). `kind` is EXECUTABLE or STATIC. When a source file does not exist yet
# (the phase has not written it) nothing is defined, except in a red-evidence configure, where the target exists and its one source is an
# #error: building it fails and names the tool, which is the red evidence of a test that needs the tool.
function(mi_program target kind)
    set(missing "")
    foreach(source IN LISTS ARGN)
        if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${source})
            list(APPEND missing ${source})
        endif()
    endforeach()
    if(missing)
        if(OPENRENDER_067_RED_TESTS)
            # the target exists and its only source does not compile: building it is the red evidence
            file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/red_${target}.cpp
                "#error \"spec 067: ${target} does not exist yet (${missing} is not written): red\"\n")
            if(kind STREQUAL "EXECUTABLE")
                add_executable(${target} ${CMAKE_CURRENT_BINARY_DIR}/red_${target}.cpp)
            else()
                add_library(${target} STATIC ${CMAKE_CURRENT_BINARY_DIR}/red_${target}.cpp)
            endif()
        endif()
        return()
    endif()
    if(kind STREQUAL "EXECUTABLE")
        add_executable(${target} ${ARGN})
    else()
        add_library(${target} STATIC ${ARGN})
    endif()
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${target} PRIVATE openrender_common_flags)
endfunction()

# mi_test(<ctest name>
#     [GUARDED]                      register inside if(OPENRENDER_067_RED_TESTS) only
#     [SCRIPT <file.cmake>]          a CMake script run with `cmake -P` (in this directory), with the DEFINES; or
#     [TARGET <name> SOURCES <files>...]   a test program, built from the sources next to this file
#     [LINK <targets>...]            more libraries for the program (it always links openrendercommon; never ribRender_static unless
#                                    asked here, and a test that links libRSLInfo never gets ribRender_static, libRSLRuntime or libRSLShade
#                                    from this helper: Link_InfoRuntimeNotCoLinked reads every link line in the tree)
#     [ARGS <arguments>...]          the arguments of the program
#     [DEFINES <-DNAME=value>...]    the -D arguments of a script
#     [ENVIRONMENT <NAME=value>...]  the environment of the test
#     [LABELS <label>...]            more labels (`machine_interface` is always set)
#     [TIMEOUT <seconds>])           default 120
function(mi_test name)
    cmake_parse_arguments(MI "GUARDED" "SCRIPT;TARGET;TIMEOUT" "SOURCES;LINK;ARGS;DEFINES;ENVIRONMENT;LABELS" ${ARGN})
    if(MI_GUARDED AND NOT OPENRENDER_067_RED_TESTS)
        return()
    endif()
    if(NOT MI_TIMEOUT)
        set(MI_TIMEOUT 120)
    endif()
    set(work ${MI_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    if(MI_SCRIPT)
        add_test(NAME ${name}
            COMMAND ${CMAKE_COMMAND} ${MI_DEFINES} -P ${CMAKE_CURRENT_SOURCE_DIR}/${MI_SCRIPT}
            WORKING_DIRECTORY ${work})
    else()
        add_executable(${MI_TARGET} ${MI_SOURCES})
        target_compile_features(${MI_TARGET} PRIVATE cxx_std_20)
        target_include_directories(${MI_TARGET} PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(${MI_TARGET} PRIVATE openrendercommon openrender_common_flags ${MI_LINK})
        add_test(NAME ${name} COMMAND ${MI_TARGET} ${MI_ARGS} WORKING_DIRECTORY ${work})
    endif()
    set_tests_properties(${name} PROPERTIES TIMEOUT ${MI_TIMEOUT} LABELS "machine_interface;${MI_LABELS}")
    if(MI_ENVIRONMENT)
        set_property(TEST ${name} PROPERTY ENVIRONMENT "${MI_ENVIRONMENT}")
    endif()
endfunction()

# --- the tools -------------------------------------------------------------------------------------------------------------------

# the schema checker: `mi_schema <schema> <instance>` (the subset of JSON Schema of contracts/events.md, "Schema files")
mi_program(mi_schema EXECUTABLE mi_schema.cpp)

# the test driver (mi_driver.h): starts a program, reads its stream while it runs and acts on an event
mi_program(mi_driver STATIC mi_driver.cpp)

# --- the tests of phase 1 ------------------------------------------------------------------------------------------------------

# FR-001, FR-024, SC-003: the text orender prints with no new option is what it was on the starting tree. Green on arrival.
mi_test(MachineInterface_InertText
    SCRIPT test_inert_text.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DSCENES=${CMAKE_CURRENT_SOURCE_DIR}/scenes"
        "-DREF=${CMAKE_CURRENT_SOURCE_DIR}/reference"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_InertText"
        "-DSHADERS=${MI_SHADERPATH}"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>"
    TIMEOUT 300)

# SC-008: the schema checker (the checker is built from mi_schema.cpp)
mi_test(MachineInterface_SchemaChecker
    TARGET test_mi_schema_checker SOURCES test_schema_checker.cpp
    ARGS $<TARGET_FILE:mi_schema> ${CMAKE_CURRENT_SOURCE_DIR}/schema_fixtures)
if(TARGET mi_schema AND TARGET test_mi_schema_checker)
    add_dependencies(test_mi_schema_checker mi_schema)
endif()

# the driver's own test: the test program is also the child it starts
mi_test(MachineInterface_DriverSelfTest
    TARGET test_mi_driver_selftest SOURCES test_driver_selftest.cpp
    LINK mi_driver
    ARGS)

# --- the tests of phase 2: sloinfo --json (US4; FR-021 to FR-023, SC-007) ----------------------------------------------------------
# Green since src/sloinfo has --json (T032, T033); they were red, and guarded, until then.

set(MI_SLOINFO_SCHEMA ${CMAKE_SOURCE_DIR}/DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json)
if(OPENRENDER_HAVE_LLVM)
    set(MI_SLOINFO_FORMATS "rslo,slo")
    set(MI_SLOINFO_JIT ON)
else()
    set(MI_SLOINFO_FORMATS "rslo")
    set(MI_SLOINFO_JIT OFF)
endif()

# FR-021 to FR-023: sloinfo --json equals describeShaderFile() on the 138 shaders, in every format the build has. The program links libRSLInfo (the
# API side) and the driver, never the renderer: Link_InfoRuntimeNotCoLinked.
mi_test(Sloinfo_JsonEqualsApi
    TARGET test_sloinfo_json_equals_api SOURCES test_sloinfo_json_equals_api.cpp
    LINK libRSLInfo mi_driver
    ARGS $<TARGET_FILE:sloinfo> $<TARGET_FILE:mi_schema> ${MI_SLOINFO_SCHEMA} ${MI_SLOINFO_FORMATS}
        ${CMAKE_BINARY_DIR}/shaders ${OPENRENDER_PROBE_SHADER_DIR}
    TIMEOUT 120)
if(TARGET test_sloinfo_json_equals_api)
    add_dependencies(test_sloinfo_json_equals_api sloinfo mi_schema openrender_shaders)
endif()

# FR-021, FR-022, O3: the failures of --json, several files, no file at all, and the text without --json. The `.slo` row of a JIT-less tree
# (`unsupported`) is the same script with JIT=OFF; T160 runs it once at converge.
mi_test(Sloinfo_JsonFailures
    SCRIPT test_sloinfo_json_failures.cmake
    DEFINES
        "-DSLOINFO=$<TARGET_FILE:sloinfo>"
        "-DMI_SCHEMA=$<TARGET_FILE:mi_schema>"
        "-DSCHEMA=${MI_SLOINFO_SCHEMA}"
        "-DSHADER=${CMAKE_BINARY_DIR}/shaders/matte.rslo"
        "-DSHADER2=${CMAKE_BINARY_DIR}/shaders/plastic.rslo"
        "-DSLOSHADER=${CMAKE_BINARY_DIR}/shaders/matte.slo"
        "-DUSAGE=${CMAKE_CURRENT_SOURCE_DIR}/reference/sloinfo-usage.txt"
        "-DWORK=${MI_WORK_ROOT}/Sloinfo_JsonFailures"
        "-DJIT=${MI_SLOINFO_JIT}"
    TIMEOUT 120)
