# Spec 052 (Phase 11; FR-029, SC-001, SC-010, US3): a consumer of an INSTALLED openRender, through the package and nothing else. A standalone project: it does not
# add_subdirectory anything of the main tree and names no include directory and no link option of its own beyond the warnings below. It links
# openRender::RSLCompile and openRender::RSLShade only (not libRSLInfo, not the renderer).
#
# The warnings ARE the T148 check: consume.c is compiled as C17 with -pedantic-errors -Wall -Wextra -Werror against the INSTALLED RSLShade.h and RSLCompile.h, and
# consume.cpp as C++20 with -Wall -Wextra -Werror against the installed RSLShade.hpp and RSLCompile.hpp (the same options for both compilers GCC and Clang).
cmake_minimum_required(VERSION 3.19)
project(or052_package_consumer C CXX)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(openRender CONFIG REQUIRED)
foreach(_t openRender::RSLCompile openRender::RSLShade)
    if(NOT TARGET ${_t})
        message(FATAL_ERROR "the package defines no target ${_t}")
    endif()
endforeach()

add_executable(consume_c consume.c)
target_link_libraries(consume_c PRIVATE openRender::RSLCompile openRender::RSLShade)
target_compile_options(consume_c PRIVATE -pedantic-errors -Wall -Wextra -Werror)
add_executable(consume_cpp consume.cpp)
target_link_libraries(consume_cpp PRIVATE openRender::RSLCompile openRender::RSLShade)
target_compile_options(consume_cpp PRIVATE -Wall -Wextra -Werror)
