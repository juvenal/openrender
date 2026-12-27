# orender_core (spec 067): every source of the program except orender.cpp, as an internal static library that is not installed and links
# ribRender and openrendercommon only. The program links it, so it still links nothing else outside it, and the tests that need the real
# classes (the capability printers, later the progress limiter, the cancel handlers and the event writer) link it too.
set(orender_core_sources capabilityReport.cpp capabilityReport.h cancelSignals.cpp cancelSignals.h eventStream.cpp eventStream.h)

add_library(orender_core STATIC ${orender_core_sources})
target_link_libraries(orender_core PUBLIC ribRender openrendercommon)

set(orender_sources orender.cpp)

add_executable(orender ${orender_sources})
target_link_libraries(orender orender_core ribRender openrendercommon)
install(TARGETS orender RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
