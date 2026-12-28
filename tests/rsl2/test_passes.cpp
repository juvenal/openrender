/**
 * tests/rsl2/test_passes.cpp
 *
 * Spec 044, Phase 7 (T099): the builtins of FR-018 and the DSO rows of FR-037, through the public API of RSLCompile.h. One program, one mode per ctest entry
 * (argv[1]). The values the builtins write are checked by the renders of passes_member.sl2 and passes_element.sl2 (rsl2_probe_check.cpp); this program reads the
 * object, which no render can:
 *
 *   passes   LibShader_Rsl2Passes   the void builtins (fresnel, debug, printf, setcomp, setxcomp, setycomp, setzcomp) and the builtins that write their last operand
 *                                   (surface, displacement, lightsource, textureinfo), each with a MEMBER of a struct and with an ELEMENT of an array as the operand
 *                                   (FR-018; the passes' statements are in validation.md "Pass statements"). Every source compiles with no record. An element is not a
 *                                   variable, so the compiler copies it in and writes the builtin's result back: the code of the source with the call holds as many
 *                                   element stores (chkstore*, ftoa, vtoa, mtoa, stoa) more than the code of the same source with the call replaced by `r1 = 1;` as the
 *                                   call has operands that the builtin writes (fresnel 2, setcomp 1, setxcomp 1, ..., debug and printf 0), and a MEMBER adds none (a member is
 *                                   a variable). The copy-back is not removed by the dead-code pass (the arrays are read after the call)
 *   dso      Rsl2_Malformed_dso_struct   tests/rsl2/dso/struct_op.c (environment RSL2_DSO_DIR): a whole struct passed to `float struct_op(float, float)` is one error
 *                                   naming the operand and the struct; two basic members passed to the same operand compile, as one DSO instruction; an operand whose
 *                                   declaration names a struct type, `float struct_vec(Vec)`, is not registered by the declaration parser (src/shadeop is not part of 044)
 *                                   and the call is the error of any unknown function (S10, #415)
 *
 * Phase 9 (T122): mode passes also holds modePassesResizable: the calls of push, pop, resize, reserve and an element store of a resizable array against DCE, CSE,
 * ConstFold, LICM and uniform lifting (one instruction per call, none dropped, none merged, none hoisted out of a loop; runtime-ops.md section 6).
 *
 * Phase 10 (T139, defined RSL2_P10_SLO): the 15 resizable cases also compile to `.slo` (no record), and the module holds as many calls of the op_<opcode>* functions
 * as the `.rslo` has instructions of that opcode (the passes are shared: R10; one call per instruction: runtime-ops.md section 1).
 *
 * Phase 11 (T146): mode passes_structs: the same for the `raresizedef` of a resizable array of structs (S has two leaves of float, so one call of `resize` is two
 * raresizedeff): none dropped when the array is read nowhere, none merged by CSE, none hoisted out of a loop, and the .slo (RSL2_P10_SLO) holds as many calls of
 * op_raresizedeff* as the .rslo has instructions. Red until T149.
 *
 * Usage: test_rsl2_passes <passes|passes_structs|dso>
 */

#include "api_compile.h"

#include <cstring>

#ifdef RSL2_P10_SLO
#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>
#endif

using namespace apic;

namespace {

    struct SCall {
            const char *name;
            const char *element; // the call with array elements as operands
            const char *member;  // the same call with struct members
            int stores;          // the element stores the copy-back adds
    };

