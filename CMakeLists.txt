# CMAKE_OSX_DEPLOYMENT_TARGET must be set BEFORE project() to actually take
# effect: project() seeds it as an (empty) cache entry during its own
# Apple-platform bootstrap, and a later set(... CACHE STRING ...) without
# FORCE -- which is what this file used to do, well after project() -- is a
# silent no-op against a cache entry that already exists. Confirmed empty in
# a fresh CMakeCache.txt: every macOS binary here has actually been compiled
# against the SDK's own ambient OS version (26.0 on this machine), not 11.0 as
# this file appeared to declare for however long that line existed.
#
# The floor is 13.3 (Ventura), not 11.0: once the deployment target was
# actually enforced, logging.hpp's std::format use of floating-point
# arguments failed to compile -- Apple's libc++ implements std::format's
# floating-point path via std::to_chars(double), and Apple's SDK only ships
# that starting macOS 13.3 ("'to_chars' is unavailable: introduced in macOS
# 13.3"). 11.0 was therefore never a buildable floor on Apple's own toolchain
# for however long this line existed; it just went unenforced. This mirrors
# the GCC 13 (<format>) / GCC 11 (<source_location>) floors already
# documented for Linux -- same std::format dependency, different C++ runtime.
#
# CMAKE_OSX_ARCHITECTURES has the exact same pre-project()-CACHE-entry
# mechanics, and this file used to (no-op) declare "arm64;x86_64" for
# universal binaries -- but actually forcing that, once fixed the same way,
# breaks this build immediately: Homebrew's TIFF here is a single-arch
# (arm64) bottle, and the link fails with "symbol(s) not found for
# architecture x86_64". So the "universal binaries" intent was apparently
# never actually exercised either, and turning it on for real is a separate
# decision (it requires universal builds of every Homebrew dependency) left
# alone here -- only the deployment-target floor, which has no such
# dependency-availability prerequisite, is fixed in this pass.
if(APPLE)
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS deployment version" FORCE)
    endif()
endif()

# vcpkg auto-detection (opt-in via VCPKG_ROOT), same pre-project() requirement
# as CMAKE_OSX_DEPLOYMENT_TARGET above: CMAKE_TOOLCHAIN_FILE is only read
# during project()'s own bootstrap, so this has to run before it or it's a
# silent no-op. Unset VCPKG_ROOT (the default) leaves CMAKE_TOOLCHAIN_FILE
# untouched and every existing find_package(TIFF/PNG/ZLIB/OpenEXR CONFIG) call
# resolves Homebrew exactly as before -- opting in changes nothing for anyone
# who hasn't run scripts/setup-vcpkg-macos.sh.
#
# Only takes effect on a build directory's FIRST configure: CMake accepts a
# later change to CMAKE_TOOLCHAIN_FILE into the cache without acting on it,
# so flipping VCPKG_ROOT on/off for an existing build directory silently
# keeps linking whichever backend it started with. `rm -rf build` and
# reconfigure when switching.
# spec 048: whether the vcpkg install directory was chosen explicitly (-DVCPKG_INSTALLED_DIR=..., or kept by an
# earlier configure of this build directory). It has to be read before the block below copies the environment's
# value into the cache, which is the shared tree.
set(OPENRENDER_INSTALL_DIR_GIVEN FALSE)
if(DEFINED CACHE{VCPKG_INSTALLED_DIR})
    set(OPENRENDER_INSTALL_DIR_GIVEN TRUE)
endif()

