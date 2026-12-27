/**
 * tests/rsl2/test_ir_outputs.cpp
 *
 * Spec 044, Phase 9 (T136, mutation 5): Rsl2_IrOutputs, what the passes' shared definition of "writes" and "reads" answers for the instructions of a resizable array.
 * White-box: the program links the compiler's internal archive and calls irOperandOutputs() and irResultIsRead() (passes/irOutputs.h) on hand-built instructions.
 *
 * LibShader_Rsl2Passes cannot see the entry of rapop: every pass decides by whitelists of pure opcodes, no ra* opcode is in any of them, and no pass holds a fact
 * about an array variable that the entry would invalidate. The entry is still the contract a later pass relies on, so it is pinned here:
 *
 *   rapop dest array          writes `array` through an operand (its result `dest` is the popped value): irOperandOutputs lists the array, irResultIsRead is false
 *   rapush array value        keeps the array in the result slot and reads it (the header and the elements): irResultIsRead true, no operand output
 *   raresize, rareserve array length, rastore array index value, chkstore array index: the same
 *   rareset array length      defines the array in the result slot (a declaration): irResultIsRead false
 *   ralength, racapacity, raload, racmp: a result that is a definition, no operand output
 *
 * Mutation (T136, mutation 5): rapop removed from irOperandOutputs(): the first group of rows goes red.
 */

#include <cstdio>
#include <string>
#include <vector>

#include "passes/irOutputs.h"

namespace {

    int failures = 0;

#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    IRInstr make(const char *opcode, const char *result, const std::vector<const char *> &operands) {
        IRInstr i;
        i.opcode = opcode;
        i.result = result;
        for (const char *o : operands)
            i.operands.push_back(IROperand{o});
        return i;
    }

    std::string join(const std::vector<std::string> &v) {
        std::string s = "[";
        for (size_t k = 0; k < v.size(); ++k)
            s += (k ? " " : "") + v[k];
        return s + "]";
    }

    struct SRow {
            const char *opcode;
            const char *result;
            std::vector<const char *> operands;
            bool resultIsRead;
            std::vector<std::string> outputs;
    };

    void testOutputs() {
        const SRow rows[] = {
            // the array is the first operand of a pop and is written through it
            {"rapopf", "p", {"a"}, false, {"a"}},
            {"rapopv", "p", {"a"}, false, {"a"}},
            {"rapopm", "p", {"a"}, false, {"a"}},
            {"rapops", "p", {"a"}, false, {"a"}},
            // the instructions that name the array in the result slot and read it
            {"rapushf", "a", {"x"}, true, {}},
            {"rapushv", "a", {"x"}, true, {}},
            {"rapushm", "a", {"x"}, true, {}},
            {"rapushs", "a", {"x"}, true, {}},
            {"raresize", "a", {"n"}, true, {}},
#ifdef RSL2_RADEF_ROWS
            // Phase 11: raresizedef names the array in the result slot (read, as raresize) and reads the length and the default
            {"raresizedeff", "a", {"n", "d"}, true, {}},
            {"raresizedefv", "a", {"n", "d"}, true, {}},
            {"raresizedefm", "a", {"n", "d"}, true, {}},
            {"raresizedefs", "a", {"n", "d"}, true, {}},
#endif
            {"rareserve", "a", {"n"}, true, {}},
            {"rastoref", "a", {"i", "x"}, true, {}},
            {"rastorev", "a", {"i", "x"}, true, {}},
            {"rastorem", "a", {"i", "x"}, true, {}},
            {"rastores", "a", {"i", "x"}, true, {}},
            {"chkstore", "a", {"i"}, true, {}},
            // a declaration and the readers: the result is a definition
            {"rareset", "a", {"n"}, false, {}},
            {"ralength", "n", {"a"}, false, {}},
            {"racapacity", "n", {"a"}, false, {}},
            {"raloadf", "x", {"a", "i"}, false, {}},
            {"racmp", "r", {"a", "b", "-1", "-1"}, false, {}},
        };
        for (const SRow &r : rows) {
            const IRInstr i = make(r.opcode, r.result, r.operands);
            const std::vector<std::string> out = irOperandOutputs(i);
            EXPECT_MSG(out == r.outputs, "%s: irOperandOutputs is %s, want %s", r.opcode, join(out).c_str(), join(r.outputs).c_str());
            EXPECT_MSG(irResultIsRead(i) == r.resultIsRead, "%s: irResultIsRead is %d, want %d", r.opcode, (int)irResultIsRead(i), (int)r.resultIsRead);
        }
        // an instruction with no result slot filled answers false and lists nothing
        const IRInstr none = make("rapopf", "", {});
        EXPECT_MSG(irOperandOutputs(none).empty() && !irResultIsRead(none), "a rapop with no operand: %s", join(irOperandOutputs(none)).c_str());
    }

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc != 2 || std::string(argv[1]) != "outputs") {
        fprintf(stderr, "usage: test_rsl2_ir_outputs outputs\n");
        return 2;
    }
    testOutputs();
    if (failures != 0) {
        fprintf(stderr, "test_rsl2_ir_outputs: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_rsl2_ir_outputs outputs: ok\n");
    return 0;
}
