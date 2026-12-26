/**
 * Project: openRender
 *
 * File: shader.h
 *
 * Description:
 *   This file defines the interface for shader.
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
//  File				:	shader.h
//  Classes				:	CShader
//							CShaderInstance
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef SHADER_H
#define SHADER_H

#include <atomic>
#include <string>
#include <utility>
#include <vector>
#include "shaderBackend.h" // SInitRerun
#include "common/containers.h"
#include "common/global.h"
#include "common/os.h"
#include "config.h" // OPENRENDER_HAVE_LLVM
#include "common/fileResource.h"
#include "common/refCounter.h"
#include "stateHandles.h" // CShaderGroupRefTarget: the base of CShaderInstance (Shading -> Graphics State)
#include "common/rendererc.h"
#include "common/riVocabulary.h"
#include "ri_config.h"
#include "common/variable.h"
#include "xform.h"

// Forward references
class CShader;
class CShaderInstance;
class CMemPage;
class CShadingContext;
class CAttributes;
class CDSO;
class IShaderBackend;
class CShaderPayload;

// Meanings of the accessor field of TArgument
const unsigned int SL_IMMEDIATE_OPERAND = 0; // Constants
const unsigned int SL_GLOBAL_OPERAND = 1;    // Global variable references
const unsigned int SL_VARYING_OPERAND = 2;   // Local variable references (this includes parameters)

// This structure holds an argument for a code
typedef struct {
        int numItems;               // The number of items to step for this variable (0 for constants,parameters, cardinality for variables,globals)
        unsigned char accessor;     // The type of the variable (SL_IMMEDIATE,SL_PARAMETER,SL_VARIABLE,SL_GLOBAL)
        unsigned char bytesPerItem; // The number of bytes per item
        int varyingStep;            // Used to store whether operand is uniform (step 0) or varying (step) ... important PADDING also
        unsigned int index;         // The index of the variable in the corresponding entry array
} TArgument;

// This structure holds a code
// In the future, we may want to make this a class
//    and have the shading language opcodes subclass from it
typedef struct {
        int opcode;                 // The opcode
        unsigned char uniform;      // TRUE if all the arguments are uniform
        unsigned char numArguments; // The number of stack arguments
        unsigned short callSite;    // The call-site ordinal of a stochastic instruction (spec 039), 0 otherwise
        TArgument *arguments;       // The array of arguments
        CDSO *dso;                  // If this is a DSO, points to the DSO function
} TCode;

// Shader types
const unsigned int SL_SURFACE = 0;
const unsigned int SL_LIGHTSOURCE = 1;
const unsigned int SL_DISPLACEMENT = 2;
const unsigned int SL_ATMOSPHERE = 3;
const unsigned int SL_IMAGER = 4;

// Shader flags
const unsigned int SHADERFLAGS_NONAMBIENT = 1;
const unsigned int SHADERFLAGS_NONDIFFUSE = 2;
const unsigned int SHADERFLAGS_NONSPECULAR = 4;

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderData
// Description			:	This class records extra data for a shader instance
// Comments				:
class CShaderData {
    public:
        CShaderData() {}
        virtual ~CShaderData() {}
};

///////////////////////////////////////////////////////////////////////
// Class				:	CLightShaderData
// Description			:	This class records data for a light
// Comments				:
class CLightShaderData : public CShaderData {
    public:
        int nonDiffuseIndex;
        int nonDiffuseStep;
        int nonSpecularIndex;
        int nonSpecularStep;

        CLightShaderData() {
            nonDiffuseIndex = -1;
            nonSpecularIndex = -1;
            nonDiffuseStep = 0;
            nonSpecularStep = 0;
        }
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShader
// Description			:	The backend-neutral description of a loaded shader (spec 033, FR-007)
// Comments				:	What a shader of any format has: its name (CFileResource), type, parameters, used parameters, flags and
//							light data. The backend that loaded it and the payload only that backend understands (the bytecode, the
//							constant tables, the strings and the frame layout, or the JIT entry points: shaderPayload.h) are the two
//							last members; the payload is owned and deleted with the description.
class CShader : public CFileResource {
    public:
        CShader(const char *);
        ~CShader();

        int type; // Type of the shader

        CVariable *parameters; // List of parameters

        int usedParameters;

        // Spec 044: the language level the object states with its marker (`#!format` in a .rslo, the node openrender.shader.format in a .slo): "2.0" for an
        // object that uses a feature exclusive to RSL 2.0, "" for every other (an RSL 1 object, whatever its format minor)
        std::string languageVersion;

        // Spec 052 (E10): the named space ("shader", "world") a vector-valued parameter's default is written in, by parameter name. Filled by the
        // .rslo loader from what it already parses and read only by the shading runtime library (OrRslsParameter.space); a .slo has none.
        std::vector<std::pair<std::string, std::string>> parameterSpaces;

        // Spec 060 (US5): only the PARAMETER_TIME, PARAMETER_DTIME and PARAMETER_DPDTIME bits that come from the shader reading the
        // global `time`, `dtime` or `dPdtime` itself, never from a builtin's own row (shadow(), environment(), transmission() and
        // visibility() set the bits in usedParameters because their rays carry a time; a frame that only calls them is still).
        unsigned int timeGlobals;

        // Spec 041 (FR-014, FR-021): true when the shader calls shadow(), visibility(), transmission() or environment() itself, which is how a light that traces its own
        // shadow rays is told from one that does not (the classic adapter's visibility rule, contracts/visibility.md). Read, never written to the object: the .rslo loader sets it
        // from the functions the code resolves, the .slo loader from the op_* functions the module declares. A separate field, not a SHADERFLAGS_* bit (`flags` is published).
        bool lightVisibilityEvidence;

        unsigned int flags; // shadows of parent data (to support hcShaders)
        CShaderData *data;  // Additional data (owned by CShader)

        const IShaderBackend *backend; // The backend that loaded this shader, and runs its instances
        CShaderPayload *payload;       // What only that backend understands (owned)

        // The deprecated spellings this description has warned about (spec 060, FR-019): one bit each, set with fetch_or so that the warning is printed once per
        // shader description however many threads, call sites and points meet the spelling. Mutable: an instance reaches its description through a const pointer.
        enum : unsigned { DEPRECATED_SHADOW_NAME = 1, DEPRECATED_SAMPLEBASE = 2, UNKNOWN_GATHER_CATEGORY = 4 }; // the last: a gather() category that is not "", "illuminance" or "samplepattern" (GitHub #202)
        mutable std::atomic<unsigned> deprecationWarned{0};
        // True for the first caller of `spelling` on this description
        bool firstDeprecation(unsigned spelling) const { return (deprecationWarned.fetch_or(spelling) & spelling) == 0; }

        // The run-time array errors this description has reported (spec 044, R9): one bit per kind, set with fetch_or, so each kind is reported once per shader
        // description however many threads, instances, call sites and points meet it (contracts/diagnostics.md section 3).
        enum : unsigned { ARRAY_ERROR_INDEX = 1, ARRAY_ERROR_POP = 2, ARRAY_ERROR_LENGTH = 4, ARRAY_ERROR_LIMIT = 8, ARRAY_ERROR_COPY = 16 };
        mutable std::atomic<unsigned> arrayErrors{0};
        // True for the first caller of `kind` on this description
        bool firstArrayError(unsigned kind) const { return (arrayErrors.fetch_or(kind) & kind) == 0; }

        // Work out the light flags and the CLightShaderData indices from the parameters. A load-time helper of the RSL loaders: numGlobals
        // is the frame layout's count of global parameters (CRslPayload::numGlobals)
        void analyse(int numGlobals);
};

///////////////////////////////////////////////////////////////////////
// Class				:	CShaderInstance
// Description			:	This class encapsulates an instance of a shader
// Comments				:
class CShaderInstance : public CShaderGroupRefTarget {
    public:
        CShaderInstance(CAttributes *, CXform *);
        virtual ~CShaderInstance();

        virtual void illuminate(CShadingContext *, float **) = 0;
        virtual void setParameters(int, const char **, const void **) = 0;
        virtual int getParameter(const char *, void *, CVariable **, int *) = 0;
        // The stored type of a parameter and the number of floats it holds in all (array items included), without
        // writing anything: the services decide a TypeMismatch (spec 026, FR-026) from it before getParameter() writes
        // the destination. The default is "unknown, no check" (the hard-coded lights); the programmable instance
        // answers from its parameters, with the loop getParameter() uses.
        virtual bool getParameterShape(const char *name, EVariableType &type, int &numFloats) const {
            (void)name;
            (void)type;
            (void)numFloats;
            return false;
        }
        virtual void execute(CShadingContext *, float **) = 0;
        virtual unsigned int requiredParameters() = 0;
        // The time bits of requiredParameters() that are a global read (CShader::timeGlobals); 0 for an instance with no description
        virtual unsigned int timeGlobals() const { return 0; }
        virtual const char *getName() = 0;
        virtual float **prepare(CMemPage *&, float **, int) = 0;
        // GitHub #285 (services 2.8.0): after prepare() and the batch's complete(), the defaults of an instance whose init read a moving
        // coordinate system are replaced, point by point, with what the init gives at each point's shutter fraction. `locals` is what prepare()
        // returned, `numVertices` the batch's count after any derivative expansion and `fraction` the 0..1 fractions (CShadingState::shutterFraction).
        // The default does nothing (an instance with no such defaults: every instance of a static frame).
        virtual void refreshMovingDefaults(float **locals, int numVertices, const float *fraction) {
            (void)locals;
            (void)numVertices;
            (void)fraction;
        }
        // The description this instance was made from: the dispatcher's way to the backend that runs it
        virtual const CShader *shaderDescription() const = 0;

        void createCategories();

        CVariable *parameters; // The list of parameter (cloned from the parent)
        CXform *xform;
        int *categories; // Categories for light shaders
        unsigned int flags;
        CShaderData *data; // Extra non-instance data
                           // simply referenced here (not owned)

        // The instance's own identity for the sampler (spec 039): the RIB light handle when the
        // instance has one, otherwise its number in the order the scene created shader instances.
        // It is part of the shader key of its draws, so two instances of one shader draw from
        // streams of their own and neither depends on the other's draws or on whether the
        // other exists. 0 until the renderer core sets it.
        uint64_t instanceKey;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CProgrammableShaderInstance
// Description			:	This class encapsulates an instance of a programmable shader
// Comments				:
class CProgrammableShaderInstance : public CShaderInstance {

        ///////////////////////////////////////////////////////////////////////
        // Class				:	CAllocatedString
        // Description			:	We use this class to keep track of the allocated strings for parameters
        // Comments				:
        class CAllocatedString {
            public:
                char *string;
                CAllocatedString *next;
        };

    public:
        CProgrammableShaderInstance(CShader *, CAttributes *, CXform *);
        virtual ~CProgrammableShaderInstance();

        void illuminate(CShadingContext *, float **);
        void setParameters(int, const char **, const void **);
        int getParameter(const char *, void *, CVariable **, int *); // Get the value of a parameter
        bool getParameterShape(const char *, EVariableType &, int &) const;
        void execute(CShadingContext *, float **);                   // Execute the shader
        unsigned int requiredParameters();
        unsigned int timeGlobals() const { return parent->timeGlobals; }
        const char *getName();
        float **prepare(CMemPage *&, float **, int);
        void refreshMovingDefaults(float **locals, int numVertices, const float *fraction);
        const CShader *shaderDescription() const { return parent; }

        // GitHub #285: set by the bind-time init when a lookup in it answered a second key (a system that moves over the shutter): the
        // defaults it computed are only the shutter-open ones, and refreshMovingDefaults() makes them the points' own
        bool movingDefaults = false;
        // The parameters a RIB statement gave a value for: the refresh leaves them alone (the value is the statement's, not the init's)
        std::vector<const CVariable *> setByStatement;

        // A copy of `s` that lives as long as this instance (freed with `strings`). The bind-time init stores the strings it
        // computes (concat, format, ...) in parameter defaults, which outlive the arena region bind() runs the init in (GitHub #192).
        const char *persistString(const char *s);

        CAllocatedString *strings; // The strings we allocated for parameters
        CShader *parent;           // The parent shader
    private:
        int setParameter(const char *, const void *);
};


namespace libshader {

    // The bind-time init of a shader instance's parameter defaults (spec 033, #134). ShadingSystem::bind() runs the backend's init
    // itself, inside arenaBegin/arenaEnd(globalArena); this is the same call, for a caller that holds a bare instance (the
    // ShadingSystem_BindUnknownSpace test). Runs the init of the backend that loaded the shader (its description's backend).
    void initialiseInstance(CProgrammableShaderInstance &instance);

    // The interpreter's body (rsloInit.cpp); the JIT's is the .slo backend's (sloBackend.cpp)
    // With `rerun` (GitHub #285) the same init runs for the points of a shading call: see SInitRerun.
    void initialiseRsloInstance(CProgrammableShaderInstance &instance, const SInitRerun *rerun = nullptr);

} // namespace libshader

#endif
