# src/oshader/CMakeLists.txt
#
# oshader — RSL compiler CLI tool
#
# All compilation logic has moved to src/libshader/compiler/.
# This target is now a thin CLI wrapper that links against the compiler library.

add_executable(oshader oshader.cpp)

target_compile_features(oshader PRIVATE c_std_17 cxx_std_20)

target_compile_options(oshader PRIVATE
    -Wall -Wextra -Wimplicit-fallthrough -Wmissing-declarations
    -Wnull-dereference -Wshadow
    $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic -Wsuggest-override>
)

# oshader is a front end over the library's public interface (spec 043, FR-024, US6): RSLCompile.h (found through libRSLCompile's usage
# requirements) and common/ and logging.h of the infrastructure; Oshader_PublicApiOnly reads its includes and this link list.
target_include_directories(oshader PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(oshader PRIVATE libRSLCompile openrendercommon)

install(TARGETS oshader RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
