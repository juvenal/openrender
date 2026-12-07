# Link_JitRttiMatchesLLVM (GitHub #299): the two sources that handle llvm::Error (llvmJit.cpp in libRSLRuntime, llvmJitMetadata.cpp in
# libRSLJitMeta) are compiled with -fno-rtti exactly when LLVM was built without RTTI, and with no -fno-rtti when it was built with it.
# A Debug link fails otherwise (an -O0 build keeps llvm::ErrorInfo<ErrorList>, whose typeinfo base LLVM does not export); Release hides
# it, so the check reads the per-object compile lines, which are the same in every configuration.
#
#   cmake -DBUILD_DIR=<build tree> -DLLVM_RTTI=<ON|OFF|UNDEFINED> [-DGENERATOR_FILES=<file;file>] -P check_jit_rtti.cmake
#
# Reads build.make (Makefile generators) or build.ninja under BUILD_DIR/src/libshader/shading. Nothing read is a failure: a check
# that reads nothing would pass on any tree (gotcha 43). GENERATOR_FILES replaces the files read, for the mutation check.
if(NOT DEFINED BUILD_DIR OR NOT DEFINED LLVM_RTTI)
    message(FATAL_ERROR "Link_JitRttiMatchesLLVM: -DBUILD_DIR= and -DLLVM_RTTI= are required")
endif()
if(LLVM_RTTI STREQUAL "OFF")
    set(_expect_flag TRUE)
else()
    set(_expect_flag FALSE)   # ON, or LLVM_ENABLE_RTTI undefined (counts as ON)
endif()

if(DEFINED GENERATOR_FILES)
    set(_files ${GENERATOR_FILES})
else()
    file(GLOB_RECURSE _files "${BUILD_DIR}/src/libshader/shading/*build.make")
    if(EXISTS "${BUILD_DIR}/build.ninja")
        set(_files "${BUILD_DIR}/build.ninja")
    endif()
endif()
if(NOT _files)
    message(FATAL_ERROR "Link_JitRttiMatchesLLVM: no build.make or build.ninja found under ${BUILD_DIR}")
endif()

set(_text "")
foreach(_f IN LISTS _files)
    if(NOT EXISTS "${_f}")
        message(FATAL_ERROR "Link_JitRttiMatchesLLVM: cannot read ${_f}")
    endif()
    file(READ "${_f}" _t)
    string(APPEND _text "${_t}\n")
endforeach()
string(REPLACE "\r" "" _text "${_text}")
string(REPLACE "\n" ";" _lines "${_text}")   # no source has a ';' in its compile line; flags with one would still contain the source name

set(_problems "")
foreach(_src llvmJit llvmJitMetadata)
    # the compile line of one object: a Makefile rule's command ends in "-c <path>/<src>.cpp"; a Ninja build edge names the object and
    # carries a FLAGS line (and, for a per-source option, the same text) below it
    set(_found FALSE)
    set(_has_flag FALSE)
    set(_in_edge FALSE)
    foreach(_l IN LISTS _lines)
        if(_l MATCHES "-c [^ ]*/${_src}\\.cpp$")
            set(_found TRUE)
            if(_l MATCHES " -fno-rtti( |$)")
                set(_has_flag TRUE)
            endif()
        elseif(_l MATCHES "^build [^ ]*[/.]${_src}\\.cpp\\.o:")
            set(_in_edge TRUE)
            set(_found TRUE)
        elseif(_in_edge)
            if(_l MATCHES "^  FLAGS = .*-fno-rtti( |$)")
                set(_has_flag TRUE)
            endif()
            if(NOT _l MATCHES "^  ")
                set(_in_edge FALSE)
            endif()
        endif()
    endforeach()
    if(NOT _found)
        message(FATAL_ERROR "Link_JitRttiMatchesLLVM: no compile line of ${_src}.cpp in: ${_files}")
    endif()
    if(_expect_flag AND NOT _has_flag)
        string(APPEND _problems "\n  ${_src}.cpp is compiled without -fno-rtti, but LLVM was built with RTTI OFF")
    elseif(NOT _expect_flag AND _has_flag)
        string(APPEND _problems "\n  ${_src}.cpp is compiled with -fno-rtti, but LLVM has RTTI (LLVM_ENABLE_RTTI=${LLVM_RTTI})")
    endif()
endforeach()
if(_problems)
    message(FATAL_ERROR "Link_JitRttiMatchesLLVM:${_problems}")
endif()
message(STATUS "Link_JitRttiMatchesLLVM: llvmJit.cpp and llvmJitMetadata.cpp follow LLVM_ENABLE_RTTI=${LLVM_RTTI} (-fno-rtti: ${_expect_flag})")
