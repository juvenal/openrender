/**
 * Project: openRender
 *
 * File: hider.h
 *
 * Description:
 *   CHider, the base of every hider (spec 029, contracts/hider.md). A hider owns the shading context of its
 *   render thread instead of being one: it runs the thread's rendering loop, and the renderer core creates and
 *   destroys it together with its context. It is also the tracer of its context (ITracer, spec 029 Phase 6); the
 *   shading production joins it in a later phase of the spec.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef HIDER_H
#define HIDER_H

#include <functional>
#include <vector>

#include "libshader/lights/lightService.h"       // CLightService (Shading; Hiders -> Shading is allowed): one per hider, installed on its context (spec 041)
#include "libshader/shading/rendererServices.h" // kRendererServicesVersion
#include "libshader/shading/situation.h"        // BatchOrigin (Hiders -> Shading is allowed)
#include "libshader/shading/tracer.h"           // ITracer
#include "hiderHost.h"                                  // hiderHost() (spec 064): the work, the commit and the ray flags a hider asks the core for
#include "transport/integratorAbi.h" // OrIntegratorTable (Transport; Hiders -> Transport is allowed, hiderAbi.h includes it already)
#include "transport/renderDispatch.h"  // integratorCanRender (Transport)
#include "shading.h"                              // CShadingContext (Shading; Hiders -> Shading is allowed)
#include "rayContext.h"                           // IRayContext (Geometry; Hiders -> Geometry is allowed)

static_assert(openrender::shading::kRendererServicesVersion.major == 2, "CHider is written against services version 2");

class CObject;
class CCellShader;
class CCellDicer;
class CTreeField;
class ITransportCalls;

// A full grid shading as it happened (spec 054, data-model.md section 7): what the shared grid-shading function reports to the test seam
struct CGridShadeReport {
        const CSurface *surface;
        float umin, umax, vmin, vmax; // the grid's parametric range
        int udiv, vdiv;               // its divisions: (udiv + 1) x (vdiv + 1) vertices
        float time;                   // the shading time the vertices carry
        float **varying;              // the context's varyings after the shading: the vertex outputs (valid during the call only)
        bool rasterizes;              // the reporting hider rasterizes (reyes, zbuffer) as opposed to raytracing
};

// Installs the observer every full grid shading calls (nullptr uninstalls). For test programs only: null in production
void setGridShadeObserver(void (*observer)(const CGridShadeReport &));

struct SResolveItem; // visibilitySamples.h

///////////////////////////////////////////////////////////////////////
// Class				:	CHider
// Description			:	The base of every hider. It owns the shading context of its render thread.
// Comments				:	One hider per render thread, created and destroyed by the renderer core with its context.
class CHider : public openrender::shading::ITracer, public openrender::shading::IAreaLightSampler, public IRayContext {
    public:
        explicit CHider(int thread); // constructs the context and installs itself as its tracer
        virtual ~CHider(); // the context is destroyed after the derived hider's destructor body

        // Render this thread's share of the frame (moved from CShadingContext)
        virtual void renderingLoop() = 0;

        // Called by the renderer core once per frame on the main thread, after the frame's "static for shading" value is installed and before any
        // render thread starts (spec 054). A hider that sizes or allocates anything by it does so here. The default does nothing.
        virtual void prepareToRender() {}

        // Draw an object into this hider's frame. The default does nothing; the hiders that rasterize override it (spec 030: the
        // core stops naming a concrete hider type to submit objects).
        virtual void drawObject(CObject *) {}

        // Inline: no link symbol (Geometry calls it)
        CShadingContext &shadingContext() { return context; }
        // The direct lighting's scratch arena (null until first asked for; memoryNewPageExact the first page, rewind it with rewindDirectScratch(), freed with the hider)
        CMemPage *&directScratchPage() { return directScratch; }
        CMemPage *&rewoundDirectScratch(int firstPageBytes);
        const CShadingContext &shadingContext() const { return context; }

        // IRayContext (geometry/rayContext.h, spec 031): what Geometry's ray side asks of this render thread. shade() and displace()
        // describe the batch and shade it (shadeSurface(), shadingProducer.cpp).
        int threadIndex() const override { return context.thread; }
        CMemPage *&scratch() override { return context.threadMemory; }
        float **varyings() override { return context.currentShadingState->varying; }
        // A ray hit Geometry shades is the hit of a traced ray (the camera's own rays included: depth 0 makes it Camera); a displacement pass is a
        // displacement (spec 058: the producer states the batch's origin, the classifier no longer infers it)
        void shade(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) override { shadeSurface(surface, u, v, dim, up, FALSE, libshader::BatchOrigin::TracedRay); }
        void displace(CSurface *surface, int u, int v, EShadingDim dim, unsigned int up) override { shadeSurface(surface, u, v, dim, up, TRUE, libshader::BatchOrigin::Displacement); }
        void *saveShadingState() override { return context.saveState(); }
        void restoreShadingState(void *state) override { context.restoreState(state); }

        // ITracer (tracer.h; signatures unchanged). `ctx` is always this hider's own context (asserted in debug). The bodies
        // are in trace.cpp; every caller goes through this signature, there is no one-argument traceRay().
        void traceRay(CShadingContext &ctx, CRay *ray) override;
        void traceBundle(CShadingContext &ctx, CRayBundle *bundle) override;

        // GitHub #288: the depth rule of a single-ray probe (what Shading's traceRay() and occluded() ask for). A probe made while the context is
        // at or past Option "trace" "maxdepth" is refused, as a bundle is by enterRayLevel(): traceRay() answers a miss and counts nothing.
        // The irradiance sampler asks the same question to know that a sample's probes were refused (it then keeps no cache record).
        static bool probeRefused(const CShadingContext &ctx);

        // Spec 057, services 2.6.0: one occlusion probe that ignores the primitives of `excludeLight`'s own scope (IRayContext's
        // emitterExclusion is set for the length of the trace); no shading, no volume step. The one code path of all three camera hiders.
        bool occluded(CShadingContext &ctx, CRay *ray, const CShaderGroupRefTarget *excludeLight) override;

        // IAreaLightSampler (libshader/shading/areaLightSampler.h): the bound area lights of the frame and points on their emitters
        // (areaLights.cpp). Installed on every context by the renderer core when the frame has a bound light.
        openrender::shading::AreaLightInfo areaLight(CShadingContext &ctx, const CShaderGroupRefTarget *light) override;
        void sampleEmitters(CShadingContext &ctx, const CShaderGroupRefTarget *light, int m, const float *u1, const float *u2, const float *time, float **out,
                            float *pdfA) override;
        // Spec 042 (services 2.10.0): the nearest point of the light's emitters along each ray, through the frame's registry (areaLights.cpp)
        int intersectEmitters(CShadingContext &ctx, const CShaderGroupRefTarget *light, int n, const float *origin, const float *dir, const float *time, OrLightPoint *points,
                              float *t) override;

        // The frame's integrator, as the core installs it (spec 042, FR-051; the pattern of attachCellShader: three pointers, no CRenderer:: read, R12). A hider whose integrator has
        // a `render` slot hands its visibility samples to it (Phase 3 on); a frame whose table has none (classic) leaves the hider as it was. The core detaches at the end of the frame.
        // `calls` (spec 042, Phase 3) is how the hider hands a batch to the integrator: the core's implementation of the transport services over this hider's context (transportCalls.h)
        void attachTransport(const OrIntegratorTable *table, OrIntegratorInstance *instance, const OrIntegratorFrame *frame, ITransportCalls *calls = nullptr) {
            integratorTable = table;
            integratorInstance = instance;
            integratorFrame = frame;
            transportCalls = calls;
        }
        // True when the frame's integrator takes visibility samples: the table's structSize covers its `render` slot and the slot is set (a 2.0.0 table and `classic` take the classic path
        // for every object). Decided by the table's own shape, never by its name, so a registered integrator that copies the direct table is rendered through as the direct one is.
        bool integratorRenders() const { return integratorTable != nullptr && integratorCanRender(integratorTable); }
        const OrIntegratorTable *transportTable() const { return integratorTable; }
        OrIntegratorInstance *transportInstance() const { return integratorInstance; }
        const OrIntegratorFrame *transportFrame() const { return integratorFrame; }

        // Spec 042 (Phase 9, M7): shade `numHits` camera hits of `object` one by one (the raytrace hider's per-hit camera shading, `camerahits` `hits`, and its cell fallback hits) and, under an
        // integrator that renders, mark each hit whose closure tree is a full holdout (CRay::matteCell, which CPrimaryBundle::postShade composites as a Matte hit). Classic frames: exactly
        // object->shade(*this, numHits, rays) and no write to a ray.
        void shadeCameraHits(CSurface *object, int numHits, CRay **rays);

        // Spec 042 (D20): light the deferred visibility samples of a bucket through the frame's integrator (visibilitySamples.cpp). Called by a rasterizer's rasterEnd only, once the bucket's
        // samples are drawn and before they are composited; (bucketX, bucketY) take part in the batch keys
        void resolveVisibilitySamples(std::vector<SResolveItem> &items, int bucketX, int bucketY);

    protected:
        // The body of traceRay() with no depth rule: the camera's depth probe, the photon bounce and the continuation of a bundle's own rays
        // (the bundle was admitted by enterRayLevel()) call this one (GitHub #288)
        void traceRayImpl(CShadingContext &ctx, CRay *ray);

        friend class CCellShader; // the raytrace cell shader and its capture dicer shade grids and probe through the producer (spec 054)
        friend class CCellDicer;

        // Shade (displaceOnly FALSE), displace (TRUE) or probe (3) the points written into the context's varyings: builds the point
        // source and the batch description and calls context.shade(ShaderGlobals, IPointSource) (shadingProducer.cpp). `origin` is why the
        // batch exists, stated by the caller (spec 058, no default so every call states it): Displacement exactly when displaceOnly is non-zero;
        // CameraVisibility for a grid or point set shaded because the camera sees the surface (never at ray depth 1 or more, nor in a shadow);
        // TracedRay for the hit of a ray.
        void shadeSurface(CSurface *surface, int uVertices, int vVertices, EShadingDim dim, unsigned int usedParameters, int displaceOnly, libshader::BatchOrigin origin);

        // Shade, displace or probe one grid of a surface at one time (spec 054, contracts/cell-shading.md section 1; gridShading.cpp): writes
        // u = gridParam(umin, umax, udiv, i), v = gridParam(vmin, vmax, vdiv, j) and `time` for the (udiv + 1) x (vdiv + 1) vertices, row-major,
        // into the context's current varyings, runs afterParameters (REYES's coverage mask reads the varyings between the two), then
        // shadeSurface(surface, udiv + 1, vdiv + 1, SHADING_2D_GRID, usedParameters, displaceOnly, origin). It is the one function that shades a camera
        // grid (REYES's grids and strata, the raytrace cells) or a displacement pass of one, so it states the origin from its own flag: Displacement
        // when displaceOnly is non-zero, CameraVisibility otherwise (spec 058). After a full shading (displaceOnly FALSE) it
        // calls the grid-shade observer, if one is installed. REYES's four grid shadings and the raytrace cell shader both go through it.
        void shadeGridVertices(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, float time, unsigned int usedParameters,
                               int displaceOnly, const std::function<void()> &afterParameters = nullptr);

        // Shade one grid at time stratum `timeIndex` (0 .. kFrameTimeStrata, t = timeIndex / kFrameTimeStrata; spec 054, data-model.md section 6) and leave the
        // vertex outputs in the context's varyings: the one function the raytrace cell shader and REYES's strata both shade through, so both take
        // the same parameters, samples and keys. Stratum 0 takes the start-of-shutter sample and the cell rule's keys (the way REYES always shaded
        // time 0); stratum K takes the end-of-shutter sample only when the surface `moves` (a static one has no second key frame); every stratum from
        // 1 on takes the keys cellKey(id, u, v, k, frame, seed) and the batch key mix(cellKey(id, u0, v0, k, ...).full, 0xBA7C4, k), set here as a
        // ray hit's (NQ3: one scheme for all the strata after the first).
        void shadeGridStratum(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax, int timeIndex, bool moves);

        // GitHub #279: the vertices of the next grid shading whose rays are suppressed (one flag per vertex, row-major as the grid; null: none). shadeGridVertices hands it to the
        // shading state for the call and clears it there afterwards, and leaves in `lastTraceSuppressed` how many vertices had a ray suppressed (0: the grid's values hold for every
        // vertex, a vertex outside the mask included). Set by the raytrace cell shader only.
        const unsigned char *gridTraceSuppress = nullptr;
        int lastTraceSuppressed = 0;
        bool lastMaskSensitive = false; // a derivative ran after a suppressed ray: the values of the grid depend on the mask (the cell shader then shades the grid whole)

        // True for the hiders that rasterize (the frame's hider kind). The batch's situation no longer depends on it (spec 058: the producer
        // states the origin); the grid-shade observer's report still carries it.
        virtual bool rasterizes() const { return false; }

        // Trace a bundle's rays, group them by object, shade, postShade/post, continue (the former CShadingContext::trace(CRayBundle *))
        void traceGroups(CRayBundle *bundle);

        // The raytrace hider's cell shading of camera hits (spec 054, contracts/cell-shading.md section 3): null for every other hider and bundle
        CRayBundle *cellBundle = nullptr;
        CCellShader *cellShader = nullptr;

        // The frame's integrator (spec 042, FR-051): set by attachTransport(), read by the hider that runs a `render` slot (Phase 3 on)
        const OrIntegratorTable *integratorTable = nullptr;
        OrIntegratorInstance *integratorInstance = nullptr;
        const OrIntegratorFrame *integratorFrame = nullptr;
        ITransportCalls *transportCalls = nullptr;
        // The scratch of the lighting of deferred samples and cell hits (spec 042, converge: one page chain for the hider's life, rewound at every chunk; a page of the zone's
        // megabyte per chunk was thousands of allocations a frame)
        CMemPage *directScratch = nullptr;

        // The deferred capture (spec 042, T073, data-model.md section 9): while a DeferredCapture guard is open and the frame's integrator renders, shadeSurface() installs the
        // capture consumer on this hider's own context for the call: a Bxdf batch's trees, P, Ng, I and folded Oi go to `captureField` at time key `captureKey`, with Ci = 0 and
        // Oi = Os * presence. The guard restores the previous target; a Surface batch is never delivered to a consumer, so a Surface is not captured.
        CTreeField *captureField = nullptr;
        int captureKey = 0;
        class DeferredCapture {
            public:
                DeferredCapture(CHider &hider, CTreeField *field, int key) : hider_(hider), field_(hider.captureField), key_(hider.captureKey) {
                    hider.captureField = field;
                    hider.captureKey = key;
                }
                ~DeferredCapture() {
                    hider_.captureField = field_;
                    hider_.captureKey = key_;
                }
                DeferredCapture(const DeferredCapture &) = delete;
                DeferredCapture &operator=(const DeferredCapture &) = delete;

            private:
                CHider &hider_;
                CTreeField *field_;
                int key_;
        };

        CShadingContext context; // declared first: built before, destroyed after, the rest of the hider
        openrender::shading::CLightService lightService{context}; // after the context: built with a reference to it, destroyed before it (spec 041)
};

#endif
