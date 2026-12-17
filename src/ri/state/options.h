/**
 * Project: openRender
 *
 * File: options.h
 *
 * Description:
 *   This file defines the interface for options.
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
//  File				:	options.h
//  Classes				:	COptions
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef OPTIONS_H
#define OPTIONS_H

#include "common/algebra.h"
#include "common/containers.h"
#include "common/global.h"
#include "common/rendererc.h"
#include "common/sampling.h"
#include "common/riVocabulary.h"
#include "ri_config.h"
#include "stateHandles.h"
#include "stateVocabulary.h"
#include "userAttributes.h"
#include "xform.h"

// Possible projections
typedef enum {
    OPTIONS_PROJECTION_PERSPECTIVE, // Perspective projection
    OPTIONS_PROJECTION_ORTHOGRAPHIC // Orthographic projection
} EProjectionType;

// The search paths are kept as a linked list of the following items
typedef struct TSearchpath {
        char *directory;
        TSearchpath *next;
} TSearchpath;

// This is the depth filter type
typedef enum {
    DEPTH_MIN,
    DEPTH_MAX,
    DEPTH_AVG,
    DEPTH_MID
} EDepthFilter;

// Options flags
const unsigned int OPTIONS_FLAGS_CUSTOM_SCREENWINDOW = 1 << 0;    // The screenwindow is fixed
const unsigned int OPTIONS_FLAGS_CUSTOM_FRAMEAR = 1 << 1;         // The frame aspect ratio is fixed
const unsigned int OPTIONS_FLAGS_CUSTOM_RESOLUTION = 1 << 2;      // The resolution is fixed
const unsigned int OPTIONS_FLAGS_CUSTOM_CLIPPING = 1 << 3;        // The near/far clipping planes have been set by user
const unsigned int OPTIONS_FLAGS_FALSECOLOR_RAYTRACES = 1 << 4;   // Create a false color image of the effort being spent on the image
const unsigned int OPTIONS_FLAGS_INHERIT_ATTRIBUTES = 1 << 12;    // The object instance inherit attributes from the parent
const unsigned int OPTIONS_FLAGS_MOTIONBLUR = 1 << 13;            // We have motion blur in the scene (shutter open != shutter close)
const unsigned int OPTIONS_FLAGS_FOCALBLUR = 1 << 14;             // We have depth of field in the scene
const unsigned int OPTIONS_FLAGS_DEEP_SHADOW_RENDERING = 1 << 16; // We're rendering a deep shadow map
const unsigned int OPTIONS_FLAGS_USE_RADIANCE_CACHE = 1 << 17;    // Use the new radiance cache
const unsigned int OPTIONS_FLAGS_PROGRESS = 1 << 18;              // Display the progress
const unsigned int OPTIONS_FLAGS_SAMPLESPECTRUM = 1 << 19;        // Sample the spectrum in photon hider
const unsigned int OPTIONS_FLAGS_SAMPLEMOTION = 1 << 20;          // We want the hider to sample motion blur (perform motion blur)

///////////////////////////////////////////////////////////////////////
// Class				:	COptions
// Description			:	This class settings that are constant accross a frame
// Comments				:
class COptions {
    public:
        ///////////////////////////////////////////////////////////////////////
        // Class				:	CDisplay
        // Description			:	Holds a display setting
        // Comments				:
        class CDisplay {
            public:
                ///////////////////////////////////////////////////////////////////////
                // Class				:	TDisplayParameter
                // Description			:	Holds a display parameter
                // Comments				:
                typedef struct {
                        char *name;
                        EDisplayParameterType type;
                        int numItems;
                        void *data;
                } TDisplayParameter;

                CDisplay();
                CDisplay(const CDisplay *);
                ~CDisplay();

                char *outDevice;  // The name of the out device
                char *outName;    // The name of the image
                char *outSamples; // The samples to go into the display
                CDisplay *next;
                float quantizer[5]; // The quantization data

                RtDisplayStartFunction startFunction; // For custom displays
                RtDisplayDataFunction dataFunction;
                RtDisplayFinishFunction finishFunction;

                int numParameters;
                TDisplayParameter *parameters;
        };

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CClipPlane
        // Description			:	Holds a user defined clip plane description
        // Comments				:
        class CClipPlane {
            public:
                CClipPlane();
                CClipPlane(const CClipPlane *);

                vector normal;    // Normal vector in camera space
                float d;          // normal.P+d=0;
                CClipPlane *next; // Next clipping plane
        };

        COptions();
        COptions(const COptions *);
        virtual ~COptions();

        // The following method is used to convert from a custom color space to RGB if- entered
        void convertColor(vector &c, const float *f) const;

        // Guess where to search by looking into the extension
        TSearchpath *pickSearchpath(const char *name);

        // Find a particular option
        int find(const char *name, const char *category, EVariableType &type, const void *&value, int &intValue, float &floatValue) const;

        ////////////////////////////////////////////////////////////////////
        // options start here
        ////////////////////////////////////////////////////////////////////
        int xres, yres; // Output resolution

        int frame; // The frame number given by frameBegin

        float pixelAR; // Pixel aspect ratio
        float frameAR; // Frame aspect ratio

        float cropLeft, cropRight, cropTop, cropBottom;         // The crop window
        float screenLeft, screenRight, screenTop, screenBottom; // The screen window

        float clipMin, clipMax; // Clipping bounds

        float pixelVariance; // The maximum tolerable pixel color variation

        float jitter; // Amount of jitter in samples

        char *hider;                     // Hider name

        // The Integrator statement (spec 030): the name ("classic" by default; resolved at frame begin, like the hider's),
        // the reserved string parameter "handle", and the statement's other parameters. Graphics State stores plain data
        // and includes no Transport header. Replaced together by each Integrator statement (the last wins), deep-copied
        // with the options.
        char *integrator;
        char *integratorHandle;
        // One parameter of the statement. `type` is the TYPE_* of the common variable grammar (EVariableType), not
        // EDisplayParameterType. `data` is normalised once, at statement time, so an integrator's configure receives it
        // unconverted: TYPE_FLOAT float[numItems]; TYPE_COLOR, TYPE_POINT, TYPE_VECTOR and TYPE_NORMAL float[numItems * 3];
        // TYPE_MATRIX float[numItems * 16]; TYPE_INTEGER int[numItems]; TYPE_STRING an array of numItems strdup'ed strings
        // (char *[numItems]). Arrays are allocated with new[]; the strings with strdup (free).
        struct CTypedParameter {
                char *name;
                int type;
                int numItems;
                void *data;
        };
        int numIntegratorParameters;
        CTypedParameter *integratorParameters; // new CTypedParameter[numIntegratorParameters], or NULL

        // Releases a list of the shape above (the name, the data and the array itself); nullptr is allowed.
        static void freeIntegratorParameters(CTypedParameter *parameters, int n);
        const char *defaultShaderFormat; // nullptr → hardcoded "slo" fallback

        // Opt-in disk cache for the runtime-synthesized (non-TIFF)
        // texture-source fallback (spec 020, 020-runtime-tile-paging).
        // Set via `Option "texturecache" "enable"/"directory"`
        // (contracts/texturecache-option.md). textureCacheDirectory is
        // nullptr when unset -> resolved to a system temp/cache
        // directory at first use, matching defaultShaderFormat's own
        // nullable-owned-string convention above.
        bool textureCacheEnabled;
        const char *textureCacheDirectory;

        // Image I/O backend (spec 048): `Option "imageio" "backend"`. Legacy unless OIIO is asked for, and
        // it stays Legacy in a build without OIIO.
        EImageIOBackend imageBackend;

        // Which primary source's assignment of blobby opcodes 4 and 5 is in
        // force (spec 015, FR-013). Scene-wide, resolved once per primitive
        // at construction rather than branched per evaluation point.
        int blobbyOpcodeOrder;

        // Area lights (spec 057, FR-018, FR-019): the scene level sample count and mode of Option "arealight". Defaults 16 and
        // Full; the token and its parsing are added with the controls. Read once per frame by the emitter registry.
        int areaLightSamples;
        EAreaLightMode areaLightMode;

        // Option "shadingrate" "camerahits" (spec 054, FR-050): how a raytrace camera hit is shaded. Read once per frame by beginFrameParams()
        CameraHitShading cameraHits;
        // Option "shade" "closuremode" (spec 035): the scene mode, Unset = no statement (every object then renders as color unless its attribute says
        // otherwise). Copied with the block by the memberwise copy, so FrameEnd restores it.
        EClosureMode closureMode;

        // Option "shade" "surfacefallback" (spec 042): what the direct integrator does with a Surface-governed batch; the default is Emission, and classic stores and never reads it
        SurfaceFallback surfaceFallback;

        TSearchpath *archivePath;    // RIB search path
        TSearchpath *proceduralPath; // Procedural primitive search path
        TSearchpath *texturePath;    // Texture search path
        TSearchpath *shaderPath;     // Shader search path
        TSearchpath *displayPath;    // Display search path
        TSearchpath *modulePath;     // Search path for openRender modules
        TSearchpath *geometryPath;   // Geometry search path

        int pixelXsamples, pixelYsamples; // Number of samples to take in X and Y

        float gamma, gain; // Gamma correction stuff

        float pixelFilterWidth, pixelFilterHeight; // Pixel filter data
        RtFilterFunc pixelFilter;
        int pixelFilterMode; // FILTER_MODE_PRECOMPUTED or FILTER_MODE_CONTINUOUS

        static const int FILTER_MODE_PRECOMPUTED = 0;
        static const int FILTER_MODE_CONTINUOUS = 1;

        float colorQuantizer[5]; // The quantization data
        float depthQuantizer[5];

        vector opacityThreshold;     // The opacity threshold
        vector zvisibilityThreshold; // The visibility threshold for z files and noncomp aovs

        CDisplay *displays; // List of displays to send the output

        CClipPlane *clipPlanes; // List of used defined clipping planes

        float relativeDetail; // The relative detail multiplier

        EProjectionType projection; // Projection type
        float fov;                  // Field of view for perspective projection

        int nColorComps; // Custom color space stuff
        float *fromRGB, *toRGB;

        float fstop, focallength, focaldistance; // Depth of field stuff

        float shutterOpen, shutterClose; // Motion blur stuff
        float shutterOffset;             // Shutter offset

        unsigned int flags; // Flags

        ////////////////////////////////////////////////////////////////////
        // openRender dependent options
        ////////////////////////////////////////////////////////////////////

        int endofframe; // The end of frame statstics number
        char *filelog;  // The name of the log file

        int numThreads; // The number of threads working

        int maxTextureSize; // Maximum amount of texture data to keep in memory (in bytes)

        int maxBrickSize; // Maximum amount of brick data to keep in memory (in bytes)

        int maxGridSize; // Maximum number of points to shade at a time

        int maxRayDepth; // Maximum raytracing recursion depth

        int maxPhotonDepth; // The maximum number of photon bounces

        int bucketWidth, bucketHeight; // Bucket dimentions in samples

        int netXBuckets, netYBuckets; // The meta bucket size

        int threadStride; // The number of buckets to distribute to threads at a time

        int geoCacheMemory; // The ammount of memory to dedicate to tesselation caches

        int maxEyeSplits; // Maximum number of eye splits
                          // The number of times the bucket will be rendered

        float tsmThreshold; // Transparency shadow map threshold

        char *causticIn, *causticOut; // The caustics in/out file name
        char *globalIn, *globalOut;   // The global photon map

        int numEmitPhotons; // The number of photons to emit for the scene

        int shootStep; // The number of rays to shoot at a time

        EDepthFilter depthFilter; // Holds the depth filter type

        // Option "sampling" (spec 039)
        openrender::sampling::Backend samplingBackend; // "sampler"; Sobol by default
        uint32_t samplingSeed;                         // "seed", any integer reinterpreted as uint32

        CUserAttributeDictionary userOptions; // User options

        ShaderGroupRef imager; // Active imager shader (empty if none)
};

TSearchpath *optionsGetSearchPath(const char *, TSearchpath *); // Compute the search path

#endif
