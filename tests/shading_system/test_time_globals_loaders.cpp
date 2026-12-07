/**
 * tests/shading_system/test_time_globals_loaders.cpp
 *
 * Shading_TimeGlobalsLoaders (spec 060, Phase 7, T105; FR-023; research R5). The time globals a shader names itself, `CShader::timeGlobals` (the subset of PARAMETER_TIME,
 * PARAMETER_DTIME and PARAMETER_DPDTIME that comes from a global operand, never from a builtin row), as each loader fills it:
 *   .rslo  from the global operands of the code only: a shader that only calls shadow(), environment(), transmission() or visibility() has 0 (its usedParameters keeps the
 *          builtin's PARAMETER_TIME), one that reads time, dtime or dPdtime has that bit, one that reads time and calls shadow() has PARAMETER_TIME;
 *   .slo   from the openrender.shader.timeglobals node of the module, with the same answers (the node is what 060's oshader writes).
 * The rule for a module that has no node (written before 060, research R5) is a pure function, libshader::sloTimeGlobals() (shading/timeGlobals.h), tested on its inputs
 * in both modes: a stored mask with a time bit and no declaration of op_shadow*, op_environment*, op_transmission* or op_visibility* is an explicit reader; with one of
 * them it is taken as not reading (recompile it); a node is exact and wins.
 * One process per backend: `rslo` or `slo` (the latter only with the JIT).
 *
 * Red on the starting tree: CShader::timeGlobals and libshader::sloTimeGlobals() do not exist (a build failure).
 */
#include <cstring>

#include "contract_harness.h"
#include "case_common.h"
#include "common/rendererc.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/timeGlobals.h"

using namespace openrender::shading;

namespace {

    unsigned timeGlobalsOf(CHarness &h, const char *name, bool jit) {
        CProgrammableShaderInstance *instance = h.load(name, jit);
        CT_EXPECT(instance != nullptr);
        return instance != nullptr ? instance->parent->timeGlobals : ~0u;
    }

    unsigned usedOf(CHarness &h, const char *name, bool jit) {
        CProgrammableShaderInstance *instance = h.load(name, jit);
        return instance != nullptr ? (unsigned)instance->parent->usedParameters : 0u;
    }

    void ruleOnItsInputs() {
        const unsigned all = PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME;
        CT_EXPECT(libshader::kTimeGlobalBits == all);
        // a node is exact: its mask, whatever the stored mask and the declarations say
        CT_EXPECT(libshader::sloTimeGlobals(true, PARAMETER_TIME, PARAMETER_TIME | PARAMETER_DTIME, true) == PARAMETER_TIME);
        CT_EXPECT(libshader::sloTimeGlobals(true, 0, PARAMETER_TIME, false) == 0);
        CT_EXPECT(libshader::sloTimeGlobals(true, PARAMETER_DPDTIME | PARAMETER_N, 0, false) == PARAMETER_DPDTIME); // only the time bits of a node count
        // no node, no declaration of the four builtins: the stored mask's time bits are explicit reads
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, PARAMETER_TIME | PARAMETER_N, false) == PARAMETER_TIME);
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, all | PARAMETER_P, false) == all);
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, PARAMETER_P | PARAMETER_N, false) == 0);
        // no node, one of the four builtins declared: the time bit may be the builtin's, so the module is taken as not reading (recompile it)
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, PARAMETER_TIME, true) == 0);
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, all, true) == 0);
        CT_EXPECT(libshader::sloTimeGlobals(false, 0, 0, true) == 0);
    }

} // namespace

int main(int argc, char **argv) {
    const bool jit = argc > 1 && strcmp(argv[1], "slo") == 0;
#ifndef OPENRENDER_HAVE_LLVM
    if (jit) {
        fprintf(stderr, "no JIT in this build\n");
        return 77;
    }
#endif
    ruleOnItsInputs();

    CContractServices svc;
    // The double's table of globals has no usage markers (the renderer's declarations.cpp gives time, dtime and dPdtime theirs, and the
    // .rslo loader ORs a global operand's marker into the shader's used parameters): give those three the real ones
    for (CVariable &v : svc.table) {
        if (strcmp(v.name, "time") == 0)
            v.usageMarker = PARAMETER_TIME;
        else if (strcmp(v.name, "dtime") == 0)
            v.usageMarker = PARAMETER_DTIME;
        else if (strcmp(v.name, "dPdtime") == 0)
            v.usageMarker = PARAMETER_DPDTIME;
    }
    CRecordingSink sink;
    CDiagnosticSink *previous = installDiagnosticSink(&sink);
    {
        CHarness h(svc, 4);
        CT_EXPECT(timeGlobalsOf(h, "tg_plain", jit) == 0);
        // the four builtins carry PARAMETER_TIME in their rows, so the stored mask keeps it (the pinned bytes); the shader names no time global
        for (const char *name : {"tg_shadow_only", "tg_environment_only", "tg_transmission_only", "tg_visibility_only"}) {
            CT_EXPECT(timeGlobalsOf(h, name, jit) == 0);
            CT_EXPECT((usedOf(h, name, jit) & PARAMETER_TIME) != 0);
        }
        CT_EXPECT(timeGlobalsOf(h, "tg_reads_time", jit) == PARAMETER_TIME);
        CT_EXPECT(timeGlobalsOf(h, "tg_reads_dtime", jit) == PARAMETER_DTIME);
        CT_EXPECT(timeGlobalsOf(h, "tg_reads_dpdtime", jit) == PARAMETER_DPDTIME);
        CT_EXPECT(timeGlobalsOf(h, "tg_reads_time_and_shadow", jit) == PARAMETER_TIME);
    }
    int errors = 0;
    for (const CRecordingSink::SReport &r : sink.reports)
        errors += (r.severity >= DIAGNOSTIC_ERROR);
    CT_EXPECT(errors == 0);
    installDiagnosticSink(previous);
    return contract_test::finish();
}