if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    # macOS, and Linux for the self-contained .tar.gz package (the .deb/.rpm builds leave VCPKG_ROOT unset and use the
    # distribution's libraries)
    if(APPLE OR CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
        set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
            CACHE STRING "Vcpkg toolchain file")

        execute_process(COMMAND uname -m OUTPUT_VARIABLE OPENRENDER_HOST_ARCH
            OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(APPLE)
            set(OPENRENDER_VCPKG_OS osx)
        else()
            set(OPENRENDER_VCPKG_OS linux)
        endif()
        if(OPENRENDER_HOST_ARCH MATCHES "^(arm64|aarch64)$")
            set(VCPKG_TARGET_TRIPLET "arm64-${OPENRENDER_VCPKG_OS}-openrender" CACHE STRING "Vcpkg target triplet")
        else()
            set(VCPKG_TARGET_TRIPLET "x64-${OPENRENDER_VCPKG_OS}-openrender" CACHE STRING "Vcpkg target triplet")
        endif()
        unset(OPENRENDER_HOST_ARCH)
        unset(OPENRENDER_VCPKG_OS)

        set(VCPKG_OVERLAY_TRIPLETS "${CMAKE_CURRENT_SOURCE_DIR}/CMake/vcpkg-triplets"
            CACHE STRING "Vcpkg overlay triplets")

        # Shared across worktrees when set (see scripts/setup-vcpkg-macos.sh).
        # Left unset, vcpkg falls back to its own manifest-relative default
        # (vcpkg_installed/<triplet>/ next to this file) -- still correct,
        # just not shared.
        if(DEFINED ENV{VCPKG_INSTALLED_DIR})
            set(VCPKG_INSTALLED_DIR "$ENV{VCPKG_INSTALLED_DIR}" CACHE STRING "Vcpkg installed tree")
        endif()
    else()
        message(WARNING "VCPKG_ROOT is set but no vcpkg triplet exists yet for this "
            "platform (only macOS and Linux are vendored) -- ignoring it, falling back to "
            "system find_package().")
    endif()
endif()

# ########## OpenImageIO image backend (optional, spec 048) -- the option and, in vcpkg mode, its install tree
#
# OFF by default (P-Q13): nothing below changes a default build. ON asks for OpenImageIO >= 3.0 (checked after
# project(), next to the OpenEXR block); when it is not found the configure warns and builds the legacy tree.
#
# In vcpkg mode the OIIO packages come from the manifest feature `oiio` (vcpkg.json). vcpkg's manifest mode makes
# the install tree match the manifest exactly, so an OIIO-on and an OIIO-off configure must never share one tree:
# each flip would uninstall the other's packages, and with the shared tree (~/.cache/vcpkg-installed/openrender)
# it would write this branch's manifest into the tree every other worktree uses. The OIIO-on configure therefore
# derives its own directory ("<shared>-oiio", or vcpkg_installed-oiio next to this file) unless
# -DVCPKG_INSTALLED_DIR names one, and it refuses the shared tree and the manifest-relative default outright.
option(OPENRENDER_ENABLE_OIIO "Build the optional OpenImageIO >= 3.0 image backend (spec 048)" OFF)
if(OPENRENDER_ENABLE_OIIO AND CMAKE_TOOLCHAIN_FILE MATCHES "scripts/buildsystems/vcpkg\\.cmake$")
    list(APPEND VCPKG_MANIFEST_FEATURES oiio)
    if(NOT OPENRENDER_INSTALL_DIR_GIVEN)
        if(DEFINED ENV{VCPKG_INSTALLED_DIR})
            set(VCPKG_INSTALLED_DIR "$ENV{VCPKG_INSTALLED_DIR}-oiio" CACHE STRING "Vcpkg installed tree" FORCE)
        else()
            set(VCPKG_INSTALLED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg_installed-oiio"
                CACHE STRING "Vcpkg installed tree" FORCE)
        endif()
    endif()
    get_filename_component(_or_oiio_dir "${VCPKG_INSTALLED_DIR}" ABSOLUTE)
    get_filename_component(_or_default_dir "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg_installed" ABSOLUTE)
    set(_or_oiio_shared FALSE)
    if(_or_oiio_dir STREQUAL _or_default_dir)
        set(_or_oiio_shared TRUE)
    endif()
    if(DEFINED ENV{VCPKG_INSTALLED_DIR} AND NOT "$ENV{VCPKG_INSTALLED_DIR}" STREQUAL "")
        get_filename_component(_or_env_dir "$ENV{VCPKG_INSTALLED_DIR}" ABSOLUTE)
        if(_or_oiio_dir STREQUAL _or_env_dir)
            set(_or_oiio_shared TRUE)
        endif()
    endif()
    if(_or_oiio_shared)
        message(FATAL_ERROR "OPENRENDER_ENABLE_OIIO=ON must not use the shared vcpkg install tree "
            "(${_or_oiio_dir}): manifest mode would uninstall packages the OIIO-off builds need, and write this "
            "branch's manifest into a tree other worktrees use. Leave -DVCPKG_INSTALLED_DIR unset (the OIIO-on "
            "configure derives \"<shared>-oiio\") or give it a directory of its own.")
    endif()
    unset(_or_oiio_dir)
    unset(_or_default_dir)
    unset(_or_env_dir)
    unset(_or_oiio_shared)
endif()

# 3.19 is what the LLVM JIT path targets, and what a future OpenShadingLanguage
# integration requires of its own accord (OSL: CMake >= 3.19, LLVM >= 14).
#
# This was briefly tiered -- 3.16 when the JIT was switched off -- to let Ubuntu
# 20.04 build an interpreter-only renderer with its stock cmake 3.16.3. That tier
# is gone: 20.04 also ships GCC 9.4, which has no <source_location> and only
# partial C++20, so it could never compile this tree no matter what CMake
# allowed. The supported baseline is Ubuntu 24.04 (cmake 3.28, GCC 13, LLVM 18),
# which clears this floor with room to spare.
cmake_minimum_required(VERSION 3.19)

project(openRender
    VERSION 1.4.0
    DESCRIPTION "Open-source RenderMan-compliant renderer"
    LANGUAGES C CXX
)

# Set C++ standard (C++20 required per constitution)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set C standard (C17 for C files)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(OPENRENDER_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(OPENRENDER_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(OPENRENDER_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(OPENRENDER_VERSION ${PROJECT_VERSION})

# SemVer pre-release marker and build metadata (GitHub #360).
# The tracked pre-release is the moving "dev.N" below: bump N in the pull request that the Blender add-on must pin
# (DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md, "Version marker"); the release commit of 1.0.0 sets it to empty. Precedence:
# -DOPENRENDER_VERSION_PRERELEASE=<x> on the command line (an empty one means no marker), then a defined environment
# variable of the same name (also empty, which a vX.Y.Z release needs), then the tracked default. The value is
# resolved on every configure and never stored by this file, so a stale cache cannot hold an old marker; the build never asks git.
# Only the string forms carry the marker; the numeric ones (rendererinfo, file headers, network protocol, SOVERSION) and
# openRenderConfigVersion.cmake (a CMake package version holds no pre-release) stay MAJOR.MINOR.PATCH.
<<<<<<< HEAD
set(OPENRENDER_VERSION_PRERELEASE_DEFAULT "dev.3.17")
=======
set(OPENRENDER_VERSION_PRERELEASE_DEFAULT "dev.3.16")
>>>>>>> origin/master
if(DEFINED CACHE{OPENRENDER_VERSION_PRERELEASE})
    # given with -D: the cache value is the one read below
elseif(DEFINED ENV{OPENRENDER_VERSION_PRERELEASE})
    set(OPENRENDER_VERSION_PRERELEASE "$ENV{OPENRENDER_VERSION_PRERELEASE}")
else()
    set(OPENRENDER_VERSION_PRERELEASE "${OPENRENDER_VERSION_PRERELEASE_DEFAULT}")
endif()
set(OPENRENDER_VERSION_BUILD_METADATA "" CACHE STRING "Build metadata for openRender (e.g. build.20260210)")

if(NOT OPENRENDER_VERSION_BUILD_METADATA AND DEFINED ENV{OPENRENDER_VERSION_BUILD_METADATA})
    set(OPENRENDER_VERSION_BUILD_METADATA "$ENV{OPENRENDER_VERSION_BUILD_METADATA}")
endif()

set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/CMake")


# Use standard CMAKE_INSTALL_PREFIX and GNUInstallDirs.
# Default CMAKE_INSTALL_LIBDIR to 'lib' so installs are consistent across
# platforms — GNUInstallDirs would otherwise pick 'lib64' on Fedora/RHEL
# multilib systems. Users who need lib64 can pass -DCMAKE_INSTALL_LIBDIR=lib64.
if(NOT DEFINED CMAKE_INSTALL_LIBDIR)
    set(CMAKE_INSTALL_LIBDIR "lib" CACHE PATH "Object code libraries installation directory")
endif()
include(GNUInstallDirs)

# ###########################################################################
# ########## Options
# ###########################################################################
# Purely a JIT on/off switch: turning it off skips LLVM detection entirely and
# builds the bytecode interpreter alone. It no longer affects the CMake floor.
option(OPENRENDER_ENABLE_JIT "Build the LLVM JIT (.slo) shader path (needs LLVM >= OPENRENDER_LLVM_MIN_VERSION)" ON)
option(INSTALL_SELFCONTAINED "Build for a selfcontained setup (overrides custom directory settings)" ON)
# The .deb and .rpm packages depend on the distribution's LLVM, so they link its shared library. Every other build links
# the component archives, which puts LLVM inside openRender's own libraries.
option(OPENRENDER_LLVM_SHARED "Link LLVM's shared library (libLLVM) instead of its component archives" OFF)
function(openrender_llvm_libs out)
    if(OPENRENDER_LLVM_SHARED)
        if(NOT TARGET LLVM)
            message(FATAL_ERROR "OPENRENDER_LLVM_SHARED=ON, but this LLVM has no shared library")
        endif()
        set(_libs LLVM)
    else()
        llvm_map_components_to_libnames(_libs ${ARGN})
        list(REMOVE_DUPLICATES _libs)
    endif()
    set(${out} ${_libs} PARENT_SCOPE)
endfunction()

# Opt-in ThreadSanitizer build (spec 037, SC-006; used in a separate tree such as build-tsan, with only
# `ctest -L plugin_abi`). Off by default, so no everyday configure changes. When ON it instruments every
# C and C++ target and forces the JIT off, which keeps LLVM out of the instrumented build.
option(OPENRENDER_TSAN "Build with ThreadSanitizer (opt-in; forces OPENRENDER_ENABLE_JIT=OFF, leaves out the macOS viewer)" OFF)
if(OPENRENDER_TSAN)
    set(OPENRENDER_ENABLE_JIT OFF CACHE BOOL "Build the LLVM JIT (.slo) shader path (needs LLVM >= OPENRENDER_LLVM_MIN_VERSION)" FORCE)
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
    message(STATUS "ThreadSanitizer build: -fsanitize=thread, JIT forced off")
endif()
# Plain char is unsigned on ARM Linux. The code expects it signed, as on x86 and on every Mac: the shader preprocessor
# tests char values against EOF, for one.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    add_compile_options(-fsigned-char)
endif()
# Remove obsolete staging options - we now use system package managers

# SOVERSION defaults to the current major version.
# All 1.x.y releases share SOVERSION=1 (ABI-compatible series).
# Set to an older major to keep compatibility with a previously deployed ABI.
set(OPENRENDER_COMPAT_SOVERSION "${PROJECT_VERSION_MAJOR}" CACHE STRING
    "SOVERSION for libri/librslo — defaults to current major; override to stay compatible with an older ABI")

# flex and bison are REQUIRED, not optional. The tree deliberately ships no
# pre-generated parser sources -- every lexer and parser is produced at build
# time -- so there is nothing to fall back to. A USE_FLEX_BISON=OFF option used
# to exist and promised exactly that fallback, but the generated sources it
# named (src/ri/{rib,dso,ifexpr,variable}.cpp, src/libshader/{runtime,shading}/
# rslo.cpp) are not in the repository; it could only ever fail. Removed.
include(CMake/openRenderUseFlex.cmake)
include(CMake/openRenderUseBison.cmake)

# Fail here, with a message that says what to install. Without this the modules
# above simply never define the flex_file()/bison_file() macros, and the first
# use in a subdirectory dies with "Unknown CMake command", which says nothing
# about the real problem.
if(NOT FLEX_EXECUTABLE OR NOT BISON_EXECUTABLE)
    set(_missing_tools "")
    if(NOT FLEX_EXECUTABLE)
        list(APPEND _missing_tools "flex")
    endif()
    if(NOT BISON_EXECUTABLE)
        list(APPEND _missing_tools "bison")
    endif()
    string(REPLACE ";" " and " _missing_tools "${_missing_tools}")
    message(FATAL_ERROR
        "Required build tool(s) not found: ${_missing_tools}.\n"
        "openRender generates its RIB and shading-language parsers at build time "
        "and ships no pre-generated sources, so these are mandatory.\n"
        "  Debian/Ubuntu : sudo apt-get install flex bison\n"
        "  Fedora/RHEL   : sudo dnf install flex bison\n"
        "  macOS         : brew install bison   (the system flex is new enough; "
        "the system bison is 2.3 and is NOT)")
endif()


# ###########################################################################
# ########## Compiler Configuration
# ###########################################################################

# Modern compiler flags
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# CMAKE_OSX_DEPLOYMENT_TARGET is set before project() at the top of this file
# -- setting it here would be too late to take effect. CMAKE_OSX_ARCHITECTURES
# is deliberately left at CMake's default (the host's native arch) -- see the
# comment at the top of this file for why forcing "arm64;x86_64" here breaks
# the build until every Homebrew dependency also ships as a universal binary.
# A universal build remains possible on demand via
# -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" on the initial `cmake -S` /
# `cmake --fresh` invocation (it must be on the command line, not a set() in
# this file, for the same pre-project()-CACHE-entry reason as above).

# Create interface library for common flags
add_library(openrender_common_flags INTERFACE)

# Enable modern C++ warnings and optimizations
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(openrender_common_flags INTERFACE
        -Wall -Wextra
        $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>
        $<$<CONFIG:Debug>:-g -O0>
        $<$<CONFIG:Release>:-O3 -DNDEBUG>
    )

    # Verify C++20 compiler support
    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS "10.0")
        message(FATAL_ERROR "C++20 requires at least GCC 10 or Clang 10 (found ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
    endif()

    # Add format security warnings
    target_compile_options(openrender_common_flags INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:-Wformat-security>
    )

    # Clang omits -Wunused-but-set-variable from -Wextra; add it explicitly so
    # both Clang and GCC enforce the same diagnostic coverage.
    target_compile_options(openrender_common_flags INTERFACE
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wunused-but-set-variable>
    )

    # Clang omits -Wimplicit-fallthrough from -Wextra; add it explicitly so
    # all targets (not just oshader) catch unannotated switch fall-throughs on macOS.
    target_compile_options(openrender_common_flags INTERFACE
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wimplicit-fallthrough>
    )

    # Clang's equivalent of GCC's -Wsequence-point; catches undefined behavior
    # from reading and modifying a variable in the same unsequenced expression.
    target_compile_options(openrender_common_flags INTERFACE
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wunsequenced>
    )

    # The full warning set above is verified clean as of 2026-09-19 (a from-scratch
    # `rm -rf build openrender && cmake -B build ... && cmake --build build`, zero
    # -W-flagged diagnostics -- the only remaining build-time warnings are linker
    # noise from third-party binaries: Homebrew's LLVM/imaging libraries built
    # against a newer macOS SDK than this project targets, and a documented
    # PackageDescription.MacOSVersion granularity gap in orender-wire-macos's
    # Package.swift, neither fixable from this project's own source or CMake
    # config). -Werror locks that state in: any new warning is now a build
    # failure instead of silently accumulating again.
    target_compile_options(openrender_common_flags INTERFACE -Werror)
endif()

# ###########################################################################
# ########## Making config.h for various platform
# ###########################################################################
include(CheckIncludeFiles)
include(CheckFunctionExists)
include(CheckLibraryExists)

set(CMAKE_REQUIRED_INCLUDES math.h)
set(CMAKE_REQUIRED_LIBRARIES m)

# check some include files
check_include_files(malloc.h 						HAVE_MALLOC_H)
check_include_files(stdint.h 						HAVE_STDINT_H)
check_include_files("sys/param.h;sys/mount.h" 		HAVE_SYS_MOUNT_H)
check_include_files(sys/time.h 						HAVE_SYS_TIME_H)

# check libs
check_library_exists(dl			dlopen			"" 	HAVE_DL)
check_library_exists(m			sin				"" 	HAVE_M)
check_library_exists(pthread 	pthread_create 	"" 	HAVE_PTHREAD)

# check functions
check_function_exists(random 						HAVE_RANDOM)
check_function_exists(gettimeofday 					HAVE_GETTIMEOFDAY)
check_function_exists(sqrtf 						HAVE_SQRTF)
check_function_exists(cosf							HAVE_COSF)
check_function_exists(sinf							HAVE_SINF)
check_function_exists(tanf							HAVE_TANF)
check_function_exists(atan2f						HAVE_ATAN2F)
check_function_exists(powf							HAVE_POWF)
check_function_exists(logf							HAVE_LOGF)
check_function_exists(fmodf							HAVE_FMODF)

# Compute SemVer suffixes for the string form
set(SEMVER_PRERELEASE_SUFFIX "")
if(OPENRENDER_VERSION_PRERELEASE)
    set(SEMVER_PRERELEASE_SUFFIX "-${OPENRENDER_VERSION_PRERELEASE}")
endif()

set(SEMVER_BUILD_SUFFIX "")
if(OPENRENDER_VERSION_BUILD_METADATA)
    set(SEMVER_BUILD_SUFFIX "+${OPENRENDER_VERSION_BUILD_METADATA}")
endif()

string(TOLOWER "${CMAKE_PROJECT_NAME}" OPENRENDER_PACKAGE_NAME)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/common/version_config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/version_config.h @ONLY)

