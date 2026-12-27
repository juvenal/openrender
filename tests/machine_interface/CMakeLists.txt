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
#     [INCLUDES <dirs>...]           more include directories for the program
#     [LINK <targets>...]            more libraries for the program (it always links openrendercommon; never ribRender_static unless
#                                    asked here, and a test that links libRSLInfo never gets ribRender_static, libRSLRuntime or libRSLShade
#                                    from this helper: Link_InfoRuntimeNotCoLinked reads every link line in the tree)
#     [ARGS <arguments>...]          the arguments of the program
#     [DEFINES <-DNAME=value>...]    the -D arguments of a script
#     [ENVIRONMENT <NAME=value>...]  the environment of the test
#     [LABELS <label>...]            more labels (`machine_interface` is always set)
#     [TIMEOUT <seconds>])           default 120
function(mi_test name)
    cmake_parse_arguments(MI "GUARDED" "SCRIPT;TARGET;TIMEOUT" "SOURCES;INCLUDES;LINK;ARGS;DEFINES;ENVIRONMENT;LABELS" ${ARGN})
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
        target_include_directories(${MI_TARGET} PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR} ${MI_INCLUDES})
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

# --- the tests of phase 3: the capability report (US2; FR-013 to FR-016, SC-006) -------------------------------------------------------
# Red until src/ri/render/capabilities.* and `orender --capabilities` exist (T048 to T051); registered in the guard until then.

# The fixture display modules (T040): a MODULE per file of fixtures/, suffix .dsply, built next to each other in <build>/tests/machine_interface/fixtures.
# The tests copy what they need into their own directories. A module reads nothing but orplugin.h.
set(MI_FIXTURE_DIR ${CMAKE_CURRENT_BINARY_DIR}/fixtures)
foreach(fixture display_v2 display_noversion display_v9 shadeop_like display_noisy display_sigterm)
    add_library(mi_${fixture} MODULE fixtures/${fixture}.c)
    set_target_properties(mi_${fixture} PROPERTIES
        PREFIX "" SUFFIX ".dsply" OUTPUT_NAME ${fixture}
        # $<1:...> keeps multi-config generators from appending a configuration directory
        LIBRARY_OUTPUT_DIRECTORY "$<1:${MI_FIXTURE_DIR}>")
    target_include_directories(mi_${fixture} PRIVATE ${CMAKE_SOURCE_DIR}/src/include)
    target_link_libraries(mi_${fixture} PRIVATE openrender_common_flags)
endforeach()

set(MI_CAPABILITIES_SCHEMA ${CMAKE_SOURCE_DIR}/DEVNOTES_DETAILS/machine-interface/capabilities.schema.json)
# what the tree was configured with, as the report must say it
if(OPENRENDER_HAVE_LLVM)
    set(MI_EXPECT_JIT 1)
    set(MI_EXPECT_JIT_WORD ON)
    set(MI_EXPECT_FORMATS "rslo,slo")
    set(MI_EXPECT_LLVM "${OPENRENDER_LLVM_VERSION_MAJOR}.${OPENRENDER_LLVM_VERSION_MINOR}")
else()
    set(MI_EXPECT_JIT 0)
    set(MI_EXPECT_JIT_WORD OFF)
    set(MI_EXPECT_FORMATS "rslo")
    set(MI_EXPECT_LLVM none)
endif()
if(HAVE_OIIO)
    set(MI_EXPECT_OIIO "${OpenImageIO_VERSION}")
else()
    set(MI_EXPECT_OIIO none)
endif()
if(HAVE_OPENEXR)
    set(MI_EXPECT_OPENEXR "${OpenEXR_VERSION}")
else()
    set(MI_EXPECT_OPENEXR none)
endif()
set(MI_CAPS_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH}" "ORENDERHOME=${CMAKE_SOURCE_DIR}" "DISPLAYS=$<TARGET_FILE_DIR:file>")

# FR-013 to FR-016, SC-006: collectCapabilities() against the registries, with test doubles. A program that links the renderer library.
set(MI_RENDERER_INCLUDES
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/display ${CMAKE_SOURCE_DIR}/src/shadeop
    ${CMAKE_SOURCE_DIR}/src/procedures ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/lights)
mi_test(MachineInterface_Capabilities
    TARGET test_capabilities SOURCES test_capabilities.cpp
    INCLUDES ${MI_RENDERER_INCLUDES}
    LINK ribRender libRSLRuntime
    ARGS jit=${MI_EXPECT_JIT} llvm=${MI_EXPECT_LLVM} oiio=${MI_EXPECT_OIIO} openexr=${MI_EXPECT_OPENEXR}
        formats=${MI_EXPECT_FORMATS}
    ENVIRONMENT ${MI_CAPS_ENV})

