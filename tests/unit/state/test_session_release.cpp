/**
 * Project: openRender
 *
 * File: test_session_release.cpp
 *
 * Description:
 *   GitHub #295: a session releases the world's default surface before RiEnd's end-of-session check.
 *   RiWorldBegin binds the default surface when the scene names no Surface, and keeps one more reference to it
 *   in CRendererContext::worldDefaultSurface (spec 035, the substitute a Bxdf takes). CStats::check() runs inside
 *   ~CRendererContext, through CRenderer::endRenderer(), and in a Debug build asserts that no transform or shader
 *   instance is alive; the member was only released after that, when the context's members are destroyed. A count
 *   after RiEnd returns would pass (the member is gone by then) and a Release build has no assert, so the test
 *   watches the instance die instead: the test's own shader backend ("tst", registered before RiBegin) supplies
 *   "defaultsurface", RiWorldBegin binds its instance, and the instance's destructor records whether
 *   CRenderer::shadingSystem still exists. endRenderer() deletes the shading system (shutdownFiles()) before it
 *   checks, so an instance that dies after the check dies with no shading system. The destructor touches nothing
 *   else: on the unfixed code the instance outlives its CShader description.
 *
 *   One session per process, the case is the first argument.
 *     plain        WorldBegin/WorldEnd: the backend is asked once, the instance dies with the shading system alive
 *     no_world     no WorldBegin: the backend is never asked (passes on the unfixed code)
 *     two_frames   two frames: two instances, both die with the shading system alive
 *     user_surface a Surface bound before WorldBegin: no default surface is bound, the backend is never asked
 *                  (passes on the unfixed code)
 *     bxdf         a Bxdf bound before WorldBegin takes the default surface as its substitute: one instance, same rule
 *   The test fails when the backend was not asked the number of times the case expects, or when an instance did not
 *   die before RiEnd returned, so it cannot pass without the instance having come through RiWorldBegin.
 *   Each frame declares a display that refuses to open, so nothing renders.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <atomic>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "../../support/scopedTempDir.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "renderer.h"
#include "ri.h"

namespace {

    struct SLog {
            std::atomic<int> loads{0};            // "defaultsurface" descriptions the backend was asked for
            std::atomic<int> instances{0};        // instances it made
            std::atomic<int> destroyed{0};        // instances destroyed
            std::atomic<int> diedWithSystem{0};   // ... while CRenderer::shadingSystem existed
            std::atomic<int> diedWithoutSystem{0};
    };
    SLog probeLog;

    class CProbeInstance : public CShaderInstance {
        public:
            CProbeInstance(const CShader *d, CAttributes *a, CXform *x) : CShaderInstance(a, x), desc(d), watched(strcmp(d->name, "defaultsurface") == 0) {
                if (watched)
                    ++probeLog.instances;
            }
            // Touches nothing but the log and the shading system's address: on the unfixed code the instance outlives its
            // description (the shading system owns it), so desc is not read here
            ~CProbeInstance() override {
                if (!watched)
                    return;
                ++probeLog.destroyed;
                if (CRenderer::shadingSystem != nullptr)
                    ++probeLog.diedWithSystem;
                else
                    ++probeLog.diedWithoutSystem;
            }
            void illuminate(CShadingContext *, float **) override {}
            void execute(CShadingContext *, float **) override {}
            void setParameters(int, const char **, const void **) override {}
            int getParameter(const char *, void *, CVariable **, int *) override { return FALSE; }
            unsigned int requiredParameters() override { return 0; }
            const char *getName() override { return desc->name; }
            float **prepare(CMemPage *&, float **, int) override { return nullptr; }
            const CShader *shaderDescription() const override { return desc; }

        private:
            const CShader *desc;
            const bool watched; // the world's default surface; any other shader of the backend (the user's Surface) is not counted
    };

    class CProbeBackend : public IShaderBackend {
        public:
            const char *key() const override { return "tst"; }
            const char *extension() const override { return "tst"; }
            CShader *load(const char *shaderName, const char *path) const override {
                std::ifstream f(path);
                if (!f.good())
                    return nullptr;
                if (strcmp(shaderName, "defaultsurface") == 0)
                    ++probeLog.loads;
                CShader *desc = new CShader(shaderName);
                desc->type = SL_SURFACE;
                desc->backend = this;
                return desc;
            }
            CShaderInstance *instantiate(CShader *desc, CAttributes *attributes, CXform *xform) const override { return new CProbeInstance(desc, attributes, xform); }
            void initialise(CShaderInstance &) const override {}
            void execute(CShadingContext &, CShaderInstance &, float **) const override {}
    };

    void *refuseDisplayStart(const char *, int, int, int, const char *, RtDisplayParameterFunction) { return NULL; }
    int unusedDisplayData(void *, int, int, int, int, float *) { return RI_FALSE; }
    void unusedDisplayFinish(void *) {}

    void display() { RiCustomDisplay("session-release-no-frame", RI_RGBA, refuseDisplayStart, unusedDisplayData, unusedDisplayFinish, RI_NULL); }

    void frame(int number) {
        RiFrameBegin(number);
        display();
        RiWorldBegin();
        RiWorldEnd();
        RiFrameEnd();
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    int expected; // instances the backend must have made through RiWorldBegin
    if (which == "plain" || which == "bxdf")
        expected = 1;
    else if (which == "two_frames")
        expected = 2;
    else if (which == "no_world" || which == "user_surface")
        expected = 0;
    else {
        fprintf(stderr, "usage: test_session_release plain|no_world|two_frames|user_surface|bxdf\n");
        return 2;
    }

    // The backend supplies "defaultsurface" from a directory of its own, ahead of the shipped shaders
    ScopedTempDir scratch("session_release");
    for (const char *name : {"defaultsurface", "usersurface"}) {
        std::ofstream f(scratch.path() + "/" + name + ".tst");
        f << name << "\n";
    }
    CProbeBackend backend;
    registerShaderBackend(&backend, 5);

    // The shader path is the backend's directory alone: the default format (rslo) is tried first for every name, so a shipped
    // defaultsurface.rslo on the path would win over the backend's. defaultlight is then not found (reported, not fatal)
    const std::string searchPath = scratch.path();
    RtString path = const_cast<RtString>(searchPath.c_str());

    RiBegin(RI_NULL);
    RiOption((RtToken) "searchpath", (RtToken) "shader", &path, RI_NULL);
    if (which == "plain") {
        display();
        RiWorldBegin();
        RiWorldEnd();
    }
    else if (which == "two_frames") {
        frame(1);
        frame(2);
    }
    else if (which == "user_surface") {
        RiSurface("usersurface", RI_NULL);
        display();
        RiWorldBegin();
        RiWorldEnd();
    }
    else if (which == "bxdf") {
        RiBxdf("diffuse", "b", RI_NULL);
        display();
        RiWorldBegin();
        RiWorldEnd();
    }
    RiEnd();
    unregisterShaderBackend("tst");

    int failed = 0;
    if (probeLog.instances != expected) {
        printf("FAILED (%s): the backend made %d default-surface instance(s) through RiWorldBegin, expected %d\n", which.c_str(), probeLog.instances.load(), expected);
        failed = 1;
    }
    if (probeLog.destroyed != probeLog.instances) {
        printf("FAILED (%s): %d of %d instance(s) were still alive when RiEnd returned\n", which.c_str(), probeLog.instances - probeLog.destroyed, probeLog.instances.load());
        failed = 1;
    }
    if (probeLog.diedWithoutSystem != 0) {
        printf("FAILED (%s): %d instance(s) died after endRenderer() had deleted the shading system, so after its end-of-session check\n", which.c_str(),
               probeLog.diedWithoutSystem.load());
        failed = 1;
    }
    if (failed == 0)
        printf("PASSED (%s): %d instance(s), each released before the end-of-session check\n", which.c_str(), probeLog.instances.load());
    return failed;
}
