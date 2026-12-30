/**
 * File: llvmEmitter.cpp
 * Description: CLLVMEmitter — RSL IR → LLVM bitcode (.slo) compiler backend.
 *
 * Entry signature emitted:
 *   void @shadername(i32 numVertices, ptr stuff, ptr tags)
 *   void @shadername_init(i32 numVertices, ptr stuff, ptr tags)  [if init section non-trivial]
 *
 *   stuff[0] = void** constantEntries (SL_IMMEDIATE_OPERAND — unused in JIT path)
 *   stuff[1] = float** varying        (SL_GLOBAL_OPERAND   — RSL globals P,N,Ci…)
 *   stuff[2] = float** locals         (SL_VARYING_OPERAND  — shader params + temps)
 *
 * Strides passed to op_* functions:
 *   0  = uniform (one value, no per-vertex advance)
 *   1  = varying float
 *   3  = varying vector
 *  16  = varying matrix
 *
 * Layers implemented here (see plan):
 *   A — Literal constant resolution   (allocLiteral helper + getVar fallback)
 *   B — Init section compilation      (shadername_init function + hasinit metadata)
 *   C — Control flow if/else/endif    (op_if_update / op_else_update / op_endif_update)
 *   D — illuminate / endilluminate    (op_illuminate_begin / op_illuminate_end)
 */

#include "llvmEmitter.h"
#include "common/rendererc.h" // VARIABLE_* indices
#include "common/sloFormat.h"
#include "ir.h"
#include "rslo.h" // SLC_* bit constants (compiler-side)

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wpedantic"
#include <llvm/ADT/SmallVector.h>
#include <llvm/Bitcode/BitcodeWriter.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Metadata.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#pragma GCC diagnostic pop

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <cstdarg>

#include "api/diagnostics.h"

