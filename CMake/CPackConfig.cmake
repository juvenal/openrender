# CPack settings of the system packages (.deb, .rpm): a standard-prefix (INSTALL_SELFCONTAINED=OFF) Linux build.
# The self-contained archives and the macOS installer are made by scripts/ci/package.sh instead.
if(INSTALL_SELFCONTAINED OR APPLE OR NOT UNIX)
    return()
endif()

set(CPACK_PACKAGE_NAME "openrender")
set(CPACK_PACKAGE_VENDOR "openRender")
set(CPACK_PACKAGE_CONTACT "Juvenal A. Silva Jr. <24898+juvenal@users.noreply.github.com>")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/juvenal/openrender")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "RenderMan-compliant photorealistic renderer")
set(CPACK_PACKAGE_DESCRIPTION "openRender renders RenderMan RIB scenes with Reyes and ray-tracing hiders, and compiles RenderMan Shading Language shaders.")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE.md")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")
set(CPACK_STRIP_FILES ON)

# A pre-release joins with "~" (not "-"), so dpkg and rpm sort 1.0.0~dev.N before 1.0.0 (GitHub #360); the version
# string of the programs keeps the SemVer "-".
set(CPACK_PACKAGE_VERSION "${OPENRENDER_VERSION}")
if(OPENRENDER_VERSION_PRERELEASE)
    string(APPEND CPACK_PACKAGE_VERSION "~${OPENRENDER_VERSION_PRERELEASE}")
endif()
if(OPENRENDER_VERSION_BUILD_METADATA)
    string(APPEND CPACK_PACKAGE_VERSION "+${OPENRENDER_VERSION_BUILD_METADATA}")
endif()

# Two packages. "openrender" is everything installed without a component plus the Development files;
# "openrender-desktop" is the programs that need a desktop: the framebuffer window and the orender-wire viewer.
set(CPACK_COMPONENTS_ALL Unspecified Development desktop)
set(CPACK_COMPONENTS_GROUPING ONE_PER_GROUP)
set(CPACK_COMPONENT_UNSPECIFIED_GROUP base)
set(CPACK_COMPONENT_DEVELOPMENT_GROUP base)
set(CPACK_COMPONENT_DESKTOP_GROUP desktop)

# The dependencies come from the libraries the binaries link (dpkg-shlibdeps). openRender's own libraries are inside
# the base package, so dpkg-shlibdeps needs the build's copies to resolve them for the desktop programs.
set(CPACK_GENERATOR "DEB")
set(CPACK_DEB_COMPONENT_INSTALL ON)
set(CPACK_DEBIAN_PACKAGE_SECTION "graphics")
set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_GENERATE_SHLIBS ON)
set(CPACK_DEBIAN_BASE_PACKAGE_NAME "openrender")
set(CPACK_DEBIAN_DESKTOP_PACKAGE_NAME "openrender-desktop")
set(CPACK_DEBIAN_DESKTOP_DESCRIPTION "Desktop programs of openRender\n The framebuffer window of the renderer and the orender-wire scene viewer.")
set(CPACK_DEBIAN_DESKTOP_PACKAGE_DEPENDS "openrender (= ${CPACK_PACKAGE_VERSION})")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS_PRIVATE_DIRS "${CMAKE_BINARY_DIR}/src/ri" "${CMAKE_BINARY_DIR}/src/common")

set(CPACK_RPM_COMPONENT_INSTALL ON)
set(CPACK_RPM_PACKAGE_LICENSE "LGPL-2.1-only")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Graphics")
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
set(CPACK_RPM_FILE_NAME "RPM-DEFAULT")
set(CPACK_RPM_BASE_PACKAGE_NAME "openrender")
set(CPACK_RPM_DESKTOP_PACKAGE_NAME "openrender-desktop")
set(CPACK_RPM_DESKTOP_PACKAGE_REQUIRES "openrender = ${CPACK_PACKAGE_VERSION}")

include(CPack)