    // the arrays: fa float[2], ca color[2], pa point[2], va vector[1]; the struct m: inc (vector), kr and kt (float), c (color), p (point)
    const SCall kCalls[] = {
        {"fresnel", "fresnel(va[0], vector(0, 0, 1), 1 / 1.5, fa[0], fa[1]);", "fresnel(m->inc, vector(0, 0, 1), 1 / 1.5, m->kr, m->kt);", 2},
        {"setcomp", "setcomp(ca[1], 1, 0.75);", "setcomp(m->c, 1, 0.75);", 1},
        {"setxcomp", "setxcomp(pa[1], 0.25);", "setxcomp(m->p, 0.25);", 1},
        {"setycomp", "setycomp(pa[1], 0.5);", "setycomp(m->p, 0.5);", 1},
        {"setzcomp", "setzcomp(pa[1], 0.875);", "setzcomp(m->p, 0.875);", 1},
        {"debug", "debug(fa[1]);", "debug(m->kr);", 0},
        {"printf", "printf(\"%f\\n\", fa[1]);", "printf(\"%f\\n\", m->kr);", 0},
        {"surface", "r1 = surface(\"k\", fa[0]);", "r1 = surface(\"k\", m->kr);", 1},
        {"displacement", "r1 = displacement(\"d\", fa[0]);", "r1 = displacement(\"d\", m->kr);", 1},
        {"lightsource", "r1 = lightsource(\"k\", fa[0]);", "r1 = lightsource(\"k\", m->kr);", 1},
        {"textureinfo", "r1 = textureinfo(\"none.tex\", \"exists\", fa[0]);", "r1 = textureinfo(\"none.tex\", \"exists\", m->kr);", 1},
    };

    std::string source(const std::string &call) {
        return "struct Pk {\n"
               "    vector inc = vector(0, 0, -1);\n"
               "    float kr = 0;\n"
               "    float kt = 0;\n"
               "    color c = color(0.125, 0.25, 0.5);\n"
               "    point p = point(1, 2, 3);\n"
               "};\n"
               "surface passes_probe()\n"
               "{\n"
               "    Pk m;\n"
               "    float fa[2] = {0.5, 0.5};\n"
               "    color ca[2] = {color(0, 0, 0), color(1, 1, 1)};\n"
               "    point pa[2] = {point(0, 0, 0), point(1, 1, 1)};\n"
               "    vector va[1] = {vector(0, 0, -1)};\n"
               "    float r1 = 0;\n"
               "    " +
               call + "\n"
                      "    Ci = color(r1 + fa[0] + xcomp(pa[1]) + xcomp(va[0]) + m->kr + m->kt + xcomp(m->p) + comp(m->c, 1), fa[1], 0) + ca[1];\n"
                      "    Oi = 1;\n"
                      "}\n";
    }

    size_t elementStores(const SObject &o) {
        size_t n = countOpcodes(o.code, "chkstore");
        for (const char *op : {"ftoa", "vtoa", "mtoa", "stoa"})
            n += countOpcodes(o.code, op);
        return n;
    }

