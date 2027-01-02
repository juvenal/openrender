/**
 * Project: openRender
 *
 * File: sloLoader.cpp
 *
 * Description:
 *   parseSloShader(): the loader of a standalone .slo LLVM bitcode file, moved here verbatim from the
 *   renderer core (src/ri/render/rendererFiles.cpp) by spec 026 (Q5). It references no CRenderer
 *   member, so it belongs to Shading beside parseShader() (the .rslo loader, rslo.y); since spec 033 the
 *   JIT backend (sloBackend.cpp) calls it and the shading system (shadingSystem.cpp) chooses the backend.
 *   With the JIT off (OPENRENDER_HAVE_LLVM not defined) this file compiles to nothing.
 *
 *   Extracts named metadata (C3 format) to populate shader type, parameters, and varyingSizes without
 *   requiring a companion .rslo file. Returns nullptr if the .slo has no embedded openrender metadata
 *   (pre-C3 .slo).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "sloLoader.h"

#ifdef OPENRENDER_HAVE_LLVM
#include "config.h"
#include "libshader/shading/llvmJit.h"
#include "shaderBackend.h"
#include "shaderPayload.h"
#include "libshader/shading/sloMetadata.h"
#include "rslo_code.h" // SL_VARYING_OPERAND
#include "timeGlobals.h"  // libshader::sloTimeGlobals
#include "shader.h"    // CShader, SL_SURFACE, SL_LIGHTSOURCE, …
#include "common/variable.h"  // CVariable, EVariableType, EVariableStorage
#include "common/global.h"    // allocate_untyped
#include "common/os.h"        // osProcessEscapes
#include "common/diagnostics.h" // warning()
#include "common/sloFormat.h"  // SLO_FORMAT_*
#include "serviceLookup.h"     // libshader::lookupDSO
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Map SLOShaderInfo typeName to SL_* constant.
//
// "volume" (spec 017-jit-builtin-function-coverage, US5): confirmed missing
// here while testing incident()/opposite() -- rslo.y's grammar accepts the
// `volume NAME(...)` shader-type keyword (SL_VOLUME token) and the emitter
// faithfully embeds typeName="volume" into the .slo's metadata (confirmed
// via sloinfo), but this function never checked for it, silently falling
// through to the SL_SURFACE default. There is no distinct SL_VOLUME runtime
// constant (shader.h only defines SURFACE/LIGHTSOURCE/DISPLACEMENT/
// ATMOSPHERE/IMAGER) -- RiAtmosphereV/RiInteriorV/RiExteriorV all bind
// against SL_ATMOSPHERE (rendererContext.cpp), so "volume" maps there too,
// same as the already-handled "atmosphere" typeName string. Every other
// .slo shader type happened to already have a matching branch here; a
// volume-class .slo shader was the one combination nothing had exercised
// before (no shipped .sl file uses the `volume` keyword) -- .rslo loading
// never went through this function at all, so the interpreter path was
// silently unaffected the whole time.
static unsigned int sloShaderType(const std::string &n) {
    if (n == "light")
        return SL_LIGHTSOURCE;
    if (n == "displacement")
        return SL_DISPLACEMENT;
    if (n == "atmosphere" || n == "volume")
        return SL_ATMOSPHERE;
    if (n == "imager")
        return SL_IMAGER;
    return SL_SURFACE;
}

// Float count per type element (for CVariable::numFloats — a component count,
// not a byte size; string components are still counted as 1 "slot" here).
static int sloFloatCount(const std::string &t) {
    if (t == "vector" || t == "normal" || t == "point" || t == "color")
        return 3;
    if (t == "matrix")
        return 16;
    return 1; // float, string
}

// Per-element byte width for varyingSizes[] slot allocation. Strings store a
// char* per element (matches rslo.y's TYPE_STRING branch, which sizes with
// sizeof(char*) instead of sizeof(float)); everything else is float-sized.
static size_t sloElemByteSize(const std::string &t) {
    return (t == "string") ? sizeof(char *) : sizeof(float);
}

// Map SLOParamInfo typeName → EVariableType.
static EVariableType sloVarType(const std::string &t) {
    if (t == "color")
        return TYPE_COLOR;
    if (t == "vector")
        return TYPE_VECTOR;
    if (t == "normal")
        return TYPE_NORMAL;
    if (t == "point")
        return TYPE_POINT;
    if (t == "matrix")
        return TYPE_MATRIX;
    if (t == "string")
        return TYPE_STRING;
    return TYPE_FLOAT;
}

// Sets a 4x4 matrix to diag(d, d, d, 1): what rslo.y gives "matrix m = d" (and,
// with d = 1, a matrix parameter with no constant default).
static void setSloMatrixDiagonal(float *m, float d) {
    for (int j = 0; j < 16; j++)
        m[j] = 0.0f;
    m[0] = m[5] = m[10] = d;
    m[15] = 1.0f;
}

// Parses a string parameter's default from the .slo metadata into `slots`
// (GitHub #66). The text is what the .rslo file carries: one quoted string
// ("hello", "") or a bracketed list ([ "a" "b c" ]). RSL strings cannot hold a
// double quote, so each value runs to the next quote; it is decoded with
// osProcessEscapes() exactly as rslo.l decodes SCRL_TEXT_VALUE, then strdup'd
// and recorded in `owned`. An empty `text` (no constant default; the init
// section computes the value) and slots past the parsed values stay NULL.
static void parseSloStringDefaults(const std::string &text, char **slots, int numSlots, std::vector<char *> &owned) {
    const char *cp = text.c_str();
    for (int j = 0; j < numSlots; j++) {
        cp = strchr(cp, '"');
        if (cp == nullptr)
            break;
        const char *end = strchr(cp + 1, '"');
        if (end == nullptr)
            break;
        std::string value(cp + 1, end);
        char *s = strdup(value.c_str());
        osProcessEscapes(s);
        slots[j] = s;
        owned.push_back(s);
        cp = end + 1;
    }
}

// Turns the metadata a module carries into the description the engine runs (spec 033; spec 052, E7: the one place both entries use, so a
// field a later spec adds at load lands once). The payload's entry points are filled by the caller.
static CShader *makeSloDescription(const char *shaderName, const SLOShaderInfo &info) {
    // Construct with the logical shader name, matching parseShader()'s own `new CShader(shaderName)` (rslo.y) for the .rslo path --
    // NOT the full .slo file path. CFileResource::name backs CShader::getName(), which is the return value of RSL's shadername()
    // builtin; it must be the logical name ("wood", not "/path/to/wood.slo"). It is also the key the shading system caches the
    // description under (shadingSystem.cpp), which must match its by-logical-name lookup for the cache to ever hit.
    //
    // GitHub issue #3 (spec 017-jit-builtin-function-coverage, US5): this used to construct `new CShader(sloPath)` instead, so
    // shadername()'s no-arg overload returned the .slo file's full path under --jit instead of the shader's logical name --
    // silently wrong, no error. Nothing else in this function (or its callers) reads `sh->name` expecting a path -- the
    // JIT-compile call of parseSloShader takes `sloPath` as its own explicit argument.
    CShader *sh = new CShader(shaderName);
    sh->type = sloShaderType(info.typeName);
    sh->languageVersion = info.languageVersion;

    // What only the JIT understands, and the frame layout it shares with the interpreter (spec 033)
    CSloPayload *payload = new CSloPayload;
    sh->payload = payload;
    sh->backend = &sloBackend();

    int numParams = (int)info.params.size();
    int numVars = (int)info.vars.size();
    int numTotal = numParams + numVars;

    // --- varyingSizes[] covers ALL slots (params [0..numParams-1] then vars).
    // Mirrors rslo.y: -(numItems*numComp*sizeof(float)) for uniform, positive for varying.
    payload->numVariables = numTotal;
    if (numTotal > 0) {
        payload->varyingSizes = (int *)malloc(numTotal * sizeof(int));
        int idx = 0;
        auto fillSize = [&](const SLOParamInfo &p) {
            // A resizable variable (spec 044) is its header slot: uniform, and its size field is the slot's size in bytes
            if (p.storage == "resizable") {
                payload->varyingSizes[idx++] = -p.arraySize;
                return;
            }
            int sz = p.arraySize * sloFloatCount(p.typeName) * (int)sloElemByteSize(p.typeName);
            payload->varyingSizes[idx++] = (p.storage == "uniform") ? -sz : sz;
        };
        for (const auto &p : info.params)
            fillSize(p);
        for (const auto &v : info.vars)
            fillSize(v);

        payload->stringSlot.assign(numTotal, 0);
        for (int k = 0; k < numParams; ++k)
            payload->stringSlot[k] = (info.params[k].typeName == "string");
        for (int k = 0; k < numVars; ++k)
            payload->stringSlot[numParams + k] = (info.vars[k].typeName == "string" && info.vars[k].storage != "resizable");
    }

    // --- parameters linked list: ONLY actual shader parameters (Ka, Kd, …), NOT locals.
    // Local temporaries are accessed exclusively by slot index through locals[] at execute time.
    // The list is built in reverse source order (matching rslo.y's prepend convention),
    // so the final order mirrors what the interpreter expects.
    // defaultValue MUST be allocated with new[] as the type ~CShader() frees it with:
    // char *[] for a string, float[] otherwise.
    CVariable *paramHead = nullptr;
    std::vector<char *> defaultStrings; // strdup'd string defaults, handed to sh->strings below
    int numMutable = 0;
    for (int i = numParams - 1; i >= 0; --i) {
        const SLOParamInfo &p = info.params[i];
        int totalFloats = p.arraySize * sloFloatCount(p.typeName);

        CVariable *v = new CVariable;
        strncpy(v->name, p.name.c_str(), VARIABLE_NAME_LENGTH - 1);
        v->name[VARIABLE_NAME_LENGTH - 1] = '\0';
        v->type = sloVarType(p.typeName);
        v->container = (p.storage == "varying") ? CONTAINER_VARYING : CONTAINER_UNIFORM;
        // An output parameter is a mutable one, as rslo.y makes it: CShader::analyse finds a light's __nondiffuse and __nonspecular
        // among them and the light's saved state holds them (GitHub #197)
        v->storage = p.writable ? STORAGE_MUTABLEPARAMETER : STORAGE_PARAMETER;
        // A parameter that is a declared global variable is that variable's storage (GitHub #261), as rslo.y makes it: the test is the one the
        // .rslo loader calls, the storage class is STORAGE_GLOBAL, the slot keeps no memory of its own and prepare() points it at the global.
        // The instance's init relinks `entry` to the global (CSloBackend::initialise), as rsloInit.cpp does.
        if (p.storage != "resizable" &&
            libshader::matchDeclaredGlobal(p.name.c_str(), v->type, p.arraySize, totalFloats, v->container == CONTAINER_UNIFORM) != nullptr) {
            v->storage = STORAGE_GLOBAL;
            payload->varyingSizes[i] = 0;
            payload->stringSlot[i] = 0;
        }
        if (p.writable || v->storage == STORAGE_GLOBAL)
            numMutable++; // the count of the mutable and the global parameters, as rslo.y counts them
        v->numItems = p.arraySize;
        v->numFloats = totalFloats;
        v->entry = i; // slot i in varyingSizes[] and locals[]
        v->slot = i;
        v->accessor = SL_VARYING_OPERAND;
        v->usageMarker = 0;

        // A string default holds one char * per slot (GitHub #66): the instance
        // constructor, setParameter() and prepare() all read it as char **, and
        // a float-sized buffer made the constructor copy 8 bytes out of 4. The
        // strings are owned by the shader (sh->strings, freed by ~CShader).
        if (v->type == TYPE_STRING) {
            const int numSlots = totalFloats > 0 ? totalFloats : 1;
            char **slots = new char *[numSlots];
            for (int j = 0; j < numSlots; j++)
                slots[j] = nullptr;
            parseSloStringDefaults(p.defaultStr, slots, totalFloats, defaultStrings);
            v->defaultValue = slots;
            v->next = paramHead;
            paramHead = v;
            continue;
        }

        // Allocate and populate default value using new[] (matched by delete[] in CShader dtor).
        v->defaultValue = new float[totalFloats > 0 ? totalFloats : 1];
        float *buf = (float *)v->defaultValue;
        for (int j = 0; j < totalFloats; j++)
            buf[j] = 0.0f;
        // A scalar matrix with no constant default is the identity, as rslo.y makes it.
        const bool scalarMatrix = (v->type == TYPE_MATRIX && p.arraySize == 1);
        if (scalarMatrix && p.defaultStr.empty())
            setSloMatrixDiagonal(buf, 1.0f);
        if (!p.defaultStr.empty()) {
            // Reuse parseDefaultStr's logic inline to avoid malloc/new mismatch.
            const char *cp = p.defaultStr.c_str();
            while (*cp == ' ' || *cp == '[')
                ++cp;
            int numParsed = 0;
            for (int j = 0; j < totalFloats; j++) {
                char *end = nullptr;
                buf[j] = strtof(cp, &end);
                if (!end || end == cp)
                    break;
                ++numParsed;
                cp = end;
                while (*cp == ' ' || *cp == ']')
                    ++cp;
            }
            // RSL scalar-to-tuple broadcast: "color = 1" means {1,1,1}, "vector = 0" means {0,0,0}.
            // A matrix is the exception: "matrix = v" means diag(v, v, v, 1), as in rslo.y.
            if (numParsed == 1 && scalarMatrix) {
                setSloMatrixDiagonal(buf, buf[0]);
            }
            else if (numParsed == 1 && totalFloats > 1) {
                for (int j = 1; j < totalFloats; j++)
                    buf[j] = buf[0];
            }
        }

        v->next = paramHead;
        paramHead = v;
    }
    sh->parameters = paramHead;
    payload->numGlobals = numMutable; // the count of the mutable parameters, as rslo.y counts them

    // The JIT is the only execution path for .slo-based shaders (a CSloPayload has no bytecode). The default strings live in
    // payload->strings, as in rslo.y: ~CRslPayload frees each string and, through `memory`, the array.
    payload->memory = nullptr;
    payload->strings = nullptr;
    payload->numStrings = (int)defaultStrings.size();
    if (payload->numStrings > 0) {
        payload->memory = (char *)allocate_untyped(payload->numStrings * sizeof(char *));
        payload->strings = (char **)payload->memory;
        for (int j = 0; j < payload->numStrings; j++)
            payload->strings[j] = defaultStrings[j];
    }
    sh->usedParameters = info.usedParameters;
    sh->timeGlobals = libshader::sloTimeGlobals(info.hasTimeGlobalsNode, info.timeGlobalsNode, info.usedParameters, info.declaresTimeBuiltin);
    sh->lightVisibilityEvidence = info.declaresVisibilityBuiltin; // spec 041, FR-014: read from the module, nothing written to it
    sh->flags = 0;
    sh->data = nullptr;

    sh->analyse(payload->numGlobals); // populates flags / CLightShaderData for light shaders

    return sh;
}

CShader *parseSloShader(const char *shaderName, const char *sloPath) {
    SLOShaderInfo info;
    if (!CLLVMJitEngine::extractMetadataFromFile(sloPath, info) || !info.valid())
        return nullptr; // no embedded metadata → fall back to .rslo

    CShader *sh = makeSloDescription(shaderName, info);
    CSloPayload *payload = static_cast<CSloPayload *>(sh->payload);

    // Eagerly compile the JIT so that jitInitEntry is available when init() is
    // called at shader-bind time (before the first prepare() is ever called).
    {
        const char *filename = sloPath;
        const char *sep = strrchr(filename, OS_DIR_SEPERATOR);
        const char *base = sep ? sep + 1 : filename;
        const char *ext = strrchr(base, '.');
        std::string logicalName = ext ? std::string(base, ext) : std::string(base);
        payload->jitEntry = CLLVMJitEngine::getInstance().compileShader(sloPath, logicalName);
        payload->jitInitEntry = CLLVMJitEngine::getInstance().lookupInitEntry(logicalName);

        // The DSO operands the module calls (spec 038), bound on every load: the operands belong to this
        // renderer session, while the compiled module outlives it. A module without a DSO call binds nothing.
        // A missing operand refuses the .slo, so getShader() falls back to the .rslo, where the interpreter
        // reports the same missing operand (decision Q2).
        if (payload->jitEntry != nullptr) {
            std::string failedName, failedPrototype;
            const int failed = CLLVMJitEngine::getInstance().bindShadeops(
                logicalName,
                [](const std::string &name, const std::string &prototype) -> void * { return libshader::lookupDSO(name.c_str(), prototype.c_str()); },
                &failedName, &failedPrototype);
            if (failed >= 0) {
                warning(CODE_BADFILE, "Error in shader \"%s\" (\"Failed to locate DSO function %s (%s)\") (v%d.%d.%d, .slo format %d.%d.%d)\n",
                        shaderName, failedName.c_str(), failedPrototype.c_str(), VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH, SLO_FORMAT_MAJOR,
                        SLO_FORMAT_MINOR, SLO_FORMAT_PATCH);
                delete sh;
                return nullptr;
            }
        }
    }

    return sh;
}

// Load a CShader from the bytes of an .slo (spec 052, E7). The module the bytes were compiled into is the caller's: release it with
// CLLVMJitEngine::releaseModule() after the last use of the description. Every refusal is reported through error() and returns nullptr
// (this entry is for a library that has no log: nothing here goes to log_*).
CShader *parseSloShaderBuffer(const char *logicalName, const void *bytes, size_t length, CSloModule **module) {
    if (module == nullptr) {
        error(CODE_BUG, "parseSloShaderBuffer(\"%s\"): no place to return the module to\n", logicalName != nullptr ? logicalName : "");
        return nullptr;
    }
    *module = nullptr;
    if (logicalName == nullptr || logicalName[0] == '\0') {
        error(CODE_BADFILE, "Cannot load a JIT shader from memory: it has no name\n");
        return nullptr;
    }

    CLLVMJitEngine &jit = CLLVMJitEngine::getInstance();
    CSloModule *m = jit.compileShaderFromBuffer(logicalName, bytes, length);
    if (m == nullptr)
        return nullptr; // compileShaderFromBuffer said why

    if (!m->info.valid()) {
        error(CODE_BADFILE, "Cannot load JIT shader \"%s\" (from memory): it carries no embedded metadata. Recompile it with `oshader --jit`.\n", logicalName);
        jit.releaseModule(m);
        return nullptr;
    }

    // The DSO operands the module calls, bound under the services of the calling thread (E1), as parseSloShader binds them on every load
    std::string failedName, failedPrototype;
    const int failed = jit.bindShadeops(
        *m, [](const std::string &name, const std::string &prototype) -> void * { return libshader::lookupDSO(name.c_str(), prototype.c_str()); },
        &failedName, &failedPrototype);
    if (failed >= 0) {
        error(CODE_BADFILE, "Error in shader \"%s\" (\"Failed to locate DSO function %s (%s)\") (v%d.%d.%d, .slo format %d.%d.%d)\n", logicalName,
              failedName.c_str(), failedPrototype.c_str(), VERSION_MAJOR, VERSION_MINOR, VERSION_PATCH, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR,
              SLO_FORMAT_PATCH);
        jit.releaseModule(m);
        return nullptr;
    }

    CShader *sh = makeSloDescription(logicalName, m->info);
    CSloPayload *payload = static_cast<CSloPayload *>(sh->payload);
    payload->jitEntry = m->entry;
    payload->jitInitEntry = m->initEntry;
    *module = m;
    return sh;
}
#endif // OPENRENDER_HAVE_LLVM