# FR-013, FR-014: the option, text and JSON, the schema, `build`, two runs, no file, a signal during the run
mi_test(MachineInterface_CapabilitiesCli
    SCRIPT test_capabilities_cli.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DMI_SCHEMA=$<TARGET_FILE:mi_schema>"
        "-DSCHEMA=${MI_CAPABILITIES_SCHEMA}"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_CapabilitiesCli"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>"
        "-DSIGTERM_MODULE=${MI_FIXTURE_DIR}/display_sigterm.dsply"
        "-DJIT=${MI_EXPECT_JIT_WORD}"
        "-DLLVM=${MI_EXPECT_LLVM}"
        "-DOIIO=${MI_EXPECT_OIIO}"
        "-DOPENEXR=${MI_EXPECT_OPENEXR}")

# FR-016, M4: the .orenderrc is named and never parsed
mi_test(MachineInterface_CapabilitiesRcFile
    SCRIPT test_capabilities_rcfile.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DMI_SCHEMA=$<TARGET_FILE:mi_schema>"
        "-DSCHEMA=${MI_CAPABILITIES_SCHEMA}"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_CapabilitiesRcFile"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>")

# FR-014, Q6: which files of the display path are displays, and what they say
mi_test(MachineInterface_CapabilitiesDisplays
    SCRIPT test_capabilities_displays.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DMI_SCHEMA=$<TARGET_FILE:mi_schema>"
        "-DSCHEMA=${MI_CAPABILITIES_SCHEMA}"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_CapabilitiesDisplays"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DMODULES=${MI_FIXTURE_DIR}")

# FR-013, FR-014, D12, D13, O4: what a module prints, a directory that cannot be read, one that does not exist
mi_test(MachineInterface_CapabilitiesNoise
    SCRIPT test_capabilities_noise.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DMI_SCHEMA=$<TARGET_FILE:mi_schema>"
        "-DSCHEMA=${MI_CAPABILITIES_SCHEMA}"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_CapabilitiesNoise"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DMODULES=${MI_FIXTURE_DIR}")

# --- the tests of phase 4: exit status and the usage errors (US3 in part; FR-017, FR-018, FR-019, M6) ---------------------------------
# Green since src/orender/exitStatus.h, the damaged-scene fix of rib.l, the usage errors of orender.cpp and the error for a frame whose
# displays all failed exist (T062 to T065); they were red, and guarded, until then.

# The test-double display module (T057): `string behaviour` ["fail"] makes its `start` fail. Built next to the other fixtures.
add_library(mi_display_fixture MODULE fixtures/display_fixture.c)
set_target_properties(mi_display_fixture PROPERTIES
    PREFIX "" SUFFIX ".dsply" OUTPUT_NAME display_fixture
    LIBRARY_OUTPUT_DIRECTORY "$<1:${MI_FIXTURE_DIR}>")
target_include_directories(mi_display_fixture PRIVATE ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/display)
target_link_libraries(mi_display_fixture PRIVATE openrender_common_flags)

# the damaged scene of M6 is made by the test: a gzipped copy of one_frame.rib with bytes changed in the middle
find_program(MI_GZIP gzip)
if(NOT MI_GZIP)
    set(MI_GZIP "gzip-not-found")
endif()

# FR-017, FR-018, SC-005, M6: every way a run ends, the status of each and the table of exitStatus.h
mi_test(MachineInterface_ExitStatus
    SCRIPT test_exit_status.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DSCENES=${CMAKE_CURRENT_SOURCE_DIR}/scenes"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_ExitStatus"
        "-DSHADERS=${MI_SHADERPATH}"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>"
        "-DMODULES=${MI_FIXTURE_DIR}"
        "-DEXITSTATUS_H=${CMAKE_SOURCE_DIR}/src/orender/exitStatus.h"
        "-DGZIP=${MI_GZIP}"
    TIMEOUT 120)

# FR-019, D4: `--capabilities` with a scene and `--json` alone are usage errors (the `--events` cases are phase 7's test)
mi_test(MachineInterface_UsageErrors
    SCRIPT test_usage_errors.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DSCENES=${CMAKE_CURRENT_SOURCE_DIR}/scenes"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_UsageErrors"
        "-DSHADERS=${MI_SHADERPATH}"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>"
    TIMEOUT 120)

