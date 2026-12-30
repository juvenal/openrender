/**
 * Project: openRender
 *
 * File: rendererShadingServices.cpp
 *
 * Description:
 *   Hosts the CRendererServicesImpl singleton and registers it with
 *   CShadingContext::setDefaultServices() at renderer startup. This file
 *   stays in src/ri/ so it can freely include renderer.h and
 *   rendererServicesImpl.h without creating a circular dependency with
 *   src/libshader/shading/.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstddef>
#include <cstring>

#include "emitterRegistry.h"
#include "frameParams.h"
#include "hiderIrradianceSampler.h"
#include "rendererFrame.h"
#include "rendererServicesImpl.h"
#include "ri_config.h"
#include "object.h"
#include "shader.h"
#include "shaderParameterHooks.h"
#include "shaderParameters.h"
#include "shading.h"
#include "shaderRefs.h"
#include "channelRegistry.h"
#include "displayChannel.h"
#include "common/rendererc.h"
#include "texture3dChannels.h"

// One instance per process; CRendererServicesImpl is stateless.
static CRendererServicesImpl g_rendererServicesImpl;

// Texturing's view of the display channels (spec 037, FR-025): backed by the Graphics State channel registry,
// which is nullptr outside a session, so a lookup then finds nothing, exactly as with no source installed.
namespace {
    class CRendererChannelSource : public CTexture3dChannelSource {
        public:
            bool find(const char *name, STexture3dChannelInfo &out) const override {
                const CDisplayChannel *channel = channelRegistry() != nullptr ? channelRegistry()->retrieve(name) : nullptr;
                if (channel == nullptr)
                    return false;
                out.name = channel->name;
                out.numSamples = channel->numSamples;
                out.type = channel->variable != nullptr ? (int)channel->variable->type : (int)TYPE_FLOAT;
                out.fill = channel->fill; // the registry's own array, aliased
                return true;
            }
    };

    CRendererChannelSource g_channelSource;
} // namespace

// Called by CRenderer::beginRenderer() to make the renderer services
// available to all CShadingContext instances for the whole session, and to
// install the shader-parameter hooks Graphics State calls.
void rendererShadingServicesInit() {
    CShadingContext::setDefaultServices(&g_rendererServicesImpl);
    CShadingContext::setDefaultIrradianceSampler(&irradianceSamplerInstance());

    // Graphics State asks Shading, through two function pointers, which parameters the bound
    // shaders need and which parameter a name refers to (spec 025). Installed here, not in
    // rendererDeclarations.cpp: ribVector compiles that file and does not link libshader_shading.
    installShaderParameterHooks(&libshader::shaderParameterHooks());

    // Texturing reads the display channels through this (CTexture3d::defineChannels); removed with the services
    setTexture3dChannelSource(&g_channelSource);
}

// Called last by CRenderer::endRenderer(): lookups after RiEnd() get the
// no-services result.
void rendererShadingServicesShutdown() {
    setTexture3dChannelSource(nullptr);
    installShaderParameterHooks(nullptr);
    CShadingContext::setDefaultIrradianceSampler(nullptr);
    CShadingContext::setDefaultServices(nullptr);
}

// getMatrix(): the renderer answers every coordinate-system lookup. CRenderer::findCoordinateSystem() names the
// system and the kind; the object, shader and light systems come from the handles Shading passes, and the camera
// and current systems are the identity (Shading's own diagnostics and fallbacks stay in Shading). The time is
// unused: the answer carries the shutter-open key (from, to) and, for a system that moves, the shutter-close key (from1, to1), and Shading
// blends them at each point's time (services 2.7.0, GitHub #278).
openrender::shading::MatrixAnswer CRendererServicesImpl::getMatrix(const openrender::shading::MatrixRequest &request) const {
    using namespace openrender::shading;
    MatrixAnswer answer;
    const float *from = nullptr;
    const float *to = nullptr;
    ECoordinateSystem kind = COORDINATE_CUSTOM;

    if (!CRenderer::findCoordinateSystem(request.name, from, to, kind)) {
        answer.status = EQueryStatus::NotFound;
        return answer;
    }

    // A bind-time request (a shader's init resolving the named space of a parameter default, GitHub #134): the raw lookup, exactly
    // what the init used before it moved into Shading. Nothing is substituted: the object, light and camera systems keep the
    // matrices the lookup stored, and "shader" and "current" are the current transform at bind time.
    // Services 2.8.0 (GitHub #285): the init section of an instance whose defaults read a moving system is run again for the points of a
    // shading call, at each point's time (the instance records, at bind, that a request answered a second key). So a bind-time request
    // answers the shutter-close key of a system that moves too, with the rules of the shading request below; the "object" and "light"
    // systems stay as they were (the object does not exist yet at bind, a separate issue), and "shader" and "current" are the
    // instance's own transform when the request names the instance (it is the current transform while the statement is read, and the
    // only one that is still right when the init runs again during shading).
    const bool bindKeys = request.phase == EMatrixPhase::Bind;
    if (bindKeys && (kind == COORDINATE_OBJECT || kind == COORDINATE_LIGHT)) {
        answer.status = EQueryStatus::Found;
        answer.kind = kind;
        answer.from = from;
        answer.to = to;
        return answer;
    }

    // The shutter-close key of a system that moves (services 2.7.0, GitHub #278). An object, shader or light with transform motion has it in
    // its xform's `next`. One without, under camera motion, is placed where the camera sees it at shutter close: addObject's synthesis
    // for objects (rendererContext.cpp), applied to the system's own matrix; as for objects, a system with transform motion of its own gets
    // no camera motion (GitHub #106). The camera-attached systems (camera, current, NDC, raster, screen) and the colour spaces never move.
    const float *from1 = nullptr;
    const float *to1 = nullptr;
    const CXform *moving = nullptr;
    bool cameraKey = false;

    switch (kind) {
        case COORDINATE_OBJECT:
            if (!request.object) {
                answer.status = EQueryStatus::NoObject;
                answer.kind = kind;
                return answer;
            }
            moving = static_cast<const CObject *>(request.object.ptr)->xform;
            from = moving->from;
            to = moving->to;
            // addObject gave a static object under camera motion its own `next`, so no camera synthesis here
            break;
        case COORDINATE_SHADER:
            assert(request.shader || bindKeys);
            if (request.shader) {
                moving = static_cast<const CShaderInstance *>(request.shader.ptr)->xform;
                from = moving->from;
                to = moving->to;
            }
            cameraKey = request.shader || !bindKeys; // a bind request that names no instance keeps the lookup's own system, with no second key
            break;
        case COORDINATE_LIGHT:
            assert(request.light);
            moving = static_cast<const CShaderInstance *>(request.light.ptr)->xform;
            from = moving->from;
            to = moving->to;
            cameraKey = true;
            break;
        case COORDINATE_CAMERA:
            from = identityMatrix;
            to = identityMatrix;
            break;
        case COORDINATE_CURRENT:
            if (bindKeys) { // the transform at the statement, which a shader's xform is (the lookup's own, with no second key, for a request that names no instance)
                if (request.shader) {
                    moving = static_cast<const CShaderInstance *>(request.shader.ptr)->xform;
                    from = moving->from;
                    to = moving->to;
                    cameraKey = true;
                }
            }
            else {
                from = identityMatrix;
                to = identityMatrix;
            }
            break;
        case COORDINATE_WORLD:
            if (CRenderer::cameraHasMotion) {
                from1 = CRenderer::fromWorld1;
                to1 = CRenderer::toWorld1;
            }
            break;
        case COORDINATE_CUSTOM:
            cameraKey = true;
            break;
        default:
            // NDC, raster, screen and the colour names: as returned
            break;
    }

    if (moving != nullptr && moving->next != nullptr) {
        from1 = moving->next->from;
        to1 = moving->next->to;
    }
    else if (cameraKey && CRenderer::cameraHasMotion && request.scratch != nullptr) {
        float *f1 = request.scratch;
        float *t1 = request.scratch + 16;
        mulmm(f1, CRenderer::fromWorld1, CRenderer::toWorld, from);
        mulmm(t1, to, CRenderer::fromWorld, CRenderer::toWorld1);
        from1 = f1;
        to1 = t1;
    }

    answer.status = EQueryStatus::Found;
    answer.kind = kind;
    answer.from = from;
    answer.to = to;
    answer.from1 = from1;
    answer.to1 = to1;
    return answer;
}

///////////////////////////////////////////////////////////////////////
// getAttribute(): attribute(), option() and rendererinfo() (spec 026, FR-005)
//
// The name tables are CShadingContext::attributes(), options() and rendererInfo() as they were in Shading,
// moved here: the same names, casts and order of checks. A computed answer is written into
// answer.inlineValue; a stored one is returned by pointer into the renderer's own storage. Shading
// copies it (and refuses a TypeMismatch).
///////////////////////////////////////////////////////////////////////
namespace {

    // Option names that are defined and responded
    const char *const optionsFormat = "Format";
    const char *const optionsDeviceFrame = "Frame";
    const char *const optionsDeviceResolution = "DeviceResolution";
    const char *const optionsFrameAspectRatio = "FrameAspectRatio";
    const char *const optionsCropWindow = "CropWindow";
    const char *const optionsDepthOfField = "DepthOfField";
    const char *const optionsShutter = "Shutter";
    const char *const optionsClipping = "Clipping";
    const char *const optionsBucketSize = "BucketSize";
    const char *const optionsColorQuantizer = "ColorQuantizer";
    const char *const optionsDepthQuantizer = "DepthQuantizer";
    const char *const optionsPixelFilter = "PixelFilter";
    const char *const optionsGamma = "Gamma";
    const char *const optionsMaxRayDepth = "MaxRayDepth";
    const char *const optionsRelativeDetail = "RelativeDetail";
    const char *const optionsPixelSamples = "PixelSamples";
    const char *const optionsSamplingSampler = "sampling:sampler"; // spec 039
    const char *const optionsSamplingSeed = "sampling:seed";

    // Attributes that are defined and responded
    const char *const attributesShadingRate = "ShadingRate";
    const char *const attributesSides = "Sides";
    const char *const attributesMatte = "matte";
    const char *const attributesMotionfactor = "GeometricApproximation:motionfactor";
    const char *const attributesFocusfactor = "GeometricApproximation:focusfactor";
    const char *const attributesDisplacementBnd = "displacementbound:sphere";
    const char *const attributesDisplacementSys = "displacementbound:coordinatesystem";
    const char *const attributesName = "identifier:name";

    const char *const attributesTraceBias = "trace:bias";
    const char *const attributesTraceMaxDiffuse = "trace:maxdiffusedepth";
    const char *const attributesTraceMaxSpecular = "trace:maxspeculardepth";

    // Area lights (spec 057): attribute("arealight:samples" | "arealight:mode"), option(...) the same. An attribute that was never set is
    // not found (it inherits the next level)
    const char *const attributesAreaLightSamples = "arealight:samples";
    const char *const attributesAreaLightMode = "arealight:mode";

    // Camera-hit shading (spec 054): option("shadingrate:camerahits"), the value the frame in progress was started with
    const char *const optionsShadingRateCameraHits = "shadingrate:camerahits";

    const char *const attributesUser = "user:";

    // Rendererinfo requests
    const char *const rendererinfoRenderer = "renderer";
    const char *const rendererinfoVersion = "version";

    // The renderer's name, a string with static storage: the answer points at this slot
    char *const s_rendererName = const_cast<char *>(OPENRENDER_PROJECT_NAME);

    static_assert(offsetof(openrender::shading::AttributeValue, inlineValue) % alignof(const char *) == 0,
                  "a computed string answer is stored as pointers in inlineValue");

    // A computed answer of n floats
    inline void setFloats(openrender::shading::AttributeValue &a, int n, float v0, float v1 = 0, float v2 = 0, float v3 = 0) {
        a.status = openrender::shading::EQueryStatus::Found;
        a.type = TYPE_FLOAT;
        a.count = n;
        a.inlineValue[0] = v0;
        a.inlineValue[1] = v1;
        a.inlineValue[2] = v2;
        a.inlineValue[3] = v3;
        a.data = a.inlineValue;
    }

    // A string stored in the renderer: the answer points at its slot
    inline void setStringSlot(openrender::shading::AttributeValue &a, char *const *slot) {
        a.status = openrender::shading::EQueryStatus::Found;
        a.type = TYPE_STRING;
        a.count = 1;
        a.data = slot;
    }

    // A mode name (a string constant of the state's vocabulary): the answer holds a pointer to it, as the sampler option's does
    inline void setModeName(openrender::shading::AttributeValue &a, const char *name) {
        memcpy(a.inlineValue, &name, sizeof(name));
        a.status = openrender::shading::EQueryStatus::Found;
        a.type = TYPE_STRING;
        a.count = 1;
        a.data = a.inlineValue;
    }

    // A user attribute or option: the variable's own storage
    inline void setUserVariable(openrender::shading::AttributeValue &a, const CVariable *var) {
        a.status = openrender::shading::EQueryStatus::Found;
        a.type = var->type;
        a.count = var->numFloats;
        a.data = var->defaultValue;
    }

    // FR-026: the stored value cannot be copied safely into a destination of the expected type
    inline bool copyIsUnsafe(const openrender::shading::AttributeValue &a, openrender::shading::QueryType expected) {
        using openrender::shading::QueryType;
        const bool storedIsString = (a.type == TYPE_STRING);
        switch (expected) {
            case QueryType::String:
                return !storedIsString;
            case QueryType::Triple:
                return storedIsString || a.count != 3;
            case QueryType::Matrix:
                return storedIsString || a.count != 16;
            case QueryType::Float:
            default:
                return storedIsString;
        }
    }

} // namespace

void CRendererServicesImpl::getAttribute(const openrender::shading::AttributeRequest &request, openrender::shading::AttributeValue &answer) const {
    using namespace openrender::shading;
    const char *name = request.name;

    answer.status = EQueryStatus::NotFound;

    switch (request.scope) {
        case AttributeScope::Attribute:
        {
            // No object (the imager): nothing to read (FR-027)
            if (!request.object)
                return;
            const CAttributes *currentAttributes = static_cast<const CObject *>(request.object.ptr)->attributes;

            if (strcmp(name, attributesShadingRate) == 0) {
                setFloats(answer, 1, (float)currentAttributes->shadingRate);
            }
            else if (strcmp(name, attributesSides) == 0) {
                setFloats(answer, 1, (float)(currentAttributes->flags & ATTRIBUTES_FLAGS_DOUBLE_SIDED ? 2 : 1));
            }
            else if (strcmp(name, attributesMatte) == 0) {
                setFloats(answer, 1, (float)((currentAttributes->flags & ATTRIBUTES_FLAGS_MATTE) != 0));
            }
            else if (strcmp(name, attributesMotionfactor) == 0) {
                setFloats(answer, 1, (float)currentAttributes->motionFactor);
            }
            else if (strcmp(name, attributesFocusfactor) == 0) {
                setFloats(answer, 1, (float)currentAttributes->focusFactor);
            }
            else if (strcmp(name, attributesDisplacementBnd) == 0) {
                setFloats(answer, 1, (float)currentAttributes->maxDisplacement);
            }
            else if (strcmp(name, attributesDisplacementSys) == 0) {
                setStringSlot(answer, &currentAttributes->maxDisplacementSpace);
            }
            else if (strcmp(name, attributesName) == 0) {
                setStringSlot(answer, &currentAttributes->name);
            }
            // Additional attributes
            else if (strcmp(name, attributesTraceBias) == 0) {
                setFloats(answer, 1, (float)currentAttributes->bias);
            }
            else if (strcmp(name, attributesTraceMaxDiffuse) == 0) {
                setFloats(answer, 1, (float)currentAttributes->maxDiffuseDepth);
            }
            else if (strcmp(name, attributesTraceMaxSpecular) == 0) {
                setFloats(answer, 1, (float)currentAttributes->maxSpecularDepth);
            }
            else if (strcmp(name, attributesAreaLightSamples) == 0) {
                if (currentAttributes->areaLightSamples > 0)
                    setFloats(answer, 1, (float)currentAttributes->areaLightSamples);
            }
            else if (strcmp(name, attributesAreaLightMode) == 0) {
                if (const char *mode = areaLightModeName(currentAttributes->areaLightMode))
                    setModeName(answer, mode);
            }
            // User attributes
            else if (strncmp(name, attributesUser, strlen(attributesUser)) == 0) {
                CVariable *var;

                if (currentAttributes->userAttributes.lookup(name + strlen(attributesUser), var) == TRUE)
                    setUserVariable(answer, var);
            }
            break;
        }

        case AttributeScope::Option:
        {
            if (strcmp(name, optionsFormat) == 0) {
                setFloats(answer, 3, (float)CRenderer::xres, (float)CRenderer::yres, 1.f);
            }
            else if (strcmp(name, optionsDeviceFrame) == 0) {
                setFloats(answer, 1, (float)CRenderer::frame);
            }
            else if (strcmp(name, optionsDeviceResolution) == 0) {
                setFloats(answer, 3, (float)CRenderer::xres, (float)CRenderer::yres, 1.f);
            }
            else if (strcmp(name, optionsFrameAspectRatio) == 0) {
                setFloats(answer, 1, CRenderer::frameAR);
            }
            else if (strcmp(name, optionsCropWindow) == 0) {
                setFloats(answer, 4, CRenderer::cropLeft, CRenderer::cropTop, CRenderer::cropRight, CRenderer::cropBottom);
            }
            else if (strcmp(name, optionsDepthOfField) == 0) {
                setFloats(answer, 3, CRenderer::fstop, CRenderer::focallength, CRenderer::focaldistance);
            }
            else if (strcmp(name, optionsShutter) == 0) {
                setFloats(answer, 2, CRenderer::shutterOpen, CRenderer::shutterClose);
            }
            else if (strcmp(name, optionsClipping) == 0) {
                setFloats(answer, 2, CRenderer::clipMin, CRenderer::clipMax);
            }
            else if (strcmp(name, optionsBucketSize) == 0) {
                setFloats(answer, 2, CRenderer::bucketWidth, CRenderer::bucketHeight);
            }
            else if (strcmp(name, optionsColorQuantizer) == 0) {
                const float *q = CRenderer::colorQuantizer;
                setFloats(answer, 4, q[0], q[1], q[2], q[3]);
            }
            else if (strcmp(name, optionsDepthQuantizer) == 0) {
                const float *q = CRenderer::depthQuantizer;
                setFloats(answer, 4, q[0], q[1], q[2], q[3]);
            }
            else if (strcmp(name, optionsPixelFilter) == 0) {
                setFloats(answer, 2, CRenderer::pixelFilterWidth, CRenderer::pixelFilterHeight);
            }
            else if (strcmp(name, optionsGamma) == 0) {
                setFloats(answer, 2, CRenderer::gamma, CRenderer::gain);
            }
            else if (strcmp(name, optionsMaxRayDepth) == 0) {
                setFloats(answer, 1, (float)CRenderer::maxRayDepth);
            }
            else if (strcmp(name, optionsRelativeDetail) == 0) {
                setFloats(answer, 1, CRenderer::relativeDetail);
            }
            else if (strcmp(name, optionsPixelSamples) == 0) {
                setFloats(answer, 2, (float)CRenderer::pixelXsamples, (float)CRenderer::pixelYsamples);
            }
            else if (strcmp(name, optionsSamplingSampler) == 0) {
                // the sampler's name has static storage; the answer holds a pointer to it
                const char *sampler = openrender::sampling::samplerName(CRenderer::samplingBackend);
                memcpy(answer.inlineValue, &sampler, sizeof(sampler));
                answer.status = EQueryStatus::Found;
                answer.type = TYPE_STRING;
                answer.count = 1;
                answer.data = answer.inlineValue;
            }
            else if (strcmp(name, optionsSamplingSeed) == 0) {
                setFloats(answer, 1, (float)(int)CRenderer::samplingSeed);
            }
            else if (strcmp(name, attributesAreaLightSamples) == 0) {
                // the scene level of the frame in progress, from the emitter registry that reads the Option
                if (const CEmitterRegistry *registry = frameEmitters())
                    setFloats(answer, 1, (float)registry->sceneSamples());
            }
            else if (strcmp(name, attributesAreaLightMode) == 0) {
                if (const CEmitterRegistry *registry = frameEmitters())
                    if (const char *mode = areaLightModeName(registry->sceneMode()))
                        setModeName(answer, mode);
            }
            else if (strcmp(name, optionsShadingRateCameraHits) == 0) {
                setModeName(answer, cameraHitShadingName(openrender::frameParams().cameraHits));
            }
            else if (strncmp(name, attributesUser, strlen(attributesUser)) == 0) {
                CVariable *var;
                if (CRenderer::userOptions != NULL && CRenderer::userOptions->lookup(name + strlen(attributesUser), var) != FALSE)
                    setUserVariable(answer, var);
            }
            break;
        }

        case AttributeScope::RendererInfo:
        {
            if (strcmp(name, rendererinfoRenderer) == 0) {
                setStringSlot(answer, &s_rendererName);
            }
            else if (strcmp(name, rendererinfoVersion) == 0) {
                setFloats(answer, 4, (float)VERSION_MAJOR, (float)VERSION_MINOR, (float)VERSION_PATCH, (float)0);
            }
            break;
        }
    }

    if (answer.status == EQueryStatus::Found && copyIsUnsafe(answer, request.expected))
        answer.status = EQueryStatus::TypeMismatch;
}

// The instance a message source selects: the one bound to the object's attributes, or the light handle (getMessage and getShaderName)
static CShaderInstance *selectMessageInstance(openrender::shading::MessageSource source, const openrender::shading::ObjectHandle &object,
                                              const openrender::shading::ShaderHandle &light) {
    using namespace openrender::shading;
    CShaderInstance *instance = nullptr;
    if (source == MessageSource::Light) {
        instance = const_cast<CShaderInstance *>(static_cast<const CShaderInstance *>(light.ptr));
    }
    else {
        // No object (the imager): nothing to read (FR-027)
        if (!object)
            return nullptr;
        const CAttributes *currentAttributes = static_cast<const CObject *>(object.ptr)->attributes;
        switch (source) {
            case MessageSource::Surface:
                if (currentAttributes->surface())
                    instance = shaderInstanceOf(currentAttributes->surface());
                break;
            case MessageSource::Displacement:
                if (currentAttributes->displacement())
                    instance = shaderInstanceOf(currentAttributes->displacement());
                break;
            case MessageSource::Atmosphere:
                if (currentAttributes->atmosphere())
                    instance = shaderInstanceOf(currentAttributes->atmosphere());
                break;
            case MessageSource::Interior:
                if (currentAttributes->interior())
                    instance = shaderInstanceOf(currentAttributes->interior());
                break;
            case MessageSource::Exterior:
                if (currentAttributes->exterior())
                    instance = shaderInstanceOf(currentAttributes->exterior());
                break;
            default:
                break;
        }
    }
    return instance;
}

///////////////////////////////////////////////////////////////////////
// getMessage(): surface(), displacement(), atmosphere(), incident(), opposite(), lightsource() (spec 026, FR-006)
//
// The instance is the one bound to the object's attributes (or the light handle for the Light source); the answer
// is its getParameter(), called as Shading called it. For the five object sources the stored shape of the
// parameter is looked up first, without writing, so that a value that cannot be copied safely into a destination of
// the expected type (FR-026) is answered TypeMismatch before anything is written into request.dest. The Light source
// applies RISpec 3.2 section 15.8's rule instead, exactly: the parameter must have the destination's type (GitHub #115).
///////////////////////////////////////////////////////////////////////
openrender::shading::MessageAnswer CRendererServicesImpl::getMessage(const openrender::shading::MessageRequest &request) const {
    using namespace openrender::shading;
    MessageAnswer answer;
    answer.status = EQueryStatus::NotFound;

    CShaderInstance *instance = selectMessageInstance(request.source, request.object, request.light);
    if (instance == nullptr)
        return answer;

    // A destination whose size is not the stored value's (services 2.4.0 for a larger value, 2.10.1 for a smaller one, GitHub #504), refused
    // before anything is written: every source needs the exact size. The Light source states a size only for an array destination (2.10.2,
    // GitHub #505); a scalar lightsource() states none and has its exact type rule below
    if (request.destBytes != 0) {
        EVariableType type = TYPE_FLOAT;
        int numFloats = 0;
        if (instance->getParameterShape(request.name, type, numFloats)) {
            const size_t bytes = (type == TYPE_STRING) ? (size_t)numFloats * sizeof(char *) : (size_t)numFloats * sizeof(float);
            if (bytes != request.destBytes) {
                answer.status = EQueryStatus::TypeMismatch;
                return answer;
            }
        }
    }

    {
        EVariableType type = TYPE_FLOAT;
        int numFloats = 0;
        if (instance->getParameterShape(request.name, type, numFloats)) {
            const bool storedIsString = (type == TYPE_STRING);
            bool unsafe;
            if (request.source == MessageSource::Light && request.destBytes != 0) {
                // lightsource() into an array (GitHub #505): the size matched above, so the class decides, as for the other sources
                unsafe = (request.expected == QueryType::String) ? !storedIsString : storedIsString;
            }
            else if (request.source == MessageSource::Light) {
                // lightsource(): RISpec 3.2 section 15.8, the parameter must be of the destination's type (GitHub #115). The
                // count is exact: a color, point, vector or normal is 3 floats, a matrix 16, a float 1
                switch (request.expected) {
                    case QueryType::String:
                        unsafe = !storedIsString;
                        break;
                    case QueryType::Triple:
                        unsafe = storedIsString || numFloats != 3;
                        break;
                    case QueryType::Matrix:
                        unsafe = storedIsString || numFloats != 16;
                        break;
                    case QueryType::Float:
                    default:
                        unsafe = storedIsString || numFloats != 1;
                        break;
                }
            }
            else {
                // The five object sources: a value that cannot be copied safely into a destination of the expected type
                switch (request.expected) {
                    case QueryType::String:
                        unsafe = !storedIsString;
                        break;
                    case QueryType::Triple:
                        unsafe = storedIsString || numFloats > 3;
                        break;
                    case QueryType::Matrix:
                        unsafe = storedIsString || numFloats > 16;
                        break;
                    case QueryType::Float:
                    default:
                        unsafe = storedIsString;
                        break;
                }
            }
            if (unsafe) {
                answer.status = EQueryStatus::TypeMismatch;
                return answer;
            }
        }
    }

    CVariable *variable = nullptr;
    int globalIndex = -1;
    const int found = instance->getParameter(request.name, request.dest, request.wantVariable ? &variable : nullptr, request.wantVariable ? &globalIndex : nullptr);
    if (found != FALSE) {
        answer.status = EQueryStatus::Found;
        answer.variable = variable;
        answer.globalIndex = request.wantVariable ? globalIndex : -1;
    }
    return answer;
}

///////////////////////////////////////////////////////////////////////
// getShaderName(): shadername(type) (spec 033, FR-013, services 2.4.0)
//
// The instance is the one getMessage selects for the source; the answer is its name. A null object or a null light handle, and a
// slot with no shader bound, answer NotFound (Shading then returns "").
///////////////////////////////////////////////////////////////////////
openrender::shading::ShaderNameAnswer CRendererServicesImpl::getShaderName(const openrender::shading::ShaderNameRequest &request) const {
    using namespace openrender::shading;
    ShaderNameAnswer answer;
    answer.status = EQueryStatus::NotFound;

    CShaderInstance *instance = selectMessageInstance(request.source, request.object, request.light);
    if (instance == nullptr)
        return answer;

    answer.status = EQueryStatus::Found;
    answer.name = instance->getName();
    return answer;
}
