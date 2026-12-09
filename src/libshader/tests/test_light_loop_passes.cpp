/**
 * src/libshader/tests/test_light_loop_passes.cpp
 *
 * Spec 059 (L, Cl and Ol in light blocks), Phase 3 (US6): the IR passes and light constructs
 * (FR-015, FR-016, FR-022, FR-024, FR-025; research R9 and R10).
 *
 * IRModules are built by hand, in the shape the compiler writes (the `#!Code` of the probes of
 * research R9), and run through the public entry of CConstFoldPass and CCSEPass (LICM is the
 * first half of the latter). No oshader, no LLVM.
 *
 * ConstFold seeds its table only from `vufloat result <literal>`: `moveff x 1` is never a known
 * value (measured at task revision). Every known value below is therefore written `vufloat x 1`.
 *
 * What the cases say, with the rule they pin:
 *   scaffold      the passes still fold, merge and hoist: the cases below cannot pass by the
 *                 passes being switched off.
 *   (a), (b)      a value known before an illuminance/illuminate/solar block is not carried into
 *                 the block, nor out of it, for a variable the block assigns; one the block does
 *                 not assign still folds inside it.
 *   (c), (e)      a value a builtin writes through an operand is not a known constant after the
 *                 call (lightsource() and the other message builtins, gather()'s and
 *                 occlusion()'s value operands); a write inside a construct counts as assigned
 *                 inside it.
 *   (d)           the same for gather(): the body, the else part and gatherEnd are boundaries.
 *   LICM, CSE     a reader of an operand-written value is not hoisted out of a loop that writes
 *                 it, and CSE does not reuse an expression of it across the call.
 *   LICM (R14)    ruling Q7, FR-026: a loop-invariant pure instruction is hoisted out of each loop
 *                 kind, and each soundness condition has a negative case that stays in the loop:
 *                 (i) an operand defined in the loop (a result, an operand-written output, the
 *                 light globals L, Cl, Ol, a gather output, a call such as diffuse()); (ii) the
 *                 result defined once, not read before its definition, not used outside the loop,
 *                 a local; (iii) only pure opcodes; (iv) loop kinds and nesting; (v) nothing
 *                 under an if of the body. The starting pass hoists nothing (research R14), so
 *                 the positives are red there and the negatives are green by construction.
 *   (f), (g)      ConstFold's `else` is a boundary inside the same nesting level: it flushes and
 *                 does not add to the depth (ruling Q6). (f) is the case the starting rule gets
 *                 wrong (a value assigned after an if/else/endif is flushed at a later if); the
 *                 other shapes of (f) and all of (g) are guards that hold with the old rule too.
 */

#include "ir.h"
#include "passes/passCSE.h"
#include "passes/passConstFold.h"
#include "rslo.h" // SLC_xxx constants

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(name, cond)                      \
    do {                                       \
        if (cond) {                            \
            ++g_passed;                        \
            printf("ok   %s\n", name);         \
        }                                      \
        else {                                 \
            ++g_failed;                        \
            printf("FAIL %s  (%s:%d)\n", name, \
                   __FILE__, __LINE__);        \
        }                                      \
    } while (0)

// --------------------------------------------------------------------------------------
// Hand-built IR, written as the .rslo text lines the compiler produces
// --------------------------------------------------------------------------------------

// Whitespace-separated tokens; a quoted string stays one token.
static std::vector<std::string> tokenize(const std::string &line) {
    std::vector<std::string> tokens;
    size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ' || line[i] == '\t') {
            ++i;
            continue;
        }
        size_t start = i;
        if (line[i] == '"') {
            ++i;
            while (i < line.size() && line[i] != '"')
                ++i;
            if (i < line.size())
                ++i;
        }
        else {
            while (i < line.size() && line[i] != ' ' && line[i] != '\t')
                ++i;
        }
        tokens.push_back(line.substr(start, i - start));
    }
    return tokens;
}

// One instruction: opcode, an optional ("proto"), the result, then the operands. The opcodes with
// no result are the list of CIRBuilder::parseLine (irBuilder.cpp).
static IRInstr parseInstr(const std::string &line) {
    std::vector<std::string> tokens = tokenize(line);
    IRInstr instr;
    // a trailing "@csN" token is the call-site ordinal of a stochastic call (spec 039)
    if (tokens.size() > 1 && tokens.back().rfind("@cs", 0) == 0) {
        instr.callSite = std::atoi(tokens.back().c_str() + 3);
        tokens.pop_back();
    }
    size_t idx = 0;
    instr.opcode = tokens[idx++];
    if (idx < tokens.size() && tokens[idx][0] == '(') {
        const std::string &sig = tokens[idx++];
        instr.proto = sig.size() >= 4 ? sig.substr(2, sig.size() - 4) : sig;
    }
    static const char *const noResult[] = {"return", "for", "forbegin", "forend", "if", "else", "endif", "illuminance", "endilluminance",
                                           "illuminate", "endilluminate", "solar", "endsolar", "gatherHeader", "gather", "gatherElse",
                                           "gatherEnd", "break", "continue"};
    bool hasResult = true;
    for (const char *n : noResult)
        if (instr.opcode == n)
            hasResult = false;
    if (hasResult && idx < tokens.size())
        instr.result = tokens[idx++];
    while (idx < tokens.size())
        instr.operands.push_back(IROperand{tokens[idx++]});
    return instr;
}

