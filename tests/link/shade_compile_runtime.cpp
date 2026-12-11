// tests/link/shade_compile_runtime.cpp
//
// Spec 052 (Link_ShadeCompileRuntime, FR-003, SC-008; tasks.md T098): a program that links libRSLCompile and libRSLShade and calls BOTH: it
// compiles a shader in memory, loads the object through the runtime library and runs one point. Under --as-needed a program that referenced
// nothing of a library would lose it from NEEDED, so the checker (check_shade_compile_runtime.cmake) first runs this program (it must succeed)
// and then reads the dependencies. Exit 0 only if the compile, the load and the run worked and the colour is the one the source writes.
//
//   shade_compile_runtime
#include <cstdio>
#include <cstring>

#include "RSLCompile.h"
#include "RSLShade.h"

int main() {
    static const char source[] = "surface link_probe()\n{\n    Ci = color(0.25, 0.5, 0.75);\n    Oi = color(1, 1, 1);\n}\n";

    OrRslcSessionDesc cdesc;
    memset(&cdesc, 0, sizeof(cdesc));
    cdesc.structSize = sizeof(cdesc);
    cdesc.apiVersion = OR_RSLC_API_VERSION;
    OrRslcSession *compiler = nullptr;
    if (orRslcSessionCreate(&cdesc, &compiler) != OR_STATUS_OK) {
        fprintf(stderr, "the compiler session was not created\n");
        return 1;
    }
    OrRslcInput in;
    memset(&in, 0, sizeof(in));
    in.structSize = sizeof(in);
    in.kind = OR_RSLC_INPUT_MEMORY;
    in.data = source;
    in.size = sizeof(source) - 1;
    in.name = "link_probe";
    OrRslcResult *compiled = nullptr;
    if (orRslcCompile(compiler, nullptr, &in, nullptr, &compiled) != OR_STATUS_OK) {
        fprintf(stderr, "the compile failed\n");
        return 1;
    }
    const void *bytes = nullptr;
    size_t size = 0;
    if (orRslcResultObject(compiled, &bytes, &size) != OR_STATUS_OK || bytes == nullptr || size == 0) {
        fprintf(stderr, "no object\n");
        return 1;
    }

    OrRslsSessionDesc sdesc;
    memset(&sdesc, 0, sizeof(sdesc));
    sdesc.structSize = sizeof(sdesc);
    sdesc.apiVersion = OR_RSLS_API_VERSION;
    OrRslsSession *session = nullptr;
    if (orRslsSessionCreate(&sdesc, &session, nullptr) != OR_STATUS_OK) {
        fprintf(stderr, "the runtime session was not created\n");
        return 1;
    }
    OrRslsShader *shader = nullptr;
    if (orRslsShaderLoadMemory(session, "link_probe", bytes, size, OR_RSLS_FORMAT_RSLO, &shader, nullptr) != OR_STATUS_OK) {
        fprintf(stderr, "the load failed\n");
        return 1;
    }
    OrRslsInstance *instance = nullptr;
    if (orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &instance, nullptr) != OR_STATUS_OK) {
        fprintf(stderr, "the instance was not created\n");
        return 1;
    }

    float P[3] = {0, 0, 2};
    OrRslsBatch batch;
    memset(&batch, 0, sizeof(batch));
    batch.structSize = sizeof(batch);
    batch.shape = OR_RSLS_SHAPE_POINTS;
    batch.numPoints = 1;
    batch.gridU = 1;
    batch.gridV = 1;
    batch.P.data = P;
    batch.P.stride = 3;
    float ci[3] = {-1, -1, -1}, oi[3] = {-1, -1, -1};
    OrRslsOutputs outputs;
    memset(&outputs, 0, sizeof(outputs));
    outputs.structSize = sizeof(outputs);
    outputs.Ci = ci;
    outputs.Oi = oi;
    OrRslsEvaluation what;
    memset(&what, 0, sizeof(what));
    what.structSize = sizeof(what);
    what.surface = instance;
    if (orRslsEvaluate(session, &what, &batch, &outputs, nullptr) != OR_STATUS_OK) {
        fprintf(stderr, "the evaluation failed\n");
        return 1;
    }
    const bool ok = ci[0] == 0.25f && ci[1] == 0.5f && ci[2] == 0.75f && oi[0] == 1.0f && oi[1] == 1.0f && oi[2] == 1.0f;
    orRslsInstanceRelease(instance);
    orRslsShaderRelease(shader);
    orRslsSessionDestroy(session);
    orRslcResultRelease(compiled);
    orRslcSessionDestroy(compiler);
    if (!ok) {
        fprintf(stderr, "Ci is (%g, %g, %g), Oi (%g, %g, %g)\n", ci[0], ci[1], ci[2], oi[0], oi[1], oi[2]);
        return 1;
    }
    return 0;
}
