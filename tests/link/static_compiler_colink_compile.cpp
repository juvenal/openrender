/**
 * tests/link/static_compiler_colink_compile.cpp
 *
 * Spec 043 (Link_CompilerStaticCoLink, FR-026, tasks.md T028): the compiler half of the program. It includes the compiler's own
 * rslo.h and nothing of the shading engine (the two headers spell the same enumerators, gotcha 42), and compiles one source to a
 * .rslo through CScriptContext, which lives in the STATIC archive libRSLCompile_static (a Phase 2 task switches this to the
 * public orRslcCompile).
 */
#include <cstdio>

#include "rslo.h" // CScriptContext, the compiler's internal API

bool colinkCompile(const char *sourcePath, char *outPath) {
    FILE *in = fopen(sourcePath, "r");
    if (in == nullptr)
        return false;
    CScriptContext ctx; // the defaults: no suppression
    const bool ok = ctx.compile(in, outPath) != 0;
    fclose(in);
    return ok;
}