    void modePasses() {
        SResult control = compileText("control.sl2", source("r1 = 1;"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(control.status == OR_STATUS_OK && control.haveObject && control.records.empty(), "control: %s", control.describe().c_str());
        if (!control.haveObject)
            return;
        const size_t base = elementStores(parse(control.object));
        for (const SCall &c : kCalls) {
            SResult e = compileText(std::string("element_") + c.name + ".sl2", source(c.element), OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(e.status == OR_STATUS_OK && e.haveObject && e.records.empty(), "%s with array elements: %s", c.name, e.describe().c_str());
            if (e.haveObject) {
                const size_t n = elementStores(parse(e.object));
                EXPECT_MSG(n == base + (size_t)c.stores, "%s with array elements: %zu element stores, want %zu (the control has %zu)", c.name, n, base + (size_t)c.stores, base);
            }
            SResult m = compileText(std::string("member_") + c.name + ".sl2", source(c.member), OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(m.status == OR_STATUS_OK && m.haveObject && m.records.empty(), "%s with struct members: %s", c.name, m.describe().c_str());
            if (m.haveObject) {
                const size_t n = elementStores(parse(m.object));
                EXPECT_MSG(n == base, "%s with struct members: %zu element stores, want %zu (a member is a variable: no copy-back)", c.name, n, base);
            }
        }
    }

    // ---- Phase 9 (T122): the passes and the instructions of a resizable array ------------------------------------------------------------------------------------
    // Each source holds calls of push, pop, resize, reserve and an element store, with the array read nowhere or only by arraylength afterwards. The object must
    // hold exactly one instruction per call (DCE does not drop it because the array is never read: the call counts as reading its first operand; CSE does not merge two
    // identical calls; ConstFold does not take a call for a constant), and an instruction written inside a loop stays inside it (LICM and uniform lifting hoist nothing
    // of a call that changes an array). The names of the opcodes are those of contracts/runtime-ops.md section 1.
    struct SResizableCase {
            const char *name;
            const char *body; // statements of the shader, after `float a[];`
            const char *opcode;
            size_t count;
            bool inLoop; // every instruction of that opcode lies between forbegin and forend
    };

    const SResizableCase kResizableCases[] = {
        {"dce_push", "push(a, 1);", "rapush", 1, false},
        {"dce_resize", "resize(a, 4);", "raresize", 1, false},
        {"dce_reserve", "reserve(a, 8);", "rareserve", 1, false},
        {"dce_store", "push(a, 1); a[0] = 3;", "rastore", 1, false},
        {"cse_push", "float x = u; push(a, x); push(a, x);", "rapush", 2, false},
        {"cse_resize", "resize(a, 4); resize(a, 4);", "raresize", 2, false},
        {"cse_reserve", "reserve(a, 8); reserve(a, 8);", "rareserve", 2, false},
        {"cse_store", "push(a, 1); a[0] = 3; a[0] = 3;", "rastore", 2, false},
        {"cse_pop", "push(a, 1); push(a, 2); float p = pop(a); float q = pop(a); Ci = p + q;", "rapop", 2, false},
        {"fold_pop", "push(a, 7); float p = pop(a); float n = arraylength(a); Ci = p + n;", "ralength", 1, false},
        {"licm_push", "uniform float i; for (i = 0; i < 3; i += 1) { push(a, 1); }", "rapush", 1, true},
        {"licm_resize", "uniform float i; for (i = 0; i < 3; i += 1) { resize(a, 2); }", "raresize", 1, true},
        {"licm_reserve", "uniform float i; for (i = 0; i < 3; i += 1) { reserve(a, 2); }", "rareserve", 1, true},
        {"licm_pop", "push(a, 1); uniform float i; float s = 0; for (i = 0; i < 1; i += 1) { s += pop(a); } Ci = s;", "rapop", 1, true},
        {"licm_store", "push(a, 1); uniform float i; for (i = 0; i < 3; i += 1) { a[0] = 2; }", "rastore", 1, true},
        {"licm_length", "uniform float i; float s = 0; for (i = 0; i < 3; i += 1) { push(a, 1); s += arraylength(a); } Ci = s;", "ralength", 1, true},
    };

    std::string resizableSource(const SResizableCase &c) {
        std::string body = c.body;
        const bool setsCi = body.find("Ci =") != std::string::npos;
        return std::string("surface passes_resizable()\n{\n    float a[];\n    ") + body + "\n" + (setsCi ? "" : "    Ci = 0;\n") + "    Oi = 1;\n}\n";
    }

    void modePassesResizable() {
        for (const SResizableCase &c : kResizableCases) {
            SResult r = compileText(std::string("resizable_") + c.name + ".sl2", resizableSource(c), OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject && r.records.empty(), "%s: %s", c.name, r.describe().c_str());
            if (!r.haveObject)
                continue;
            const SObject o = parse(r.object);
            const size_t n = countOpcodes(o.code, c.opcode);
            EXPECT_MSG(n == c.count, "%s: %zu instructions of %s, want %zu", c.name, n, c.opcode, c.count);
            if (c.inLoop) {
                bool inside = false;
                size_t insideCount = 0;
                for (const std::string &line : o.code) {
                    if (line.compare(0, 8, "forbegin") == 0)
                        inside = true;
                    else if (line.compare(0, 6, "forend") == 0)
                        inside = false;
                    else if (inside && opcodeOf(line).compare(0, strlen(c.opcode), c.opcode) == 0)
                        ++insideCount;
                }
                EXPECT_MSG(insideCount == c.count, "%s: %zu of the %zu %s instructions are inside the loop (a call that changes an array is not hoisted)", c.name, insideCount, c.count, c.opcode);
            }
        }
    }

#ifdef RSL2_P10_SLO
    // the calls in the module of a function whose name begins with `prefix` (the declarations are not counted)
    bool countCalls(const std::string &bytes, const std::string &prefix, size_t &count, std::string &why) {
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getMemBuffer(bytes, "module.slo", false);
        auto module = llvm::parseBitcodeFile(buffer->getMemBufferRef(), context);
        if (!module) {
            why = "the .slo is not bitcode";
            llvm::consumeError(module.takeError());
            return false;
        }
        count = 0;
        for (const llvm::Function &f : **module)
            for (const llvm::BasicBlock &b : f)
                for (const llvm::Instruction &i : b)
                    if (const auto *call = llvm::dyn_cast<llvm::CallBase>(&i))
                        if (const llvm::Function *callee = call->getCalledFunction())
                            if (callee->getName().str().compare(0, prefix.size(), prefix) == 0)
                                ++count;
        return true;
    }

    void modePassesResizableSlo() {
        for (const SResizableCase &c : kResizableCases) {
            const std::string text = resizableSource(c);
            SResult rslo = compileText(std::string("resizable_") + c.name + ".sl2", text, OR_RSLC_LANGUAGE_RSL2);
            SResult slo = compile(std::string("resizable_") + c.name + ".sl2", &text, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO, includeDirs());
            EXPECT_MSG(slo.status == OR_STATUS_OK && slo.haveObject && slo.records.empty(), "%s (.slo): %s", c.name, slo.describe().c_str());
            if (!slo.haveObject || !rslo.haveObject)
                continue;
            const size_t want = countOpcodes(parse(rslo.object).code, c.opcode);
            EXPECT_MSG(want == c.count, "%s: %zu instructions of %s in the .rslo, want %zu", c.name, want, c.opcode, c.count);
            size_t calls = 0;
            std::string why;
            const bool ok = countCalls(slo.object, std::string("op_") + c.opcode, calls, why);
            EXPECT_MSG(ok, "%s (.slo): %s", c.name, why.c_str());
            if (ok)
                EXPECT_MSG(calls == want, "%s (.slo): %zu calls of op_%s*, the .rslo has %zu instructions of %s", c.name, calls, c.opcode, want, c.opcode);
        }
    }
#endif

    // ---- Phase 11 (T146): the raresizedef of a resizable array of structs against the passes ---------------------------------------------------------------------
    const SResizableCase kStructResizableCases[] = {
        {"dce_resizedef", "resize(a, 4);", "raresizedeff", 2, false},
        {"cse_resizedef", "resize(a, 4); resize(a, 4);", "raresizedeff", 4, false},
        {"licm_resizedef", "uniform float i; for (i = 0; i < 3; i += 1) { resize(a, 2); }", "raresizedeff", 2, true},
        {"dce_push_struct", "S e; push(a, e);", "rapushf", 2, false},
        {"licm_declared_in_loop", "uniform float i; for (i = 0; i < 3; i += 1) { S d[]; resize(d, 1); }", "raresizedeff", 2, true},
    };

    std::string structResizableSource(const SResizableCase &c) {
        return std::string("struct S { float x = 1; float b[2] = {3, 4}; };\nsurface passes_struct_resizable()\n{\n    S a[];\n    ") + c.body + "\n    Ci = 0;\n    Oi = 1;\n}\n";
    }

    void modePassesStructs() {
        for (const SResizableCase &c : kStructResizableCases) {
            const std::string text = structResizableSource(c);
            SResult r = compileText(std::string("struct_resizable_") + c.name + ".sl2", text, OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject && r.records.empty(), "%s: %s", c.name, r.describe().c_str());
            if (!r.haveObject)
                continue;
            const SObject o = parse(r.object);
            const size_t n = countOpcodes(o.code, c.opcode);
            EXPECT_MSG(n == c.count, "%s: %zu instructions of %s, want %zu", c.name, n, c.opcode, c.count);
            if (c.inLoop) {
                bool inside = false;
                size_t insideCount = 0;
                for (const std::string &line : o.code) {
                    if (line.compare(0, 8, "forbegin") == 0)
                        inside = true;
                    else if (line.compare(0, 6, "forend") == 0)
                        inside = false;
                    else if (inside && opcodeOf(line).compare(0, strlen(c.opcode), c.opcode) == 0)
                        ++insideCount;
                }
                EXPECT_MSG(insideCount == c.count, "%s: %zu of the %zu %s instructions are inside the loop", c.name, insideCount, c.count, c.opcode);
            }
#ifdef RSL2_P10_SLO
            SResult slo = compile(std::string("struct_resizable_") + c.name + ".sl2", &text, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO, includeDirs());
            EXPECT_MSG(slo.status == OR_STATUS_OK && slo.haveObject && slo.records.empty(), "%s (.slo): %s", c.name, slo.describe().c_str());
            if (slo.haveObject) {
                size_t calls = 0;
                std::string why;
                const bool ok = countCalls(slo.object, std::string("op_") + c.opcode, calls, why);
                EXPECT_MSG(ok, "%s (.slo): %s", c.name, why.c_str());
                if (ok)
                    EXPECT_MSG(calls == n, "%s (.slo): %zu calls of op_%s*, the .rslo has %zu instructions", c.name, calls, c.opcode, n);
            }
#endif
        }
    }

    void modeDso() {
        const std::vector<std::string> shadeops = {envOrDie("RSL2_DSO_DIR")};
        auto build = [&](const char *file) { return compile(probeSource(std::string("malformed/") + file + ".sl2"), nullptr, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_RSLO, includeDirs(), shadeops); };

        // a whole struct passed to an operand: one error, naming the operand and the struct, at the line of the call
        SResult a = build("dso_struct_arg");
        EXPECT_MSG(a.status == OR_STATUS_ERROR && !a.haveObject, "dso_struct_arg: status %d, object %d (%s)", (int)a.status, (int)a.haveObject, a.describe().c_str());
        EXPECT_MSG(a.count(OR_RSLC_SEVERITY_ERROR) == 1, "dso_struct_arg: %zu error records (%s)", a.count(OR_RSLC_SEVERITY_ERROR), a.describe().c_str());
        bool found = false;
        for (const SRecord &r : a.records)
            if (r.severity == OR_RSLC_SEVERITY_ERROR && contains(r.message, "the shadeop \"struct_op\" cannot take or return a struct: \"S\"") && r.line == 8 && contains(r.source, "dso_struct_arg.sl2"))
                found = true;
        EXPECT_MSG(found, "dso_struct_arg: no 'the shadeop \"struct_op\" cannot take or return a struct: \"S\"' at line 8; got: %s", a.describe().c_str());

        // two basic members of a struct passed to the same operand: compiles, one DSO instruction
        SResult b = build("dso_struct_member");
        EXPECT_MSG(b.status == OR_STATUS_OK && b.haveObject && b.records.empty(), "dso_struct_member: %s", b.describe().c_str());
        if (b.haveObject)
            EXPECT_MSG(countOpcodes(parse(b.object).code, "DSO") == 1, "dso_struct_member: %zu DSO instructions, want 1", countOpcodes(parse(b.object).code, "DSO"));

        // a prototype that names a struct type: the declaration is rejected by the parser, the operand does not exist
        SResult c = build("dso_struct_proto");
        EXPECT_MSG(c.status == OR_STATUS_ERROR && !c.haveObject, "dso_struct_proto: status %d, object %d (%s)", (int)c.status, (int)c.haveObject, c.describe().c_str());
        EXPECT_MSG(c.count(OR_RSLC_SEVERITY_ERROR) == 1, "dso_struct_proto: %zu error records (%s)", c.count(OR_RSLC_SEVERITY_ERROR), c.describe().c_str());
        found = false;
        for (const SRecord &r : c.records)
            if (r.severity == OR_RSLC_SEVERITY_ERROR && contains(r.message, "Function \"struct_vec\" is not found") && r.line == 8 && contains(r.source, "dso_struct_proto.sl2"))
                found = true;
        EXPECT_MSG(found, "dso_struct_proto: no 'Function \"struct_vec\" is not found' at line 8; got: %s", c.describe().c_str());
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <passes|passes_structs|dso>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "passes") {
        modePasses();
        modePassesResizable();
#ifdef RSL2_P10_SLO
        modePassesResizableSlo();
#endif
    }
    else if (mode == "passes_structs")
        modePassesStructs();
    else if (mode == "dso")
        modeDso();
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("%s: ok\n", mode.c_str());
    return 0;
}
