# SloGates_JitlessDisabled (GitHub #281): every -slo test is DISABLED exactly when the build has no JIT (check_slo_gates.cmake reads the
# registered tests back through ctest). It is meaningful in both trees: with the JIT it asserts none of them is disabled, without it that
# every one is, bar an explicit allow-list in the script.
add_test(NAME SloGates_JitlessDisabled
    COMMAND ${CMAKE_COMMAND} -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DHAVE_LLVM=${OPENRENDER_HAVE_LLVM}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_slo_gates.cmake)
set_tests_properties(SloGates_JitlessDisabled PROPERTIES TIMEOUT 300 LABELS "visual;regression;slo_gates")
