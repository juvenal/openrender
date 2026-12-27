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
 *
 * Phase 10 (T139; defined RSL2_RA_SYMBOLS): the 37 functions of the resizable-array opcodes (contracts/runtime-ops.md section 1: rareset, raresize, rareserve,
 * ralength, racapacity and the eight families rapush, rapop, raload, rastore, racopy, rafill, radrain and racmp in four flavours) join the list, with the same three
 * checks. Red on the tree before T141: the functions do not exist, so the program does not link.
 *
 * Phase 11 (T146; defined RSL2_RADEF_SYMBOLS): the four functions of raresizedef{f,v,m,s} (runtime-ops.md section 1) join the list. Red on the tree before T149: the
 * functions do not exist, so the program does not link.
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
#ifdef RSL2_RA_SYMBOLS
void op_racapacity();
void op_racmpf();
void op_racmpm();
void op_racmps();
void op_racmpv();
void op_racopyf();
void op_racopym();
void op_racopys();
void op_racopyv();
void op_radrainf();
void op_radrainm();
void op_radrains();
void op_radrainv();
void op_rafillf();
void op_rafillm();
void op_rafills();
void op_rafillv();
void op_ralength();
void op_raloadf();
void op_raloadm();
void op_raloads();
void op_raloadv();
void op_rapopf();
void op_rapopm();
void op_rapops();
void op_rapopv();
void op_rapushf();
void op_rapushm();
void op_rapushs();
void op_rapushv();
void op_rareserve();
void op_rareset();
void op_raresize();
void op_rastoref();
void op_rastorem();
void op_rastores();
void op_rastorev();
#endif
#ifdef RSL2_RADEF_SYMBOLS
void op_raresizedeff();
void op_raresizedefm();
void op_raresizedefs();
void op_raresizedefv();
#endif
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
#ifdef RSL2_RA_SYMBOLS
        {"op_racapacity", &op_racapacity},
        {"op_racmpf", &op_racmpf},
        {"op_racmpm", &op_racmpm},
        {"op_racmps", &op_racmps},
        {"op_racmpv", &op_racmpv},
        {"op_racopyf", &op_racopyf},
        {"op_racopym", &op_racopym},
        {"op_racopys", &op_racopys},
        {"op_racopyv", &op_racopyv},
        {"op_radrainf", &op_radrainf},
        {"op_radrainm", &op_radrainm},
        {"op_radrains", &op_radrains},
        {"op_radrainv", &op_radrainv},
        {"op_rafillf", &op_rafillf},
        {"op_rafillm", &op_rafillm},
        {"op_rafills", &op_rafills},
        {"op_rafillv", &op_rafillv},
        {"op_ralength", &op_ralength},
        {"op_raloadf", &op_raloadf},
        {"op_raloadm", &op_raloadm},
        {"op_raloads", &op_raloads},
        {"op_raloadv", &op_raloadv},
        {"op_rapopf", &op_rapopf},
        {"op_rapopm", &op_rapopm},
        {"op_rapops", &op_rapops},
        {"op_rapopv", &op_rapopv},
        {"op_rapushf", &op_rapushf},
        {"op_rapushm", &op_rapushm},
        {"op_rapushs", &op_rapushs},
        {"op_rapushv", &op_rapushv},
        {"op_rareserve", &op_rareserve},
        {"op_rareset", &op_rareset},
        {"op_raresize", &op_raresize},
        {"op_rastoref", &op_rastoref},
        {"op_rastorem", &op_rastorem},
        {"op_rastores", &op_rastores},
        {"op_rastorev", &op_rastorev},
#endif
#ifdef RSL2_RADEF_SYMBOLS
        {"op_raresizedeff", &op_raresizedeff},
        {"op_raresizedefm", &op_raresizedefm},
        {"op_raresizedefs", &op_raresizedefs},
        {"op_raresizedefv", &op_raresizedefv},
#endif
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