# --- the tests of phase 5: cancelling a frame (US3 in part; FR-020 for one process, SC-011; FR-001 exceptions 2, 3 and 4) ---------------
# Registered outright since T091 (they were behind OPENRENDER_067_RED_TESTS until the code of phase 5 existed: the cancel flag, the handlers,
# the checks in the dispatchers and the parser, the PNG close, the deep shadow index).
# the displays the tests need: the test double (slow, hold, started, finished), the file, rgbe and, when built, openexr drivers
set(MI_CANCEL_DISPLAYS "${MI_FIXTURE_DIR}:$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>")
if(HAVE_OPENEXR)
    set(MI_CANCEL_DISPLAYS "${MI_CANCEL_DISPLAYS}:$<TARGET_FILE_DIR:openexr>")
    set(MI_CANCEL_EXR "exr=1")
else()
    set(MI_CANCEL_EXR "exr=0")
endif()

# one program, one scenario per test name: `test_cancel <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> [extra]`
add_executable(test_cancel test_cancel.cpp)
target_compile_features(test_cancel PRIVATE cxx_std_20)
target_include_directories(test_cancel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_cancel PRIVATE mi_driver openrender_common_flags)
add_dependencies(test_cancel orender mi_display_fixture file rgbe)

function(mi_cancel_test name scenario)
    set(work ${MI_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name}
        COMMAND test_cancel ${scenario} $<TARGET_FILE:orender> ${work} ${MI_SHADERPATH} ${CMAKE_SOURCE_DIR} ${MI_CANCEL_DISPLAYS} ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 240 LABELS "machine_interface")
endfunction()

# T073: a signal during a frame, for each hider, at 1 and 4 threads, with SIGINT and SIGTERM
foreach(hider IN ITEMS reyes zbuffer raytrace photon)
    mi_cancel_test(MachineInterface_CancelFrame_${hider} frame ${hider})
endforeach()
# The photon pass with the check that a cancelled pass leaves no .gpm file (the rule that a cancelled frame writes no data file, M1, is built in
# phase 6, T104: the test was red, behind OPENRENDER_067_RED_TESTS, until then)
mi_cancel_test(MachineInterface_CancelFrame_photon_Gpm frame photon-gpm)
mi_cancel_test(MachineInterface_CancelParse parse)             # T074
mi_cancel_test(MachineInterface_CancelTwice twice)             # T075
mi_cancel_test(MachineInterface_CancelAfterLast afterlast)     # T076, end to end
mi_cancel_test(MachineInterface_CancelStartup startup)         # T077
mi_cancel_test(MachineInterface_CancelAfterError aftererror)   # T078
mi_cancel_test(MachineInterface_CancelImages images ${MI_CANCEL_EXR}) # T079
mi_cancel_test(DeepShadow_IndexInitialised deepshadow)         # T080

# T076, the rule with the real handlers: a program that links orender_core
add_executable(test_cancel_rule test_cancel_rule.cpp)
target_compile_features(test_cancel_rule PRIVATE cxx_std_20)
target_include_directories(test_cancel_rule PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/orender)
target_link_libraries(test_cancel_rule PRIVATE orender_core openrendercommon openrender_common_flags)
add_test(NAME MachineInterface_CancelAfterLast_Rule COMMAND test_cancel_rule WORKING_DIRECTORY ${MI_WORK_ROOT}/MachineInterface_CancelAfterLast)
set_tests_properties(MachineInterface_CancelAfterLast_Rule PROPERTIES TIMEOUT 60 LABELS "machine_interface")

# --- the tests of phase 6: cancellation at the edges (FR-020 for pipes and subprocesses; M1, M2, M3; SC-010 data files) -----------------
# They were red until the code of phase 6 existed (CInterruptibleRead, the -c children and the parent's end of them, the inherited "ignored" rule,
# the discard of a cancelled frame's data files: T101 to T104) and were registered inside OPENRENDER_067_RED_TESTS until then.
# The same display module and display path as test_cancel, and the shader path with the probes (the occlusion and bake3d probe shaders)
add_executable(test_cancel_edges test_cancel_edges.cpp)
target_compile_features(test_cancel_edges PRIVATE cxx_std_20)
target_include_directories(test_cancel_edges PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_cancel_edges PRIVATE mi_driver openrender_common_flags)
add_dependencies(test_cancel_edges orender mi_display_fixture file rgbe openrender_probe_shaders)