// A surface module whose Code section is `lines`; a line `#!Label:` starts a new block. The module's
// variable table holds what the compiler's would: Cl, L, Ol, Ci and Oi as globals (Cl, L and Ol are
// the light loop's own outputs, which LICM knows vary with the iteration), every other result as a
// float local, except `param_*` (a shader parameter) and `ghost*` (not in the table at all).
static IRModule build(const std::vector<std::string> &lines) {
    IRModule mod;
    mod.shaderType = "surface";
    mod.version = "1.0.0";

    for (const char *g : {"Cl", "L", "Ol", "Ci", "Oi"}) {
        IRVarInfo v;
        v.cName = g;
        v.symbolName = g;
        v.slcType = SLC_VECTOR | SLC_VCOLOR | SLC_GLOBAL;
        v.numItems = 1;
        mod.addVar(v);
    }

    for (const std::string &line : lines) {
        if (line.back() == ':') {
            mod.codeFn.beginBlock(line.substr(0, line.size() - 1));
            continue;
        }
        IRInstr instr = parseInstr(line);
        if (instr.hasResult() && !mod.findVar(instr.result) && instr.result.rfind("ghost", 0) != 0) {
            IRVarInfo v;
            v.cName = instr.result;
            v.symbolName = instr.result;
            v.slcType = SLC_FLOAT | (instr.result.rfind("param_", 0) == 0 ? SLC_PARAMETER : 0);
            v.numItems = 1;
            mod.addVar(v);
        }
        mod.codeFn.append(instr);
    }
    return mod;
}

static IRModule constFold(const std::vector<std::string> &lines) {
    IRModule mod = build(lines);
    CConstFoldPass().run(mod);
    return mod;
}

static IRModule cse(const std::vector<std::string> &lines) {
    IRModule mod = build(lines);
    CCSEPass().run(mod);
    return mod;
}

// The last instruction of the Code section that writes `result`, or nullptr.
static const IRInstr *lastWriter(const IRModule &mod, const std::string &result) {
    const IRInstr *found = nullptr;
    for (const IRBlock &blk : mod.codeFn.blocks)
        for (const IRInstr &instr : blk.instrs)
            if (instr.result == result)
                found = &instr;
    return found;
}

// The label of the block that holds that instruction ("" for the entry block).
static std::string blockOf(const IRModule &mod, const std::string &result) {
    std::string label;
    for (const IRBlock &blk : mod.codeFn.blocks)
        for (const IRInstr &instr : blk.instrs)
            if (instr.result == result)
                label = blk.label;
    return label;
}

// The position of the last instruction that writes `result` in the flat instruction order (-1: none).
static int flatIndex(const IRModule &mod, const std::string &result) {
    int pos = 0, found = -1;
    for (const IRBlock &blk : mod.codeFn.blocks)
        for (const IRInstr &instr : blk.instrs) {
            if (instr.result == result)
                found = pos;
            ++pos;
        }
    return found;
}

// The position of the n-th (from 0) loop-begin instruction in the flat order (-1: none).
static int loopBeginIndex(const IRModule &mod, int n) {
    int pos = 0, seen = 0;
    for (const IRBlock &blk : mod.codeFn.blocks)
        for (const IRInstr &instr : blk.instrs) {
            if (instr.opcode == "illuminance" || instr.opcode == "illuminate" || instr.opcode == "solar" || instr.opcode == "forbegin")
                if (seen++ == n)
                    return pos;
            ++pos;
        }
    return -1;
}

// How many instructions that write `result` sit before the first loop of the module.
static int writersBeforeLoop(const IRModule &mod, const std::string &result) {
    int pos = 0, n = 0;
    const int loop = loopBeginIndex(mod, 0);
    for (const IRBlock &blk : mod.codeFn.blocks)
        for (const IRInstr &instr : blk.instrs) {
            if (instr.result == result && pos < loop)
                ++n;
            ++pos;
        }
    return n;
}

// `result` is computed before the first loop of the module.
static bool hoistedOut(const IRModule &mod, const std::string &result) {
    const int at = flatIndex(mod, result);
    return at >= 0 && at < loopBeginIndex(mod, 0);
}

// `result` is still computed after the first loop's begin (inside it, or after it).
static bool stayed(const IRModule &mod, const std::string &result) {
    const int at = flatIndex(mod, result);
    return at > loopBeginIndex(mod, 0);
}

