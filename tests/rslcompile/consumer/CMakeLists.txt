# Spec 043 (Phase 6; FR-004, FR-027, FR-028, SC-002, US3): a consumer of an INSTALLED openRender, through the package and nothing else. A standalone
# project: it does not add_subdirectory anything of the main tree and names no include directory and no link option of its own.
#
#   -DCONSUMER_MODE=shared   find_package(openRender CONFIG REQUIRED)                    -> openRender::RSLCompile
#   -DCONSUMER_MODE=static   find_package(openRender CONFIG REQUIRED COMPONENTS Static)  -> openRender::RSLCompile_static
#   -DCONSUMER_MODE=old      the Phase 1 aliases: openRender::shader_compiler (shared) and openRender::shader_compiler_static (Static)
#   -DCONSUMER_OLD_STATIC=ON with mode old: the static alias
cmake_minimum_required(VERSION 3.19)
project(or043_package_consumer C CXX)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CONSUMER_MODE)
    set(CONSUMER_MODE shared)
endif()

if(CONSUMER_MODE STREQUAL "shared")
    find_package(openRender CONFIG REQUIRED)
    set(_target openRender::RSLCompile)
elseif(CONSUMER_MODE STREQUAL "static")
    find_package(openRender CONFIG REQUIRED COMPONENTS Static)
    set(_target openRender::RSLCompile_static)
elseif(CONSUMER_MODE STREQUAL "old")
    if(CONSUMER_OLD_STATIC)
        find_package(openRender CONFIG REQUIRED COMPONENTS Static)
        set(_target openRender::shader_compiler_static)
    else()
        find_package(openRender CONFIG REQUIRED)
        set(_target openRender::shader_compiler)
    endif()
else()
    message(FATAL_ERROR "CONSUMER_MODE must be shared, static or old (got '${CONSUMER_MODE}')")
endif()
if(NOT TARGET ${_target})
    message(FATAL_ERROR "the package defines no target ${_target}")
endif()

add_executable(consume_c consume.c)
target_link_libraries(consume_c PRIVATE ${_target})
add_executable(consume_cpp consume.cpp)
target_link_libraries(consume_cpp PRIVATE ${_target})