# Make generated and project headers available to all targets
include_directories(${CMAKE_CURRENT_BINARY_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src/include)

# The public headers: one source of truth for what is installed (spec 037, FR-048), and a build-tree
# directory that holds the convention headers flat, the way the installed layout does, so the family
# headers' `#include "orplugin.h"` resolves in the tree as it does for a plug-in author.
include(${CMAKE_CURRENT_SOURCE_DIR}/CMake/openRenderPublicHeaders.cmake)
target_include_directories(openrender_common_flags INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/include
)
target_compile_definitions(openrender_common_flags INTERFACE HAVE_CONFIG_H)

# ###########################################################################
# ########## Dependencies
# ###########################################################################

# Find required packages using modern CMake
find_package(PkgConfig REQUIRED)

# TIFF library
find_package(TIFF REQUIRED)
message(STATUS "Found TIFF: ${TIFF_VERSION}")

# PNG library
find_package(PNG REQUIRED)
message(STATUS "Found PNG: ${PNG_VERSION}")

# ZLIB (may be keg-only on macOS)
find_package(ZLIB REQUIRED)
message(STATUS "Found ZLIB: ${ZLIB_VERSION}")
# config.h: the RIB reader and writer take gzip through zlib (rib.y, rib.l, ribOut)
set(HAVE_ZLIB 1)

# Define openrendertiff_libs for use in subdirectories
set(openrendertiff_libs TIFF::TIFF PNG::PNG)

# Threads
# Prefer -pthread compiler/link flag over -lpthread to avoid duplicate library warnings.
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# On Linux, all code must be position-independent so static libs can be linked
# into shared modules (.dsply/.dso/.so). On x86-64 this has no measurable runtime cost.
if(UNIX AND NOT APPLE)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

# Math library (Unix systems)
if(UNIX AND NOT APPLE)
    find_library(MATH_LIBRARY m REQUIRED)
endif()

# Dynamic loading library
if(UNIX)
    find_library(DL_LIBRARY dl REQUIRED)
endif()

# ###########################################################################
# ########## OpenEXR (optional) — supports both 2.x and 3.x packaging
# ###########################################################################
# The 2.x -> 3.x transition changed how the library is *packaged*, not its API.
# src/display/openexr/openexr.cpp compiles unmodified against both: it uses only the
# `Imf` and `Imath` namespace aliases and unqualified `half`, all of which
# exist in either major version. Only the CMake targets differ:
#
#   OpenEXR 3.x   Imath is its own top-level project.
#                 Targets: OpenEXR::OpenEXR  +  Imath::Imath
#   OpenEXR 2.5+  Imath and Half ship inside IlmBase.
#                 Targets: OpenEXR::IlmImf   +  IlmBase::Imath, IlmBase::Half
#
# Ubuntu 22.04 ships OpenEXR 2.5.7, so the 2.x branch is what it takes.
#
# Discrimination is by exported TARGET rather than by version string: the
# version variable's presence and spelling vary between the two config
# packages, whereas the target names are exactly what we need to link anyway.
#
# Note the absence of REQUIRED anywhere below. This dependency is optional, and
# a REQUIRED find inside it turns "EXR driver unavailable" into a hard configure
# failure — which is precisely what `find_package(Imath REQUIRED CONFIG)` used
# to do on any 2.x system: OpenEXR itself was found, Imath then aborted the
# whole configure, long before LLVM or anything else was probed.
#
# OpenEXR 2.3 (Ubuntu 20.04) predates config-package support and exports no
# targets at all, so it lands in the final else() and the driver is skipped —
# the documented best-effort degradation on that platform.
find_package(OpenEXR QUIET CONFIG)

set(HAVE_OPENEXR OFF)
set(OPENRENDER_OPENEXR_LIBS "")

if(NOT OpenEXR_FOUND)
    message(STATUS "OpenEXR not found -- EXR display driver will not be built")
elseif(TARGET OpenEXR::OpenEXR)
    # ---- OpenEXR 3.x ----
    find_package(Imath QUIET CONFIG)
    if(TARGET Imath::Imath)
        set(HAVE_OPENEXR ON)
        set(OPENRENDER_OPENEXR_LIBS OpenEXR::OpenEXR Imath::Imath)
        message(STATUS "Found OpenEXR ${OpenEXR_VERSION} (3.x) with Imath ${Imath_VERSION}")
    else()
        message(WARNING "Found OpenEXR ${OpenEXR_VERSION} (3.x) but no Imath package -- EXR driver disabled")
    endif()
elseif(TARGET OpenEXR::IlmImf)
    # ---- OpenEXR 2.5+ ----
    find_package(IlmBase QUIET CONFIG)
    if(TARGET IlmBase::Imath AND TARGET IlmBase::Half)
        set(HAVE_OPENEXR ON)
        set(OPENRENDER_OPENEXR_LIBS OpenEXR::IlmImf IlmBase::Imath IlmBase::Half)
        message(STATUS "Found OpenEXR ${OpenEXR_VERSION} (2.x) with IlmBase ${IlmBase_VERSION}")
    else()
        message(WARNING "Found OpenEXR ${OpenEXR_VERSION} (2.x) but no IlmBase package -- EXR driver disabled")
    endif()
else()
    message(WARNING "Found OpenEXR ${OpenEXR_VERSION} but it exports no recognised target -- EXR driver disabled")
endif()

# ########## OpenImageIO (optional, spec 048)
#
# find_package is version-less on purpose: OpenImageIO's version file is SameMajorVersion, so a requested version
# is an exact major match (the LLVM trap, gotcha 4a), and 3.2.x would be rejected by "3.0". The floor is compared
# by hand. A configure with the option ON that finds nothing usable warns and builds the legacy tree (US5-4).
set(HAVE_OIIO OFF)
if(OPENRENDER_ENABLE_OIIO)
    find_package(OpenImageIO CONFIG QUIET)
    if(OpenImageIO_FOUND AND OpenImageIO_VERSION VERSION_GREATER_EQUAL 3.0)
        set(HAVE_OIIO ON)
        message(STATUS "Found OpenImageIO ${OpenImageIO_VERSION} -- OIIO image backend enabled")
    elseif(OpenImageIO_FOUND)
        message(WARNING "OpenImageIO ${OpenImageIO_VERSION} is older than 3.0 -- building without the OIIO backend")
    else()
        message(WARNING "OpenImageIO not found -- building without the OIIO backend (set OpenImageIO_ROOT)")
    endif()
endif()

# ###########################################################################
# ########## LLVM (optional — required only for JIT shader compilation)
# ###########################################################################
# Hint for Homebrew LLVM on macOS (llvm-config may not be in PATH)
#
# `NOT LLVM_DIR` rather than `NOT DEFINED LLVM_DIR`: when find_package fails,
# CMake caches LLVM_DIR as "LLVM_DIR-NOTFOUND", which *is* defined. Under the
# DEFINED test this hint would then never run again, so a build tree that failed
# to find LLVM once could never recover — it would silently stay JIT-less across
# every later reconfigure, which is exactly the failure mode the version gate
# below exists to make visible. Observed for real: a Homebrew `llvm` upgrade
# deleted the Cellar path a working cache pointed at, and the tree went quietly
# interpreter-only. A value ending in -NOTFOUND is false in an if(), so the
# plain test covers both "never set" and "previously failed".
#
# Skipped entirely when vcpkg's toolchain is active (VCPKG_TOOLCHAIN, set by
# vcpkg.cmake): vcpkg now vendors LLVM too (see vcpkg.json), and relies on
# find_package(LLVM CONFIG QUIET) below discovering it naturally via
# CMAKE_PREFIX_PATH -- this Homebrew hint predates that and, left
# unconditional, forces LLVM_DIR to Homebrew's llvm-config (when present on
# PATH/HINTS) before find_package ever gets a chance to see vcpkg's LLVM,
# silently defeating the vcpkg-vendored JIT toolchain entirely.
if(OPENRENDER_ENABLE_JIT AND APPLE AND NOT VCPKG_TOOLCHAIN AND NOT LLVM_DIR)
    find_program(_LLVM_CONFIG NAMES llvm-config
        HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
    if(_LLVM_CONFIG)
        execute_process(COMMAND ${_LLVM_CONFIG} --cmakedir
            OUTPUT_VARIABLE _LLVM_CMAKE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(_LLVM_CMAKE_DIR AND NOT LLVM_DIR)
            set(LLVM_DIR "${_LLVM_CMAKE_DIR}" CACHE PATH "LLVM cmake dir (auto-detected)" FORCE)
        endif()
    elseif(EXISTS "/opt/homebrew/opt/llvm/lib/cmake/llvm/LLVMConfig.cmake" AND NOT LLVM_DIR)
        set(LLVM_DIR "/opt/homebrew/opt/llvm/lib/cmake/llvm" CACHE PATH "LLVM cmake dir (Homebrew fallback)" FORCE)
    endif()
endif()
# Minimum LLVM for the JIT (.slo) shader path.  15 is where both of the
# version-sensitive LLVM APIs this tree uses became available:
#
#   * LLJIT::lookup() returning ExecutorAddr, used as symOrErr->getValue() in
#     src/libshader/shading/llvmJit.cpp.  LLVM 14 and earlier returned a
#     JITEvaluatedSymbol, which spells the same thing getAddress().
#   * PointerType::getUnqual(LLVMContext&) for opaque-pointer IR emission, used
#     throughout src/libshader/compiler/llvmEmitter.cpp.
#
# Ubuntu 22.04 LTS ships llvm-15, so this floor is satisfiable from that
# release's default archive.  It is also below OpenShadingLanguage's own floor
# of LLVM 14, so a future OSL integration cannot be blocked by this number --
# but note that OSL embeds its own LLVM JIT, and loading two different LLVM
# majors into one process is its own (much tighter) constraint.
set(OPENRENDER_LLVM_MIN_VERSION "15" CACHE STRING
    "Minimum LLVM major version for the JIT (.slo) shader path")

# NOTE: this find_package call is deliberately version-less.  LLVM's own
# LLVMConfigVersion.cmake treats a requested version as an EXACT major.minor
# match rather than a minimum:
#
#     # LLVM is API-compatible only with matching major.minor versions
#     if("22.1" VERSION_EQUAL
#         "${PACKAGE_FIND_VERSION_MAJOR}.${PACKAGE_FIND_VERSION_MINOR}" ...)
#
# so find_package(LLVM 15 CONFIG) *rejects* LLVM 16 through 23, and even
# find_package(LLVM 22 CONFIG) rejects LLVM 22.1 -- CMake fills the unspecified
# minor as 0, comparing "22.1" against "22.0".  Because the call is QUIET and
# not REQUIRED, that rejection is silent: configure succeeds, the JIT is
# switched off, and every .slo code path disappears from the build.  A minimum
# simply cannot be expressed through find_package here; it has to be checked by
# hand, which is what the version comparison below does.
set(OPENRENDER_HAVE_LLVM OFF)
set(OPENRENDER_LLVM_VERSION_MAJOR 0)
set(OPENRENDER_LLVM_VERSION_MINOR 0)

if(NOT OPENRENDER_ENABLE_JIT)
    # Explicitly opted out. Skip detection outright rather than finding LLVM and
    # enabling the JIT anyway -- OPENRENDER_ENABLE_JIT=OFF means "no LLVM in this
    # build", not "use it if it happens to be installed".
    message(STATUS "JIT shader path disabled by OPENRENDER_ENABLE_JIT=OFF -- shaders run interpreted")
    set(LLVM_FOUND OFF)
else()

find_package(LLVM CONFIG QUIET)

if(NOT LLVM_FOUND)
    message(STATUS "LLVM not found -- JIT shader path disabled, shaders run interpreted")
elseif(LLVM_PACKAGE_VERSION VERSION_LESS "${OPENRENDER_LLVM_MIN_VERSION}")
    # Distinct from "not found": LLVM is installed and usable, just too old.
    # Reporting both as "not found" is what made this class of misconfiguration
    # invisible in the first place.
    message(WARNING
        "Found LLVM ${LLVM_PACKAGE_VERSION}, but the JIT (.slo) shader path requires "
        ">= ${OPENRENDER_LLVM_MIN_VERSION} -- JIT disabled, shaders run interpreted")
    set(LLVM_FOUND OFF)
    # Keep the real version in the config.h macros rather than zeroing them.
    # OPENRENDER_HAVE_LLVM already says the JIT is off; these two are the only
    # record of *which* LLVM was rejected, which is what makes this state
    # debuggable from a build tree alone.
    set(OPENRENDER_LLVM_VERSION_MAJOR ${LLVM_VERSION_MAJOR})
    set(OPENRENDER_LLVM_VERSION_MINOR ${LLVM_VERSION_MINOR})
else()
    message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} -- JIT shader path enabled")
    set(OPENRENDER_HAVE_LLVM ON)
    set(OPENRENDER_LLVM_VERSION_MAJOR ${LLVM_VERSION_MAJOR})
    set(OPENRENDER_LLVM_VERSION_MINOR ${LLVM_VERSION_MINOR})
    # A source that instantiates LLVM's polymorphic classes (llvm::Error's ErrorInfo<ErrorList>) must be compiled with the
    # RTTI setting LLVM itself was built with. vcpkg's LLVM has RTTI OFF and so exports no `typeinfo for llvm::ErrorInfoBase`;
    # at -O0 the instantiation is kept and the link of libRSLRuntime and libRSLInfo fails (GitHub #299; -O3 drops it, which is
    # why Release linked). Applied per source to the two files that handle llvm::Error (src/libshader/shading/CMakeLists.txt),
    # never globally: shading.cpp and closures use typeid/dynamic_cast. An LLVM built with RTTI (Ubuntu's) adds nothing.
    set(OPENRENDER_LLVM_NO_RTTI_FLAG "")
    if(DEFINED LLVM_ENABLE_RTTI AND NOT LLVM_ENABLE_RTTI AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        set(OPENRENDER_LLVM_NO_RTTI_FLAG "-fno-rtti")
    endif()
endif()

endif() # OPENRENDER_ENABLE_JIT

# ###########################################################################
# ########## Installation Configuration
# ###########################################################################

# Set installation directories using modern CMake approach
if(INSTALL_SELFCONTAINED)
	# Self-contained installation (all files under CMAKE_INSTALL_PREFIX)
	set(OPENRENDER_HOMEDIR "${CMAKE_INSTALL_PREFIX}")
	set(OPENRENDER_DOCDIR ${CMAKE_INSTALL_DOCDIR})
	set(OPENRENDER_SHADERDIR "shaders")
	set(OPENRENDER_RIBDIR "ribs")
	set(OPENRENDER_TEXTUREDIR "textures")
	set(OPENRENDER_GEOMETRYDIR "geometry")
	set(OPENRENDER_PROCEDURALDIR "procedurals")
	set(OPENRENDER_DISPLAYSDIR "displays")
	set(OPENRENDER_MODULESDIR "modules")
	set(OPENRENDER_PYTHONDIR "python"
	    CACHE PATH "Install destination for prman.py Python binding")
	set(OPENRENDER_LUADIR "lua"
	    CACHE PATH "Install destination for prman.lua Lua binding")
else()
	# System installation (follows FHS)
	set(OPENRENDER_HOMEDIR "${CMAKE_INSTALL_DATAROOTDIR}/openRender")
	set(OPENRENDER_DOCDIR ${CMAKE_INSTALL_DOCDIR}/openRender)
	set(OPENRENDER_SHADERDIR ${CMAKE_INSTALL_DATAROOTDIR}/openRender/shaders)
	set(OPENRENDER_RIBDIR ${CMAKE_INSTALL_DATAROOTDIR}/openRender/ribs)
	set(OPENRENDER_TEXTUREDIR ${CMAKE_INSTALL_DATAROOTDIR}/openRender/textures)
	set(OPENRENDER_GEOMETRYDIR ${CMAKE_INSTALL_DATAROOTDIR}/openRender/geometry)
	set(OPENRENDER_PROCEDURALDIR ${CMAKE_INSTALL_LIBDIR}/openRender/procedurals)
	set(OPENRENDER_DISPLAYSDIR ${CMAKE_INSTALL_LIBDIR}/openRender/displays)
	set(OPENRENDER_MODULESDIR ${CMAKE_INSTALL_LIBDIR}/openRender/modules)
	set(OPENRENDER_PYTHONDIR "${CMAKE_INSTALL_DATAROOTDIR}/openRender/python"
	    CACHE PATH "Install destination for prman.py Python binding")
	set(OPENRENDER_LUADIR "${CMAKE_INSTALL_DATAROOTDIR}/openRender/lua"
	    CACHE PATH "Install destination for prman.lua Lua binding")
endif()


# Configure headers generated by CMake — must come AFTER install-dir variables are set above
# so that @OPENRENDER_DISPLAYSDIR@ etc. are correctly substituted in config.h.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config-cmake.h.in ${CMAKE_CURRENT_BINARY_DIR}/config.h)

# RPATH: for self-contained installs, executables in bin/ must find shared libs in lib/.
# CMAKE_INSTALL_RPATH propagates automatically to every installed executable target.
if(INSTALL_SELFCONTAINED)
    if(APPLE)
        set(CMAKE_INSTALL_RPATH "@loader_path/../lib")
    else()
        set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")
    endif()
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH FALSE)
endif()

# Install .orenderrc into ORENDERHOME so runtime finds default renderer configuration
set(ORENDERRC_SRC "${CMAKE_SOURCE_DIR}/.orenderrc")
if(NOT EXISTS "${ORENDERRC_SRC}")
	set(ORENDERRC_SRC "${CMAKE_SOURCE_DIR}/src/.orenderrc")
endif()
if(EXISTS "${ORENDERRC_SRC}")
	install(FILES "${ORENDERRC_SRC}" DESTINATION "${OPENRENDER_HOMEDIR}" RENAME ".orenderrc")
else()
	message(WARNING "No .orenderrc found at project root or src/; install will not deploy default renderer config")
endif()

# Install documentation
set(doc_files AUTHORS.md ChangeLog.md COPYING.md DEVNOTES.md INSTALL.md LICENSE.md NEWS.md README.md)
install(FILES ${doc_files} DESTINATION ${OPENRENDER_DOCDIR})

# Install man pages
file(GLOB man_files man/*.1)
install(FILES ${man_files} DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)

# Install shader sources and includes. The compiled .rslo/.slo objects are
# built by shaders/CMakeLists.txt and installed from there.
#
# MESSAGE_NEVER + one summary line per group: the default per-file
# "-- Installing:" output was ~90 lines for these two groups alone. Every file
# is still recorded in install_manifest.txt. (install(FILES) has no
# MESSAGE_NEVER, hence DIRECTORY mode; it recurses, so includes/ is excluded
# from the .sl pass and installed by its own rule.)
file(GLOB shader_sl_files shaders/*.sl)
list(LENGTH shader_sl_files _n_shader_sl)
file(GLOB shader_slh_files shaders/includes/*)
list(LENGTH shader_slh_files _n_shader_slh)
install(DIRECTORY shaders/ DESTINATION ${OPENRENDER_SHADERDIR} MESSAGE_NEVER
        FILES_MATCHING PATTERN "*.sl"
        PATTERN "includes" EXCLUDE)
install(CODE "message(STATUS \"Installing: ${_n_shader_sl} shader sources (.sl) -> \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${OPENRENDER_SHADERDIR}\")")
install(DIRECTORY shaders/includes/ DESTINATION ${OPENRENDER_SHADERDIR}/includes MESSAGE_NEVER)
install(CODE "message(STATUS \"Installing: ${_n_shader_slh} shader headers (includes/) -> \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${OPENRENDER_SHADERDIR}/includes\")")

# Install geometry files
file(GLOB geometry_rib_files geometry/*.rib)
install(FILES ${geometry_rib_files} DESTINATION ${OPENRENDER_GEOMETRYDIR})


# ###########################################################################
# ########## Testing
# ###########################################################################

# Enable testing support
enable_testing()

# The shaders the tests and checks load (GitHub #290). shaders/ holds only the shipped shader library; the probes and
# fixtures written for tests live in tests/shaders/probes/ and are compiled by tests/shaders/probes/CMakeLists.txt into
# OPENRENDER_PROBE_SHADER_DIR, built with the tree and never installed. A test that renders with the shipped shaders
# sets SHADERS=${OPENRENDER_TEST_SHADERPATH}: the shipped build directory first, then the probes.
set(OPENRENDER_PROBE_SHADER_SOURCE_DIR ${CMAKE_SOURCE_DIR}/tests/shaders/probes)
set(OPENRENDER_PROBE_SHADER_DIR ${CMAKE_BINARY_DIR}/tests/shaders/probes)
set(OPENRENDER_TEST_SHADERPATH "${CMAKE_BINARY_DIR}/shaders:${OPENRENDER_PROBE_SHADER_DIR}")

# Add test subdirectory
add_subdirectory(tests)

# ###########################################################################
# ########## Find rules/targets in subdirs
# ###########################################################################
add_subdirectory(src)

# After src/: the shader compile rules need the oshader target to exist.
add_subdirectory(shaders)

# ###########################################################################
# ########## CMake package configuration (find_package(openRender))
# ###########################################################################
# Two export sets, so an install that only ships the shared libraries (e.g. a
# self-contained tarball with bundled runtime deps, no TIFF/PNG dev files) still
# yields a working find_package(): openRenderTargets holds the self-contained
# shared libraries (including openRender::RIBCommon); openRenderStaticTargets
# holds the static archives plus openRender::RIBCommon_static, whose external
# deps the config resolves at find time
# (component "Static"). See CMake/openRenderConfig.cmake.in.
include(CMakePackageConfigHelpers)
set(OPENRENDER_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/openRender")

set(OPENRENDER_CONFIG_STATIC_DEP_TARGETS ${openrendertiff_libs})
if(UNIX)
    list(APPEND OPENRENDER_CONFIG_STATIC_DEP_TARGETS Threads::Threads)
endif()
if(HAVE_OIIO)
    set(OPENRENDER_CONFIG_HAVE_OIIO TRUE)
else()
    set(OPENRENDER_CONFIG_HAVE_OIIO FALSE)
endif()
if(HAVE_OPENEXR)
    set(OPENRENDER_CONFIG_HAVE_OPENEXR TRUE)
    set(OPENRENDER_CONFIG_OPENEXR_NOTE ", OpenEXR, Imath")
    list(APPEND OPENRENDER_CONFIG_STATIC_DEP_TARGETS ${OPENRENDER_OPENEXR_LIBS})
else()
    set(OPENRENDER_CONFIG_HAVE_OPENEXR FALSE)
    set(OPENRENDER_CONFIG_OPENEXR_NOTE "")
endif()

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/CMake/openRenderConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/openRenderConfig.cmake"
    INSTALL_DESTINATION "${OPENRENDER_CMAKEDIR}"
    PATH_VARS OPENRENDER_INCLUDE_INSTALL_DIR)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/openRenderConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion)
# openRenderConfigVersion.cmake reports MAJOR.MINOR.PATCH (1.0.0) for every build: a CMake package version is numeric and
# cannot hold the pre-release marker (GitHub #360); only OPENRENDER_VERSION_STRING, `orender -v` and the packages carry it.

install(EXPORT openRenderTargets
    NAMESPACE openRender::
    DESTINATION "${OPENRENDER_CMAKEDIR}"
    COMPONENT Development)
install(EXPORT openRenderStaticTargets
    NAMESPACE openRender::
    DESTINATION "${OPENRENDER_CMAKEDIR}"
    COMPONENT Development)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/openRenderConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/openRenderConfigVersion.cmake"
    DESTINATION "${OPENRENDER_CMAKEDIR}"
    COMPONENT Development)

# ###########################################################################
# ########## Self-contained dependency bundling
# ###########################################################################
# For INSTALL_SELFCONTAINED builds, copy any non-OS shared libraries (e.g.
# libtiff, libpng, OpenEXR from Homebrew) into PREFIX/lib/ at install time,
# then rewrite their embedded IDs and cross-references on macOS so the entire
# install directory is fully relocatable.
#
# Runs after all library and executable install steps (add_subdirectory(src) above).
# Scans installed files at their final PREFIX locations.
if(INSTALL_SELFCONTAINED)
    # CMAKE_SHARED_LIBRARY_SUFFIX is not available inside install(CODE), so bake it in.
    set(_sc_shared_suffix "${CMAKE_SHARED_LIBRARY_SUFFIX}")

    install(CODE "
        cmake_policy(SET CMP0087 NEW)
        set(_prefix  \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\")
        set(_bindir  \"${CMAKE_INSTALL_BINDIR}\")
        set(_libdir  \"${CMAKE_INSTALL_LIBDIR}\")
        set(_binpath \"\${_prefix}/\${_bindir}\")
        set(_libpath \"\${_prefix}/\${_libdir}\")

        # Collect installed executables that exist (some may be optional).
        set(_scan_exes)
        foreach(_exe orender oshader otexmake sloinfo)
            if(EXISTS \"\${_binpath}/\${_exe}\")
                list(APPEND _scan_exes \"\${_binpath}/\${_exe}\")
            endif()
        endforeach()

        # Collect installed shared libraries (the real libRIB* files, not the
        # libri/libribVector/libribOut compatibility aliases).
        set(_scan_libs)
        foreach(_lib libRIBRender libRIBVector libRIBOut)
            set(_full \"\${_libpath}/\${_lib}${_sc_shared_suffix}\")
            if(EXISTS \"\${_full}\")
                list(APPEND _scan_libs \"\${_full}\")
            endif()
        endforeach()

        # if/else rather than an early return(): return() inside install code
        # ends the entire cmake_install.cmake, silently skipping every later
        # install rule and install_manifest.txt.
        if(NOT _scan_exes AND NOT _scan_libs)
            message(WARNING \"Bundling: no installed executables or libraries found in \${_prefix}\")
        else()
            # Resolve non-OS dynamic dependencies.
            file(GET_RUNTIME_DEPENDENCIES
                EXECUTABLES \${_scan_exes}
                LIBRARIES   \${_scan_libs}
                RESOLVED_DEPENDENCIES_VAR   _resolved
                UNRESOLVED_DEPENDENCIES_VAR _unresolved
                PRE_EXCLUDE_REGEXES
                    \"^/usr/lib\" \"^/lib\" \"^/System\" \"^/usr/libexec\"
                    \"libSystem\" \"libobjc\" \"libc\\\\+\" \"libstdc\" \"libgcc_s\"
                    \"libc\\\\.\" \"libm\\\\.\" \"libpthread\" \"libdl\\\\.\"
                    \"ld-linux\" \"librt\\\\.\" \"libz\\\\.\"
                POST_EXCLUDE_REGEXES
                    \"^/usr/lib\" \"^/lib\" \"^/System\"
            )

            foreach(_dep \${_resolved})
                string(FIND \"\${_dep}\" \"\${_prefix}\" _in_prefix)
                if(_in_prefix EQUAL -1)
                    message(STATUS \"Bundling: \${_dep}\")
                    file(INSTALL DESTINATION \"\${_libpath}\"
                         TYPE SHARED_LIBRARY FOLLOW_SYMLINK_CHAIN FILES \"\${_dep}\")
                endif()
            endforeach()

            if(_unresolved)
                message(WARNING \"Unresolved runtime deps (manual bundling may be needed): \${_unresolved}\")
            endif()

            if(APPLE)
                # Fix up all installed dylibs on macOS:
                #   * Bundled external libs: rewrite their embedded ID to @rpath/<name>.
                #     Only real files get -id; symlinks point to the same inode so we
                #     skip them to avoid overwriting the SONAME with the unversioned name.
                #   * All dylibs: replace every absolute Homebrew reference with @rpath/<name>.
                #   * Executables: skip install_name_tool to preserve code signatures.
                #     Executables only reference libRIBRender/libRIBVector (our own libs,
                #     already @rpath) thanks to PRIVATE linkage of external deps in
                #     src/ri/CMakeLists.txt.
                #   * After modifying any binary, re-sign ad-hoc (required on Apple Silicon
                #     when load commands change).

                set(_modified_bins)

                # 1. Rewrite IDs of bundled external libs (real files only, not symlinks)
                foreach(_dep \${_resolved})
                    get_filename_component(_dep_name \"\${_dep}\" NAME)
                    set(_dest \"\${_libpath}/\${_dep_name}\")
                    if(EXISTS \"\${_dest}\")
                        execute_process(
                            COMMAND bash -c \"test -L '\${_dest}'\"
                            RESULT_VARIABLE _is_symlink)
                        if(NOT _is_symlink EQUAL 0)
                            execute_process(
                                COMMAND install_name_tool -id \"@rpath/\${_dep_name}\" \"\${_dest}\"
                                ERROR_QUIET)
                            list(APPEND _modified_bins \"\${_dest}\")
                        endif()
                    endif()
                endforeach()

                # 2. Replace Homebrew paths in all installed dylibs
                file(GLOB _installed_libs \"\${_libpath}/*.dylib\")
                foreach(_lib \${_installed_libs})
                    execute_process(
                        COMMAND bash -c \"test -L '\${_lib}'\"
                        RESULT_VARIABLE _is_symlink)
                    if(NOT _is_symlink EQUAL 0)
                        set(_changed FALSE)
                        foreach(_dep \${_resolved})
                            get_filename_component(_dep_name \"\${_dep}\" NAME)
                            execute_process(
                                COMMAND install_name_tool
                                    -change \"\${_dep}\" \"@rpath/\${_dep_name}\" \"\${_lib}\"
                                RESULT_VARIABLE _chg_result
                                ERROR_QUIET)
                            if(_chg_result EQUAL 0)
                                set(_changed TRUE)
                            endif()
                        endforeach()
                        if(_changed)
                            list(APPEND _modified_bins \"\${_lib}\")
                        endif()
                    endif()
                endforeach()

                # 3. Re-sign all modified binaries (required on Apple Silicon after
                #    any load-command modification — ad-hoc signing suffices for CLI tools)
                list(REMOVE_DUPLICATES _modified_bins)
                foreach(_bin \${_modified_bins})
                    execute_process(
                        COMMAND codesign --force --sign - \"\${_bin}\"
                        ERROR_QUIET)
                endforeach()
            endif()
        endif()
    ")
endif()

# The .deb and .rpm packages (GitHub #365). After every install rule, because include(CPack) reads them.
include("${CMAKE_SOURCE_DIR}/CMake/CPackConfig.cmake")

########################################################################
# Shaders are compiled as a BUILD step, not at install time.
########################################################################
# Two install(CODE) passes used to run oshader over the freshly installed
# .sl files, once for .rslo and once for .slo. They were removed: compiling
# during the build gives real dependency tracking (oshader changes ->
# shaders rebuild), lets `ctest -L visual` work without installing first,
# and keeps compiled objects out of the source tree. See shaders/
# CMakeLists.txt, which also installs the resulting objects.
