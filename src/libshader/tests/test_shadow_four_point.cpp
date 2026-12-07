// The four-point form of shadow() in the compiler (spec 060, FR-017, decision 4; research R8). Two checks, selected by the first argument:
//
//   emitter   the JIT emitter dispatches the call to op_shadow4_f / op_shadow4_c when its prototype names four points ("f=SFpppp...", "c=SFpppp...")
//             and to op_shadow_f_v3 / op_shadow_c_v3 when it names one ("f=SFp..."), with or without a parameter list, and a malformed shape (two or
//             three points, or a four-point prototype without its four operands) fails the compile, writes no .slo and names the call. The emitter is
//             driven with hand-built IRModules, as test_unresolved_operand_emitter.cpp does: the parser rejects a malformed shape, so no source makes one.
//   bits      the two rows the compiler's table gains for the four-point prototypes carry exactly the bits of the one-point rows (computeUsedParameters ORs
//             every row of a name), so no existing .slo's stored parameter mask changes. The table is generated (gotcha 32), so this is red until it is.

#define LOGGING_IMPLEMENTATION
#include "ir.h"
#include "llvmEmitter.h"
#include "logging.h"
#include "rslo.h" // SLC_xxx constants

#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>
#include <vector>

static int g_passed = 0;
static int g_failed = 0;

