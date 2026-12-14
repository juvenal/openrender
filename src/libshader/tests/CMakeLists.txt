# Unit tests for libshader subsystems.
# Tests follow the project pattern: plain C++ executables registered with CTest.

# ---------------------------------------------------------------------------
# test_compiler — CScriptContext RSL compiler unit tests
# ---------------------------------------------------------------------------
add_executable(test_libshader_compiler test_compiler.cpp)

target_compile_features(test_libshader_compiler PRIVATE cxx_std_20)

target_include_directories(test_libshader_compiler PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # rslo.h (CScriptContext)
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_compiler PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_Compiler
    COMMAND test_libshader_compiler)

set_tests_properties(LibShader_Compiler PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_Compiler (unit tests for RSL compiler)")

# ---------------------------------------------------------------------------
# test_oshader_cli_args — GitHub #12: oshader's -I/-D argv matcher only ever
# read the value from the same argv token, never consuming a following
# token for the customary space-separated form. Shells out to the real
# oshader CLI (subprocess) since the bug lives in main()'s argv loop, not
# any separately-callable function.
# ---------------------------------------------------------------------------
add_executable(test_libshader_oshader_cli_args test_oshader_cli_args.cpp)

target_compile_features(test_libshader_oshader_cli_args PRIVATE cxx_std_20)

add_test(NAME LibShader_OshaderCliArgs
    COMMAND test_libshader_oshader_cli_args)

set_tests_properties(LibShader_OshaderCliArgs PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
    ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>"
)

message(STATUS "  - LibShader_OshaderCliArgs (GitHub #12 -I/-D space-separated argument parsing)")

# ---------------------------------------------------------------------------
# test_atmosphere_debug_builtins — GitHub #5: atmosphere() and debug() were
# missing from rslo.cpp's compiler symbol table (present in shaderFunctions.h's
# runtime dispatch tables already). One compile() call per process (see the
# file's header comment for why), so two ctest entries run the same binary
# with an argv switch rather than sharing one executable/process.
# ---------------------------------------------------------------------------
add_executable(test_libshader_atmosphere_debug_builtins test_atmosphere_debug_builtins.cpp)

target_compile_features(test_libshader_atmosphere_debug_builtins PRIVATE cxx_std_20)

target_include_directories(test_libshader_atmosphere_debug_builtins PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # rslo.h (CScriptContext)
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_atmosphere_debug_builtins PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_AtmosphereBuiltin
    COMMAND test_libshader_atmosphere_debug_builtins)
add_test(NAME LibShader_DebugBuiltin
    COMMAND test_libshader_atmosphere_debug_builtins debug)

set_tests_properties(LibShader_AtmosphereBuiltin LibShader_DebugBuiltin PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_AtmosphereBuiltin / LibShader_DebugBuiltin (GitHub #5 compiler symbol-table regression)")

# ---------------------------------------------------------------------------
# test_mcomp_consistency — GitHub #9: op_mcomp/op_setmcomp (rslOps.cpp,
# shared by the JIT and, via scriptFunctions.h's mirrored macros, the
# interpreter) used different index formulas for the matrix form, so
# comp() read the transpose of what setcomp() wrote. The two functions
# under test are pure free functions (no CShadingContext), and since spec 029
# libshader_shading is self-contained: the test links no renderer library.
# ---------------------------------------------------------------------------
add_executable(test_libshader_mcomp_consistency test_mcomp_consistency.cpp)

target_compile_features(test_libshader_mcomp_consistency PRIVATE cxx_std_20)

target_include_directories(test_libshader_mcomp_consistency PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/shading   # rslOps.h
    ${CMAKE_SOURCE_DIR}/src                     # common/, logging.h
)

target_link_libraries(test_libshader_mcomp_consistency PRIVATE
    libshader_shading
    openrendercommon
)

add_test(NAME LibShader_McompConsistency
    COMMAND test_libshader_mcomp_consistency)

set_tests_properties(LibShader_McompConsistency PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;shading;unit"
)

message(STATUS "  - LibShader_McompConsistency (GitHub #9 comp()/setcomp() matrix-index regression)")

# ---------------------------------------------------------------------------
# test_rslo_prototype_match -- GitHub #67: setOpcode() in rslo.y read past
# a built-in function prototype's terminator while binding a shader's call.
# The matcher is header-only (rsloPrototypeMatch.h), so this links nothing:
# it guard-pages each prototype so that any read past a terminator faults,
# one forked child per case, and pins the matcher's '+', '*', '.', '!'
# semantics.
# ---------------------------------------------------------------------------
add_executable(test_libshader_rslo_prototype_match test_rslo_prototype_match.cpp)

target_compile_features(test_libshader_rslo_prototype_match PRIVATE cxx_std_20)

target_include_directories(test_libshader_rslo_prototype_match PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/shading   # rsloPrototypeMatch.h
)

add_test(NAME LibShader_RsloPrototypeMatch
    COMMAND test_libshader_rslo_prototype_match)

set_tests_properties(LibShader_RsloPrototypeMatch PROPERTIES
    TIMEOUT 60
    LABELS  "libshader;shading;unit"
)

message(STATUS "  - LibShader_RsloPrototypeMatch (GitHub #67 setOpcode() prototype overread)")

# ---------------------------------------------------------------------------
# The three tests below all reach into llvmEmitter.cpp -- kHandledOpcodes,
# kOpcodeParamTable and computeUsedParameters() are defined there, and that
# translation unit is only compiled when OPENRENDER_HAVE_LLVM is set (see
# src/libshader/compiler/CMakeLists.txt). Registered unconditionally, they fail
# to *link* in a JIT-less build:
#
#     Undefined symbols for architecture arm64:
#       "_kHandledOpcodes", referenced from: _main in test_opcode_coverage.cpp.o
#
# which broke the whole build, not just the tests. Pre-existing on master and
# only reachable by configuring without LLVM, which nothing did until the
# version floor above started routing too-old toolchains down the same path.
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)

# ---------------------------------------------------------------------------
# test_opcode_coverage — JIT (.slo) / .rslo opcode-parity coverage guard
# (spec 011-jit-opcode-parity, FR-006). Compares kHandledOpcodes
# (llvmEmitter.cpp) against a reachable-opcode set computed at test-run time
# from opcodes.cpp's kAllOpcodeMnemonics minus kDeadOpcodes. Runs only under
# ctest -L libshader, never at render runtime.
# ---------------------------------------------------------------------------
add_executable(test_libshader_opcode_coverage test_opcode_coverage.cpp)

target_compile_features(test_libshader_opcode_coverage PRIVATE cxx_std_20)

target_include_directories(test_libshader_opcode_coverage PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h (kHandledOpcodes)
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_opcode_coverage PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_OpcodeCoverage
    COMMAND test_libshader_opcode_coverage)

set_tests_properties(LibShader_OpcodeCoverage PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_OpcodeCoverage (JIT/.rslo opcode-parity coverage guard)")

# ---------------------------------------------------------------------------
# test_gate_hardening — negative test for the hardened coverage gate
# (spec 017-jit-builtin-function-coverage, US2, T018,
# contracts/gate-hardening-contract.md's Verification Obligation #2).
#
# Redesigned 2026-09-20: originally shelled out to `oshader --jit` on a
# fixture .sl calling a real, confirmed-unhandled builtin. That approach
# became structurally unsatisfiable once this spec's own US4 finished --
# every mnemonic in kAllFunctionMnemonics gained a dispatch case, leaving
# no real RSL builtin left to serve as a negative fixture. Now links
# libRSLCompile_internal directly and drives emitLLVMBitcode() with a
# hand-built IRModule containing a synthetic, guaranteed-never-real
# opcode -- tests isHandledOpcode()'s actual contract, not a proxy for
# it, and can never go stale as coverage grows. See test_gate_hardening.cpp's
# header comment for the full rationale, including the positive-control
# assertion that precedes the negative one.
# ---------------------------------------------------------------------------
add_executable(test_libshader_gate_hardening test_gate_hardening.cpp)

target_compile_features(test_libshader_gate_hardening PRIVATE cxx_std_20)

target_include_directories(test_libshader_gate_hardening PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, ir.h, rslo.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_gate_hardening PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_GateHardening
    COMMAND test_libshader_gate_hardening
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

set_tests_properties(LibShader_GateHardening PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_GateHardening (hardened coverage-gate negative test)")

# ---------------------------------------------------------------------------
# test_illumination_emitter -- illuminate/solar operand forms in the JIT
# emitter (spec 024-shading-services-routing, US1, T013).
#
# Same approach as test_gate_hardening: emitLLVMBitcode() is driven directly
# with hand-built IRModules. A positive control (illuminate with a resolvable
# P) comes first; then the no-argument solar() form must emit
# op_solar0_begin, and operands that resolve to none of the four known forms
# must fail the emit with a diagnostic naming the mnemonic instead of being
# skipped silently.
# ---------------------------------------------------------------------------
add_executable(test_libshader_illumination_emitter test_illumination_emitter.cpp)

target_compile_features(test_libshader_illumination_emitter PRIVATE cxx_std_20)

target_include_directories(test_libshader_illumination_emitter PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, ir.h, rslo.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_illumination_emitter PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_IlluminationOperands
    COMMAND test_libshader_illumination_emitter
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

set_tests_properties(LibShader_IlluminationOperands PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_IlluminationOperands (illuminate/solar operand forms in the JIT emitter)")

# ---------------------------------------------------------------------------
# test_unresolved_operand_emitter -- an operand that does not resolve fails the
# JIT emit (GitHub #237). Same approach as test_illumination_emitter: hand-built
# IRModules through emitLLVMBitcode(); a positive control per row, then the
# result and each operand replaced in turn by a name that resolves to nothing.
# ---------------------------------------------------------------------------
add_executable(test_libshader_unresolved_operand_emitter test_unresolved_operand_emitter.cpp)

target_compile_features(test_libshader_unresolved_operand_emitter PRIVATE cxx_std_20)

target_include_directories(test_libshader_unresolved_operand_emitter PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, ir.h, rslo.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_unresolved_operand_emitter PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_UnresolvedOperands
    COMMAND test_libshader_unresolved_operand_emitter
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

set_tests_properties(LibShader_UnresolvedOperands PROPERTIES
    TIMEOUT 120
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_UnresolvedOperands (an unresolved operand fails the JIT emit)")

# ---------------------------------------------------------------------------
# test_paramlist_emitter -- optional parameter lists of trace()/transmission()/
# occlusion()/indirectdiffuse() in the JIT emitter (GitHub #55). Same approach
# as test_illumination_emitter: a list with a resolvable pair reaches the
# versioned _v3 entry, and a list the emitter cannot pass (odd length, a name
# that is not a string, an unresolvable value) fails the emit with a
# diagnostic naming the mnemonic instead of being dropped.
# ---------------------------------------------------------------------------
add_executable(test_libshader_paramlist_emitter test_paramlist_emitter.cpp)

target_compile_features(test_libshader_paramlist_emitter PRIVATE cxx_std_20)

target_include_directories(test_libshader_paramlist_emitter PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, ir.h, rslo.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_paramlist_emitter PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_ParamListOperands
    COMMAND test_libshader_paramlist_emitter
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

set_tests_properties(LibShader_ParamListOperands PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_ParamListOperands (optional parameter lists in the JIT emitter)")

# ---------------------------------------------------------------------------
# test_used_parameters_table — tier-1 table-parity test (spec 014, T007).
# Asserts the llvmEmitter.cpp X-macro re-expansion table matches the
# interpreter's own shaderFunctions.h/shaderOpcodes.h/giFunctions.h/
# giOpcodes.h (text, params) rows exactly. Compiler-only, no shading engine.
# ---------------------------------------------------------------------------
add_executable(test_libshader_used_parameters_table test_used_parameters_table.cpp)

target_compile_features(test_libshader_used_parameters_table PRIVATE cxx_std_20)

target_include_directories(test_libshader_used_parameters_table PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
    ${CMAKE_SOURCE_DIR}/src/ri                   # rendererc.h (PARAMETER_* constants)
    ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading    # scriptFunctions.h/scriptOpcodes.h
)

target_link_libraries(test_libshader_used_parameters_table PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_UsedParametersTable
    COMMAND test_libshader_used_parameters_table)

set_tests_properties(LibShader_UsedParametersTable PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_UsedParametersTable (opcode/function bit table parity)")

# ---------------------------------------------------------------------------
# test_used_parameters_gating — tier-2 gating-condition test (spec 014, T008/T009).
# Compiles small RSL fixtures and asserts the computed usedParameters bitmask
# (not just the table) is correct for the Ci/Oi default-fill gate.
# Compiler-only, no shading engine.
# ---------------------------------------------------------------------------
add_executable(test_libshader_used_parameters_gating test_used_parameters_gating.cpp)

target_compile_features(test_libshader_used_parameters_gating PRIVATE cxx_std_20)

target_include_directories(test_libshader_used_parameters_gating PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_used_parameters_gating PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_UsedParametersGating
    COMMAND test_libshader_used_parameters_gating)

set_tests_properties(LibShader_UsedParametersGating PROPERTIES
    TIMEOUT 30
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_UsedParametersGating (usedParameters bitmask gating conditions)")

else()
    message(STATUS "  - LibShader_OpcodeCoverage / UsedParametersTable / UsedParametersGating "
                   "SKIPPED (no LLVM JIT in this build -- they test the JIT emitter)")
endif()

# ---------------------------------------------------------------------------
# test_light_globals_scope -- spec 059 (L, Cl and Ol in light blocks), Phase 2:
# the compiler's light-construct and global-scope checks. Shells out to the real
# oshader (as test_oshader_cli_args does) for .rslo and, in a JIT build, --jit:
# illuminance/illuminate/solar in the wrong shader type (one error, at the
# keyword), a function never called is never checked and leaves no byte, L/Cl/Ol
# visible in volume shaders and checked inside inlined functions, and the builtin
# shader-type masks as a real check. The fixtures are in
# fixtures/light_globals/ (skipped by the spec's inventory tool). It needs no
# LLVM (a JIT-less oshader runs the .rslo half only: HAVE_JIT=0), so it sits
# outside the JIT guard above.
# ---------------------------------------------------------------------------
add_executable(test_libshader_light_globals_scope test_light_globals_scope.cpp)

target_compile_features(test_libshader_light_globals_scope PRIVATE cxx_std_20)

add_dependencies(test_libshader_light_globals_scope oshader)

if(OPENRENDER_HAVE_LLVM)
    set(_light_globals_jit 1)
else()
    set(_light_globals_jit 0)
endif()

add_test(NAME LibShader_LightGlobalsScope
    COMMAND test_libshader_light_globals_scope)

set_tests_properties(LibShader_LightGlobalsScope PROPERTIES
    TIMEOUT 120
    LABELS  "libshader;compiler;unit"
    ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;FIXTURE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/light_globals;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes;HAVE_JIT=${_light_globals_jit}"
)

message(STATUS "  - LibShader_LightGlobalsScope (spec 059: light constructs, global scope and builtin masks in the compiler)")

# ---------------------------------------------------------------------------
# test_light_loop_passes -- spec 059, Phase 3 (US6): the IR passes and light
# constructs. Hand-built IRModules run through the public entry of CConstFoldPass
# and CCSEPass (LICM is part of the latter), the way test_gate_hardening builds
# modules for the emitter: a value known before an illuminance/illuminate/solar
# or gather block is not carried into or out of it for a variable the block
# assigns, a value a builtin writes through an operand (lightsource(), gather()'s
# and occlusion()'s outputs, the other message builtins) is not folded, hoisted
# or reused across the call, and ConstFold's `else` is a boundary that does not
# add to the nesting depth. No LLVM is needed: the passes are in the compiler.
# ---------------------------------------------------------------------------
add_executable(test_libshader_light_loop_passes test_light_loop_passes.cpp)

target_compile_features(test_libshader_light_loop_passes PRIVATE cxx_std_20)

target_include_directories(test_libshader_light_loop_passes PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # ir.h, passes/
    ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
    ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
)

target_link_libraries(test_libshader_light_loop_passes PRIVATE
    libRSLCompile_internal
    openrendercommon
)

add_test(NAME LibShader_LightLoopPasses
    COMMAND test_libshader_light_loop_passes)

set_tests_properties(LibShader_LightLoopPasses PROPERTIES
    TIMEOUT 60
    LABELS  "libshader;compiler;unit"
)

message(STATUS "  - LibShader_LightLoopPasses (spec 059: ConstFold, LICM and CSE across light constructs, gather, operand writes and else)")

# ---------------------------------------------------------------------------
# Spec 039, Phase 4 (US6): call-site ordinals and stale-shader rejection.
# Written before the implementation (tests first). They read LLVM bitcode, so
# they need the JIT.
#   test_call_sites       T039 LibShader_CallSiteOrdinals (C1, C3)
#                         T040 LibShader_RandomNotPure (C2)
#   test_stale_shaders    T041 LibShader_StaleShaderRejected (research R3.6): the
#                         .rslo half and the .slo half, as two ctest entries
# The fixtures are generated by the tests in a temporary directory.
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)
    llvm_map_components_to_libnames(_call_sites_llvm_libs core bitreader bitwriter support)

    add_executable(test_libshader_call_sites test_call_sites.cpp)
    target_compile_features(test_libshader_call_sites PRIVATE cxx_std_20)
    target_include_directories(test_libshader_call_sites PRIVATE
        ${CMAKE_SOURCE_DIR}/src/libshader/compiler
        ${CMAKE_BINARY_DIR}/src/libshader/compiler
        ${CMAKE_SOURCE_DIR}/src)
    target_include_directories(test_libshader_call_sites SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(test_libshader_call_sites PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(test_libshader_call_sites PRIVATE libRSLCompile_internal openrendercommon ${_call_sites_llvm_libs})

    foreach(_case ordinals random_not_pure)
        if(_case STREQUAL "ordinals")
            set(_name LibShader_CallSiteOrdinals)
        else()
            set(_name LibShader_RandomNotPure)
        endif()
        add_test(NAME ${_name} COMMAND test_libshader_call_sites ${_case})
        set_tests_properties(${_name} PROPERTIES TIMEOUT 60 LABELS "libshader;compiler;unit"
            ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes")
    endforeach()

    add_executable(test_libshader_stale_shaders test_stale_shaders.cpp)
    target_compile_features(test_libshader_stale_shaders PRIVATE cxx_std_20)
    target_include_directories(test_libshader_stale_shaders PRIVATE
        ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
        ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
        ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
        ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer)
    target_include_directories(test_libshader_stale_shaders SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(test_libshader_stale_shaders PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(test_libshader_stale_shaders PRIVATE ribRender libshader_shading openrendercommon ${_call_sites_llvm_libs})

    add_test(NAME LibShader_StaleShaderRejected COMMAND test_libshader_stale_shaders stale_rslo)
    add_test(NAME LibShader_StaleShaderRejectedJit COMMAND test_libshader_stale_shaders stale_slo)
    set_tests_properties(LibShader_StaleShaderRejected LibShader_StaleShaderRejectedJit PROPERTIES TIMEOUT 60
        LABELS "libshader;compiler;unit"
        ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes;SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}")

    # Spec 039, Phase 4 follow-up: the .rslo and .slo format versions follow semver
    # (same major, file minor <= supported minor; patch never checked). Written
    # before the implementation. See the test's header comment for each case.
    add_executable(test_libshader_format_versions test_format_versions.cpp)
    target_compile_features(test_libshader_format_versions PRIVATE cxx_std_20)
    target_include_directories(test_libshader_format_versions PRIVATE
        ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
        ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
        ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
        ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer)
    target_include_directories(test_libshader_format_versions SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(test_libshader_format_versions PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(test_libshader_format_versions PRIVATE ribRender libshader_shading openrendercommon ${_call_sites_llvm_libs})

    set(_format_cases rslo_old_refused rslo_newer_refused rslo_lower_minor rslo_current_loads
        slo_emitted slo_dso_emitted slo_old_refused slo_missing_refused slo_newer_refused slo_current_loads)
    foreach(_case IN LISTS _format_cases)
        add_test(NAME LibShader_Format_${_case} COMMAND test_libshader_format_versions ${_case})
        set_tests_properties(LibShader_Format_${_case} PROPERTIES TIMEOUT 60
            LABELS "libshader;compiler;unit"
            ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes;SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};SHADEOP_MODULE_DIR=$<TARGET_FILE_DIR:plugin_shadeop_good>")
    endforeach()
    # Nothing lower than minor 0 exists: report a skip, not a pass, while that holds.
    set_tests_properties(LibShader_Format_rslo_lower_minor PROPERTIES SKIP_RETURN_CODE 77)
endif()

# ---------------------------------------------------------------------------
# Spec 038 (Scene Interface untangle), US5: the standalone compiler.
#
#   Shaders_BytesUnchanged        characterization (cmake -P, no object under src/): the sha256 of the .rslo of every
#                                 shipped shader and of probe.sl / probe_two.sl, of the .slo of every shipped shader
#                                 when the JIT is built, and the text and exit status of `oshader` with no argument,
#                                 with --help and with a missing file. Green on the starting tree by design; it must
#                                 stay green while the compiler stops borrowing the shading engine's tables.
#                                 References: reference/macos/{shaders.sha256,oshader_help.txt}, and
#                                 reference/linux/ where a Linux result differs.
#   LibShader_CompilerTableDrift  the compiler's builtin tables (compiler/builtinTables.cpp) against the shading
#                                 engine's. Enabled in Phase 5, when builtinTables.cpp appeared (before it both sides
#                                 came from the same headers and the comparison could not differ); its red evidence
#                                 is its mutation self-check (decision Q3). The executable is part of the normal
#                                 build: an unbuilt object of src/libshader/tests would make the architecture check
#                                 report an incomplete build tree.
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)
    set(_shaders_with_slo ON)
else()
    set(_shaders_with_slo OFF)
endif()
add_test(NAME Shaders_BytesUnchanged
    COMMAND ${CMAKE_COMMAND} -DMODE=compare
        -DSHADER_DIR=${CMAKE_BINARY_DIR}/shaders
        -DTEST_SHADER_DIR=${OPENRENDER_PROBE_SHADER_DIR}
        -DPROBE_DIR=${CMAKE_BINARY_DIR}/tests/plugins/shadeop/shaders
        -DOSHADER=$<TARGET_FILE:oshader>
        -DWITH_SLO=${_shaders_with_slo}
        -DREFERENCE_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/reference
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/shaders_bytes_work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_shaders_bytes.cmake)
set_tests_properties(Shaders_BytesUnchanged PROPERTIES TIMEOUT 120 LABELS "libshader;regression")

add_custom_target(si_capture_shaders
    COMMAND ${CMAKE_COMMAND} -DMODE=${OR038_CAPTURE_MODE} -DRECAPTURE=${OR038_RECAPTURE}
        -DSHADER_DIR=${CMAKE_BINARY_DIR}/shaders
        -DTEST_SHADER_DIR=${OPENRENDER_PROBE_SHADER_DIR}
        -DPROBE_DIR=${CMAKE_BINARY_DIR}/tests/plugins/shadeop/shaders
        -DOSHADER=$<TARGET_FILE:oshader>
        -DWITH_SLO=${_shaders_with_slo}
        -DREFERENCE_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/reference
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/shaders_bytes_capture
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_shaders_bytes.cmake
    DEPENDS oshader openrender_shaders openrender_probe_shaders plugin_shadeop_probe
    COMMENT "Capturing the shader byte snapshot (an existing reference is never overwritten)"
    VERBATIM)
add_dependencies(scene-interface-capture-baselines si_capture_shaders)

if(OPENRENDER_HAVE_LLVM)
    add_executable(test_libshader_compiler_table_drift test_compiler_table_drift.cpp)
    target_compile_features(test_libshader_compiler_table_drift PRIVATE cxx_std_20)
    target_include_directories(test_libshader_compiler_table_drift PRIVATE
        ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, opcodes.h
        ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
        ${CMAKE_SOURCE_DIR}/src                      # common/, logging.h
        ${CMAKE_SOURCE_DIR}/src/ri                   # rendererc.h (PARAMETER_* constants)
        ${CMAKE_SOURCE_DIR}/src/ri/hiders
        ${CMAKE_SOURCE_DIR}/src/ri/render
        ${CMAKE_SOURCE_DIR}/src/ri/state
        ${CMAKE_SOURCE_DIR}/src/ri/parse
        ${CMAKE_SOURCE_DIR}/src/ri/geometry
        ${CMAKE_SOURCE_DIR}/src/ri/texture
        ${CMAKE_SOURCE_DIR}/src/ri/output
        ${CMAKE_SOURCE_DIR}/src/ri/core
        ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
        ${CMAKE_SOURCE_DIR}/src/libshader/shading    # scriptFunctions.h / scriptOpcodes.h (this test is a consumer)
    )
    target_link_libraries(test_libshader_compiler_table_drift PRIVATE
        libRSLCompile_internal
        openrendercommon
    )
    add_test(NAME LibShader_CompilerTableDrift COMMAND test_libshader_compiler_table_drift)
    set_tests_properties(LibShader_CompilerTableDrift PROPERTIES
        TIMEOUT 30
        LABELS "libshader;compiler;unit")
endif()

# ---------------------------------------------------------------------------
# Spec 060 (one traced shadow() for every shader type), T034: the far end of a traced shadow() (libshader::shadowEndpoints, shading/shadowRay.{h,cpp}).
# Written before the helper existed, as an executable of its own ("red" was "does not build yet"); registered unconditionally since
# Phase 3 (T043), when the helper was added.
# ---------------------------------------------------------------------------
add_executable(test_libshader_shadow_endpoints test_shadow_endpoints.cpp)
target_compile_features(test_libshader_shadow_endpoints PRIVATE cxx_std_20)
target_include_directories(test_libshader_shadow_endpoints PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer)
target_link_libraries(test_libshader_shadow_endpoints PRIVATE ribRender libshader_shading openrendercommon)
add_test(NAME LibShader_ShadowEndpoints COMMAND test_libshader_shadow_endpoints)
set_tests_properties(LibShader_ShadowEndpoints PROPERTIES TIMEOUT 60 LABELS "libshader;unit")

# ---------------------------------------------------------------------------
# Spec 060 (one traced shadow() for every shader type), T054: L inside `solar` (shading/solarCone.h): the power-of-two length rule (Solar_PowerOfTwoBitIdentity)
# and the direction of the cone (Solar_ConePrecedence). Written before solarCone.h existed, each an executable of its own
# ("red" was "does not build yet"); the guard left with Phase 4 (T061), when solarCone.h was added.
# ---------------------------------------------------------------------------
foreach(_solar_test pow2 cone)
    add_executable(test_libshader_solar_${_solar_test} test_solar_${_solar_test}.cpp)
    target_compile_features(test_libshader_solar_${_solar_test} PRIVATE cxx_std_20)
    target_include_directories(test_libshader_solar_${_solar_test} PRIVATE
        ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
        ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
        ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
        ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer)
    target_link_libraries(test_libshader_solar_${_solar_test} PRIVATE ribRender libshader_shading openrendercommon)
endforeach()
add_test(NAME Solar_PowerOfTwoBitIdentity COMMAND test_libshader_solar_pow2)
add_test(NAME Solar_ConePrecedence COMMAND test_libshader_solar_cone)
set_tests_properties(Solar_PowerOfTwoBitIdentity Solar_ConePrecedence PROPERTIES TIMEOUT 60 LABELS "libshader;unit")

# ---------------------------------------------------------------------------
# Spec 060 (one traced shadow() for every shader type), T072: the four-point form of shadow() in the compiler. Compiler_ShadowFourPointEmitter drives the
# JIT emitter with hand-built IR (the one- and four-point dispatch and the malformed shapes); Compiler_ShadowFourPointBits compares the bits of the compiler's
# four 'shadow' rows. Written first; registered unconditionally since Phase 5 (T084, T077: builtinTables.cpp regenerated).
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)
    add_executable(test_libshader_shadow_four_point test_shadow_four_point.cpp)
    target_compile_features(test_libshader_shadow_four_point PRIVATE cxx_std_20)
    target_include_directories(test_libshader_shadow_four_point PRIVATE
        ${CMAKE_SOURCE_DIR}/src/libshader/compiler   # llvmEmitter.h, ir.h, rslo.h
        ${CMAKE_BINARY_DIR}/src/libshader/compiler   # Flex/Bison generated headers
        ${CMAKE_SOURCE_DIR}/src)                     # common/, logging.h
    target_link_libraries(test_libshader_shadow_four_point PRIVATE libRSLCompile_internal openrendercommon)
    add_test(NAME Compiler_ShadowFourPointEmitter COMMAND test_libshader_shadow_four_point emitter WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(Compiler_ShadowFourPointEmitter PROPERTIES TIMEOUT 120 LABELS "libshader;compiler;unit")
    add_test(NAME Compiler_ShadowFourPointBits COMMAND test_libshader_shadow_four_point bits WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(Compiler_ShadowFourPointBits PROPERTIES TIMEOUT 120 LABELS "libshader;compiler;unit")
endif()

# ---------------------------------------------------------------------------
# Spec 060 (one traced shadow() for every shader type), Phase 6 (US4), T092 and T093: the compiler's warning for a traced shadow() outside every illuminance
# (contracts/compiler-diagnostics.md). Compiler_ShadowOutsideIlluminance shells out to oshader over the fixtures of fixtures/shadow_outside (the warning, its
# place, none where there should be none, in .rslo and .slo); Compiler_NoNewShadowWarnings compiles every shipped and test shader and finds the warning on
# exactly the two #236 shaders (two each: Q2, H2). Written first; registered unconditionally since Phase 6 (T099).
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)
    set(_shadow_outside_jit 1)
else()
    set(_shadow_outside_jit 0)
endif()
add_executable(test_libshader_shadow_outside_illuminance test_shadow_outside_illuminance.cpp)
target_compile_features(test_libshader_shadow_outside_illuminance PRIVATE cxx_std_20)
add_dependencies(test_libshader_shadow_outside_illuminance oshader)
add_test(NAME Compiler_ShadowOutsideIlluminance COMMAND test_libshader_shadow_outside_illuminance)
set_tests_properties(Compiler_ShadowOutsideIlluminance PROPERTIES
    TIMEOUT 120
    LABELS  "libshader;compiler;unit"
    ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;FIXTURE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/shadow_outside;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes;HAVE_JIT=${_shadow_outside_jit}")
add_executable(test_libshader_no_new_shadow_warnings test_no_new_shadow_warnings.cpp)
target_compile_features(test_libshader_no_new_shadow_warnings PRIVATE cxx_std_20)
add_dependencies(test_libshader_no_new_shadow_warnings oshader)
add_test(NAME Compiler_NoNewShadowWarnings COMMAND test_libshader_no_new_shadow_warnings)
set_tests_properties(Compiler_NoNewShadowWarnings PROPERTIES
    TIMEOUT 900
    LABELS  "libshader;compiler;unit"
    ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;SOURCE_ROOT=${CMAKE_SOURCE_DIR};SKIP_LIST=${CMAKE_CURRENT_SOURCE_DIR}/reference/oshader_all_skip.txt;HAVE_JIT=${_shadow_outside_jit}")

# ---------------------------------------------------------------------------
# Spec 060 (one traced shadow() for every shader type), Phase 7 (US5), T106: Compiler_TimeGlobalsNode. `oshader --jit` writes openrender.shader.timeglobals only for a
# module whose IR names time, dtime or dPdtime, records 2.2.0 for it and 2.0.0 for the others, and no pinned shader gains the node.
# ---------------------------------------------------------------------------
if(OPENRENDER_HAVE_LLVM)
    add_executable(test_libshader_time_globals_node test_time_globals_node.cpp)
    target_compile_features(test_libshader_time_globals_node PRIVATE cxx_std_20)
    target_include_directories(test_libshader_time_globals_node PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_include_directories(test_libshader_time_globals_node SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(test_libshader_time_globals_node PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(test_libshader_time_globals_node PRIVATE openrendercommon ${_call_sites_llvm_libs})
    add_dependencies(test_libshader_time_globals_node oshader)
    add_test(NAME Compiler_TimeGlobalsNode COMMAND test_libshader_time_globals_node)
    set_tests_properties(Compiler_TimeGlobalsNode PROPERTIES TIMEOUT 120 LABELS "libshader;compiler;unit"
        ENVIRONMENT "OSHADER_BIN=$<TARGET_FILE:oshader>;FIXTURE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/time_globals;SHADER_INCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes;SHADER_DIRS=${CMAKE_BINARY_DIR}/shaders:${OPENRENDER_PROBE_SHADER_DIR}")
endif()

# ---------------------------------------------------------------------------
# Spec 052 (the shading runtime library), engine changes E2 to E7: the loader tests (label `libshader`). Red first (D1): they did not compile or
# link before their change. Loader_ConcurrentParse was expected to pass on the starting tree (T033's exception); measured, it was red there
# (9 of 9 runs: the parser's global state is corrupted); T051's TSan run with E2 removed is still recorded.
#   Loader_ConcurrentParse     T033, E2/E5   two threads load the shipped .rslo set, and the JIT engine's lookups run during a compile
#   Loader_BufferEqualsPath    T034, E6/E7   parseShaderBuffer / parseSloShaderBuffer equal the path routes (digest, then Ci/Oi on 256 points)
#   Jit_BufferModules          T035, E4/E7   one logical name, two byte sets: two modules, own slots, own code (JIT builds)
#   Jit_ReleaseModule          T036, E4      1,000 load/release cycles: no live module left, resident growth under 4 MB (JIT builds)
#   Loader_InitNoTexture       Phase 4, E3   a parameter default that names a texture, environment, shadow or 3D texture file cannot reach the
#                                            arena lock a second time (bind's step 7 holds it): .rslo and .slo, bound against renderer-like services
# ---------------------------------------------------------------------------
set(_052_loader_includes
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_SOURCE_DIR}/tests/shading_contract ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR})
set(_052_loader_libs openrender_common_flags libshader_shading openrendercommon Threads::Threads)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _052_loader_libs libRSLCompile) # loader_support.h compiles RSL source to .slo bytes through its memory entry
endif()

# T033: it uses neither State nor Texturing
add_executable(test_loader_concurrent_parse test_loader_concurrent_parse.cpp)
target_compile_features(test_loader_concurrent_parse PRIVATE cxx_std_20)
target_include_directories(test_loader_concurrent_parse PRIVATE ${_052_loader_includes})
target_link_libraries(test_loader_concurrent_parse PRIVATE ${_052_loader_libs})
add_dependencies(test_loader_concurrent_parse openrender_shaders)
add_test(NAME Loader_ConcurrentParse COMMAND test_loader_concurrent_parse ${CMAKE_BINARY_DIR}/shaders)
set_tests_properties(Loader_ConcurrentParse PROPERTIES TIMEOUT 600 LABELS "libshader")

if(TARGET state_only_sources)
    # T034: the standalone harness of the shading contract builds attributes and a transform: the State-only sources
    add_executable(test_loader_buffer_equals_path test_loader_buffer_equals_path.cpp)
    target_compile_features(test_loader_buffer_equals_path PRIVATE cxx_std_20)
    target_include_directories(test_loader_buffer_equals_path PRIVATE ${_052_loader_includes})
    target_link_libraries(test_loader_buffer_equals_path PRIVATE ${_052_loader_libs} state_only_sources)
    add_dependencies(test_loader_buffer_equals_path openrender_shaders)
    add_test(NAME Loader_BufferEqualsPath COMMAND test_loader_buffer_equals_path ${CMAKE_BINARY_DIR}/shaders)
    set_tests_properties(Loader_BufferEqualsPath PROPERTIES TIMEOUT 900 LABELS "libshader")
endif()

if(OPENRENDER_HAVE_LLVM AND TARGET state_only_sources)
    add_executable(test_loader_init_no_texture test_loader_init_no_texture.cpp)
    target_compile_features(test_loader_init_no_texture PRIVATE cxx_std_20)
    target_include_directories(test_loader_init_no_texture PRIVATE ${_052_loader_includes} ${CMAKE_SOURCE_DIR}/tests/shading_system)
    target_link_libraries(test_loader_init_no_texture PRIVATE ${_052_loader_libs} state_only_sources)
    add_test(NAME Loader_InitNoTexture COMMAND test_loader_init_no_texture)
    set_tests_properties(Loader_InitNoTexture PROPERTIES TIMEOUT 300 LABELS "libshader")
endif()

if(OPENRENDER_HAVE_LLVM)
    add_executable(test_jit_release_module test_jit_release_module.cpp)
    target_compile_features(test_jit_release_module PRIVATE cxx_std_20)
    target_include_directories(test_jit_release_module PRIVATE ${_052_loader_includes})
    target_link_libraries(test_jit_release_module PRIVATE ${_052_loader_libs})
    add_test(NAME Jit_ReleaseModule COMMAND test_jit_release_module)
    set_tests_properties(Jit_ReleaseModule PROPERTIES TIMEOUT 900 LABELS "libshader")

    if(TARGET state_only_sources AND TARGET plugin_shadeop_good)
        add_executable(test_jit_buffer_modules test_jit_buffer_modules.cpp)
        target_compile_features(test_jit_buffer_modules PRIVATE cxx_std_20)
        target_include_directories(test_jit_buffer_modules PRIVATE ${_052_loader_includes})
        target_link_libraries(test_jit_buffer_modules PRIVATE ${_052_loader_libs} state_only_sources)
        add_dependencies(test_jit_buffer_modules plugin_shadeop_good)
        add_test(NAME Jit_BufferModules COMMAND test_jit_buffer_modules $<TARGET_FILE_DIR:plugin_shadeop_good>)
        set_tests_properties(Jit_BufferModules PROPERTIES TIMEOUT 300 LABELS "libshader")
    endif()
endif()
