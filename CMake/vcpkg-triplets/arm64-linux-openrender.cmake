# arm64-linux-openrender.cmake: vcpkg triplet for openRender's self-contained Linux build (the .tar.gz
# package), the Linux counterpart of arm64-osx-openrender.cmake.
#
# Static libraries, so zlib, libpng, libtiff, OpenEXR, LLVM and their own dependencies are linked into
# openRender's binaries and nothing of them has to be found on the target machine. vcpkg builds Linux
# static libraries position-independent, as openRender's shared libraries need. The C runtime (glibc)
# stays the system's. The .deb and .rpm packages do not use this triplet: they depend on the
# distribution's own libraries, LLVM included.

set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME Linux)

set(VCPKG_BUILD_TYPE release)