// `result` was folded to the literal `value` (a "vufloat result value" load).
static bool folded(const IRModule &mod, const std::string &result, const std::string &value) {
    const IRInstr *i = lastWriter(mod, result);
    return i && i->opcode == "vufloat" && i->operands.size() == 1 && i->operands[0].token == value;
}

// `result` is still computed by `opcode` at run time.
static bool kept(const IRModule &mod, const std::string &result, const std::string &opcode) {
    const IRInstr *i = lastWriter(mod, result);
    return i && i->opcode == opcode;
}

int main() {
    printf("Spec 059 phase 3: ConstFold, LICM and CSE across light constructs, gather, operand writes and else\n");

    // ------------------------------------------------------------------------------
    // Scaffold and positive controls: the passes still do their work
    // ------------------------------------------------------------------------------
    {
        // a constant outside any construct still folds
        IRModule m = constFold({"vufloat x 1", "addff w x 2"});
        CHECK("scaffold: a constant outside any construct folds (w = x + 2 = 3)", folded(m, "w", "3"));
    }
    {
        // a pure expression repeated in one block is still merged
        IRModule m = cse({"mulff a p q", "mulff b p q"});
        CHECK("scaffold: a repeated pure expression in one block is merged (b = a)", kept(m, "b", "moveff"));
    }
    {
        // the third scaffold control: a loop-invariant pure instruction is hoisted (research R14: red on the starting pass,
        // which hoists nothing)
        IRModule m = cse({"illuminance P #!L1 #!L2", "#!L1:", "mulff t p q", "addff y t Cl", "#!L2:", "endilluminance", "return"});
        CHECK("scaffold: a loop-invariant pure instruction is hoisted out of an illuminance (t = p * q)", hoistedOut(m, "t"));
        CHECK("scaffold: a reader of the loop's own Cl stays in the loop (y = t + Cl)", stayed(m, "y"));
    }
    {
        // a variable the construct does not assign still folds inside it (b)
        IRModule m = constFold({"vufloat k 3", "illuminance P #!L1 #!L2", "#!L1:", "mulff y k 2", "#!L2:", "endilluminance"});
        CHECK("(b) a value the illuminance body does not assign folds inside it (y = k * 2 = 6)", folded(m, "y", "6"));
    }
    {
        IRModule m = constFold({"vufloat k 3", "illuminate P #!L1", "mulff y k 2", "#!L1:", "endilluminate"});
        CHECK("(b) a value the illuminate body does not assign folds inside it", folded(m, "y", "6"));
    }

    // ------------------------------------------------------------------------------
    // (a) a value known before a construct and reassigned in its body
    // ------------------------------------------------------------------------------
    {
        IRModule m = constFold({"vufloat x 1", "illuminance P #!L1 #!L2", "#!L1:", "mulff y x 2", "vufloat x 5", "#!L2:", "endilluminance", "addff z x 1"});
        CHECK("(a) illuminance: y = x * 2 inside keeps its multiplication", kept(m, "y", "mulff"));
        CHECK("(a) illuminance: z = x + 1 after the loop keeps its addition", kept(m, "z", "addff"));
    }
    {
        IRModule m = constFold({"vufloat x 1", "illuminate P #!L1", "mulff y x 2", "vufloat x 5", "#!L1:", "endilluminate", "addff z x 1"});
        CHECK("(a) illuminate: y = x * 2 inside keeps its multiplication", kept(m, "y", "mulff"));
        CHECK("(a) illuminate: z = x + 1 after the block keeps its addition", kept(m, "z", "addff"));
    }
    {
        IRModule m = constFold({"vufloat x 1", "solar a b #!L1", "mulff y x 2", "vufloat x 5", "#!L1:", "endsolar", "addff z x 1"});
        CHECK("(a) solar: y = x * 2 inside keeps its multiplication", kept(m, "y", "mulff"));
        CHECK("(a) solar: z = x + 1 after the block keeps its addition", kept(m, "z", "addff"));
    }

    // ------------------------------------------------------------------------------
    // (c) a value a builtin writes through an operand is not a known constant after the call
    // ------------------------------------------------------------------------------
    {
        // float d = 0; lightsource("x", d); if (d < 1) ... 1 - d
        IRModule m = constFold({"vufloat d 0", "lightsource (\"f=SF\") t0 \"x\" d", "flt c d 1", "subff u 1 d"});
        CHECK("(c) lightsource: d < 1 keeps its comparison", kept(m, "c", "flt"));
        CHECK("(c) lightsource: 1 - d keeps its subtraction", kept(m, "u", "subff"));
    }
    {
        IRModule m = constFold({"vufloat d 0", "attribute (\"f=SF\") t0 \"user:foo\" d", "flt c d 1", "subff u 1 d"});
        CHECK("(c) attribute: d < 1 keeps its comparison", kept(m, "c", "flt"));
        CHECK("(c) attribute: 1 - d keeps its subtraction", kept(m, "u", "subff"));
    }
    {
        // gatherHeader: [category, P, N, sampleCone, samples, name0, value0, ...]; the value is operand 6
        IRModule m = constFold({"vufloat d 0", "gatherHeader cat P N cone smp \"ray:length\" d", "gather #!L1", "#!L1:", "gatherElse #!L2", "#!L2:", "gatherEnd #!L0", "flt c d 1", "subff u 1 d"});
        CHECK("(c) gatherHeader value operand: d < 1 keeps its comparison", kept(m, "c", "flt"));
        CHECK("(c) gatherHeader value operand: 1 - d keeps its subtraction", kept(m, "u", "subff"));
    }
    {
        // occlusion: [P, N, samples, name0, value0, ...]; the value is operand 4
        IRModule m = constFold({"vufloat d 0", "occlusion (\"f=pnfSf\") ao P N smp \"extra\" d", "flt c d 1", "subff u 1 d"});
        CHECK("(c) occlusion value operand: d < 1 keeps its comparison", kept(m, "c", "flt"));
        CHECK("(c) occlusion value operand: 1 - d keeps its subtraction", kept(m, "u", "subff"));
    }

    // ------------------------------------------------------------------------------
    // (d) gather: the body, the else part and gatherEnd are boundaries
    // ------------------------------------------------------------------------------
    {
        // a value known before gather and reassigned in its body is not folded inside, nor after
        IRModule m = constFold({"vufloat x 1", "gatherHeader cat P N cone smp \"surface:Ci\" hc", "gather #!L1", "mulff y x 2", "vufloat x 5", "#!L1:", "gatherElse #!L2", "#!L2:", "gatherEnd #!L0", "addff z x 1"});
        CHECK("(d) gather: y = x * 2 in the body keeps its multiplication", kept(m, "y", "mulff"));
        CHECK("(d) gather: z = x + 1 after gatherEnd keeps its addition (x assigned in the body)", kept(m, "z", "addff"));
    }
    {
        // a value assigned in the body only, unknown before, is not folded after gatherEnd
        IRModule m = constFold({"gatherHeader cat P N cone smp \"surface:Ci\" hc", "gather #!L1", "vufloat x 5", "#!L1:", "gatherElse #!L2", "#!L2:", "gatherEnd #!L0", "addff z x 1"});
        CHECK("(d) gather: a value assigned in the body is not folded after gatherEnd", kept(m, "z", "addff"));
    }
    {
        // a value assigned in the gatherElse part is not folded after gatherEnd
        IRModule m = constFold({"gatherHeader cat P N cone smp \"surface:Ci\" hc", "gather #!L1", "#!L1:", "gatherElse #!L2", "vufloat x 7", "#!L2:", "gatherEnd #!L0", "addff z x 1"});
        CHECK("(d) gather: a value assigned in the gatherElse part is not folded after gatherEnd", kept(m, "z", "addff"));
    }

    // ------------------------------------------------------------------------------
    // (e) a write through an operand inside a construct counts as assigned inside it
    // ------------------------------------------------------------------------------
    {
        IRModule m = constFold({"vufloat d 0", "illuminance P #!L1 #!L2", "#!L1:", "mulff a d 2", "lightsource (\"f=SF\") t0 \"x\" d", "#!L2:", "endilluminance", "flt c d 1"});
        CHECK("(e) lightsource in an illuminance body: a read of d before the call in the body is not folded", kept(m, "a", "mulff"));
        CHECK("(e) lightsource in an illuminance body: d < 1 after the loop keeps its comparison", kept(m, "c", "flt"));
    }
    {
        IRModule m = constFold({"vufloat d 0", "illuminate P #!L1", "mulff a d 2", "occlusion (\"f=pnfSf\") ao P N smp \"extra\" d", "#!L1:", "endilluminate", "flt c d 1"});
        CHECK("(e) occlusion in an illuminate body: a read of d in the body is not folded", kept(m, "a", "mulff"));
        CHECK("(e) occlusion in an illuminate body: d < 1 after the block keeps its comparison", kept(m, "c", "flt"));
    }

    // ------------------------------------------------------------------------------
    // LICM and CSE: one list of operand-written values (FR-016)
    // ------------------------------------------------------------------------------
    {
        // a pure reader of a lightsource() destination declared outside the loop stays in the loop
        IRModule m = cse({"vufloat d 0", "illuminance P #!L1 #!L2", "#!L1:", "lightsource (\"f=SF\") t0 \"x\" d", "addff y d 1", "#!L2:", "endilluminance", "return"});
        CHECK("LICM: a reader of a lightsource() destination stays in the loop", blockOf(m, "y") == "#!L1");
    }
    {
        IRModule m = cse({"vufloat d 0", "illuminance P #!L1 #!L2", "#!L1:", "gatherHeader cat P N cone smp \"ray:length\" d", "addff y d 1", "#!L2:", "endilluminance", "return"});
        CHECK("LICM: a reader of a gatherHeader value operand stays in the loop", blockOf(m, "y") == "#!L1");
    }

    // ------------------------------------------------------------------------------
    // LICM hoists, soundly (FR-026, ruling Q7, research R14). The starting pass hoists nothing: the positives
    // are red there, the negatives are green by construction and are shown able to fail by the mutation runs.
    // ------------------------------------------------------------------------------
    // Loop shapes, as the compiler writes them.
    auto illum = [](std::vector<std::string> body) {
        std::vector<std::string> code = {"illuminance P #!L1 #!L2", "#!L1:"};
        code.insert(code.end(), body.begin(), body.end());
        for (const char *l : {"#!L2:", "endilluminance", "return"})
            code.push_back(l);
        return code;
    };
    auto forLoop = [](std::vector<std::string> body) {
        std::vector<std::string> code = {"forbegin #!L1 #!L2 #!L3", "#!L1:", "flt c i n", "for c"};
        code.insert(code.end(), body.begin(), body.end());
        for (const char *l : {"#!L2:", "addff i i 1", "#!L3:", "forend", "return"})
            code.push_back(l);
        return code;
    };

    // ---- positives, one per loop kind
    {
        IRModule m = cse(illum({"mulff t p q", "mulvv y Cl t"}));
        CHECK("LICM (iv) illuminance: t = p * q is hoisted, y = Cl * t stays", hoistedOut(m, "t") && stayed(m, "y"));
    }
    {
        IRModule m = cse({"illuminate P #!L1", "mulff t p q", "mulvv y Cl t", "#!L1:", "endilluminate", "return"});
        CHECK("LICM (iv) illuminate: t = p * q is hoisted, y = Cl * t stays", hoistedOut(m, "t") && stayed(m, "y"));
    }
    {
        IRModule m = cse({"solar a b #!L1", "mulff t p q", "mulvv y Cl t", "#!L1:", "endsolar", "return"});
        CHECK("LICM (iv) solar: t = p * q is hoisted, y = Cl * t stays", hoistedOut(m, "t") && stayed(m, "y"));
    }
    {
        // a for or while loop (both are forbegin/forend): the invariant is in the body, the loop variable is not
        IRModule m = cse(forLoop({"mulff t p q", "addff s s t"}));
        CHECK("LICM (iv) for/while: t = p * q in the body is hoisted before forbegin", hoistedOut(m, "t"));
        CHECK("LICM (iv) for/while: s = s + t (self-read) stays in the loop", stayed(m, "s"));
    }
    {
        IRModule m = cse(forLoop({"mulff t i p", "addff s s t"}));
        CHECK("LICM (iv) for/while: t = i * p reads the loop variable and stays", stayed(m, "t"));
    }
    {
        // an invariant in the loop's condition block is hoisted too (the condition runs every iteration)
        std::vector<std::string> code = {"forbegin #!L1 #!L2 #!L3", "#!L1:", "mulff lim n k", "flt c i lim", "for c", "#!L2:", "addff i i 1", "#!L3:", "forend", "return"};
        IRModule m = cse(code);
        CHECK("LICM (iv) for/while: an invariant in the condition block (lim = n * k) is hoisted", hoistedOut(m, "lim"));
    }
    {
        // a chain: once a is out of the loop, b = a * r no longer reads a value the loop defines
        IRModule m = cse(illum({"mulff a p q", "mulff b a r", "addff y b Cl"}));
        CHECK("LICM (i) an invariant chain a = p * q; b = a * r is hoisted whole", hoistedOut(m, "a") && hoistedOut(m, "b"));
    }

    // ---- (i) an operand defined in the loop keeps the instruction in it
    {
        IRModule m = cse(illum({"mulvv y Cl x"}));
        CHECK("LICM (i) y = Cl * x stays (Cl is defined by every iteration)", stayed(m, "y"));
    }
    {
        IRModule m = cse(illum({"addvv y L x"}));
        CHECK("LICM (i) y = L + x stays (L is defined by every iteration)", stayed(m, "y"));
    }
    {
        IRModule m = cse(illum({"mulvv y Ol x"}));
        CHECK("LICM (i) y = Ol * x stays (Ol is defined by every iteration)", stayed(m, "y"));
    }
    {
        IRModule m = cse(illum({"lightsource (\"f=SF\") t0 \"x\" d", "addff y d 1"}));
        CHECK("LICM (i) a reader of a lightsource() destination stays (operand-written output)", stayed(m, "y"));
    }
    {
        IRModule m = cse(illum({"attribute (\"f=SF\") t0 \"user:foo\" d", "addff y d 1"}));
        CHECK("LICM (i) a reader of an attribute() destination stays (operand-written output)", stayed(m, "y"));
    }
    {
        IRModule m = cse(illum({"occlusion (\"f=pnfSf\") ao P N smp \"extra\" d", "addff y d 1"}));
        CHECK("LICM (i) a reader of an occlusion() value operand stays (operand-written output)", stayed(m, "y"));
    }
    {
        // a gather inside the loop writes its value operands on every hit
        IRModule m = cse(illum({"gatherHeader cat P N cone smp \"ray:length\" d", "gather #!L3", "#!L3:", "gatherElse #!L4", "#!L4:", "gatherEnd #!L0", "addff y d 1"}));
        CHECK("LICM (i) a reader of a gather output, in the loop that holds the gather, stays", stayed(m, "y"));
    }
    {
        // diffuse() is an ordinary builtin with the operands it is given: it reads the light globals implicitly,
        // so it is not pure, and what it defines keeps its dependents in the loop (the real code of
        // `Ci += Cl * diffuse(N) * Ka`)
        IRModule m = cse(illum({"diffuse (\"c=n\") d1 N", "mulvv y Cl d1", "mulff z d1 2"}));
        CHECK("LICM (i) diffuse(N) stays in the loop", stayed(m, "d1"));
        CHECK("LICM (i) Cl * diffuse(N) stays", stayed(m, "y"));
        CHECK("LICM (i) a pure reader of the diffuse() result stays", stayed(m, "z"));
    }
    {
        // a loop that contains a light construct defines Cl too: a read after the construct, in the for body
        std::vector<std::string> code = {"forbegin #!L1 #!L2 #!L3", "#!L1:", "flt c i n", "for c", "illuminance P #!La #!Lb", "#!La:", "#!Lb:", "endilluminance",
                                         "mulvv y Cl x", "#!L2:", "addff i i 1", "#!L3:", "forend", "return"};
        IRModule m = cse(code);
        CHECK("LICM (i) y = Cl * x after an illuminance inside a for stays (the for body defines Cl)", stayed(m, "y"));
    }

    // ---- (ii) the result
    {
        IRModule m = cse(illum({"mulff t p q", "mulff t p r", "addff y t Cl"}));
        CHECK("LICM (ii) a result defined twice in the loop stays (t = p * q; t = p * r)", stayed(m, "t"));
    }
    {
        // a read between the two definitions: hoisting the first would show the second's value from the next iteration on
        IRModule m = cse(illum({"mulff t p q", "addff y t Cl", "mulff t p r", "addff z t Cl"}));
        CHECK("LICM (ii) neither definition of a result with a read between them is hoisted", writersBeforeLoop(m, "t") == 0);
    }
    {
        IRModule m = cse(illum({"addff y t 1", "mulff t p q"}));
        CHECK("LICM (ii) a result read before its definition stays (y = t + 1; t = p * q)", stayed(m, "t"));
    }
    {
        IRModule m = cse(illum({"addff acc acc p"}));
        CHECK("LICM (ii) a result that is its own operand stays (acc = acc + p)", stayed(m, "acc"));
    }
    {
        // a read after the loop: with no light the loop never runs and t would hold the old value
        std::vector<std::string> code = illum({"mulff t p q"});
        code.insert(code.end() - 1, "addff z t 1");
        IRModule m = cse(code);
        CHECK("LICM (ii) a result read after the loop stays", stayed(m, "t"));
    }
    {
        std::vector<std::string> code = illum({"mulff t p q"});
        code.insert(code.begin(), "vufloat t 0");
        IRModule m = cse(code);
        CHECK("LICM (ii) a result assigned before the loop stays", stayed(m, "t"));
    }
    {
        IRModule m = cse(illum({"mulvv Oi p q"}));
        CHECK("LICM (ii) a global result stays (Oi is seen after the shader runs)", stayed(m, "Oi"));
    }
    {
        IRModule m = cse(illum({"mulff param_k p q"}));
        CHECK("LICM (ii) a shader parameter result stays", stayed(m, "param_k"));
    }
    {
        IRModule m = cse(illum({"mulff ghost_t p q"}));
        CHECK("LICM (ii) a result unknown to the variable table stays", stayed(m, "ghost_t"));
    }

    // ---- (iii) only pure instructions
    {
        IRModule m = cse(illum({"texture (\"c=Sf\") tx \"tex\" p"}));
        CHECK("LICM (iii) a texture call with invariant operands stays", stayed(m, "tx"));
    }
    {
        IRModule m = cse(illum({"attribute (\"f=SF\") ta \"user:foo\" dd"}));
        CHECK("LICM (iii) a message builtin with invariant operands stays (also barred by (i): its destination is an operand-written output)", stayed(m, "ta"));
    }
    {
        IRModule m = cse(illum({"random (\"f=\") rr"}));
        CHECK("LICM (iii) random() stays", stayed(m, "rr"));
    }
    {
        IRModule m = cse(illum({"setxcomp vv w"}));
        CHECK("LICM (iii) setxcomp (it reads its own result) stays", stayed(m, "vv"));
    }
    {
        IRModule m = cse(illum({"mulff t p q @cs0"}));
        CHECK("LICM (iii) an instruction with a stochastic call-site ordinal stays", stayed(m, "t"));
    }

    // ---- (iv) nesting
    {
        // invariant for both loops: out of both
        std::vector<std::string> code = {"forbegin #!L1 #!L2 #!L3", "#!L1:", "flt c i n", "for c", "illuminance P #!La #!Lb", "#!La:", "mulff t p q", "addff y t Cl", "#!Lb:", "endilluminance",
                                         "#!L2:", "addff i i 1", "#!L3:", "forend", "return"};
        IRModule m = cse(code);
        CHECK("LICM (iv) nested loops: an instruction invariant for both leaves both", hoistedOut(m, "t"));
    }
    {
        // invariant for the inner loop only: it leaves the inner loop and stays in the outer one
        std::vector<std::string> code = {"forbegin #!L1 #!L2 #!L3", "#!L1:", "flt c i n", "for c", "illuminance P #!La #!Lb", "#!La:", "mulff u i p", "addff y u Cl", "#!Lb:", "endilluminance",
                                         "#!L2:", "addff i i 1", "#!L3:", "forend", "return"};
        IRModule m = cse(code);
        const int at = flatIndex(m, "u");
        CHECK("LICM (iv) nested loops: u = i * p leaves the illuminance and stays in the for", at > loopBeginIndex(m, 0) && at < loopBeginIndex(m, 1));
    }
    {
        // a gather is a loop for what it defines, never a loop to hoist from: the instruction is in a gather body
        // inside an illuminance, so it is at depth 1 of the illuminance and stays
        IRModule m = cse(illum({"gatherHeader cat P N cone smp \"ray:length\" d", "gather #!L3", "mulff t p q", "#!L3:", "gatherElse #!L4", "#!L4:", "gatherEnd #!L0"}));
        CHECK("LICM (iv) an invariant in a gather body is not hoisted out of the illuminance around it", stayed(m, "t"));
    }

    // ---- (v) masks: an instruction under a varying if of the body is at depth 1 and stays
    {
        IRModule m = cse(illum({"vufloat tc c", "if tc #!Lx", "mulff t p q", "#!Lx:", "endif"}));
        CHECK("LICM (v) an invariant inside an if of the body stays (depth 1)", stayed(m, "t"));
    }
    {
        IRModule m = cse(illum({"vufloat tc c", "if tc #!Lx", "#!Lx:", "else #!Ly", "mulff t p q", "#!Ly:", "endif"}));
        CHECK("LICM (v) an invariant inside the else of an if of the body stays (depth 1)", stayed(m, "t"));
    }
    {
        // CSE does not reuse an expression of the destination across the call
        IRModule m = cse({"addff a d 1", "lightsource (\"f=SF\") t0 \"x\" d", "addff b d 1"});
        CHECK("CSE: an expression of a lightsource() destination is not reused across the call", kept(m, "b", "addff"));
    }
    {
        IRModule m = cse({"addff a d 1", "gatherHeader cat P N cone smp \"ray:length\" d", "addff b d 1"});
        CHECK("CSE: an expression of a gatherHeader value operand is not reused across the call", kept(m, "b", "addff"));
    }
    {
        IRModule m = cse({"addff a d 1", "occlusion (\"f=pnfSf\") ao P N smp \"extra\" d", "addff b d 1"});
        CHECK("CSE: an expression of an occlusion value operand is not reused across the call", kept(m, "b", "addff"));
    }

    // ------------------------------------------------------------------------------
    // (f) `else` is a boundary inside the same nesting level (ruling Q6, FR-025)
    // ------------------------------------------------------------------------------
    // The shapes are the `#!Code` of research R9's probes.
    const std::vector<std::string> ifElse = {"vufloat t0 c", "if t0 #!La", "vufloat y 2", "#!La:", "else #!Lb", "vufloat z 3", "#!Lb:", "endif"};
    {
        // B, the red case: x assigned after an if/else/endif, then a later if, then the use
        std::vector<std::string> code = ifElse;
        for (const char *l : {"vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"})
            code.push_back(l);
        IRModule m = constFold(code);
        CHECK("(f) B: x assigned after an if/else/endif, a later if, then w = x + 1: w folds", folded(m, "w", "2"));
    }
    {
        // B nested: a nested if/else/endif inside the first if branch
        IRModule m = constFold({"vufloat t0 c", "if t0 #!La", "vufloat y 2", "vufloat t1 e", "if t1 #!Ln", "vufloat q 1", "#!Ln:", "else #!Lm", "vufloat q 2", "#!Lm:", "endif", "#!La:",
                                "else #!Lb", "vufloat z 3", "#!Lb:", "endif", "vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"});
        CHECK("(f) B nested: the same with a nested if/else/endif in the first branch: w folds", folded(m, "w", "2"));
    }
    // Green controls of (f): shapes that fold with the old rule too (never red)
    {
        // A: x assigned before the first construct and read after it
        std::vector<std::string> code = {"vufloat x 1"};
        for (const std::string &l : ifElse)
            code.push_back(l);
        code.push_back("addff w x 1");
        IRModule m = constFold(code);
        CHECK("(f) control A: x assigned before the if/else/endif and read after it folds", folded(m, "w", "2"));
    }
    {
        // B without the else: the depth is balanced
        IRModule m = constFold({"vufloat t0 c", "if t0 #!La", "vufloat y 2", "#!La:", "endif", "vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"});
        CHECK("(f) control: B without the else folds", folded(m, "w", "2"));
    }
    {
        // C: x assigned after the construct, no later boundary
        std::vector<std::string> code = ifElse;
        code.push_back("vufloat x 1");
        code.push_back("addff w x 1");
        IRModule m = constFold(code);
        CHECK("(f) control C: x assigned after the if/else/endif with no later boundary folds", folded(m, "w", "2"));
    }
    {
        // the gather variant: x known before, written nowhere inside, folds after gatherEnd
        IRModule m = constFold({"vufloat x 1", "gatherHeader cat P N cone smp \"surface:Ci\" hc", "gather #!L1", "vufloat y 2", "#!L1:", "gatherElse #!L2", "vufloat z 3", "#!L2:", "gatherEnd #!L0", "addff w x 1"});
        CHECK("(f) gather variant: x known before, written nowhere inside, folds after gatherEnd", folded(m, "w", "2"));
    }
    {
        // the light-construct variant: a light construct followed by an if/else
        std::vector<std::string> code = {"vufloat x 1", "illuminate P #!Lw", "vufloat y 2", "#!Lw:", "endilluminate"};
        for (const std::string &l : ifElse)
            code.push_back(l);
        code.push_back("addff w x 1");
        IRModule m = constFold(code);
        CHECK("(f) light-construct variant: x known before, a light construct then an if/else, folds", folded(m, "w", "2"));
    }

    // The same two variants in the shape that can fail: x assigned AFTER the construct, then a later if, then the read. The
    // "x known before" shapes above cannot be hurt by an unbalanced depth (x is assigned at depth 0 whatever follows); these
    // are the ones the mutation runs of T050 (h) turn red (gatherElse adding 1 to the depth, an end that does not subtract).
    {
        IRModule m = constFold({"gatherHeader cat P N cone smp \"surface:Ci\" hc", "gather #!L1", "vufloat y 2", "#!L1:", "gatherElse #!L2", "vufloat z 3", "#!L2:", "gatherEnd #!L0",
                                "vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"});
        CHECK("(f) gather variant B: x assigned after the gather, a later if, then w = x + 1: w folds", folded(m, "w", "2"));
    }
    {
        IRModule m = constFold({"illuminate P #!Lw", "vufloat y 2", "#!Lw:", "endilluminate", "vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"});
        CHECK("(f) light-construct variant B: x assigned after an illuminate, a later if, then w = x + 1: w folds", folded(m, "w", "2"));
    }
    {
        IRModule m = constFold({"illuminance P #!L1 #!L2", "#!L1:", "vufloat y 2", "#!L2:", "endilluminance", "vufloat x 1", "vufloat t0 d", "if t0 #!Lc", "vufloat v 4", "#!Lc:", "endif", "addff w x 1"});
        CHECK("(f) light-construct variant B: the same after an illuminance", folded(m, "w", "2"));
    }

    // ------------------------------------------------------------------------------
    // (g) the "still never folds" half: guards that hold with the old rule too
    // ------------------------------------------------------------------------------
    {
        IRModule m = constFold({"vufloat x 1", "vufloat t0 c", "if t0 #!La", "vufloat x 2", "#!La:", "else #!Lb", "vufloat z 3", "#!Lb:", "endif", "addff w x 1"});
        CHECK("(g) x = 1; if (c) { x = 2; } else { z = 3; } w = x + 1 keeps w = x + 1", kept(m, "w", "addff"));
    }
    {
        IRModule m = constFold({"vufloat x 1", "vufloat t0 c", "if t0 #!La", "vufloat z 3", "#!La:", "else #!Lb", "vufloat x 2", "#!Lb:", "endif", "addff w x 1"});
        CHECK("(g) x = 1; if (c) { z = 3; } else { x = 2; } w = x + 1 keeps w = x + 1", kept(m, "w", "addff"));
    }
    {
        IRModule m = constFold({"vufloat x 1", "vufloat t0 c", "if t0 #!La", "vufloat x 5", "#!La:", "else #!Lb", "addff y x 1", "#!Lb:", "endif"});
        CHECK("(g) x = 1; if (c) { x = 5; } else { y = x + 1; }: y = x + 1 is not folded (the flush at else)", kept(m, "y", "addff"));
    }

    printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