function(mi_edge_test name scenario)
    set(work ${MI_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name}
        COMMAND test_cancel_edges ${scenario} $<TARGET_FILE:orender> ${work} ${OPENRENDER_TEST_SHADERPATH} ${CMAKE_SOURCE_DIR} ${MI_CANCEL_DISPLAYS} ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300 LABELS "machine_interface")
endfunction()

mi_edge_test(MachineInterface_CancelStdin stdin)                  # T095
mi_edge_test(MachineInterface_CancelSubprocesses subprocesses)    # T096
mi_edge_test(MachineInterface_CancelDataFiles datakinds)          # T097
mi_edge_test(MachineInterface_IgnoredSignals ignored)             # T098
foreach(hider IN ITEMS reyes zbuffer raytrace photon)             # T099
    mi_edge_test(MachineInterface_CancelFrame_${hider}_Data datahider ${hider})
endforeach()

# --- the tests of phase 7: the event stream, diagnostics and the end of the session (US2 in part; FR-004, FR-006, FR-008, FR-009, FR-012, FR-019) ---
# They were red until the code of phase 7 existed (the diagnostic observer, the event writer, `--events`: T118 to T122) and were registered inside
# OPENRENDER_067_RED_TESTS until then (T123).
set(MI_EVENTS_SCHEMA ${CMAKE_SOURCE_DIR}/DEVNOTES_DETAILS/machine-interface/events.schema.json)
# T109 and the observer: in-process, one fork for each case (needs src/ri/parse/diagnosticObserver.h)
mi_test(MachineInterface_Diagnostics
    TARGET test_diagnostics SOURCES test_diagnostics.cpp
    INCLUDES ${MI_RENDERER_INCLUDES}
    LINK ribRender libRSLRuntime
    ENVIRONMENT ${MI_CAPS_ENV})

# T114: the writer under 8 writer threads and 4 noise threads (needs src/orender/eventStream.h)
add_executable(test_interleave test_interleave.cpp)
target_compile_features(test_interleave PRIVATE cxx_std_20)
target_include_directories(test_interleave PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/orender ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_interleave PRIVATE mi_driver orender_core openrendercommon openrender_common_flags)
add_test(NAME MachineInterface_Interleave COMMAND test_interleave WORKING_DIRECTORY ${MI_WORK_ROOT})
set_tests_properties(MachineInterface_Interleave PROPERTIES TIMEOUT 300 LABELS "machine_interface")

# T110, T111, T112, T113, T115 and C10: one program, one scenario for each test name
add_executable(test_events test_events.cpp)
target_compile_features(test_events PRIVATE cxx_std_20)
target_include_directories(test_events PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_events PRIVATE mi_driver openrender_common_flags)
add_dependencies(test_events orender file mi_schema)

function(mi_events_test name scenario timeout)
    set(work ${MI_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name}
        COMMAND test_events ${scenario} $<TARGET_FILE:orender> ${work} ${OPENRENDER_TEST_SHADERPATH} ${CMAKE_SOURCE_DIR}
            $<TARGET_FILE_DIR:file> $<TARGET_FILE:mi_schema> ${MI_EVENTS_SCHEMA}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${timeout} LABELS "machine_interface")
endfunction()
mi_events_test(MachineInterface_ArgumentDiagnostics argdiag 300)      # T110
mi_events_test(MachineInterface_SevereEnd severe 300)                 # T111
mi_events_test(MachineInterface_Destinations destinations 300)        # T112
mi_events_test(MachineInterface_NoChildEvents nochild 120)            # T113
mi_events_test(MachineInterface_StatsSignal statssignal 300)          # T115
mi_events_test(MachineInterface_Diagnostics_Cli startuperror 120)     # T109, C10

# T116: the usage errors of --events
mi_test(MachineInterface_UsageErrors_events
    SCRIPT test_usage_errors_events.cmake
    DEFINES
        "-DORENDER=$<TARGET_FILE:orender>"
        "-DSCENES=${CMAKE_CURRENT_SOURCE_DIR}/scenes"
        "-DWORK=${MI_WORK_ROOT}/MachineInterface_UsageErrors_events"
        "-DSHADERS=${MI_SHADERPATH}"
        "-DORENDERHOME=${CMAKE_SOURCE_DIR}"
        "-DDISPLAYS=$<TARGET_FILE_DIR:file>"
    TIMEOUT 240)