#define EXPECT_TRUE(expr, msg)                                                                    \
    do {                                                                                          \
        if (expr) {                                                                               \
            ++g_passed;                                                                           \
        }                                                                                         \
        else {                                                                                    \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", std::string(msg).c_str(), __FILE__, __LINE__); \
            ++g_failed;                                                                           \
        }                                                                                         \
    } while (0)

static std::string readFile(const std::string &path) {
    std::string data;
    if (FILE *f = fopen(path.c_str(), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            data.append(buf, n);
        fclose(f);
    }
    return data;
}

static bool fileExists(const std::string &path) {
    if (FILE *f = fopen(path.c_str(), "rb")) {
        fclose(f);
        return true;
    }
    return false;
}

template <typename Fn>
static auto captureStderr(const std::string &path, Fn &&fn) -> decltype(fn()) {
    fflush(stderr);
    int savedFd = dup(fileno(stderr));
    FILE *redirected = freopen(path.c_str(), "w", stderr);
    (void)redirected;
    auto result = fn();
    fflush(stderr);
    dup2(savedFd, fileno(stderr));
    close(savedFd);
    return result;
}

static bool emit(IRModule &mod, const std::string &slo, std::string &diagnostic) {
    const std::string stderrPath = slo + ".stderr.txt";
    remove(slo.c_str());
    bool ok = captureStderr(stderrPath, [&] { return emitLLVMBitcode(mod, slo, "shadow_four_point"); });
    diagnostic = readFile(stderrPath);
    remove(stderrPath.c_str());
    return ok;
}

// A module of one `shadow` instruction: the destination fd, the operands as written ("f0".. are uniform floats, "pt1".. uniform points, a quoted token is a string literal)
static IRModule buildModule(const std::string &proto, const std::vector<std::string> &operands) {
    IRModule mod;
    mod.shaderType = "surface";
    mod.version = "1.0.0";
    for (const char *name : {"f0", "f1", "f2", "f3", "f4", "f5", "f6", "fd"}) {
        IRVarInfo v;
        v.cName = name;
        v.symbolName = name;
        v.slcType = SLC_UNIFORM | SLC_FLOAT;
        v.numItems = 1;
        v.defaultValue = "";
        mod.addVar(v);
    }
    for (const char *name : {"pt1", "pt2", "pt3", "pt4", "pt5"}) {
        IRVarInfo v;
        v.cName = name;
        v.symbolName = name;
        v.slcType = SLC_UNIFORM | SLC_VECTOR | SLC_VPOINT;
        v.numItems = 1;
        v.defaultValue = "";
        mod.addVar(v);
    }
    IRInstr ins;
    ins.opcode = "shadow";
    ins.proto = proto;
    ins.result = "fd";
    for (const std::string &o : operands)
        ins.operands.push_back(IROperand{o});
    mod.codeFn.append(ins);
    IRInstr ret;
    ret.opcode = "return";
    mod.codeFn.append(ret);
    return mod;
}

static int checkEmitter() {
    struct Case {
            const char *label;
            const char *proto;
            std::vector<std::string> operands; // the name, the channel, the points, then the optional parameter list
            const char *entry;                 // the op_* entry the bitcode must call; nullptr: the compile must fail
    };
    const std::string name = "\"raytrace\"";
    // clang-format off
    const std::vector<Case> cases = {
        {"one point, float",               "f=SFp",         {name, "f0", "pt1"},                                   "op_shadow_f_v3"},
        {"one point, colour",              "c=SFp",         {name, "f0", "pt1"},                                   "op_shadow_c_v3"},
        {"one point, float, a list",       "f=SFpSf",       {name, "f0", "pt1", "\"blur\"", "f2"},               "op_shadow_f_v3"},
        {"four points, float",             "f=SFpppp",      {name, "f0", "pt1", "pt2", "pt3", "pt4"},           "op_shadow4_f"},
        {"four points, colour",            "c=SFpppp",      {name, "f0", "pt1", "pt2", "pt3", "pt4"},           "op_shadow4_c"},
        {"four points, float, a list",     "f=SFppppSf",    {name, "f0", "pt1", "pt2", "pt3", "pt4", "\"blur\"", "f5"}, "op_shadow4_f"},
        {"four points, colour, a list",    "c=SFppppSfSf",  {name, "f0", "pt1", "pt2", "pt3", "pt4", "\"blur\"", "f5", "\"samples\"", "f6"}, "op_shadow4_c"},
        {"two points",                     "f=SFpp",        {name, "f0", "pt1", "pt2"},                           nullptr},
        {"three points",                   "c=SFppp",       {name, "f0", "pt1", "pt2", "pt3"},                    nullptr},
        {"four points, one operand short", "f=SFpppp",      {name, "f0", "pt1", "pt2", "pt3"},                    nullptr},
        {"four points, one a float",       "f=SFpppp",      {name, "f0", "pt1", "pt2", "pt3", "f1"},              nullptr},
        {"five points",                    "f=SFppppp",     {name, "f0", "pt1", "pt2", "pt3", "pt4", "pt5"},      nullptr},
    };
    // clang-format on
    for (const Case &c : cases) {
        const std::string slo = "shadow_four_point.slo";
        std::string diag;
        IRModule mod = buildModule(c.proto, c.operands);
        const bool ok = emit(mod, slo, diag);
        const std::string label = std::string(c.label) + " (" + c.proto + ")";
        if (c.entry != nullptr) {
            EXPECT_TRUE(ok, label + ": the compile must succeed (stderr: " + diag + ")");
            const std::string bitcode = readFile(slo);
            EXPECT_TRUE(bitcode.find(c.entry) != std::string::npos, label + ": the bitcode must call " + c.entry);
            // the other form's entries are not called: one point calls no op_shadow4, four points call no op_shadow_f_v3 or op_shadow_c_v3
            const bool four = std::string(c.entry).find("op_shadow4") == 0;
            if (four) {
                EXPECT_TRUE(bitcode.find("op_shadow_f_v3") == std::string::npos && bitcode.find("op_shadow_c_v3") == std::string::npos,
                            label + ": a four-point call must not use the one-point entries");
            }
            else {
                EXPECT_TRUE(bitcode.find("op_shadow4") == std::string::npos, label + ": a one-point call must not use the four-point entries");
            }
        }
        else {
            EXPECT_TRUE(!ok, label + ": a malformed shape must fail the compile");
            EXPECT_TRUE(!fileExists(slo), label + ": a failed compile must write no .slo");
            EXPECT_TRUE(diag.find("'shadow'") != std::string::npos, label + ": the diagnostic must name the call (stderr: " + diag + ")");
        }
        remove(slo.c_str());
    }
    return g_failed == 0 ? 0 : 1;
}

static int checkBits() {
    unsigned rows = 0, first = 0;
    bool equal = true;
    for (int i = 0; kOpcodeParamTable[i].text != nullptr; ++i) {
        if (strcmp(kOpcodeParamTable[i].text, "shadow") != 0)
            continue;
        if (rows == 0)
            first = kOpcodeParamTable[i].params;
        equal = equal && kOpcodeParamTable[i].params == first;
        ++rows;
    }
    EXPECT_TRUE(rows == 4, "the compiler's table must hold four 'shadow' rows (one and four points, float and colour), it holds " + std::to_string(rows));
    EXPECT_TRUE(equal, "the four 'shadow' rows must carry the same PARAMETER_* bits");
    EXPECT_TRUE(first != 0, "the 'shadow' rows must carry bits (PARAMETER_DU | PARAMETER_DV | PARAMETER_TIME | PARAMETER_DERIVATIVE)");
    return g_failed == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    int rc;
    if (which == "emitter")
        rc = checkEmitter();
    else if (which == "bits")
        rc = checkBits();
    else {
        fprintf(stderr, "usage: %s emitter|bits\n", argv[0]);
        return 2;
    }
    printf("%d passed, %d failed\n", g_passed, g_failed);
    return rc;
}
