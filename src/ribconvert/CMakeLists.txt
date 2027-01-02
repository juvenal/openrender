# ribconvert (spec 073): RIB in, RIB out, as text, binary or gzip, token by token. It links libRIBOut (the input filter and the binary encoder),
# libRIBCommon and zlib, and nothing else (RibBinary_RibconvertDeps_Link)
add_executable(ribconvert main.cpp)
target_link_libraries(ribconvert ribOut openrendercommon ZLIB::ZLIB)
install(TARGETS ribconvert RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
