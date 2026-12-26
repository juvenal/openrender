/**
 * tests/rsl2/test_jit_symbols.cpp
 *
 * Spec 044, Phase 5 (T067 to T074): Rsl2_JitSymbols. The 17 functions the JIT's code calls for the whole-array and checked-access opcodes
 * (contracts/runtime-ops.md section 1) are found by the JIT the way every other op_* function is (gotcha 3): by a search of the process's loaded images,
 * with no retention hook. For each name:
 *
 *   - the program names it as an extern "C" function, so a name `libRSLRuntime` does not export is a link error;
 *   - the search of the whole process (dlsym over RTLD_DEFAULT, what LLVM's DynamicLibrary does for the JIT's symbols) answers an address;
 *   - the two addresses are the same function.
 *
 * `chkindex` is only reached by this test in this phase (no RSL 2.0 source of the phase emits it: the combined index of a later phase); the other
 * sixteen are also run, by the `.slo` probes of Rsl2_array_* and Rsl2_array_types.
 *
 * The signatures are not checked here; a call with the wrong arguments reads garbage and the probes' hand-computed values fail.
 *
 * Red on the tree before T070: the functions do not exist, so the program does not link.
 */

#include <dlfcn.h>

#include <cstdio>

extern "C" {
void op_acmpf();
void op_acmpm();
void op_acmps();
void op_acmpv();
void op_acopyf();
void op_acopym();
void op_acopys();
void op_acopyv();
void op_chkindex();
void op_chkloadf();
void op_chkloadm();
void op_chkloads();
void op_chkloadv();
void op_chkstoref();
void op_chkstorem();
void op_chkstores();
void op_chkstorev();
}

namespace {
    struct SSymbol {
            const char *name;
            void (*address)();
    };

    const SSymbol kSymbols[] = {
        {"op_acmpf", &op_acmpf},
        {"op_acmpm", &op_acmpm},
        {"op_acmps", &op_acmps},
        {"op_acmpv", &op_acmpv},
        {"op_acopyf", &op_acopyf},
        {"op_acopym", &op_acopym},
        {"op_acopys", &op_acopys},
        {"op_acopyv", &op_acopyv},
        {"op_chkindex", &op_chkindex},
        {"op_chkloadf", &op_chkloadf},
        {"op_chkloadm", &op_chkloadm},
        {"op_chkloads", &op_chkloads},
        {"op_chkloadv", &op_chkloadv},
        {"op_chkstoref", &op_chkstoref},
        {"op_chkstorem", &op_chkstorem},
        {"op_chkstores", &op_chkstores},
        {"op_chkstorev", &op_chkstorev},
    };
} // namespace

int main() {
    int failures = 0;
    for (const SSymbol &s : kSymbols) {
        void *found = dlsym(RTLD_DEFAULT, s.name);
        if (found == nullptr) {
            printf("  %s: not found by a search of the process  FAIL\n", s.name);
            ++failures;
        }
        else if (found != reinterpret_cast<void *>(s.address)) {
            printf("  %s: the search finds another function than the one linked  FAIL\n", s.name);
            ++failures;
        }
    }
    printf("%d of %zu symbols resolved\n", (int)(sizeof(kSymbols) / sizeof(kSymbols[0])) - failures, sizeof(kSymbols) / sizeof(kSymbols[0]));
    return failures == 0 ? 0 : 1;
}
