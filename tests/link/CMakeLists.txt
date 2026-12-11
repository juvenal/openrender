# Spec 029 (hider / shading separation): the link and scope tests. Label `link` (everyday run) and `link-package`
# (opt-in, registered only with -DOPENRENDER_LINK_PACKAGE_TEST=ON).
#
#   Link_ShadingSelfContained (T-L1)  libshader_shading imports nothing: no flat-namespace bind (macOS), no symbol libRIBRender defines (Linux)
#   Link_StaticConsumer       (T-L2)  a program linked plainly against ribRender_static renders the #24 scene, with a renderer backend
#   Link_NoWorkaroundText     (T-L3)  none of the link workarounds is spelled in a build file; the load stub is gone
#   Link_PackageStaticConsumer(T-L4)  the same through the installed package (opt-in: builds and installs a second tree)
#   ShadingScope_Greps        (T-S1)  the scope of Shading and the hiders, one sub-check per phase
#
# None of these carries the `architecture` label (a regular expression: `link` and `link-package` do not contain it).

# The sub-checks of ShadingScope_Greps that are true so far. Each phase appends the sub-checks it makes true
# (Phase 3: S1a;S1b, Phase 5: S1c;S1f, Phase 6: S1d, Phase 7: S1e). An empty list is an error of the script, so the
# registered test can never pass vacuously.
set(OR029_SCOPE_CHECKS "S1a;S1b;S1c;S1d;S1e;S1f")  # Phase 7

