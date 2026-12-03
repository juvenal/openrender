// An operand that does not resolve fails the JIT emit (GitHub #237).
//
// Many builtin branches of llvmEmitter.cpp resolve their operands with getVar() and used to skip the whole instruction
// (`continue`, or a silent `return` in emitBin/emitUn/emitTern) when one did not resolve: oshader --jit then wrote a
// .slo without the call and said nothing. This is gotcha 12's failure class at the level of one operand; illuminate and
// solar were hardened in spec 024, this test pins the rest.
//
// emitLLVMBitcode() is driven directly with hand-built IRModules, as test_illumination_emitter.cpp does. For every row of
// the table:
//   - the positive control, every operand a resolvable uniform float, must compile, write a .slo and name the op_* entry
//     point in it (so a row cannot pass for a reason other than the operand);
//   - then the destination and each operand in turn is replaced by a name that resolves to nothing: the emit must fail,
//     write no .slo and log a diagnostic naming the mnemonic and the unresolved token.
// seql/sneql/match and concat (GitHub #283) take string operands: a quoted token is a string literal and compiles, an
// unquoted token that is not a variable is an unresolved operand like any other (it used to be embedded as the text of the
// name). Their rows hold a literal as written, so the negative pass also replaces a literal by an unresolved name.
// Operands that are not looked up as variables (a space or format name read as text) are marked in `textual`.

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

