/**
 * tests/link/static_compiler_colink_compile.cpp
 *
 * Spec 043 (Link_CompilerStaticCoLink, FR-026, tasks.md T028, T063): the compiler half of the program. It includes the public
 * header RSLCompile.h and nothing of the shading engine, and compiles one source to a .rslo through orRslcCompile, which lives in
 * the STATIC archive libRSLCompile_static (Phase 1 used the archive's internal CScriptContext; Phase 2 switched it to the API).
 */
#include <cstdio>

#include "RSLCompile.h"

bool colinkCompile(const char *sourcePath, char *outPath) {
    OrRslcSessionDesc desc{};
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLC_API_VERSION;
    OrRslcSession *session = nullptr;
    if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK)
        return false;
    OrRslcInput input{};
    input.structSize = sizeof(input);
    input.kind = OR_RSLC_INPUT_PATH;
    input.path = sourcePath;
    OrRslcOutput output{};
    output.structSize = sizeof(output);
    output.kind = OR_RSLC_OUTPUT_PATH;
    output.path = outPath;
    OrRslcResult *result = nullptr;
    const OrStatus status = orRslcCompile(session, nullptr, &input, &output, &result);
    orRslcResultRelease(result);
    orRslcSessionDestroy(session);
    return status == OR_STATUS_OK;
}