# ---- T-L1 ------------------------------------------------------------------------------------------------------
# Enabled in Phase 3 (registered like an ordinary test; no DISABLED marker)
add_test(NAME Link_ShadingSelfContained
    COMMAND ${CMAKE_COMMAND} "-DLIB=$<TARGET_FILE:libshader_shading>" "-DRENDER=$<TARGET_FILE:ribRender>" "-DSYSTEM=${CMAKE_SYSTEM_NAME}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_shading_self_contained.cmake)
set_tests_properties(Link_ShadingSelfContained PROPERTIES TIMEOUT 120 LABELS "link")

# ---- T-L3 ------------------------------------------------------------------------------------------------------
# Enabled in Phase 4 (registered like an ordinary test; no DISABLED marker)
add_test(NAME Link_NoWorkaroundText
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_workaround_text.cmake)
set_tests_properties(Link_NoWorkaroundText PROPERTIES TIMEOUT 60 LABELS "link")

# ---- T-S1 ------------------------------------------------------------------------------------------------------
# The include path of the shading library is read from the generated compile_commands.json when it exists and from
# the flags.make of its target otherwise (build tree, generator-specific): the script takes the directory of the
# target's build files.
# Enabled in Phase 3 with the sub-checks that are true so far (OR029_SCOPE_CHECKS; S1c and S1f joined in Phase 5, S1d in Phase 6, S1e in Phase 7)
add_test(NAME ShadingScope_Greps
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DCHECKS=${OR029_SCOPE_CHECKS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_scope.cmake)
set_tests_properties(ShadingScope_Greps PROPERTIES TIMEOUT 60 LABELS "link")

# ---- T-L2 ------------------------------------------------------------------------------------------------------
# A program linked plainly against ribRender_static (no force-load, whole-archive or export-dynamic). Enabled in
# Phase 4 (it joined the normal build then; before, it aborted at launch).
add_executable(test_link_static_consumer static_consumer.cpp)
target_compile_features(test_link_static_consumer PRIVATE cxx_std_20)
target_include_directories(test_link_static_consumer PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse)
target_link_libraries(test_link_static_consumer PRIVATE openrender_common_flags ribRender_static libshader_shading openrendercommon ${CMAKE_DL_LIBS})
add_dependencies(test_link_static_consumer openrender_shaders)

set(OR029_STATIC_CONSUMER_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND OR029_STATIC_CONSUMER_FORMATS slo)
endif()
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_StaticConsumer)
add_test(NAME Link_StaticConsumer
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:test_link_static_consumer>" "-DFORMATS=${OR029_STATIC_CONSUMER_FORMATS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_static_consumer.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_StaticConsumer)
set_tests_properties(Link_StaticConsumer PROPERTIES TIMEOUT 300 LABELS "link"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

# ---- Spec 030: Link_StaticConsumerRegistries (FR-006, SC-008, research R13) -------------------------------------
# A sibling of the approved Link_StaticConsumer, which stays byte-for-byte as it is: the same plain static link, and the
# registries must still list every built-in hider (raytrace reyes zbuffer photon, aliases hidden and stochastic) and the
# integrator classic, and render one frame with each hider under Integrator "classic". Enabled at the Test gate of Phase 9
# (it was red: no registries).
add_executable(test_link_static_consumer_registries static_consumer_registries.cpp)
target_compile_features(test_link_static_consumer_registries PRIVATE cxx_std_20)
target_include_directories(test_link_static_consumer_registries PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport)
target_link_libraries(test_link_static_consumer_registries PRIVATE openrender_common_flags ribRender_static libshader_shading openrendercommon ${CMAKE_DL_LIBS})
add_dependencies(test_link_static_consumer_registries openrender_shaders)

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_StaticConsumerRegistries)
add_test(NAME Link_StaticConsumerRegistries
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:test_link_static_consumer_registries>" "-DFORMATS=${OR029_STATIC_CONSUMER_FORMATS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_static_consumer_registries.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_StaticConsumerRegistries)
set_tests_properties(Link_StaticConsumerRegistries PROPERTIES TIMEOUT 300 LABELS "link"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

# ---- T-L4 ------------------------------------------------------------------------------------------------------
# Opt-in: configures, builds and installs a scratch copy of this tree (CMAKE_INSTALL_PREFIX=<scratch>, so GitHub #23 is
# not hit), then configures, builds and runs the consumer of package/ through find_package(openRender COMPONENTS Static).
# The runner builds with `cmake --build -j<n>` directly (never cpujob: the outer ctest job holds the machine-wide lock).
# PREFIX_DIR reuses an install a previous run made (the Phase 2 red run and T015's build-pkg); without it the runner
# builds its own. On macOS the consumer is configured with the vcpkg toolchain line read from this build's cache
# (CMAKE_TOOLCHAIN_FILE, VCPKG_MANIFEST_MODE=OFF, VCPKG_INSTALLED_DIR, VCPKG_TARGET_TRIPLET): GitHub #141.
set(OR029_PACKAGE_PREFIX "" CACHE PATH "Link_PackageStaticConsumer: reuse an existing install prefix instead of building and installing a scratch tree (evidence runs)")
set(OR029_PACKAGE_REMOVE_BLOCK OFF CACHE BOOL "Link_PackageStaticConsumer: delete the package's workaround block from a scratch copy of the installed config (the red mechanism; the consumer is then expected to fail)")
if(OPENRENDER_LINK_PACKAGE_TEST)
    if(APPLE)
        set(_package_jobs 4)
    else()
        set(_package_jobs 2)
    endif()
    # spec 048 (FR-004): in an OIIO-on tree the scratch tree is an OIIO-on tree too, and the runner checks the OIIO edge
    set(_package_oiio_args "")
    if(HAVE_OIIO)
        set(_oiio_extra "-DOPENRENDER_ENABLE_OIIO=ON")
        if(OpenImageIO_ROOT)
            list(APPEND _oiio_extra "-DOpenImageIO_ROOT=${OpenImageIO_ROOT}")
        endif()
        # a ;-list does not survive add_test and -D unescaped: the runner receives the arguments joined with "|"
        list(JOIN _oiio_extra "|" _oiio_extra_joined)
        set(_package_oiio_args "-DCONFIGURE_EXTRA_ARGS=${_oiio_extra_joined}" "-DEXPECT_OIIO=ON")
    endif()
    add_test(NAME Link_PackageStaticConsumer
        COMMAND ${CMAKE_COMMAND}
            "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/package_work"
            "-DCONSUMER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/package" "-DJOBS=${_package_jobs}"
            "-DFORMATS=${OR029_STATIC_CONSUMER_FORMATS}" "-DGENERATOR=${CMAKE_GENERATOR}" "-DBUILD_TYPE=${CMAKE_BUILD_TYPE}"
            "-DPREFIX_DIR=${OR029_PACKAGE_PREFIX}" "-DREMOVE_PACKAGE_BLOCK=${OR029_PACKAGE_REMOVE_BLOCK}"
            ${_package_oiio_args}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_test.cmake)
    set_tests_properties(Link_PackageStaticConsumer PROPERTIES TIMEOUT 7200 LABELS "link-package")
endif()

# --- Spec 033 (Phase 2; DEP-2): Link_RenameAliases, red first; enabled in Phase 8 (the Test gate of part B) --------------------------
# Phase 8 (part A) creates libRSLInfo (and its archive), Phase 8 (part B) renames libshader_shading to libRSLRuntime and keeps the old
# names as aliases and compatibility symlinks; the phase that does the last of it enables this test.
# An absent target is passed as an empty value: the script then fails with "no such target", which was this test's red reason until
# the renames existed.
foreach(_pair "RUNTIME|libRSLRuntime" "RUNTIME_ALIAS|libshader_shading" "INFO|libRSLInfo" "INFO_ALIAS|libshader_runtime"
        "INFO_STATIC|libRSLInfo_static" "INFO_STATIC_ALIAS|libshader_runtime_static" "RSLO_ALIAS|rslo" "RSLO_STATIC_ALIAS|rslo_static"
        "COMPILER|libRSLCompile" "COMPILER_ALIAS|libshader_compiler" "COMPILER_STATIC|libRSLCompile_static"
        "COMPILER_STATIC_ALIAS|libshader_compiler_static")
    string(REPLACE "|" ";" _parts "${_pair}")
    list(GET _parts 0 _var)
    list(GET _parts 1 _target)
    # tests/ is configured before src/, so a TARGET test here cannot see the libraries: the generator expression is evaluated at
    # generate time, and a target that does not exist is passed as an empty value (the script then reports "no such target")
    list(APPEND _033_rename_args "-D${_var}=$<$<TARGET_EXISTS:${_target}>:$<TARGET_FILE:${_target}>>")
endforeach()
or033_test(Link_RenameAliases LABELS "link" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} ${_033_rename_args} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_rename_aliases.cmake)

# --- Spec 033 (Phase 8, DEP-4): Link_InfoRuntimeNotCoLinked -----------------------------------------------------------------------
# No link line and no resolved dependency closure holds two owners of the flex/bison "rslo*" globals (libRSLRuntime, libRSLInfo;
# the compiler left the list in spec 043: its parser is rslc* and private): on ELF the first image loaded interposes the other's parser. Not red first: it is a guard that passes on a
# finished tree and is proved by mutation checks (a scratch link line and a scratch dependency list that each name a second owner).
add_test(NAME Link_InfoRuntimeNotCoLinked
    COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_info_runtime_not_colinked.cmake)
set_tests_properties(Link_InfoRuntimeNotCoLinked PROPERTIES TIMEOUT 300 LABELS "link")

# --- GitHub #299: Link_JitRttiMatchesLLVM ------------------------------------------------------------------------------------------
# llvmJit.cpp and llvmJitMetadata.cpp (the two sources that handle llvm::Error) are compiled with -fno-rtti exactly when LLVM was built
# with RTTI OFF (vcpkg's), and without it otherwise. A Debug link fails when they are not; Release hides it, so the test reads the
# per-object compile lines (build.make or build.ninja) and runs in every configuration. Proved by a mutation run (the flag removed).
if(OPENRENDER_HAVE_LLVM)
    if(DEFINED LLVM_ENABLE_RTTI)
        set(_299_rtti "${LLVM_ENABLE_RTTI}")
    else()
        set(_299_rtti "UNDEFINED")
    endif()
    add_test(NAME Link_JitRttiMatchesLLVM
        COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DLLVM_RTTI=${_299_rtti}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_jit_rtti.cmake)
    set_tests_properties(Link_JitRttiMatchesLLVM PROPERTIES TIMEOUT 60 LABELS "link")
endif()

# --- Spec 043 (Phase 1; FR-026, tasks.md T028, T041): Link_CompilerStaticCoLink ----------------------------------------------------
# A program that links the compiler's STATIC archive (libRSLCompile_static) and the shared libRSLRuntime, compiles a probe shader with
# the archive's orRslcCompile and loads the object through the runtime; `nm` of the program shows no "rslo" definition of its own and
# the archive's "rslc" parser once. Written red first: on the starting tree the archive and the runtime both define the "rslo*"
# globals (the red run linked it through the old name libshader_compiler_static). The compiler's header and the shading engine's
# live in two translation units (gotcha 42).
if(TARGET state_only_sources)
    set(_043_ss_dir ${CMAKE_SOURCE_DIR}/tests/shading_system)
    add_executable(test_link_static_compiler_colink static_compiler_colink_main.cpp static_compiler_colink_compile.cpp)
    target_compile_features(test_link_static_compiler_colink PRIVATE cxx_std_20)
    target_include_directories(test_link_static_compiler_colink PRIVATE
        ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
        ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
        ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
        ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading
        ${CMAKE_SOURCE_DIR}/src/display ${CMAKE_SOURCE_DIR}/tests/shading_contract ${_043_ss_dir} ${CMAKE_BINARY_DIR})
    target_link_libraries(test_link_static_compiler_colink PRIVATE openrender_common_flags
        libRSLCompile_static
        libshader_shading openrendercommon state_only_sources Threads::Threads)
    if(OPENRENDER_HAVE_LLVM)
        target_compile_definitions(test_link_static_compiler_colink PRIVATE SHADING_CONTRACT_HAVE_JIT=1)
    endif()
    find_program(OR043_NM nm)
    add_test(NAME Link_CompilerStaticCoLink
        COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:test_link_static_compiler_colink>" "-DNM=${OR043_NM}"
                "-DPROBE=${CMAKE_CURRENT_SOURCE_DIR}/static_compiler_colink_probe.sl"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_CompilerStaticCoLink"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_static_compiler_colink.cmake)
    set_tests_properties(Link_CompilerStaticCoLink PROPERTIES TIMEOUT 120 LABELS "link;rslcompile")
endif()

# --- Spec 043 (Phase 2; FR-026, tasks.md T063): Link_CompilerCoLink --------------------------------------------------------------------
# Two programs, both linking the SHARED libRSLCompile: one with libRSLRuntime (the shading engine: it compiles a probe through the
# API and loads the object with ShadingSystem) and one with libRSLInfo (it compiles a shipped shader and reads the object with
# describeShaderFile). The libraries used to define the same "rslo*" parser globals; the compiler's parser is rslc* now. The checker
# runs both and reads their dependencies, so that a program that did not call into the library cannot pass by losing it from NEEDED
# (gotcha 43). Registered in Phase 2 (in Phase 1 nothing of libRSLCompile was callable). The programs also join rslcompile_tests.
if(TARGET state_only_sources)
    add_executable(test_link_compiler_colink_runtime static_compiler_colink_main.cpp static_compiler_colink_compile.cpp)
    target_compile_features(test_link_compiler_colink_runtime PRIVATE cxx_std_20)
    target_include_directories(test_link_compiler_colink_runtime PRIVATE
        ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
        ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
        ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
        ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading
        ${CMAKE_SOURCE_DIR}/src/display ${CMAKE_SOURCE_DIR}/tests/shading_contract ${_043_ss_dir} ${CMAKE_BINARY_DIR})
    target_link_libraries(test_link_compiler_colink_runtime PRIVATE openrender_common_flags libRSLCompile libshader_shading
        openrendercommon state_only_sources Threads::Threads)
    if(OPENRENDER_HAVE_LLVM)
        target_compile_definitions(test_link_compiler_colink_runtime PRIVATE SHADING_CONTRACT_HAVE_JIT=1)
    endif()
    add_executable(test_link_compiler_colink_info compiler_colink_info.cpp)
    target_compile_features(test_link_compiler_colink_info PRIVATE cxx_std_20)
    target_include_directories(test_link_compiler_colink_info PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include)
    target_link_libraries(test_link_compiler_colink_info PRIVATE openrender_common_flags libRSLCompile libRSLInfo openrendercommon)
    add_dependencies(test_link_compiler_colink_info openrender_shaders)
    add_test(NAME Link_CompilerCoLink
        COMMAND ${CMAKE_COMMAND}
            "-DRUNTIME_EXE=$<TARGET_FILE:test_link_compiler_colink_runtime>" "-DINFO_EXE=$<TARGET_FILE:test_link_compiler_colink_info>"
            "-DSHADER=${CMAKE_SOURCE_DIR}/shaders/plastic.sl" "-DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/shaders/includes"
            "-DPROBE=${CMAKE_CURRENT_SOURCE_DIR}/static_compiler_colink_probe.sl"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_CompilerCoLink"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_compiler_colink.cmake)
    set_tests_properties(Link_CompilerCoLink PROPERTIES TIMEOUT 120 LABELS "link;rslcompile")
    if(TARGET rslcompile_tests)
        add_dependencies(rslcompile_tests test_link_compiler_colink_runtime test_link_compiler_colink_info)
    endif()
endif()

# --- Spec 052 (Phase 7; FR-003, SC-008, tasks.md T098): Link_ShadeCompileRuntime ------------------------------------------------------------
# A program that links libRSLCompile and libRSLShade and calls both (compile in memory, load, run one point); the checker runs it and reads the
# dependencies: the program loads both libraries, libRSLShade loads libRSLRuntime, and none of the three names libRSLInfo. Written first and seen red
# behind OPENRENDER_052_RED_TESTS (validation.md section 20); T107 removed the gating.
add_executable(test_link_shade_compile_runtime shade_compile_runtime.cpp)
target_compile_features(test_link_shade_compile_runtime PRIVATE cxx_std_20)
target_include_directories(test_link_shade_compile_runtime PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/shade/public ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${CMAKE_SOURCE_DIR}/src/include)
target_link_libraries(test_link_shade_compile_runtime PRIVATE openrender_common_flags libRSLShade libRSLCompile)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_ShadeCompileRuntime)
add_test(NAME Link_ShadeCompileRuntime
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:test_link_shade_compile_runtime>" "-DSHADE_LIB=$<TARGET_FILE:libRSLShade>"
        "-DCOMPILE_LIB=$<TARGET_FILE:libRSLCompile>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_ShadeCompileRuntime"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_shade_compile_runtime.cmake)
set_tests_properties(Link_ShadeCompileRuntime PROPERTIES TIMEOUT 120 LABELS "link;rslshade")

# --- Spec 052 (Phase 11; FR-034, O-1, O-11, N-1; tasks.md T149, T150): the co-link with the renderer and the O-1 mutation -------------------------------------
# Written first and seen red behind OPENRENDER_052_RED_TESTS (validation.md section 28); T154 removed the gating.
add_executable(test_link_shade_renderer_colink shade_renderer_colink.cpp)
target_compile_features(test_link_shade_renderer_colink PRIVATE cxx_std_20)
target_include_directories(test_link_shade_renderer_colink PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/libshader/shade/public ${CMAKE_SOURCE_DIR}/src/include)
target_link_libraries(test_link_shade_renderer_colink PRIVATE openrender_common_flags ribRender libRSLShade openrendercommon ${CMAKE_DL_LIBS})
add_dependencies(test_link_shade_renderer_colink openrender_shaders rslshade_shaders)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_ShadeRendererCoLink)
add_test(NAME Link_ShadeRendererCoLink
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:test_link_shade_renderer_colink>" "-DSHADER=${CMAKE_BINARY_DIR}/tests/rslshade/shaders/rsls_anchor.rslo"
        "-DRIB_LIB=$<TARGET_FILE:ribRender>" "-DSHADE_LIB=$<TARGET_FILE:libRSLShade>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_ShadeRendererCoLink"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run_shade_renderer_colink.cmake)
set_tests_properties(Link_ShadeRendererCoLink PROPERTIES TIMEOUT 300 LABELS "link;rslshade"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

add_test(NAME Link_ShadeInfoMutation
    COMMAND ${CMAKE_COMMAND} "-DBUILD_DIR=${CMAKE_BINARY_DIR}" "-DCHECK=${CMAKE_CURRENT_SOURCE_DIR}/check_info_runtime_not_colinked.cmake"
        "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/cwd/Link_ShadeInfoMutation" -P ${CMAKE_CURRENT_SOURCE_DIR}/run_shade_info_mutation.cmake)
set_tests_properties(Link_ShadeInfoMutation PROPERTIES TIMEOUT 600 LABELS "link")