#define EXPECT_TRUE(expr, msg)                                                       \
    do {                                                                             \
        if (expr) {                                                                  \
            ++g_passed;                                                              \
        }                                                                            \
        else {                                                                       \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", (msg).c_str(), __FILE__, __LINE__); \
            ++g_failed;                                                              \
        }                                                                            \
    } while (0)

static const char *const kBad = "__no_such_var__";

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
    bool ok = captureStderr(stderrPath, [&] { return emitLLVMBitcode(mod, slo, "unresolved_operand_emitter"); });
    diagnostic = readFile(stderrPath);
    remove(stderrPath.c_str());
    return ok;
}

struct Row {
        const char *mnemonic;
        std::vector<std::string> operands; // the resolvable form; "f0".. are uniform floats, anything else is taken as written
        const char *entry;                 // an op_* name the positive control's bitcode must contain
        std::vector<int> textual;          // operand positions that are text, not variables
        bool hasResult;
        Row(const char *m, std::vector<std::string> ops, const char *e, std::vector<int> t = {}, bool r = true)
            : mnemonic(m), operands(std::move(ops)), entry(e), textual(std::move(t)), hasResult(r) {}
};

static IRModule buildModule(const Row &row, int badOperand /* -2 none, -1 the result, else an operand */) {
    IRModule mod;
    mod.shaderType = "surface";
    mod.version = "1.0.0";
    for (const char *name : {"f0", "f1", "f2", "f3", "f4", "f5", "fd"}) {
        IRVarInfo v;
        v.cName = name;
        v.symbolName = name;
        v.slcType = SLC_UNIFORM | SLC_FLOAT;
        v.numItems = 1;
        v.defaultValue = "";
        mod.addVar(v);
    }
    IRInstr ins;
    ins.opcode = row.mnemonic;
    if (row.hasResult)
        ins.result = (badOperand == -1) ? kBad : "fd";
    for (size_t i = 0; i < row.operands.size(); ++i)
        ins.operands.push_back(IROperand{(int)i == badOperand ? std::string(kBad) : row.operands[i]});
    mod.codeFn.append(ins);
    IRInstr ret;
    ret.opcode = "return";
    mod.codeFn.append(ret);
    return mod;
}

int main() {
    // clang-format off
    const std::vector<Row> rows = {
        // emitBin / emitUn / emitTern (silent `return` in the helpers)
        {"addvv",      {"f0", "f1"},             "op_addvv"},
        {"dot",        {"f0", "f1"},             "op_dot"},
        {"max",        {"f0", "f1"},             "op_maxf"},
        {"mulmm",      {"f0", "f1"},             "op_mulmm"},
        {"normalize",  {"f0"},                   "op_normalize"},
        {"sqrt",       {"f0"},                   "op_sqrt"},
        {"movevv",     {"f0"},                   "op_movevv"},
        {"clampf",     {"f0", "f1", "f2"},       "op_clampf"},
        {"mixv",       {"f0", "f1", "f2"},       "op_mixv"},
        {"log",        {"f0", "f1"},             "op_log2"},
        // branches with their own operand checks
        {"rotate",     {"f0", "f1", "f2"},       "op_rotate"},
        {"rotate",     {"f0", "f1", "f2", "f3"}, "op_rotatep"},
        {"vuvector",   {"f0"},                   "op_movevv"},
        {"vufloat",    {"f0"},                   "op_moveff"},
        {"vfromfff",   {"f0", "f1", "f2"},       "op_vfromfff"},
        {"comp",       {"f0", "f1"},             "op_comp"},
        {"comp",       {"f0", "f1", "f2"},       "op_mcomp"},
        {"setcomp",    {"f0", "f1"},             "op_setcomp"},
        {"faceforward",{"f0", "f1"},             "op_faceforward"},
        {"smoothstep", {"f0", "f1", "f2"},       "rsl_smoothstep"},
        {"reflect",    {"f0", "f1"},             "op_reflect"},
        {"refract",    {"f0", "f1", "f2"},       "op_refract"},
        {"ptlined",    {"f0", "f1", "f2"},       "op_ptlined"},
        {"noise",      {"f0"},                   "op_noise"},
        {"cellnoise",  {"f0"},                   "op_cellnoise"},
        {"cellnoise",  {"f0", "f1"},             "op_cellnoise"},
        {"pnoise",     {"f0", "f1"},             "op_pnoise"},
        {"random",     {},                       "op_random"},
        {"ambient",    {},                       "op_ambient"},
        {"Du",         {"f0"},                   "op_Du"},
        {"area",       {"f0"},                   "op_area"},
        {"depth",      {"f0"},                   "op_depth"},
        {"visibility", {"f0", "f1"},             "op_visibility"},
        {"occlusion",  {"f0", "f1", "f2"},       "op_occlusion"},
        {"printf",     {"f0"},                   "op_printf"},
        {"if",         {"f0"},                   "op_if_update", {}, false},
        {"spline",     {"f0", "f1", "f2", "f3"}, "op_spline"},
        // string operands (GitHub #283): variables, and a quoted literal in either position
        {"seql",       {"f0", "f1"},             "op_seql"},
        {"seql",       {"f0", "\"abc\""},        "op_seql"},
        {"seql",       {"\"abc\"", "f0"},        "op_seql"},
        {"sneql",      {"f0", "\"abc\""},        "op_sneql"},
        {"match",      {"\"abc\"", "f0"},        "op_seql"},
        {"concat",     {"f0"},                   "op_concat"},
        {"concat",     {"f0", "\"-\"", "f1", "\"!\""}, "op_concat"},
    };
    // clang-format on

    int unusable = 0;
    for (const Row &row : rows) {
        std::string label = std::string(row.mnemonic) + "/" + std::to_string(row.operands.size());
        std::string diag;
        const std::string slo = "unresolved_operand.slo";

        // positive control
        {
            IRModule mod = buildModule(row, -2);
            bool ok = emit(mod, slo, diag);
            std::string msg = label + ": the positive control must compile (stderr: " + diag + ")";
            if (!ok) {
                // a row whose control does not compile says nothing about the operand: report it, do not count it as a pass
                fprintf(stderr, "UNUSABLE ROW: %s\n", msg.c_str());
                ++unusable;
                remove(slo.c_str());
                continue;
            }
            std::string msg2 = label + ": the positive control must call " + row.entry;
            EXPECT_TRUE(readFile(slo).find(row.entry) != std::string::npos, msg2);
            remove(slo.c_str());
        }

        // negatives: the result, then each operand
        for (int bad = row.hasResult ? -1 : 0; bad < (int)row.operands.size(); ++bad) {
            bool isText = false;
            for (int t : row.textual)
                isText = isText || t == bad;
            if (isText)
                continue;
            IRModule mod = buildModule(row, bad);
            bool ok = emit(mod, slo, diag);
            std::string where = label + (bad < 0 ? " result" : " operand " + std::to_string(bad));
            std::string m1 = where + ": an unresolved operand must fail the emit";
            std::string m2 = where + ": a failed emit must write no .slo";
            std::string m3 = where + ": the diagnostic must name the mnemonic (stderr: " + diag + ")";
            std::string m4 = where + ": the diagnostic must name the unresolved token (stderr: " + diag + ")";
            EXPECT_TRUE(!ok, m1);
            EXPECT_TRUE(!fileExists(slo), m2);
            EXPECT_TRUE(diag.find(std::string("'") + row.mnemonic + "'") != std::string::npos, m3);
            EXPECT_TRUE(diag.find(kBad) != std::string::npos, m4);
            remove(slo.c_str());
        }
    }

    // GitHub #283: an unquoted numeric token is not a string literal either. allocLiteral() would make a float of it, so the
    // string branches must test for the quotes before they ask it.
    for (const char *mnemonic : {"seql", "sneql", "match", "concat"}) {
        for (int pos = 0; pos < 2; ++pos) {
            Row row(mnemonic, {"f0", "f1"}, "");
            row.operands[pos] = "2.5";
            IRModule mod = buildModule(row, -2);
            std::string diag;
            const std::string slo = "unresolved_operand.slo";
            bool ok = emit(mod, slo, diag);
            std::string where = std::string(mnemonic) + " numeric operand " + std::to_string(pos);
            std::string m1 = where + ": an unquoted number must fail the emit";
            std::string m2 = where + ": the diagnostic must name the token (stderr: " + diag + ")";
            EXPECT_TRUE(!ok, m1);
            EXPECT_TRUE(diag.find("2.5") != std::string::npos, m2);
            remove(slo.c_str());
        }
    }

    printf("\nResults: %d passed, %d failed, %d unusable rows\n", g_passed, g_failed, unusable);
    return (g_failed > 0 || unusable > 0) ? 1 : 0;
}
