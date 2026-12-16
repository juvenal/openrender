/**
 * Project: openRender
 *
 * File: attributes.h
 *
 * Description:
 *   This file defines the interface for attributes.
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
//  File				:	attributes.h
//  Classes				:	CAttributes
//  Description			:	Holds the attributes attached to an object
//
////////////////////////////////////////////////////////////////////////
#ifndef ATTRIBUTES_H
#define ATTRIBUTES_H

#include "common/algebra.h"    // Matrix - vector stuff
#include "common/containers.h" // Misc data structures
#include "common/global.h"     // The global header file
#include "patternTable.h"       // Scoped pattern-node table
#include "stateHandles.h"       // Opaque shader and map handles
#include "stateVocabulary.h"    // EAreaLightMode, EClosureMode
#include "userAttributes.h"    // Attribute dictionary stuff
#include "xform.h"             // Transformations

// Constant definitions for the flag field of the attributes
const unsigned int ATTRIBUTES_FLAGS_INSIDE = 1;                      // Flip the orientation
const unsigned int ATTRIBUTES_FLAGS_CUSTOM_ST = 1 << 1;              // Explicit surface st
const unsigned int ATTRIBUTES_FLAGS_MATTE = 1 << 2;                  // The object is matte
const unsigned int ATTRIBUTES_FLAGS_CUSTOM_BOUND = 1 << 3;           // The bound of the object is explicitly set
const unsigned int ATTRIBUTES_FLAGS_BINARY_DICE = 1 << 4;            // Use binary dicing on the surface
const unsigned int ATTRIBUTES_FLAGS_PRIMARY_VISIBLE = 1 << 6;        // The primitive is visible to the primary rays
const unsigned int ATTRIBUTES_FLAGS_PHOTON_VISIBLE = 1 << 7;         // The primitive is visible to the photon rays
const unsigned int ATTRIBUTES_FLAGS_SPECULAR_VISIBLE = 1 << 9;       // The primitive is visible to the gather/trace/environment rays
const unsigned int ATTRIBUTES_FLAGS_DIFFUSE_VISIBLE = 1 << 10;       // The primitive is visible to the gather/occlusion/diffuse rays
const unsigned int ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE = 1 << 11;  // The primitive is visible to the transmission/shadow rays
const unsigned int ATTRIBUTES_FLAGS_DISPLACEMENTS = 1 << 14;         // The primitive is visible to the photon rays
const unsigned int ATTRIBUTES_FLAGS_ILLUMINATE_FRONT_ONLY = 1 << 17; // During the photon tracing, only photons that hit the front will be traced
const unsigned int ATTRIBUTES_FLAGS_LOD = 1 << 18;                   // A detail range has been specified
const unsigned int ATTRIBUTES_FLAGS_DISCARD_GEOMETRY = 1 << 19;      // Discard geometry calls
const unsigned int ATTRIBUTES_FLAGS_DISCARD_ALL = 1 << 20;           // Discard all calls
const unsigned int ATTRIBUTES_FLAGS_NONRASTERORIENT_DICE = 1 << 21;  // Perform non raster-oriented dicing
const unsigned int ATTRIBUTES_FLAGS_SHADE_HIDDEN = 1 << 22;          // Shade even if occluded
const unsigned int ATTRIBUTES_FLAGS_SHADE_BACKFACE = 1 << 23;        // Shade even if backfacing
const unsigned int ATTRIBUTES_FLAGS_DOUBLE_SIDED = 1 << 24;          // The surface is double sided
const unsigned int ATTRIBUTES_FLAGS_SAMPLEMOTION = 1 << 25;          // Sample the time in tracing rays
const unsigned int ATTRIBUTES_FLAGS_CONSTANT_SHADING = 1 << 26;      // ShadingInterpolation "constant": a micropolygon takes its v0 corner's shaded values

// The minimum shading rate
const float ATTRIBUTES_MIN_SHADINGRATE = C_EPSILON;

///////////////////////////////////////////////////////////////////////
// Class				:	CActiveLight
// Description			:	Holds an active light source instance
// Comments				:
class CActiveLight {
    public:
        CShaderGroupRefTarget *light; // Non-owning: the renderer core's allLights owns the light
        CActiveLight *next;
};

// Which of Surface and Bxdf was bound last in an attribute block (spec 025, FR-010/FR-011). The record
// answers "which one governs the material": no consumer may infer it from which slot is empty.
enum class EMaterialBinding : unsigned char {
    None,   // neither was bound in this block or the blocks it was cloned from
    Surface,
    Bxdf
};

// The shading model
typedef enum {
    SM_MATTE,
    SM_TRANSLUCENT,
    SM_CHROME,
    SM_GLASS,
    SM_WATER,
    SM_DIELECTRIC,
    SM_TRANSPARENT
} EShadingModel;

// The "trimcurve"/"sense" attribute: which side of the trim loops is discarded
typedef enum {
    TS_INSIDE, // Region enclosed by trim loops is discarded (default)
    TS_OUTSIDE // Region enclosed by trim loops is kept; everything outside is discarded
} ETrimSense;

///////////////////////////////////////////////////////////////////////
// Class				:	CTrimLoop
// Description			:	One or more homogeneous rational B-spline curves
//							in (u,v,w) parameter space, connected head-to-tail
//							into a single closed boundary (RiTrimCurve).
// Comments				:
class CTrimLoop {
    public:
        int curveCount;    // Number of curves composing this loop (ncurves[i])
        int *order;        // B-spline order per curve, order[curveCount]
        double *knot;      // Concatenated knot vectors, one run per curve
        double *min, *max; // Parameter-range clamp per curve, min[curveCount]/max[curveCount]
        int *n;            // Control-point count per curve, n[curveCount]
        double *u, *v, *w; // Concatenated homogeneous control points (u,v,w) across all curves
};

///////////////////////////////////////////////////////////////////////
// Class				:	CAttributes
// Description			:	This class encapsulates the attributes attached
//							to a surface. Surfaces that have the same set of
//							attributes share a common clone to avoid unnecessary
//							memory allocation.
// Comments				:
class CAttributes : public CRefCounter {
    public:
        CAttributes();
        CAttributes(const CAttributes *);
        virtual ~CAttributes();

        void addLight(CShaderGroupRefTarget *); // Add or remove a lightsource from the environment (non-owning)
        void removeLight(CShaderGroupRefTarget *);
        void checkParameters();                 // Re-compute the required shader parameters
        CVariable *findParameter(const char *); // Find a shader parameter
        void restore(const CAttributes *other, int shading, int geometrymodification, int geometrydefinition, int /*hiding*/);
        int find(const char *name, const char *category, EVariableType &type, const void *&value, int &intValue, float &floatValue) const;

        CAttributes *next; // points to the next attribute if there's motion blur

        // The shaders attached to the primitive are held through handles and are written only through
        // the bind functions below, each of which recomputes usedParameters.
        const ShaderGroupRef &surface() const { return surfaceSlot; }
        const ShaderGroupRef &displacement() const { return displacementSlot; }
        const ShaderGroupRef &atmosphere() const { return atmosphereSlot; }
        const ShaderGroupRef &interior() const { return interiorSlot; }
        const ShaderGroupRef &exterior() const { return exteriorSlot; }
        const ShaderGroupRef &bxdf() const { return bxdfSlot; } // Holds a Bxdf instance (spec 035: read it with bxdfInstanceOf(), never shaderInstanceOf()); a foreign object is ignored by the answers
        void bindSurface(ShaderGroupRef shader); // Also sets the last-bound record to Surface, even when shader is empty
        void bindBxdf(ShaderGroupRef shader);    // Sets the last-bound record to Bxdf, even when shader is empty
        void bindDisplacement(ShaderGroupRef shader);
        void bindAtmosphere(ShaderGroupRef shader);
        void bindInterior(ShaderGroupRef shader);
        void bindExterior(ShaderGroupRef shader);
        void setDefaultSurface(ShaderGroupRef shader); // RiWorldBegin only; leaves the last-bound record unchanged (FR-024)

        // The single query for which of Surface and Bxdf was bound last (FR-011).
        EMaterialBinding governingMaterial() const { return lastMaterialBinding; }

        CPatternTable patterns; // Scoped pattern-node table (shared copy-on-write between clones)

        unsigned int usedParameters; // The set of used parameters that the shaders need
        unsigned int timeGlobals;    // The part of its time bits (time, dtime, dPdtime) that the shaders read as globals (spec 060, US5)

        vector surfaceColor; // Default surface color and opacity
        vector surfaceOpacity;

        float s[4], t[4]; // The texture coordinates

        vector bmin, bmax; // The custom bounding box if given
        float bexpand;     // Bounding box expansion percentage

        matrix uBasis, vBasis; // The basis for bicubic patches
        int uStep, vStep;      // The step sizes for bicubic patches

        unsigned int flags; // Attribute flags

        float maxDisplacement;      // Maximum amount of displacement in camera system
        char *maxDisplacementSpace; // The current space in which the maximum displacement is given

        CActiveLight *lightSources; // The list of active light sources

        // Area-light binding (spec 057, FR-001): the light whose geometry the objects created now are. Identity only,
        // never dereferenced here (the renderer core's allLights owns the light); nullptr outside an area-light scope.
        // Copied with the block, so AttributeBegin inherits it and AttributeEnd restores the enclosing block's.
        const CShaderGroupRefTarget *areaLight;
        int areaLightSamples;          // Attribute "arealight" "int samples": object level count, 0 = not set
        EAreaLightMode areaLightMode;  // Attribute "arealight" "string mode": object level mode, Unset = not set

        float shadingRate;  // Shading rate for this primitive
        float focusFactor; // Shading rate relaxation per pixel of circle of confusion (0: none)
        float motionFactor; // Amount to increase shading rate when motion blurring

        char *name; // The name of the object if any

        int numUProbes, numVProbes; // The samples to gather when estimating the extend of a patch
        int minSplits;              // The minimum number of splits
        float rasterExpand;         // The expansion coefficient during the sampling
        float bias;                 // The bias amount expressed in the camera coordinates

        float tessellationTolerance; // Retired (spec 021, FR-023): parsed and stored, read by nothing

        char transmissionHitMode; // Either: 'p' = Look at the primitive   or   's' = Execute the shader
        char specularHitMode;     // Either: 'p' = Look at the primitive   or   's' = Execute the shader
        char diffuseHitMode;      // Either: 'p' = Look at the primitive   or   's' = Execute the shader
        char cameraHitMode;       // Either: 'p' = Look at the primitive   or   's' = Execute the shader

        int emit;           // The number of photons to emit from this light source
        float relativeEmit; // The relative emittance

        EShadingModel shadingModel; // The surface shading model

        char *shaderFormat; // "slo" or "rslo" shader format preference

        // Attribute "shade" "closuremode" (spec 035): the object level mode, Unset = not set (the scene mode, then color, decide). Copied with the
        // block like shaderFormat, so AttributeBegin inherits it and AttributeEnd restores the enclosing one's.
        EClosureMode closureMode;

        // Attribute "shade" "surfacefallback" (spec 042): the object level value, Unset = not set (the option's decides). Copied with the other attributes
        SurfaceFallback surfaceFallback;

        // Blobby implicit-surface fidelity (spec 015, FR-025). Negative
        // means "never set", in which case the cell size is derived from
        // the primitive's own field extent, so a scene that never sets it
        // still renders smoothly at typical framing. Zero is deliberately
        // *not* the unset marker: an author who writes 0 explicitly gets a
        // diagnostic, which a zero default would make impossible to tell
        // apart from silence.
        float blobbyTolerance;

        char *globalMapName;              // The name of the global photon map
        char *causticMapName;             // The name of the caustic photon map
        MapRef globalMap;                 // The global photon map
        MapRef causticMap;                // The caustic photon map
        char *irradianceHandle;           // The irradiance cache
        char *irradianceHandleMode;       // The irradiance cache mode
        float irradianceMaxError;         // The error threshold for the irradiance cache
        float irradianceMaxPixelDistance; // The maximum pixel distance between the samples for trradiance caching
        int photonEstimator;              // The total number of photons to use to estimate irradiance
        float photonIor[2];               // Index of refraction range used for the dielectic shading model
        int maxDiffuseDepth;              // The maximum number of diffuse bounces before going to the photon map
        int maxSpecularDepth;             // The maximum number of specular bounces before giving up
        int shootStep;                    // The step size for shooting rays for the attached object

        float lodRange[4]; // LOD variables
        float lodSize;
        float lodImportance;

        int numPendingTrimLoops;     // Number of loops in pendingTrimLoops (0 if none)
        CTrimLoop *pendingTrimLoops; // Pending TrimCurve loops (RiTrimCurve) for the next NuPatch in scope; heap-owned, nullptr if none
        ETrimSense trimSense;        // Backing storage for Attribute "trimcurve" "sense" (default TS_INSIDE)

        CUserAttributeDictionary userAttributes; // Duh.

        static char findHitMode(const char *mode);
        static const char *findHitMode(char mode);
        static EShadingModel findShadingModel(const char *name);
        static const char *findShadingModel(EShadingModel model);
        static char *setShaderFormat(const char *format);

    private:
        ShaderGroupRef surfaceSlot; // Shaders attached to the primitive
        ShaderGroupRef displacementSlot;
        ShaderGroupRef atmosphereSlot;
        ShaderGroupRef interiorSlot;
        ShaderGroupRef exteriorSlot;
        ShaderGroupRef bxdfSlot;
        EMaterialBinding lastMaterialBinding = EMaterialBinding::None;
};

#endif
