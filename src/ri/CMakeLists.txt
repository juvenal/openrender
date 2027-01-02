# Spec 023 (research R1): the RI shared libraries re-export libRIBCommon on
# macOS. Binaries linked before the common layer became a shared library
# record two-level bindings such as "_RI_P from libRIBRender.1.dylib"; dyld
# then finds the symbol through the re-exported libRIBCommon. (On ELF the
# DT_NEEDED entry plus global symbol lookup gives the same result.) CMake 3.19
# has no LINK_LIBRARY:REEXPORT_LIBRARY feature, hence the raw linker option.
function(openrender_reexport_common target)
    if(APPLE)
        target_link_options(${target} PRIVATE "LINKER:-reexport_library,$<TARGET_FILE:openrendercommon>")
    endif()
endfunction()

file(GLOB ri_headers *.h hiders/*.h render/*.h state/*.h parse/*.h geometry/*.h texture/*.h output/*.h core/*.h dataviewer/*.h transport/*.h)

# for flex and bison files that depend on ri/ files
include_directories(.)
# hiders/, render/, state/, parse/, geometry/, texture/ and output/ are
# domains split out of the historically flat src/ri/ tree (see the
# domain-split plan) -- kept on the same flat include path as "." so every
# #include "reyes.h"/"renderer.h"/"attributes.h"/"ri.h" style reference
# elsewhere in the tree keeps working unqualified, exactly like "." itself
# already does. state/ (attributes, options, xform, displayChannel) and
# parse/ (RIB/DSO/ifexpr grammars, ri.cpp's Ri*() dispatch,
# CRiInterface, error reporting) are not ribRender-only the way hiders/
# render are -- both are shared foundation ribVector also needs. geometry/
# (object/curves/points/polygons/quadrics/patches/patchgrid/
# bsplinePatchgrid/surface/implicitSurface/delayed/csg family/
# subdivision family/blobby family) and
# texture/ (texture/texture3d/texmake/brickmap/pointCloud/pointHierarchy)
# are shared foundation too -- both ribRender and ribVector need most of
# this content, just not always the same methods (see the real/stub
# extractions above). output/ (ribOut) is compiled into ribRender and
# ribVector as a plain source file, and is also the core of its own minimal
# ribOut library (see the ribOut section below).
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/hiders)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/render)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/state)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/parse)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/geometry)
# procedures/ (spec 037): the Procedures domain, the dlo and implicit ABI headers and the module that loads
# them. The headers keep their installed names, so geometry/ and render/ include them unqualified.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../procedures)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/texture)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/output)
# core/ (pl, ray/map/noise, ri_config, and the Phase C1 shader/shading/shaderPl
# forwarding shims) and dataviewer/ (dataLoad/dataView/debug -- the
# orender-wire data-file inspection helpers) are two more domains split out
# of the historically flat src/ri/ tree, same flat-include treatment as the
# rest.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/core)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/dataviewer)
# Allow ri/ files to include shading engine headers from their new location.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading)
# dsply.h (the Display-driver ABI) lives in the sibling src/display/ tree
# (see src/display/CMakeLists.txt); state/options.h includes it unqualified.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../display)

set(ri_sources
	state/attributes.cpp
	state/camera.cpp
	state/frameParams.cpp
	state/frameShadingTime.cpp
	geometry/blobby.cpp
	geometry/blobbyField.cpp
	geometry/blobbyPolygonize.cpp
	geometry/blobbyRepeller.cpp
	texture/brickmap.cpp
	texture/imageInput.cpp
	texture/imageInputExr.cpp
	texture/imageInputPng.cpp
	texture/imageInputRgbe.cpp
	texture/imageInputTiff.cpp
	texture/irradianceCache.cpp
	texture/photonStore.cpp
	texture/textureSystem.cpp
	hiders/compositor.cpp
	transport/builtinIntegrators.cpp
	transport/capabilityCheck.cpp
	transport/classicIntegrator.cpp
	transport/directIntegrator.cpp
	transport/integratorRegistry.cpp
	transport/renderDispatch.cpp
	hiders/builtinHiders.cpp
	hiders/hider.cpp
	hiders/hiderFrameValue.cpp
	hiders/hiderHost.cpp
	hiders/hiderRegistry.cpp
	hiders/shadingProducer.cpp
	hiders/gridShading.cpp
	hiders/cellShading.cpp
	hiders/treeField.cpp
	hiders/treeCapture.cpp
	hiders/visibilitySamples.cpp
	hiders/areaLights.cpp
	geometry/curves.cpp
	geometry/bsplinePatchgrid.cpp
	geometry/csgTree.cpp
	geometry/csgCaps.cpp
	geometry/csgClassify.cpp
	geometry/csgDefinition.cpp
	geometry/csgSolid.cpp
	geometry/surfaceCrossings.cpp
	geometry/geometryHost.cpp
	geometry/geometryFrame.cpp
	geometry/emitterRegistry.cpp
	geometry/areaSampling.cpp
	dataviewer/brickMapView.cpp
	dataviewer/dataLoad.cpp
	dataviewer/dataView.cpp
	dataviewer/debug.cpp
	dataviewer/irradianceCacheView.cpp
	dataviewer/photonMapView.cpp
	dataviewer/pointCloudView.cpp
	geometry/delayed.cpp
	state/displayChannel.cpp
	geometry/dlobject.cpp
#	dso.cpp
	parse/error.cpp
	hiders/irradianceSampler.cpp
	hiders/occlusion.cpp
	hiders/photon.cpp
	hiders/raytracer.cpp
	hiders/reyes.cpp
	hiders/sampler.cpp
	hiders/stochastic.cpp
	hiders/trace.cpp
	hiders/zbuffer.cpp
#	ifexpr.cpp
	render/imager.cpp
	geometry/implicitSurface.cpp
	hiders/linsys.cpp
	geometry/object.cpp
	state/options.cpp
	state/variableLookup.cpp
	geometry/patches.cpp
	geometry/patchgrid.cpp
	state/channelRegistry.cpp
	state/declarations.cpp
	state/pl.cpp
	state/shaderParameterHooks.cpp
	geometry/points.cpp
	texture/pointCloud.cpp
	texture/pointHierarchy.cpp
	geometry/polygons.cpp
	texture/ptcapi.cpp
	geometry/quadrics.cpp
	render/remoteChannel.cpp
	render/renderer.cpp
	render/rendererTransport.cpp
	render/transportServicesImpl.cpp
	render/directFrameConsumer.cpp
	render/rendererFrame.cpp
	render/rendererHost.cpp
	render/rendererFilm.cpp
	render/rendererLightFrame.cpp
	render/rendererTransport.cpp
	render/rendererClipping.cpp
	render/rendererContext.cpp
	render/rendererDeclarations.cpp
	render/capabilities.cpp
	render/frameObserver.cpp
	render/displayHost.cpp
	render/displayV1Adapter.cpp
	render/rendererDisplay.cpp
	render/rendererFiles.cpp
	render/rendererProcedures.cpp
	render/rendererFileSearch.cpp
	render/rendererJobs.cpp
	render/rendererMutexes.cpp
	render/rendererNetwork.cpp
	render/rendererShadingServices.cpp
	render/rendererStatics.cpp
	render/resource.cpp
	parse/ri.cpp
#	rib.cpp
	parse/riInterface.cpp
	parse/riServices.cpp
	output/ribOut.cpp
#	sl.cpp
	geometry/subdivision.cpp
	geometry/subdivisionCreator.cpp
	geometry/subdivisionHierarchical.cpp
	geometry/subdivisionLoop.cpp
	geometry/patchLayout.cpp
	geometry/cellMap.cpp
	geometry/surface.cpp
	texture/texmake.cpp
	texture/texture.cpp
	texture/texture3d.cpp
	texture/texture3dChannels.cpp
	state/xform.cpp
)

# this is to make sure generated bison cpp's include the correct lex.xxx.cpp
include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})
include_directories(BEFORE ${CMAKE_CURRENT_SOURCE_DIR})

# define flex targets
# Inputs moved to parse/ (see the domain-split plan); outputs still land
# flat in CMAKE_CURRENT_BINARY_DIR regardless -- FLEX_FILE/BISON_FILE
# (CMake/openRenderUse{Flex,Bison}.cmake) hardcode PATH_OPT to "", so the
# generated lex.*.cpp/*_generated.cpp names and ri_sources entries below
# are unaffected by this move.
flex_file(parse/rib.l lex.rib.cpp rib)
flex_file(parse/ifexpr.l lex.if.cpp if)

# define bison targets (they depend on flex ones, via prefix - third arg)
bison_file(parse/rib.y rib_generated.cpp rib)
bison_file(parse/ifexpr.y ifexpr_generated.cpp if)

# add the generated bison cpp's
set(ri_sources ${ri_sources} rib_generated.cpp ifexpr_generated.cpp)

# Compile once with PIC so the same objects serve both the shared and static lib.
#
# Target names: ri/ri_static/ri_obj were renamed to ribRender/ribRender_static/
# ribRender_obj as part of splitting this library into domain-scoped pieces
# (ribRender = full renderer, ribVector = geometry-only extraction for
# orender-wire, ribOut = RIB text output) -- see the domain-split plan.
#
# The compiled artifact itself is renamed too, from libri to libRIBRender --
# nothing outside this repo distributes libri, so this is the cheap moment to
# do it. libri is kept as a symlinked alias (below) purely so anything not yet
# updated to the new name keeps working; new/internal consumers should link
# against RIBRender directly rather than rely on the alias.
add_library(ribRender_obj OBJECT ${ri_sources} ${ri_headers})
set_target_properties(ribRender_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(ribRender_obj PRIVATE . ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading)
# Propagate compile-time interface requirements: HAVE_CONFIG_H, warning flags,
# include dirs, and external lib headers (TIFF, PNG).
target_link_libraries(ribRender_obj PRIVATE openrendercommon ${openrendertiff_libs})

# spec 018 (multi-format texture source decoding): HAVE_OPENEXR and
# OPENRENDER_OPENEXR_LIBS (root CMakeLists.txt) previously only fed the
# openexr *display*-driver module. texture/imageInputExr.cpp is now also
# part of ri_sources (added unconditionally, guarded internally by
# #ifdef HAVE_OPENEXR so it's an empty translation unit when the macro isn't
# defined) -- but the macro itself, and the OpenEXR link dependency, are
# defined on ribRender_obj/ribRender/ribRender_static ONLY, not
# ribVector_obj/ribVector. ribVector (orender-wire's lightweight preview
# lib, deliberately "no shading, no LLVM") has no use for source-image
# decoding and should not gain an OpenEXR dependency just because it
# compiles texmake.cpp/imageInput.cpp too -- unlike TIFF/PNG/RGBE (already
# zero-cost there), OpenEXR is a real, optional external dependency this
# target should stay free of.
# geometryFrame.cpp reports (debug builds) a read with no CGeometryFrame installed; only the renderer installs one,
# so ribVector_obj, which never does, is compiled without the definition (spec 031).
target_compile_definitions(ribRender_obj PRIVATE OPENRENDER_GEOMETRY_FRAME_REPORT)
# spec 048: HAVE_OIIO is defined on ribRender_obj ONLY (the HAVE_OPENEXR pattern), never in config.h and never on
# ribVector_obj, so libRIBVector stays OIIO-free.
if(HAVE_OIIO)
    target_compile_definitions(ribRender_obj PRIVATE HAVE_OIIO)
    # the OIIO-backed CImageInput and the published header of libRIBImageIO (only ribRender_obj sees it)
    target_sources(ribRender_obj PRIVATE texture/imageInputOiio.cpp texture/imageInputOiio.h)
    target_include_directories(ribRender_obj PRIVATE ${CMAKE_SOURCE_DIR}/src/imageio)
endif()
if(HAVE_OPENEXR)
    target_compile_definitions(ribRender_obj PRIVATE HAVE_OPENEXR)
    target_link_libraries(ribRender_obj PRIVATE ${OPENRENDER_OPENEXR_LIBS})
endif()

# Shared library — external deps (TIFF, PNG, z) are PRIVATE (implementation detail
# of libri; not part of its public API, so not propagated to linking executables).
# Phase C: ri links against libRSLRuntime (formerly libshader_shading; the shading engine in its own library).
# LLVM is NOT added explicitly here; it propagates from libRSLRuntime PUBLIC link deps.
add_library(ribRender SHARED $<TARGET_OBJECTS:ribRender_obj> $<TARGET_OBJECTS:openrenderprocedures_obj>)
set_target_properties(ribRender PROPERTIES OUTPUT_NAME RIBRender EXPORT_NAME RIBRender)
# Propagate include paths to consumers: ri headers (options.h, shader.h forwarding, etc.)
# and shading engine headers (shader.h actual, shading.h actual) must be findable by
# any target that includes ri's headers transitively.
target_include_directories(ribRender PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/hiders>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/render>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/state>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/parse>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/geometry>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/texture>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/output>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/dataviewer>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../display>
)
target_link_libraries(ribRender PRIVATE libRSLRuntime ${openrendertiff_libs} openrendercommon openrendershadeop)
openrender_reexport_common(ribRender)
if(HAVE_OIIO)
    # the shared Image I/O utility library; OIIO itself is private to it
    target_link_libraries(ribRender PRIVATE openrenderimageio)
endif()
if(HAVE_OPENEXR)
    target_link_libraries(ribRender PRIVATE ${OPENRENDER_OPENEXR_LIBS})
endif()
if(WIN32)
    target_link_libraries(ribRender PRIVATE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribRender PRIVATE ZLIB::ZLIB)
endif()
set_target_properties(ribRender PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${OPENRENDER_COMPAT_SOVERSION}
)
if(APPLE)
    if(INSTALL_SELFCONTAINED)
        set_target_properties(ribRender PROPERTIES INSTALL_NAME_DIR "@rpath")
    else()
        set_target_properties(ribRender PROPERTIES INSTALL_NAME_DIR "${CMAKE_INSTALL_PREFIX}/lib")
    endif()
endif()

# Static library — same object files, library consumers inherit the link requirements
add_library(ribRender_static STATIC $<TARGET_OBJECTS:ribRender_obj> $<TARGET_OBJECTS:openrenderprocedures_obj>)
set_target_properties(ribRender_static PROPERTIES OUTPUT_NAME RIBRender EXPORT_NAME RIBRender_static)
# The SHARED common library, not the archive: libRSLRuntime (shared-only)
# binds its infrastructure to libRIBCommon, so a static program that also
# carried libRIBCommon.a would hold two copies of that state (spec 023, R1).
target_link_libraries(ribRender_static INTERFACE libRSLRuntime ${openrendertiff_libs} openrendercommon openrendershadeop)
if(HAVE_OIIO)
    # the SHARED libRIBImageIO, never a static copy (gotcha 22): OIIO lives in exactly one image
    target_link_libraries(ribRender_static INTERFACE openrenderimageio)
endif()
if(HAVE_OPENEXR)
    target_link_libraries(ribRender_static INTERFACE ${OPENRENDER_OPENEXR_LIBS})
endif()
if(WIN32)
    target_link_libraries(ribRender_static INTERFACE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribRender_static INTERFACE z)
endif()
# CRendererContext registers itself as RiBegin()'s full-render implementation with a static initializer in
# rendererContext.cpp (riHooks.h); ri.cpp may not name it. In a static archive the linker keeps an object only when
# something references it, and a program that calls only Ri*() entry points used to reach it through ri.cpp's
# references to CRenderer::initDeclarations() (removed by spec 038). Every link of this archive therefore references
# ribrender_context_anchor, defined next to the registrar, which pulls rendererContext.cpp.o in without
# -force_load or --whole-archive (the same idiom as ribpreview_load in src/preview/libribpreview). ribOut.cpp.o is
# still pulled by ri.cpp's reference to preferCompressedRibOut.
if(APPLE)
    target_link_options(ribRender_static INTERFACE "LINKER:-u,_ribrender_context_anchor")
else()
    target_link_options(ribRender_static INTERFACE "LINKER:-u,ribrender_context_anchor")
endif()

# ribVector (libRIBVector): the geometry-only extraction that orender-wire (through libribpreview) and the
# data viewer link. It is the Scene Interface (parse/, the generated grammars, state/) plus Geometry and
# the Texturing/Hiders files those need, and no renderer pipeline: no shading engine, no LLVM, no Reyes or
# raytrace hider, no display host. A file is excluded because it reaches CShadingContext/CReyes or the full
# render path; the Core files it still compiles are pinned in tests/architecture/ribvector-core-residual.txt
# (SceneInterface_RibVectorResidual), each with the Geometry or Hiders file that needs it, and that list may
# only shrink. The preview and the data viewer reach no Core file themselves (Preview_NoCoreReach).
#
# Geometry has no stand-in here (spec 031): every Geometry file ribVector compiles is the real one, compiled
# identically for both libraries, because Geometry names no hider and no Shading type (it reaches them through
# IRayContext, IDicer, IObjectSink and CGeometryHost; Geometry_RibVectorNoStubs). There is no stub file at all since
# spec 032 deleted vector/irradianceDispatchStub.cpp.
#
# The list is the same ri_sources list minus the files confirmed, via an `nm -u` sweep over ribRender_obj's built
# object files (not by reading source), to still need the renderer pipeline: the Reyes/raytrace/photon/stochastic/
# zbuffer/occlusion/irradiance/sampler/trace hiders, the CSG units (csgTree/csgDefinition/csgSolid/csgClassify/
# csgCaps.cpp), dlobject.cpp and implicitSurface.cpp -- whole classes the preview path never constructs, not
# stand-ins for something it does (CSG is structurally unsupported there: CRibGeometryContext has no
# RiSolidBegin/RiSolidEnd override; the DSO and implicit-surface primitives need the shading engine),
# imager.cpp, rendererShadingServices.cpp, and CRenderer's actual render
# pipeline (renderer.cpp, confirmed dead code here by tracing
# ribpreview_load()'s call graph: RiBeginBackEnd("preview") -> a
# CRiStandardSession and RiInit(), which never touch CRenderer; its static data, split out to rendererStatics.cpp, is
# excluded too since spec 064: the hiders' film layout, the data viewer's world matrices and the photon map's
# constructor take values, so nothing ribVector compiles names a CRenderer static). Also excludes rendererContext.cpp: CRendererContext
# is the *other* CRiInterface implementation (the one orender's real
# RiBegin() path uses), never constructed by ribpreview_load() (which uses
# CPreviewContext, in libribpreview, instead) -- but its own compiled
# method bodies (RiWorldBegin/RiWorldEnd/RiGeometryV/getShader/etc.) call
# straight into CRenderer::beginFrame()/render()/etc. and construct
# shader instances/CDLObject/CImplicit/CPhotonMap, so linking it in would silently reintroduce most
# of what everything else in this list was excluded to avoid. The irradiance cache (texture/irradianceCache.cpp) is
# passive storage with no Shading dependency, so ribVector compiles it as it is; only the sampler that fills one
# (hiders/irradianceSampler.cpp) is left out. render/rendererDeclarations.cpp is excluded too: since spec 031 it holds only
# CRenderer's declaration observer and coordinate-system lookup, which reach the shading contexts and the
# renderer's named systems, and no Geometry file needs it.
#
# The entries below were confirmed excludable by a second `nm -u` sweep
# after the above: render/rendererFiles.cpp
# (CRenderer::getShader/getPhotonMap/getCache, LLVM JIT shader loading) and
# render/rendererDisplay.cpp (CRenderer::dispatch() -> CImagerExecutor) are
# both full-pipeline-only, reached only from beginFrame()/render(), which
# ribpreview_load() never calls. The CSG units (csgTree/csgDefinition/
# csgSolid/csgClassify/csgCaps.cpp) are RIB `Solid` support:
# CRibGeometryContext has no RiSolidBegin/RiSolidEnd override at all, so
# CSG is structurally unsupported on the preview path; geometry/surfaceCrossings.cpp
# (free-form crossing counts, reached from CSG classification) is compiled like any
# other Geometry file. parse/ifexpr_generated.cpp
# (the RIB `if()` conditional grammar) is compiled into ribVector as well: since spec 038
# it defines riEvaluateCondition(), a Scene Interface function with no core dependency
# (it used to define CRendererContext::ifParse() and dropped out with rendererContext.cpp).
#
# A third sweep (after the above) found remoteChannel.cpp and
# render/rendererJobs.cpp: the former's CRemoteChannel-derived classes
# (CRemoteICacheChannel/CRemoteTSMChannel/CRemotePtCloudChannel) are
# constructed only from rendererDisplay.cpp/rendererFiles.cpp (both already
# excluded, confirmed by grepping every "new CRemote*"/"CRemoteChannel("
# site repo-wide), and the latter is pure distributed-render job dispatch
# (bucket assignment, network server thread) -- neither is ever touched by
# orender-wire's preview path. That sweep also surfaced CRenderer::
# locateFile()/normalizeFileName() as a real gap: they're plain filesystem/
# network path-search helpers with no shading-engine dependency of their
# own, but they lived in render/rendererFiles.cpp alongside the genuinely
# full-pipeline-only getShader/getPhotonMap/etc. -- and they're actually
# needed at the time (Geometry's blobbyRepeller.cpp called locateFile()
# directly until GitHub #27, which routed it through the Geometry host; the
# RIB lexer's archive search goes through riLocateFile() since spec 038). Moved to
# render/rendererFileSearch.cpp. Since GitHub #27 no ribVector file asks for it, so it is excluded, with
# render/rendererNetwork.cpp and render/rendererMutexes.cpp (only the file search needed them): libRIBVector
# no longer exports CRenderer::locateFile, the mutex statics or the network functions (GitHub #289, item 1).
#
# render/rendererClipping.cpp and render/resource.cpp are excluded as well
# (spec 038, decision Q7): the sweep found nothing in ribVector or the preview
# referencing either, so libRIBVector no longer exports their symbols.
#
# spec 018 (multi-format texture source decoding): texture/imageInput.cpp
# and texture/imageInputTiff.cpp stay in ribVector_sources for the same
# reason texmake.cpp itself does -- texmake.cpp unconditionally calls
# createImageInput() and dynamic_casts to CTiffImageInput now, so any target
# compiling texmake.cpp (ribVector included, even though it never calls
# makeTexture() et al. at runtime) must link those symbols too. This is
# zero-cost for TIFF/PNG-backed decoders since ribVector_obj already links
# TIFF+PNG via openrendertiff_libs; an OpenEXR-backed decoder (added in a
# later spec 018 phase) is instead kept out of ribVector by defining
# HAVE_OPENEXR only on ribRender_obj's compile definitions, not
# ribVector_obj's -- not by excluding the shared source file, since
# imageInput.cpp itself must stay linked into both.
set(ribVector_sources ${ri_sources})
list(REMOVE_ITEM ribVector_sources
    transport/builtinIntegrators.cpp
    transport/capabilityCheck.cpp
    transport/classicIntegrator.cpp
    transport/directIntegrator.cpp
    transport/integratorRegistry.cpp
    transport/renderDispatch.cpp
    geometry/csgCaps.cpp
    geometry/csgClassify.cpp
    geometry/csgDefinition.cpp
    geometry/csgSolid.cpp
    geometry/csgTree.cpp
    geometry/dlobject.cpp
    hiders/builtinHiders.cpp
    hiders/hider.cpp
    hiders/hiderRegistry.cpp
    hiders/shadingProducer.cpp
    hiders/gridShading.cpp
    hiders/cellShading.cpp
    hiders/treeField.cpp
    hiders/treeCapture.cpp
    hiders/visibilitySamples.cpp
    hiders/areaLights.cpp
    hiders/irradianceSampler.cpp
    hiders/occlusion.cpp
    hiders/photon.cpp
    hiders/raytracer.cpp
    hiders/reyes.cpp
    hiders/sampler.cpp
    hiders/stochastic.cpp
    hiders/trace.cpp
    hiders/zbuffer.cpp
    render/capabilities.cpp
    render/frameObserver.cpp
    render/imager.cpp
    geometry/implicitSurface.cpp
    render/remoteChannel.cpp
    render/renderer.cpp
    render/rendererFrame.cpp
    render/rendererHost.cpp
    render/rendererFilm.cpp
    render/rendererLightFrame.cpp
    render/rendererTransport.cpp
    render/transportServicesImpl.cpp
    render/directFrameConsumer.cpp
    render/rendererContext.cpp
    render/rendererDeclarations.cpp
    render/displayHost.cpp
    render/displayV1Adapter.cpp
    render/rendererDisplay.cpp
    render/rendererFiles.cpp
    render/rendererJobs.cpp
    render/rendererProcedures.cpp
    render/rendererShadingServices.cpp
    render/rendererClipping.cpp
    render/resource.cpp
    render/rendererFileSearch.cpp
    render/rendererMutexes.cpp
    render/rendererNetwork.cpp
    render/rendererStatics.cpp
)
add_library(ribVector_obj OBJECT ${ribVector_sources} ${ri_headers})
set_target_properties(ribVector_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(ribVector_obj PRIVATE . ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading)
target_link_libraries(ribVector_obj PRIVATE openrendercommon ${openrendertiff_libs})

# Deliberately no libRSLRuntime, no LLVM: that is the entire point of this
# target existing separately from ribRender.
add_library(ribVector SHARED $<TARGET_OBJECTS:ribVector_obj>)
set_target_properties(ribVector PROPERTIES OUTPUT_NAME RIBVector EXPORT_NAME RIBVector)
target_include_directories(ribVector PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/hiders>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/render>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/state>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/parse>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/geometry>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/texture>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/output>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/dataviewer>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../display>
)
target_link_libraries(ribVector PRIVATE ${openrendertiff_libs} openrendercommon)
openrender_reexport_common(ribVector)
if(WIN32)
    target_link_libraries(ribVector PRIVATE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribVector PRIVATE ZLIB::ZLIB)
endif()
set_target_properties(ribVector PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${OPENRENDER_COMPAT_SOVERSION}
)
if(APPLE)
    if(INSTALL_SELFCONTAINED)
        set_target_properties(ribVector PROPERTIES INSTALL_NAME_DIR "@rpath")
    else()
        set_target_properties(ribVector PROPERTIES INSTALL_NAME_DIR "${CMAKE_INSTALL_PREFIX}/lib")
    endif()
endif()

# orender-wire (src/preview/) links this directly and needs it at runtime --
# without an install rule it's built but never lands in the deploy tree,
# so `orender-wire` fails at load time with "cannot open shared object file".
# Static library -- same object files, consumers inherit the link requirements.
add_library(ribVector_static STATIC $<TARGET_OBJECTS:ribVector_obj>)
set_target_properties(ribVector_static PROPERTIES OUTPUT_NAME RIBVector EXPORT_NAME RIBVector_static)
target_link_libraries(ribVector_static INTERFACE ${openrendertiff_libs} openrendercommon_static)
if(WIN32)
    target_link_libraries(ribVector_static INTERFACE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribVector_static INTERFACE z)
endif()

install(TARGETS ribVector EXPORT openRenderTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")
install(TARGETS ribVector_static EXPORT openRenderStaticTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")

# ribOut: RIB-text-output extraction (see the domain-split plan) -- the third
# and final CRiInterface implementation, needing even less than ribVector.
# CRibOut (output/ribOut.cpp) never constructs a single geometry class: it
# just re-serializes every Ri*() call it receives as RIB text, using its own
# internal CRibAttributes for uStep/vStep tracking rather than the real
# CAttributes/CXform state ribVector's CRibGeometryContext needs. So unlike
# ribVector (built by excluding a handful of files from the full ri_sources
# list), ribOut_sources is a small explicit whitelist -- deriving it by
# exclusion would mean excluding nearly everything (all of geometry/,
# texture/, hiders/, plus dlobject/imager/implicitSurface/
# remoteChannel/state/*) to reach the same handful of files.
#
# ribOut needs the shared RIB-parsing grammar (parse/ri.cpp's RiBegin/RiEnd
# dispatch and factory-hook system in riHooks.h, parse/riInterface.cpp for
# the CRiInterface base, parse/error.cpp, and the bison/flex-generated
# parsers) because orender's "-ribout" mode works by parsing an input RIB
# file through the exact same grammar ribRender/ribVector use, with a
# CRibOut installed as the active renderMan instead of a CRendererContext/
# CPreviewContext -- riHooks.h's own header comment documents this
# self-registration design goal explicitly (CRibOut registers its factory
# via a static initializer in ribOut.cpp itself; ri.cpp never names
# CRendererContext or CRibOut directly, precisely so a consumer that links
# only one of them never pulls in the others' dependencies).
#
# ifexpr_generated.cpp is compiled into ribOut, ribVector and ribRender alike (spec 038):
# it defines riEvaluateCondition(), a Scene Interface function with no core dependency
# (called only from the two RiIfBeginV/RiElseIfV sites in rendererContext.cpp, so
# nothing in ribOut or ribVector calls it).
#
# Note: CRibOut doesn't override getAttributes()/getOptions()/getXform() (it
# has no real CAttributes/COptions/CXform to return), so it inherits
# CRiInterface's NULL-returning defaults -- meaning rib.y's getBasisSteps()
# falls back to the RISpec default basis (bezier, step 3) while parsing
# through a CRibOut, same as ribVector, rather than reading back whatever
# RiBasis() the input RIB actually set. That's a pre-existing gap (the
# NULL-deref this session fixed for PatchMesh/Curves parsing existed for
# "-ribout" mode too, before today), not something this target-creation
# step introduces or fixes -- flagged as a follow-up, not fixed here.
# What ribOut excludes, and why: every Core file (render/, vector/), Geometry, Texturing and Hiders. Its
# sources are only Scene Interface files (output/, parse/, the generated grammars) and the Graphics State
# files the grammars call (state/); SceneInterface_RibOutNoCore and SceneInterface_NoCoreInclude fail on a
# Core file in the list or on a Core include, so unlike ribVector it has no residual list.
set(ribOut_sources
    output/ribOut.cpp
    parse/error.cpp
    parse/ri.cpp
    parse/riInterface.cpp
    parse/riServices.cpp
    state/attributes.cpp
    state/channelRegistry.cpp
    state/declarations.cpp
    state/displayChannel.cpp
    state/options.cpp
    state/shaderParameterHooks.cpp
    state/variableLookup.cpp
    rib_generated.cpp
    ifexpr_generated.cpp
)

add_library(ribOut_obj OBJECT ${ribOut_sources} ${ri_headers})
set_target_properties(ribOut_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(ribOut_obj PRIVATE . ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading)
target_link_libraries(ribOut_obj PRIVATE openrendercommon ${openrendertiff_libs})

# Deliberately no libRSLRuntime, no LLVM, no geometry/texture/hiders: same
# rationale as ribVector.
add_library(ribOut SHARED $<TARGET_OBJECTS:ribOut_obj>)
set_target_properties(ribOut PROPERTIES OUTPUT_NAME RIBOut EXPORT_NAME RIBOut)
target_include_directories(ribOut PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/hiders>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/render>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/state>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/parse>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/geometry>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/texture>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/output>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/dataviewer>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../libshader/shading>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../display>
)
target_link_libraries(ribOut PRIVATE ${openrendertiff_libs} openrendercommon)
openrender_reexport_common(ribOut)
if(WIN32)
    target_link_libraries(ribOut PRIVATE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribOut PRIVATE ZLIB::ZLIB)
endif()
set_target_properties(ribOut PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${OPENRENDER_COMPAT_SOVERSION}
)
if(APPLE)
    if(INSTALL_SELFCONTAINED)
        set_target_properties(ribOut PROPERTIES INSTALL_NAME_DIR "@rpath")
    else()
        set_target_properties(ribOut PROPERTIES INSTALL_NAME_DIR "${CMAKE_INSTALL_PREFIX}/lib")
    endif()
endif()

# Static library -- same object files, consumers inherit the link requirements.
add_library(ribOut_static STATIC $<TARGET_OBJECTS:ribOut_obj>)
set_target_properties(ribOut_static PROPERTIES OUTPUT_NAME RIBOut EXPORT_NAME RIBOut_static)
target_link_libraries(ribOut_static INTERFACE ${openrendertiff_libs} openrendercommon_static)
if(WIN32)
    target_link_libraries(ribOut_static INTERFACE zlib ws2_32)
endif()
if(UNIX)
    target_link_libraries(ribOut_static INTERFACE z)
endif()

# Built since the domain split but never installed -- the shared and static
# libraries both ship now, like ribRender and ribVector.
install(TARGETS ribOut EXPORT openRenderTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")
install(TARGETS ribOut_static EXPORT openRenderStaticTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")

install(TARGETS ribRender EXPORT openRenderTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")
install(TARGETS ribRender_static EXPORT openRenderStaticTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")
# The installed header list is OPENRENDER_PUBLIC_HEADERS (CMake/openRenderPublicHeaders.cmake), the one
# source of truth (spec 037, FR-048); no other install rule puts a header into the include directory. The
# directory is OPENRENDER_INCLUDE_INSTALL_DIR: <ORENDERHOME>/include (self-contained) or include/openRender (FHS).
install(FILES ${OPENRENDER_PUBLIC_HEADERS}
    DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}"
    COMPONENT Development)

# Compatibility aliases: a symlink next to each real libRIB* artifact (both in
# the build tree and once installed), for anything not yet updated to the new
# name -- libri -> libRIBRender, libribVector -> libRIBVector, libribOut ->
# libRIBOut, shared and static. Each points at the unversioned dev name, which
# itself resolves through CMake's own VERSION/SOVERSION symlink chain for the
# shared library.
#
# Two of the three differ from their target only in letter case, which on a
# case-insensitive filesystem (the macOS default) is the same directory entry
# -- a plain `cmake -E create_symlink` would replace the real library with a
# symlink to itself. CMake/createCompatAlias.cmake detects that case and skips
# the (there redundant) alias; every alias goes through it so all six share one
# mechanism.
#
# These install(CODE) rules must come after the install(TARGETS) above: install
# rules run in declaration order, and the script refuses to alias a file that
# isn't there yet.
#
# Not on Windows: a .dll lands in bin/ with only its import library in lib/,
# and symlink aliases aren't how Windows consumers find libraries anyway.
if(NOT WIN32)
    set(_compat_alias_script "${PROJECT_SOURCE_DIR}/CMake/createCompatAlias.cmake")
    set(_compat_aliases
        "ribRender:RIBRender:ri"
        "ribVector:RIBVector:ribVector"
        "ribOut:RIBOut:ribOut")
    foreach(_entry IN LISTS _compat_aliases)
        string(REPLACE ":" ";" _parts "${_entry}")
        list(GET _parts 0 _tgt)
        list(GET _parts 1 _real)
        list(GET _parts 2 _alias)
        foreach(_kind SHARED STATIC)
            if(_kind STREQUAL "SHARED")
                set(_kind_tgt "${_tgt}")
            else()
                set(_kind_tgt "${_tgt}_static")
            endif()
            set(_real_file  "${CMAKE_${_kind}_LIBRARY_PREFIX}${_real}${CMAKE_${_kind}_LIBRARY_SUFFIX}")
            set(_alias_file "${CMAKE_${_kind}_LIBRARY_PREFIX}${_alias}${CMAKE_${_kind}_LIBRARY_SUFFIX}")
            add_custom_command(TARGET ${_kind_tgt} POST_BUILD
                COMMAND "${CMAKE_COMMAND}"
                    "-DDIR=$<TARGET_FILE_DIR:${_kind_tgt}>"
                    "-DTARGET_NAME=${_real_file}"
                    "-DALIAS_NAME=${_alias_file}"
                    -P "${_compat_alias_script}"
                COMMENT "Creating ${_alias_file} -> ${_real_file} compatibility alias"
                VERBATIM
            )
            # install(TARGETS) only installs the real files CMake generated
            # (including its own SONAME symlink chain), not the alias above.
            install(CODE
                "execute_process(COMMAND \"${CMAKE_COMMAND}\"
                    \"-DDIR=\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}\"
                    \"-DTARGET_NAME=${_real_file}\"
                    \"-DALIAS_NAME=${_alias_file}\"
                    -P \"${_compat_alias_script}\"
                 COMMAND_ERROR_IS_FATAL ANY)")
        endforeach()
    endforeach()
endif()
