// sloMetadata.h — metadata schema for standalone .slo (LLVM bitcode) shader files
//
// .slo files embed all shader metadata as LLVM named metadata nodes so they are
// fully self-contained without a companion .rslo file.
//
// Named metadata layout (string-valued for portability, except openrender.slo.format):
//
//   !openrender.shader.name           = !{!"plastic"}
//   !openrender.shader.type           = !{!"surface"}   ; surface|light|displacement|volume|imager
//   !openrender.shader.version        = !{!"2.0.0"}    ; the .rslo format string of the IR (informational)
//   !openrender.slo.format            = !{i32 2, i32 0, i32 0} ; .slo format major, minor, patch
//                                       (common/sloFormat.h); checked before the module is linked
//   !openrender.shader.usedparameters = !{!"131072"}    ; decimal PARAMETER_* bitmask
//   !openrender.shader.params         = !{!p0, !p1, ...}
//   !openrender.shader.vars           = !{!v0, ...}     ; local temporaries
//
//   !p0 = !{!"Ka", !"float", !"uniform", !"false", !"1", !"1.0"}
//         ;  name   type      storage     writable   size  default
//
//   !v0 = !{!"_tmp0", !"vector", !"varying", !"false", !"1", !""}
//
// Field order in each parameter/variable node:
//   [0] name      — shader parameter / variable name
//   [1] typeName  — "float"|"vector"|"normal"|"point"|"color"|"matrix"|"string"
//   [2] storage   — "uniform"|"varying"|"resizable" (spec 044: a resizable array's header slot, a uniform slot; only in the vars node)
//   [3] writable  — "true" (output param) or "false"
//   [4] arraySize — "1" for scalar, "N" for array of N; for "resizable" the slot's size in bytes ("32")
//   [5] default   — default value as a space-separated string; "" for no default
//
// The LLVM entry function name equals the shader name (e.g., function "plastic" for
// plastic.sl). TShaderJitEntry signature: void(int numVertices, void*** stuff, int* tags)
//
#pragma once
#include <string>
#include <vector>

struct SLOParamInfo {
        std::string name;
        std::string typeName;   // "float", "vector", "normal", "point", "color", "matrix", "string"
        std::string storage;    // "uniform", "varying" or "resizable"
        bool writable;          // true for output parameters
        int arraySize;          // 1 = scalar, >1 = array; for a resizable variable, the header slot's size in bytes
        std::string defaultStr; // default value as a parseable string, may be empty
};

// Metadata key for shaders that have a non-trivial #!Init section.
// When present in the bitcode, an additional function "shadername_init" exists
// with the same signature as the main entry: void(i32 n, ptr stuff, ptr tags).
static constexpr const char *kMetaHasInit = "openrender.shader.hasinit";

struct SLOShaderInfo {
        std::string name;
        std::string typeName; // "surface", "light", "displacement", "volume", "imager"
        int version;
        unsigned int usedParameters;      // PARAMETER_* bitmask (see rendererc.h)
        // Spec 060: the node `openrender.shader.timeglobals` (format 2.2.0): the time bits a global read gave. Without it (an older module)
        // `declaresTimeBuiltin` says whether the module declares op_shadow*, op_environment*, op_transmission* or op_visibility*
        // (libshader::sloTimeGlobals decides from the three).
        bool hasTimeGlobalsNode;
        unsigned int timeGlobalsNode;
        bool declaresTimeBuiltin;
        // Spec 041 (FR-014): the module declares a function whose name begins with op_shadow, op_environment, op_transmission or op_visibility: the shader calls one of the four
        // builtins. Computed for every module (declaresTimeBuiltin is only for a module with no timeglobals node); not stored in the module and not part of ShaderMetadata.h.
        bool declaresVisibilityBuiltin;
        std::string languageVersion;      // Spec 044: the value of the node openrender.shader.format ("2.0"), "" when the module has none
        std::vector<SLOParamInfo> params; // shader parameters
        std::vector<SLOParamInfo> vars;   // local variables (temporaries)
        bool hasJitEntry;                 // true if the module defines a callable
                                          // JIT entry function matching `name`

        SLOShaderInfo() : version(1), usedParameters(0), hasTimeGlobalsNode(false), timeGlobalsNode(0), declaresTimeBuiltin(false), declaresVisibilityBuiltin(false), hasJitEntry(false) {}
        bool valid() const { return !name.empty() && !typeName.empty(); }
};