# --- the tests of phase 8: frames, progress and statistics (US1; FR-005, FR-007, FR-010, FR-011, SC-002, SC-009, SC-010) ----------------------
# They were red until the frame observer, the progress counter, the statistics as values and the frame events of the writer existed (T133 to T136) and
# were registered inside OPENRENDER_067_RED_TESTS until then (T132 recorded their red evidence; T137 moved them out).

# the framebuffer driver is a window: a test double of the display fixture under that name stands for it, in a directory of its own, so that
# `Display "x" "framebuffer"` finds a module that opens no window (the frame_end event leaves a framebuffer out of its outputs, M5)
add_library(mi_framebuffer_fixture MODULE fixtures/display_fixture.c)
set_target_properties(mi_framebuffer_fixture PROPERTIES
    PREFIX "" SUFFIX ".dsply" OUTPUT_NAME framebuffer
    LIBRARY_OUTPUT_DIRECTORY "$<1:${MI_FIXTURE_DIR}/fb>")
target_include_directories(mi_framebuffer_fixture PRIVATE ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/display)
target_link_libraries(mi_framebuffer_fixture PRIVATE openrender_common_flags)

# T126, T128 to T131 with a real orender: one program, one scenario for each test name
add_executable(test_frames test_frames.cpp)
target_compile_features(test_frames PRIVATE cxx_std_20)
target_include_directories(test_frames PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_frames PRIVATE mi_driver openrender_common_flags)
add_dependencies(test_frames orender file rgbe mi_schema mi_display_fixture mi_framebuffer_fixture openrender_shaders)

function(mi_frames_test name scenario timeout)
    set(work ${MI_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name}
        COMMAND test_frames ${scenario} $<TARGET_FILE:orender> ${work} ${OPENRENDER_TEST_SHADERPATH} ${CMAKE_SOURCE_DIR}
            ${MI_CANCEL_DISPLAYS} $<TARGET_FILE:mi_schema> ${MI_EVENTS_SCHEMA} ${MI_FIXTURE_DIR}/fb ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${timeout} LABELS "machine_interface")
endfunction()

mi_frames_test(MachineInterface_Stream_t1 stream 300 1)                        # T126
mi_frames_test(MachineInterface_Stream_t4 stream 300 4)                        # T126
mi_frames_test(MachineInterface_Stats stats 300)                               # T128
mi_frames_test(MachineInterface_FrameStatus status 300)                        # T129
mi_frames_test(MachineInterface_SameImage sameimage 600)                       # T130
foreach(hider IN ITEMS reyes zbuffer raytrace photon)                          # T131
    mi_frames_test(MachineInterface_CancelFrame_${hider}_Stream cancel 300 ${hider})
endforeach()
mi_frames_test(MachineInterface_CancelParse_Stream cancelparse 300)
mi_frames_test(MachineInterface_CancelAfterLast_Stream cancelafterlast 300)
mi_frames_test(MachineInterface_CancelAfterError_Stream cancelaftererror 300)
mi_frames_test(MachineInterface_CancelStartup_Stream cancelstartup 300)
mi_frames_test(MachineInterface_CancelTwice_Stream canceltwice 300)
mi_frames_test(MachineInterface_Destinations_Stream destinations 300)
mi_frames_test(MachineInterface_Interleave_Render interleave 600)

# T127: the limiter with a fake clock, and what a photon frame and a cancelled frame send
add_executable(test_progress test_progress.cpp)
target_compile_features(test_progress PRIVATE cxx_std_20)
target_include_directories(test_progress PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/orender ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_progress PRIVATE mi_driver orender_core openrendercommon openrender_common_flags)
add_dependencies(test_progress orender file mi_schema mi_display_fixture openrender_shaders)
add_test(NAME MachineInterface_Progress
    COMMAND test_progress $<TARGET_FILE:orender> ${MI_WORK_ROOT}/MachineInterface_Progress ${OPENRENDER_TEST_SHADERPATH} ${CMAKE_SOURCE_DIR}
        ${MI_CANCEL_DISPLAYS} $<TARGET_FILE:mi_schema> ${MI_EVENTS_SCHEMA}
    WORKING_DIRECTORY ${MI_WORK_ROOT})
file(MAKE_DIRECTORY ${MI_WORK_ROOT}/MachineInterface_Progress)
set_tests_properties(MachineInterface_Progress PROPERTIES TIMEOUT 300 LABELS "machine_interface")

# T129 (aborted), D8 and the integer row of T131: in-process, with the doubles of tests/unit/registry
add_executable(test_frames_inproc test_frames_inproc.cpp
    ${CMAKE_SOURCE_DIR}/tests/unit/registry/hider_double.cpp ${CMAKE_SOURCE_DIR}/tests/unit/registry/integrator_doubles.cpp)
