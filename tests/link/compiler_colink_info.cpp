/**
 * tests/link/compiler_colink_info.cpp
 *
 * Spec 043 (Link_CompilerCoLink, FR-026, tasks.md T063): a program that links libRSLCompile and libRSLInfo (the inspection library).
 * Both used to define the flex/bison "rslo*" globals; the compiler's parser is "rslc*" and private now, so the two share a process.
 * The program compiles a shipped shader path to path through the C API, then reads the object back with describeShaderFile.
 *
 *   compiler_colink_info <shader.sl> <include dir> <out.rslo>
 */
#include <cstdio>
#include <string>

#include "RSLCompile.h"
#include "libshader/include/openrender/ShaderMetadata.h"

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: compiler_colink_info <shader.sl> <include dir> <out.rslo>\n");
        return 2;
    }
    OrRslcSessionDesc desc{};
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLC_API_VERSION;
    OrRslcSession *session = nullptr;
    if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK)
        return 1;
    const char *includes[] = {argv[2]};
    OrRslcOptions options{};
    options.structSize = sizeof(options);
    options.includeDirs = includes;
    options.numIncludeDirs = 1;
    OrRslcInput input{};
    input.structSize = sizeof(input);
    input.kind = OR_RSLC_INPUT_PATH;
    input.path = argv[1];
    OrRslcOutput output{};
    output.structSize = sizeof(output);
    output.kind = OR_RSLC_OUTPUT_PATH;
    output.path = argv[3];
    OrRslcResult *result = nullptr;
    const OrStatus status = orRslcCompile(session, &options, &input, &output, &result);
    const std::string name = orRslcResultShaderName(result);
    orRslcResultRelease(result);
    orRslcSessionDestroy(session);
    if (status != OR_STATUS_OK) {
        fprintf(stderr, "compiler_colink_info: the compile failed (%d)\n", (int)status);
        return 1;
    }
    const openrender::shading::ShaderMetadata m = openrender::shading::describeShaderFile(argv[3], "rslo", nullptr);
    if (m.status != openrender::shading::EMetadataStatus::Found || m.name != name || m.typeName != "surface" || m.parameters.empty()) {
        fprintf(stderr, "compiler_colink_info: describeShaderFile did not find shader \"%s\" in %s\n", name.c_str(), argv[3]);
        return 1;
    }
    printf("compiler_colink_info: compiled %s, read back %zu parameters\n", name.c_str(), m.parameters.size());
    return 0;
}
