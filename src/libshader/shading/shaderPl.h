/**
 * Project: openRender
 *
 * File: shaderPl.h
 *
 * Description:
 *   This file defines the interface for shaderPl.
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
//  File				:	shaderPl.h
//  Classes				:	CPLLookup
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef SHADERPL_H
#define SHADERPL_H

#include "common/global.h"
#include "common/riVocabulary.h"
#include "ri_config.h"
#include "photonLookup.h" // IPhotonLookup: the map a photonmap() call site holds
#include <cstddef>

// Forward declarations
struct CShadingScratch;
class CAttributes;
class CShaderInstance;

///////////////////////////////////////////////////////////////////////
// Class				:	CPLLookup
// Description			:	This class encapsulates a parameter list
// Comments				:	The shader commands that have a parameter list must derive from this class
class CPLLookup {
    public:
        CPLLookup();
        virtual ~CPLLookup();

        // This function must be overwritten to bind a particular variable
        virtual void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        // This function can be overridden to perform initialization not dependant on values
        virtual void init(CShadingScratch *, const CAttributes *) {}
        // This function can be overridden to perform initialization dependant on values
        virtual void postBind(CShadingScratch *) {}
        void add(const char *name, int opIndex, int step, void *data, size_t dest);

        const void *instance; // The instance that has the PL
        const void *code;     // The code that has the PL

        ///////////////////////////////////////////////////////////////////////
        // Class				:	TParamBinding
        // Description			:	This struct holds a parameter binding
        // Comments				:
        typedef struct TParamBinding {
                const char *name; // The name of the variable (used only for debugging)
                int opIndex;      // The operand index to copy
                int step;         // The step size
                size_t dest;      // The destination offset
        } TParamBinding;

        int numUniforms;         // The number of bindings we have
        TParamBinding *uniforms; // The array of bindings

        int numVaryings;
        TParamBinding *varyings;

        CPLLookup *next; // To maintain a linked list
};

struct TextureHandle; // ri/texture/textureSystem.h
class CTexture3d;
class CPointHierarchy;

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Description			:	This class encapsulates a texture lookup
// Comments				:
class CTextureLookup : public CPLLookup {
    public:
        CTextureLookup();
        ~CTextureLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);

        // static helper for irradiance cache lookups
        static void staticInit(CShadingScratch *scratch);

        TextureHandle *map;
        RtFilterFunc filter;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTraceLookup
// Description			:	For trace/transmission
// Comments				:
class CTraceLookup : public CPLLookup {
    public:
        CTraceLookup();
        ~CTraceLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);
};

///////////////////////////////////////////////////////////////////////
// Class				:	CEnvironmentLookup
// Description			:	This class encapsulates an environment lookup
// Comments				:	We are derived from trace lookup since we can spawn rays
class CEnvironmentLookup : public CTraceLookup {
    public:
        CEnvironmentLookup();
        ~CEnvironmentLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);

        TextureHandle *map;
        RtFilterFunc filter;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShadowLookup
// Description			:	The parameter list of shadow() (spec 060, FR-012 to FR-015)
// Comments				:	An environment lookup that also binds "sblur" and "tblur", and whose "bias" is the map's depth bias: it reaches the
//							shadow-map comparison only, a traced call always takes the attribute's trace bias (rayintro)
class CShadowLookup : public CEnvironmentLookup {
    public:
        CShadowLookup();
        ~CShadowLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);
};

///////////////////////////////////////////////////////////////////////
// Class				:	CPhotonMapLookup
// Description			:	This class encapsulates an environment lookup
// Comments				:
class CPhotonMapLookup : public CPLLookup {
    public:
        CPhotonMapLookup();
        ~CPhotonMapLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);

        openrender::shading::IPhotonLookup *map;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CMapInfoLookup
// Description			:	This class encapsulates an environment lookup
// Comments				:
class CMapInfoLookup : public CPLLookup {
    public:
        CMapInfoLookup();
        ~CMapInfoLookup();

        TextureHandle *map;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CGlobalIllumLookup
// Description			:	This class encapsulates a global illumination lookup
// Comments				:
class CTexture3dLookup : public CPLLookup {
    public:
        CTexture3dLookup();
        ~CTexture3dLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);
        void postBind(CShadingScratch *scratch);

        CTexture3d *map; // The texture we're lookup up
        int numChannels; // The number of channels bake3d provides
        const char *channelName[TEXTURE3D_MAX_CHANNELS];
        int channelIndex[TEXTURE3D_MAX_CHANNELS];
        int channelEntry[TEXTURE3D_MAX_CHANNELS];
        int channelSize[TEXTURE3D_MAX_CHANNELS]; // Entry points for every channel
        int channelBytes[TEXTURE3D_MAX_CHANNELS]; // The size of every channel's destination in bytes, as the call declared it (occlusion/indirectdiffuse)

        // With no map to resolve against, a channel is as large as its destination (a count of floats, as resolve() gives it): the
        // lookup writes zeros of that size. Idempotent, it runs on every call while there is no map (GitHub #158)
        void sizeChannelsWithoutMap() {
            for (int i = 0; i < numChannels; i++)
                channelSize[i] = channelBytes[i] / (int)sizeof(float);
        }
};

///////////////////////////////////////////////////////////////////////
// Class				:	CGlobalIllumLookup
// Description			:	This class encapsulates a global illumination lookup
// Comments				:	We are derived from texture3D since we're a 3D texture
class COcclusionLookup : public CTexture3dLookup {
    public:
        COcclusionLookup();
        ~COcclusionLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);
        void postBind(CShadingScratch *scratch);

        TextureHandle *environment; // The environment map to use
        CTexture3d *pointHierarchy; // The point hierarchy to use
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTextureLookup
// Description			:	This class holds information about a particular texture lookup
// Comments				:
class CFilterLookup : public CPLLookup {
    public:
        CFilterLookup();
        ~CFilterLookup();

        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);

        RtStepFilterFunc filter; // The filter function
};

class CGatherRay;

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherVariable
// Description			:	Encapsulates a variable to be saved
// Comments				:
class CGatherVariable {
    public:
        virtual ~CGatherVariable() {}
        virtual void record(float *, int, CGatherRay **, float **varying) = 0;
        // The global variable (VARIABLE_*) this output reads from the shaded hit, or -1 (spec 056: the gather miss step records only Ci and Oi)
        virtual int globalEntry() const { return -1; }

        CGatherVariable *next; // The next item in the linked list
        int shade;             // TRUE if this variable requires shading
        int destIndex;         // The destination index
};

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherLookup
// Description			:	Lookup parameters for the gather
// Comments				:
class CGatherLookup : public CPLLookup {
    public:
        CGatherLookup();
        ~CGatherLookup();

        void addOutput(const char *, int, CShaderInstance *shader);
        void bind(const char *name, int &opIndex, int step, void *data, CShaderInstance *shader);
        void init(CShadingScratch *scratch, const CAttributes *attributes);

        CGatherVariable *outputs;         // These are the outputs that require shading
        int numOutputs;                   // The number of outputs
        CGatherVariable *nonShadeOutputs; // These are the outputs that do not require shading
        int numNonShadeOutputs;           // The number of outputs that don't need shading
};

#endif