struct SEmitterHost; // llvmEmitter.h
static void emitterMessage(const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

// =========================================================================
// kHandledOpcodes — single source of truth for every mnemonic emitFunction()
// dispatches on. Seeded from the current if/else-if chain (spec
// 011-jit-opcode-parity T003); the libshader coverage-guard ctest links
// this symbol directly (research.md D3), so it must stay in sync with the
// chain below — any new `else if (op == "...")` case added to emitFunction()
// needs a matching entry here or it silently regresses to a no-op via the
// gate a few lines below.
// =========================================================================
extern const char *const kHandledOpcodes[] = {
    "abs", "acos", "addff", "addmm", "addvf", "addvf2", "addvv", "ambient",
    "and",
    "andf", "area", "asin", "atan", "atan2", "atmosphere", "attribute",
    "bake3d", "break", "calculatenormal",
    "ceil", "cellnoise", "cfrom", "clamp", "clampf", "clampv", "clearlighting", "comp", "concat", "continue",
    "cos", "cross", "ctransform",
    "debug", "degrees", "depth", "Deriv", "determinant", "diffuse", "displacement", "distance", "divff", "divmm", "divvf", "divvv", "dot", "DSO", "Du", "Dv",
    "else", "endfor", "endif", "endilluminance", "endilluminate",
    "endsolar", "endwhile", "environment", "exp", "faceforward", "felt",
    "feq", "feql", "fegt", "fge", "fgt", "ffroma", "filterstep", "fle",
    "floor", "flt",
    "fne", "fneql", "for", "forbegin", "forend", "format", "fresnel", "ftoa",
    "gather", "gatherElse", "gatherEnd", "gatherHeader", "if",
    "illuminance", "illuminate", "incident", "indirectdiffuse", "inversesqrt", "jmp", "length",
    "lightsource", "log", "match", "max", "maxf", "mfrom", "mfromf", "mfromv", "min", "minf",
    "meql", "mfroma", "mix", "mixf", "mixv",
    "mod", "moveff", "movemm", "movess", "movevv", "mtoa", "mulff", "mulmm",
    "mulvf", "mulvf2", "mulvv", "negf", "negm",
    "negv", "nfrom", "noise", "normalize", "not", "ntransform", "occlusion", "opposite", "option", "or", "orf",
    "pfrom", "phong", "photonmap", "pnoise", "pow", "printf", "ptlined", "radians", "random", "raydepth", "rayinfo", "raylabel", "reflect", "refract", "rendererinfo", "return", "rotate", "round", "seql",
    "scale", "setcomp", "setxcomp", "setycomp", "setzcomp", "sfroma", "shadername", "shadow", "sign", "sin",
    "smoothstep", "sneql", "snoise", "solar", "specular", "specularbrdf", "spline", "step",
    "sqrt", "stoa", "subff", "submm", "subvf", "subvv", "surface", "tan", "texture",
    "texture3d", "textureinfo",
    "trace", "translate", "transform", "transmission", "uffroma", "umfroma", "urandom", "usfroma", "uvfroma",
    "veql", "vegt", "velt", "vfrom", "vfroma", "vfromf", "vfromfff",
    "vfromvff", "vgt", "visibility", "vlt", "vneql", "vtoa", "vtransform", "vufloat",
    "vumatrix", "vustring", "vuvector", "while", "whilebegin", "xcomp",
    "ycomp", "zcomp",
    // Spec 044, RSL 2.0 layer 1 (whole arrays and checked accesses): each is a call of an op_* function of arrayOps.cpp
    "acmpf", "acmpm", "acmps", "acmpv", "acopyf", "acopym", "acopys", "acopyv",
    "chkindex", "chkloadf", "chkloadm", "chkloads", "chkloadv", "chkstoref", "chkstorem", "chkstores", "chkstorev",
    // Spec 044, Phase 9: the resizable array. Each is a call of an op_ra* function of arrayOps.cpp (phase 10)
    "racapacity", "racmpf", "racmpm", "racmps", "racmpv", "racopyf", "racopym", "racopys", "racopyv", "radrainf", "radrainm", "radrains", "radrainv", "rafillf", "rafillm", "rafills", "rafillv", "ralength", "raloadf", "raloadm", "raloads", "raloadv", "rapopf", "rapopm", "rapops", "rapopv", "rapushf", "rapushm", "rapushs", "rapushv", "rareserve", "rareset", "raresize", "raresizedeff", "raresizedefm", "raresizedefs", "raresizedefv", "rastoref", "rastorem", "rastores", "rastorev",
    nullptr};

// The size in bytes of a resizable array's header slot (the engine's SArrayHeader, arrayOps.h, which the compiler does not include; a static_assert of arrayOps.cpp
// holds the two equal)
static constexpr int kResizableHeaderBytes = 32;

// The opcodes of a resizable array (spec 044, Phase 9): rareset, raresize, rareserve, ralength, racapacity and the families rapush, rapop, raload, rastore, racopy,
// rafill, radrain and racmp, each in f, v, m and s
static bool isResizableArrayOpcode(const std::string &op) {
    static const char *const names[] = {"rareset", "raresize", "rareserve", "ralength", "racapacity"};
    static const char *const families[] = {"rapush", "rapop", "raload", "rastore", "racopy", "rafill", "radrain", "racmp", "raresizedef"};
    for (const char *n : names)
        if (op == n)
            return true;
    for (const char *f : families) {
        const size_t len = strlen(f);
        if (op.size() == len + 1 && op.compare(0, len, f) == 0 && strchr("fvms", op[len]) != nullptr)
            return true;
    }
    return false;
}

static bool isHandledOpcode(const std::string &op) {
    for (int i = 0; kHandledOpcodes[i] != nullptr; ++i) {
        if (op == kHandledOpcodes[i])
            return true;
    }
    return false;
}

// =========================================================================
// currentBlockHasTerminator — does the builder's insertion block already end?
//
// Used in the six places this file decides whether to append a br/ret. Two
// separate hazards make it a function rather than an inline expression.
//
// 1. BasicBlock::getTerminator() CHANGED CONTRACT. Through LLVM 22 it returned
//    nullptr for a block with no terminator, and this file relied on that:
//        if (!B.GetInsertBlock()->getTerminator()) B.CreateRetVoid();
//    LLVM 23 turned it into a precondition -- assert(hasTerminator()) and then
//    `return &InstList.back();` unconditionally. With NDEBUG the assert is gone,
//    so it hands back the last *non-terminator* instruction, the old test reads
//    as "already terminated", and no terminator is appended. That is exactly why
//    `oshader --jit` started emitting functions with no `ret void` and failing
//    module verification ("Basic Block in function 'X' does not have
//    terminator!") on LLVM 23, while remaining correct on LLVM 18.
//
//    LLVM 23 provides hasTerminator() and getTerminatorOrNull() for this, but
//    NEITHER exists in LLVM 15 -- OPENRENDER_LLVM_MIN_VERSION -- so using them
//    would need a version conditional. empty() and back() are stable public API
//    across the whole supported range and are precisely what LLVM 23's own
//    hasTerminator() is implemented in terms of, so spell the test out here and
//    it is correct on every LLVM we support.
//
// 2. IRBuilder::GetInsertBlock() may legitimately return null (LLVM allows it
//    after ClearInsertionPoint()). Every path here sets an insertion point
//    first, but GCC cannot see that and reported a potential null dereference
//    against llvm/IR/Value.h -- a middle-end warning raised after inlining, so
//    neither -isystem on the LLVM headers nor a #pragma around the #includes
//    reaches it. The explicit test removes the unguarded dereference, and the
//    assert turns a would-be crash into a clean failure if that ever changes.
// =========================================================================
static bool currentBlockHasTerminator(llvm::IRBuilder<> &B) {
    const llvm::BasicBlock *bb = B.GetInsertBlock();
    assert(bb != nullptr && "IRBuilder has no insertion point");
    if (bb == nullptr)
        return false;
    return !bb->empty() && bb->back().isTerminator();
}

// kOpcodeParamTable and kAllFunctionMnemonics (declared in llvmEmitter.h) live in builtinTables.cpp: the
// compiler owns its copy of the shading engine's builtin tables instead of re-expanding scriptFunctions.h /
// scriptOpcodes.h (spec 038). The file is generated from the engine's headers; LibShader_CompilerTableDrift
// compares the two.

// =========================================================================
// computeUsedParameters — the openrender.shader.usedparameters bitmask
// (spec 014-jit-shading-parity, FR-001–FR-005).
//
// Global-variable half (this function's current scope, T011/US1): scans
// every IRInstr's `result` *and* `operands` for a name match against
// kParamBits, instead of trusting `v.slcType & SLC_GLOBAL` on the
// pre-seeded ir.vars list (rslo.cpp's CScriptContext constructor
// unconditionally seeds all 26 RSL built-in globals into that list before
// any shader source is parsed, so the old gate was true for virtually
// every shader regardless of content). `result` is included so a
// write-only reference (e.g. `Ci = ...` with Ci never read) still sets its
// bit, matching the interpreter's rslo.y:487-490 semantics, which fire on
// any reference regardless of read/write position.
//
// Opcode/function half (kOpcodeParamTable, T016/US2): for every IRInstr,
// OR in the bits from EVERY kOpcodeParamTable row whose `text` matches
// ins.opcode -- not first-match-wins. Multiple DEFFUNC rows can share the
// same opcode text with different `params` (e.g. texture's 4 overloads in
// shaderFunctions.h: two carry the derivative-family bits, two don't,
// distinguished only by argument-count/signature, which the emitter's IR
// doesn't retain at this point). ORing every matching row is conservative
// (over-inclusive, never under-inclusive) and needs no signature
// disambiguation -- this table also naturally supersedes the old
// hand-written hasNonAmbientOp scan: illuminance/endilluminance carry
// params=0 in the interpreter's own shaderOpcodes.h, so they're correctly
// excluded from PARAMETER_NONAMBIENT by construction, while
// illuminate/solar/endilluminate/endsolar correctly set it.
// =========================================================================
unsigned int computeUsedParameters(const IRModule &ir) {
    static const struct {
            const char *name;
            unsigned int bit;
    } kParamBits[] = {
        {"s", 1u},
        {"t", 1u << 1},
        {"u", 1u << 2},
        {"v", 1u << 3},
        {"du", (1u << 4) | (1u << 14)},
        {"dv", (1u << 5) | (1u << 14)},
        {"time", 1u << 6},
        {"dtime", 1u << 7},
        {"ncomps", 1u << 8},
        {"alpha", 1u << 9},
        {"P", 1u << 10},
        {"Ps", 1u << 11},
        {"Pw", 1u << 10},
        {"dPdu", 1u << 12},
        {"dPdv", 1u << 13},
        {"dPdtime", 1u << 15},
        {"Ng", 1u << 16},
        {"N", (1u << 17) | (1u << 16)},
        {"Ci", 1u << 18},
        {"Oi", 1u << 19},
        {"Cl", 1u << 20},
        {"Ol", 1u << 21},
        {"Cs", 1u << 22},
        {"Os", 1u << 23},
        {"E", 1u << 24},
        {"I", 1u << 25},
        {"L", 1u << 26},
    };

    unsigned int usedParams = 0;

    auto scanToken = [&](const std::string &tok) {
        for (const auto &e : kParamBits) {
            if (tok == e.name) {
                usedParams |= e.bit;
                break;
            }
        }
    };

    // OR in bits from every kOpcodeParamTable row whose text matches
    // ins.opcode -- not first-match-wins, since multiple DEFFUNC rows can
    // share opcode text with different params (e.g. texture()'s overloads).
    auto scanOpcode = [&](const std::string &opcode) {
        for (const OpcodeParamEntry *e = kOpcodeParamTable; e->text != nullptr; ++e) {
            if (opcode == e->text)
                usedParams |= e->params;
        }
    };

    for (const IRFunction *fn : {&ir.initFn, &ir.codeFn}) {
        for (const IRBlock &blk : fn->blocks) {
            for (const IRInstr &ins : blk.instrs) {
                if (ins.hasResult())
                    scanToken(ins.result);
                for (const IROperand &op : ins.operands) {
                    if (op.isLiteral() || op.isQuoted() || op.isLabel())
                        continue;
                    scanToken(op.token);
                }
                scanOpcode(ins.opcode);
            }
        }
    }

    return usedParams;
}

// =========================================================================
// computeTimeGlobals — the openrender.shader.timeglobals bitmask (spec 060)
//
// The half of computeUsedParameters() that comes from a name: the bits of the globals `time`, `dtime` and `dPdtime` a shader's own
// instructions name as a result or an operand, and none of what a builtin's table row adds (shadow(), environment(), transmission() and
// visibility() carry a ray time in their rows; a frame that only calls them is still). The emitter's own load of `time` for a ray is
// not an IR operand, so it never counts.
// =========================================================================
unsigned int computeTimeGlobals(const IRModule &ir) {
    unsigned int bits = 0;
    auto scanToken = [&](const std::string &tok) {
        if (tok == "time")
            bits |= 1u << 6;
        else if (tok == "dtime")
            bits |= 1u << 7;
        else if (tok == "dPdtime")
            bits |= 1u << 15;
    };
    for (const IRFunction *fn : {&ir.initFn, &ir.codeFn}) {
        for (const IRBlock &blk : fn->blocks) {
            for (const IRInstr &ins : blk.instrs) {
                if (ins.hasResult())
                    scanToken(ins.result);
                for (const IROperand &op : ins.operands) {
                    if (op.isLiteral() || op.isQuoted() || op.isLabel())
                        continue;
                    scanToken(op.token);
                }
            }
        }
    }
    return bits;
}

// =========================================================================
// RSL global variable name → VARIABLE_* index (slot 1 / SL_GLOBAL_OPERAND)
//
// Indices reference the interpreter's own VARIABLE_* constants
// (src/common/rendererc.h, #include'd above) instead of hand-transcribed
// literals (spec 014-jit-shading-parity, research.md D7a) -- a future
// addition/removal in rendererc.h now either compiles or fails to compile
// here, instead of silently drifting the way a parallel literal table could.
// =========================================================================
static const std::unordered_map<std::string, int> s_rslGlobals = {
    {"P", VARIABLE_P},
    {"Ps", VARIABLE_PS},
    {"N", VARIABLE_N},
    {"Ng", VARIABLE_NG},
    {"dPdu", VARIABLE_DPDU},
    {"dPdv", VARIABLE_DPDV},
    {"L", VARIABLE_L},
    {"Cs", VARIABLE_CS},
    {"Os", VARIABLE_OS},
    {"Cl", VARIABLE_CL},
    {"Ol", VARIABLE_OL},
    {"Ci", VARIABLE_CI},
    {"Oi", VARIABLE_OI},
    {"s", VARIABLE_S},
    {"t", VARIABLE_T},
    {"du", VARIABLE_DU},
    {"dv", VARIABLE_DV},
    {"u", VARIABLE_U},
    {"v", VARIABLE_V},
    {"I", VARIABLE_I},
    {"E", VARIABLE_E},
    {"alpha", VARIABLE_ALPHA},
    {"time", VARIABLE_TIME},
    {"Pw", VARIABLE_PW},
    {"ncomps", VARIABLE_NCOMPS},
    {"dtime", VARIABLE_DTIME},
    {"dPdtime", VARIABLE_DPDTIME},
    {"width", VARIABLE_WIDTH},
    {"constantwidth", VARIABLE_CONSTANTWIDTH},
};

// =========================================================================
// VarDesc — describes where to find a variable in the stuff[][] arrays.
// =========================================================================
struct VarDesc {
        int slot;   // 0=constants, 1=globals/varying, 2=locals
        int idx;    // index within the slot array
        int stride; // 0=uniform, 1=float, 3=vector, 16=matrix
        // A string-typed variable's stride collapses to the same value as a
        // plain float's (both "1 item"), so `stride` alone can't tell them
        // apart -- needed by rayinfo() (spec 017-jit-builtin-function-
        // coverage, US3), whose "f=s." wildcard destination prototype gives
        // no static result-type hint the way surface()/etc.'s per-type
        // DEFFUNC overloads do. Defaults false (matrix/vector/float/globals
        // all leave it unset); safe to ignore everywhere else.
        bool isString = false;
        // Bytes of one vertex's value (all its array items), whether the
        // variable is uniform or varying: what the interpreter's plBegin()
        // calls a parameter's step (operandBytesPerItem * operandNumItems).
        // `stride` cannot give it, as it is 0 for every uniform. Passed as the
        // step of an optional parameter list's value (GitHub #55).
        int itemBytes = 0;
};

// Bytes of one item of a variable of this SLC type (VarDesc::itemBytes)
static int slcItemBytes(int slcType, int numItems) {
    const int n = numItems > 0 ? numItems : 1;
    if (slcType & SLC_STRING)
        return (int)sizeof(const char *) * n;
    const int elemSize = (slcType & SLC_MATRIX) ? 16 : (slcType & SLC_VECTOR) ? 3
                                                                              : 1;
    return (int)sizeof(float) * elemSize * n;
}

// =========================================================================
// Build variable table from IRModule.
// Order: parameters first (SLC_PARAMETER), then locals — matching the order
// in which the .rslo runtime assigns locals[] indices.
// =========================================================================
static std::unordered_map<std::string, VarDesc>
buildVarTable(const IRModule &mod) {
    std::unordered_map<std::string, VarDesc> tbl;

    int slot2Idx = 0;

    // The code name (cName) is what an instruction's operands say, and it is unique: addVariable() gives a second
    // local of one source name `x_1`. The source name is an alias that may only fill a gap: two locals of one name
    // in different scopes share a source name, and letting the later one take the entry of the earlier one made the
    // outer `x` read the inner one's slot after the inner block (GitHub #461). Aliases are entered after every code
    // name, and never over a code name, an earlier alias or an RSL global.
    std::vector<std::pair<std::string, VarDesc>> aliases;
    auto enter = [&](const IRVarInfo &v) {
        int elemSize = (v.slcType & SLC_MATRIX)   ? 16
                       : (v.slcType & SLC_VECTOR) ? 3
                                                  : 1;
        int stride = (v.slcType & SLC_UNIFORM) ? 0 : elemSize * v.numItems;
        const VarDesc d{2, slot2Idx, stride, v.isString(), slcItemBytes(v.slcType, v.numItems)};
        tbl[v.cName] = d;
        aliases.emplace_back(v.symbolName, d);
        ++slot2Idx;
    };

    // Parameters first (SLC_PARAMETER set, SLC_GLOBAL clear)
    for (const IRVarInfo &v : mod.vars) {
        if (v.slcType & SLC_GLOBAL)
            continue;
        if (!(v.slcType & SLC_PARAMETER))
            continue;
        enter(v);
    }

    // Local temporaries (SLC_PARAMETER clear, SLC_GLOBAL clear)
    for (const IRVarInfo &v : mod.vars) {
        if (v.slcType & SLC_GLOBAL)
            continue;
        if (v.slcType & SLC_PARAMETER)
            continue;
        enter(v);
    }

    for (auto &[name, desc] : aliases) {
        if (s_rslGlobals.find(name) == s_rslGlobals.end())
            tbl.emplace(name, desc);
    }

    // RSL globals in slot 1. Index comes from s_rslGlobals (VARIABLE_*
    // constants); stride is derived from mod.vars' own SLC_GLOBAL entries via
    // the same elemSize/stride formula used for parameters/locals above,
    // since CIRBuilder::addVar() already copies each global CVariable's
    // SLC_* type flags into IRVarInfo verbatim (research.md D7a) -- no
    // separate hand-maintained stride table needed.
    std::unordered_map<std::string, int> globalStrides;
    std::unordered_map<std::string, int> globalItemBytes;
    for (const IRVarInfo &v : mod.vars) {
        if (!(v.slcType & SLC_GLOBAL))
            continue;

        int elemSize = (v.slcType & SLC_MATRIX)   ? 16
                       : (v.slcType & SLC_VECTOR) ? 3
                                                  : 1;
        int stride = (v.slcType & SLC_UNIFORM) ? 0 : elemSize * v.numItems;
        globalStrides[v.symbolName] = stride;
        globalItemBytes[v.symbolName] = slcItemBytes(v.slcType, v.numItems);
    }

    for (const auto &[name, idx] : s_rslGlobals) {
        // A parameter or local of the shader that has a global's name shadows it, as in the source language and in
        // the interpreter (which addresses variables by index). A texture probe's `width` parameter was read as
        // the vector global `width` before this guard (spec 027, Phase 9).
        if (tbl.find(name) != tbl.end())
            continue;
        auto strideIt = globalStrides.find(name);
        int stride = (strideIt != globalStrides.end()) ? strideIt->second : 3;
        auto bytesIt = globalItemBytes.find(name);
        int itemBytes = (bytesIt != globalItemBytes.end()) ? bytesIt->second : (int)sizeof(float) * (stride > 0 ? stride : 3);
        tbl[name] = {1, idx, stride, false, itemBytes};
    }

    return tbl;
}

// =========================================================================
// Embed named metadata in the LLVM module.
// =========================================================================
// DSO shadeop calls (spec 038).
//
// expression.cpp writes a call of a shadeop operand as
//     DSO <name> ("<prototype>") [<destination>] <argument>...
// and CIRBuilder::parseLine stores it as opcode DSO, result = <name> (the operand's name, NOT a destination),
// operands = the quoted prototype, the destination (value-returning operands only: a prototype that starts with
// 'o' is void) and the arguments. decodeDsoCall is the one place that reads those fields.
// =========================================================================
struct DsoCall {
        std::string name;  // the operand's name
        std::string proto; // the prototype without its quotes and parentheses
        bool isVoid = false;
        int dstOperand = -1;   // index in IRInstr::operands of the destination, -1 for a void operand
        int firstArgument = 1; // index of the first argument
};

static bool decodeDsoCall(const IRInstr &ins, DsoCall &out) {
    if (ins.result.empty() || ins.operands.empty())
        return false;
    const std::string &sig = ins.operands[0].token; // ("f=ff")
    if (sig.size() < 5 || sig[0] != '(' || sig[1] != '"' || sig[sig.size() - 1] != ')' || sig[sig.size() - 2] != '"')
        return false;
    out.name = ins.result;
    out.proto = sig.substr(2, sig.size() - 4);
    out.isVoid = (out.proto[0] == 'o');
    out.dstOperand = out.isVoid ? -1 : 1;
    out.firstArgument = out.isVoid ? 1 : 2;
    return (int)ins.operands.size() >= out.firstArgument;
}

// The shadeop operands a module calls, numbered in first-use order across the module (the init function, then
// the code): the slot k of the module's array "<shader>.shadeops" holds the CDSO the loader binds for entry k.
struct DsoSlots {
        std::vector<std::pair<std::string, std::string>> list; // (name, prototype) per slot
        std::unordered_map<std::string, int> index;            // name + '\n' + prototype -> slot
        llvm::GlobalVariable *global = nullptr;                // [N x ptr] zeroinitializer, only if N > 0
        llvm::ArrayType *globalType = nullptr;

        static std::string key(const std::string &name, const std::string &proto) { return name + '\n' + proto; }
};

// Returns false (after reporting) when a DSO instruction cannot be decoded.
static bool collectDsoSlots(const IRModule &mod, DsoSlots &slots) {
    for (const IRFunction *fn : {&mod.initFn, &mod.codeFn})
        for (const IRBlock &blk : fn->blocks)
            for (const IRInstr &ins : blk.instrs) {
                if (ins.opcode != "DSO")
                    continue;
                DsoCall call;
                if (!decodeDsoCall(ins, call)) {
                    emitterMessage("llvmEmitter: malformed DSO instruction (operand '%s')\n", ins.result.c_str());
                    return false;
                }
                const std::string k = DsoSlots::key(call.name, call.proto);
                if (slots.index.emplace(k, (int)slots.list.size()).second)
                    slots.list.emplace_back(call.name, call.proto);
            }
    return true;
}

// =========================================================================
static void embedMetadata(llvm::Module &mod,
                          const std::string &shaderName,
                          const IRModule &ir,
                          bool hasInit,
                          const DsoSlots &dso,
                          llvm::LLVMContext &ctx) {
    auto mkStr = [&](const std::string &s) -> llvm::Metadata * {
        return llvm::MDString::get(ctx, s);
    };
    auto mkMD = [&](llvm::Metadata *m) { return llvm::MDNode::get(ctx, m); };

    mod.getOrInsertNamedMetadata("openrender.shader.name")
        ->addOperand(mkMD(mkStr(shaderName)));
    mod.getOrInsertNamedMetadata("openrender.shader.type")
        ->addOperand(mkMD(mkStr(ir.shaderType)));
    mod.getOrInsertNamedMetadata("openrender.shader.version")
        ->addOperand(mkMD(mkStr(ir.version)));

    // Spec 060: the time bits a shader's own read of time, dtime or dPdtime gave; the node (and the format minor that goes with it) is
    // written only when it is not 0
    const unsigned int timeGlobals = computeTimeGlobals(ir);

    // The .slo format version (sloFormat.h): three integer operands, checked by the
    // JIT loader before it links the module.
    {
        llvm::Type *i32 = llvm::Type::getInt32Ty(ctx);
        auto mkInt = [&](int v) -> llvm::Metadata * { return llvm::ConstantAsMetadata::get(llvm::ConstantInt::get(i32, v)); };
        // GitHub #405: every module records 2.3. The minor says only that an oshader of that format compiled the module; a DSO call, the time-globals
        // node and the language marker are read by their own nodes (it used to be 2.0, 2.1 for a DSO call, 2.2 for the time-globals node, 2.3 for layer 1).
        const int minor = SLO_FORMAT_MINOR_LAYER1; // GitHub #405: the same for every module; the DSO and time-globals nodes are read by their nodes
        llvm::Metadata *format[3] = {mkInt(SLO_FORMAT_MAJOR), mkInt(minor), mkInt(SLO_FORMAT_PATCH)};
        mod.getOrInsertNamedMetadata(SLO_FORMAT_KEY)->addOperand(llvm::MDNode::get(ctx, format));
    }

    // The slots of the module's DSO calls, in slot order: the loader binds each from (name, prototype).
    if (!dso.list.empty()) {
        llvm::NamedMDNode *slots = mod.getOrInsertNamedMetadata("openrender.shader.shadeops");
        for (const auto &[name, proto] : dso.list) {
            llvm::Metadata *entry[2] = {mkStr(name), mkStr(proto)};
            slots->addOperand(llvm::MDNode::get(ctx, entry));
        }
    }

    if (hasInit) {
        mod.getOrInsertNamedMetadata("openrender.shader.hasinit")
            ->addOperand(mkMD(mkStr("1")));
    }

    // usedParameters bitmask (spec 014-jit-shading-parity) — single source
    // of truth in computeUsedParameters(), shared with the gating-condition
    // ctest (llvmEmitter.h).
    {
        unsigned int usedParams = computeUsedParameters(ir);
        mod.getOrInsertNamedMetadata("openrender.shader.usedparameters")
            ->addOperand(mkMD(mkStr(std::to_string(usedParams))));
    }

    if (timeGlobals != 0) {
        mod.getOrInsertNamedMetadata("openrender.shader.timeglobals")
            ->addOperand(mkMD(mkStr(std::to_string(timeGlobals))));
    }

    // The language marker of every module (GitHub #405): "2.0" for one that uses anything beyond RISpec 3.2, "1.0" otherwise
    mod.getOrInsertNamedMetadata(SLO_FORMAT_MARKER_KEY)->addOperand(mkMD(mkStr(ir.layer1Used ? "2.0" : "1.0")));

    auto embedVars = [&](const char *key, int slcFilter) {
        llvm::NamedMDNode *nmd = mod.getOrInsertNamedMetadata(key);
        for (const IRVarInfo &v : ir.vars) {
            if ((v.slcType & SLC_PARAMETER) == 0 && slcFilter == SLC_PARAMETER)
                continue;
            if ((v.slcType & SLC_PARAMETER) != 0 && slcFilter == 0)
                continue;
            if (v.slcType & SLC_GLOBAL)
                continue;

            const std::string typeStr = (v.slcType & SLC_FLOAT) ? "float" : (v.slcType & SLC_MATRIX) ? "matrix"
                                                                        : (v.slcType & SLC_STRING)   ? "string"
                                                                        : (v.slcType & SLC_VPOINT)   ? "point"
                                                                        : (v.slcType & SLC_VNORMAL)  ? "normal"
                                                                        : (v.slcType & SLC_VCOLOR)   ? "color"
                                                                        : (v.slcType & SLC_VECTOR)   ? "vector"
                                                                                                     : "float";
            // A resizable array's header slot is a storage kind of its own and its size field is the slot's size in bytes (spec 044, phase 10: the
            // loader makes a uniform slot of that size, and the elements' container is the one the instructions' operand steps carry)
            const std::string storage = v.resizable ? "resizable" : (v.slcType & SLC_UNIFORM) ? "uniform" : "varying";
            const std::string writable = (v.slcType & SLC_OUTPUT) ? "true" : "false";
            const std::string size = v.resizable ? std::to_string(kResizableHeaderBytes) : std::to_string(v.numItems);

            llvm::Metadata *fields[] = {
                mkStr(v.symbolName), mkStr(typeStr), mkStr(storage),
                mkStr(writable), mkStr(size), mkStr(v.defaultValue)};
            nmd->addOperand(llvm::MDNode::get(ctx, fields));
        }
    };

    embedVars("openrender.shader.params", SLC_PARAMETER);
    embedVars("openrender.shader.vars", 0);
}

// =========================================================================
// External function declaration helper
// =========================================================================
// The call-site ordinal of a stochastic call (spec 039, contract J1): the last
// argument of every versioned (_v2) runtime entry, a constant the compiler's
// CCallSitePass assigned.
static llvm::Value *callSiteArg(llvm::IRBuilderBase &B, const IRInstr &ins) {
    return B.getInt32(static_cast<uint32_t>(ins.callSite < 0 ? 0 : ins.callSite));
}

static llvm::Function *declareOp(llvm::Module &mod, const std::string &name, llvm::FunctionType *ty) {
    if (auto *existing = mod.getFunction(name))
        return existing;
    return llvm::Function::Create(ty, llvm::Function::ExternalLinkage, name, &mod);
}

// =========================================================================
// Attempt to parse `tok` as a numeric literal.
// On success fills `*out` and returns true; leaves *out unchanged on failure.
// =========================================================================
static bool parseLiteralFloat(const std::string &tok, float *out) {
    if (tok.empty())
        return false;
    char *end = nullptr;
    errno = 0;
    float v = std::strtof(tok.c_str(), &end);
    if (errno != 0 || end == tok.c_str() || *end != '\0')
        return false;
    *out = v;
    return true;
}

// =========================================================================
// Generate LLVM IR for one IRFunction (init or code section).
//
// Parameters:
//   irFn     — the IR function to compile
//   func     — the LLVM function (for creating new BBs in Layers E/F)
//   entryBB  — existing entry basic block (slot loads already added); emission
//              continues at the END of this block via IRBuilder
//   numVerts — i32 argument: number of vertices in the batch
//   slot1    — ptr argument: varying[] (RSL globals)
//   slot2    — ptr argument: locals[]  (shader params + temps)
//   tags     — ptr argument: per-vertex activity tags (may be nullptr for init)
//   varTbl   — variable descriptor table
//   ctx, mod — LLVM context and module
// =========================================================================
static bool emitFunction(const IRFunction &irFn,
                         llvm::Function *func, // for new BBs in loop layers
                         llvm::BasicBlock *entryBB,
                         llvm::Value *numVerts,
                         llvm::Value *slot1,
                         llvm::Value *slot2,
                         llvm::Value *tags,
                         const std::unordered_map<std::string, VarDesc> &varTbl,
                         const DsoSlots &dsoSlots,
                         bool inInit,
                         bool lightEntry,
                         llvm::LLVMContext &ctx,
                         llvm::Module &mod) {
    // Insert at the END of the existing entry block (after slot loads).
    llvm::IRBuilder<> B(entryBB);

    // -----------------------------------------------------------------------
    // Layer E: illuminance loop scope tracking.
    // When an `illuminance` instruction is seen, we create 3 basic blocks
    // (body, latch, exit) and record the exit-label so the outer block loop
    // can wire them when the exit block is entered.
    // -----------------------------------------------------------------------
    struct IllumScope {
            std::string exitLabel; // "#!LabelN" of the endilluminance block
            llvm::BasicBlock *bodyBB;
            llvm::BasicBlock *latchBB;
            llvm::BasicBlock *exitBB;
    };
    std::vector<IllumScope> illumStack;

    // -----------------------------------------------------------------------
    // Layer F: for / while loop scope tracking.
    // forbegin condLabel latchLabel exitLabel
    //   condBB  — condition + first body instructions (up to 'for' check)
    //   bodyBB  — post-condition body (switched to by 'for' instruction)
    //   latchBB — increment block (at latchLabel boundary)
    //   exitBB  — post-loop code (at exitLabel boundary, emits op_forend)
    // -----------------------------------------------------------------------
    struct ForScope {
            std::string latchLabel; // "#!LabelN" of the increment block
            std::string exitLabel;  // "#!LabelN" of the forend block
            llvm::BasicBlock *condBB;
            llvm::BasicBlock *bodyBB;
            llvm::BasicBlock *latchBB;
            llvm::BasicBlock *exitBB;
            llvm::Value *execCountPtr; // alloca i32 for forExecCount
            llvm::Value *basePtr;      // GitHub #437: the loop's lane record (op_for_begin_b), null when the body holds no `continue` or `break`
    };
    std::vector<ForScope> forStack;

    // GitHub #437, #438: the loops whose body holds a `continue` or a `break` (counted in the order their forbegin comes). Only they pay for the lane record:
    // the IR of every other loop is what it was.
    // GitHub #433: `break N` and `continue N` reach the N innermost loops, so each of them is armed; an illuminance is a level too (-1: nothing to arm).
    auto levelsOfBreak = [](const IRInstr &ins) -> int {
        if (ins.operands.empty())
            return 1;
        const int n = atoi(ins.operands[0].token.c_str());
        return n > 1 ? n : 1;
    };
    std::vector<bool> forHasContinue;
    {
        std::vector<long> open;
        for (const IRBlock &blk : irFn.blocks)
            for (const IRInstr &ins : blk.instrs) {
                if (ins.opcode == "forbegin" || ins.opcode == "whilebegin") {
                    open.push_back((long)forHasContinue.size());
                    forHasContinue.push_back(false);
                }
                else if (ins.opcode == "illuminance")
                    open.push_back(-1);
                else if ((ins.opcode == "continue" || ins.opcode == "break") && !open.empty()) {
                    const size_t reach = std::min(open.size(), (size_t)levelsOfBreak(ins));
                    for (size_t k = 0; k < reach; ++k)
                        if (open[open.size() - 1 - k] >= 0)
                            forHasContinue[(size_t)open[open.size() - 1 - k]] = true;
                }
                else if ((ins.opcode == "forend" || ins.opcode == "endfor" || ins.opcode == "endwhile" || ins.opcode == "endilluminance") && !open.empty())
                    open.pop_back();
            }
    }
    // The loops open at the instruction being emitted, innermost last: an index into forStack, or -1 for an illuminance
    std::vector<int> levelStack;
    size_t forOrdinal = 0;

    // -----------------------------------------------------------------------
    // Layer C: if/else skip targets (GitHub #71).
    // The interpreter's if and else jump to their label operand when no
    // point is left active (IF2EXPR_POST/ELSEIFEXPR_POST, scriptOpcodes.h),
    // so nothing in a block that no point enters runs. The flat batch model
    // below masks per-vertex writes but would still run every construct with
    // side effects at block entry: the illumination hook of illuminate/solar,
    // the light shaders of illuminance, gather's bundle and its sample loop
    // (which read operands the masked block never wrote). if/else therefore
    // branch to the block of their label when numActive is 0; that block
    // starts with the matching else/endif, which still updates the tags.
    // Keyed by label ("#!LabelN"), created on first use.
    // -----------------------------------------------------------------------
    std::unordered_map<std::string, llvm::BasicBlock *> skipTargets;

    // -----------------------------------------------------------------------
    // Layer G: gather() loop scope tracking.
    // Unlike illuminance/for, gatherEnd's backward jump targets the label
    // right after `gather` itself (GATHERENDEXPR_PRE's jmp(argument(0))),
    // so the header/back-edge is wired entirely inline at the gather/
    // gatherEnd opcode sites — no outer block-boundary matching needed.
    // gather/gatherElse's own jmp(argument(0)) targets are forward
    // numActive==0 skips, handled for free by tag masking (same as if/else).
    // -----------------------------------------------------------------------
    struct GatherScope {
            llvm::BasicBlock *headerBB;
            llvm::BasicBlock *exitBB;
    };
    std::vector<GatherScope> gatherStack;

    // -----------------------------------------------------------------------
    // GitHub #8: tags-masked-scope depth tracking, consulted by collapseArgs
    // below. if/else, illuminate/endilluminate, solar/endsolar, and the
    // illuminance/gather loop BODIES (not their outer loop-continuation
    // branch, which is real LLVM control flow) are all implemented via the
    // SAME "flat batch" model: every instruction of a block that at least
    // one vertex enters executes (if/else branch over a block no vertex
    // enters, GitHub #71), and only per-vertex `tags` mutation
    // (op_if_update, op_illuminate_begin, etc.) decides whether a given
    // vertex's write actually applies. A uniform-
    // classified instruction (destination and every operand stride 0)
    // lexically nested inside any of these scopes must still respect that
    // masking -- collapseArgs's "n=1, tags=null" fast path is only valid at
    // depth 0, where there is no enclosing scope for it to ignore.
    //
    // for/while loops are NOT included here: confirmed via direct testing
    // (a uniform assignment inside a false-from-the-start `while` renders
    // correctly under JIT) that they use real LLVM conditional branching
    // (B.CreateCondBr in the forbegin/for/forend handling below) with no
    // tags-based masking at all, so collapseArgs's fast path is genuinely
    // safe there -- the loop body's LLVM basic block is simply never
    // reached when the condition is false, nothing to bypass.
    //
    // A plain int suffices (not a stack) since these scopes are always
    // properly nested/paired in valid compiled bytecode -- only the net
    // depth at any given instruction matters to collapseArgs, not the
    // identity of each enclosing scope.
    // -----------------------------------------------------------------------
    int conditionalDepth = 0;

    auto *i32Ty = llvm::Type::getInt32Ty(ctx);
    auto *f32Ty = llvm::Type::getFloatTy(ctx);
    auto *ptrTy = llvm::PointerType::getUnqual(ctx);
    auto *voidTy = llvm::Type::getVoidTy(ctx);

    // -----------------------------------------------------------------------
    // Layer C: numActive / numPassive stack slots for conditional execution.
    // op_if_update / op_else_update / op_endif_update write into these.
    // -----------------------------------------------------------------------
    auto *numActivePtr = B.CreateAlloca(i32Ty, nullptr, "numActive");
    auto *numPassivePtr = B.CreateAlloca(i32Ty, nullptr, "numPassive");
    if (lightEntry) {
        // A light is run by iterateLights() under whatever tags its surface has, and starts from the counts that
        // went with them (GitHub #100), as the interpreter does. Every other shader starts all-active, so its
        // bytes are unchanged.
        auto *entryTy = llvm::FunctionType::get(voidTy, {i32Ty, ptrTy, ptrTy}, false);
        auto *entryFn = declareOp(mod, "op_entry_counts", entryTy);
        B.CreateCall(entryFn, {numVerts, numActivePtr, numPassivePtr});
    }
    else {
        B.CreateStore(numVerts, numActivePtr);
        B.CreateStore(B.getInt32(0), numPassivePtr);
    }

    // -----------------------------------------------------------------------
    // Helper: load a float* pointer from one of the stuff[] slot arrays.
    // -----------------------------------------------------------------------
    auto loadVarPtr = [&](const VarDesc &d) -> llvm::Value * {
        llvm::Value *slot = (d.slot == 1) ? slot1 : slot2;
        auto *gep = B.CreateGEP(ptrTy, slot, B.getInt32(d.idx));
        return B.CreateLoad(ptrTy, gep);
    };

    // -----------------------------------------------------------------------
    // Helper: resolve a named variable → (float*, stride).
    // -----------------------------------------------------------------------
    auto resolveVar = [&](const std::string &tok, VarDesc &out) -> bool {
        auto it = varTbl.find(tok);
        if (it == varTbl.end())
            return false;
        out = it->second;
        return true;
    };

    // -----------------------------------------------------------------------
    // Layer A: allocLiteral — materialize a bare literal token that isn't a
    // declared variable. Handles numeric literals (stack float) and quoted
    // string literals (global string + a ptrTy alloca, matching how string
    // locals are represented as char** so callers can treat both uniformly).
    // Returns {alloca_ptr, 0} on success or {nullptr, 0} if not a literal.
    // -----------------------------------------------------------------------
    auto allocLiteral = [&](const std::string &tok) -> std::pair<llvm::Value *, int> {
        float v = 0.f;
        if (parseLiteralFloat(tok, &v)) {
            auto *alloca = B.CreateAlloca(f32Ty, nullptr, "lit");
            B.CreateStore(llvm::ConstantFP::get(f32Ty, v), alloca);
            return {alloca, 0};
        }
        if (tok.size() >= 2 && tok.front() == '"' && tok.back() == '"') {
            std::string s = tok.substr(1, tok.size() - 2);
            // The runtime .rslo loader unescapes \n/\t/\r/\\ via
            // osProcessEscapes() when it re-parses a compiled string
            // literal (libshader/runtime/rslo.l, libshader/shading/rslo.l)
            // -- the JIT path materializes this token directly from the
            // IR's raw text and never round-trips through that loader, so
            // without this call a literal like "...\n" would carry a
            // literal backslash-n into the shader instead of a real
            // newline. Found via printf() (GitHub #11) parity testing
            // against the interpreter; applies to every JIT string literal,
            // not just printf's.
            osProcessEscapes(s.data());
            s.resize(std::strlen(s.data()));
            llvm::Value *sptr = B.CreateGlobalString(s, "strlit");
            auto *alloca = B.CreateAlloca(ptrTy, nullptr, "strlit_pp");
            B.CreateStore(sptr, alloca);
            return {alloca, 0};
        }
        return {nullptr, 0};
    };

    // -----------------------------------------------------------------------
    // getVar: resolve operand at position i.
    // Tries variable table first, then falls back to literal allocation.
    // Returns {nullptr, 0} if neither succeeds.
    // -----------------------------------------------------------------------
    auto getVar = [&](const IRInstr &ins, int i) -> std::pair<llvm::Value *, int> {
        if (i >= (int)ins.operands.size())
            return {nullptr, 0};
        const std::string &tok = ins.operands[i].token;

        VarDesc d;
        if (resolveVar(tok, d))
            return {loadVarPtr(d), d.stride};

        // Layer A: literal (numeric or string)
        auto lit = allocLiteral(tok);
        if (lit.first)
            return lit;

        return {nullptr, 0};
    };

    // -----------------------------------------------------------------------
    // operandsOk: the one check every builtin branch makes after it resolves its operands (GitHub #237). An operand
    // that does not resolve, or an instruction with fewer operands than its branch reads, fails the emit with one
    // message naming the function, the mnemonic, the roles that did not resolve and the instruction's tokens, as the
    // illuminate and solar branches do. It never skips the instruction: a skipped call leaves the destination with its
    // previous value and the .slo computes something else, with no diagnostic. A branch writes
    //     if (!operandsOk(ins, minOperands, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
    //         return false;
    // and the three helpers below, which return nothing, set operandFailure, which is read after the opcode chain.
    // The illuminance branch makes its own checks (spec 059: a hard error for 3 to 6 operands that do not resolve; it never
    // emits the body unmasked). Not covered, deliberately: the texture/environment/shadow branch.
    // -----------------------------------------------------------------------
    bool operandFailure = false;
    auto operandsOk = [&](const IRInstr &ins, size_t minOperands,
                          std::initializer_list<std::pair<const char *, bool>> resolved) -> bool {
        std::string missing;
        for (const auto &r : resolved) {
            if (r.second)
                continue;
            if (!missing.empty())
                missing += ", ";
            missing += std::string("'") + r.first + "'";
        }
        const bool enough = ins.operands.size() >= minOperands;
        if (missing.empty() && enough)
            return true;
        std::string text = ins.result.empty() ? "(no result)" : ins.result;
        for (const IROperand &o : ins.operands)
            text += " " + o.token;
        if (!enough)
            emitterMessage("llvmEmitter: in '%s', '%s' has %zu operand(s), at least %zu expected (instruction: %s)\n",
                           std::string(func->getName()).c_str(), ins.opcode.c_str(), ins.operands.size(), minOperands,
                           text.c_str());
        else
            emitterMessage("llvmEmitter: in '%s', '%s': operand %s does not resolve (instruction: %s)\n",
                           std::string(func->getName()).c_str(), ins.opcode.c_str(), missing.c_str(), text.c_str());
        operandFailure = true;
        return false;
    };

    // -----------------------------------------------------------------------
    // emitParamList: the optional parameter list of a builtin (GitHub #55),
    // the (name, value) pairs from operand `first` on, materialized as the
    // four arrays a TJitParamList (shading.h) is made of: names, value
    // pointers, steps (VarDesc::itemBytes: the bytes of one vertex's value,
    // what plBegin() reads from the operand) and isVarying. What each name
    // means is decided at run time, by the same CPLLookup::bind() the
    // interpreter uses; nothing here knows any parameter by name. A list the
    // JIT cannot pass (an odd number of operands, a name that is not a string
    // literal, a value that resolves to nothing) fails the emit with a
    // diagnostic naming the mnemonic: dropping it silently is the bug #55 was.
    // -----------------------------------------------------------------------
    struct ParamListArgs {
            llvm::Value *names, *values, *steps, *isVarying;
            int numPairs;
    };
    auto emitParamList = [&](const IRInstr &ins, size_t first, ParamListArgs &out) -> bool {
        const std::string fnName = std::string(func->getName());
        const size_t numOperands = ins.operands.size() > first ? ins.operands.size() - first : 0;
        if (numOperands % 2 != 0) {
            emitterMessage(
                "llvmEmitter: in '%s', the parameter list of '%s' ends in a name with no value\n",
                fnName.c_str(), ins.opcode.c_str());
            return false;
        }
        out.numPairs = (int)(numOperands / 2);
        if (out.numPairs == 0) {
            llvm::Value *nullPtr = llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(ctx));
            out.names = out.values = out.steps = out.isVarying = nullPtr;
            return true;
        }
        auto *arrPtrTy = llvm::ArrayType::get(ptrTy, out.numPairs);
        auto *arrI32Ty = llvm::ArrayType::get(i32Ty, out.numPairs);
        out.names = B.CreateAlloca(arrPtrTy, nullptr, "pl_names");
        out.values = B.CreateAlloca(arrPtrTy, nullptr, "pl_values");
        out.steps = B.CreateAlloca(arrI32Ty, nullptr, "pl_steps");
        out.isVarying = B.CreateAlloca(arrI32Ty, nullptr, "pl_varying");
        for (int k = 0; k < out.numPairs; k++) {
            const std::string &nameTok = ins.operands[first + 2 * k].token;
            if (nameTok.size() < 2 || nameTok.front() != '"' || nameTok.back() != '"') {
                emitterMessage(
                    "llvmEmitter: in '%s', parameter %d of the parameter list of '%s' is not a string literal ('%s')\n",
                    fnName.c_str(), k, ins.opcode.c_str(), nameTok.c_str());
                return false;
            }
            const std::string &valTok = ins.operands[first + 2 * k + 1].token;
            llvm::Value *valPtr = nullptr;
            int stepBytes = 0;
            bool isVarying = false;
            VarDesc valDesc;
            if (resolveVar(valTok, valDesc)) {
                valPtr = loadVarPtr(valDesc);
                stepBytes = valDesc.itemBytes;
                isVarying = valDesc.stride != 0;
            }
            else if (auto lit = allocLiteral(valTok); lit.first) {
                valPtr = lit.first;
                stepBytes = (valTok.front() == '"') ? (int)sizeof(const char *) : (int)sizeof(float);
            }
            else {
                emitterMessage(
                    "llvmEmitter: in '%s', the value of parameter %s of '%s' does not resolve ('%s')\n",
                    fnName.c_str(), nameTok.c_str(), ins.opcode.c_str(), valTok.c_str());
                return false;
            }
            const std::string nameStr = nameTok.substr(1, nameTok.size() - 2);
            llvm::Value *namePtr = B.CreateGlobalString(nameStr, "pl_name");
            B.CreateStore(namePtr, B.CreateGEP(arrPtrTy, out.names, {B.getInt32(0), B.getInt32(k)}));
            B.CreateStore(valPtr, B.CreateGEP(arrPtrTy, out.values, {B.getInt32(0), B.getInt32(k)}));
            B.CreateStore(B.getInt32(stepBytes), B.CreateGEP(arrI32Ty, out.steps, {B.getInt32(0), B.getInt32(k)}));
            B.CreateStore(B.getInt32(isVarying ? 1 : 0), B.CreateGEP(arrI32Ty, out.isVarying, {B.getInt32(0), B.getInt32(k)}));
        }
        return true;
    };

    // -----------------------------------------------------------------------
    // Pre-declare common function types.
    // -----------------------------------------------------------------------
    // Binary: (dst,sd, a,sa, b,sb, n, tags)
    auto *binOpTy = llvm::FunctionType::get(voidTy,
                                            {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
    // Unary: (dst,sd, a,sa, n, tags)
    auto *unOpTy = llvm::FunctionType::get(voidTy,
                                           {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
    // Ternary: (dst,sd, a,sa, b,sb, c,sc, n, tags)
    auto *ternOpTy = llvm::FunctionType::get(voidTy,
                                             {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
    // Quaternary: (dst,sd, a,sa, b,sb, c,sc, d,sd2, n, tags)
    auto *quatOpTy = llvm::FunctionType::get(voidTy,
                                             {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
    // op_if_update(cond,scond, tags, n, numActive*, numPassive*)
    auto *ifUpdTy = llvm::FunctionType::get(voidTy,
                                            {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, ptrTy}, false);
    // op_else_update / op_endif_update(tags, n, numActive*, numPassive*)
    auto *elseUpdTy = llvm::FunctionType::get(voidTy,
                                              {ptrTy, i32Ty, ptrTy, ptrTy}, false);
    // op_gather_begin / op_gather_else / op_gather_end(numActive*, numPassive*) -> i32
    // (real signatures in rslOps.h take no tags/n — gather state lives on
    // currentShadingState, read internally by jitGatherBegin/Else/End).
    auto *gatherOpTy = llvm::FunctionType::get(i32Ty,
                                               {ptrTy, ptrTy}, false);

    // -----------------------------------------------------------------------
    // Emit helpers for common op patterns.
    // -----------------------------------------------------------------------
    // T025/T026 (contracts/op-uniform-collapse.md): an instruction is
    // uniform-classified iff its destination stride and every operand
    // stride are 0. When it is, the emitted call MUST pass n=1 and
    // tags=null TOGETHER (§2.3 forbids n=1 with a live tag pointer) —
    // this helper is the single place that pairing is enforced, so no
    // call site can emit one half without the other.
    //
    // GitHub #8: at conditionalDepth == 0 the plain n=1/tags=null fast path
    // applies unconditionally, as before. Inside any tags-masked scope
    // (if/else, illuminate, solar, the illuminance/gather loop body) that
    // fast path is wrong in BOTH directions and neither error is
    // acceptable:
    //   - passing n=1 with a live tags pointer would let the loop test
    //     ACTIVE(tags, 0) -- this scope's mask at index 0 -- which can be
    //     false even when other vertices in the batch ARE active, wrongly
    //     suppressing an instruction that must still run once (§2.3
    //     forbids this pairing outright: a uniform-classified instruction
    //     lexically inside a VARYING conditional must execute exactly once
    //     unconditionally, ignoring the enclosing mask entirely -- see
    //     tests/shaders/probes/uniform_in_conditional_probe.sl's contract).
    //   - passing the real (numVerts, tags) and letting the op's own
    //     `for (i) if (ACTIVE(tags,i))` loop run is wrong the other way for
    //     a non-idempotent op (e.g. `bias = bias + 1`): every active vertex
    //     re-applies the op, so an accumulator advances numActive times
    //     instead of once.
    // The correct rule (confirmed against the interpreter, which reaches
    // this instruction via a real jump and so naturally executes it once
    // iff the branch was taken at all): execute exactly once iff at least
    // one vertex in the batch is currently active, with tags still null so
    // no per-vertex ACTIVE() masking narrows it further. n is therefore
    // computed at runtime from numActivePtr rather than hardcoded to 1.
    auto collapseArgs = [&](int dstStrideVal,
                            const std::vector<int> &operandStrides)
        -> std::pair<llvm::Value *, llvm::Value *> {
        bool uniform = (dstStrideVal == 0);
        for (int s : operandStrides)
            uniform = uniform && (s == 0);
        if (!uniform)
            return {numVerts, tags};
        if (conditionalDepth == 0)
            return {B.getInt32(1), llvm::ConstantPointerNull::get(ptrTy)};
        auto *na = B.CreateLoad(i32Ty, numActivePtr);
        auto *any = B.CreateICmpNE(na, B.getInt32(0));
        auto *n = B.CreateSelect(any, B.getInt32(1), B.getInt32(0));
        return {n, llvm::ConstantPointerNull::get(ptrTy)};
    };

    // Layer C (GitHub #71): after an if/else tag update, branch to the block
    // of `label` when no point is left active, as the interpreter's jump does.
    // That block is placed when the instruction loop reaches it.
    auto branchOverIfNoneActive = [&](const std::string &label) {
        llvm::BasicBlock *&target = skipTargets[label];
        if (!target)
            target = llvm::BasicBlock::Create(ctx, "if.skip", func);
        auto *bodyBB = llvm::BasicBlock::Create(ctx, "if.body", func);
        auto *na = B.CreateLoad(i32Ty, numActivePtr);
        auto *none = B.CreateICmpEQ(na, B.getInt32(0));
        B.CreateCondBr(none, target, bodyBB);
        B.SetInsertPoint(bodyBB);
    };

    auto emitBin = [&](const IRInstr &ins, const char *name,
                       llvm::Value *dst, llvm::Value *dstStride, int dstStrideVal) {
        auto [a, sa] = getVar(ins, 0);
        auto [b, sb] = getVar(ins, 1);
        if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}, {"b", b != nullptr}}))
            return;
        auto *fn = declareOp(mod, name, binOpTy);
        auto [n, tg] = collapseArgs(dstStrideVal, {sa, sb});
        B.CreateCall(fn, {dst, dstStride, a, B.getInt32(sa), b, B.getInt32(sb), n, tg});
    };

    auto emitUn = [&](const IRInstr &ins, const char *name,
                      llvm::Value *dst, llvm::Value *dstStride, int dstStrideVal) {
        auto [a, sa] = getVar(ins, 0);
        if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
            return;
        auto *fn = declareOp(mod, name, unOpTy);
        auto [n, tg] = collapseArgs(dstStrideVal, {sa});
        B.CreateCall(fn, {dst, dstStride, a, B.getInt32(sa), n, tg});
    };

    auto emitTern = [&](const IRInstr &ins, const char *name,
                        llvm::Value *dst, llvm::Value *dstStride, int dstStrideVal) {
        auto [a, sa] = getVar(ins, 0);
        auto [b, sb] = getVar(ins, 1);
        auto [c, sc] = getVar(ins, 2);
        if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}, {"b", b != nullptr}, {"c", c != nullptr}}))
            return;
        auto *fn = declareOp(mod, name, ternOpTy);
        auto [n, tg] = collapseArgs(dstStrideVal, {sa, sb, sc});
        B.CreateCall(fn, {dst, dstStride, a, B.getInt32(sa),
                          b, B.getInt32(sb), c, B.getInt32(sc), n, tg});
    };

    // -----------------------------------------------------------------------
    // Main instruction loop.
    // if/else/endif  — tag-update calls, plus a branch over a block no point
    //                  enters (Layer C skip targets).
    // illuminance    — generates real LLVM loop structure (Layer E).
    // -----------------------------------------------------------------------
    for (const IRBlock &blk : irFn.blocks) {

        // -----------------------------------------------------------------
        // Layer C: an if/else skip target starts here. The code before it
        // falls through into it.
        // -----------------------------------------------------------------
        if (!blk.label.empty()) {
            auto it = skipTargets.find(blk.label);
            if (it != skipTargets.end()) {
                if (!currentBlockHasTerminator(B))
                    B.CreateBr(it->second);
                B.SetInsertPoint(it->second);
                skipTargets.erase(it);
            }
        }

        // -----------------------------------------------------------------
        // Layer F: block-boundary checks for for/while loop.
        // -----------------------------------------------------------------
        if (!blk.label.empty() && !forStack.empty()) {
            ForScope &fs = forStack.back();
            if (blk.label == fs.latchLabel) {
                // Body falls through to latch.
                if (!currentBlockHasTerminator(B))
                    B.CreateBr(fs.latchBB);
                B.SetInsertPoint(fs.latchBB);
                if (fs.basePtr) {
                    // The lanes that took a continue run again from here, before the update expression
                    auto *latchTy = llvm::FunctionType::get(voidTy, {ptrTy, ptrTy, i32Ty, ptrTy, ptrTy, ptrTy}, false);
                    B.CreateCall(declareOp(mod, "op_for_latch", latchTy),
                                 {fs.execCountPtr, tags, numVerts, numActivePtr, numPassivePtr, fs.basePtr});
                }
            }
            if (blk.label == fs.exitLabel) {
                // Latch falls through back to condition (loop back).
                if (!currentBlockHasTerminator(B))
                    B.CreateBr(fs.condBB);
                // Emit forend in the exit BB.
                B.SetInsertPoint(fs.exitBB);
                auto *endTy = llvm::FunctionType::get(voidTy,
                                                      {ptrTy, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                auto *endFn = declareOp(mod, "op_forend", endTy);
                B.CreateCall(endFn, {fs.execCountPtr, tags, numVerts,
                                     numActivePtr, numPassivePtr});
                forStack.pop_back();
                levelStack.pop_back();
            }
        }

        // -----------------------------------------------------------------
        // Layer E: block-boundary check for illuminance scope exit.
        // When we enter the block whose label matches the innermost scope's
        // exitLabel, we close the loop: fall through body → latch → check,
        // then set the insert point to the exit BB.
        // -----------------------------------------------------------------
        if (!blk.label.empty() && !illumStack.empty() &&
            blk.label == illumStack.back().exitLabel) {
            IllumScope &sc = illumStack.back();

            // If the body BB has no terminator yet (normal fall-through path),
            // branch to the latch.
            if (!currentBlockHasTerminator(B))
                B.CreateBr(sc.latchBB);

            // Emit latch: call op_illuminance_next, branch body or exit.
            B.SetInsertPoint(sc.latchBB);
            auto *nextTy = llvm::FunctionType::get(i32Ty,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy}, false);
            auto *nextFn = declareOp(mod, "op_illuminance_next", nextTy);
            auto *more = B.CreateCall(nextFn,
                                      {tags, numVerts, numActivePtr, numPassivePtr});
            auto *hasmr = B.CreateICmpNE(more, B.getInt32(0));
            B.CreateCondBr(hasmr, sc.bodyBB, sc.exitBB);

            // Continue emitting into the exit BB.
            B.SetInsertPoint(sc.exitBB);
            illumStack.pop_back();
            levelStack.pop_back();
            --conditionalDepth;
        }

        for (const IRInstr &ins : blk.instrs) {
            const std::string &op = ins.opcode;

            // ----------------------------------------------------------------
            // Terminator
            // ----------------------------------------------------------------
            if (op == "return") {
                if (!currentBlockHasTerminator(B))
                    B.CreateRetVoid();
                // Emission stops here, so a skip target whose label has not
                // come yet would be left without a terminator
                for (auto &[label, bb] : skipTargets) {
                    B.SetInsertPoint(bb);
                    B.CreateRetVoid();
                }
                return true;
            }

            // ----------------------------------------------------------------
            // Labels / jumps — no-ops in the flat batch model.
            // Tags control per-vertex activity. The only skips are the
            // if/else branches over a block no vertex enters (Layer C).
            // ----------------------------------------------------------------
            if (op == "jmp")
                continue;

            // ----------------------------------------------------------------
            // DSO shadeop call (spec 038). Dispatched BEFORE the destination
            // prelude below: for a DSO instruction ins.result is the operand's
            // NAME, not a destination, so resolving it as one would take a
            // shader variable of that name as the destination, or fall back to
            // stride 3 and make a uniform call look varying to collapseArgs.
            // The destination is the decoded operand, and only the decoded
            // destination's and arguments' strides reach collapseArgs.
            // ----------------------------------------------------------------
            if (op == "DSO") {
                DsoCall call;
                if (!decodeDsoCall(ins, call) || dsoSlots.global == nullptr) {
                    emitterMessage("llvmEmitter: malformed DSO instruction in '%s'\n", std::string(func->getName()).c_str());
                    return false;
                }
                const int slot = dsoSlots.index.at(DsoSlots::key(call.name, call.proto));
                const int argc = (int)ins.operands.size() - call.firstArgument;

                // argv[0] is the destination (null for a void operand), argv[1..argc] the arguments; steps[] the
                // per-vertex byte size of each (0 for a uniform operand or a literal).
                llvm::IRBuilder<> entryB(entryBB, entryBB->begin()); // allocas in the entry block: a call inside a loop must not grow the stack
                auto *argvTy = llvm::ArrayType::get(ptrTy, argc + 1);
                auto *stepsTy = llvm::ArrayType::get(i32Ty, argc + 1);
                auto *argvArr = entryB.CreateAlloca(argvTy, nullptr, "dso_argv");
                auto *stepsArr = entryB.CreateAlloca(stepsTy, nullptr, "dso_steps");

                bool anyVarying = false;
                bool ok = true;
                auto bind = [&](int position, int operandIndex) {
                    llvm::Value *p = llvm::ConstantPointerNull::get(ptrTy);
                    int step = 0;
                    if (operandIndex >= 0) {
                        auto [ptr, stride] = getVar(ins, operandIndex);
                        if (!ptr) {
                            ok = false;
                            return;
                        }
                        p = ptr;
                        VarDesc d{};
                        if (stride != 0 && resolveVar(ins.operands[operandIndex].token, d))
                            step = d.itemBytes;
                        anyVarying = anyVarying || stride != 0;
                    }
                    B.CreateStore(p, B.CreateGEP(argvTy, argvArr, {B.getInt32(0), B.getInt32(position)}));
                    B.CreateStore(B.getInt32(step), B.CreateGEP(stepsTy, stepsArr, {B.getInt32(0), B.getInt32(position)}));
                };
                bind(0, call.dstOperand);
                for (int k = 0; k < argc && ok; ++k)
                    bind(k + 1, call.firstArgument + k);
                if (!ok) {
                    emitterMessage("llvmEmitter: DSO call of '%s' in '%s' has an operand that is neither a variable nor a literal\n",
                                   call.name.c_str(), std::string(func->getName()).c_str());
                    return false;
                }

                // All strides 0 -> run once (n=1, no tags; or once iff a point is active inside a masked scope).
                auto [n, tg] = collapseArgs(anyVarying ? 1 : 0, {});

                auto *slotPtr = B.CreateGEP(dsoSlots.globalType, dsoSlots.global, {B.getInt32(0), B.getInt32(slot)});
                auto *slotEntry = B.CreateLoad(ptrTy, slotPtr, "dso_slot");
                auto *ty = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, i32Ty, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_dso_call", ty);
                B.CreateCall(fn, {slotEntry, B.getInt32(call.isVoid ? 1 : 0), B.getInt32(inInit ? 1 : 0), B.getInt32(argc), argvArr, stepsArr, n, tg});
                continue;
            }

            // ----------------------------------------------------------------
            // Resolve destination variable.
            // ----------------------------------------------------------------
            VarDesc dstDesc{};
            bool hasDst = !ins.result.empty() && resolveVar(ins.result, dstDesc);
            llvm::Value *dst = hasDst ? loadVarPtr(dstDesc) : nullptr;
            int dstStrideVal = hasDst ? dstDesc.stride : 3;
            llvm::Value *dstStride = B.getInt32(dstStrideVal);

            // Coverage gate: kHandledOpcodes is the single source of truth
            // the libshader coverage-guard ctest also reads (research.md
            // D3). Hardened (spec 017-jit-builtin-function-coverage, US2,
            // gate-hardening-contract.md): an opcode/function not in the
            // table is now a hard compile failure, not a silent skip — the
            // silent-skip behavior is exactly what let random()/urandom()
            // (issue #1) and 26 more builtin functions ship broken under
            // --jit with zero diagnostic. Sequencing requirement (FR-009):
            // this MUST NOT land before every builtin function any
            // currently-shipped shader calls has JIT support (confirmed
            // via research.md D4 -- zero shipped shaders reference any
            // function outside spec 017 US1's six once US1 lands).
            if (!isHandledOpcode(op)) {
                emitterMessage(
                    "llvmEmitter: JIT coverage gap for '%s': builtin '%s' has no "
                    "emitFunction() case (kHandledOpcodes[] is missing it)\n",
                    std::string(func->getName()).c_str(), op.c_str());
                return false;
            }

            // ================================================================
            // Layer C: Conditional control flow
            // ================================================================
            if (op == "if") {
                auto [cond, sc] = getVar(ins, 0);
                if (!operandsOk(ins, 1, {{"cond", cond != nullptr}}))
                    return false;
                {
                    auto *fn = declareOp(mod, "op_if_update", ifUpdTy);
                    B.CreateCall(fn, {cond, B.getInt32(sc), tags, numVerts,
                                      numActivePtr, numPassivePtr});
                    // if <cond> <else-or-endif label>
                    if (ins.operands.size() >= 2)
                        branchOverIfNoneActive(ins.operands[1].token);
                }
                ++conditionalDepth;
                continue;
            }
            if (op == "else") {
                auto *fn = declareOp(mod, "op_else_update", elseUpdTy);
                B.CreateCall(fn, {tags, numVerts, numActivePtr, numPassivePtr});
                // else <endif label>
                if (!ins.operands.empty())
                    branchOverIfNoneActive(ins.operands[0].token);
                continue;
            }
            if (op == "endif") {
                auto *fn = declareOp(mod, "op_endif_update", elseUpdTy);
                B.CreateCall(fn, {tags, numVerts, numActivePtr, numPassivePtr});
                --conditionalDepth;
                continue;
            }

            // ================================================================
            // Layer G: gatherHeader — sets up the CGatherBundle consumed by
            // gather/gatherElse/gatherEnd below. IR operand layout (see
            // expression.cpp CGatherFunction::getCode, the sole producer of
            // this opcode's text): operands[0]=category (a ray-trace category
            // string; both backends read it since GitHub #202: "" and
            // "illuminance" are the plain gather, "samplepattern" traces no
            // ray, anything else warns once per shader). The literal "" and
            // "illuminance" keep op_gatherHeader_v2 (a plain gather, and the
            // bytes of every such .slo unchanged); any other operand calls
            // op_gatherHeader_v3 with the string), [1]=P, [2]=D, [3]=sampleCone,
            // [4]=samples, [5..]=alternating name/value pairs (the named
            // overrides bias/maxdist/samplebase/distribution/label, and any
            // surface:/ray: output bindings). Marshals those pairs with
            // emitParamList() (GitHub #55) and delegates everything else to
            // CShadingContext::jitGatherHeaderBegin via that trampoline —
            // per-name dispatch (override vs. output) happens at runtime
            // inside the real CGatherLookup::bind()/addOutput(), not here.
            // ================================================================
            if (op == "gatherHeader") {
                if (!operandsOk(ins, 5, {}))
                    return false;
                auto [P, sP] = getVar(ins, 1);
                auto [D, sD] = getVar(ins, 2);
                auto [sampleCone, ssc] = getVar(ins, 3);
                auto [samplesPtr, sSam] = getVar(ins, 4);
                if (!operandsOk(ins, 0, {{"P", P != nullptr}, {"D", D != nullptr}, {"sampleCone", sampleCone != nullptr}, {"samplesPtr", samplesPtr != nullptr}}))
                    return false;
                llvm::Value *samplesVal = B.CreateLoad(f32Ty, samplesPtr);

                ParamListArgs pl;
                if (!emitParamList(ins, 5, pl))
                    return false;

                // strideP/sD/ssc come from getVar() above (0=uniform, 1=float,
                // 3=vector) -- must be threaded through, not discarded, so
                // op_gatherHeader's per-vertex walk doesn't advance a uniform
                // source (e.g. a compile-time-constant sampleCone promoted by
                // CUniformLiftingPass) past its single-element allocation.
                auto *ghTy = llvm::FunctionType::get(voidTy,
                                                     {ptrTy, ptrTy, ptrTy, ptrTy, i32Ty,
                                                      ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, f32Ty, i32Ty},
                                                     false);
                // The category is a string literal, or a compiler temporary that one vustring (or movess) gives a literal (the usual form) and nothing else writes
                const std::string &cat = ins.operands[0].token;
                std::string catLiteral = cat;
                if (!cat.empty() && cat.front() != '"') {
                    int writes = 0;
                    std::string moved;
                    for (const IRBlock &gb : irFn.blocks)
                        for (const IRInstr &gi : gb.instrs) {
                            if (gi.result != cat)
                                continue;
                            ++writes;
                            if (gi.opcode == "vustring" || gi.opcode == "movess")
                                for (const IROperand &go : gi.operands)
                                    if (!go.token.empty() && go.token.front() == '"')
                                        moved = go.token;
                        }
                    catLiteral = writes == 1 ? moved : std::string();
                }
                if (catLiteral == "\"\"" || catLiteral == "\"illuminance\"") {
                    auto *fn = declareOp(mod, "op_gatherHeader_v2", ghTy);
                    B.CreateCall(fn, {pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs),
                                      P, B.getInt32(sP), D, B.getInt32(sD), sampleCone, B.getInt32(ssc),
                                      samplesVal, callSiteArg(B, ins)});
                    continue;
                }
                auto *categoryPtr = getVar(ins, 0).first;
                if (!categoryPtr) {
                    emitterMessage("llvmEmitter: in '%s', the category operand of 'gather' does not resolve ('%s')\n", std::string(func->getName()).c_str(), cat.c_str());
                    return false;
                }
                auto *gh3Ty = llvm::FunctionType::get(voidTy,
                                                      {ptrTy, ptrTy, ptrTy, ptrTy, i32Ty,
                                                       ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, f32Ty, i32Ty, ptrTy},
                                                      false);
                auto *fn3 = declareOp(mod, "op_gatherHeader_v3", gh3Ty);
                B.CreateCall(fn3, {pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs),
                                   P, B.getInt32(sP), D, B.getInt32(sD), sampleCone, B.getInt32(ssc),
                                   samplesVal, callSiteArg(B, ins), categoryPtr});
                continue;
            }

            // ================================================================
            // Layer G: gather() / gatherElse / gatherEnd
            // gather/gatherElse are tag-mask-only (like if/else — their own
            // jmp(argument(0)) forward-skip targets are subsumed by masking).
            // gatherEnd is the one genuine backward branch (GI sample loop),
            // wired inline via headerBB/exitBB — see GatherScope above.
            // ================================================================
            if (op == "gather") {
                // headerBB must contain the op_gather_begin call itself, since
                // gatherEnd's backward branch re-enters here — GATHERENDEXPR_PRE's
                // jmp(argument(0)) re-runs the interpreter's GATHEREXPR_PRE (fresh
                // sampling + traceEx) on every remaining-sample iteration, not just
                // the tag-mask body that follows.
                auto *headerBB = llvm::BasicBlock::Create(ctx, "gather.header", func);
                auto *exitBB = llvm::BasicBlock::Create(ctx, "gather.exit", func);
                B.CreateBr(headerBB);
                B.SetInsertPoint(headerBB);

                auto *fn = declareOp(mod, "op_gather_begin", gatherOpTy);
                B.CreateCall(fn, {numActivePtr, numPassivePtr});

                gatherStack.push_back({headerBB, exitBB});
                ++conditionalDepth;
                continue;
            }
            if (op == "gatherElse") {
                auto *fn = declareOp(mod, "op_gather_else", gatherOpTy);
                B.CreateCall(fn, {numActivePtr, numPassivePtr});
                continue;
            }
            if (op == "gatherEnd") {
                if (gatherStack.empty())
                    continue;
                GatherScope sc = gatherStack.back();
                gatherStack.pop_back();
                --conditionalDepth;

                auto *fn = declareOp(mod, "op_gather_end", gatherOpTy);
                auto *res = B.CreateCall(fn, {numActivePtr, numPassivePtr});
                auto *more = B.CreateICmpNE(res, B.getInt32(0));
                B.CreateCondBr(more, sc.headerBB, sc.exitBB);

                B.SetInsertPoint(sc.exitBB);
                continue;
            }

            // ================================================================
            // Layer D: illuminate / endilluminate
            // op_illuminate_begin/end are in rslOps.h
            // ================================================================
            if (op == "illuminate") {
                // The two forms: "illuminate from #!Label" and
                // "illuminate from axis angle #!Label". Operands that resolve
                // to neither are a hard error, never a silent skip: a skipped
                // begin call is how the no-argument solar() gap went unnoticed
                // (spec 024, research R1).
                auto [from, sf] = getVar(ins, 0);
                if (ins.operands.size() == 4) {
                    // ILLUMINATE3: illuminate from axis angle #!Label
                    auto [axis, sa] = getVar(ins, 1);
                    auto [ang, st] = getVar(ins, 2);
                    if (!(from && axis && ang)) {
                        emitterMessage(
                            "llvmEmitter: in '%s', the operands of 'illuminate' do not resolve "
                            "(expected 'from axis angle label' with three resolvable values)\n",
                            std::string(func->getName()).c_str());
                        return false;
                    }
                    // (from,sf, axis,sa, angle,st, tags, n, numActive*, numPassive*)
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                        ptrTy, i32Ty, ptrTy, ptrTy},
                                                       false);
                    auto *fn = declareOp(mod, "op_illuminate3_begin", ty);
                    B.CreateCall(fn, {from, B.getInt32(sf),
                                      axis, B.getInt32(sa),
                                      ang, B.getInt32(st),
                                      tags, numVerts, numActivePtr, numPassivePtr});
                }
                else if (ins.operands.size() == 2 && from) {
                    // ILLUMINATE1: illuminate from #!Label
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_illuminate_begin", ty);
                    B.CreateCall(fn, {from, B.getInt32(sf), tags, numVerts,
                                      numActivePtr, numPassivePtr});
                }
                else {
                    emitterMessage(
                        "llvmEmitter: in '%s', the operands of 'illuminate' do not resolve "
                        "(expected 'from label' or 'from axis angle label')\n",
                        std::string(func->getName()).c_str());
                    return false;
                }
                ++conditionalDepth;
                continue;
            }
            if (op == "endilluminate") {
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy}, false);
                auto *fn = declareOp(mod, "op_illuminate_end", ty);
                B.CreateCall(fn, {tags, numVerts, numActivePtr, numPassivePtr});
                --conditionalDepth;
                continue;
            }

            // ================================================================
            // Layer D2: solar / endsolar (directional light shaders)
            // solar Nf thetaf #!LabelExit
            // ================================================================
            if (op == "solar") {
                // The two forms: "solar #!Label" (solar() with no arguments)
                // and "solar Nf thetaf #!Label". Anything else is a hard error.
                if (ins.operands.size() == 1) {
                    // solar(): the label is the only operand
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_solar0_begin", ty);
                    B.CreateCall(fn, {tags, numVerts, numActivePtr, numPassivePtr});
                }
                else {
                    // operand 0 = Nf (vector direction), 1 = thetaf (float), 2 = label (ignored)
                    auto [Nf, sf] = getVar(ins, 0);
                    auto [th, st] = getVar(ins, 1);
                    if (ins.operands.size() != 3 || !Nf || !th) {
                        emitterMessage(
                            "llvmEmitter: in '%s', the operands of 'solar' do not resolve "
                            "(expected 'label' or 'direction angle label')\n",
                            std::string(func->getName()).c_str());
                        return false;
                    }
                    // (Nf, sf, thetaf, st, tags, n, numActive*, numPassive*)
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_solar_begin", ty);
                    B.CreateCall(fn, {Nf, B.getInt32(sf), th, B.getInt32(st),
                                      tags, numVerts, numActivePtr, numPassivePtr});
                }
                ++conditionalDepth;
                continue;
            }
            if (op == "endsolar") {
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy}, false);
                auto *fn = declareOp(mod, "op_solar_end", ty);
                B.CreateCall(fn, {tags, numVerts, numActivePtr, numPassivePtr});
                --conditionalDepth;
                continue;
            }

            // ================================================================
            // Layer E: illuminance loop
            // op_illuminance_begin/next manage the lights list.
            // LLVM structure:  begin → (body | exit)
            //                  latch → begin|next → (body | exit)
            // ================================================================
            if (op == "illuminance") {
                // Operands, by the compiler's CIlluminationLoop::getCode:
                //   illuminance(P)              [P, bodyLabel, exitLabel]                  (3)
                //   illuminance(cat, P)         [P, bodyLabel, exitLabel, cat]             (4)
                //   illuminance(P, N, angle)    [P, N, angle, bodyLabel, exitLabel]        (5)
                //   illuminance(cat, P, N, a)   [P, N, angle, bodyLabel, exitLabel, cat]   (6)
                // The operand count tells the forms apart. A form with no N and angle
                // runs every light with no cone: N = (0,0,1) and angle = PI, as the
                // interpreter's ILLUMINATION1EXPR_PRE does (GitHub #126). The 4- and 6-operand
                // forms carry the category string, which op_illuminance_begin_v3 takes (GitHub #200);
                // the 3- and 5-operand forms keep op_illuminance_begin_v2, so their bytes do not move.
                // Any other operand count is refused before an operand is read, as is an operand that does not
                // resolve (below): the body is never emitted unmasked (spec 059, FR-014; GitHub #237 is the general case).
                if (ins.operands.size() < 3 || ins.operands.size() > 6) {
                    emitterMessage(
                            "llvmEmitter: in '%s', the operands of 'illuminance' do not resolve "
                            "(expected 3 to 6 operands, got %zu)\n",
                            std::string(func->getName()).c_str(), ins.operands.size());
                    return false;
                }
                const bool shortForm = ins.operands.size() == 3 || ins.operands.size() == 4;
                llvm::Value *P, *N, *ang;
                int sp, sn, sa;
                std::string exitLabel;
                if (shortForm) {
                    std::tie(P, sp) = getVar(ins, 0);
                    // Stack slots in the entry block: the instruction may sit inside a loop.
                    llvm::IRBuilder<> eb(&func->getEntryBlock(), func->getEntryBlock().begin());
                    auto *nSlot = eb.CreateAlloca(f32Ty, eb.getInt32(3), "illum_N");
                    auto *aSlot = eb.CreateAlloca(f32Ty, nullptr, "illum_angle");
                    B.CreateStore(llvm::ConstantFP::get(f32Ty, 0.0), nSlot);
                    B.CreateStore(llvm::ConstantFP::get(f32Ty, 0.0), B.CreateConstGEP1_32(f32Ty, nSlot, 1));
                    B.CreateStore(llvm::ConstantFP::get(f32Ty, 1.0), B.CreateConstGEP1_32(f32Ty, nSlot, 2));
                    B.CreateStore(llvm::ConstantFP::get(f32Ty, 3.14159265358979323846), aSlot);
                    N = nSlot;
                    sn = 0;
                    ang = aSlot;
                    sa = 0;
                    exitLabel = ins.operands[2].token; // "#!LabelN"
                }
                else {
                    std::tie(P, sp) = getVar(ins, 0);
                    std::tie(N, sn) = getVar(ins, 1);
                    std::tie(ang, sa) = getVar(ins, 2);
                    // operand 3 = body label (unused: body starts right after branch)
                    // operand 4 = exitLabel (the block that starts the endilluminance)
                    if (ins.operands.size() >= 5)
                        exitLabel = ins.operands[4].token; // "#!LabelN"
                }
                // operands[3] (short form) or operands[5] (long form) is the category
                const bool hasCategory = ins.operands.size() == 4 || ins.operands.size() == 6;
                llvm::Value *categoryPtr = nullptr;
                if (hasCategory) {
                    categoryPtr = getVar(ins, shortForm ? 3 : 5).first;
                    if (!categoryPtr) {
                        emitterMessage(
                            "llvmEmitter: in '%s', the category operand of 'illuminance' does not resolve ('%s')\n",
                            std::string(func->getName()).c_str(),
                            ins.operands[shortForm ? 3 : 5].token.c_str());
                        return false;
                    }
                }

                // Function type: (ptr,i32, ptr,i32, ptr,i32, ptr, i32, ptr*, ptr*) → i32
                auto *beginTy = llvm::FunctionType::get(i32Ty,
                                                        {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                         ptrTy, i32Ty, ptrTy, ptrTy, i32Ty},
                                                        false);
                auto *beginTy3 = llvm::FunctionType::get(i32Ty,
                                                         {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                          ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty},
                                                         false);
                auto *beginFn = hasCategory ? declareOp(mod, "op_illuminance_begin_v3", beginTy3)
                                            : declareOp(mod, "op_illuminance_begin_v2", beginTy);

                llvm::BasicBlock *bodyBB = nullptr;
                llvm::BasicBlock *latchBB = nullptr;
                llvm::BasicBlock *exitBB = nullptr;

                if (!P || !N || !ang || exitLabel.empty()) {
                    // Malformed: name what did not resolve, as 'illuminate' and 'solar' do.
                    const char *what = !P ? "P" : (!N ? "N" : (!ang ? "angle" : "exit label"));
                    const size_t at = !P ? 0 : (!N ? 1 : (!ang ? 2 : (shortForm ? 2 : 4)));
                    emitterMessage(
                            "llvmEmitter: in '%s', the operands of 'illuminance' do not resolve "
                            "(%s operand '%s' does not resolve)\n",
                            std::string(func->getName()).c_str(), what,
                            at < ins.operands.size() ? ins.operands[at].token.c_str() : "");
                    return false;
                }

                bodyBB = llvm::BasicBlock::Create(ctx, "illum_body", func);
                latchBB = llvm::BasicBlock::Create(ctx, "illum_latch", func);
                exitBB = llvm::BasicBlock::Create(ctx, "illum_exit", func);

                llvm::Value *has;
                if (hasCategory)
                    has = B.CreateCall(beginFn,
                                       {P, B.getInt32(sp),
                                        N, B.getInt32(sn),
                                        ang, B.getInt32(sa),
                                        tags, numVerts, numActivePtr, numPassivePtr, categoryPtr, callSiteArg(B, ins)});
                else
                    has = B.CreateCall(beginFn,
                                       {P, B.getInt32(sp),
                                        N, B.getInt32(sn),
                                        ang, B.getInt32(sa),
                                        tags, numVerts, numActivePtr, numPassivePtr, callSiteArg(B, ins)});
                auto *ok = B.CreateICmpNE(has, B.getInt32(0));
                B.CreateCondBr(ok, bodyBB, exitBB);

                // Switch to body BB — subsequent instructions emit there.
                B.SetInsertPoint(bodyBB);

                illumStack.push_back({exitLabel, bodyBB, latchBB, exitBB});
                levelStack.push_back(-1);
                ++conditionalDepth;
                continue;
            }
            // endilluminance: handled at the block boundary in the outer loop.
            // By the time this instruction is reached, we have already switched
            // the insert point to the exitBB and popped the scope.
            if (op == "endilluminance")
                continue;

            // ================================================================
            // Layer F: for / while loop
            // forbegin condLabel latchLabel exitLabel
            // ================================================================
            if (op == "forbegin" || op == "whilebegin") {
                // Operands: [condLabel, latchLabel, exitLabel]
                std::string latchLabel, exitLabel;
                if (ins.operands.size() >= 2)
                    latchLabel = ins.operands[1].token;
                if (ins.operands.size() >= 3)
                    exitLabel = ins.operands[2].token;
                if (!operandsOk(ins, 0, {{"latchLabel", !latchLabel.empty()}, {"exitLabel", !exitLabel.empty()}}))
                    return false;

                auto *condBB = llvm::BasicBlock::Create(ctx, "for_cond", func);
                auto *bodyBB = llvm::BasicBlock::Create(ctx, "for_body", func);
                auto *latchBB = llvm::BasicBlock::Create(ctx, "for_latch", func);
                auto *exitBB = llvm::BasicBlock::Create(ctx, "for_exit", func);

                auto *execCountPtr = B.CreateAlloca(i32Ty, nullptr, "forExecCount");
                B.CreateStore(B.getInt32(0), execCountPtr);

                llvm::Value *basePtr = nullptr;
                if (forOrdinal < forHasContinue.size() && forHasContinue[forOrdinal]) {
                    // the record is a stack array of the function (the entry block runs once, whatever the loop's nesting), filled once
                    // here, before the condition block that the loop comes back to
                    llvm::IRBuilder<> EB(&func->getEntryBlock(), func->getEntryBlock().begin());
                    basePtr = EB.CreateAlloca(i32Ty, numVerts, "forBase");
                    auto *begTy = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, ptrTy}, false);
                    B.CreateCall(declareOp(mod, "op_for_begin_b", begTy), {tags, numVerts, basePtr});
                }
                // Fall from current block into condition block.
                B.CreateBr(condBB);
                B.SetInsertPoint(condBB);

                ++forOrdinal;
                forStack.push_back({latchLabel, exitLabel,
                                    condBB, bodyBB, latchBB, exitBB,
                                    execCountPtr, basePtr});
                levelStack.push_back((int)forStack.size() - 1);
                continue;
            }

            // 'for condVar': condition check; may also appear as 'while'.
            if (op == "for" || op == "while") {
                // forStack should be non-empty (well-formed IR).
                if (forStack.empty())
                    continue;
                ForScope &fs = forStack.back();

                auto [cond, sc] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"cond", cond != nullptr || ins.operands.empty()}}))
                    return false;
                if (cond && fs.basePtr) {
                    auto *chkTy = llvm::FunctionType::get(voidTy,
                                                          {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy, ptrTy, ptrTy}, false);
                    B.CreateCall(declareOp(mod, "op_for_check_b", chkTy),
                                 {cond, B.getInt32(sc), fs.execCountPtr, tags, numVerts, numActivePtr, numPassivePtr, fs.basePtr});
                }
                else if (cond) {
                    // void op_for_check(cond, sc, execCountPtr, tags, n, numActive*, numPassive*)
                    auto *chkTy = llvm::FunctionType::get(voidTy,
                                                          {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                    auto *chkFn = declareOp(mod, "op_for_check", chkTy);
                    B.CreateCall(chkFn, {cond, B.getInt32(sc),
                                         fs.execCountPtr, tags, numVerts,
                                         numActivePtr, numPassivePtr});
                }
                // Branch: numActive > 0 → body, else → exit.
                auto *na = B.CreateLoad(i32Ty, numActivePtr);
                auto *ok = B.CreateICmpNE(na, B.getInt32(0));
                B.CreateCondBr(ok, fs.bodyBB, fs.exitBB);
                B.SetInsertPoint(fs.bodyBB);
                continue;
            }

            // 'forend' / 'endfor': handled at the exitLabel block boundary.
            if (op == "forend" || op == "endfor" || op == "endwhile")
                continue;

            // GitHub #433: `break N` and `continue N`, N > 1. The N innermost levels must be armed loops; op_for_levels marks the lanes and the
            // records of the loops they leave and answers where the code goes: 0 on, 2 m - 1 to the latch of the loop m out, 2 m to its exit.
            if ((op == "break" || op == "continue") && levelsOfBreak(ins) > 1) {
                const int levels = levelsOfBreak(ins);
                bool ok = (size_t)levels <= levelStack.size();
                for (int k = 0; ok && k < levels; ++k) {
                    const int at = levelStack[levelStack.size() - 1 - (size_t)k];
                    ok = at >= 0 && forStack[(size_t)at].basePtr != nullptr;
                }
                if (!ok) {
                    emitterMessage("llvmEmitter: in '%s', '%s %d' reaches past a loop the .slo format cannot leave (an illuminance)\n",
                                   std::string(func->getName()).c_str(), op.c_str(), levels);
                    return false;
                }
                if (currentBlockHasTerminator(B))
                    continue;
                llvm::IRBuilder<> EB(&func->getEntryBlock(), func->getEntryBlock().begin());
                auto *arrTy = llvm::ArrayType::get(ptrTy, (uint64_t)levels);
                auto *basesArr = EB.CreateAlloca(arrTy, nullptr, "lvBases");
                auto *ecsArr = EB.CreateAlloca(arrTy, nullptr, "lvEcs");
                for (int k = 0; k < levels; ++k) {
                    const ForScope &lv = forStack[(size_t)levelStack[levelStack.size() - 1 - (size_t)k]];
                    B.CreateStore(lv.basePtr, B.CreateConstInBoundsGEP2_32(arrTy, basesArr, 0, (unsigned)k));
                    B.CreateStore(lv.execCountPtr, B.CreateConstInBoundsGEP2_32(arrTy, ecsArr, 0, (unsigned)k));
                }
                auto *lvTy = llvm::FunctionType::get(i32Ty, {i32Ty, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                auto *where = B.CreateCall(declareOp(mod, "op_for_levels", lvTy),
                                           {B.getInt32(op == "continue" ? 1 : 0), B.getInt32(levels), basesArr, ecsArr, tags, numVerts,
                                            numActivePtr, numPassivePtr});
                auto *afterBB = llvm::BasicBlock::Create(ctx, "lvl_after", func);
                auto *sw = B.CreateSwitch(where, afterBB, (unsigned)(2 * levels));
                for (int m = 1; m <= levels; ++m) {
                    const ForScope &lv = forStack[(size_t)levelStack[levelStack.size() - (size_t)m]];
                    sw->addCase(B.getInt32((uint32_t)(2 * m - 1)), lv.latchBB);
                    sw->addCase(B.getInt32((uint32_t)(2 * m)), lv.exitBB);
                }
                B.SetInsertPoint(afterBB);
                continue;
            }

            // 'break': mark all active vertices as loop-exited.
            if (op == "break") {
                if (!forStack.empty() && forStack.back().basePtr) {
                    // GitHub #438: answers 0 when a lane waits at an enclosing `if` to run the rest of the body, 1 when the loop runs on for a lane
                    // that took a continue (go to the latch), 2 when no lane runs on (go to the loop's end): nothing between is live
                    auto *brkTy = llvm::FunctionType::get(i32Ty,
                                                          {ptrTy, ptrTy, i32Ty, ptrTy, ptrTy, ptrTy}, false);
                    auto *where = B.CreateCall(declareOp(mod, "op_for_break_b", brkTy),
                                               {forStack.back().execCountPtr, tags, numVerts, numActivePtr, numPassivePtr, forStack.back().basePtr});
                    auto *afterBB = llvm::BasicBlock::Create(ctx, "brk_after", func);
                    auto *sw = B.CreateSwitch(where, afterBB, 2);
                    sw->addCase(B.getInt32(1), forStack.back().latchBB);
                    sw->addCase(B.getInt32(2), forStack.back().exitBB);
                    B.SetInsertPoint(afterBB);
                }
                else if (!forStack.empty()) {
                    auto *brkTy = llvm::FunctionType::get(voidTy,
                                                          {ptrTy, ptrTy, i32Ty, ptrTy, ptrTy}, false);
                    auto *brkFn = declareOp(mod, "op_for_break", brkTy);
                    B.CreateCall(brkFn, {forStack.back().execCountPtr,
                                         tags, numVerts, numActivePtr, numPassivePtr});
                }
                continue;
            }

            // 'continue' (GitHub #437): switch the running lanes off until the latch block, where op_for_latch wakes them before the
            // update expression. When every lane that runs in the loop has taken a continue, everything up to the latch is dead for every
            // lane, so branch there (as the interpreter jumps to the continue label); the code after it goes into a block of its own.
            if (op == "continue") {
                if (!forStack.empty() && forStack.back().basePtr && !currentBlockHasTerminator(B)) {
                    auto *contTy = llvm::FunctionType::get(i32Ty, {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy}, false);
                    auto *dead = B.CreateCall(declareOp(mod, "op_for_continue", contTy),
                                              {tags, numVerts, numActivePtr, numPassivePtr, forStack.back().basePtr});
                    auto *none = B.CreateICmpNE(dead, B.getInt32(0));
                    auto *afterBB = llvm::BasicBlock::Create(ctx, "cont_after", func);
                    B.CreateCondBr(none, forStack.back().latchBB, afterBB);
                    B.SetInsertPoint(afterBB);
                }
                continue;
            }

            // ================================================================
            // Binary arithmetic
            // ================================================================
            if (op == "addvv")
                emitBin(ins, "op_addvv", dst, dstStride, dstStrideVal);
            else if (op == "subvv")
                emitBin(ins, "op_subvv", dst, dstStride, dstStrideVal);
            else if (op == "mulvv")
                emitBin(ins, "op_mulvv", dst, dstStride, dstStrideVal);
            else if (op == "divvv")
                emitBin(ins, "op_divvv", dst, dstStride, dstStrideVal);
            else if (op == "addff")
                emitBin(ins, "op_addff", dst, dstStride, dstStrideVal);
            else if (op == "subff")
                emitBin(ins, "op_subff", dst, dstStride, dstStrideVal);
            else if (op == "mulff")
                emitBin(ins, "op_mulff", dst, dstStride, dstStrideVal);
            else if (op == "divff")
                emitBin(ins, "op_divff", dst, dstStride, dstStrideVal);
            else if (op == "addvf" || op == "addvf2")
                emitBin(ins, "op_addvf", dst, dstStride, dstStrideVal);
            else if (op == "subvf")
                emitBin(ins, "op_subvf", dst, dstStride, dstStrideVal);
            else if (op == "mulvf" || op == "mulvf2")
                emitBin(ins, "op_mulvf", dst, dstStride, dstStrideVal);
            else if (op == "divvf")
                emitBin(ins, "op_divvf", dst, dstStride, dstStrideVal);
            else if (op == "dot")
                emitBin(ins, "op_dot", dst, dstStride, dstStrideVal);
            else if (op == "cross")
                emitBin(ins, "op_cross", dst, dstStride, dstStrideVal);
            else if (op == "pow")
                emitBin(ins, "op_pow", dst, dstStride, dstStrideVal);
            else if (op == "mod")
                emitBin(ins, "op_mod", dst, dstStride, dstStrideVal);
            else if (op == "atan2")
                emitBin(ins, "op_atan2", dst, dstStride, dstStrideVal);
            else if (op == "flt")
                emitBin(ins, "op_flt", dst, dstStride, dstStrideVal);
            else if (op == "fle")
                emitBin(ins, "op_fle", dst, dstStride, dstStrideVal);
            else if (op == "fgt")
                emitBin(ins, "op_fgt", dst, dstStride, dstStrideVal);
            else if (op == "fge")
                emitBin(ins, "op_fge", dst, dstStride, dstStrideVal);
            else if (op == "feq")
                emitBin(ins, "op_feq", dst, dstStride, dstStrideVal);
            else if (op == "fne")
                emitBin(ins, "op_fne", dst, dstStride, dstStrideVal);
            // "fegt" (float >=) has no dedicated op_* — the interpreter's
            // >= and op_fge share the same comparison, so delegate there.
            else if (op == "fegt")
                emitBin(ins, "op_fge", dst, dstStride, dstStrideVal);

            // ================================================================
            // Vector comparison / logic
            // ================================================================
            else if (op == "veql")
                emitBin(ins, "op_veql", dst, dstStride, dstStrideVal);
            else if (op == "vneql")
                emitBin(ins, "op_vneql", dst, dstStride, dstStrideVal);
            // Spec 044: matrix equality (the whole-struct == of a matrix member; != is its negation)
            else if (op == "meql")
                emitBin(ins, "op_meql", dst, dstStride, dstStrideVal);
            else if (op == "velt")
                emitBin(ins, "op_velt", dst, dstStride, dstStrideVal);
            else if (op == "vlt")
                emitBin(ins, "op_vlt", dst, dstStride, dstStrideVal);
            else if (op == "vegt")
                emitBin(ins, "op_vegt", dst, dstStride, dstStrideVal);
            else if (op == "vgt")
                emitBin(ins, "op_vgt", dst, dstStride, dstStrideVal);

            // ================================================================
            // Matrix arithmetic
            // ================================================================
            else if (op == "mulmm")
                emitBin(ins, "op_mulmm", dst, dstStride, dstStrideVal);
            else if (op == "addmm")
                emitBin(ins, "op_addmm", dst, dstStride, dstStrideVal);
            else if (op == "submm")
                emitBin(ins, "op_submm", dst, dstStride, dstStrideVal);
            else if (op == "divmm")
                emitBin(ins, "op_divmm", dst, dstStride, dstStrideVal);

            // rotate()/scale()/translate() matrix-builder overloads
            // (spec 017-jit-builtin-function-coverage, US4): only
            // Translatem "m=mp"/Rotatem "m=mfv"/Scalem "m=mp" -- NOT
            // Rotatep "p=pfpp" (point-about-axis rotation, a separate,
            // unscoped overload).
            else if (op == "translate")
                emitBin(ins, "op_translate", dst, dstStride, dstStrideVal);
            else if (op == "scale")
                emitBin(ins, "op_scale", dst, dstStride, dstStrideVal);
            // rotate(m, angle, axis) and rotate(Q, angle, P1, P2) share the mnemonic: the operand count picks the
            // overload (GitHub #229)
            else if (op == "rotate" && ins.operands.size() == 4) {
                auto [q, sq] = getVar(ins, 0);
                auto [angle, sa] = getVar(ins, 1);
                auto [p1, s1] = getVar(ins, 2);
                auto [p2, s2] = getVar(ins, 3);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"q", q != nullptr}, {"angle", angle != nullptr}, {"p1", p1 != nullptr}, {"p2", p2 != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_rotatep", quatOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {sq, sa, s1, s2});
                B.CreateCall(fn, {dst, dstStride, q, B.getInt32(sq), angle, B.getInt32(sa),
                                  p1, B.getInt32(s1), p2, B.getInt32(s2), n, tg});
            }
            else if (op == "rotate") {
                auto [m, sm] = getVar(ins, 0);
                auto [angle, sa] = getVar(ins, 1);
                auto [axis, sax] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"m", m != nullptr}, {"angle", angle != nullptr}, {"axis", axis != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_rotate", ternOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {sm, sa, sax});
                B.CreateCall(fn, {dst, dstStride, m, B.getInt32(sm),
                                  angle, B.getInt32(sa), axis, B.getInt32(sax), n, tg});
            }

            // ================================================================
            // Unary arithmetic / math
            // ================================================================
            else if (op == "movevv")
                emitUn(ins, "op_movevv", dst, dstStride, dstStrideVal);
            else if (op == "moveff")
                emitUn(ins, "op_moveff", dst, dstStride, dstStrideVal);
            else if (op == "movess")
                emitUn(ins, "op_movess", dst, dstStride, dstStrideVal);
            else if (op == "not")
                emitUn(ins, "op_not", dst, dstStride, dstStrideVal);
            else if (op == "negm")
                emitUn(ins, "op_negm", dst, dstStride, dstStrideVal);
            else if (op == "movemm")
                emitUn(ins, "op_movemm", dst, dstStride, dstStrideVal);
            else if (op == "mfromv")
                emitUn(ins, "op_mfromv", dst, dstStride, dstStrideVal);
            else if (op == "negv")
                emitUn(ins, "op_negv", dst, dstStride, dstStrideVal);
            else if (op == "negf")
                emitUn(ins, "op_negf", dst, dstStride, dstStrideVal);
            else if (op == "normalize")
                emitUn(ins, "op_normalize", dst, dstStride, dstStrideVal);
            else if (op == "length")
                emitUn(ins, "op_length", dst, dstStride, dstStrideVal);
            else if (op == "sqrt")
                emitUn(ins, "op_sqrt", dst, dstStride, dstStrideVal);
            else if (op == "inversesqrt")
                emitUn(ins, "op_inversesqrt", dst, dstStride, dstStrideVal);
            else if (op == "abs")
                emitUn(ins, "op_abs", dst, dstStride, dstStrideVal);
            else if (op == "sign")
                emitUn(ins, "op_sign", dst, dstStride, dstStrideVal);
            else if (op == "floor")
                emitUn(ins, "op_floor", dst, dstStride, dstStrideVal);
            else if (op == "ceil")
                emitUn(ins, "op_ceil", dst, dstStride, dstStrideVal);
            else if (op == "exp")
                emitUn(ins, "op_exp", dst, dstStride, dstStrideVal);
            // log(x) and log(x, base) share the mnemonic: the operand count picks the overload (GitHub #229)
            else if (op == "log") {
                if (ins.operands.size() == 2)
                    emitBin(ins, "op_log2", dst, dstStride, dstStrideVal);
                else
                    emitUn(ins, "op_log", dst, dstStride, dstStrideVal);
            }
            else if (op == "sin")
                emitUn(ins, "op_sin", dst, dstStride, dstStrideVal);
            else if (op == "cos")
                emitUn(ins, "op_cos", dst, dstStride, dstStrideVal);
            else if (op == "tan")
                emitUn(ins, "op_tan", dst, dstStride, dstStrideVal);
            else if (op == "asin")
                emitUn(ins, "op_asin", dst, dstStride, dstStrideVal);
            else if (op == "acos")
                emitUn(ins, "op_acos", dst, dstStride, dstStrideVal);
            // atan(y) and atan(y, x) share the mnemonic: the operand count picks the overload (GitHub #229)
            else if (op == "atan") {
                if (ins.operands.size() == 2)
                    emitBin(ins, "op_atan2", dst, dstStride, dstStrideVal);
                else
                    emitUn(ins, "op_atan", dst, dstStride, dstStrideVal);
            }
            else if (op == "xcomp")
                emitUn(ins, "op_xcomp", dst, dstStride, dstStrideVal);
            else if (op == "ycomp")
                emitUn(ins, "op_ycomp", dst, dstStride, dstStrideVal);
            else if (op == "zcomp")
                emitUn(ins, "op_zcomp", dst, dstStride, dstStrideVal);

            // ================================================================
            // Ternary (clamp, mix)
            // ================================================================
            else if (op == "clampf")
                emitTern(ins, "op_clampf", dst, dstStride, dstStrideVal);
            else if (op == "clampv")
                emitTern(ins, "op_clampv", dst, dstStride, dstStrideVal);
            // Generic clamp: dispatch by proto (f=fff → clampf, else → clampv)
            else if (op == "clamp") {
                bool isFloat = !ins.proto.empty() && ins.proto[0] == 'f';
                emitTern(ins, isFloat ? "op_clampf" : "op_clampv", dst, dstStride, dstStrideVal);
            }
            else if (op == "mixf")
                emitTern(ins, "op_mixf", dst, dstStride, dstStrideVal);
            else if (op == "mixv")
                emitTern(ins, "op_mixv", dst, dstStride, dstStrideVal);
            // Generic mix: dispatch by proto (f=fff → mixf, else → mixv)
            else if (op == "mix") {
                bool isFloat = !ins.proto.empty() && ins.proto[0] == 'f';
                emitTern(ins, isFloat ? "op_mixf" : "op_mixv", dst, dstStride, dstStrideVal);
            }

            // ================================================================
            // Data movement — vufloat / vuvector (uniform broadcast)
            // Source stride is always 0 (uniform), regardless of declared stride.
            // ================================================================
            else if (op == "vuvector") {
                auto [a, sa] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_movevv", unOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {0});
                B.CreateCall(fn, {dst, dstStride, a, B.getInt32(0), n, tg});
            }
            else if (op == "vufloat") {
                auto [a, sa] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_moveff", unOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {0});
                B.CreateCall(fn, {dst, dstStride, a, B.getInt32(0), n, tg});
            }
            else if (op == "vumatrix") {
                auto [a, sa] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_movemm", unOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {0});
                B.CreateCall(fn, {dst, dstStride, a, B.getInt32(0), n, tg});
            }
            else if (op == "vustring") {
                auto [a, sa] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_movess", unOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {0});
                B.CreateCall(fn, {dst, dstStride, a, B.getInt32(0), n, tg});
            }

            // ================================================================
            // mfromf: 1 operand → op_mfromf (uniform broadcast);
            // 16 operands → op_mfromf16 (explicit element list)
            // ================================================================
            else if (op == "mfromf") {
                if (ins.operands.size() >= 16) {
                    llvm::Value *eArr = B.CreateAlloca(
                        llvm::ArrayType::get(ptrTy, 16), nullptr, "mfromf16_e");
                    llvm::Value *seArr = B.CreateAlloca(
                        llvm::ArrayType::get(i32Ty, 16), nullptr, "mfromf16_se");
                    bool ok = true;
                    bool uniform = (dstStrideVal == 0);
                    for (int i = 0; i < 16; ++i) {
                        auto [ei, sei] = getVar(ins, i);
                        if (!ei) {
                            ok = false;
                            break;
                        }
                        uniform = uniform && (sei == 0);
                        llvm::Value *ePtr = B.CreateGEP(
                            llvm::ArrayType::get(ptrTy, 16), eArr,
                            {B.getInt32(0), B.getInt32(i)});
                        B.CreateStore(ei, ePtr);
                        llvm::Value *sePtr = B.CreateGEP(
                            llvm::ArrayType::get(i32Ty, 16), seArr,
                            {B.getInt32(0), B.getInt32(i)});
                        B.CreateStore(B.getInt32(sei), sePtr);
                    }
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"ok", ok}}))
                        return false;
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_mfromf16", ty);
                    llvm::Value *n16 = uniform ? B.getInt32(1) : numVerts;
                    llvm::Value *tg16 = uniform ? llvm::ConstantPointerNull::get(ptrTy) : tags;
                    B.CreateCall(fn, {dst, dstStride, eArr, seArr, n16, tg16});
                }
                else {
                    emitUn(ins, "op_mfromf", dst, dstStride, dstStrideVal);
                }
            }

            // ================================================================
            // Vector construction
            // vfromf: 1 operand → broadcast; 3 operands → construct from floats
            // ================================================================
            else if (op == "vfromf") {
                if (ins.operands.size() >= 3) {
                    // 3-operand form: construct (f0, f1, f2)
                    auto [f0, s0] = getVar(ins, 0);
                    auto [f1, s1] = getVar(ins, 1);
                    auto [f2, s2] = getVar(ins, 2);
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"f0", f0 != nullptr}, {"f1", f1 != nullptr}, {"f2", f2 != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, "op_vfromfff", ternOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {s0, s1, s2});
                    B.CreateCall(fn, {dst, dstStride,
                                      f0, B.getInt32(s0), f1, B.getInt32(s1),
                                      f2, B.getInt32(s2), n, tg});
                }
                else {
                    // 1-operand form: broadcast single float
                    emitUn(ins, "op_vfromf", dst, dstStride, dstStrideVal);
                }
            }
            else if (op == "vfromvff") {
                auto [v, sv] = getVar(ins, 0);
                auto [f1, s1] = getVar(ins, 1);
                auto [f2, s2] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"v", v != nullptr}, {"f1", f1 != nullptr}, {"f2", f2 != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_vfromvff",
                                     llvm::FunctionType::get(voidTy,
                                                             {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false));
                auto [n, tg] = collapseArgs(dstStrideVal, {sv, s1, s2});
                B.CreateCall(fn, {dst, dstStride, v, B.getInt32(sv),
                                  f1, B.getInt32(s1), f2, B.getInt32(s2), n, tg});
            }
            else if (op == "vfromfff") {
                auto [f0, s0] = getVar(ins, 0);
                auto [f1, s1] = getVar(ins, 1);
                auto [f2, s2] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"f0", f0 != nullptr}, {"f1", f1 != nullptr}, {"f2", f2 != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "op_vfromfff", ternOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {s0, s1, s2});
                B.CreateCall(fn, {dst, dstStride,
                                  f0, B.getInt32(s0), f1, B.getInt32(s1),
                                  f2, B.getInt32(s2), n, tg});
            }

            // ================================================================
            // Component set/get
            // ================================================================
            else if (op == "setxcomp" || op == "setycomp" || op == "setzcomp") {
                auto [a, sa] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"a", a != nullptr}}))
                    return false;
                const char *fnName = (op == "setxcomp") ? "op_setxcomp" : (op == "setycomp") ? "op_setycomp"
                                                                                             : "op_setzcomp";
                auto *fn = declareOp(mod, fnName, unOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {sa});
                B.CreateCall(fn, {dst, dstStride, a, B.getInt32(sa), n, tg});
            }

            // comp()/MComp() (spec 017-jit-builtin-function-coverage, US1):
            // pure indexed read, same mnemonic "comp" for both the 2-operand
            // vector form (Comp, "f=vf") and the 3-operand matrix form
            // (MComp, "f=mff") -- branch on operand count like noise/snoise
            // branches on operand type.
            else if (op == "comp") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                if (ins.operands.size() >= 3) {
                    auto [m, sm] = getVar(ins, 0);
                    auto [r, sr] = getVar(ins, 1);
                    auto [c, sc] = getVar(ins, 2);
                    if (!operandsOk(ins, 0, {{"m", m != nullptr}, {"r", r != nullptr}, {"c", c != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, "op_mcomp", ternOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sm, sr, sc});
                    B.CreateCall(fn, {dst, dstStride, m, B.getInt32(sm),
                                      r, B.getInt32(sr), c, B.getInt32(sc), n, tg});
                }
                else {
                    auto [v, sv] = getVar(ins, 0);
                    auto [idx, si] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"v", v != nullptr}, {"idx", idx != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, "op_comp", binOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sv, si});
                    B.CreateCall(fn, {dst, dstStride, v, B.getInt32(sv),
                                      idx, B.getInt32(si), n, tg});
                }
            }

            // setcomp()/setmcomp() (spec 017-jit-builtin-function-coverage,
            // US4): runtime-indexed write, generalizing the fixed-index
            // setxcomp/setycomp/setzcomp shape above. Same mnemonic
            // "setcomp" for both the 2-operand vector form (SetComp,
            // "o=Vff") and the 3-operand matrix form (SetMComp,
            // "o=Mfff") -- branch on operand count like comp() above.
            // `dst` IS the vector/matrix being mutated (the IR's bytecode
            // text lists it as the instruction's destination even though
            // the RSL prototype's result type is 'o'/void, matching
            // setxcomp's own dst-as-mutated-vector convention) -- no
            // separate "v"/"m" operand to resolve.
            else if (op == "setcomp") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                if (ins.operands.size() >= 3) {
                    auto [r, sr] = getVar(ins, 0);
                    auto [c, sc] = getVar(ins, 1);
                    auto [val, sf] = getVar(ins, 2);
                    if (!operandsOk(ins, 0, {{"r", r != nullptr}, {"c", c != nullptr}, {"val", val != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, "op_setmcomp", ternOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sr, sc, sf});
                    B.CreateCall(fn, {dst, dstStride, r, B.getInt32(sr),
                                      c, B.getInt32(sc), val, B.getInt32(sf), n, tg});
                }
                else {
                    auto [idx, si] = getVar(ins, 0);
                    auto [val, sf] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"idx", idx != nullptr}, {"val", val != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, "op_setcomp", binOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {si, sf});
                    B.CreateCall(fn, {dst, dstStride, idx, B.getInt32(si),
                                      val, B.getInt32(sf), n, tg});
                }
            }

            // ================================================================
            // Geometry
            // ================================================================
            else if (op == "faceforward") {
                auto [nIn, sn] = getVar(ins, 0);
                auto [iIn, si] = getVar(ins, 1);
                auto [ngIn, sng] = (ins.operands.size() > 2)
                                       ? getVar(ins, 2)
                                       : std::make_pair((llvm::Value *)nullptr, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"nIn", nIn != nullptr}, {"iIn", iIn != nullptr},
                                         {"Ng", ngIn != nullptr || ins.operands.size() <= 2}}))
                    return false;
                if (!ngIn) {
                    VarDesc ngDesc;
                    if (resolveVar("Ng", ngDesc)) {
                        ngIn = loadVarPtr(ngDesc);
                        sng = ngDesc.stride;
                    }
                    else {
                        ngIn = nIn;
                        sng = sn;
                    }
                }
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_faceforward", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sn, si, sng});
                B.CreateCall(fn, {dst, dstStride,
                                  nIn, B.getInt32(sn),
                                  iIn, B.getInt32(si),
                                  ngIn, B.getInt32(sng),
                                  n, tg});
            }
            else if (op == "smoothstep") {
                auto [e0, s0] = getVar(ins, 0);
                auto [e1, s1] = getVar(ins, 1);
                auto [x, sx] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"e0", e0 != nullptr}, {"e1", e1 != nullptr}, {"x", x != nullptr}}))
                    return false;
                auto *fn = declareOp(mod, "rsl_smoothstep", ternOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {s0, s1, sx});
                B.CreateCall(fn, {dst, dstStride,
                                  e0, B.getInt32(s0), e1, B.getInt32(s1),
                                  x, B.getInt32(sx), n, tg});
            }

            // ================================================================
            // Space transforms (Layer G stub — op_pfrom, op_vtransform,
            // op_ntransform already in rslOps.h)
            // Quoted string operand is passed as a global char* constant.
            // ================================================================
            else if (op == "pfrom") {
                // Fixed-arity DEFOPCODE (not a DEFFUNC overload set — the
                // point "space" (...) literal constructor always has this
                // one shape): space_string src.
                if (!operandsOk(ins, 2, {}))
                    return false;
                const std::string &spaceToken = ins.operands[0].token;
                auto [src, ss] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                    return false;

                std::string spaceName = spaceToken;
                if (spaceName.size() >= 2 && spaceName.front() == '"')
                    spaceName = spaceName.substr(1, spaceName.size() - 2);
                llvm::Value *spacePtr = B.CreateGlobalString(spaceName, "space_str");

                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_pfrom", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                B.CreateCall(fn, {dst, dstStride, spacePtr, src, B.getInt32(ss), n, tg});
            }
            else if (op == "vtransform" || op == "ntransform" || op == "transform") {
                // GitHub #10: unlike pfrom, each of these three mnemonics is
                // a DEFFUNC with FOUR overloads (shaderFunctions.h):
                //   "p=Sp"  / "v=Sv"  / "n=Sn"   -- one space name
                //   "p=SSp" / "v=SSv" / "n=SSn"  -- two space names
                //   "p=mp"  / "v=mv"  / "n=mn"   -- one matrix, no space at all
                //   "p=Smp" / "v=Smv" / "n=Smn"  -- one space name + one matrix
                // The operand SHAPE differs per overload (a matrix operand is
                // not a compile-time string token like a space name is), so
                // ins.proto MUST be consulted before operands are read at
                // all -- reading operand 0 as a space-name string
                // unconditionally (the pre-fix behavior) embedded a matrix
                // variable's own identifier as a literal space name whenever
                // the "m"/"Sm" overloads were instantiated.
                auto stripQuotes = [](const std::string &tok) {
                    if (tok.size() >= 2 && tok.front() == '"')
                        return tok.substr(1, tok.size() - 2);
                    return tok;
                };
                // proto's RHS, minus the trailing result-type letter (the
                // "p"/"v"/"n" that names what's being transformed): "S",
                // "SS", "m", or "Sm".
                std::string shape;
                size_t eq = ins.proto.find('=');
                if (eq != std::string::npos && ins.proto.size() >= eq + 3)
                    shape = ins.proto.substr(eq + 1, ins.proto.size() - eq - 2);

                const char *kindSuffix = (op == "ntransform") ? "n" : (op == "vtransform") ? "v"
                                                                                           : "p";
                auto pickFn = [&](const char *base) -> std::string {
                    return std::string("op_") + kindSuffix + base;
                };

                if (shape == "S") {
                    if (!operandsOk(ins, 2, {}))
                        return false;
                    auto [src, ss] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                        return false;
                    llvm::Value *spacePtr = B.CreateGlobalString(stripQuotes(ins.operands[0].token), "space_str");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, pickFn("transform"), ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                    B.CreateCall(fn, {dst, dstStride, spacePtr, src, B.getInt32(ss), n, tg});
                }
                else if (shape == "m") {
                    // (float* dst, int sd, const float* m, int sm, const float* src, int ss, int n, const int* tags)
                    if (!operandsOk(ins, 2, {}))
                        return false;
                    auto [m, sm] = getVar(ins, 0);
                    auto [src, ss] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"m", m != nullptr}, {"src", src != nullptr}}))
                        return false;
                    auto *fn = declareOp(mod, pickFn("transform_m"), binOpTy);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sm, ss});
                    B.CreateCall(fn, {dst, dstStride, m, B.getInt32(sm), src, B.getInt32(ss), n, tg});
                }
                else if (shape == "SS") {
                    // (float* dst, int sd, const char* space1, const char* space2, const float* src, int ss, int n, const int* tags)
                    if (!operandsOk(ins, 3, {}))
                        return false;
                    auto [src, ss] = getVar(ins, 2);
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                        return false;
                    llvm::Value *space1Ptr = B.CreateGlobalString(stripQuotes(ins.operands[0].token), "space1_str");
                    llvm::Value *space2Ptr = B.CreateGlobalString(stripQuotes(ins.operands[1].token), "space2_str");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, pickFn("transform_ss"), ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                    B.CreateCall(fn, {dst, dstStride, space1Ptr, space2Ptr, src, B.getInt32(ss), n, tg});
                }
                else if (shape == "Sm") {
                    // (float* dst, int sd, const char* space, const float* m, int sm, const float* src, int ss, int n, const int* tags)
                    if (!operandsOk(ins, 3, {}))
                        return false;
                    auto [m, sm] = getVar(ins, 1);
                    auto [src, ss] = getVar(ins, 2);
                    if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"m", m != nullptr}, {"src", src != nullptr}}))
                        return false;
                    llvm::Value *spacePtr = B.CreateGlobalString(stripQuotes(ins.operands[0].token), "space_str");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, pickFn("transform_sm"), ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sm, ss});
                    B.CreateCall(fn, {dst, dstStride, spacePtr, m, B.getInt32(sm), src, B.getInt32(ss), n, tg});
                }
                // else: unrecognized proto shape -- defensively skip rather
                // than misdispatch to the wrong overload's op_* function.
            }

            // ================================================================
            // Color/matrix space constructors + ctransform — mirror of the
            // pfrom/vtransform/ntransform block above, but distinct math
            // families: op_cfrom/op_ctransform delegate to convertColorFrom/
            // convertColorTo, op_mfrom to mulmm(from, src) (spec
            // 011-jit-opcode-parity T023/T024 — see rslOps.cpp for the
            // wrapper bodies and shaderOpcodes.h/shaderFunctions.h for the
            // interpreter macros they mirror).
            // ================================================================
            else if (op == "ctransform" && ins.proto.size() >= 4 && ins.proto.compare(ins.proto.find('=') + 1, std::string::npos, "SSc") == 0) {
                // ctransform "c=SSc": operands are from_space to_space src (spec 026, D8). The branch below reads
                // operands[0] as the one space and operands[1] as the source, which is the "c=Sc" form.
                // (float* dst, int sd, const char* space1, const char* space2, const float* src, int ss, int n, const int* tags)
                if (!operandsOk(ins, 3, {}))
                    return false;
                auto [src, ss] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                    return false;
                auto unquote = [](const std::string &tok) {
                    if (tok.size() >= 2 && tok.front() == '"')
                        return tok.substr(1, tok.size() - 2);
                    return tok;
                };
                llvm::Value *space1Ptr = B.CreateGlobalString(unquote(ins.operands[0].token), "space1_str");
                llvm::Value *space2Ptr = B.CreateGlobalString(unquote(ins.operands[1].token), "space2_str");
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_ctransform_ss", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                B.CreateCall(fn, {dst, dstStride, space1Ptr, space2Ptr, src, B.getInt32(ss), n, tg});
            }
            else if (op == "cfrom" || op == "mfrom" || op == "ctransform") {
                // operands: space_string src
                if (!operandsOk(ins, 2, {}))
                    return false;
                const std::string &spaceToken = ins.operands[0].token;
                auto [src, ss] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                    return false;

                std::string spaceName = spaceToken;
                if (spaceName.size() >= 2 && spaceName.front() == '"')
                    spaceName = spaceName.substr(1, spaceName.size() - 2);

                llvm::Value *spacePtr = B.CreateGlobalString(spaceName, "space_str");

                // (float* dst, int sd, const char* space, const float* src, int ss, int n, const int* tags)
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                const char *fnName = (op == "cfrom")   ? "op_cfrom"
                                     : (op == "mfrom") ? "op_mfrom"
                                                       : "op_ctransform";
                auto *fn = declareOp(mod, fnName, ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                B.CreateCall(fn, {dst, dstStride, spacePtr, src, B.getInt32(ss), n, tg});
            }

            // ================================================================
            // Lighting (batch wrappers)
            // ================================================================
            else if (op == "ambient") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                // op_ambient_batch(result, n, tags)
                auto *ty = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_ambient_batch", ty);
                B.CreateCall(fn, {dst, numVerts, tags});
            }
            else if (op == "diffuse" && ins.operands.size() == 3) {
                // diffuse(P, N, angle) [P, N, angle] (GitHub #245): the form of "c=pnf". The one-operand form below is "c=n".
                // op_diffuse_cone_batch(result, P, sp, N, sn, angle, sa, n, tags): the strides let a uniform operand be read once
                auto [p, sp] = getVar(ins, 0);
                auto [nrm, sn] = getVar(ins, 1);
                auto [ang, sa] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"P", p != nullptr}, {"N", nrm != nullptr}, {"angle", ang != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_diffuse_cone_batch", ty);
                B.CreateCall(fn, {dst, p, B.getInt32(sp), nrm, B.getInt32(sn), ang, B.getInt32(sa), numVerts, tags});
            }
            else if (op == "diffuse" && ins.operands.size() != 1) {
                emitterMessage(
                        "llvmEmitter: in '%s', the operands of 'diffuse' do not resolve "
                        "(expected 1 or 3 operands, got %zu)\n",
                        std::string(func->getName()).c_str(), ins.operands.size());
                return false;
            }
            else if (op == "diffuse") {
                auto [nf, sn] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"nf", nf != nullptr}}))
                    return false;
                // op_diffuse_batch(result, sr, Nf, sn, n, tags)
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_diffuse_batch", ty);
                B.CreateCall(fn, {dst, dstStride, nf, B.getInt32(sn), numVerts, tags});
            }
            else if (op == "specular") {
                auto [nf, sn] = getVar(ins, 0);
                auto [v, sv] = getVar(ins, 1);
                auto [r, sr] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"nf", nf != nullptr}, {"v", v != nullptr}, {"r", r != nullptr}}))
                    return false;
                // op_specular_batch(result, Nf, sn, V, sv, roughness, sr, n, tags):
                // the strides let a varying roughness be read per point (GitHub #111)
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_specular_batch", ty);
                B.CreateCall(fn, {dst, nf, B.getInt32(sn), v, B.getInt32(sv), r, B.getInt32(sr), numVerts, tags});
            }
            else if (op == "phong") {
                // op_phong_batch_v2(result, Nf, sn, V, sv, size, ss, n, tags):
                // the strides let a varying size be read per point (GitHub #113)
                auto [nf, sn] = getVar(ins, 0);
                auto [v, sv] = getVar(ins, 1);
                auto [size, ssize] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"nf", nf != nullptr}, {"v", v != nullptr}, {"size", size != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_phong_batch_v2", ty);
                B.CreateCall(fn, {dst, nf, B.getInt32(sn), v, B.getInt32(sv), size, B.getInt32(ssize), numVerts, tags});
            }

            // ================================================================
            // Layer G — random / urandom (keyed draws via
            // libshader::activeContext()->drawRandom()). Variant selected by
            // dstDesc.stride exactly like the noise/snoise case below.
            // ================================================================
            else if (op == "random" || op == "urandom") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                bool dstIsVec = (dstDesc.stride == 3);
                const char *fnName = dstIsVec ? "op_random_v_v2" : "op_random_f_v2";
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, i32Ty, ptrTy, i32Ty}, false);
                auto *fn = declareOp(mod, fnName, ty);
                B.CreateCall(fn, {dst, dstStride, numVerts, tags, callSiteArg(B, ins)});
            }

            // ================================================================
            // Layer G — extra math / comparison opcodes
            // ================================================================
            else if (op == "max" || op == "maxf") {
                emitBin(ins, "op_maxf", dst, dstStride, dstStrideVal);
            }
            // min() (spec 017-jit-builtin-function-coverage, US4): float
            // 2-argument form only, matching max/maxf's own coverage level.
            else if (op == "min" || op == "minf") {
                emitBin(ins, "op_minf", dst, dstStride, dstStrideVal);
            }
            else if (op == "and" || op == "andf") {
                emitBin(ins, "op_andf", dst, dstStride, dstStrideVal);
            }
            else if (op == "or" || op == "orf") {
                emitBin(ins, "op_orf", dst, dstStride, dstStrideVal);
            }
            // Comparison aliases used by some shader compilers
            else if (op == "feql") {
                emitBin(ins, "op_feq", dst, dstStride, dstStrideVal);
            }
            else if (op == "felt") {
                emitBin(ins, "op_fle", dst, dstStride, dstStrideVal);
            }
            else if (op == "fneql") {
                emitBin(ins, "op_fne", dst, dstStride, dstStrideVal);
            }
            else if (op == "radians") {
                emitUn(ins, "op_radians", dst, dstStride, dstStrideVal);
            }
            else if (op == "degrees") {
                emitUn(ins, "op_degrees", dst, dstStride, dstStrideVal);
            }
            else if (op == "round") {
                emitUn(ins, "op_round", dst, dstStride, dstStrideVal);
            }
            else if (op == "determinant") {
                emitUn(ins, "op_determinant", dst, dstStride, dstStrideVal);
            }
            else if (op == "distance") {
                emitBin(ins, "op_distance", dst, dstStride, dstStrideVal);
            }
            else if (op == "filterstep") {
                emitBin(ins, "op_filterstep", dst, dstStride, dstStrideVal);
            }
            // step() (spec 017-jit-builtin-function-coverage, US4):
            // STEPEXP (scriptFunctions.h) is `*res = (*op2 < *op1 ? 0 : 1)`
            // -- i.e. `(x >= edge) ? 1 : 0` for the "f=ff" (edge, x)
            // argument order, which is EXACTLY op_filterstep's own formula
            // (rslOps.cpp) -- op_filterstep is itself a simplified,
            // non-antialiased JIT implementation of the interpreter's real
            // (derivative/filter-width-based) filterstep(), a pre-existing
            // simplification from an earlier spec, not something this task
            // changes. No comparison-sense flip is needed (verified by
            // reading both formulas directly, not assumed) -- step()
            // aliases directly to op_filterstep, same as match() aliased
            // to op_seql.
            else if (op == "step") {
                emitBin(ins, "op_filterstep", dst, dstStride, dstStrideVal);
            }

            // ================================================================
            // Layer G — reflect
            // ================================================================
            else if (op == "reflect") {
                auto [I, si] = getVar(ins, 0);
                auto [N, sn] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"I", I != nullptr}, {"N", N != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_reflect", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {si, sn});
                B.CreateCall(fn, {dst, dstStride,
                                  I, B.getInt32(si), N, B.getInt32(sn),
                                  n, tg});
            }

            // refract() (spec 017-jit-builtin-function-coverage, US4):
            // same shape as reflect, plus a 4th scalar eta operand.
            else if (op == "refract") {
                auto [I, si] = getVar(ins, 0);
                auto [N, sn] = getVar(ins, 1);
                auto [eta, se] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"I", I != nullptr}, {"N", N != nullptr}, {"eta", eta != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(
                    voidTy, {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_refract", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {si, sn, se});
                B.CreateCall(fn, {dst, dstStride,
                                  I, B.getInt32(si), N, B.getInt32(sn), eta, B.getInt32(se),
                                  n, tg});
            }

            // ptlined() (spec 017-jit-builtin-function-coverage, US3):
            // pure geometry, 3 point operands -> scalar dst, zero
            // CShadingContext state. A plain DEFFUNC, so collapseArgs is
            // appropriate (no numRealVertices discipline needed).
            else if (op == "ptlined") {
                if (!operandsOk(ins, 3, {{"dst", dst != nullptr}}))
                    return false;
                auto [pt, sPt] = getVar(ins, 0);
                auto [lineA, sA] = getVar(ins, 1);
                auto [lineB, sB] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"pt", pt != nullptr}, {"lineA", lineA != nullptr}, {"lineB", lineB != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, "op_ptlined", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sPt, sA, sB});
                B.CreateCall(fn, {dst, dstStride, pt, B.getInt32(sPt), lineA, B.getInt32(sA),
                                  lineB, B.getInt32(sB), n, tg});
            }

            // specularbrdf() (spec 017-jit-builtin-function-coverage,
            // US5): pure math, 4 operands (L, N, V, roughness) -> color.
            else if (op == "specularbrdf") {
                if (!operandsOk(ins, 4, {{"dst", dst != nullptr}}))
                    return false;
                auto [L, sL] = getVar(ins, 0);
                auto [N, sN] = getVar(ins, 1);
                auto [V, sV] = getVar(ins, 2);
                auto [R, sR] = getVar(ins, 3);
                if (!operandsOk(ins, 0, {{"L", L != nullptr}, {"N", N != nullptr}, {"V", V != nullptr}, {"R", R != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, "op_specularbrdf", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sL, sN, sV, sR});
                B.CreateCall(fn, {dst, dstStride, L, B.getInt32(sL), N, B.getInt32(sN),
                                  V, B.getInt32(sV), R, B.getInt32(sR), n, tg});
            }

            // ================================================================
            // Layer G — fresnel (outputs Kr, Kt and optionally R, T)
            // IR: fresnel I N eta Kr Kt [R T], a void ("o=") builtin: the first argument I is
            // the instruction's `result` (here an input, never written), the other five or six
            // are operands 0..5 (GitHub #157).
            // ================================================================
            else if (op == "fresnel") {
                auto *I = dst;
                int si = dstStrideVal;
                auto [N, sn] = getVar(ins, 0);
                auto [eta, se] = getVar(ins, 1);
                auto [Kr, skr] = getVar(ins, 2);
                auto [Kt, skt] = getVar(ins, 3);
                llvm::Value *R = nullptr;
                int sr = 0;
                llvm::Value *T = nullptr;
                int st = 0;
                if (ins.operands.size() > 4) {
                    auto [rv, rs] = getVar(ins, 4);
                    R = rv;
                    sr = rs;
                }
                if (ins.operands.size() > 5) {
                    auto [tv, ts] = getVar(ins, 5);
                    T = tv;
                    st = ts;
                }
                if (!operandsOk(ins, 4, {{"I", I != nullptr}, {"N", N != nullptr}, {"eta", eta != nullptr}, {"Kr", Kr != nullptr}, {"Kt", Kt != nullptr}}))
                    return false;
                // Null-out optional pointers when not present
                llvm::Value *nullPtr = llvm::ConstantPointerNull::get(
                    llvm::PointerType::getUnqual(mod.getContext()));
                if (!R) {
                    R = nullPtr;
                    sr = 0;
                }
                if (!T) {
                    T = nullPtr;
                    st = 0;
                }
                // (I,si, N,sn, eta,se, Kr,skr, Kt,skt, R,sr, T,st, n, tags)
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, i32Ty, ptrTy, i32Ty,
                                                    i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, "op_fresnel", ty);
                auto [n, tg] = collapseArgs(0, {si, sn, se, skr, skt, sr, st});
                B.CreateCall(fn, {I, B.getInt32(si),
                                  N, B.getInt32(sn),
                                  eta, B.getInt32(se),
                                  Kr, B.getInt32(skr),
                                  Kt, B.getInt32(skt),
                                  R, B.getInt32(sr),
                                  T, B.getInt32(st),
                                  n, tg});
            }

            // ================================================================
            // Layer G — noise: select variant by operand stride
            // noise(f→f): op_noise_ff, noise(p→f): op_noise_fp
            // noise(f→v): op_noise_vf, noise(p→v): op_noise_vp
            // ================================================================
            else if (op == "noise" || op == "snoise") {
                auto [x, sx] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"x", x != nullptr}}))
                    return false;
                bool dstIsVec = (dstDesc.stride == 3);
                bool srcIsVec = (sx == 3);
                const char *fnName = dstIsVec
                                         ? (srcIsVec ? "op_noise_vp" : "op_noise_vf")
                                         : (srcIsVec ? "op_noise_fp" : "op_noise_ff");
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, fnName, ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sx});
                B.CreateCall(fn, {dst, dstStride, x, B.getInt32(sx), n, tg});
            }

            // ================================================================
            // Layer G — cellnoise: single- and two-source variants
            // (f→f/p): op_cellnoise_ff/fp   (f→ff/pf): op_cellnoise_fff/fpf
            // (v→f/p): op_cellnoise_vf/vp   (v→ff/pf): op_cellnoise_vff/vpf
            // ================================================================
            else if (op == "cellnoise") {
                auto [x, sx] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"x", x != nullptr}}))
                    return false;
                bool dstIsVec = (dstDesc.stride == 3);
                bool srcIsVec = (sx == 3);
                if (ins.operands.size() >= 2) {
                    auto [y, sy] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"y", y != nullptr}}))
                        return false;
                    const char *fnName = dstIsVec
                                             ? (srcIsVec ? "op_cellnoise_vpf" : "op_cellnoise_vff")
                                             : (srcIsVec ? "op_cellnoise_fpf" : "op_cellnoise_fff");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, fnName, ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sx, sy});
                    B.CreateCall(fn, {dst, dstStride,
                                      x, B.getInt32(sx), y, B.getInt32(sy),
                                      n, tg});
                }
                else {
                    const char *fnName = dstIsVec
                                             ? (srcIsVec ? "op_cellnoise_vp" : "op_cellnoise_vf")
                                             : (srcIsVec ? "op_cellnoise_fp" : "op_cellnoise_ff");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, fnName, ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sx});
                    B.CreateCall(fn, {dst, dstStride, x, B.getInt32(sx), n, tg});
                }
            }

            // ================================================================
            // Layer G — pnoise (spec 017-jit-builtin-function-coverage,
            // US5): periodic noise, 4 argument shapes (1D/2D/3D/4D)
            // disambiguated by operand count + operand[0]'s stride
            // (point-shaped = 3D/4D, float-shaped = 1D/2D), crossed with
            // dst stride (float vs vector result) -- same technique as
            // "noise"/"snoise" above, extended to 4 shapes instead of 2.
            // ================================================================
            else if (op == "pnoise") {
                if (!operandsOk(ins, 1, {{"dst", dst != nullptr}}))
                    return false;
                bool dstIsVec = (dstDesc.stride == 3);
                auto [a0, sa0] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"a0", a0 != nullptr}}))
                    return false;
                bool arg0IsPoint = (sa0 == 3);

                if (ins.operands.size() == 2) {
                    auto [a1, sa1] = getVar(ins, 1);
                    if (!operandsOk(ins, 0, {{"a1", a1 != nullptr}}))
                        return false;
                    const char *fnName = arg0IsPoint
                                             ? (dstIsVec ? "op_pnoise_3d_v" : "op_pnoise_3d_f")
                                             : (dstIsVec ? "op_pnoise_1d_v" : "op_pnoise_1d_f");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy},
                                                       false);
                    auto *fn = declareOp(mod, fnName, ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sa0, sa1});
                    B.CreateCall(fn, {dst, dstStride, a0, B.getInt32(sa0), a1, B.getInt32(sa1), n, tg});
                }
                else if (ins.operands.size() == 4) {
                    auto [a1, sa1] = getVar(ins, 1);
                    auto [a2, sa2] = getVar(ins, 2);
                    auto [a3, sa3] = getVar(ins, 3);
                    if (!operandsOk(ins, 0, {{"a1", a1 != nullptr}, {"a2", a2 != nullptr}, {"a3", a3 != nullptr}}))
                        return false;
                    const char *fnName = arg0IsPoint
                                             ? (dstIsVec ? "op_pnoise_4d_v" : "op_pnoise_4d_f")
                                             : (dstIsVec ? "op_pnoise_2d_v" : "op_pnoise_2d_f");
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                        ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy},
                                                       false);
                    auto *fn = declareOp(mod, fnName, ty);
                    auto [n, tg] = collapseArgs(dstStrideVal, {sa0, sa1, sa2, sa3});
                    B.CreateCall(fn, {dst, dstStride, a0, B.getInt32(sa0), a1, B.getInt32(sa1),
                                      a2, B.getInt32(sa2), a3, B.getInt32(sa3), n, tg});
                }
            }

            // ================================================================
            // Layer G — string equality
            // seql / sneql: operands are char** (string locals), not float*.
            // ================================================================
            // match() (spec 017-jit-builtin-function-coverage, US4):
            // the interpreter's MATCHEXPR (scriptFunctions.h) is plain
            // strcmp equality today (documented FIXME: "Subpattern
            // matching is not implemented yet") -- functionally identical
            // to seql, so it aliases directly to op_seql rather than
            // getting its own op_* function. Do NOT implement real
            // regex/subpattern matching here (FR-017) -- mirror the
            // interpreter's current behavior exactly.
            else if (op == "seql" || op == "sneql" || op == "match") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                const std::string &tokA = ins.operands[0].token;
                const std::string &tokB = ins.operands[1].token;

                // Operands are char** locals. Track each operand's stride (0=uniform, 1=varying) so
                // op_seql/op_sneql can advance per-vertex instead of always reading slot 0 -- needed when an
                // operand is a varying string (e.g. the result of a usfroma extraction), not just a uniform.
                // A quoted token is a string literal, unescaped as the .rslo loader does (allocLiteral); any other
                // token that is not a variable is an unresolved operand (GitHub #283), never the text of its name.
                VarDesc descA, descB;
                llvm::Value *ptrA = nullptr, *ptrB = nullptr;
                int strideA = 0, strideB = 0;
                if (resolveVar(tokA, descA)) {
                    ptrA = loadVarPtr(descA);
                    strideA = descA.stride;
                }
                else if (ins.operands[0].isQuoted())
                    ptrA = allocLiteral(tokA).first;
                if (resolveVar(tokB, descB)) {
                    ptrB = loadVarPtr(descB);
                    strideB = descB.stride;
                }
                else if (ins.operands[1].isQuoted())
                    ptrB = allocLiteral(tokB).first;
                if (!operandsOk(ins, 0, {{"a", ptrA != nullptr}, {"b", ptrB != nullptr}}))
                    return false;

                const char *fnName = (op == "sneql") ? "op_sneql" : "op_seql"; // seql and match both alias op_seql
                // (float* dst, int sd, const char* const* a, int sa, const char* const* b, int sb, int n, const int* tags)
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, fnName, ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {strideA, strideB});
                B.CreateCall(fn, {dst, dstStride, ptrA, B.getInt32(strideA), ptrB, B.getInt32(strideB), n, tg});
            }

            // concat() (spec 017-jit-builtin-function-coverage, US4):
            // N-ary string concatenation, "s=ss*" -- dst is a SEPARATE
            // result variable (confirmed by dumping a throwaway probe's
            // compiled .rslo: `concat ("s=ssss") c a "-" b "!"`, unlike
            // setcomp's dst-is-the-mutated-operand shape), and every
            // operand is a string (variable or literal). Builds two
            // parallel runtime stack arrays (operand char** pointers,
            // strides) the same way "spline" builds its knot-pointer
            // array, but ALSO resolves each operand's stride via
            // resolveVar/loadVarPtr, or a quoted literal (GitHub #283),
            // mirroring "seql"/"sneql"/"match" above -- unlike spline,
            // which ignores stride entirely (uniform-only knots).
            else if (op == "concat") {
                if (!operandsOk(ins, 1, {{"dst", dst != nullptr}}))
                    return false;
                int numOperands = (int)ins.operands.size();
                auto *ptrArrTy = llvm::ArrayType::get(ptrTy, numOperands);
                auto *strideArrTy = llvm::ArrayType::get(i32Ty, numOperands);
                auto *ptrArr = B.CreateAlloca(ptrArrTy, nullptr, "concat_ops");
                auto *strideArr = B.CreateAlloca(strideArrTy, nullptr, "concat_strides");

                // Resolve every operand once; track strides locally so the
                // uniform-vs-varying check below (collapseArgs's own logic,
                // inlined since collapseArgs takes a fixed initializer_list
                // and these strides are only known at this runtime-array
                // build time) doesn't need a second resolveVar pass.
                bool allUniform = (dstStrideVal == 0);
                for (int k = 0; k < numOperands; ++k) {
                    const std::string &tok = ins.operands[k].token;
                    VarDesc desc;
                    llvm::Value *ptr = nullptr;
                    int stride = 0;
                    if (resolveVar(tok, desc)) {
                        ptr = loadVarPtr(desc);
                        stride = desc.stride;
                    }
                    else if (ins.operands[k].isQuoted())
                        ptr = allocLiteral(tok).first; // a literal, unescaped as the .rslo loader does
                    if (!operandsOk(ins, 0, {{"operand", ptr != nullptr}}))
                        return false;
                    allUniform = allUniform && (stride == 0);
                    auto *pGep = B.CreateGEP(ptrArrTy, ptrArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(ptr, pGep);
                    auto *sGep = B.CreateGEP(strideArrTy, strideArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(B.getInt32(stride), sGep);
                }

                // (dst, sd, operands**, strides*, numOperands, n, tags)
                auto *ty = llvm::FunctionType::get(
                    voidTy, {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_concat", ty);
                llvm::Value *n = allUniform ? B.getInt32(1) : numVerts;
                llvm::Value *tg = allUniform ? llvm::ConstantPointerNull::get(ptrTy) : tags;
                B.CreateCall(fn, {dst, dstStride, ptrArr, strideArr,
                                  B.getInt32(numOperands), n, tg});
            }

            // format() (spec 017-jit-builtin-function-coverage, US4):
            // "s=s.*" -- operand 0 is the format string, operands 1..N
            // are the trailing values to substitute. Confirmed via a
            // throwaway mixed-type probe's compiled .rslo (`format
            // ("s=sfvs") result "%f %v %s" f v_1 s_1`) that each trailing
            // operand is resolved with its OWN real RSL type (unlike the
            // interpreter's dual float*/char** resolution of the same
            // slot) -- so plain getVar() per operand already gives the
            // correctly-typed, correctly-strided pointer; jitFormat
            // reinterprets it based on the specifier character actually
            // encountered, mirroring what the interpreter's dual
            // resolution achieves.
            else if (op == "format") {
                if (!operandsOk(ins, 1, {{"dst", dst != nullptr}}))
                    return false;
                auto [fmt, sf] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"fmt", fmt != nullptr}}))
                    return false;
                int numOperands = (int)ins.operands.size() - 1;
                int arrLen = numOperands > 0 ? numOperands : 1;
                auto *ptrArrTy = llvm::ArrayType::get(ptrTy, arrLen);
                auto *strideArrTy = llvm::ArrayType::get(i32Ty, arrLen);
                auto *ptrArr = B.CreateAlloca(ptrArrTy, nullptr, "format_ops");
                auto *strideArr = B.CreateAlloca(strideArrTy, nullptr, "format_strides");

                bool allUniform = (dstStrideVal == 0) && (sf == 0);
                bool ok = true;
                for (int k = 0; k < numOperands; ++k) {
                    auto [p, s] = getVar(ins, k + 1);
                    if (!operandsOk(ins, 0, {{"operand", p != nullptr}}))
                        return false;
                    allUniform = allUniform && (s == 0);
                    auto *pGep = B.CreateGEP(ptrArrTy, ptrArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(p, pGep);
                    auto *sGep = B.CreateGEP(strideArrTy, strideArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(B.getInt32(s), sGep);
                }
                if (ok) {
                    // (dst, sd, fmt, sf, operands**, strides*, numOperands, n, tags)
                    auto *ty = llvm::FunctionType::get(
                        voidTy,
                        {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_format", ty);
                    llvm::Value *n = allUniform ? B.getInt32(1) : numVerts;
                    llvm::Value *tg = allUniform ? llvm::ConstantPointerNull::get(ptrTy) : tags;
                    B.CreateCall(fn, {dst, dstStride, fmt, B.getInt32(sf), ptrArr, strideArr,
                                      B.getInt32(numOperands), n, tg});
                }
            }

            // ================================================================
            // Layer G — derivatives (Du / Dv)
            // ================================================================
            else if (op == "Du" || op == "Dv") {
                auto [src, ss] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                    return false;
                bool isVec = (ss == 3);
                const char *fnName = (op == "Du")
                                         ? (isVec ? "op_Du_vv" : "op_Du_ff")
                                         : (isVec ? "op_Dv_vv" : "op_Dv_ff");
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, fnName, ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                B.CreateCall(fn, {dst, dstStride, src, B.getInt32(ss), n, tg});
            }

            // ================================================================
            // Layer G — geometric built-ins: area, calculatenormal, depth
            // ================================================================
            else if (op == "area") {
                auto [P, sp] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"P", P != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_area", ty);
                B.CreateCall(fn, {dst, dstStride, P, B.getInt32(sp), numVerts, tags});
            }
            else if (op == "calculatenormal") {
                auto [P, sp] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"P", P != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_calculatenormal", ty);
                B.CreateCall(fn, {dst, dstStride, P, B.getInt32(sp), numVerts, tags});
            }
            else if (op == "depth") {
                auto [P, sp] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"P", P != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_depth", ty);
                B.CreateCall(fn, {dst, dstStride, P, B.getInt32(sp), numVerts, tags});
            }

            // ================================================================
            // Layer G — texture / environment / shadow (spec 027, FR-022)
            // IR: texture name channel s t [params...]            "c=SFff", "f=SFff"
            //     texture name channel s0 t0 .. s3 t3 [params...]  "c=SFffffffff", "f=SFffffffff"
            //     environment name channel D [params...]           "c=SFv", "f=SFv"
            //     shadow name channel Ps [params...]               "c=SFp", "f=SFp"
            // The form comes from the instruction's PROTOTYPE (the destination's type, and for texture() the number
            // of coordinates), never from the operand count: the IR carries the channel operand in every form, and
            // the rest of the operands are the optional parameter list, marshalled as for trace()/occlusion()
            // (GitHub #55) and bound at run time by the interpreter's own CPLLookup::bind().
            // ================================================================
            else if (op == "texture" || op == "environment" || op == "shadow") {
                if (ins.operands.size() < 3 || !dst)
                    continue;
                const std::string &nameTok = ins.operands[0].token;
                llvm::Value *namePP = nullptr;
                VarDesc nameDesc;
                if (resolveVar(nameTok, nameDesc)) {
                    namePP = loadVarPtr(nameDesc);
                }
                else {
                    std::string str = nameTok;
                    if (str.size() >= 2 && str.front() == '"')
                        str = str.substr(1, str.size() - 2);
                    llvm::Value *sptr = B.CreateGlobalString(str, "texname");
                    llvm::Value *alloca = B.CreateAlloca(ptrTy, nullptr, "texname_pp");
                    B.CreateStore(sptr, alloca);
                    namePP = alloca;
                }
                const bool isColor = !ins.proto.empty() && ins.proto[0] == 'c';
                const size_t eq = ins.proto.find('=');
                const std::string rhs = (eq == std::string::npos) ? std::string() : ins.proto.substr(eq + 1);
                auto [chan, sChan] = getVar(ins, 1);
                if (!chan)
                    continue;

                if (op == "texture") {
                    // "SF" then the coordinates: a run of 'f' (the parameter list that follows starts with an 'S')
                    int numCoords = 0;
                    while (rhs.size() > (size_t)(2 + numCoords) && rhs[2 + numCoords] == 'f')
                        numCoords++;
                    if ((numCoords != 2 && numCoords != 8) || ins.operands.size() < (size_t)(2 + numCoords)) {
                        emitterMessage("llvmEmitter: in '%s', texture() with the prototype '%s' is not a two- or eight-coordinate form\n",
                                       std::string(func->getName()).c_str(), ins.proto.c_str());
                        return false;
                    }
                    ParamListArgs pl;
                    if (!emitParamList(ins, 2 + numCoords, pl))
                        return false;
                    if (numCoords == 2) {
                        auto [sPtr, ss] = getVar(ins, 2);
                        auto [tPtr, st] = getVar(ins, 3);
                        if (!sPtr || !tPtr)
                            continue;
                        auto *ty = llvm::FunctionType::get(voidTy,
                                                           {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy,
                                                            ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                           false);
                        auto *fn = declareOp(mod, isColor ? "op_texture_c_v3" : "op_texture_f_v3", ty);
                        B.CreateCall(fn, {dst, dstStride, namePP, chan, sPtr, B.getInt32(ss), tPtr, B.getInt32(st), numVerts, tags,
                                          pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs), callSiteArg(B, ins)});
                    }
                    else {
                        // The eight coordinates as two stack arrays: pointers and strides, s0 t0 s1 t1 s2 t2 s3 t3
                        auto *arrPtrTy = llvm::ArrayType::get(ptrTy, 8);
                        auto *arrI32Ty = llvm::ArrayType::get(i32Ty, 8);
                        llvm::Value *coordPtrs = B.CreateAlloca(arrPtrTy, nullptr, "tex8_coords");
                        llvm::Value *coordStrides = B.CreateAlloca(arrI32Ty, nullptr, "tex8_strides");
                        bool ok = true;
                        for (int k = 0; k < 8; k++) {
                            auto [cPtr, cStride] = getVar(ins, 2 + k);
                            if (!cPtr) {
                                ok = false;
                                break;
                            }
                            B.CreateStore(cPtr, B.CreateGEP(arrPtrTy, coordPtrs, {B.getInt32(0), B.getInt32(k)}));
                            B.CreateStore(B.getInt32(cStride), B.CreateGEP(arrI32Ty, coordStrides, {B.getInt32(0), B.getInt32(k)}));
                        }
                        if (!ok)
                            continue;
                        auto *ty = llvm::FunctionType::get(voidTy,
                                                           {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy,
                                                            ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                           false);
                        auto *fn = declareOp(mod, isColor ? "op_texture_full_c_v3" : "op_texture_full_f_v3", ty);
                        B.CreateCall(fn, {dst, dstStride, namePP, chan, coordPtrs, coordStrides, numVerts, tags,
                                          pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs), callSiteArg(B, ins)});
                    }
                }
                else if (op == "shadow" && rhs.size() >= 6 && rhs.compare(0, 2, "SF") == 0 && rhs.compare(2, 4, "pppp") == 0) {
                    // shadow() with four points (spec 060, FR-017): name channel P1 P2 P3 P4 [params...]. The form comes from the prototype, as texture()'s does: a run
                    // of 'p' after "SF" (the parameter list that follows starts with an 'S'). The four operands are two arrays, pointers and strides, as the
                    // eight-coordinate texture() takes its coordinates, and the entry is op_shadow4_{f,c}. Anything other than exactly four points fails the compile
                    size_t numPoints = 0;
                    while (rhs.size() > 2 + numPoints && rhs[2 + numPoints] == 'p')
                        numPoints++;
                    if (numPoints != 4 || ins.operands.size() < 2 + numPoints) {
                        emitterMessage("llvmEmitter: in '%s', 'shadow' with the prototype '%s' is not a one- or four-point form\n", std::string(func->getName()).c_str(),
                                       ins.proto.c_str());
                        return false;
                    }
                    auto *arrPtrTy = llvm::ArrayType::get(ptrTy, 4);
                    auto *arrI32Ty = llvm::ArrayType::get(i32Ty, 4);
                    llvm::Value *pointPtrs = B.CreateAlloca(arrPtrTy, nullptr, "shadow4_points");
                    llvm::Value *pointStrides = B.CreateAlloca(arrI32Ty, nullptr, "shadow4_strides");
                    for (int k = 0; k < 4; k++) {
                        VarDesc pointDesc;
                        const std::string &pointTok = ins.operands[2 + k].token;
                        if (!resolveVar(pointTok, pointDesc) || pointDesc.itemBytes != (int)(3 * sizeof(float))) {
                            emitterMessage("llvmEmitter: in '%s', 'shadow' with the prototype '%s': operand %d ('%s') is not a point variable\n",
                                           std::string(func->getName()).c_str(), ins.proto.c_str(), k + 1, pointTok.c_str());
                            return false;
                        }
                        B.CreateStore(loadVarPtr(pointDesc), B.CreateGEP(arrPtrTy, pointPtrs, {B.getInt32(0), B.getInt32(k)}));
                        B.CreateStore(B.getInt32(pointDesc.stride), B.CreateGEP(arrI32Ty, pointStrides, {B.getInt32(0), B.getInt32(k)}));
                    }
                    ParamListArgs pl;
                    if (!emitParamList(ins, 2 + numPoints, pl))
                        return false;
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy,
                                                        ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                       false);
                    auto *fn = declareOp(mod, isColor ? "op_shadow4_c" : "op_shadow4_f", ty);
                    B.CreateCall(fn, {dst, dstStride, namePP, chan, pointPtrs, pointStrides, numVerts, tags,
                                      pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs), callSiteArg(B, ins)});
                }
                else {
                    // environment(): name channel D; shadow(): name channel Ps (operand 2 in both)
                    // A shadow() whose prototype names two, three or more than four points is not a form that exists: fail the compile naming the call
                    if (op == "shadow" && rhs.size() > 3 && rhs.compare(0, 2, "SF") == 0 && rhs[2] == 'p' && rhs[3] == 'p') {
                        emitterMessage("llvmEmitter: in '%s', 'shadow' with the prototype '%s' is not a one- or four-point form\n", std::string(func->getName()).c_str(),
                                       ins.proto.c_str());
                        return false;
                    }
                    auto [D, sD] = getVar(ins, 2);
                    if (!D)
                        continue;
                    ParamListArgs pl;
                    if (!emitParamList(ins, 3, pl))
                        return false;
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy,
                                                        ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                       false);
                    const char *fnName = (op == "environment") ? (isColor ? "op_environment_c_v3" : "op_environment_f_v3")
                                                               : (isColor ? "op_shadow_c_v3" : "op_shadow_f_v3");
                    auto *fn = declareOp(mod, fnName, ty);
                    B.CreateCall(fn, {dst, dstStride, namePP, chan, D, B.getInt32(sD), numVerts, tags,
                                      pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs), callSiteArg(B, ins)});
                }
            }

            // ================================================================
            // visibility()/transmission()/trace() (spec 017-jit-builtin-function-
            // coverage, US1) -- the first JIT-emitted call to construct and
            // consume a real raytraced batch (research.md D2). du/dv/N/time are
            // resolved via the already-generic global-variable table (D2) --
            // no new plumbing. Deliberately NOT run through collapseArgs: these
            // are per-real-vertex stochastic operations (numRealVertices-bounded
            // inside op_visibility/etc. itself, D1), so passing the raw numVerts
            // (not a uniform-collapsed n) is required, matching ambient/diffuse/
            // specular's precedent rather than shadow's deterministic-lookup one.
            // ================================================================
            else if (op == "visibility" || op == "transmission" || op == "trace") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [P, sP] = getVar(ins, 0);
                auto [D, sD] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"P", P != nullptr}, {"D", D != nullptr}}))
                    return false;
                VarDesc duDesc, dvDesc, nDesc, timeDesc;
                if (!operandsOk(ins, 0, {{"du", resolveVar("du", duDesc)}, {"dv", resolveVar("dv", dvDesc)},
                                         {"N", resolveVar("N", nDesc)}, {"time", resolveVar("time", timeDesc)}}))
                    return false;
                llvm::Value *duPtr = loadVarPtr(duDesc);
                llvm::Value *dvPtr = loadVarPtr(dvDesc);
                llvm::Value *nPtr = loadVarPtr(nDesc);
                llvm::Value *timePtr = loadVarPtr(timeDesc);
                // The optional parameter list from operand 2 on (GitHub #55)
                ParamListArgs pl;
                if (!emitParamList(ins, 2, pl))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy,
                                                    ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                   false);
                const char *fnName;
                if (op == "visibility")
                    fnName = "op_visibility_v3";
                else if (op == "transmission")
                    fnName = "op_transmission_v3";
                else
                    fnName = (dstStrideVal == 3) ? "op_trace_c_v3" : "op_trace_f_v3";
                auto *fn = declareOp(mod, fnName, ty);
                B.CreateCall(fn, {dst, dstStride, P, B.getInt32(sP), D, B.getInt32(sD),
                                  duPtr, dvPtr, nPtr, timePtr, numVerts, tags,
                                  pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs),
                                  callSiteArg(B, ins)});
            }

            // occlusion()/indirectdiffuse() (spec 017-jit-builtin-function-
            // coverage, US1): point-cloud/irradiance-cache lookup, not a
            // ray batch -- same "no collapseArgs" reasoning as visibility/
            // transmission/trace though (D1's stochastic hemisphere sampling).
            else if (op == "occlusion" || op == "indirectdiffuse") {
                if (!operandsOk(ins, 3, {{"dst", dst != nullptr}}))
                    return false;
                auto [P, sP] = getVar(ins, 0);
                auto [N, sN] = getVar(ins, 1);
                auto [samples, sSamples] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"P", P != nullptr}, {"N", N != nullptr}, {"samples", samples != nullptr}}))
                    return false;
                VarDesc duDesc, dvDesc;
                if (!operandsOk(ins, 0, {{"du", resolveVar("du", duDesc)}, {"dv", resolveVar("dv", dvDesc)}}))
                    return false;
                llvm::Value *duPtr = loadVarPtr(duDesc);
                llvm::Value *dvPtr = loadVarPtr(dvDesc);
                // The optional parameter list from operand 3 on, channel
                // bindings included (GitHub #55)
                ParamListArgs pl;
                if (!emitParamList(ins, 3, pl))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy,
                                                    ptrTy, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty},
                                                   false);
                const char *fnName = (op == "occlusion") ? "op_occlusion_v3" : "op_indirectdiffuse_v3";
                auto *fn = declareOp(mod, fnName, ty);
                B.CreateCall(fn, {dst, dstStride, P, B.getInt32(sP), N, B.getInt32(sN),
                                  samples, B.getInt32(sSamples), duPtr, dvPtr, numVerts, tags,
                                  pl.names, pl.values, pl.steps, pl.isVarying, B.getInt32(pl.numPairs),
                                  callSiteArg(B, ins)});
            }

            // texture3d()/bake3d() (spec 017-jit-builtin-function-coverage,
            // US5): point-cloud read/write, same "no collapseArgs"
            // dispatch shape as occlusion/indirectdiffuse just above (only
            // the base positional arguments are supported -- see shading.h
            // for the full scoping rationale).
            else if (op == "texture3d") {
                if (!operandsOk(ins, 3, {{"dst", dst != nullptr}}))
                    return false;
                auto [name, sName] = getVar(ins, 0);
                auto [P, sP] = getVar(ins, 1);
                auto [N, sN] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"name", name != nullptr}, {"P", P != nullptr}, {"N", N != nullptr}}))
                    return false;
                VarDesc duDesc, dvDesc;
                if (!operandsOk(ins, 0, {{"du", resolveVar("du", duDesc)}, {"dv", resolveVar("dv", dvDesc)}}))
                    return false;
                llvm::Value *duPtr = loadVarPtr(duDesc);
                llvm::Value *dvPtr = loadVarPtr(dvDesc);
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, ptrTy, i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, "op_texture3d", ty);
                B.CreateCall(fn, {dst, dstStride, name, P, B.getInt32(sP), N, B.getInt32(sN),
                                  duPtr, dvPtr, numVerts, tags});
            }
            else if (op == "bake3d") {
                if (!operandsOk(ins, 4, {{"dst", dst != nullptr}}))
                    return false;
                auto [name, sName] = getVar(ins, 0);
                auto [channels, sChannels] = getVar(ins, 1);
                auto [P, sP] = getVar(ins, 2);
                auto [N, sN] = getVar(ins, 3);
                if (!operandsOk(ins, 0, {{"name", name != nullptr}, {"channels", channels != nullptr}, {"P", P != nullptr}, {"N", N != nullptr}}))
                    return false;
                VarDesc duDesc, dvDesc;
                if (!operandsOk(ins, 0, {{"du", resolveVar("du", duDesc)}, {"dv", resolveVar("dv", dvDesc)}}))
                    return false;
                llvm::Value *duPtr = loadVarPtr(duDesc);
                llvm::Value *dvPtr = loadVarPtr(dvDesc);
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, ptrTy, i32Ty,
                                                    ptrTy, ptrTy, i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, "op_bake3d", ty);
                B.CreateCall(fn, {dst, dstStride, name, channels, P, B.getInt32(sP), N, B.getInt32(sN),
                                  duPtr, dvPtr, numVerts, tags});
            }

            // surface()/displacement()/atmosphere()/incident()/opposite()/lightsource()/
            // attribute()/option()/rendererinfo() (spec 017-jit-builtin-
            // function-coverage, US5): named-parameter query against a bound
            // shader instance or scene-level table. All 4 result-type
            // overloads (float/vector/string/matrix) share the same "surface"
            // (etc.) mnemonic -- disambiguated via the prototype string's
            // LAST character ("f=SF"/"f=SV"/"f=SS"/"f=SM"), the same
            // ins.proto convention already used for "clamp"/"mix"'s
            // float-vs-vector dispatch above (there via proto[0], the return
            // type; here via proto.back(), the dest-operand type -- the
            // return itself is always 'f', the found/not-found indicator).
            else if (op == "surface" || op == "displacement" || op == "atmosphere" ||
                     op == "incident" || op == "opposite" || op == "lightsource" ||
                     op == "attribute" || op == "option" || op == "rendererinfo") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [namePtr, sNameUnused] = getVar(ins, 0);
                auto [destPtr, sDest] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"namePtr", namePtr != nullptr}, {"destPtr", destPtr != nullptr}}))
                    return false;
                const char resultChar = ins.proto.empty() ? 'F' : ins.proto.back();
                // A color, normal or point destination is a triple like a vector (the interpreter links
                // "f=SC", "f=SN" and "f=SP" to "f=SV"): a rendererinfo() with a vector argument resolves to the
                // "f=SC" overload and must not be read as a float
                const bool isTriple = (resultChar == 'V' || resultChar == 'C' || resultChar == 'N' || resultChar == 'P');
                const int resultKind = isTriple ? 3 : (resultChar == 'M') ? 16
                                                  : (resultChar == 'S')   ? -1
                                                                          : 1;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy, i32Ty},
                                                   false);
                const char *fnName;
                if (op == "surface")
                    fnName = "op_surface_param";
                else if (op == "displacement")
                    fnName = "op_displacement_param";
                else if (op == "atmosphere")
                    fnName = "op_atmosphere_param";
                else if (op == "incident")
                    fnName = "op_incident_param";
                else if (op == "lightsource")
                    fnName = "op_lightsource_param"; // GitHub #115: the light of the illuminance iteration, every type
                else if (op == "opposite")
                    fnName = "op_opposite_param";
                else if (op == "attribute")
                    fnName = "op_attribute_param";
                else if (op == "option")
                    fnName = "op_option_param";
                else
                    fnName = "op_rendererinfo_param";
                // GitHub #121: a scalar destination is bounded by its kind, in the runtime. An array destination (a variable whose
                // value is larger than one item of the kind) is passed its size in bytes to the _v2 entry, which only such a call
                // names, so the bytes of every other shader stay what they were.
                const int kindBytes = (resultKind == 3) ? 3 * (int)sizeof(float)
                                      : (resultKind == 16) ? 16 * (int)sizeof(float)
                                      : (resultKind == -1) ? (int)sizeof(char *)
                                                           : (int)sizeof(float);
                VarDesc destDesc{};
                const bool isArrayDest = op != "lightsource" && resolveVar(ins.operands[1].token, destDesc) &&
                                         destDesc.itemBytes > kindBytes;
                if (isArrayDest) {
                    auto *tyV2 = llvm::FunctionType::get(voidTy,
                                                         {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy, i32Ty, i32Ty},
                                                         false);
                    auto *fnV2 = declareOp(mod, std::string(fnName) + "_v2", tyV2);
                    B.CreateCall(fnV2, {dst, dstStride, namePtr, destPtr, B.getInt32(sDest),
                                        numVerts, tags, B.getInt32(resultKind), B.getInt32(destDesc.itemBytes)});
                }
                else {
                    auto *fn = declareOp(mod, fnName, ty);
                    B.CreateCall(fn, {dst, dstStride, namePtr, destPtr, B.getInt32(sDest),
                                      numVerts, tags, B.getInt32(resultKind)});
                }
            }

            // textureinfo() (spec 017-jit-builtin-function-coverage,
            // US5): the prototype string carries a trailing "!" (e.g.
            // "f=SSF!"), unlike surface()/etc.'s clean "f=SF" forms above
            // -- the result-type char is the last one once a trailing "!" is stripped.
            else if (op == "textureinfo") {
                if (!operandsOk(ins, 3, {{"dst", dst != nullptr}}))
                    return false;
                auto [namePtr, sNameUnused] = getVar(ins, 0);
                auto [queryPtr, sQueryUnused] = getVar(ins, 1);
                auto [destPtr, sDest] = getVar(ins, 2);
                if (!operandsOk(ins, 0, {{"namePtr", namePtr != nullptr}, {"queryPtr", queryPtr != nullptr}, {"destPtr", destPtr != nullptr}}))
                    return false;
                // The result-type letter is the last one of the prototype once the optional "!" is
                // stripped: the IR text carries "f=SSF" with no "!" (only the interpreter's DEFFUNC table
                // spells it "f=SSF!"), so taking the second-to-last character read the query's "S" and
                // made every textureinfo() a string result (spec 027, Phase 9: the garbage resolution
                // values of the .slo probe)
                char resultChar = 'F';
                {
                    std::string resultProto = ins.proto;
                    if (!resultProto.empty() && resultProto.back() == '!')
                        resultProto.pop_back();
                    if (!resultProto.empty())
                        resultChar = resultProto.back();
                }
                const int resultKind = (resultChar == 'V') ? 3 : (resultChar == 'M') ? 16
                                                             : (resultChar == 'S')   ? -1
                                                                                     : 1;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy, i32Ty},
                                                   false);
                auto *fn = declareOp(mod, "op_textureinfo", ty);
                B.CreateCall(fn, {dst, dstStride, namePtr, queryPtr, destPtr, B.getInt32(sDest),
                                  numVerts, tags, B.getInt32(resultKind)});
            }

            // Deriv() (spec 017-jit-builtin-function-coverage, US5): 2
            // overloads ("f=ff"/"v=vf") disambiguated by dst stride, same
            // as most other float-vs-vector dispatches above. A plain
            // DEFFUNC -- loops the full numVerts, no numRealVertices
            // replication needed.
            else if (op == "Deriv") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [num, sNum] = getVar(ins, 0);
                auto [denom, sDenom] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"num", num != nullptr}, {"denom", denom != nullptr}}))
                    return false;
                bool dstIsVec = (dstDesc.stride == 3);
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy},
                                                   false);
                auto *fn = declareOp(mod, dstIsVec ? "op_deriv_v" : "op_deriv_f", ty);
                B.CreateCall(fn, {dst, dstStride, num, B.getInt32(sNum), denom, B.getInt32(sDenom),
                                  numVerts, tags});
            }

            // The resizable array (spec 044, phase 10; R8, R17). Each opcode is one call of the op_ra* function of arrayOps.cpp, which calls what the interpreter's
            // opcode calls (FR-016). The first operand of the text is `ins.result` (the array a `rapush` or `racopy` writes, the destination of the others);
            // the array operands pass their step (0 for a uniform array, which is what makes the header's lanes the point count: arrayOps.h) and the length
            // operands, always a constant, pass as an int. An instruction whose operands are all uniform runs once (collapseArgs, as the interpreter's `code->uniform`).
            else if (isResizableArrayOpcode(op)) {
                static const char *const plain[] = {"rareset", "raresize", "rareserve", "ralength", "racapacity"};
                bool isPlain = false;
                for (const char *name : plain)
                    isPlain = isPlain || op == name;
                const std::string family = isPlain ? op : op.substr(0, op.size() - 1);
                // the operands after the first, by position of the text (the first is `ins.result`)
                const size_t nOperands = (op == "rareset" || op == "raresize" || op == "rareserve" || op == "ralength" || op == "racapacity" || family == "rapush" || family == "rapop" || family == "racopy") ? 1
                                         : (family == "raload" || family == "rastore" || family == "rafill" || family == "radrain" || family == "raresizedef") ? 2
                                                                                                                               : 4; // racmp
                if (!operandsOk(ins, nOperands, {{"first", dst != nullptr}}))
                    return false;
                std::vector<llvm::Type *> callTypes;
                std::vector<llvm::Value *> callArgs;
                auto addPtr = [&](llvm::Value *v) {
                    callArgs.push_back(v);
                    callTypes.push_back(ptrTy);
                };
                auto addInt = [&](llvm::Value *v) {
                    callArgs.push_back(v);
                    callTypes.push_back(i32Ty);
                };
                bool operandsResolved = true;
                // the variable or literal at position i, its step in `step`
                auto operandAt = [&](int i, int &step) -> llvm::Value * {
                    auto [v, st] = getVar(ins, i);
                    if (v == nullptr)
                        operandsResolved = false;
                    step = st;
                    return v;
                };
                // a constant length operand, as an int
                auto lengthAt = [&](int i) -> llvm::Value * {
                    int st = 0;
                    llvm::Value *p = operandAt(i, st);
                    return p != nullptr ? B.CreateFPToSI(B.CreateLoad(f32Ty, p), i32Ty) : B.getInt32(0);
                };
                int s0 = 0, s1 = 0;
                std::vector<int> strides;
                if (op == "rareset") {
                    llvm::Value *items = operandAt(0, s0);
                    addPtr(dst);
                    addPtr(items);
                    strides = {};
                }
                else if (op == "raresize" || op == "rareserve") {
                    llvm::Value *len = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(len);
                    // the floats of one item of the array's element type (its variable's: a resizable array's numItems is 1), -1 for a string array: the block's size
                    // and the clearing of the new elements depend on it (arrayOps.h)
                    addInt(B.getInt32(dstDesc.isString ? -1 : dstDesc.itemBytes / (int)sizeof(float)));
                    strides = {s0};
                }
                else if (family == "raresizedef") {
                    // arr len def: the default is uniform (the compiler writes it into a uniform hidden variable), so its step is not passed
                    llvm::Value *len = operandAt(0, s0);
                    llvm::Value *def = operandAt(1, s1);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(len);
                    addPtr(def);
                    strides = {s0};
                }
                else if (op == "ralength" || op == "racapacity") {
                    llvm::Value *arr = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(arr);
                    strides = {s0};
                }
                else if (family == "rapush") {
                    llvm::Value *src = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(src);
                    addInt(B.getInt32(s0));
                    strides = {s0};
                }
                else if (family == "rapop") {
                    llvm::Value *arr = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(arr);
                    addInt(B.getInt32(s0));
                    strides = {s0};
                }
                else if (family == "raload") {
                    llvm::Value *arr = operandAt(0, s0);
                    llvm::Value *idx = operandAt(1, s1);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(arr);
                    addPtr(idx);
                    addInt(B.getInt32(s1));
                    strides = {s0, s1};
                }
                else if (family == "rastore") {
                    llvm::Value *idx = operandAt(0, s0);
                    llvm::Value *src = operandAt(1, s1);
                    addPtr(dst);
                    addPtr(idx);
                    addInt(B.getInt32(s0));
                    addPtr(src);
                    addInt(B.getInt32(s1));
                    strides = {s0, s1};
                }
                else if (family == "racopy") {
                    llvm::Value *src = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(src);
                    strides = {s0};
                }
                else if (family == "rafill") {
                    llvm::Value *src = operandAt(0, s0);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(src);
                    addInt(B.getInt32(s0));
                    addInt(lengthAt(1));
                    strides = {s0};
                }
                else if (family == "radrain") {
                    llvm::Value *src = operandAt(1, s1);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addInt(lengthAt(0));
                    addPtr(src);
                    strides = {s1};
                }
                else { // racmp dest a b la lb
                    llvm::Value *a = operandAt(0, s0);
                    llvm::Value *b = operandAt(1, s1);
                    addPtr(dst);
                    addInt(B.getInt32(dstStrideVal));
                    addPtr(a);
                    addInt(B.getInt32(s0));
                    addInt(lengthAt(2));
                    addPtr(b);
                    addInt(B.getInt32(s1));
                    addInt(lengthAt(3));
                    strides = {s0, s1};
                }
                if (!operandsOk(ins, 0, {{"operand", operandsResolved}}))
                    return false;
                auto [n, tg] = collapseArgs(dstStrideVal, strides);
                addInt(n);
                addPtr(tg);
                auto *ty = llvm::FunctionType::get(voidTy, callTypes, false);
                auto *fn = declareOp(mod, ("op_" + op).c_str(), ty);
                B.CreateCall(fn, callArgs);
            }

            // Whole-array and checked-access opcodes of RSL 2.0 layer 1 (spec 044, phase 5). Each is one call of the function the interpreter's
            // opcode calls (arrayOps.cpp), with the operands' strides (0 for a uniform operand); the array length is the last operand, a constant.
            // The first operand of the text is `ins.result` (the array a `chkstore` or `acopy` writes, the destination of the others). An instruction
            // whose destination and operands are all uniform runs once (collapseArgs, as the interpreter's `code->uniform`).
            else if (op == "acmpf" || op == "acmpv" || op == "acmpm" || op == "acmps" || op == "acopyf" || op == "acopyv" || op == "acopym" || op == "acopys" ||
                     op == "chkindex" || op == "chkloadf" || op == "chkloadv" || op == "chkloadm" || op == "chkloads" ||
                     op == "chkstoref" || op == "chkstorev" || op == "chkstorem" || op == "chkstores") {
                const bool isCopy = op.compare(0, 5, "acopy") == 0;
                // the operands after the first, the length included: chkload arr idx len, chkstore idx src len, acopy src len, acmp a b len, chkindex i j n
                const size_t nOperands = isCopy ? 2 : 3;
                if (!operandsOk(ins, nOperands, {{"first", dst != nullptr}}))
                    return false;
                std::vector<llvm::Type *> callTypes;
                std::vector<llvm::Value *> callArgs;
                std::vector<int> strides;
                callArgs.push_back(dst);
                callTypes.push_back(ptrTy);
                callArgs.push_back(B.getInt32(dstStrideVal));
                callTypes.push_back(i32Ty);
                strides.push_back(dstStrideVal);
                for (size_t i = 0; i + 1 < nOperands; ++i) {
                    // a variable, or a literal (getVar: allocLiteral makes the pointer cell of a string literal too)
                    auto [v, st] = getVar(ins, (int)i);
                    if (!operandsOk(ins, 0, {{"operand", v != nullptr}}))
                        return false;
                    callArgs.push_back(v);
                    callTypes.push_back(ptrTy);
                    callArgs.push_back(B.getInt32(st));
                    callTypes.push_back(i32Ty);
                    strides.push_back(st);
                }
                // the length: the last operand, a constant
                auto [lenPtr, lenStride] = getVar(ins, (int)nOperands - 1);
                (void)lenStride;
                if (!operandsOk(ins, 0, {{"length", lenPtr != nullptr}}))
                    return false;
                callArgs.push_back(B.CreateFPToSI(B.CreateLoad(f32Ty, lenPtr), i32Ty));
                callTypes.push_back(i32Ty);
                strides.erase(strides.begin());
                auto [n, tg] = collapseArgs(dstStrideVal, strides);
                callArgs.push_back(n);
                callTypes.push_back(i32Ty);
                callArgs.push_back(tg);
                callTypes.push_back(ptrTy);
                auto *ty = llvm::FunctionType::get(voidTy, callTypes, false);
                auto *fn = declareOp(mod, ("op_" + op).c_str(), ty);
                B.CreateCall(fn, callArgs);
            }

            // shadername() (spec 017-jit-builtin-function-coverage, US5):
            // two overloads distinguished by ARITY (0 vs 1 operands), not
            // result type -- both always return a string. A plain DEFFUNC
            // (shaderFunctions.h), so no numRealVertices-replicate
            // discipline is needed -- loops the full numVerts like any
            // other already-handled simple opcode.
            else if (op == "shadername") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                if (ins.operands.empty()) {
                    auto *ty = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_shadername", ty);
                    B.CreateCall(fn, {dst, dstStride, numVerts, tags});
                }
                else {
                    auto [typePtr, sType] = getVar(ins, 0);
                    if (!operandsOk(ins, 0, {{"typePtr", typePtr != nullptr}}))
                        return false;
                    auto *ty = llvm::FunctionType::get(voidTy,
                                                       {ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_shadername_s", ty);
                    B.CreateCall(fn, {dst, dstStride, typePtr, B.getInt32(sType), numVerts, tags});
                }
            }

            // clearlighting() (spec 017-jit-builtin-function-coverage,
            // US5): pure side-effect call, no operands, no dst, no result.
            else if (op == "clearlighting") {
                auto *ty = llvm::FunctionType::get(voidTy, {}, false);
                auto *fn = declareOp(mod, "op_clearlighting", ty);
                B.CreateCall(fn, {});
            }

            // debug() (spec 017-jit-builtin-function-coverage, US5): both
            // overloads (float/vector) are a true no-op on shading state
            // (matches debugFunction()'s own body, which only writes to
            // stderr) -- one dispatch branch handles both, no operand
            // resolution needed. Currently uncallable from any RSL shader
            // (GitHub issue #5: "debug" has zero addBuiltInFunction
            // registrations in rslo.cpp), implemented ahead of that fix.
            else if (op == "debug") {
                auto *ty = llvm::FunctionType::get(voidTy, {i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_debug", ty);
                B.CreateCall(fn, {numVerts, tags});
            }

            // ================================================================
            // Layer G — vfrom: the vector "space" (...) constructor, named ->
            // current with the "from" matrix (the interpreter's VFROMEXPR).
            // GitHub #124: it used to call op_vtransform/op_ntransform, which
            // go current -> named. The compiler no longer emits vfrom for
            // normals (they are ntransform(space, "camera"), #125); nfrom is
            // never emitted and has no interpreter opcode, so it is lowered
            // the same way.
            // ================================================================
            else if (op == "vfrom" || op == "nfrom") {
                if (!operandsOk(ins, 2, {}))
                    return false;
                const std::string &spaceToken = ins.operands[0].token;
                auto [src, ss] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"src", src != nullptr}}))
                    return false;
                std::string spaceName = spaceToken;
                if (spaceName.size() >= 2 && spaceName.front() == '"')
                    spaceName = spaceName.substr(1, spaceName.size() - 2);
                llvm::Value *spacePtr = B.CreateGlobalString(spaceName, "space_str");
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_vfrom", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {ss});
                B.CreateCall(fn, {dst, dstStride, spacePtr, src, B.getInt32(ss), n, tg});
            }

            // rayinfo()/raylabel()/raydepth() (spec 017-jit-builtin-
            // function-coverage, US3). rayinfo's destination TYPE
            // (string vs. numeric) is looked up separately via
            // resolveVar/VarDesc::isString -- its "f=s." prototype's
            // wildcard gives no static hint the way other functions'
            // per-type DEFFUNC overloads do (VarDesc.stride alone can't
            // distinguish a string local from a plain float, since both
            // collapse to the same "1 item" stride).
            else if (op == "rayinfo") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [queryPtr, sQuery] = getVar(ins, 0);
                auto [destPtr, sDest] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"queryPtr", queryPtr != nullptr}, {"destPtr", destPtr != nullptr}}))
                    return false;
                bool isStringDest = false;
                VarDesc destDesc;
                if (resolveVar(ins.operands[1].token, destDesc))
                    isStringDest = destDesc.isString;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy, i32Ty},
                                                   false);
                auto *fn = declareOp(mod, "op_rayinfo", ty);
                B.CreateCall(fn, {dst, dstStride, queryPtr, B.getInt32(sQuery), destPtr, B.getInt32(sDest),
                                  numVerts, tags, B.getInt32(isStringDest ? 1 : 0)});
            }
            else if (op == "raylabel") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_raylabel", ty);
                B.CreateCall(fn, {dst, dstStride, numVerts, tags});
            }
            else if (op == "raydepth") {
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy, {ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_raydepth", ty);
                B.CreateCall(fn, {dst, dstStride, numVerts, tags});
            }

            // photonmap() (spec 017-jit-builtin-function-coverage, US3):
            // both overloads (2 or 3 operands) share op_photonmap -- the
            // 3rd (N) operand is unused even by the interpreter's own
            // macro, so it's simply never read here. Same "no
            // collapseArgs" dispatch shape as occlusion/indirectdiffuse
            // above (D1's numRealVertices-bound-then-replicate discipline
            // is applied inside jitPhotonMap itself, driven by the raw
            // numVerts passed through).
            else if (op == "photonmap") {
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [namePtr, sNameUnused] = getVar(ins, 0);
                auto [P, sP] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"namePtr", namePtr != nullptr}, {"P", P != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_photonmap", ty);
                B.CreateCall(fn, {dst, dstStride, namePtr, P, B.getInt32(sP), numVerts, tags});
            }

            // ================================================================
            // spline — Catmull-Rom spline interpolation
            // spline("c=fccc...") dst t knot0 knot1 ... knotN-1
            // ================================================================
            else if (op == "spline") {
                if (!operandsOk(ins, 3, {{"dst", dst != nullptr}}))
                    return false;
                {
                    auto [t, st] = getVar(ins, 0);
                    if (!operandsOk(ins, 0, {{"t", t != nullptr}}))
                        return false;
                    {
                        int numKnots = (int)ins.operands.size() - 1;
                        // Allocate stack array of float* pointers
                        auto *arrTy = llvm::ArrayType::get(ptrTy, numKnots);
                        auto *arr = B.CreateAlloca(arrTy, nullptr, "spline_knots");
                        for (int k = 0; k < numKnots; ++k) {
                            auto [kp, ks] = getVar(ins, k + 1);
                            if (!operandsOk(ins, 0, {{"knot", kp != nullptr}}))
                                return false;
                            (void)ks;
                            auto *gep = B.CreateGEP(arrTy, arr,
                                                    {B.getInt32(0), B.getInt32(k)});
                            B.CreateStore(kp, gep);
                        }
                        {
                            // arr is already ptr; no bitcast needed with opaque pointers
                            // Determine color vs float from proto: starts with 'f' → spline_f
                            bool isFloat = !ins.proto.empty() && ins.proto[0] == 'f';
                            const char *fnName = isFloat ? "op_spline_f" : "op_spline_c";
                            // (dst, sd, t, st, numKnots, knots**, n, tags)
                            auto *ty = llvm::FunctionType::get(voidTy,
                                                               {ptrTy, i32Ty, ptrTy, i32Ty,
                                                                i32Ty, ptrTy, i32Ty, ptrTy},
                                                               false);
                            auto *fn = declareOp(mod, fnName, ty);
                            auto [n, tg] = collapseArgs(dstStrideVal, {st});
                            B.CreateCall(fn, {dst, dstStride, t, B.getInt32(st),
                                              B.getInt32(numKnots), arr,
                                              n, tg});
                        }
                    }
                }
            }

            // ================================================================
            // Array move ops
            // ================================================================
            else if (op == "ffroma")
                emitBin(ins, "op_ffroma", dst, dstStride, dstStrideVal);
            else if (op == "vfroma")
                emitBin(ins, "op_vfroma", dst, dstStride, dstStrideVal);
            else if (op == "mfroma")
                emitBin(ins, "op_mfroma", dst, dstStride, dstStrideVal);
            else if (op == "sfroma")
                emitBin(ins, "op_sfroma", dst, dstStride, dstStrideVal);
            else if (op == "uffroma" || op == "uvfroma" ||
                     op == "umfroma" || op == "usfroma") {
                // Uniform-array read: only the array operand (arr) is
                // uniform for this opcode family — that's what the "u"
                // prefix means, per the interpreter's UARRAY_UPDATE macro
                // (scriptOpcodes.h), which never advances op1 (the array)
                // but does advance op2 (the index) every iteration. The
                // index is a normal expression result and is commonly
                // varying (e.g. `arr[(int)mod(u*3,3)]`). Forcing idx's
                // stride to 0 here (as an earlier version of this code did)
                // read only slot 0 of the index for every vertex, producing
                // coherent-block misclassification instead of a per-vertex
                // lookup — confirmed via sphere-usfroma-reyes-slo mismatch.
                auto [arr, sa] = getVar(ins, 0);
                auto [idx, sidx] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"arr", arr != nullptr}, {"idx", idx != nullptr}}))
                    return false;
                const char *fnName = (op == "uffroma")   ? "op_ffroma"
                                     : (op == "uvfroma") ? "op_vfroma"
                                     : (op == "umfroma") ? "op_mfroma"
                                                         : "op_sfroma";
                auto *fn = declareOp(mod, fnName, binOpTy);
                auto [n, tg] = collapseArgs(dstStrideVal, {0, sidx});
                B.CreateCall(fn, {dst, dstStride, arr, B.getInt32(0),
                                  idx, B.getInt32(sidx), n, tg});
            }
            else if (op == "ftoa" || op == "vtoa" || op == "mtoa") {
                // Array element write: `ins.result` resolves to the array
                // itself (dst/dstStride == arr/arrStride). idx/val strides
                // must be threaded through (0 for a uniform/literal
                // operand): op_ftoa/vtoa/mtoa always loop numVerts times,
                // unlike the interpreter, which never advances a
                // compile-time-uniform instruction's operands at all (see
                // rslOps.h's array-move-ops comment) — a discarded stride
                // here would walk a single-element idx/val allocation out
                // of bounds.
                auto [idx, sidx] = getVar(ins, 0);
                auto [val, sval] = getVar(ins, 1);
                if (!operandsOk(ins, 0, {{"dst", dst != nullptr}, {"idx", idx != nullptr}, {"val", val != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                const char *fnName = (op == "ftoa")   ? "op_ftoa"
                                     : (op == "vtoa") ? "op_vtoa"
                                                      : "op_mtoa";
                auto *fn = declareOp(mod, fnName, ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sidx, sval});
                B.CreateCall(fn, {dst, dstStride, idx, B.getInt32(sidx),
                                  val, B.getInt32(sval), n, tg});
            }
            else if (op == "stoa") {
                // String array element write: val is char* const* (a
                // string literal or char** local), not float*, so it needs
                // the seql/sneql literal-string embedding pattern rather
                // than getVar (which only resolves numeric literals).
                if (!operandsOk(ins, 2, {{"dst", dst != nullptr}}))
                    return false;
                auto [idx, sidx] = getVar(ins, 0);
                if (!operandsOk(ins, 0, {{"idx", idx != nullptr}}))
                    return false;
                const std::string &valTok = ins.operands[1].token;
                VarDesc valDesc;
                llvm::Value *val = nullptr;
                int sval = 0;
                if (resolveVar(valTok, valDesc)) {
                    val = loadVarPtr(valDesc);
                    sval = valDesc.stride;
                }
                else {
                    std::string s = valTok;
                    if (s.size() >= 2 && s.front() == '"')
                        s = s.substr(1, s.size() - 2);
                    llvm::Value *sptr = B.CreateGlobalString(s, "strlit");
                    llvm::Value *alloca = B.CreateAlloca(ptrTy, nullptr, "strlit_pp");
                    B.CreateStore(sptr, alloca);
                    val = alloca;
                    sval = 0;
                }
                if (!operandsOk(ins, 0, {{"val", val != nullptr}}))
                    return false;
                auto *ty = llvm::FunctionType::get(voidTy,
                                                   {ptrTy, i32Ty, ptrTy, i32Ty, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                auto *fn = declareOp(mod, "op_stoa", ty);
                auto [n, tg] = collapseArgs(dstStrideVal, {sidx, sval});
                B.CreateCall(fn, {dst, dstStride, idx, B.getInt32(sidx),
                                  val, B.getInt32(sval), n, tg});
            }

            // printf() (GitHub #11): was silently dropped here -- "covered"
            // by kHandledOpcodes[] with a dispatch case that emitted no IR
            // at all, so it compiled clean and did nothing at runtime.
            // "o=s.*" -- unlike format()'s "s=s.*", printf has no real RSL
            // result, so the bytecode binds its FIRST logical argument (the
            // format string) into ins.result instead of operands[0], the
            // same convention setcomp()'s "o=Vff" uses for its mutated
            // vector (see the setcomp case above). operands[0..N-1] are
            // the trailing values, each resolved via getVar() at its own
            // real RSL type. Confirmed via a throwaway pure-numeric probe's
            // compiled .rslo (`printf ("o=sff") result "..." v_1 v_1`) --
            // getVar(ins,0) on operands[0] was reading the FIRST VALUE as
            // the format string, corrupting every printf/format call with
            // >=1 trailing operand (caught during manual verification, not
            // by any test -- see the regression test added alongside this
            // fix).
            //
            // Unlike format() (whose dst is a real, possibly-uniform RSL
            // variable -- collapsing to n=1 there only skips redundant,
            // identical recomputation), printf's *count* of prints is
            // itself the observable behavior: the interpreter's PRINTFEXPR
            // loops every real vertex regardless of uniformity. So this
            // case never collapses to the uniform fast path -- always pass
            // the real numVerts/tags, exactly like the interpreter's own
            // per-vertex loop.
            else if (op == "printf") {
                if (!operandsOk(ins, 0, {{"format", !ins.result.empty()}}))
                    return false;
                llvm::Value *fmt = nullptr;
                int sf = 0;
                VarDesc fmtDesc{};
                if (resolveVar(ins.result, fmtDesc)) {
                    fmt = loadVarPtr(fmtDesc);
                    sf = fmtDesc.stride;
                }
                else {
                    std::tie(fmt, sf) = allocLiteral(ins.result);
                }
                if (!operandsOk(ins, 0, {{"fmt", fmt != nullptr}}))
                    return false;
                int numOperands = (int)ins.operands.size();
                int arrLen = numOperands > 0 ? numOperands : 1;
                auto *ptrArrTy = llvm::ArrayType::get(ptrTy, arrLen);
                auto *strideArrTy = llvm::ArrayType::get(i32Ty, arrLen);
                auto *ptrArr = B.CreateAlloca(ptrArrTy, nullptr, "printf_ops");
                auto *strideArr = B.CreateAlloca(strideArrTy, nullptr, "printf_strides");

                bool ok = true;
                for (int k = 0; k < numOperands; ++k) {
                    auto [p, s] = getVar(ins, k);
                    if (!operandsOk(ins, 0, {{"operand", p != nullptr}}))
                        return false;
                    auto *pGep = B.CreateGEP(ptrArrTy, ptrArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(p, pGep);
                    auto *sGep = B.CreateGEP(strideArrTy, strideArr, {B.getInt32(0), B.getInt32(k)});
                    B.CreateStore(B.getInt32(s), sGep);
                }
                if (ok) {
                    // (fmt, sf, operands**, strides*, numOperands, n, tags)
                    auto *ty = llvm::FunctionType::get(
                        voidTy, {ptrTy, i32Ty, ptrTy, ptrTy, i32Ty, i32Ty, ptrTy}, false);
                    auto *fn = declareOp(mod, "op_printf", ty);
                    B.CreateCall(fn, {fmt, B.getInt32(sf), ptrArr, strideArr,
                                      B.getInt32(numOperands), numVerts, tags});
                }
            }

            // A builtin of the chain above whose operands did not resolve (the three helpers return nothing).
            if (operandFailure)
                return false;

            // Unrecognised opcode — skip silently. ("return"/"jmp" never
            // reach here -- both are already caught and handled at the top
            // of this same instruction loop, before this else-if chain.)
        }
    }

    // Ensure a terminator exists.
    if (!currentBlockHasTerminator(B))
        B.CreateRetVoid();
    return true;
}

// =========================================================================
// Check whether an IRFunction is non-trivial (has instructions besides return).
// =========================================================================
static bool isFnNonTrivial(const IRFunction &fn) {
    for (const IRBlock &blk : fn.blocks)
        for (const IRInstr &ins : blk.instrs)
            if (ins.opcode != "return")
                return true;
    return false;
}

// =========================================================================
// Messages (spec 043, FR-017): the emitter prints nothing. Every message goes to the host of the call in progress (a thread_local, set by
// emitLLVMBitcode for its duration), as the text it always printed; a call with no host (the white-box tests) goes to the library's one
// legacy text helper.
// =========================================================================
namespace {
    thread_local const SEmitterHost *currentHost = nullptr;

    struct SHostScope {
            const SEmitterHost *previous;
            explicit SHostScope(const SEmitterHost *host) : previous(currentHost) { currentHost = host; }
            ~SHostScope() { currentHost = previous; }
    };
} // namespace

static void emitterText(const std::string &text, bool isDump) {
    if (currentHost != nullptr && currentHost->report) {
        currentHost->report(text, isDump);
        return;
    }
    rslcapi::SDiagRecord record = rslcapi::apiRecord(isDump ? OR_RSLC_SEVERITY_INFO : OR_RSLC_SEVERITY_ERROR, isDump ? OR_RSLC_CATEGORY_INTERNAL : OR_RSLC_CATEGORY_EMIT, text);
    rslcapi::legacySink().report(record);
}

static void emitterMessage(const char *format, ...) {
    va_list args;
    va_start(args, format);
    std::string text = rslcapi::vformat(format, args);
    va_end(args);
    if (!text.empty() && text.back() == '\n')
        text.pop_back();
    emitterText(text, false);
}

// =========================================================================
// Public entry point: emitLLVMBitcode
// =========================================================================
bool emitLLVMBitcodeToBuffer(const IRModule &mod,
                             const std::string &shaderName,
                             std::string &bitcode,
                             const SEmitterHost *host) {
    SHostScope hostScope(host);
    const bool dumpIR = host != nullptr && host->dumpIR;
    llvm::LLVMContext ctx;
    auto llvmMod = std::make_unique<llvm::Module>(shaderName, ctx);

    auto *voidTy = llvm::Type::getVoidTy(ctx);
    auto *i32Ty = llvm::Type::getInt32Ty(ctx);
    auto *ptrTy = llvm::PointerType::getUnqual(ctx);

    auto varTbl = buildVarTable(mod);

    // The module's DSO calls: one slot per distinct (name, prototype), in first-use order. The array is only
    // there when the module has a call, so every other .slo keeps its bytes.
    DsoSlots dsoSlots;
    if (!collectDsoSlots(mod, dsoSlots))
        return false;
    if (!dsoSlots.list.empty()) {
        dsoSlots.globalType = llvm::ArrayType::get(ptrTy, dsoSlots.list.size());
        dsoSlots.global = new llvm::GlobalVariable(*llvmMod, dsoSlots.globalType, false, llvm::GlobalValue::ExternalLinkage,
                                                   llvm::ConstantAggregateZero::get(dsoSlots.globalType), shaderName + ".shadeops");
    }

    // Helper: build and emit one function with the standard shader signature.
    // Returns false if emitFunction() hit the hardened coverage gate (US2) —
    // the diagnostic naming the unhandled mnemonic is already printed by
    // emitFunction() itself at the point of failure.
    auto buildAndEmit = [&](const std::string &fnName, const IRFunction &irFn, bool inInit) -> bool {
        auto *funcTy = llvm::FunctionType::get(voidTy, {i32Ty, ptrTy, ptrTy}, false);
        auto *func = llvm::Function::Create(
            funcTy, llvm::Function::ExternalLinkage, fnName, llvmMod.get());

        auto args = func->arg_begin();
        llvm::Value *numVerts = &*args++;
        llvm::Value *stuffPtr = &*args++;
        llvm::Value *tags = &*args++;

        // Entry block: extract slot1 and slot2 from stuffPtr.
        // emitFunction() will append its instructions to this same block.
        auto *entry = llvm::BasicBlock::Create(ctx, "entry", func);
        llvm::IRBuilder<> B(entry);
        auto *slot1_pp = B.CreateGEP(ptrTy, stuffPtr, B.getInt32(1), "globals_pp");
        llvm::Value *slot1 = B.CreateLoad(ptrTy, slot1_pp, "globals");
        auto *slot2_pp = B.CreateGEP(ptrTy, stuffPtr, B.getInt32(2), "locals_pp");
        llvm::Value *slot2 = B.CreateLoad(ptrTy, slot2_pp, "locals");

        // Continue appending to entry (after the slot loads).
        return emitFunction(irFn, func, entry, numVerts, slot1, slot2, tags, varTbl, dsoSlots, inInit,
                            !inInit && mod.shaderType == "light", ctx, *llvmMod);
    };

    // -----------------------------------------------------------------------
    // Layer B: Compile #!Init section (if non-trivial) as shadername_init.
    // -----------------------------------------------------------------------
    bool hasInit = isFnNonTrivial(mod.initFn);
    if (hasInit) {
        if (!buildAndEmit(shaderName + "_init", mod.initFn, true))
            return false;
    }

    // -----------------------------------------------------------------------
    // Compile #!Code section as the main shader entry function.
    // -----------------------------------------------------------------------
    if (!buildAndEmit(shaderName, mod.codeFn, false))
        return false;

    // -----------------------------------------------------------------------
    // Embed metadata (including hasinit flag).
    // -----------------------------------------------------------------------
    embedMetadata(*llvmMod, shaderName, mod, hasInit, dsoSlots, ctx);

    // -----------------------------------------------------------------------
    // Verify the module before writing — catches invalid IR before crash.
    // -----------------------------------------------------------------------
    std::string verifyErr;
    llvm::raw_string_ostream verifyStream(verifyErr);
    if (llvm::verifyModule(*llvmMod, &verifyStream)) {
        verifyStream.flush();
        emitterMessage("llvmEmitter: IR verification failed for '%s':\n%s\n",
                       shaderName.c_str(), verifyErr.c_str());
        if (dumpIR) {
            std::string text;
            llvm::raw_string_ostream dump(text);
            llvmMod->print(dump, nullptr);
            dump.flush();
            emitterText(text, true);
        }
        return false;
    }

    // -----------------------------------------------------------------------
    // The bitcode, into memory (the caller owns the file: spec 043, FR-010, FR-012).
    // -----------------------------------------------------------------------
    llvm::SmallVector<char, 0> buffer;
    llvm::raw_svector_ostream os(buffer);
    llvm::WriteBitcodeToFile(*llvmMod, os);
    bitcode.assign(buffer.data(), buffer.size());
    return true;
}

// The white-box entry: the same bytes into a file (the library writes the file itself, atomically, through the buffer entry).
bool emitLLVMBitcode(const IRModule &mod,
                     const std::string &outPath,
                     const std::string &shaderName,
                     const SEmitterHost *host) {
    std::string bitcode;
    if (!emitLLVMBitcodeToBuffer(mod, shaderName, bitcode, host))
        return false;
    SHostScope hostScope(host);
    std::error_code ec;
    llvm::raw_fd_ostream os(outPath, ec, llvm::sys::fs::OF_None);
    if (ec) {
        emitterMessage("llvmEmitter: cannot open '%s': %s\n", outPath.c_str(), ec.message().c_str());
        return false;
    }
    os.write(bitcode.data(), bitcode.size());
    return true;
}