target_compile_features(test_frames_inproc PRIVATE cxx_std_20)
target_include_directories(test_frames_inproc PRIVATE ${MI_RENDERER_INCLUDES} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/orender
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/tests/unit/registry ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_frames_inproc PRIVATE orender_core ribRender libRSLRuntime openrendercommon openrender_common_flags)
add_dependencies(test_frames_inproc openrender_shaders)
foreach(case IN ITEMS "MachineInterface_FrameStatus_Aborted;aborted" "MachineInterface_FrameStatus_AfterStats;afterstats" "MachineInterface_Stats_BigInteger;bigint")
    list(GET case 0 name)
    list(GET case 1 scenario)
    file(MAKE_DIRECTORY ${MI_WORK_ROOT}/${name})
    add_test(NAME ${name} COMMAND test_frames_inproc ${scenario} WORKING_DIRECTORY ${MI_WORK_ROOT}/${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "machine_interface" ENVIRONMENT "${MI_CAPS_ENV}")
endforeach()

# --- the tests of phase 9: the schema mutations and the documents (US5; FR-017, FR-024 to FR-026, SC-005, SC-008) ---------------------------------
# They were registered inside OPENRENDER_067_RED_TESTS until the documents existed (T142 recorded the red evidence, T148 moved them out).
# MachineInterface_SchemaMutation reads schema files that exist since phase 1, so it was green on arrival and its evidence is the mutation of a
# schema copy; MachineInterface_DocPaths was red until DEVNOTES_DETAILS/MACHINE_INTERFACE.md and the rest of T143 to T144 existed.
set(MI_CAPABILITIES_SCHEMA_FILE ${CMAKE_SOURCE_DIR}/DEVNOTES_DETAILS/machine-interface/capabilities.schema.json)
set(MI_EXIT_HEADER ${CMAKE_SOURCE_DIR}/src/orender/exitStatus.h)

# T140: a renamed required field fails mi_schema, for each event kind and each report
mi_test(MachineInterface_SchemaMutation
    TARGET test_schema_mutation SOURCES test_schema_mutation.cpp
    LINK mi_driver
    ARGS $<TARGET_FILE:mi_schema> ${MI_WORK_ROOT}/MachineInterface_SchemaMutation/copies ${CMAKE_CURRENT_SOURCE_DIR}/schema_instances
        ${MI_EVENTS_SCHEMA} ${MI_CAPABILITIES_SCHEMA_FILE} ${MI_SLOINFO_SCHEMA}
    TIMEOUT 300)
if(TARGET test_schema_mutation)
    add_dependencies(test_schema_mutation mi_schema)
endif()

# T141: the documents agree with the code; the second run changes the copies of the documents and must see each change
set(MI_DOCPATHS_ARGS $<TARGET_FILE:orender> $<TARGET_FILE:sloinfo> ${MI_WORK_ROOT}/MachineInterface_DocPaths/run ${CMAKE_SOURCE_DIR} ${MI_EXIT_HEADER}
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR}/shaders/plastic.rslo ${MI_EVENTS_SCHEMA} ${MI_CAPABILITIES_SCHEMA_FILE} ${MI_SLOINFO_SCHEMA})
mi_test(MachineInterface_DocPaths
    TARGET test_doc_paths SOURCES test_doc_paths.cpp
    LINK mi_driver
    ARGS ${MI_DOCPATHS_ARGS}
    TIMEOUT 300)
if(TARGET test_doc_paths)
    add_dependencies(test_doc_paths orender sloinfo openrender_shaders)
    file(MAKE_DIRECTORY ${MI_WORK_ROOT}/MachineInterface_DocPaths_Mutation)
    set(MI_DOCPATHS_MUTATION_ARGS ${MI_DOCPATHS_ARGS})
    list(TRANSFORM MI_DOCPATHS_MUTATION_ARGS REPLACE "MachineInterface_DocPaths/run" "MachineInterface_DocPaths_Mutation/run")
    add_test(NAME MachineInterface_DocPaths_Mutation COMMAND test_doc_paths --mutation ${MI_DOCPATHS_MUTATION_ARGS}
        WORKING_DIRECTORY ${MI_WORK_ROOT}/MachineInterface_DocPaths_Mutation)
    set_tests_properties(MachineInterface_DocPaths_Mutation PROPERTIES TIMEOUT 300 LABELS "machine_interface")
endif()
