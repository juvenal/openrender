// Spec 052 (libRSLShade) Phase 10, the RTTI boundary (research R18 item 6; task T139). The engine's dynamic_cast and typeid on its own types run inside
// libRSLShade, on its side of the hidden-visibility boundary; a typeinfo that did not match would show only when such a cast runs on a NON-null object. This program
// runs a non-null surface instance, and a light and a scene, in both formats. WHAT IT CHECKS, exactly: every call succeeds, two runs of one surface instance give the
// same bits, and the scene's light lit the surface (a pixel is not zero). It does NOT compare with the engine's run (that is Shade_EngineParity's and
// Shade_EngineParity_Lights' job) and it does not instrument which casts ran. By reading the engine, the casts that run on a non-null object on this path are
// `typeid(*current) == typeid(T)` (shading.cpp:3641, the shading-state cache) and the `dynamic_cast<CShaderGroup *>` of shaderGroup.cpp:165; `patternNodeOf`
// (shaderRefs.h), `bxdfInstanceOf` (bxdfInstance.cpp) and closureStep.cpp:225 read slots the library never fills (it binds no Pattern, no Bxdf and runs no
// closuremode), so through this API they see an empty slot and touch no RTTI. The facade's own sources contain no dynamic_cast or typeid
// (Shade_RttiBoundary_Scan, check_rtti_scan.cmake; its mutation run gives it a fixture that has one and it must find it).
//
// Usage: rslshade_test_rtti_boundary --shaders=<test shaders> --probes=<probes>
#include "p10_support.h"

using namespace rslsp10;

int main(int argc, char **argv) {
    initFailStream();
    const std::string shaders = argValue(argc, argv, "shaders"), probes = argValue(argc, argv, "probes");
    if (shaders.empty() || probes.empty()) {
        fprintf(failStream(), "usage: rslshade_test_rtti_boundary --shaders=<dir> --probes=<dir>\n");
        return 2;
    }
    for (uint8_t fmt : formats()) {
        const std::string f = fmt == 2 ? " .slo" : " .rslo";
        OrRslsSession *session = makeSession();
        // a non-null surface instance (bound with the attributes' pattern and Bxdf slots empty: the casts read them)
        OrRslsShader *sh = loadFile(session, probePath(shaders, "rsls_surface_params", fmt), formatOf(fmt));
        EXPECT_MSG(sh != nullptr, "the shader does not load" << f);
        if (sh != nullptr) {
            OrStatus st = OR_STATUS_ERROR;
            const std::vector<float> a = surfaceRun(session, sh, true, &st);
            EXPECT_MSG(st == OR_STATUS_OK && !a.empty(), "a surface instance does not run" << f);
            // the same twice: nothing of the first run's casts changes the second
            EXPECT_MSG(sameBits(a, surfaceRun(session, sh, true)), "two runs of one instance differ" << f);
            orRslsShaderRelease(sh);
        }
        // a light run through a scene: the light path's casts on non-null instances
        OrRslsShader *lightShader = loadFile(session, probePath(probes, "rsls_light_point", fmt), formatOf(fmt));
        OrRslsShader *lit = loadFile(session, probePath(probes, "rsls_lit_order", fmt), formatOf(fmt));
        if (lightShader != nullptr && lit != nullptr) {
            OrRslsInstance *light = nullptr, *surface = nullptr;
            OrRslsScene *scene = nullptr;
            orRslsInstanceCreate(lightShader, OR_RSLS_ROLE_LIGHT, nullptr, &light, nullptr);
            orRslsInstanceCreate(lit, OR_RSLS_ROLE_SURFACE, nullptr, &surface, nullptr);
            orRslsSceneCreate(session, &scene);
            EXPECT(orRslsSceneAddLight(scene, light) == OR_STATUS_OK);
            const SBatch b = makeBatch(true);
            const OrRslsBatch cb = toBatch(b);
            std::vector<float> ci(3 * b.numPoints), oi(3 * b.numPoints);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = surface;
            w.scene = scene;
            EXPECT_MSG(orRslsEvaluate(session, &w, &cb, &out, nullptr) == OR_STATUS_OK, "a surface over a scene of a light does not run" << f);
            bool lit_ = false;
            for (float v : ci)
                lit_ = lit_ || v != 0.0f;
            EXPECT_MSG(lit_, "the scene's light lit nothing" << f);
            orRslsSceneRelease(scene);
            orRslsInstanceRelease(surface);
            orRslsInstanceRelease(light);
        }
        orRslsShaderRelease(lit);
        orRslsShaderRelease(lightShader);
        orRslsSessionDestroy(session);
    }
    return finish("rtti_boundary");
}
