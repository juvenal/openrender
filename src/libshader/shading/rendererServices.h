/**
 * Project: openRender
 *
 * File: rendererServices.h
 *
 * Description:
 *   Abstract interface that provides the shading engine access to renderer
 *   state without a direct dependency on CRenderer. The concrete implementation
 *   (CRendererServicesImpl in src/ri/) forwards each call to CRenderer::.
 *
 *   This interface is the boundary between src/libshader/ and src/ri/. Anything
 *   the shading engine (execute.cpp, shading.cpp, etc.) needs from the renderer
 *   must go through a method here (or through the tracer it hands out, tracer.h).
 *
 *   Installation: the renderer registers its implementation once per session with
 *   CShadingContext::setDefaultServices() (at RiBegin, deregistered at RiEnd; CLAUDE.md gotcha 23). The
 *   queries of a shading call (getAttribute, getMessage, getMatrix, tracer, the grid and raster getters, the
 *   texture and photon loaders) use the services recorded in the current shading state, which a context
 *   takes from the default when it creates the state (newState() itself reads numGlobalVariables() and
 *   maxGridSize() from the default). The lookups made outside a shading call (getFilter,
 *   getStepFilter, getGlobalID, retrieveVariable, getDSO: serviceLookup.cpp) use the default services
 *   directly; the exception is getGlobalID for illuminance()'s category argument, which goes through the
 *   current state's services (execute.cpp CATEGORYLIGHT_PRE). Since a state copies the default services when
 *   it is created, the two are the same object in practice. A standalone program that links libshader_shading without the renderer installs its double
 *   the same way and needs nothing else: from spec 029 the library imports no symbol of the renderer.
 *
 *   An implementer, a test double included, needs only this file, serviceTypes.h, tracer.h and
 *   shaderGlobals.h. Every member says what it takes, what it returns, what "not found" looks like,
 *   whether it may be called from several threads and whether it may call back into Shading. The 4
 *   members of version 2 have a default body; the 29 others are pure virtuals.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RENDERER_SERVICES_H
#define RENDERER_SERVICES_H

#include "common/global.h"       // basic types
#include "common/riVocabulary.h" // RtFilterFunc, RtStepFilterFunc, RtFloat
#include "common/rendererc.h" // ECoordinateSystem
#include "libshader/shading/photonLookup.h"  // IPhotonLookup, what getPhotonMap() answers (2.1.0)
#include "libshader/shading/serviceTypes.h" // the v2 query vocabulary

// Forward declarations (defined in src/ri/)
class CTexture3d;
class CTextureSystem;
class CVariable;
class CDSO;
class CObject;
class CMemPage; // defined as class in memory.h

///////////////////////////////////////////////////////////////////////
// Class         : CRendererServices
// Description   : Abstract renderer-to-shading-engine interface.
//                 Implemented by CRendererServicesImpl in src/ri/.
//                 The four version 2 members (getAttribute, getMessage, getMatrix, tracer) have a
//                 default body that answers "unavailable"; the other 29 are pure virtuals with no
//                 default, so every implementer defines them.
///////////////////////////////////////////////////////////////////////
namespace openrender::shading {

    struct InterfaceVersion {
            int major, minor, patch;
    };

    // The version of Shading's boundary: CRendererServices, ITracer (tracer.h) and ShaderGlobals
    // (shaderGlobals.h) move together (D22). It is not checked at run time: every implementer
    // static_asserts the MAJOR it was written against.
    //   MAJOR  a member, field or enumerator removed or renamed; a signature changed; a documented
    //          result or not-found behaviour changed.
    //   MINOR  a member added with a documented no-implementation default; a field appended to a
    //          struct; an enumerator appended.
    //   PATCH  documentation, or an implementation fix with no contract change.
    //   Until the milestone closes (spec 055) MAJOR stays at 2 and 2.x is unstable: nothing versioned has been
    //   distributed, so a MINOR step may also make a change listed under MAJOR above. Such an entry says so
    //   ("Breaking within 2.x"). The rules above apply as written from the release that closes the milestone.
    //
    // History
    //   2.10.2 GitHub #505. A PATCH step, no member, field or enumerator changed: a numeric destination of more than one item of its kind
    //          (a float[3], a color[2], a matrix[2]) is asked with expected Float and its exact destBytes, and a stored value of the same
    //          class and total count matches whatever its tags (a float[3] into a color, a color[2] into a float[6]); an implementer
    //          that bounded a request by its expected type alone (one triple, one matrix) must let destBytes decide. For the Light
    //          source destBytes now has a meaning: non-zero is an array destination (lightsource() into a float[n] or a color[n]),
    //          the exact size and the class decide and the type rule of GitHub #115 does not apply; a scalar lightsource() states 0 and
    //          keeps that rule. A Light request no longer treats destBytes as an upper bound (op_lightsource_f, which a .slo compiled
    //          before #115 still calls, now asks with 0: its exact Float rule bounds it).
    //   2.10.1 GitHub #504. A PATCH step, no member, field or enumerator changed: MessageRequest::destBytes, when non-zero, is the
    //          destination's exact size. For the five object sources a stored value of any other size is answered TypeMismatch and nothing is
    //          written; it used to be refused only when larger (2.4.0), so a smaller one (a float asked for through a color) was copied in part
    //          and found. Light is unchanged (its rule is the exact type of GitHub #115). Shading's attribute(), option() and rendererinfo()
    //          apply the same size rule to the answer's count. An implementer that wrote a smaller value into a destination of the request's
    //          expected type must now answer TypeMismatch for it.
    //   2.10.0 spec 042. A MINOR step, additive with a default body: IAreaLightSampler::intersectEmitters, the nearest point of a bound light's
    //          emitter tables along a ray (areaLightSampler.h). No implementer or double changes to compile.
    //   2.9.0  spec 058 (GitHub #267). Breaking within 2.x (allowed before spec 055, see the rule above); no member, field or enumerator
    //          changed, RayType::None keeps the value 0 and ShaderGlobals' layout is unchanged:
    //          Changed:  ShaderGlobals::rayType is Camera for every batch shaded because the camera sees it, in every camera hider and on
    //                    every path: a REYES or z-buffer grid or point set, a raytrace cell (camerahits "cells") and a raytrace camera hit
    //                    shaded per hit. It used to be None for the rasterised grids, points and cells, so a consumer had to treat None
    //                    and Camera together as "a camera hit". None now means "no ray" only: a displacement pass, the imager, a bare
    //                    execution. A consumer that tested None for a grid or point batch tests Camera instead; a test of
    //                    rayType == None || rayType == Camera becomes rayType == Camera. The producer states each batch's origin
    //                    (camera visibility, traced ray, displacement, none) to classifyShading(), an internal input; the label no longer
    //                    depends on the batch's shape, the hider or the shading rate.
    //   2.8.0  GitHub #285. Additive within 2.x (no member, struct or enumerator changed):
    //          Changed:  a Bind request (a shader's bind-time init resolving the named space of a parameter default) answers the shutter-close key
    //                    of a system that moves too: MatrixAnswer::from1/to1, written into MatrixRequest::scratch when the renderer synthesizes it (a
    //                    shader or named system that does not move itself, under camera motion), with the rules of a Shade request. The "object" and
    //                    "light" systems of a Bind request stay as they were (no key 1). "shader" and "current" of a Bind request that names the
    //                    instance are the instance's own transform. Shading marks an instance whose init saw a second key and runs that init again,
    //                    after the batch's complete(), for each distinct shutter fraction of the points of a shading call (a varying parameter at its
    //                    own point's time, a uniform one at the first point's), so a default written in a moving named space follows the space. An
    //                    implementer or double that answers no key 1 to a Bind request keeps today's behaviour.
    //   2.7.0  GitHub #278. Additive within 2.x (the fields are trailing and default to null):
    //          Added:    MatrixAnswer::from1 and to1, the shutter-close key of a system that moves (null otherwise), and
    //                    MatrixRequest::scratch, 32 floats the implementer may use for a key it synthesizes. getMatrix() answers
    //                    key 0 exactly as before; Shading blends the two keys at each point's shutter fraction
    //                    (from(t) = from * (1 - t) + from1 * t, the model of Geometry's atTime) and takes the inverse for to(t), so
    //                    a pattern in "object", "shader", "light", "world" or a named space moves with the space at the time the
    //                    point is shaded. MatrixRequest::time stays unused. A bind-time request answers no second key (it does since 2.8.0). An
    //                    implementer or double that answers no key 1 keeps today's behaviour.
    //   2.6.1  GitHub #115. A bug fix only; no member, struct or enumerator changed:
    //          Fixed:    getMessage's Light source (lightsource()) applies RISpec 3.2 section 15.8's same-type rule exactly (a float is
    //                    1 float, a triple 3, a matrix 16, a string one char *) and answers TypeMismatch otherwise, like the other
    //                    sources; it was exempt (B4). Both backends now ask with wantVariable = true and the call's own expected type
    //                    for the iterated light; the JIT's lightsource() (op_lightsource_param) no longer asks with a 64-byte
    //                    destBytes (only a .slo compiled before the fix still does, through op_lightsource_f). An implementer that
    //                    did not refuse a Light parameter of another type must now do so.
    //   2.6.0  spec 057 (written on its branch as 2.4.0; renumbered 2.6.0 when specs 033 (2.4.0) and 040 (2.5.0) land first).
    //          Non-breaking for implementers and doubles:
    //          Added:    ITracer::occluded(context, ray, excludeLight) (tracer.h), with a default body (traceRay, then
    //                    ray->object != nullptr), so a tracer or double that does not override it keeps compiling.
    //          Added:    areaLightSampler.h: AreaLightMode, AreaLightInfo and IAreaLightSampler, installed on a context with
    //                    CShadingContext::setAreaLightSampler() by the hider that owns it. A context with no sampler runs every
    //                    light as a classic light, so a double and the imager's context are unchanged.
    //   2.5.0  spec 040. Breaking within 2.x (allowed before spec 055, see the rule above); no CRendererServices member changed:
    //          Removed:  IPhotonStore::resetPhotons(), balancePhotons(), isModifying(), setModifying() and storePhoton()
    //                    (photonMapAccess.h): the photon hider's unguarded test-then-reset of a photon map raced (GitHub #164).
    //          Added:    IPhotonStore::storePhotonForFrame(): under the store's lock the first call of a frame resets the map,
    //                    marks it as being written and returns true (for that call only); every call stores.
    //          Changed:  CIrradianceStore (irradianceStore.h): lookupCached() takes an IrradianceAcceptFn and its acceptState and a
    //                    CIrradianceBatchView in place of IrradianceDrawFn and drawState. The accept test does not draw from the
    //                    context's cursor: the store asks accept(acceptState, recordIdentity) once per record that passes the front
    //                    test, and Shading answers a hash of the call's sub-stream and the identity (giHash.h), in [0, 1). The
    //                    draw-order rule of gotcha 37 is replaced. The batch view carries the records the earlier lookups of the same
    //                    shading call made.
    //          Changed:  CIrradianceStore: insertRecord() is removed; clampAgainstFixed() and addPending() are added (a record joins a
    //                    pending set and the tree only at the frame's commit, commitPending() on CIrradianceCache, so a lookup
    //                    never sees a record of its own frame except through the batch view); libshader::irradianceLookup keeps the
    //                    records its shading call made in CShadingState::irradianceBatch (irradianceBatch.h) and passes them as
    //                    the CIrradianceBatchView, with radii clamped against the fixed part and each other.
    //          Wording:  writePhotons() sorts the photons into the canonical order (key, then bytes), balances and writes a file
    //                    in which every byte is defined. libshader::irradianceLookup draws nothing for the accept test, and the
    //                    sampler draws by index from a copy of the bound sub-stream (indirectdiffuse() with the cache off takes
    //                    `samples` keyed directions, as occlusion() does). The -P:N wire (receivePending(), the pending-only frame,
    //                    CHANNELFLAG_READ) is CIrradianceCache's and remoteChannel.cpp's, not a CRendererServices member.
    //   2.4.0  spec 033. Additive within 2.x:
    //          Added:    MatrixRequest::phase (EMatrixPhase::Shade, the default, or Bind). A Bind request comes from a shader's
    //                    bind-time init (parameter defaults in a named space, GitHub #134); the renderer answers it with its
    //                    raw named-system lookup (the current transform for "shader" and "current"; the stored matrices for
    //                    "object", "light", NDC, raster, screen, the colour names and custom systems; NotFound otherwise).
    //          Added:    MessageRequest::destBytes (0, the default, means unbounded: the behaviour before 2.4.0). When non-zero
    //                    and the stored value needs more bytes (floats, or char * slots for a string), the answer is
    //                    TypeMismatch and nothing is written, for every source including Light.
    //          Added:    getShaderName(ShaderNameRequest) -> ShaderNameAnswer: the name of the shader bound to the object for a
    //                    source, or of a light handle; shadername(type) asks it. Default body: Unavailable.
    //          Changed:  CShadingContext::execute() takes CShaderInstance * and dispatches to the instance's backend
    //                    (IShaderBackend, shaderBackend.h); CShadingContext::interpret() runs the .rslo bytecode.
    //          Added:    ShadingSystem, IShaderBackend, IShaderFileResolver, IShaderBindHost, ShaderGroupBuilder (internal;
    //                    the renderer core is their only user outside Shading).
    //   2.3.0  spec 031. Breaking within 2.x (allowed before spec 055, see the rule above):
    //          Removed:  CShadingContext's Geometry-facing entries shade(CSurface *, ...), displace(), displaceEstimate() and
    //                    setProducer(), and IShadingProducer (shadingProducer.h, file deleted). Geometry reaches the hider that
    //                    owns the context through its own interfaces (IRayContext, IDicer: the hider shades through
    //                    shade(ShaderGlobals, IPointSource)).
    //          Changed:  EShadingDim is defined in common/shadingDim.h (same name, values and order) and shading.h includes it.
    //   2.2.0  spec 032. Breaking within 2.x (allowed before spec 055, see the rule above); no member or signature changed:
    //          Changed:  getCache() answers nullptr, where it answered the other object, for a name already registered as a
    //                    point cloud or a brick map (see Wording below); a caller that relied on the old answer breaks.
    //          Added:    photonMapAccess.h: IPhotonEstimator (the hiders' 4-argument photon estimate, was
    //                    CPhotonMap::lookup(C, P, N, n)), IPhotonStore (the photon hider's writes), CPhotonMapRefTarget
    //                    (what a Graphics State map slot holds) and photonMapOf(), which replaces the Hiders' accessor of
    //                    the same name.
    //          Added:    irradianceSampler.h: IIrradianceSampler and IrradianceSample; CShadingContext::setIrradianceSampler(),
    //                    setDefaultIrradianceSampler() (installed by the renderer core from RiBegin to RiEnd) and
    //                    boundDraws(); irradianceCalls.h: libshader::irradianceLookup(), shared by the interpreter and the JIT.
    //          Wording:  getCache() answers only irradiance caches; Shading converts its answer with irradianceStoreOf()
    //                    (texture/irradianceStore.h). The member and its signature are unchanged. Core's CRenderer::getCache now
    //                    checks the kind (dynamic_cast) and answers nullptr for a name registered as another 3D kind (#104);
    //                    Shading treats nullptr as 'no cache' (libshader::irradianceLookup, step 0).
    //   2.1.0  spec 029. Breaking within 2.x (allowed before spec 055, see the rule above):
    //          Changed:  getPhotonMap() returns openrender::shading::IPhotonLookup * (was CPhotonMap *).
    //          Added:    IPhotonLookup (photonLookup.h), IIlluminationHook (illuminationHook.h).
    //          Added:    BatchShape::PointSet, IPointSource (pointSource.h), IShadingProducer (shadingProducer.h), the producer
    //                    and the shade(ShaderGlobals, IPointSource) entry of CShadingContext.
    //          Changed:  BatchShape::Span is narrowed to 2-D ray hits; the presence rules are stated per direction (the
    //                    input of shade(): per-batch fields only; a full description: spec 026's rules);
    //                    tracer() is the fallback for a context with no tracer of its own: the hiders implement ITracer
    //                    (the renderer's adapter class is gone) and install themselves with CShadingContext::setTracer().
    //   2.0.0  spec 026, 2026-11-01. Version 1 was the unversioned interface of specs 024, 025 and 027
    //          (57 pure virtuals).
    //          Added:    getAttribute, getMessage, getMatrix and tracer() (each with a documented
    //                    no-implementation default), and the types of serviceTypes.h, ITracer
    //                    (tracer.h) and ShaderGlobals (shaderGlobals.h).
    //          Replaced: setOffendingObject(CObject *) became setOffendingObject(ObjectHandle).
    //          Removed:  findCoordinateSystem and findCoordinateSystemWithType (answered by getMatrix);
    //                    the 26 option getters xres, yres, frame, frameAR, cropLeft, cropTop, cropRight,
    //                    cropBottom, fstop, focallength, focaldistance, bucketWidth, bucketHeight,
    //                    colorQuantizer, depthQuantizer, pixelFilterWidth, pixelFilterHeight, gamma, gain,
    //                    maxRayDepth, relativeDetail, pixelXsamples, pixelYsamples, samplingSampler,
    //                    samplingSeed and lookupUserOption (answered by getAttribute with scope Option or
    //                    RendererInfo).
    //          Unchanged: the 28 other members below.
    //          Wording only, no version change (spec 038, made while 2.0.0 was current, before 2.1.0): getDSO also serves
    //          the .slo loader, which binds the DSO operands of a JIT-compiled module with it (the member, its signature
    //          and its result are unchanged).
    inline constexpr InterfaceVersion kRendererServicesVersion{2, 10, 2};

    class ITracer; // tracer.h

} // namespace openrender::shading

class CRendererServices {
    public:
        virtual ~CRendererServices() = default;

        // ---- version 2 (spec 026), introduced in 2.0.0. Each has a default body: an implementer that
        //      leaves one out answers "Unavailable" (getAttribute, getMessage, getMatrix) or has no tracer,
        //      and Shading degrades and warns once per kind. All four are thread-safe and never
        //      re-enter Shading, except where a comment says otherwise.
        //
        // Lifetime rule of every pointer in an answer: it points at storage outside the answer (the
        // renderer's tables, an object's attributes, a shader instance, the implementer's matrices, or the
        // answer's own inlineValue) and stays valid until the end of the shading call that asked. Shading
        // copies what it needs and never frees or stores it.

        // attribute(), option(), rendererinfo(): the three name tables of the implementer. The answer is
        // the raw stored value; Shading copies it.
        // Inputs: the scope; the object (Attribute scope only; ignored for the others); name[0] of the
        //   call (one request per call, not per lane); the QueryType the shader's destination has.
        //   `answer` arrives default-constructed (status Unavailable) and is the caller's.
        // Outputs: status Found with type, count (floats, or char * slots for a string) and data;
        //   NotFound; or TypeMismatch (below).
        // TypeMismatch (FR-026) is the IMPLEMENTER's job: Shading copies a Found answer without checking it
        //   again (it copies `count` floats, or `count` char * slots when type is TYPE_STRING, from `data`
        //   into the destination as stored). An implementer must therefore answer TypeMismatch for a stored
        //   value that cannot be copied safely into the expected type: Triple
        //   and more than 3 floats stored, Matrix and more than 16, String and a non-string stored, any
        //   other type and a string stored. Shading refuses it like NotFound (destination untouched,
        //   builtin returns 0) and warns once per builtin kind. Shading also refuses a Found answer that is larger
        //   than the destination's size, which the builtin knows (the call's variable, or an array's whole length), by
        //   the answer's `count`, so a stored color or float[20] never reaches a one-float destination (GitHub #121).
        //   A smaller stored value is Found and copied as stored (not changed: #504).
        // Not found: Shading leaves the destination untouched and returns 0. A null object answers NotFound
        //   for the Attribute scope (FR-027). The default body leaves `answer` at Unavailable: Shading warns
        //   once per kind and treats it as not found.
        // Thread-safety: called concurrently by every render thread; must not lock on the hot path.
        // Re-enters Shading: never.
        virtual void getAttribute(const openrender::shading::AttributeRequest &, openrender::shading::AttributeValue &answer) const { (void)answer; }

        // surface(), displacement(), atmosphere(), incident() (source Interior), opposite() (source
        // Exterior) and lightsource() (source Light): a parameter of the shader bound to the object (or,
        // for Light, of request.light).
        // Inputs: the source; the object handle (the five object sources; null: nothing to read); the
        //   light handle (Light only; a null light handle answers NotFound); the parameter name; the
        //   QueryType expected; `dest`, where a default value is written in the parameter's own layout
        //   (a float, 3 floats, 16 floats or one char * slot; its length is the caller's, not stated);
        //   wantVariable.
        // Outputs, by status:
        //   Found, variable == nullptr: the parameter's default was written into `dest`.
        //   Found, variable != nullptr (only when wantVariable): nothing was written into `dest`. The
        //     variable is the producer's own variable, from which Shading reads the current value. For
        //     surface(), displacement() and atmosphere() it reads, per point:
        //       - storage STORAGE_PARAMETER or STORAGE_MUTABLEPARAMETER: currentShadingState->locals[accessor]
        //         [entry], where the accessor is the one of the source (ACCESSOR_SURFACE, ACCESSOR_DISPLACEMENT,
        //         ACCESSOR_ATMOSPHERE): the producer's own parameter storage in this shading call;
        //       - any other storage: the varying global buffer at `entry` of the current shading state;
        //       - the step between points is `numFloats`, or 0 when `container` is CONTAINER_UNIFORM or
        //         CONTAINER_CONSTANT (one value for every point).
        //     The step and the uniform-destination rule below apply to the Light source as well (lightsource()
        //     takes its source from the light's saved state instead, but uses the same step and the same
        //     refusal).
        //     If the destination is uniform (the shader's own variable is uniform) and the variable is
        //     varying, Shading refuses the copy: the builtin returns 0 and the destination is left alone.
        //     For lightsource() (source Light, either backend), `globalIndex` selects the value:
        //     Shading reads the iterated light's saved state at savedState[2 + globalIndex], the index
        //     counting the instance's variables the way the light-saving code counts them (instance
        //     parameters in reverse order); it is -1 otherwise and ignored for the other sources.
        //     So `dest` is written XOR a variable is returned, never both.
        //   NotFound: no such source, shader or parameter (including a null object, FR-027). Nothing is
        //     written.
        //   TypeMismatch: decided BEFORE anything is written into `dest`, under the rules of getAttribute
        //     (stored string against a non-string expectation, and so on). For the Light source the rule is RISpec 3.2
        //     section 15.8's, exactly: the parameter must be of the destination's type, one float, three floats (color, point,
        //     vector, normal), sixteen floats (matrix) or a string; an array or any other shape is refused (GitHub #115).
        // wantVariable is true for surface(), displacement(), atmosphere() and lightsource(); false for incident()
        //   and opposite(), which skip the producer's mutable parameters and take defaults only.
        // Not found, default body: Unavailable (Shading warns once per kind and returns 0).
        // Thread-safety: as getAttribute.
        // Re-enters Shading: it may call the bound instance's getParameter(), which reads only that instance.
        virtual openrender::shading::MessageAnswer getMessage(const openrender::shading::MessageRequest &) const { return {}; }

        // shadername(type): the name of the shader bound for a source (services 2.4.0). Surface .. Exterior: the object's slot (a
        // null object answers NotFound); Light: the light handle (a null handle answers NotFound). The string lives as long as the
        // loaded shader (the session). The default body answers Unavailable: Shading then returns "" with one warning, "renderer
        // services do not provide shadername()".
        // Thread-safety: as getMessage. Re-enters Shading: never.
        virtual openrender::shading::ShaderNameAnswer getShaderName(const openrender::shading::ShaderNameRequest &) const { return {}; }

        // Every coordinate-system lookup: the named spaces and the colour-space names.
        // Inputs: the name; the object handle (for "object"); the shader handle (the executing instance,
        //   for "shader"); the light handle (the executing light, for "light"); the time, which is 0 in
        //   2.0.0 and may be ignored. Shading passes the current shader instance and the current light
        //   instance unconditionally, so either handle can be null when no such shader or light is
        //   executing; the renderer's implementation asserts it is non-null for the kind it resolves
        //   ("shader" or "light"), so a caller must not ask for those kinds outside a shader or light.
        // Outputs, by status:
        //   Found: `kind` is the ECoordinateSystem of the name, and `from` and `to` are column-major 4x4
        //     matrices (from takes points of that space into the current (camera) space, to is its
        //     inverse), never null, valid until the end of the shading call. The legal kinds are
        //     COORDINATE_OBJECT, CAMERA, WORLD, SHADER, LIGHT, NDC, RASTER, SCREEN, CURRENT, CUSTOM and the
        //     colour spaces COLOR_RGB, HSL, HSV, XYZ, CIE, YIQ and XYY; for a colour space Shading passes
        //     the matrices through and the callers branch on `kind`. Any other kind is treated as an
        //     unknown system (identity matrix, one warning). The renderer answers the identity for
        //     "camera" and "current".
        //   NoObject: decided by the KIND, not by the spelling of the name: the name resolved to
        //     COORDINATE_OBJECT and the object handle is null. `kind` is set to COORDINATE_OBJECT.
        //   NotFound: no such name. Shading warns "Unknown coordinate system" and uses the identity matrix.
        //   Unavailable (the default body): as NotFound, with one "services do not provide" warning.
        // Thread-safety: as getAttribute. Re-enters Shading: never.
        virtual openrender::shading::MatrixAnswer getMatrix(const openrender::shading::MatrixRequest &) const { return {}; }

        // The fallback tracer, for a shading context with no tracer of its own (since 2.1.0 the hider that owns a
        // context is its tracer and installs itself with CShadingContext::setTracer(); the renderer's services answer
        // nullptr). Not owned by Shading and not owned by the caller: the implementer keeps it alive as long as Shading may
        // ask for it, and Shading never stores the pointer beyond a trace call. A test double may inject one here.
        // Default: nullptr, and with no tracer at all Shading warns once per kind and treats every ray as a miss.
        // Thread-safety: called by every render thread; the returned tracer is itself thread-safe.
        // Re-enters Shading: never.
        virtual openrender::shading::ITracer *tracer() { return nullptr; }

        // ---- the members of version 1, unchanged unless marked
        //
        // Common contract of every member below, except where its comment says otherwise:
        //   Introduced: before 2.0.0 (specs 024, 025 and 027) and unchanged in 2.0.0; only
        //     setOffendingObject changed (its argument type).
        //   Thread-safety: called concurrently by every render thread. The plain getters return renderer
        //     state that is fixed before the frame's first shading call and constant during it, and take
        //     no lock.
        //   Re-enters Shading: never.
        //   No-implementation default: none. These are pure virtuals, so every implementer, a test double
        //     included, defines each one with whatever value it needs.
        //   Not found: a lookup that finds nothing returns nullptr, and Shading warns or degrades as the
        //     comment says.

        ///////////////////////////////////////////////////////////////
        // Grid / global variable memory
        ///////////////////////////////////////////////////////////////
        // The largest number of vertices of one shading call (a grid, or a batch of ray hits); Shading
        // sizes its per-point buffers by it and asserts that a call fits. Output: > 0.
        virtual int maxGridSize() const = 0;
        // The global variables, and the sizes of Shading's per-point buffers. The array is the built-in
        // globals in VARIABLE_* order: globalVariable(i)->entry == i, STORAGE_GLOBAL, with the type, container
        // and numFloats of the RSL global of that index: the 29 declarations of CRenderer::initDeclarations()
        // (rendererDeclarations.cpp), in this order: P, Ps, N, Ng, dPdu, dPdv, L, Cs, Os, Cl, Ol, Ci, Oi, s, t,
        // du, dv, u, v, I, E, alpha, time, Pw, ncomps, dtime, dPdtime, width, constantwidth (VARIABLE_CONSTANTWIDTH
        // is the last, index 28); more entries may follow for declared outputs. The count must be larger than
        // VARIABLE_CONSTANTWIDTH and maxGridSize() positive, or Shading refuses to create a shading state
        // (an error, no state). globalVariable(i) is never nullptr and valid for the whole render. Shading
        // allocates one varying buffer per entry, numFloats * maxGridSize() * 3 floats for a varying one
        // (the factor 3 holds a point and its two derivative-offset copies), and one float per component for
        // a uniform or constant one.
        virtual int numGlobalVariables() const = 0;
        virtual CVariable *globalVariable(int i) const = 0;

        ///////////////////////////////////////////////////////////////
        // Shutter / timing  (used by shade() for motion interpolation)
        ///////////////////////////////////////////////////////////////
        // The shutter of the frame, in the time units of RiShutter. Shading sets the global `dtime` to
        // shutterClose - shutterOpen and rescales each point's `time` from the 0..1 shutter fraction as
        // shutterOpen + fraction * dtime (GitHub #107). invShutterTime() is 1 / (shutterClose - shutterOpen), or 1
        // when that interval is not positive; it scales time derivatives (dPdtime), not `time`. The renderer
        // computes it once and Shading reads it, never recomputes it (CLAUDE.md gotcha 26). Constant during a
        // frame, safe from any thread.
        virtual float shutterOpen() const = 0;
        virtual float shutterClose() const = 0;
        virtual float invShutterTime() const = 0;

        ///////////////////////////////////////////////////////////////
        // Raster sampling (used by shade() for shading-rate calc)
        ///////////////////////////////////////////////////////////////
        // The camera's raster scale for the shading-rate and derivative calculation, in camera space:
        // dxdPixel is the size of a pixel along x in image-plane units, imagePlane the z coordinate of the
        // image plane (the perspective term is dxdPixel / imagePlane), and projection an
        // OPTIONS_PROJECTION_* value of the Graphics State enumeration EProjectionType (state/options.h):
        // OPTIONS_PROJECTION_PERSPECTIVE == 0 and OPTIONS_PROJECTION_ORTHOGRAPHIC == 1. Shading compares it
        // with OPTIONS_PROJECTION_PERSPECTIVE; any other value is treated as orthographic. Constant during a
        // frame, safe from any thread.
        virtual float dxdPixel() const = 0;
        virtual float imagePlane() const = 0;
        virtual int projection() const = 0; // OPTIONS_PROJECTION_*

        ///////////////////////////////////////////////////////////////
        // Shader parameter flags
        ///////////////////////////////////////////////////////////////
        // A mask of the PARAMETER_* bits of common/rendererc.h (the same bits as CVariable::usageMarker)
        // that the renderer needs computed in every full shading call whatever the shaders use: the usage
        // markers of the global variables the display channels (AOVs) ask for. Shading ORs it into the
        // parameters it computes. 0 when no channel needs one. Constant during a frame.
        virtual unsigned int additionalParameters() const = 0;

        ///////////////////////////////////////////////////////////////
        // Clipping / hider
        ///////////////////////////////////////////////////////////////
        // The near and far clipping distances of the camera (Clipping), as distances along the camera's z
        // axis in camera space; depth() normalises z with them: (z - clipMin) / (clipMax - clipMin).
        virtual float clipMin() const = 0;
        virtual float clipMax() const = 0;
        // True while the frame's hider drives the illumination hook (the photon pass): illuminate and
        // solar then call the hider's hooks and run no light, touch no tags or counts. Evaluated at every
        // illuminate/solar begin and end by the interpreter and the JIT (CLAUDE.md gotcha 23). Constant
        // during a frame, safe from any thread.
        virtual bool hasIlluminationHook() const = 0;

        ///////////////////////////////////////////////////////////////
        // World bounds
        ///////////////////////////////////////////////////////////////
        // The bounding box of the world in camera space (the ray hierarchy's root bound, which the tracer intersects camera-space rays with; verified by the spec 056 miss-clipping probe): 3 floats each (x, y, z), min
        // then max corner, never nullptr, valid for the whole render and constant during a frame. Shading
        // uses its diagonal as the world radius.
        virtual const float *worldBmin() const = 0;
        virtual const float *worldBmax() const = 0;

        ///////////////////////////////////////////////////////////////
        // Point-cloud, photon-map and irradiance-cache resource loaders (2D textures: textureSystem() below)
        // Implementations must be thread-safe (include mutex locking).
        ///////////////////////////////////////////////////////////////
        // Find, loading and caching on first use, the photon map file `name` (never nullptr). Output: the
        // map, owned by the renderer, valid until the end of the frame's files and not to be freed by
        // Shading; nullptr when it cannot be read or does not exist. Shading's JIT entry then returns
        // without writing a result; the interpreter's photonmap() macro dereferences the result without
        // testing it (a hazard of the starting tree, unchanged by spec 026), so a nullptr is only safe under
        // the JIT. The three loaders take the implementer's resource lock
        // (the core's shaderMutex, non-recursive): the call may block, and Shading calls them without
        // holding it. Called from any render thread.
        virtual openrender::shading::IPhotonLookup *getPhotonMap(const char *name) = 0;
        // Find or create the irradiance cache `handle`. `mode` is the file mode string of the cache
        // attribute ("r" read, "w" write, ...; nullptr is read as ""). `from` and `to` are the 16-float
        // column-major matrices of the cache's space. Output: a 3D-texture handle owned by the renderer and
        // valid until the end of the frame's files, or nullptr when it cannot be opened or when `handle` is already
        // registered as another kind of 3D file (a point cloud, a brick map). It answers only irradiance caches; Shading
        // converts the answer with irradianceStoreOf() (irradianceStore.h) and a null answer is the "no joy" lookup
        // (libshader::irradianceLookup). Locked and threaded as getPhotonMap.
        virtual CTexture3d *getCache(const char *handle, const char *mode, const float *from, const float *to) = 0;
        // Find or create the point cloud / brick map `name`; `write` non-zero opens it for writing with the
        // comma-separated `channels`; `from` and `to` as getCache; `hierarchy` builds the point hierarchy.
        // Output, ownership, locking and threads as getCache.
        virtual CTexture3d *getTexture3d(const char *name, int write, const char *channels, const float *from, const float *to, int hierarchy = FALSE) = 0;

        // The operations on a 3D texture or an irradiance cache returned by the two getters above (spec 027):
        // Shading holds the handle and never calls the class. `t` is a handle those getters returned,
        // never nullptr. Not locked, as the calls always were.
        // Binds `n` channel names to their entry points and sizes, writing entry[i] and size[i] (arrays of
        // n), and returns the data size of one sample. A name that is no channel of `t` gets entry 0 and
        // size 0, and the real implementation reports an error (so the caller sees no not-found result).
        // Called from the render threads when a texture3d(), bake3d() or irradiance-cache call binds its
        // channels (n may be 0, to ask only for the size of a sample).
        virtual int texture3dResolve(CTexture3d *t, int n, const char **names, int *entry, int *size) = 0;
        // Fills `dest` with the sample at P with normal N and the given radius (P and N: 3 floats)
        virtual void texture3dLookup(CTexture3d *t, float *dest, const float *P, const float *N, float radius) = 0;
        // Stores `data` at P with normal N and the given radius
        virtual void texture3dStore(CTexture3d *t, const float *data, const float *P, const float *N, float radius) = 0;

        // The frame's texture system (spec 027): non-null from beginFrame() to endFrame(), nullptr between
        // frames. Shading reaches 2D textures, environments, shadow maps and texture info only through it;
        // with none, a lookup returns its fill value and warns once per builtin.
        virtual CTextureSystem *textureSystem() = 0;

        ///////////////////////////////////////////////////////////////
        // Light category / global string IDs
        ///////////////////////////////////////////////////////////////
        // The id of a global string (a light category name): get or create. The same name always gets the
        // same id for the whole render, and an unknown name is registered and gets the next free one.
        // Output: an id >= 1 (the real renderer starts at 1 and counts up). Shading uses the id as a light
        // category, and negates it for an excluded category written "-name" (CATEGORYLIGHT_PRE, jitIlluminanceBegin), so
        // an id must be positive: a negated 0 is 0 and could not exclude. An id of 0 is never stored: when
        // a shader's category list is parsed, a 0 answer (an implementer's, or the no-services case) skips
        // the category (serviceLookup.cpp). Called while a shader's light categories are parsed and by illuminance()'s category
        // argument; the real table is not locked, so an implementer that can be called from several
        // threads must lock itself.
        virtual int getGlobalID(const char *name) = 0;

        ///////////////////////////////////////////////////////////////
        // Error reporting
        ///////////////////////////////////////////////////////////////
        // REPLACED in 2.0.0 (was setOffendingObject(CObject *)): records the object being shaded, so
        // that an error message can name it. The handle is opaque to Shading and valid only for the
        // duration of the call: the object of the current shading call, or a null handle to clear it. An
        // implementer must not keep it past its next call. Output: none. Thread-safety: called by every
        // render thread; the real renderer keeps one slot that the last writer wins; a double may store
        // it or ignore it. Re-enters Shading: never. Introduced: 1.x (as the CObject * form).
        virtual void setOffendingObject(openrender::shading::ObjectHandle object) = 0;

        ///////////////////////////////////////////////////////////////
        // Ray step size (executeMisc.cpp indirect illumination)
        ///////////////////////////////////////////////////////////////
        // The number of rays the indirect-illumination code shoots at a time (the batch size of one trace
        // bundle). Output: > 0.
        virtual int shootStep() const = 0;

        ///////////////////////////////////////////////////////////////
        // Filter function lookup (shaderPl.cpp)
        ///////////////////////////////////////////////////////////////
        // The pixel filter / step filter function registered under `name` ("gaussian", "box", "triangle",
        // "sinc", "catmull-rom", "blackman-harris", "mitchell", "bessel", "disk", ...). Called with a
        // non-null name when a texture(), environment() or shadow() call binds its "filter" parameter. The
        // result must NOT be nullptr: Shading calls it without a check. An unknown name gets the Gaussian
        // filter (RiGaussianFilter / RiGaussianStepFilter), as the real renderer does and as Shading itself
        // does when no services are installed.
        virtual RtFilterFunc getFilter(const char *name) const = 0;
        virtual RtStepFilterFunc getStepFilter(const char *name) const = 0;
        // The declared variable `name` (a built-in global or a Declare'd variable), or nullptr when no
        // such variable is declared. The .rslo loader calls it for every global a shader names (rslo.y) and
        // the gather() "surface:" outputs call it too, so a nullptr for a built-in global makes the shader
        // fail to load ("not found") and a variable that is not STORAGE_GLOBAL is rejected. The result is
        // owned by the renderer and lives for the whole render. Called while a shader loads (serialized).
        virtual CVariable *retrieveVariable(const char *name) const = 0;

        ///////////////////////////////////////////////////////////////
        // DSO shadeops (the .rslo loader and the .slo loader, single-threaded)
        // Find (and load and cache on first use) the shadeop implementing `name`
        // with the given RSL prototype; nullptr when none matches (the shader then fails to load with a
        // message). Called only while a shader is loaded, which is serialized by the loader. The .slo
        // loader calls it for every DSO operand a JIT module names, on every load. Introduced in
        // spec 024.
        ///////////////////////////////////////////////////////////////
        virtual CDSO *getDSO(const char *name, const char *prototype) = 0;
};

#endif // RENDERER_SERVICES_H
