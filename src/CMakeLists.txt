include_directories(.)
# ri/ headers are included by many targets via renderer.h/options.h/shader.h chains.
# After Phase C1 the shading engine headers (shader.h, shading.h, ...) moved to
# libshader/shading/ but still include ri/ files without prefix.  Adding ri/ here
# makes those transitive includes work for all targets in the project.
include_directories(ri)
# hiders/, render/, state/, parse/, geometry/, texture/ and output/ are
# domains split out of the historically flat ri/ tree (see the domain-split
# plan; renderer.h in particular is one of the widely-included headers the
# comment above already calls out). Flat alongside ri/ itself for the same
# reason: every #include "reyes.h" / #include "renderer.h" /
# #include "attributes.h" / #include "ri.h" elsewhere in the tree keeps
# resolving unqualified.
include_directories(ri/hiders)
include_directories(ri/render)
include_directories(ri/state)
include_directories(ri/parse)
include_directories(ri/geometry)
include_directories(procedures)
include_directories(shadeop)
include_directories(ri/texture)
include_directories(ri/output)
include_directories(ri/core)
include_directories(ri/dataviewer)
include_directories(libshader/shading)
# display/ holds the display-driver plugins (file/, framebuffer/, openexr/,
# rgbe/) plus dsply.h at its root. Flat alongside ri/'s own domains so
# #include "dsply.h" and the plugins' own #include "file/file_base.h" /
# #include "framebuffer/fbipc.h" keep resolving unqualified.
include_directories(display)

add_subdirectory(common)
add_subdirectory(procedures)  # dlo / implicit / DynamicLoad module loader (spec 037); objects go into ribRender
add_subdirectory(shadeop)  # shadeop module + declaration parser: libRIBShadeop (spec 037)
add_subdirectory(display)
if(HAVE_OIIO)
    add_subdirectory(imageio)  # libRIBImageIO, the Image I/O utility library (spec 048); built only with OpenImageIO
endif()
add_subdirectory(precomp)
add_subdirectory(libshader)  # RSL shader library (compiler + runtime + shading engine)
add_subdirectory(ri)
# Phase C: libRSLRuntime (formerly libshader_shading, renamed by spec 033; libshader_runtime is now libRSLInfo) is a real target;
# ribRender links against it.
# These aliases let existing consumers link 'libshader' without knowing about ribRender.
add_library(libshader        ALIAS ribRender)
add_library(libshader_static ALIAS ribRender_static)
add_subdirectory(preview)
add_subdirectory(orender)
add_subdirectory(oshader)
add_subdirectory(rslo)
add_subdirectory(sloinfo)
add_subdirectory(otexmake)
add_subdirectory(ribconvert)
add_subdirectory(python)
add_subdirectory(lua)
