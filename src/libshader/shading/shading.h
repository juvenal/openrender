/**
 * Project: openRender
 *
 * File: shading.h
 *
 * Description:
 *   This file defines the interface for shading.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	shading.h
//  Classes				:	CShadingContext
//  Description			:	The shading context that handles sampling/shading surfaces
//
////////////////////////////////////////////////////////////////////////
#ifndef SHADING_H
#define SHADING_H

#include <memory>
#include <vector>

#include "common/algebra.h"
#include "common/containers.h"
#include "common/global.h"
#include "common/memory.h" // TMemCheckpoint (CShadingContext::ClassicLightRun)
#include "libshader/shading/illuminationHook.h"
#include "libshader/shading/irradianceBatch.h"
#include "libshader/shading/irradianceSampler.h"
#include "libshader/shading/areaLightSampler.h"
#include "libshader/shading/pointSource.h"
#include "libshader/shading/rendererServices.h"
#include "libshader/shading/shaderGlobals.h"
#include "libshader/shading/shadowRay.h" // libshader::shadowEndpoints and its parts (spec 060): the far end of a traced shadow()
#include "libshader/shading/solarCone.h" // libshader::solarVector and the two saves of the end of solar (spec 060): L inside a solar block
#include "libshader/shading/spaceCursor.h"
#include "libshader/shading/tracer.h"
#include "common/random.h"
#include "common/sampling.h"
#include "ri/texture/textureSystem.h"
#include "shader.h"

namespace openrender::shading {
    class CLightService; // libshader/lights/lightService.h (spec 041)
    struct LightFrame;   // libshader/lights/lightFrame.h
} // namespace openrender::shading
struct OrLightRefBatch; // libshader/lights/lightAbi.h
struct OrLightPoint;    // libshader/lights/lightAbi.h

// Some forward definitions
class CShaderInstance;
class CVariable;
class CAttributes;
class CXform;
class CShaderInstance;
class CRay;
class CGatherBundle;
struct CSegmentSpawn; // bundles.h (spec 056)
class CDrawOccurrences;
class CGatherLookup;
class CGatherRay;
class CObject;
class CRemoteChannel;
class CSurface;
class CTracable;
class CQuadVertex;
class CQuadTriangle;
class CQuad;
class CTexture3d;
class CVertex;
class CMovingVertex;
class CTriangle;
class CMovingTriangle;
class CMemPage;
namespace openrender::shading {
    class IClosureConsumer; // closures/closureConsumer.h (spec 035)
    class ClosureFrame;     // closures/closureFrame.h (spec 035)

    // The input of CShadingContext::SamplePointScope (spec 042, data-model.md section 7): n points (1 .. maxGridSize) of a visibility sample batch and the shaded object of the batch
    struct SamplePointBatch {
            int n;
            const float *P, *N, *Ng, *I, *time;   // stride 3 (time: 1); N is the tree's shading normal, or Ng when the tree has none
            const sampling::SampleKey *keys;       // the points' sample identities
            uint64_t batchKey;
            const CSurface *object;                // setShadedObject's three
            ObjectHandle handle;
            const CAttributes *attributes;
    };
}
class CActiveSample;
class CPoints;
class CPointCloud;
class CVolume;
class CParticipatingMedium;
class CVisorCache;
class CPl;
struct TObjectHash;
class CPLLookup;
class CPointHierarchy;
class CAttributes;
#include "common/shadingDim.h" // EShadingDim (moved to Infra by spec 031)

// Predefined ray labels used during raytracing
extern const char *rayLabelPrimary;
extern const char *rayLabelGather;

///////////////////////////////////////////////////////////////////////
// Class				:	CConditional
// Description			:	This class is used to hold info about a conditional
// Comments				:
class CConditional {
    public:
        int forStart;              // The start IP of the conditional
        int forContinue;           // The continue IP of the conditional
        int forEnd;                // The end IP of the conditional
        int forExecCount;          // The execution count of the conditional
        const void *forHook;       // GitHub #437: the code address the interpreter normalises this loop's lanes at (the continue label), NULL when the loop has no continue
        int *forBase;              // GitHub #437: per lane, the tag the lane keeps through the loop (the tag it had at loop entry, 0 once it left the loop by break or a failed
                                   // condition) or -1 for a lane that is running; NULL when the loop has no continue. forBase[i] + forExecCount is the lane's tag at the continue label
        CConditional *next, *prev; // The next in the free list and the prev in the conditional stack
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShadedLight
// Description			:	Hold a shaded light
// Comments				:	An instance of this class will be created for each execution of "solar" or "illuminate"
class CShadedLight {
    public:
        float **savedState;        // the saved variables for this light
                                   // savedState[0] -> L
                                   // savedState[1] -> Cl
                                   // savedState[2 + i] -> the light's i-th saved parameter or output (lightsource(), __nondiffuse, __nonspecular)
        float *savedOl;            // the light's Ol (3 floats per vertex), as it left it (spec 059, FR-008): copied into the surface's
                                   // Ol with L and Cl on this light's illuminance pass. NULL for an ambient entry (never copied in).
                                   // A field of its own so that savedState[2 + i] does not move: a .slo compiled before reads the same slots.
        bool cone;                 // spec 041: true only for an entry saved by the end of a solar block that was a cone (a bare solar(), or solar(axis, angle > 0)): the classic
                                   // adapter reports it as CONE and never selects it. Written at every save site (ralloc does not zero), fresh and recycled entries alike.
        bool distant;              // spec 060: true only for an entry saved by the end of a solar block (the light is at infinity). The receiver side of a traced
                                   // shadow() reads it to end its ray past the world bound; false for illuminate, every ambient entry and the photon hook's.
                                   // Written at every save site (ralloc does not zero), on fresh and on recycled entries.
        int *lightTags;            // the runtags indicating which points this light ran on
        CShaderInstance *instance; // points to the instance of light
        CShadedLight *next;        // Points to the next shaded light
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingScratch
// Description			:	Holds all the scratch variables
// Comments				:
struct CShadingScratch {
    public:
        // Texture/Environment parameters
        struct {
                RtFilterFunc filter;
                float blur;
                float width;
                float swidth;
                float twidth;
                float fill;
                float samples;
                // Spec 060 (shadow lookups): "bias" of a shadow() call and the blur of one direction. A NaN bias is "not given" (textureOptions() hands the
                // lookup the trace bias, as it always did); an sblur or tblur below 0 is "not given" (the value of blur applies). Every texture-family init sets them.
                float bias;
                float sblur;
                float tblur;
        } textureParams;

        // Photonmap parameters
        struct {
                float estimator;
        } photonmapParams;

        // texture3d/bake3d parameters
        struct {
                const char *coordsys;
                float interpolate;
                float radius;
                float radiusScale;
        } texture3dParams;

        // Trace/Transmission parameters
        struct {
                float samples;
                float bias; // This parameter is copied from object attributes by default (unnecessary redundancy in RenderMan)
                float coneAngle;
                float sampleBase;
                float maxDist;
                const char *label;
        } traceParams;

        // Indirectdiffuse/occlusion parameters
        struct {
                float maxError; // This parameter is copied from object attributes by default (unnecessary redundancy in RenderMan)
                float pointbased;
                float maxBrightness;
                const char *environmentMapName;
                const char *pointHierarchyName;
                float maxPixelDist;
                float maxSolidAngle;
                int occlusion;
                const char *cacheHandle;
                const char *cacheMode;
                vector environmentColor;
                CTexture3d *pointHierarchy;
                TextureHandle *environment;
        } occlusionParams;

        // Gather parameters
        struct {
                const char *distribution;
        } gatherParams;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingState
// Description			:	Holds a shading state at a depth
// Comments				:
// Forward declaration for stats (defined in stats.h)
class CStats;

class CShadingState {
    public:
        // ---> Input fields
        // The shaded object, set together through CShadingContext::setShadedObject() (spec 029): the surface is opaque to Shading
        const CSurface *currentSurface;                  // For the observers' reports; never dereferenced here
        openrender::shading::ObjectHandle currentObject; // objectHandle(), and every request to the services
        const CAttributes *currentAttributes;            // objectAttributes() and every attribute read in Shading
        int numVertices;                // The number of vertices to be shaded
        int numUvertices, numVvertices; // The number of o/v vertices (only if rendering a regular grid)
        EShadingDim shadingDim;         // The shading dimentionality
                                        // ---> Shading variables:
        float **varying;                // Varying variables
        float *Ns;                      // For the light source shaders: the normal of the surface
        const float *costheta;          // For the light source shaders: the cosine of the cone of normals
                                        // ---> Lighting variables
        CShadedLight *lights;           // Lights for grid
        CShadedLight *alights;          // Ambient lights for grid
        CShadedLight *currentLight;     // Within an illumination statement, this points to the current light being iterated
        CGatherBundle *currentGather;   // Within a gather statement, this points to the active gather bundle (JIT gather/gatherElse/gatherEnd cursor)
        CShadedLight *freeLights;       // Unused lights
        int *lightingTags;              // The tags active when the lighting was executed
        int lightsExecuted;             // FALSE if the lights have not been executed yet
        int ambientLightsExecuted;      // FALSE if the ambient lights have not been executed yet
        int lightCategory;              // The current light category
                                        // ---> State and runtags
        int *tags;                      // Exec stack counter
        int numRealVertices;            // Vertex count (internally used)
        int numActive, numPassive;      // The number of vertices that are active and passive respectively
        CShaderInstance *postShader;    // The volume shader of the segments this ray level's rays travel (copied by enterRayLevel); read by no shading code
        int volumeSegment;              // TRUE while the state runs a segment step (shadeVolumeSegments): the three trace builtins attach no volume shader to rays built in it
        const unsigned char *traceSuppressed; // GitHub #279: per vertex of a grid, 1 = a ray this vertex's shader would spawn is not traced (a cell the raytrace hider shades for the
                                        // quads its camera hits lie in: trace(), gather(), the environment, shadow(), transmission() and visibility() answer a miss); null: none is suppressed.
                                        // Set by the hider around its grid shading and cleared after it, so a nested state never reads another state's mask
        int maskSensitive;              // TRUE once a derivative ran in this state after one of its rays was suppressed: its values then depend on which vertices were traced
        int numTraceSuppressed;         // The vertices of this state whose rays were suppressed so far (the hider reads it after the shading: 0 means the grid's values hold for every vertex)
        const float *lightSideN;        // During iterateLights' light loop: a snapshot of the surface's N, one vector per vertex (lightSideNStore); null otherwise
        float *lightSideNStore;         // The buffer lightSideN points into, allocated with the state like Ns (mgs * 9 floats)
        const float *shutterFraction;   // The 0..1 shutter fraction of each vertex (GitHub #278): varying[VARIABLE_TIME] itself, or the copy complete() took before it
                                        // range-corrected `time`; null for a state that was not completed (the imager): a moving space reads its shutter-open key
        float *shutterFractionStore;    // The buffer that copy lives in (mgs * 3 floats)

        // Spec 035 (the lighting gate, FR-019): non-zero while a `closures` surface runs through executeClosures. Set and cleared only by the
        // surface step (closureStep.cpp, an RAII guard); read at the four funnels of closuremode.md through CShadingContext::lightingGateClosed()
        int lightingSuppressed = 0;

        // Spec 041: true from the begin of a solar block that is a cone until its end saves the entry (the entry's `cone`); false outside a solar block. Written by the solar
        // begin sites (the interpreter's SOLAR1/SOLAR2, jitSolar0Begin, jitSolarBegin), read by the two solar end sites
        bool solarCone = false;

        CShaderInstance *currentShaderInstance; // The current shader instance that's executing
        float **currentLocals = nullptr;        // Its locals while a .slo shader runs (the JIT's light ends save the output variables from them), else null
        CShaderInstance *currentLightInstance = nullptr; // The current light instance that's executing (the last one that ran; none yet). lightsource() no longer reads it (GitHub #115) except op_lightsource_f, for a .slo compiled before

        float **locals[NUM_ACCESSORS]; // The local variables for each shader type

        CShadingScratch scratch; // The scratch pad that holds PL data

        // ---> Stats accounting (libshader Phase B: decoupling from global stats)
        CStats *stats; // Pointer to renderer stats (nullptr for standalone shading engine use)

        // ---> JIT lighting cache flags (avoids re-running lights per batch call)
        int diffuseReady; // TRUE after prepareDiffuse() has run lights for this grid

        // ---> Renderer services (libshader Phase B: decoupling from CRenderer globals)
        CRendererServices *services; // The services the state was built from (never nullptr)

        // ---> Allocation shape, recorded by newState() so freeState() frees the
        //      state as it was built, whatever the services' table is by then (GitHub #59)
        int numVaryings;          // Entries in varying[]
        unsigned char *isString;  // Per entry: TRUE if varying[j] was allocated as char *[]
        int allocatedBytes;       // What this state added to the context's vertexMemory

        // ---> Sample identity (spec 039, contracts/shading-runtime.md). Filled only
        //      for every shading call.
        openrender::sampling::SampleKey *pointKeys; // Per-vertex identity, numVertices long (a derivative-offset tail vertex copies its real vertex's key)
        uint64_t batchKey;                          // The invocation-level key, for uniform random()
        int pointKeysFromRays;                      // TRUE while pointKeys were set by the hider (ray hits), not by the cell rule
        CDrawOccurrences *callSiteOccurrence;       // Per-point call-site occurrence counters (allocated lazily by the runtime; null until a draw needs them)
        uint64_t currentShaderKey;                  // mix(shader name, instance ordinal) of the shader being executed

        // ---> The records the GI lookups of the shading call in progress made (spec 040, the batch scope): reset with the draw occurrences
        libshader::IrradianceBatch irradianceBatch;

        CShadingState *next; // The next in free state list
};

// A test hook (spec 039): called once per shaded grid, after the per-point keys
// are filled, with the real vertices' keys and parametric coordinates. Null in
// production. See CShadingContext::pointKeyObserver.
struct CPointKeyReport {
        const CSurface *surface;                     // The surface being shaded
        int numVertices;                             // Real vertices (no derivative-offset tail)
        const openrender::sampling::SampleKey *keys; // Their keys
        const float *u, *v;                          // Their parametric coordinates
        // The shading situation (spec 026, FR-017), appended so that existing readers are unaffected
        EShadingDim dim;                             // SHADING_0D, SHADING_2D or SHADING_2D_GRID
        int displaceOnly;                            // Always FALSE: the key report is for shaded grids only
        int inShadow;                                // TRUE for a shadow or transmission hit
        int rayDepth;                                // The ray depth of the hit (0 for the camera)
        int illuminationHook;                        // The illumination hook (photon pass), 0 or 1
};
typedef void (*CPointKeyObserver)(const CPointKeyReport &);

// A second test hook (spec 039): called once per shading call that runs a displacement
// shader, right after it, with the real vertices' parametric coordinates and displaced
// positions. `displaceOnly` is 0 for a full shading pass and non-zero for a displacement-only
// pass (the dicer's bounding and grid-size probes). Null in production. See
// CShadingContext::pointDisplacedObserver; it exists for Sampling_DisplacePassConsistency.
struct CPointDisplacedReport {
        const CSurface *surface;
        int displaceOnly;
        int numVertices;     // Real vertices
        const float *u, *v;  // Their parametric coordinates
        const float *P;      // Their displaced positions, 3 floats each
        // The shading situation (spec 026, FR-017), appended so that existing readers are unaffected
        EShadingDim dim;     // SHADING_0D, SHADING_2D or SHADING_2D_GRID
        int inShadow;        // TRUE for a shadow or transmission hit
        int rayDepth;        // The ray depth of the hit (0 for the camera)
        int illuminationHook; // The illumination hook (photon pass), 0 or 1
};
typedef void (*CPointDisplacedObserver)(const CPointDisplacedReport &);

// A fourth test hook (spec 029): called once per shade(const ShaderGlobals &, IPointSource &) call, after the batch is described and
// before the branch runs (the primitive shortcuts and the displacement passes included), with the batch the producer filled, the
// situation facts of the call read from the context, and the branch shade() will take. Null in production; set only by tests
// (ShadingContract_ProducerSituations), as pointKeyObserver is.
enum EShadeBranch {
    SHADEBRANCH_FULL,                // the shaders run
    SHADEBRANCH_DISPLACE_ONLY,       // only the displacement shader runs
    SHADEBRANCH_DISPLACE_ESTIMATE,   // the bound or grid-size estimate: the geometry is only sampled
    SHADEBRANCH_SHADOW_PRIMITIVE,    // a shadow hit with transmissionhitmode "p": the attribute opacity is copied
    SHADEBRANCH_SPECULAR_PRIMITIVE,  // a secondary hit with specularhitmode "p": the attribute colour and opacity are copied
    SHADEBRANCH_CAMERA_PRIMITIVE     // a camera hit with camerahitmode "p": the shaders run, then the opacity is overwritten
};
struct CShadeBatchReport {
        const CSurface *surface;                           // The source's surface (opaque)
        const openrender::shading::ShaderGlobals *globals; // What the producer filled
        EShadingDim dim;                                   // The batch's dimension: the shape, read from the context's call
        int displaceOnly;                                  // FALSE, TRUE or 3
        int inShadow;                                      // CShadingContext::inShadow
        int rayDepth;                                      // CShadingContext::currentRayDepth
        int illuminationHook;                              // The illumination hook (photon pass), 0 or 1
        EShadeBranch branch;                               // The branch shade() takes
};
typedef void (*CShadeBatchObserver)(const CShadeBatchReport &);

// A third test hook (spec 026, Phase 1): called just before Shading hands rays to the tracer,
// with the request's kind, label, bundle depth, path depth and rays (their inputs: the tracer
// has not run yet). Null in production. See CShadingContext::traceRequestObserver; it exists
// for the trace replay (tests/shading_contract/replay), a characterization of the rays each
// builtin makes. The kind names the call-site family, not the builtin: environment() reports
// TRACE and shadow() reports TRANSMISSION.
enum ETraceRequestKind {
    TRACEREQUEST_TRACE,           // traceReflection: the bundle forms and the float probe of trace()/environment()
    TRACEREQUEST_TRANSMISSION,    // traceTransmission bundles: transmission() and ray-traced shadow()
    TRACEREQUEST_VISIBILITY,      // traceTransmission probes: visibility()
    TRACEREQUEST_GATHER,          // gatherSample bundles
    TRACEREQUEST_OCCLUSION,       // CIrradianceSampler::sample, occlusion()
    TRACEREQUEST_INDIRECTDIFFUSE, // CIrradianceSampler::sample, indirectdiffuse()
};
struct CTraceRequestReport {
        int kind;          // ETraceRequestKind
        const char *label; // The ray label (may be nullptr)
        int bundleDepth;   // The bundle's transparency depth (0 for a probe ray)
        int pathDepth;     // The context's current ray depth
        int numRays;       // The rays of the request
        CRay *const *rays; // They, not yet traced
};
typedef void (*CTraceRequestObserver)(const CTraceRequestReport &);

///////////////////////////////////////////////////////////////////////
// Class				:	CRayBundle
// Description			:	Encapsulates a bundle of rays
// Comments				:
class CRayBundle {
    public:
        int numRays;                 // The number of rays to trace
        CRay **rays;                 // The array of rays to trace
        const char *label;           // The label of these rays
        int last;                    // The last transparent ray
        int depth;                   // The transparency depth of the bundle
        CShaderInstance *postShader = nullptr; // The volume shader of the segments these rays travel (spec 056); null: none

        virtual ~CRayBundle() = default;
        virtual int postTraceAction() = 0;                  // The function to be called after the rays are traced
        virtual void postShade(int, CRay **, float **) = 0; // The function that's called with the shade results
        virtual void postShade(int, CRay **) = 0;           // The function that's called with the rays that don't intersect anything
        virtual void post() = 0;                            // The function that's called after each pass

        // The distance a ray that survived a pass (the bundle kept it in rays[]) is continued to: the hider sets the
        // continued ray's t to this, with tmin just past the hit. The default is no limit; a bundle whose rays have an
        // end point of their own (a transmission ray ends at its light or maxdist) answers with it, so the continued
        // ray cannot find occluders beyond it (GitHub #153).
        virtual float continuationLimit(const CRay *) const { return C_INFINITY; }
};

///////////////////////////////////////////////////////////////////////
// Class				:	LightingGate
// Description			:	Closes the lighting gate (CShadingState::lightingSuppressed) for the scope it brackets, on every exit from it
// Comments				:	Spec 035 made it for a `closures` surface step; spec 034 moved it here for the nodes of a shader group, which always run behind it
//							(a node sees no light, FR-007). It saves the state it found and restores that, so a node run inside a step that already closed the
//							gate leaves it closed (nesting-safe, K-3). With `close` false it does nothing.
namespace openrender::shading {
    class CShaderNetwork; // shaderNetwork.h

    class LightingGate {
        public:
            LightingGate(CShadingState *state, bool close) : state_(state), closed_(close), previous_(state->lightingSuppressed) {
                if (closed_)
                    state_->lightingSuppressed = 1;
            }
            ~LightingGate() {
                if (closed_)
                    state_->lightingSuppressed = previous_;
            }
            LightingGate(const LightingGate &) = delete;
            LightingGate &operator=(const LightingGate &) = delete;

        private:
            CShadingState *state_;
            bool closed_;
            int previous_;
    };
} // namespace openrender::shading

///////////////////////////////////////////////////////////////////////
// Class				:	TObjectHash
// Description			:	Holds an object hash root
// Comments				:
typedef struct TObjectHash {
        CSurface *object;
        CRay *rays;
        int numRays;
        TObjectHash *next;
        TObjectHash *shadeNext;
} TObjectHash;

///////////////////////////////////////////////////////////////////////
// Class				:	SPublishedCounts
// Description			:	The counts a light is entered with (GitHub #100). A light reads them from the shading state when it starts (the interpreter at execute(),
//							the JIT through op_entry_counts), so they are published for the run of the lights and the state's own are put back afterwards: a count
//							left behind would be read by the next light that runs from a place that publishes nothing.
// Comments				:	Not copyable and not movable. (Moved here unchanged from shading.cpp, spec 041, so that CShadingContext::LightRunScope can own one.)
struct SPublishedCounts {
        CShadingState *ss;
        int savedActive, savedPassive;
        SPublishedCounts(CShadingState *state, int active, int passive) : ss(state), savedActive(state->numActive), savedPassive(state->numPassive) {
            ss->numActive = active;
            ss->numPassive = passive;
        }
        ~SPublishedCounts() {
            ss->numActive = savedActive;
            ss->numPassive = savedPassive;
        }
        SPublishedCounts(const SPublishedCounts &) = delete;
        SPublishedCounts &operator=(const SPublishedCounts &) = delete;
};

// The photon estimator a shaded object's attributes carry by default (CAttributes::photonEstimator, attributes.cpp): what photonmap()
// uses when it is called with no object and no "estimator" parameter (the imager, GitHub #146), in both backends.
constexpr int kDefaultPhotonEstimator = 100;

///////////////////////////////////////////////////////////////////////
// Class				:	CShadingContext
// Description			:	Holds thread specific stuff
// Comments				:
class CShadingContext final {
    public:
        // An optional parameter list as a JIT call site passes it (GitHub #55):
        // pair i is names[i] with its value at values[i], steps[i] bytes per
        // item, varying when isVarying[i] is set (then values[i] holds one item
        // per vertex). The arrays may be null when numPairs is 0.
        struct TJitParamList {
                const char *const *names;
                void *const *values;
                const int *steps;
                const int *isVarying;
                int numPairs;
        };

        // Test hook, null in production (see CPointKeyReport). Set only by tests.
        static CPointKeyObserver pointKeyObserver;
        static CPointDisplacedObserver pointDisplacedObserver; // Test hook, null in production
        static CTraceRequestObserver traceRequestObserver;     // Test hook, null in production; set only by tests (spec 026)
        static CShadeBatchObserver shadeBatchObserver;         // Test hook, null in production; set only by tests (spec 029)

        explicit CShadingContext(int thread);
        ~CShadingContext();

        // The photon pass's hooks into illuminate() and solar() (spec 029, illuminationHook.h): installed by the hider
        // that owns this context, none by default. The interpreter's macros and the JIT call it only while
        // rendererIlluminationHook() is true; with no hook installed those calls do nothing.
        void setIlluminationHook(openrender::shading::IIlluminationHook *hook) { illuminationHookObject = hook; }
        openrender::shading::IIlluminationHook *illuminationHook() const { return illuminationHookObject; }
        bool rendererIlluminationHook() const;

        // The vertex memory this context has allocated, read-only (for tests and the hiders' statistics)
        int vertexMemoryInUse() const { return vertexMemory; }

        // The current shading state
        CShadingState *currentShadingState;

        // The sampling configuration of the frame (spec 039): immutable for the
        // frame, set by the renderer core when it creates the context. Hiders and
        // shading read this member and never a renderer symbol.
        void setSamplingConfig(const openrender::sampling::CSamplingConfig &c) {
            sampling = c;
            camera = openrender::sampling::cameraSeeds(c);
        }
        const openrender::sampling::CSamplingConfig &samplingConfig() const { return sampling; }
        // The frame's camera seeds, computed once per frame (spec 039, T122)
        const openrender::sampling::CameraSeeds &cameraSeeds() const { return camera; }

        // Shade points on a surface
        // Shade a batch: `globals` describes it (per-batch fields only on input, shaderGlobals.h), `source` samples the primitive
        void shade(const openrender::shading::ShaderGlobals &globals, openrender::shading::IPointSource &source);
        // The shaded object: the opaque surface (for the observers' reports), its handle (objectHandle()) and its attributes
        // (objectAttributes() and every attribute read in Shading) of the current state, set together. The producer passes the
        // CObject * upcast as the handle, the value the renderer's services cast back.
        void setShadedObject(const CSurface *surface, openrender::shading::ObjectHandle handle, const CAttributes *attributes) {
            currentShadingState->currentSurface = surface;
            currentShadingState->currentObject = handle;
            currentShadingState->currentAttributes = attributes;
        }
        void fillPointKeys(const CSurface *, uint64_t stableId, EShadingDim, bool report = true); // Give the points about to be shaded their sample identities (spec 039)
        // Volume shader segments (spec 056, research R2, contracts/segment-step.md): run `volume` once per ray segment on the
        // spawning surface `spawn`. Ray i's segment starts at segStart[i] and ends at segEnd[i] along its direction; a segEnd of
        // C_INFINITY means "the world bound's exit" (a ray that never enters the bound, an empty bound or no services gives a zero
        // length segment, so I is always finite). The step derives P = from + end * dir and I = (end - start) * dir itself, runs in a
        // 0-D state at the current ray depth with the spawning surface as the shaded object, and takes Ci and Oi (3 floats per
        // point) in and out. Any n >= 0: the points are shaded in chunks of at most maxGridSize().
        void shadeVolumeSegments(CShaderInstance *volume, const CSegmentSpawn &spawn, int n, CRay *const *rays, const float *segStart, const float *segEnd, float *Ci, float *Oi);
        // Execute a shader instance (public for RSLShading::shade() in libshader): the dispatcher. The instance's description names the
        // backend that runs it (shaderBackend.h); every caller passes the instance it has, an RSL instance converting implicitly.
        void execute(CShaderInstance *, float **);
        // The interpreter's loop: runs the bytecode of an .rslo instance (the interpreter backend's execute). No JIT code lives here.
        void interpret(CProgrammableShaderInstance *, float **);
        // Spec 034 (contracts/shader-group.md "Run"): run the nodes of a shader group's network for the current batch, in dependency order, each behind the
        // lighting gate and over a composite copy of the standard globals, and copy each node's outputs into the parameters they feed (a node's, or the
        // group's terminal's in `terminalLocals`, null for a network with no terminal). Returns the node locals of every layer, valid until the memory
        // checkpoint of shade() is released. The caller then runs the terminal.
        float ***runShaderNetwork(const openrender::shading::CShaderNetwork &network, float **terminalLocals);

        // ---- Tracing (spec 029): the context traces nothing itself. The hider that owns it is its tracer (an ITracer, tracer.h) and
        // installs itself here; the trace calls of the shading builtins reach it through libshader::traceRay/traceBundle.
        void setTracer(openrender::shading::ITracer *tracer) { tracerObject = tracer; }
        // The owner's tracer, nullptr if none (the services' tracer() is the fallback of libshader::traceRay, not of this accessor)
        openrender::shading::ITracer *tracer() const { return tracerObject; }

        // ---- The irradiance sampler (spec 032): how libshader::irradianceLookup computes a new sample on a cache miss. The hider
        // that owns the context installs one (the cache itself is passive storage and samples nothing); the process-wide default
        // is the fallback for a context with none.
        // The area-light sampler of the hider that owns this context (spec 057, services 2.6.0), installed only when the frame has
        // a bound light; nullptr (the default, and the imager's and every double's context) runs every light as a classic light.
        void setAreaLightSampler(openrender::shading::IAreaLightSampler *sampler) { areaLightSamplerObject = sampler; }
        openrender::shading::IAreaLightSampler *areaLightSampler() const { return areaLightSamplerObject; }

        // ---- The light service (spec 041, contracts/light-service.md "Installation"): the service of the hider that owns this context (nullptr for a double's and the
        // imager's), and the frame's lights the renderer core sets on every context between building them and joining the render threads (nullptr outside that window).
        // Both are plain pointers: nothing is read, drawn or allocated until a consumer calls the service.
        void setLightService(openrender::shading::CLightService *service) { lightServiceObject = service; }
        openrender::shading::CLightService *lightService() const { return lightServiceObject; }
        void setLightFrame(const openrender::shading::LightFrame *frame) { lightFrameObject = frame; }
        const openrender::shading::LightFrame *lightFrame() const { return lightFrameObject; }

        void setIrradianceSampler(openrender::shading::IIrradianceSampler *sampler) { irradianceSamplerObject = sampler; }
        openrender::shading::IIrradianceSampler *irradianceSampler() const { return irradianceSamplerObject; }
        static void setDefaultIrradianceSampler(openrender::shading::IIrradianceSampler *sampler) { s_defaultIrradianceSampler = sampler; }
        static openrender::shading::IIrradianceSampler *defaultIrradianceSampler() { return s_defaultIrradianceSampler; }
        bool irradianceSamplerWarned = false; // libshader::irradianceLookup has reported that no sampler is installed

        // ---- The closure surface step (spec 035). The consumer the trees of a `both`/`closures` batch are handed to (spec 042's integrator
        // installs one per frame, a test the process default; the lookup is the context's, then the default, then none) and the per-frame
        // closure object the renderer core sets in beginFrame() (null for a context with none: scene mode Unset).
        void setClosureConsumer(openrender::shading::IClosureConsumer *consumer) { closureConsumerObject = consumer; }
        openrender::shading::IClosureConsumer *ownClosureConsumer() const { return closureConsumerObject; } // spec 042: the context's own, for a guard that restores it
        openrender::shading::IClosureConsumer *closureConsumer() const {
            if (closureConsumerObject != nullptr)
                return closureConsumerObject;
            return s_frameClosureConsumer != nullptr ? s_frameClosureConsumer : s_defaultClosureConsumer;
        }
        // Spec 042 (FR-050): the frame's consumer, between the context's own and the process default. The core installs it in beginFrame() and removes it in endFrame(), on the main thread
        // while no render thread runs; with none installed every lookup is what it was.
        static void setFrameClosureConsumer(openrender::shading::IClosureConsumer *consumer) { s_frameClosureConsumer = consumer; }
        static openrender::shading::IClosureConsumer *frameClosureConsumer() { return s_frameClosureConsumer; }
        static void setDefaultClosureConsumer(openrender::shading::IClosureConsumer *consumer) { s_defaultClosureConsumer = consumer; }
        static openrender::shading::IClosureConsumer *defaultClosureConsumer() { return s_defaultClosureConsumer; } // what usedShaderParameters() reads (a Bxdf adds Cs and Os)
        void setClosureFrame(const openrender::shading::ClosureFrame *frame) { closureFrameObject = frame; }
        const openrender::shading::ClosureFrame *closureFrame() const { return closureFrameObject; }
        // The lighting gate (FR-019): true while the surface that is shading is a `closures` one. Read by the four funnels of closuremode.md
        // (iterateLights, the three ambient sites, irradianceLookup, gatherHeaderBegin) and by nothing else.
        bool lightingGateClosed() const { return currentShadingState != nullptr && currentShadingState->lightingSuppressed != 0; }

        // The ray level (FR-017): the one public way to go one ray level deeper, and the one place the depth rule is applied.
        struct CRayLevel { // what leaveRayLevel() restores
                CShadingState *savedState;
                const char *savedLabel;
        };
        // If rayDepth() < maxRayDepth: depth + 1, the bundle's label, a fresh state from the free list (newState() when it is empty)
        // carrying the bundle's post shader; returns true. Otherwise changes nothing and returns false: the caller makes the miss
        // call bundle.postShade(numRays, rays).
        bool enterRayLevel(const CRayBundle &bundle, int maxRayDepth, CRayLevel &saved);
        // Depth - 1, the state back on the free list, the label and the state restored
        void leaveRayLevel(const CRayLevel &saved);
        int rayDepth() const { return currentRayDepth; }
        bool inShadowRay() const { return inShadow != FALSE; }
        // The per-thread object hash the owner's trace groups rays with: SHADING_OBJECT_CACHE_SIZE entries, allocated and filled by
        // the constructor (GitHub #53). An empty entry's object is (CSurface *)this of the context.
        TObjectHash *objectHash() { return traceObjectHash; }
        void countTracedRay() { ++numTracedRays; }
        int tracedRays() const { return numTracedRays; }

        // Report a trace request to traceRequestObserver. Callers test the observer for null first, so nothing is built in production.
        void reportTraceRequest(int kind, const char *label, int bundleDepth, int numRays, CRay *const *rays) const;

        // The shaded object as an opaque handle (spec 026): the one place the shading context turns its current object
        // into the handle the services take. Null when there is no object (the imager, a bare execution). Defined out of
        // line in shading.cpp, which keeps object.h. Introduced in services version 2.0.0.
        openrender::shading::ObjectHandle objectHandle() const;
        // The shaded object's attributes, null when there is no current object (the imager, a bare execution). It exists so that
        // execute.cpp and executeMisc.cpp read them without CSurface's complete type; the consumers on the trace path take built-in
        // defaults when it is null (FR-027)
        const CAttributes *objectAttributes() const;
        // Records an object as the offending object, through the services (a no-op without them): what a shader error does before it
        // reports (execute.cpp, scripterror). Public since spec 029 (F13): the context is final, so a test can no longer derive from it
        // to reach this accessor.
        void rendererSetOffendingObject(openrender::shading::ObjectHandle object);

        // A shader instance (the executing shader, or a light) as an opaque handle. Null stays null.
        static openrender::shading::ShaderHandle shaderHandle(const CShaderInstance *instance) { return openrender::shading::ShaderHandle{instance}; }

        // gather()/gatherElse/gatherEnd shared computation, called from both the .rslo
        // interpreter (giOpcodes.h) and the LLVM JIT op_gather_* wrappers (rslOps.cpp).
        // Each returns true iff the caller should take its bytecode jmp/branch.
        bool gatherSample(CGatherBundle *lastGather, int *tags, int &numActive, int &numPassive, const float *normalN, const float *time);
        bool gatherElseFlip(int *&tags, int &numActive, int &numPassive);
        bool gatherEndAdvance(CGatherBundle *&lastGather, int *&tags, int &numActive, int &numPassive);

        // The pass count of a gather (GitHub #541): its value at the first active point. The operand is the varying temporary the compiler makes under the
        // enclosing branch's mask, so element 0 holds the count only when point 0 is active. `stride` is 0 for a uniform operand, 1 (or the JIT's step) for a
        // varying one; with no active point, or no tags (numVertices 0), element 0. The interpreter and the JIT both resolve the count here.
        static float gatherSamplesCount(const float *samples, int stride, const int *tags, int numVertices) {
            for (int i = 0; i < numVertices; i++)
                if (tags[i] == 0)
                    return samples[(size_t)i * stride];
            return samples[0];
        }

        // gatherHeader() shared setup, called from both the .rslo interpreter
        // (giFunctions.h GATHERHEADEREXPR_PRE) and the LLVM JIT op_gatherHeader
        // wrapper (rslOps.cpp). Byte-faithful transcription of the PRE macro's
        // computation, excluding the operand()-based output-variable binding,
        // which is bytecode-specific and stays in the interpreter macro. The
        // caller fills in the returned bundle's outputs/nonShadeOutputs arrays.
        CGatherBundle *gatherHeaderBegin(const CGatherLookup *lookup, const float *P, float samplesCount, float *&dPduOut, float *&dPdvOut, const char *category = nullptr);

        // gatherHeader() per-vertex ray setup, called from both the interpreter
        // (giFunctions.h GATHERHEADEREXPR) and the LLVM JIT op_gatherHeader
        // wrapper. Byte-faithful transcription of the EXPR macro body,
        // excluding plReady() (PL-cache/bytecode-specific, stays in the caller).
        void gatherHeaderRay(CGatherRay *ray, const float *P, const float *D, float sampleConeVal, float *dPdu, float *dPdv, float duVal, float dvVal, int vertex = 0, uint32_t *counts = nullptr, unsigned callSite = 0, uint32_t samplesPerCall = 1);

        // ---------------------------------------------------------------------
        // Spec 039: where the random numbers of a stochastic call come from.
        //
        // Every draw comes from the sampler's sub-stream of (point, shader, call
        // site, occurrence, ray depth), so a call's values do not depend on what
        // other calls drew, on the thread, or on the shading backend
        // (contracts/shading-runtime.md, research R3.5-R3.10). The context has no
        // generator of its own (Phase 9 deleted the Mersenne Twister and the
        // CSobol members).
        // ---------------------------------------------------------------------

        // The sub-stream of the stochastic call at `callSite` for the shading point
        // `vertex` (-1: the invocation-level key, for a uniform call), consuming one
        // occurrence. Only the real, active vertices of a call count: a derivative-
        // offset tail vertex shares its real vertex's occurrence, so Du() of a draw
        // is 0. `counts` is drawCounters(callSite).
        // `pointOut` and `occurrenceOut`, when given, receive the point's key and the
        // occurrence, for the child keys of the rays the call spawns.
        openrender::sampling::SubstreamKey drawSubstream(int vertex, uint32_t *counts, unsigned callSite, uint32_t samplesPerCall,
                                                         openrender::sampling::SampleKey *pointOut = nullptr, uint32_t *occurrenceOut = nullptr);
        // The occurrence counters of the current shader's call site (one per real
        // vertex, and one for the uniform key).
        uint32_t *drawCounters(unsigned callSite);

        // random()/urandom(): n values (1 or 3) for one shading point.
        inline void drawRandom(int vertex, uint32_t *counts, unsigned callSite, float *res, int n) { keyedRandom(vertex, counts, callSite, res, n); }

        // Start a new batch of draws on the current shading state: every call site is back
        // at occurrence 0. fillPointKeys() does it for a shading call; a hider that fills
        // pointKeys itself (the photon hider) calls it for each batch.
        void resetDrawOccurrences();

        // A cursor for code that has no way to carry a sub-stream (the irradiance
        // and radiance caches): bindDraws() points it at a stochastic call's
        // sub-stream, drawNext() takes the next dimension of it.
        void bindDraws(int vertex, uint32_t *counts, unsigned callSite, uint32_t samplesPerCall);
        inline float drawNext() { return keyedNext(); }
        // Two and four values at once, for the stratified filter samples of the texture lookups
        inline void drawNext2(float *r) {
            r[0] = keyedNext();
            r[1] = keyedNext();
        }
        inline void drawNext4(float *r) {
            for (int k = 0; k < 4; k++)
                r[k] = keyedNext();
        }
        // The sub-stream bindDraws() bound for the call in progress (a copy of it is the key of what the call produces, spec 040)
        const openrender::sampling::SubstreamKey &boundDraws() const { return drawCursor; }
        // Test observers (spec 041, Phase 10): the draw dimension the next keyed draw takes, and how many states the free list holds; an emission run puts both back as it found them
        uint32_t boundDrawDimension() const { return drawCursorDim; }
        int freeStateCount() const {
            int count = 0;
            for (const CShadingState *s = freeStates; s != nullptr; s = s->next)
                ++count;
            return count;
        }

        // Point `sample` of the pair `pair` of the sub-stream bindDraws() bound: the
        // hemisphere of the irradiance cache, drawn by sample index as trace() draws its
        // rays (spec 039, T076c).
        inline openrender::sampling::Sample2D drawBound2D(uint32_t pair, uint32_t sample) const {
            return openrender::sampling::drawAt2D(sampling.backend, drawCursor, pair, sample);
        }

        // The option block of a texture lookup (spec 027, FR-003): the scratch's texture and
        // trace parameters and the position in the sub-stream bindDraws() bound. The caller
        // passes it to the texture system by reference and hands it back to commitTextureDraws()
        // so the draws the lookup made advance the shader's stream (FR-005).
        TextureOpt textureOptions() const;
        void commitTextureDraws(const TextureOpt &opt) { drawCursorDim = opt.stream.dim; }

        // An environment lookup in the way the irradiance integration makes it: four directions,
        // a colour result, the "fill" value when there is no handle or no texture system.
        void lookupEnvironment(TextureHandle *environment, float *result, const float *D0, const float *D1, const float *D2, const float *D3);

        // The draws of a ray sample: four jitter values (origin, then direction),
        // a direction in a cone, and a time. A location that no call bound (`sub`
        // null) draws from a fixed sub-stream, as an unbound draw cursor does.
        static const openrender::sampling::SubstreamKey &raySub(const openrender::sampling::SubstreamKey *sub) {
            static const openrender::sampling::SubstreamKey unbound{0, 0};
            return sub != nullptr ? *sub : unbound;
        }
        // A ray call's draw of dimension `dim` at `sample`: get2D()/get1D(), with the Sobol seeds
        // of (sub-stream, dimension) kept across the call's samples (spec 039, T114).
        inline const openrender::sampling::detail::DimSeeds &raySeeds(const openrender::sampling::SubstreamKey &k, uint32_t dim, uint32_t salt) {
            RaySeedEntry &e = raySeedCache[dim];
            if (!e.valid || e.seedHash != k.seedHash) {
                e.seedHash = k.seedHash;
                e.seeds = openrender::sampling::detail::dimSeedsFast(k.seedHash, dim, salt);
                e.valid = true;
            }
            return e.seeds;
        }
        inline openrender::sampling::Sample2D rayDraw2D(const openrender::sampling::SubstreamKey &k, uint32_t dim, uint32_t sample) {
            if (sampling.backend == openrender::sampling::Backend::Sobol)
                return openrender::sampling::detail::sobolGet2DSeeded(raySeeds(k, dim, openrender::sampling::detail::kSalt2D), openrender::sampling::indexAt(k, sample));
            return openrender::sampling::drawAt2D(sampling.backend, k, dim, sample);
        }
        inline float rayDraw1D(const openrender::sampling::SubstreamKey &k, uint32_t dim, uint32_t sample) {
            if (sampling.backend == openrender::sampling::Backend::Sobol)
                return openrender::sampling::detail::sobolGet1DSeeded(raySeeds(k, dim, openrender::sampling::detail::kSalt1D), openrender::sampling::indexAt(k, sample));
            return openrender::sampling::drawAt1D(sampling.backend, k, dim, sample);
        }
        inline void drawJitter4(const openrender::sampling::SubstreamKey *sub, int sample, float *out) {
            const openrender::sampling::Sample2D a = rayDraw2D(raySub(sub), 0, (uint32_t)sample);
            const openrender::sampling::Sample2D b = rayDraw2D(raySub(sub), 1, (uint32_t)sample);
            out[0] = a.u;
            out[1] = a.v;
            out[2] = b.u;
            out[3] = b.v;
        }
        inline void drawCone(const openrender::sampling::SubstreamKey *sub, int sample, float *R, const float *Z, float theta, bool cosine) {
            const openrender::sampling::Sample2D xi = rayDraw2D(raySub(sub), 2, (uint32_t)sample);
            if (cosine)
                sampleCosineHemisphere(R, Z, theta, xi);
            else
                sampleHemisphere(R, Z, theta, xi);
        }
        // The camera-importance stand-in of a ray that has none (every ray but a primary one):
        // drawn from the ray's own key, so it does not depend on what else was traced.
        inline float rayImportance(const openrender::sampling::SampleKey &key, uint16_t depth) {
            return openrender::sampling::drawAt1D(sampling.backend, openrender::sampling::substream(key, 0x1A9Full, 0, 0, depth, 1), 0, 0);
        }
        inline float drawTime(const openrender::sampling::SubstreamKey *sub, int sample) {
            return rayDraw1D(raySub(sub), 3, (uint32_t)sample);
        }

        // Shading state management functions
        void updateState();                // Add a variable into the shading state
        // A library that creates and frees shader instances while this context lives (spec 052, libRSLShade) must tell the context which
        // instances are gone: the parameter-list lookups (plHash, jitPlHash: the texture handle, the bound parameters), the last shader key and the
        // shader-key cache are keyed by the instance's ADDRESS, and a new instance made at a freed one's address would take its stale entries.
        // The renderer frees no instance while its contexts live and never calls this. Not for a context that is running a shade() call
        void forgetShaderInstances(const void *const *instances, size_t count);
        // The same for every instance: all the lookups, the last shader key and the whole shader-key cache (a context that has fallen too far behind the library's list of retired instances)
        void forgetAllShaderInstances();
        CShadingState *newState();         // Allocate a new shading state (nullptr without usable services)
        void freeState(CShadingState *);   // Destroy a shading state
        void deleteState(CShadingState *); // Delete a shading state
        void *saveState();                 // Save the shading state
        void restoreState(void *state);    // Restore a saved shading state

        // Memory from which we allocate the temp thread stuff
        CMemPage *threadMemory;

        // The current bucket we're processing in this thread
        int currentXBucket, currentYBucket;

        const int thread; // The thread number for this context

        int numIndirectDiffuseRays;
        int numIndirectDiffuseSamples;
        int numOcclusionRays;
        int numOcclusionSamples;
        int numIndirectDiffusePhotonmapLookups;

        // Install the process-wide renderer services (nullptr uninstalls them). The
        // renderer installs its own in CRenderer::beginRenderer() and removes them in
        // endRenderer(), i.e. for one RiBegin/RiEnd session.
        //
        // A context can be constructed and destroyed with no services installed, and
        // the routed lookups (serviceLookup.h) then return not-found. A shading state
        // cannot: newState() needs services whose global-variable table holds at
        // least the built-in globals (VARIABLE_P .. VARIABLE_CONSTANTWIDTH) and whose
        // maxGridSize() is positive, because the interpreter and the JIT index those
        // slots with no bounds check. Without them newState() reports a diagnostic
        // (CODE_NOTSTARTED once with no services, CODE_CONSISTENCY for an
        // inconsistent table) and returns nullptr, and updateState() leaves
        // currentShadingState NULL (GitHub #59).
        static void setDefaultServices(CRendererServices *svc) { s_defaultServices = svc; }

        // Returns the default services (for callers without an active context): the calling thread's override when one is installed
        // (installThreadServices, below), else the process-wide default.
        static CRendererServices *defaultServices();

        // Install `svc` as the services of THIS thread (spec 052, E1): newState(), getServices() and every load- or bind-time lookup
        // of the engine (libshader::lookupVariable, lookupDSO, bindCoordinateSystem ...) read defaultServices(), so on this thread they
        // reach `svc` and on every other thread nothing changes. Returns the thread's previous override (nullptr when it had none), so a
        // caller restores it on every exit (an RAII guard, an exception included); nullptr removes the override and the process default
        // is visible again on this thread. The shading runtime library installs its session's services around each call; the renderer
        // never calls it, so its behaviour is unchanged. The setter above stays the process-wide one.
        static CRendererServices *installThreadServices(CRendererServices *svc);

        // Returns services for the current state, falling back to the default singleton.
        // Called by rslBuiltins/rslOps so they do not depend on CRenderer directly.
        CRendererServices *getServices() const {
            if (currentShadingState && currentShadingState->services)
                return currentShadingState->services;
            return defaultServices();
        }

        // ---> Query wrappers (used by rslBuiltins / JIT runtime)
        // With the QueryType the caller's destination expects (spec 026: the services refuse a stored value that
        // cannot be copied safely into it, FR-026). The two-argument forms keep the callers that exist: a float
        // destination asks Float, a string destination asks String.
        int queryAttribute(void *dest, const char *name, openrender::shading::QueryType expected, size_t destBytes = 0) { return attributes(dest, name, nullptr, nullptr, expected, destBytes); }
        int queryOption(void *dest, const char *name, openrender::shading::QueryType expected, size_t destBytes = 0) { return options(dest, name, nullptr, nullptr, expected, destBytes); }
        int queryRendererInfo(void *dest, const char *name, openrender::shading::QueryType expected, size_t destBytes = 0) { return rendererInfo(dest, name, nullptr, nullptr, expected, destBytes); }
        int queryAttribute(float *dest, const char *name) { return queryAttribute(dest, name, openrender::shading::QueryType::Float); }
        int queryOption(float *dest, const char *name) { return queryOption(dest, name, openrender::shading::QueryType::Float); }
        int queryRendererInfo(float *dest, const char *name) { return queryRendererInfo(dest, name, openrender::shading::QueryType::Float); }
        int queryAttribute(const char **dest, const char *name) { return queryAttribute(dest, name, openrender::shading::QueryType::String); }
        int queryOption(const char **dest, const char *name) { return queryOption(dest, name, openrender::shading::QueryType::String); }
        int queryRendererInfo(const char **dest, const char *name) { return queryRendererInfo(dest, name, openrender::shading::QueryType::String); }

        // ---> Lighting batch operations for JIT path (same semantics as interpreter)
        void callAmbient(float *result);
        void callDiffuse(float *result, const float *Nf, int nfStep = 3);
        void callDiffuseCone(float *result, const float *P, int pStep, const float *N, int nStep, const float *angle, int angleStep);
        void callSpecular(float *result, const float *Nf, int nfStep, const float *V, int vStep, const float *roughness, int roughnessStep);
        void callPhong(float *result, const float *Nf, int nfStep, const float *V, int vStep, const float *size, int sizeStep);

        // ---> Converged light-iteration entry point (used by call* above and by the
        // interpreter's runLights/runCategoryLights macro wrappers in execute.cpp)
        void iterateLights(const float *lP, const float *lN, const float *lT, int numVertices, int *tags, int &numActive, int &numPassive, int inShadow, float **varying, CShaderInstance *cInstance);
        void iterateLights(const float *lP, const float *lN, const float *lT, int numVertices, int *tags, int &numActive, int &numPassive, int saveCat, int inShadow, float **varying, CShaderInstance *cInstance);

        // ---- The classic adapter's run (spec 041, contracts/classic-adapter.md "serviceRunClassicLight"): one classic light over a reference batch, for the light service. The
        // entries it pushed are in execution order and live in the thread arena (saveLighting allocates them there): they are valid until the ClassicLightRun is destroyed, which gives
        // the arena back to the mark taken before the run, so a service that answers thousands of samples in one shading call never grows the arena. A caller copies what it needs
        // into its own storage first and allocates nothing from threadMemory while it holds one. The shading state is exactly the one before the call (restoreLightRun).
        struct ClassicLightRun {
                bool available = false;                    // false: no shading state, or ref.n is not the state's numVertices (the service answers UNAVAILABLE)
                std::vector<const CShadedLight *> entries; // one per execution of an illuminate or solar construct that ended with an active point
                ClassicLightRun() = default;
                ClassicLightRun(const ClassicLightRun &) = delete;
                ClassicLightRun &operator=(const ClassicLightRun &) = delete;
                ClassicLightRun(ClassicLightRun &&other) noexcept { *this = std::move(other); }
                ClassicLightRun &operator=(ClassicLightRun &&other) noexcept {
                    if (this != &other) {
                        release();
                        available = other.available;
                        entries = std::move(other.entries);
                        owner = other.owner;
                        mark = other.mark;
                        other.owner = nullptr;
                        other.available = false;
                    }
                    return *this;
                }
                ~ClassicLightRun() { release(); }

                // set by serviceRunClassicLight (no friend: the shading context's only friend is CProgrammableShaderInstance, ShadingScope_Greps S1c)
                CShadingContext *owner = nullptr; // non-null while the arena mark is held
                TMemCheckpoint mark{};
                void release();
        };
        ClassicLightRun serviceRunClassicLight(CShaderInstance *light, const OrLightRefBatch &ref);

        // ---- The bound classic light's direct sample (spec 041, contracts/classic-adapter.md "serviceSampleBoundLight"): ONE iteration of iterateBoundAreaLight's loop with the CALLER's
        // draws, for the light service. It applies no V / (n pdfA) and probes no visibility; it returns the shader's own Cl (its emitter cosine and 1 / r^2 inside it, FR-020) and the
        // emitter point's nine light-surface globals. The moving defaults and the emitter points are read at ref.time. iterateBoundAreaLight is not touched.
        struct BoundLightSample {
                bool available = false;                       // false: no state, a batch that is not the state's, or no area-light sampler
                int n = 0;
                std::vector<float> Cl, Ol, pdfA;              // 3 n, 3 n and n: the light's Cl and Ol, and the density by area of each emitter point (0: no point)
                std::vector<int> tags;                        // n: non-zero where the light's own cone culled the point (or the construct left nothing)
                std::vector<float> P, N, Ng, dPdu, dPdv, uvst; // the nine globals of the emitter points: 3 n each for the vectors, 4 n for (u, v, s, t)
        };
        // Spec 042 (light ABI 1.1.0, evalDirect): with `given` non-null the emitter points are the caller's (found along the receiver's directions by IAreaLightSampler::intersectEmitters)
        // instead of drawn from (u1, u2), which are not read then: given[i] is the point where hit[i] is non-zero, a ray that missed has pdfA 0 and no point; the rest of the run is the same.
        BoundLightSample serviceSampleBoundLight(CShaderInstance *light, const openrender::shading::AreaLightInfo &info, const OrLightRefBatch &ref, const float *u1, const float *u2,
                                                 const OrLightPoint *given = nullptr, const uint8_t *hit = nullptr);

        // ---- The bound classic light's emission (spec 041, Phase 10, contracts/classic-adapter.md "The state an emission run uses"): Cl, per sample, of `light` at points[i] toward dir[i] with the
        // receiver at unit distance (Ps = P + dir), the shader run 0-D in a state of its own, inside a shading call or outside any. The sample's key and time are the caller's (keys[i] is the
        // subpath root; the point key of sample i is that key alone, never its position in the chunk). Cl is the SUM over the entries that keep the point (as serviceSampleBoundLight); `kept`
        // (optional) says per sample whether any entry did. The current state, inShadow, the draw cursor and its dimension are what they were on every exit. Returns false (UNAVAILABLE) with no
        // sampler, no frame attributes, no services, or the illumination hook on.
        // The key of a light as the sampling keys name it (sampling-keys.md: mix(shader name, instance key)), the `lightKey` of the bound light's photon-site position draws
        static uint64_t boundLightKey(CShaderInstance *light);
        bool serviceEmitBoundLight(CShaderInstance *light, const openrender::shading::LightFrame &frame, int n, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys,
                                   float *Cl, uint8_t *kept = nullptr);

        // ---- The sample-point scope (spec 042, FR-051, contracts/consumer-and-scope.md section 4): a 0-D state of its own over the n points of a SamplePointBatch, current for the
        // scope's life, so the light service answers for the points (a classic light runs over them as illuminance would, with the points' keys and the batch's times, the lighting
        // gate open) and a probe traced from inside shades in a state of its own. On every exit, exceptions included, the previous state, inShadow, the draw cursor and the free list
        // are what they were and the thread arena is back where it was. Built in place, never copied; scopes nest.
        class SamplePointScope {
            public:
                SamplePointScope(CShadingContext &context, const openrender::shading::SamplePointBatch &batch);
                ~SamplePointScope();
                SamplePointScope(const SamplePointScope &) = delete;
                SamplePointScope &operator=(const SamplePointScope &) = delete;

                // False when the batch was refused (n outside 1 .. maxGridSize, no keys, or no state could be made): nothing was entered and the scope does nothing
                bool entered() const { return ss_ != nullptr; }

                // The shaded object's atmosphere shader over the n points on the caller's staged colour and opacity (stride 3, n entries), the result written back; camera rays only
                // (rayDepth() == 0, as shade()), L, Cl and Ol zeroed first, a no-op with none bound
                void runAtmosphere(float *Ci, float *Oi);

            private:
                CShadingContext &context_;
                CShadingState *saved_;
                CShadingState *ss_ = nullptr;
                int savedInShadow_;
                openrender::sampling::SubstreamKey savedCursor_;
                uint32_t savedCursorDim_;
                const CAttributes *attributes_;
                int n_ = 0;
                TMemCheckpoint stateMemory_ = {}, threadMemory_ = {}; // the arenas as they were when the scope began (a scope is not a lexical block: memSave/memRestore)
        };

        // ---> JIT per-vertex prepare helpers (called from rslBuiltins C wrappers)
        void prepareAmbient();
        void prepareDiffuse();
        void setupIlluminance(float *P, float *N, float angle, int numVertices, int *tags);

        // ---> JIT illuminate/endilluminate (light shaders with LLVM .slo path)
        // jitIlluminateBegin: compute L = Ps - from for each active vertex, gate
        //   vertices outside the cone by incrementing their tag (mark passive).
        //   from[sf*i] is the light position (sf=0 for uniform, 3 for varying).
        void jitIlluminateBegin(const float *from, int sf, int *tags, int n, int *numActive, int *numPassive);
        // jitIlluminate3Begin: ILLUMINATE3 form — spotlight cone + back-face gate.
        //   L = Ps - from; gates if dot(axis,L) < cos(angle)*|L| (cone) or back-facing.
        void jitIlluminate3Begin(const float *from, int sf, const float *axis, int sa, const float *angle, int st, int *tags, int n, int *numActive, int *numPassive);
        // jitIlluminateEnd: save (L, Cl) into a CShadedLight, restore tags.
        void jitIlluminateEnd(int *tags, int n, int *numActive, int *numPassive);

        // ---> JIT solar/endsolar (directional light shaders with LLVM .slo path)
        // jitSolarBegin: set L for each active vertex (libshader::solarVector, spec 060: axis * dot(R, R) * 2^k for angle 0, a direction of the
        //   cone times the world diagonal otherwise), gate back-facing vertices (Ns·L > -costheta*|L|) as passive.
        //   Nf[sf*i] is the axis; thetaf[st*i] is the cone angle.
        void jitSolarBegin(const float *Nf, int sf, const float *thetaf, int st, int *tags, int n, int *numActive, int *numPassive);
        // jitSolar0Begin: solar() with no arguments. With the illumination hook active it
        // calls solarBegin(NULL, NULL); otherwise L is a cone of PI about the receiver's head-on direction, D_w long (spec 060; no culling).
        void jitSolar0Begin(int *tags, int n, int *numActive, int *numPassive);
        // jitSolarEnd: save (-normalize(L), Cl) into a CShadedLight, restore tags.
        void jitSolarEnd(int *tags, int n, int *numActive, int *numPassive);

        // ---> JIT illuminance loop (surface shaders with LLVM .slo path)
        // jitIlluminanceBegin: runs all lights for (P,N,angle), enters the first
        //   light's conditional and loads L/Cl.  Returns 1 if any light is active.
        //   P[sp*i], N[sn*i] (sp/sn = 0 for uniform, 3 for varying).
        //   angle[sa*i] in radians (sa = 0 for uniform, 1 for varying float).
        //   category: the illuminance() category string (null or "": every light; a leading '-' inverts), as CATEGORYLIGHT_PRE.
        int jitIlluminanceBegin(const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, const char *const *category = nullptr);
        // jitIlluminanceNext: exit current light's cond, advance to next, enter it.
        //   Returns 1 if the next light exists and has active vertices, else 0.
        int jitIlluminanceNext(int *tags, int n, int *numActive, int *numPassive);

        // ---> JIT gather loop (surface shaders with LLVM .slo path)
        // Delegate to gatherSample/gatherElseFlip/gatherEndAdvance (shared with
        // the .rslo interpreter's giOpcodes.h gather/gatherElse/gatherEnd
        // handling). tags/numActive/numPassive/N/time are read from
        // currentShadingState, matching how the interpreter's execute() loop
        // holds them, so the JIT wrappers need no cross-call pointer plumbing.
        // jitGatherBegin: requires currentShadingState->currentGather to already
        //   be populated by op_gatherHeader (returns 0 if null, since gatherSample
        //   dereferences it unconditionally).  Returns 1 if the caller should jmp.
        int jitGatherBegin(int *numActive, int *numPassive);
        // jitGatherElse: returns 1 if the caller should jmp (gatherElse taken).
        int jitGatherElse(int *numActive, int *numPassive);
        // jitGatherEnd: returns 1 if more samples remain (caller should jmp back
        //   to repeat the body); frees and nulls currentGather on the last sample.
        int jitGatherEnd(int *numActive, int *numPassive);

        // jitGatherHeaderBegin: JIT equivalent of GATHERHEADEREXPR_PRE plus the
        // per-vertex GATHERHEADEREXPR/_UPDATE loop (giFunctions.h), using a
        // compile-time-fixed set of named-parameter/output pairs instead of
        // interpreter bytecode operands. names[i]/valuePtrs[i]/steps[i]/
        // isVarying[i] describe pair i (i in [0, numPairs)), bound through
        // jitParameterList() (GitHub #55) like every JIT parameter list:
        //   - the named overrides (bias/maxdist/samplebase/distribution/label)
        //     go through the real CGatherLookup::bind() and reach the shading
        //     scratch the way plBegin()/plReady() put them there;
        //   - "surface:<var>"/"ray:origin"/"ray:direction"/"ray:length" tokens
        //     are resolved via the real CGatherLookup::addOutput(); valuePtrs[i]
        //     for these must already be the resolved destination variable
        //     pointer.
        // Loops currentShadingState->numVertices (not a JIT-supplied count) to
        // match gatherHeaderBegin()'s own array sizing -- numVerts as seen by
        // the JIT caller can exceed numVertices in raytrace-derivative shading.
        // Stores the resulting bundle into currentShadingState->currentGather.
        //
        // strideP/strideD/strideSampleCone: per-vertex float advance for each
        // source (3 for a varying vector, 1 for a varying float, 0 for a
        // uniform/compile-time-constant source -- e.g. CUniformLiftingPass can
        // promote a literal sampleCone expression to a single-element uniform
        // slot). A blind fixed advance here would walk a uniform source's
        // pointer past its one-element allocation. `samples`/`strideSamples` is the
        // pass count's operand, read at the first active point (GitHub #541).
        void jitGatherHeaderBegin(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite = 0, const char *category = nullptr);

        // ---> JIT wrappers for derivative and geometric built-ins (Layer G)
        // These call CShadingContext::duFloat/dvFloat/duVector/dvVector which
        // already hold the full-array derivative infrastructure.
        void jitDuFloat(float *dst, const float *src, int n);
        void jitDvFloat(float *dst, const float *src, int n);
        void jitDuVector(float *dst, const float *src, int n);
        void jitDvVector(float *dst, const float *src, int n);
        void jitArea(float *dst, int sd, const float *P, int n, const int *tags);
        void jitCalculateNormal(float *dst, int sd, const float *P, int n, const int *tags);
        void jitDepth(float *dst, int sd, const float *P, int sp, int n, const int *tags);
        // texture(), environment() and shadow() (spec 027, FR-022): the interpreter's request, with the call site's
        // optional parameter list (jitParameterList() below). `coords` are the 2 or 8 coordinate operands with
        // their strides; `channel` is the float forms' channel operand.
        void jitTexture(float *dst, int sd, const char *name, bool color, int channel, int numCoords, const float *const *coords, const int *strides,
                        int n, const int *tags, const TJitParamList &pl, uint32_t callSite);
        void jitEnvironment(float *dst, int sd, const char *name, bool color, bool shadow, const float *D, int sD, int n, const int *tags,
                            const TJitParamList &pl, uint32_t callSite);
        // shadow() with four points (spec 060, FR-017): the four operands and their strides in two arrays, the interpreter's SHADOWEXPR4 over the call site's list
        void jitShadow4(float *dst, int sd, const char *name, bool color, const float *const *P4, const int *sP4, int n, const int *tags, const TJitParamList &pl,
                        uint32_t callSite);
        // A traced shadow() forms its ray toward the light, which exists only while a light runs or a surface is inside its illuminance loop
        // (RISpec 3.2, tables 12.1 and 12.2; GitHub #236); both backends ask libshader::shadowEndpoints (shadowRay.h, spec 060) for its far end, and
        // outside every light state the call answers 0 (not shadowed), builds no ray and reads no L, with one warning.
        void jitFindCoordinateSystem(const char *name, const float *&from, const float *&to, ECoordinateSystem &type, CSpaceCursor *cursor = nullptr);

        // visibility()/transmission()/trace() (spec 017-jit-builtin-function-coverage,
        // US1): byte-faithful transcriptions of TRANSMISSIONEXPR*/VISIBILITYEXPR_POST/
        // TRACEEXPR_POST/TRACE2EXPR_POST (giFunctions.h) -- the first JIT code to
        // construct and consume a real CTraceLocation ray batch. Loop bound is
        // currentShadingState->numRealVertices (not n), with results replicated into
        // the derivative-offset tail per expandVector/expandFloat's discipline.
        // The optional parameter list (pl) is bound through CTraceLookup exactly
        // as the interpreter binds it (GitHub #55, jitParameterList() below).
        void jitVisibility(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                           const float *du, const float *dv, const float *N, const float *time,
                           int n, const int *tags, const TJitParamList &pl, uint32_t callSite);
        void jitTransmission(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                             const float *du, const float *dv, const float *N, const float *time,
                             int n, const int *tags, const TJitParamList &pl, uint32_t callSite);
        void jitTraceF(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                       const float *du, const float *dv, const float *N, const float *time,
                       int n, const int *tags, const TJitParamList &pl, uint32_t callSite);
        void jitTraceC(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                       const float *du, const float *dv, const float *N, const float *time,
                       int n, const int *tags, const TJitParamList &pl, uint32_t callSite);

        // occlusion()/indirectdiffuse() (spec 017-jit-builtin-function-coverage,
        // US1): byte-faithful transcriptions of IDEXPR_PRE/IDEXPR/_UPDATE/_POST
        // (giFunctions.h) -- a point-cloud/irradiance-cache lookup, not a
        // CTraceLocation ray batch. Same loop-bound/tail-replication discipline
        // as jitTraceBatch (D1). The optional parameter list (pl), including its
        // channel bindings (any other varying name is an output channel of the
        // irradiance cache), is bound through COcclusionLookup exactly as the
        // interpreter binds it (GitHub #55).
        void jitOcclusion(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                          const float *samples, int sSamples, const float *du, const float *dv,
                          int n, const int *tags, const TJitParamList &pl, uint32_t callSite);
        void jitIndirectDiffuse(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                                const float *samples, int sSamples, const float *du, const float *dv,
                                int n, const int *tags, const TJitParamList &pl, uint32_t callSite);

        // texture3d()/bake3d() (spec 017-jit-builtin-function-coverage,
        // US5): reuse US1's occlusion/indirectdiffuse point-cloud-lookup
        // architecture above (research.md D11), not a ray batch. Same
        // scoping decision as occlusion/indirectdiffuse: only the base
        // positional arguments are supported -- the "!"-suffixed
        // extra-channel-binding extension AND the named "coordsystem"/
        // "interpolate"/"radius"/"radiusscale" optional parameters are
        // unsupported (CTexture3dLookup::init()'s defaults are used
        // directly: coordsys="world", interpolate=0, radius=0,
        // radiusScale=1). With interpolate always 0, BAKE3DEXPR_PRE's
        // `doInterp` is always FALSE, so bake3d's curU/curV seam-averaging
        // branch never applies here -- only its direct
        // movvv(P,op3);tex->store(...) branch is transcribed.
        // texture3d is a plain DEFFUNC (loops the full `n`, no
        // numRealVertices tail-replication); bake3d is DEFSHORTFUNC (D1's
        // numRealVertices-bound-then-replicate discipline applies).
        void jitTexture3d(float *dst, int sd, const char *const *name,
                          const float *P, int sP, const float *N, int sN,
                          const float *du, const float *dv, int n, const int *tags);
        void jitBake3d(float *dst, int sd, const char *const *name, const char *const *channels,
                       const float *P, int sP, const float *N, int sN,
                       const float *du, const float *dv, int n, const int *tags);

        // surface()/displacement()/atmosphere()/incident()/opposite()/attribute()/
        // option()/rendererinfo() (spec 017-jit-builtin-function-coverage, US5):
        // byte-faithful transcription of PARAMETEREXPR_PRE/F/V/S/M/_UPDATE
        // (shaderFunctions.h) -- a named-parameter query against a bound shader
        // instance (surface/displacement/atmosphere/interior/exterior) or
        // scene-level table (attribute/option/rendererinfo). Deterministic, no
        // raytracing/RNG -- resolved once per call (name is effectively
        // uniform), then broadcast-copied per vertex (`research.md` D10).
        // resultKind: 1=float, 3=vector/color/point/normal, 16=matrix,
        // -1=string. Returns the "found" boolean (0.0/1.0) into dst; dest is
        // read AND written in place (RSL's own dual-purpose "default value in,
        // resolved value out" convention for this call form).
        void jitSurfaceParameter(float *dst, int sd, const char *const *name,
                                 void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitSurfaceParameter(float *dst, int sd, const char *const *name,
                                 void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitDisplacementParameter(float *dst, int sd, const char *const *name,
                                      void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitDisplacementParameter(float *dst, int sd, const char *const *name,
                                      void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitAtmosphereParameter(float *dst, int sd, const char *const *name,
                                    void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitAtmosphereParameter(float *dst, int sd, const char *const *name,
                                    void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitIncidentParameter(float *dst, int sd, const char *const *name,
                                  void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitIncidentParameter(float *dst, int sd, const char *const *name,
                                  void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitOppositeParameter(float *dst, int sd, const char *const *name,
                                  void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitOppositeParameter(float *dst, int sd, const char *const *name,
                                  void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitAttributeParameter(float *dst, int sd, const char *const *name,
                                   void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitAttributeParameter(float *dst, int sd, const char *const *name,
                                   void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitOptionParameter(float *dst, int sd, const char *const *name,
                                void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitOptionParameter(float *dst, int sd, const char *const *name,
                                void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
        void jitRendererInfoParameter(float *dst, int sd, const char *const *name,
                                      void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitRendererInfoParameter(float *dst, int sd, const char *const *name,
                                      void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);

        // lightsource() (GitHub #115): the interpreter's LIGHTPARAMETEREXPR_PRE per point. Reads the light the illuminance loop is on
        // (currentLight; none: not found), a mutable parameter from that light's saved state, the same type rule as the interpreter
        // (RISpec 3.2 section 15.8); not found or refused leaves `dest` untouched.
        void jitLightsourceParameter(float *dst, int sd, const char *const *name,
                                     void *dest, int sDest, int n, const int *tags, int resultKind);
        void jitLightsourceParameter(float *dst, int sd, const char *const *name,
                                     void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes); // an array destination (GitHub #505)

        // textureinfo() (spec 017-jit-builtin-function-coverage, US5):
        // byte-faithful transcription of TEXTUREINFO_PRE/F/V/S/M
        // (shaderFunctions.h) -- name/query are dereferenced ONCE (both
        // effectively uniform, matching the interpreter's own
        // `*op1`/`*op2`), found/output resolved once, then broadcast per
        // vertex (same jitParameterFinish-style shape as T064's
        // surface()/etc. family). `sDest` (the destination operand's own
        // declared per-vertex float count, e.g. 2 for `float res[2]`)
        // doubles as the exact write-count for the float overload --
        // matches the interpreter's own op3sz-driven write bound exactly,
        // no special-casing per query string needed. resultKind: 1=float
        // (array, sDest-wide), 3=vector, 16=matrix, -1=string. `found`
        // stays 0 and the destination is left untouched for "exists" and
        // any unrecognized query string (TEXTUREINFO_PRE's own "prevent
        // writing result" convention).
        void jitTextureInfo(float *dst, int sd, const char *const *name,
                            const char *const *query, void *dest, int sDest,
                            int n, const int *tags, int resultKind);

        // Deriv() (spec 017-jit-builtin-function-coverage, US5):
        // byte-faithful transcription of DERIVFEXPR/DERIVVEXPR
        // (shaderFunctions.h) -- chain-rule quotient of du/dv finite
        // differences of the numerator and denominator, zero-guarded on
        // each denominator derivative independently. Applies this
        // feature's own T010-T012 uniform-stride guard (established by
        // jitTexture3d/jitOcclusionBatch above): a uniform operand has no
        // spatial derivative, so its du/dv buffers are zero-filled
        // directly rather than calling duFloat/duVector/dvFloat/dvVector
        // (which assume a genuine varying grid array and would read out
        // of bounds against a stride-0 broadcast pointer).
        void jitDerivF(float *dst, int sd, const float *num, int sNum,
                       const float *denom, int sDenom, int n, const int *tags);
        void jitDerivV(float *dst, int sd, const float *num, int sNum,
                       const float *denom, int sDenom, int n, const int *tags);

        // rayinfo()/raylabel()/raydepth() (spec 017-jit-builtin-function-
        // coverage, US3): read the private currentRayLabel/currentRayDepth
        // fields below. All 3 are DEFSHORTFUNC with a NULL_EXPR post-hook
        // (giFunctions.h) -- unlike visibility/occlusion/etc., the
        // interpreter does NOT replicate into the derivative-offset tail
        // for these three (not meaningfully differentiable quantities), so
        // these loop only currentShadingState->numRealVertices and leave
        // any tail slots untouched, matching that exactly.
        //
        // rayinfo()'s prototype ("f=s.") gives no static result-type hint
        // the way surface()/etc.'s per-type DEFFUNC overloads do (the "."
        // is a true wildcard) -- `isStringDest` (resolved at JIT-compile
        // time via VarDesc::isString, since a string-typed destination's
        // stride is otherwise indistinguishable from a plain float's)
        // says which of `dest`'s two writes ("label" vs.
        // depth/origin/direction/length) is the type-correct one for this
        // particular call site; the other simply doesn't write (a
        // deliberately safer choice than the interpreter's own
        // type-punning of the same operand slot as both `char**` and
        // `float*`, which only matters for malformed RSL that mismatches
        // the query string against the destination's declared type).
        void jitRayInfo(float *dst, int sd, const char *const *query, int sQuery,
                        void *dest, int sDest, int n, const int *tags, bool isStringDest);
        void jitRayLabel(char **dst, int sd, int n, const int *tags);
        void jitRayDepth(float *dst, int sd, int n, const int *tags);

        // photonmap() (spec 017-jit-builtin-function-coverage, US3): both
        // overloads (2-arg "c=Sp!" and 3-arg "c=Spn!") share this single
        // method -- the 3rd (N) argument is read but discarded even by
        // the interpreter's own macro (`(void)op3;`, giFunctions.h), so
        // there is nothing for the JIT side to consume from it either.
        // DEFSHORTFUNC with an `expandVector` post-hook, unlike rayinfo/
        // raylabel/raydepth above -- applies D1's numRealVertices-bound-
        // then-replicate-into-tail discipline. The `estimator` named
        // parameter is unsupported (same "!" extension scoping as
        // occlusion/texture3d/etc.) -- CPhotonMapLookup::init()'s default
        // (`scratch->photonmapParams.estimator = 0`) always makes the
        // macro's ternary resolve to `currentObject->attributes->
        // photonEstimator`, used directly here.
        void jitPhotonMap(float *dst, int sd, const char *const *name,
                          const float *P, int sP, int n, const int *tags);

        // shadername() -- both overloads delegate to the already-existing
        // CShadingContext::shaderName()/shaderName(type) members (used by the
        // interpreter's own SHADERNAMEEXPR/SHADERNAMESEXPR macros), just
        // broadcasting the single uniform result string per active vertex.
        void jitShaderName(char **dst, int sd, int n, const int *tags);
        void jitShaderNameS(char **dst, int sd, const char *const *type, int sType,
                            int n, const int *tags);

        // concat() (spec 017-jit-builtin-function-coverage, US4): unlike
        // every other US1-US4 op_* trampoline, this needs a real
        // CShadingContext member (not a bare rslOps.cpp free function)
        // because it allocates a NEW string at runtime (CONCATEXPR's
        // `savestring`, scriptFunctions.h) via `ralloc(..., threadMemory)`
        // -- the same thread-local shader-execution memory pool the
        // interpreter's own execute() uses, so the returned pointer's
        // lifetime matches every other string the shader produces.
        // `operands`/`strides` are parallel arrays of `numOperands` char**
        // pointers/strides (variable or string-literal, resolved and
        // stack-allocated by the JIT emitter, mirroring "seql"/"sneql"'s
        // resolveVar+loadVarPtr+string-literal-fallback plumbing).
        void jitConcat(char **dst, int sd, const char *const *const *operands,
                       const int *strides, int numOperands, int n, const int *tags);

        // format() (spec 017-jit-builtin-function-coverage, US4): the last
        // remaining function in this spec's inventory. Transcribes
        // PRINTEXPR (scriptFunctions.h, shared with printf()'s own
        // FORMATEXPR/PRINTFEXPR) byte-faithfully -- %f/%d/%c/%n/%p/%s/%m
        // token scanning -- then persists the result via `ralloc(...,
        // threadMemory)` the same way jitConcat does (savestring's
        // equivalent), so it's a CShadingContext member for the same
        // reason concat() is. `operands[k]`/`strides[k]` are each
        // resolved via the JIT emitter's generic `getVar()` (which
        // already gives the CORRECT native pointer + type-scaled stride
        // for that operand's REAL RSL type -- float=1 item, vector/point/
        // color=3, matrix=16, string=1 pointer), unlike the interpreter's
        // own dual float*/char** `operandSize()` resolution of the same
        // slot -- this JIT version reinterprets each already-resolved
        // pointer as `const float*` or `const char*const*` depending on
        // which specifier character is encountered, exactly mirroring
        // what the interpreter's dual resolution achieves, without
        // needing two parallel operand arrays.
        void jitFormat(char **dst, int sd, const char *const *fmt, int sf,
                       void *const *operands, const int *strides, int numOperands,
                       int n, const int *tags);

        // printf() (GitHub #11): was a silent no-op under --jit -- listed in
        // kHandledOpcodes[] and dispatched in emitFunction(), but that case
        // emitted no IR at all. Byte-faithful transcription of PRINTFEXPR
        // (scriptFunctions.h, shared with format()'s own PRINTEXPR): same
        // %f/%d/%c/%n/%p/%s/%m token scanning as jitFormat, but a pure side
        // effect (stdout) instead of a string result -- no dst. Gated by
        // numRealVertices exactly like PRINTFEXPR, so a derivative-expanded
        // shading point (raytrace tier: real + du-ghost + dv-ghost) prints
        // once, not three times. No new locking beyond plain printf()'s own
        // per-call atomicity -- the interpreter's PRINTFEXPR has never had
        // more than that either, despite already running on this renderer's
        // worker threads today; adding one here would be a JIT-only
        // stronger guarantee with no interpreter counterpart, not parity.
        void jitPrintf(const char *const *fmt, int sf, void *const *operands,
                       const int *strides, int numOperands, int n, const int *tags);

        // clearlighting() -- transcribes execute.cpp's clearLighting() macro
        // exactly: mark lighting not-yet-executed and reset the shaded-light
        // list, reusing its nodes as the new free list. No args, no result.
        void jitClearLighting();

        // debug() -- both overloads (float/vector) are a true no-op on
        // shading state, matching debugFunction()'s own body exactly (it
        // only writes to stderr, never touches `res`). Currently uncallable
        // from any RSL shader (GitHub issue #5: "debug" has zero
        // addBuiltInFunction registrations in rslo.cpp, same compiler-
        // registration gap as atmosphere()) -- implemented ahead of that
        // fix so the JIT side is ready once it lands.
        void jitDebug(int n, const int *tags);

    protected:
        // The keyed halves of the draw members above (shading.cpp)
        void keyedRandom(int vertex, uint32_t *counts, unsigned callSite, float *res, int n);
        float keyedNext() { return openrender::sampling::drawAt1D(sampling.backend, drawCursor, drawCursorDim++, 0); }

        // See setSamplingConfig(). Sobol, seed 0, until the core sets it.
        openrender::sampling::CSamplingConfig sampling{openrender::sampling::Backend::Sobol, 0u, 0u, 1, 1, 0.0f};
        openrender::sampling::CameraSeeds camera = openrender::sampling::cameraSeeds(sampling);

        // ---> Renderer service accessors (Phase B decoupling from CRenderer globals)
        // All delegate to currentShadingState->services (set from CRendererServicesImpl
        // in the renderer context, nullptr in standalone libshader use).
        // These methods are called from macro headers (B3) and from shading.cpp.
        const float *rendererWorldBmin() const;
        const float *rendererWorldBmax() const;
        float rendererClipMin() const;
        float rendererClipMax() const;
        openrender::shading::IPhotonLookup *rendererGetPhotonMap(const char *name);
        CTexture3d *rendererGetCache(const char *handle, const char *mode, const float *from, const float *to);
        CTexture3d *rendererGetTexture3d(const char *name, int write, const char *channels, const float *from, const float *to, int hierarchy = FALSE);
        // The operations on a handle those two return, through the services (no-ops without services or a handle)
        int rendererTexture3dResolve(CTexture3d *t, int n, const char **names, int *entry, int *size);
        void rendererTexture3dLookup(CTexture3d *t, float *dest, const float *P, const float *N, float radius);
        void rendererTexture3dStore(CTexture3d *t, const float *data, const float *P, const float *N, float radius);
        // Additional renderer-service accessors for execute.cpp / executeMisc.cpp / shaderPl.cpp
        int rendererGetGlobalID(const char *name);
        int rendererShootStep() const;
        RtFilterFunc rendererGetFilter(const char *name) const;
        RtStepFilterFunc rendererGetStepFilter(const char *name) const;
        CVariable *rendererRetrieveVariable(const char *name) const;

        // The pointer a hook is handed for one illuminate()/solar() operand
        // (GitHub #68). Hooks read only the first element, so a varying
        // operand (step != 0, in floats) is read from its first active point:
        // an inactive point's lanes were never written by the shader. A
        // uniform operand, or one with no active point, is handed as is.
        static const float *hookOperand(const float *base, int step, const int *tags, int n) {
            if (base == nullptr || step == 0 || tags == nullptr)
                return base;
            for (int i = 0; i < n; ++i)
                if (tags[i] == 0)
                    return base + step * i;
            return base;
        }

        int numShade;         // Number of times shade is called
        int numSampled;       // Number of points sampled
        int numShaded;        // Number of points shaded
        int vertexMemory;     // The amount of vertex memory allocated by this context
        int peakVertexMemory; // The maximum peak vertex memory
        int numTracedRays;    // The number of rays traced
        int numReflectionRays;
        int numTransmissionRays;
        int numGatherRays;

    private:
        CMemPage *shaderStateMemory; // Memory from which we allocate shader instance variables

        CConditional *conditionals;  // Holds nested conditionals
        int currentRayDepth;         // Current shading depth
        const char *currentRayLabel; // The current ray label
        CShadingState *freeStates;   // The list of free states
        int inShadow;                // TRUE if we're in a shadow

        TObjectHash *traceObjectHash; // An object hash array for raytraced objects
        openrender::shading::IIlluminationHook *illuminationHookObject = nullptr; // See setIlluminationHook()
        openrender::shading::ITracer *tracerObject = nullptr;                     // See setTracer()
        openrender::shading::IAreaLightSampler *areaLightSamplerObject = nullptr;  // See setAreaLightSampler()
        openrender::shading::CLightService *lightServiceObject = nullptr;          // See setLightService()
        const openrender::shading::LightFrame *lightFrameObject = nullptr;         // See setLightFrame()
        openrender::shading::IClosureConsumer *closureConsumerObject = nullptr;    // See setClosureConsumer()
        const openrender::shading::ClosureFrame *closureFrameObject = nullptr;     // See setClosureFrame()

        // Spec 057: run one bound area light for the points of the shading call in progress: n samples, each a 0-D run of the light
        // shader over the sampled emitter points, weighted by V / (n pdfA). iterateLights' bound branch (shading.cpp).
        void iterateBoundAreaLight(CShaderInstance *light, const openrender::shading::AreaLightInfo &info, int numVertices, float **varying);

        // ---- The shared helpers of the light loop (spec 041, contracts/classic-adapter.md "The shared helpers"): iterateLights is beginLightRun, a loop of runClassicLight or
        // iterateBoundAreaLight, and endLightRun; the classic adapter of the light service (Phase 8) uses the same three and restoreLightRun. A LightRunScope is built IN PLACE
        // (in iterateLights' block), never copied and never moved: the published counts it owns are put back exactly once, by its destructor, after endLightRun.
        struct EmissionStateScope; // serviceEmitBoundLight's guard (shading.cpp)
        struct LightRunScope {
                CShadingState *ss;
                SPublishedCounts published;
                bool sideNSet = false; // beginLightRun took the lightSideN snapshot (and endLightRun clears it): iterateLights' inShadow == FALSE
                bool forService = false;
                // forService only: what beginLightRun overwrote (classic-adapter.md R8), given back by restoreLightRun. Allocated by beginLightRun when `forService`;
                // iterateLights saves, copies and allocates nothing: this stays a null pointer.
                struct ServiceSave {
                        const float *costheta = nullptr;
                        int lightsExecuted = 0, lightCategory = 0;
                        CShadedLight *lights = nullptr, *freeLights = nullptr;
                        const float *lightSideN = nullptr;
                        CShaderInstance *currentShaderInstance = nullptr, *currentLightInstance = nullptr;
                        float **lightLocals = nullptr;
                        const float *shutterFraction = nullptr; // the state's own fractions, put back after a run that read the batch's (ref.time)
                        int *tags = nullptr;
                        std::vector<float> Ps, Ns, L, Cl, Ol;
                        std::vector<int> lightingTags, zeroTags;
                };
                std::unique_ptr<ServiceSave> save;
                LightRunScope(CShadingState *state, int numActive, int numPassive) : ss(state), published(state, numActive, numPassive) {}
                LightRunScope(const LightRunScope &) = delete;
                LightRunScope &operator=(const LightRunScope &) = delete;
        };
        // iterateLights' prologue after the published counts: the state's lighting fields for this run. `sideN` is iterateLights' `inShadow == FALSE`: only then is lightSideN
        // snapshotted (and cleared by endLightRun); a nested call from a shadow must not overwrite the outer run's snapshot. With `forService` the previous values are saved
        // into the scope, `lights` and `freeLights` are both nulled and the state's tags point at a zeroed buffer.
        // `runFraction` (forService only): the shutter fractions the run reads in place of the state's (ss->shutterFraction: the moving defaults, the coordinate-system lookups), the
        // reference batch's `time`; restoreLightRun puts the state's own back (classic-adapter.md, "ref.time is what the run uses")
        void beginLightRun(LightRunScope &scope, const float *lP, const float *lN, const float *lT, int numVertices, const int *tags, int saveCat, float **varying, bool sideN, bool forService,
                           const float *runFraction = nullptr);
        // one classic light's run: clearLightGlobals, memBegin, currentLightInstance, prepare, refreshMovingDefaults (GitHub #285), illuminate, memEnd
        void runClassicLight(CShaderInstance *light, int numVertices, float **varying);
        // iterateLights' epilogue: lightSideN back to null (when beginLightRun set it) and currentShaderInstance
        void endLightRun(LightRunScope &scope, CShaderInstance *cInstance);
        // the service only: every field beginLightRun overwrote, back byte for byte
        void restoreLightRun(LightRunScope &scope, int numVertices, float **varying);

        // The globals of the shading state before a light runs: L = 0, Cl = 0, Ol = (1, 1, 1) (GitHub #236, spec 059 FR-007; RISpec 3.2 section 12.2:
        // a light starts opaque). Called before every light run: iterateLights, iterateBoundAreaLight (on its composite table), callAmbient,
        // prepareAmbient and the interpreter's runAmbientLights.
        static void clearLightGlobals(float *const *varying, int numVertices);
        openrender::shading::IIrradianceSampler *irradianceSamplerObject = nullptr; // See setIrradianceSampler()

        // The following functions are used in the shaders
        void duFloat(float *, const float *);
        void dvFloat(float *, const float *);
        void DuFloat(float *, const float *);
        void DvFloat(float *, const float *);
        void duVector(float *, const float *);
        void dvVector(float *, const float *);
        void DuVector(float *, const float *);
        void DvVector(float *, const float *);
        float *rayDiff(const float *from, const float *dir, const float *to);
        float *rayDiff(const float *from);

        class CTraceLocation {
            public:
                float *res;           // Where we will store the result
                float t;              // The average intersection distance
                vector C;             // Temp area to store the result
                vector P, dPdu, dPdv; // The ray origin
                vector D, dDdu, dDdv; // The direction (for reflection), the ray target (for transmission)
                vector N;             // Surface normal reference to determine interior or exterior
                vector sideN;         // The side normal (spec 056, research R7): the shaded surface's N at the call (a light's shadow(): the snapshot taken before the lights ran)
                float time;           // Of the sample
                float coneAngle;      // The angular spread
                int numSamples;       // The number of samples to shoot from this location
                float bias;           // The shadow bias
                float sampleBase;     // The sample base
                float maxDist;        // The maximum intersection distance
                // Spec 039: the sampler sub-stream of this call (valid when `keyed`)
                openrender::sampling::SubstreamKey sub;
                bool suppressed;      // GitHub #279: bindLocationDraws found the point's rays suppressed (CShadingState::traceSuppressed): the trace functions answer a miss
                bool keyed;
                openrender::sampling::SampleKey key; // The shading point's key, parent of the rays it spawns
                uint32_t occurrence;
                unsigned callSite;
        };

        // Give a ray location the sub-stream of its call
        void bindLocationDraws(CTraceLocation *location, int vertex, uint32_t *counts, unsigned callSite);

        // GitHub #279: the Du, Dv and Deriv a shader writes (the interpreter's opcodes and the JIT's calls) read the neighbours of a vertex. Once a ray of this state was suppressed,
        // a neighbour's traced value may be missing, so the values depend on which vertices were traced: the state is marked and the hider shades that grid whole. (The
        // derivatives the builtins take of their own operands, for a ray's footprint, and calculatenormal and area are not counted: their operands are geometry, not traced values.)
        void noteExplicitDerivative() {
            if (currentShadingState->traceSuppressed != nullptr && currentShadingState->numTraceSuppressed > 0)
                currentShadingState->maskSensitive = TRUE;
        }

        void traceTransmission(int numRays, CTraceLocation *rays, int probeOnly);
        void traceReflection(int numRays, CTraceLocation *rays, int probeOnly);

        // Shared body for jitVisibility/jitTransmission/jitTraceF/jitTraceC
        // (spec 017-jit-builtin-function-coverage, US1) -- see shading.cpp.
        // probeOnly controls the underlying traceTransmission/traceReflection call
        // form (distance-only query vs. full shaded trace). The float (sd==1) result
        // is rays->t either way: the fraction of samples that reached the end point
        // for visibility() (traceTransmission's probe, GitHub #169), the raw hit
        // distance for trace()'s float form.
        void jitTraceBatch(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                           const float *du, const float *dv, const float *N, const float *time,
                           int n, const int *tags, const TJitParamList &pl, int probeOnly, bool isReflection, uint32_t callSite);

        // The JIT form of plBegin()/plReady() (execute.cpp, GitHub #55). A JIT
        // call site passes its parameter list as arrays (TJitParamList) instead
        // of bytecode operands; everything else is the interpreter's own code:
        // the lookup's bind() decides what each name means (and reports an
        // unknown one), init() sets the defaults, the uniform values are copied
        // over them, and postBind() runs last. The bound lookup is cached per
        // (shader instance, call site) in jitPlHash, as plBegin() caches its
        // own per (instance, instruction) in plHash, so a lookup's one-time work
        // (its diagnostics, the irradiance cache it resolves) happens once.
        // jitParameterListReady() copies the varying values of one vertex into
        // the scratch, as plReady() does at the current vertex.
        template <class T>
        T *jitParameterList(const TJitParamList &pl, uint32_t callSite);
        void jitParameterListReady(const CPLLookup *lookup, const TJitParamList &pl, int vertex);

        // Shared finishing logic for the parameter-query family (spec 017,
        // US5) -- given a `found`/`cVar` pair already resolved by ONE call to
        // the accessor method (surfaceParameter/etc.), broadcast-copies the
        // resolved value per vertex, transcribing PARAMETEREXPR_PRE's
        // cVar/storage/container redirect logic exactly. `numFloatsPerItem`
        // is -1 for the string form (char* copy), else 1/3/16; destBytes is the destination's size, an array's whole (GitHub #505).
        void jitParameterFinish(float *dst, int sd, void *dest, int sDest, int n, const int *tags,
                                int numFloatsPerItem, int destBytes, float found, CVariable *cVar, int accessor);

        // Shared body for jitOcclusion/jitIndirectDiffuse (spec 017-jit-
        // builtin-function-coverage, US1) -- see shading.cpp.
        void jitOcclusionBatch(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                               const float *samples, int sSamples, const float *du, const float *dv,
                               int n, const int *tags, const TJitParamList &pl, bool wantOcclusion, uint32_t callSite);

        // The following functions are used in the shaders
        // The expected type is the QueryType the caller's destination has; the message parameters ignore it until
        // spec 026 Phase 6 (getMessage)
        int surfaceParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int displacementParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int atmosphereParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int incidentParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int oppositeParameter(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int options(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int attributes(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int rendererInfo(void *dest, const char *name, CVariable **, int *, openrender::shading::QueryType expected, size_t destBytes = 0);
        int queryServiceAttribute(openrender::shading::AttributeScope scope, void *dest, const char *name, openrender::shading::QueryType expected, size_t destBytes = 0);
        int queryMessage(openrender::shading::MessageSource source, const char *builtin, openrender::shading::ShaderHandle light, bool wantVariable, void *dest, const char *name,
                         CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes = 0);
        int lightParameter(void *dest, const char *name, CVariable **var, int *globalIndex, openrender::shading::QueryType expected, size_t destBytes = 0); // lightsource() in an illuminance loop
        const char *shaderName();
        const char *shaderName(const char *type);

        // Some misc tesselation functions (tesselate.cpp)
        int refine2D(const CAttributes *, CQuad *);
        int refine1D(const CAttributes *, const CQuadVertex *, const CQuadVertex *, const CQuadVertex *);
        void displace(CSurface *, int, CQuadVertex **);

        // Some misc shading functions
        void findCoordinateSystem(const char *, const float *&, const float *&);
        void findCoordinateSystem(const char *, const float *&, const float *&, ECoordinateSystem &);
        // As above (a null cursor is the four-argument form), and the cursor that reads the system at each vertex's shutter fraction (GitHub #278). cursor.moving says whether
        // from and to (the shutter-open key) must be replaced by cursor.from(i) and cursor.to(i)
        void findCoordinateSystem(const char *, const float *&, const float *&, ECoordinateSystem &, CSpaceCursor *);

        // Per-context caches of the keyed draws (spec 039, T114). Each thread has its own
        // context, so none is shared. They change no value, only how often it is hashed:
        // the shader key of the last instances seen, the point-and-shader part of each
        // vertex's sub-stream key, and the per-dimension seeds of the ray call being sampled.
        struct ShaderKeyCacheEntry {
                const CShaderInstance *instance = nullptr;
                uint64_t instanceKey = 0, key = 0;
        };
        static constexpr int kShaderKeyCacheSize = 16;
        ShaderKeyCacheEntry shaderKeyCache[kShaderKeyCacheSize];
        struct PartialKeyEntry {
                uint64_t base = 0, shaderKey = 0, partial = 0;
                bool valid = false;
        };
        std::vector<PartialKeyEntry> partialKeyCache;
        struct RaySeedEntry {
                uint64_t seedHash = 0;
                bool valid = false;
                openrender::sampling::detail::DimSeeds seeds{};
        };
        RaySeedEntry raySeedCache[4]; // dimensions 0-2 (2D: origin, direction, cone), 3 (1D: time)

        // The draw cursor (bindDraws/drawNext) and the shader-key cache
        openrender::sampling::SubstreamKey drawCursor{0, 0};
        uint32_t drawCursorDim = 0;
        const CShaderInstance *shaderKeyInstance = nullptr;
        uint64_t shaderKeyValue = 0;

        CPLLookup *plHash[PL_HASH_SIZE];
        CPLLookup *jitPlHash[PL_HASH_SIZE]; // jitParameterList()'s lookups, keyed by (instance, call site)


        friend class CProgrammableShaderInstance;

        // Default renderer services injected by src/ri/ at startup via setDefaultServices()
        static CRendererServices *s_defaultServices;
        static openrender::shading::IIrradianceSampler *s_defaultIrradianceSampler; // See setDefaultIrradianceSampler()
        static openrender::shading::IClosureConsumer *s_defaultClosureConsumer;     // See setDefaultClosureConsumer()
        static openrender::shading::IClosureConsumer *s_frameClosureConsumer;       // See setFrameClosureConsumer()
};


// Spec 039: the vertex bookkeeping of the stochastic builtin macros. DRAW_BEGIN opens the
// occurrence counters of the instruction's call site, DRAW_STEP follows the macro's loop,
// DRAW_BIND points the draw cursor at the current vertex's sub-stream for code (the texture
// and cache lookups) that has no way to be handed one.
#define DRAW_BEGIN                                       \
    uint32_t *drawCounts = drawCounters(code->callSite); \
    int drawVertex = 0;
#define DRAW_STEP ++drawVertex;
#define DRAW_BIND(__samples) bindDraws(drawVertex, drawCounts, code->callSite, (uint32_t)(__samples));

#endif
