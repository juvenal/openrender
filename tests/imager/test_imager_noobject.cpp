/**
 * tests/imager/test_imager_noobject.cpp
 *
 * GitHub #146: an imager runs with no shaded object, so a builtin that reads the object's attribute set (occlusion(),
 * indirectdiffuse(), gather(), photonmap() with no "estimator", calculatenormal()) must take the attribute defaults, not
 * dereference a null set. The imager must also give the state a vertex count (numRealVertices), which the .slo entry
 * points of occlusion(), indirectdiffuse(), photonmap() and gather() test before they do anything.
 *
 * Usage: test_imager_noobject <shader name> <rslo|slo>
 * Runs CImagerExecutor::execute on a 4 x 2 chunk with the named imager of tests/imager/shaders (ni_<name>) and checks that
 * every result is finite. ni_occlusion and ni_indirect preset their result: they must overwrite it.
 *
 * Run: ctest -L no_object --output-on-failure
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ri/core/shader.h"
#include "ri/parse/ri.h"
#include "ri/render/imager.h"
#include "ri/render/renderer.h"
#include "ri/render/rendererContext.h"

static int g_failed = 0;

#define EXPECT_TRUE(expr)                                                      \
    do {                                                                       \
        if (!(expr)) {                                                         \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", #expr, __FILE__, __LINE__); \
            g_failed++;                                                        \
        }                                                                      \
    } while (0)

static const int SAMPLE_STRIDE = 5; // r g b alpha z

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <shader> <rslo|slo>\n", argv[0]);
        return 1;
    }
    const char *shaderName = argv[1];
    const bool presets = strcmp(shaderName, "ni_occlusion") == 0 || strcmp(shaderName, "ni_indirect") == 0;

    RiBegin(RI_NULL);
    RtString format = const_cast<RtString>(argv[2]);
    RiOption((RtToken) "shaderformat", (RtToken) "default", &format, RI_NULL);

    CShaderInstance *shader = CRenderer::context->getShader(shaderName, SL_IMAGER, 0, nullptr, nullptr);
    if (shader == nullptr) {
        fprintf(stderr, "cannot load imager %s (%s)\n", shaderName, argv[2]);
        RiEnd();
        return 1;
    }
    RiWorldBegin();

    const int width = 4, height = 2;
    float pixels[8 * SAMPLE_STRIDE];
    for (int i = 0; i < width * height; i++) {
        pixels[i * SAMPLE_STRIDE + 0] = 0;
        pixels[i * SAMPLE_STRIDE + 1] = 0;
        pixels[i * SAMPLE_STRIDE + 2] = 0;
        pixels[i * SAMPLE_STRIDE + 3] = 0;
        pixels[i * SAMPLE_STRIDE + 4] = 0;
    }

    CImagerExecutor ex;
    ex.execute(*shader, 0, 0, width, height, pixels, SAMPLE_STRIDE);

    for (int i = 0; i < width * height; i++) {
        for (int c = 0; c < 3; c++) {
            const float v = pixels[i * SAMPLE_STRIDE + c];
            EXPECT_TRUE(std::isfinite(v));
            if (presets)
                EXPECT_TRUE(fabsf(v - 0.7f) > 1e-6f); // the call ran and wrote its answer over the preset 0.7
        }
    }
    printf("  %s (%s): %s\n", shaderName, argv[2], g_failed == 0 ? "ok" : "FAILED");

    shader->detach();
    RiWorldEnd();
    RiEnd();
    return g_failed > 0 ? 1 : 0;
}
