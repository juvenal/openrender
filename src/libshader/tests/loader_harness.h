/**
 * src/libshader/tests/loader_harness.h
 *
 * The run half of Loader_BufferEqualsPath and Jit_BufferModules (spec 052): CHarness::runSurface with one difference. The shared
 * harness shades with no shaded attributes (its setupState passes nullptr to setShadedObject), which a shader that runs the light loop
 * (matte, plastic, wood ... every shipped surface that lights its result) dereferences. This runner gives the state the harness' own
 * attributes (no lights bound), so the loop runs over no light, the way a surface shades in a scene with no lights. Everything else is
 * the harness': the same points, the same context, the same services double.
 *
 * Include after contract_harness.h.
 */
#ifndef SRC_LIBSHADER_TESTS_LOADER_HARNESS_H
#define SRC_LIBSHADER_TESTS_LOADER_HARNESS_H

#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>

#include "contract_harness.h"

namespace loadertest {

    // Bind the instance the way ShadingSystem::bind does (the init section, inside an arena region)
    inline CProgrammableShaderInstance *bindInstance(CHarness &h, CShader *shader) {
        CProgrammableShaderInstance *instance = new CProgrammableShaderInstance(shader, h.attributes, h.xform);
        arenaBegin(globalArena);
        shader->backend->initialise(*instance);
        arenaEnd(globalArena);
        return instance;
    }

    // Run a bound surface on the harness' points and read Ci/Oi back
    inline SHarnessResult runWithAttributes(CHarness &h, CProgrammableShaderInstance *surface) {
        h.setupState();
        h.context->setShadedObject(nullptr, openrender::shading::ObjectHandle{}, h.attributes);
        CShadingState *ss = h.state();
        ss->currentShaderInstance = surface;

        CMemPage *localMemory = nullptr;
        memoryInit(localMemory);
        float **locals = surface->prepare(localMemory, ss->varying, ss->numVertices);
        h.context->execute(surface, locals);

        SHarnessResult r;
        for (int i = 0; i < h.numPoints; i++) {
            r.ci.insert(r.ci.end(), ss->varying[VARIABLE_CI] + 3 * i, ss->varying[VARIABLE_CI] + 3 * i + 3);
            r.oi.insert(r.oi.end(), ss->varying[VARIABLE_OI] + 3 * i, ss->varying[VARIABLE_OI] + 3 * i + 3);
        }

        ss->lights = nullptr;
        ss->freeLights = nullptr;
        for (int a = 0; a < NUM_ACCESSORS; a++)
            ss->locals[a] = nullptr;
        ss->currentShaderInstance = nullptr;
        h.context->setShadedObject(nullptr, openrender::shading::ObjectHandle{}, nullptr);
        memoryTini(localMemory);
        return r;
    }

    // What running a surface in a child process gave: it did not crash, and Ci and Oi (3 floats a point each)
    struct SIsolatedRun {
            bool ok = false; // the child ended normally and sent its output
            int signal = 0;  // the signal that ended it, 0 for none
            SHarnessResult result;
    };

    // The standalone harness is bare (no hider, no lights, no derivative grid): a shader that needs more than it gives crashes the process. A
    // test that must go on past such a shader, and that compares what two loads of it do, runs each load in a child process and treats
    // "the path route's load crashes here" as "this harness cannot run this shader" and "only the buffer route's load crashes" as the failure
    // it is. The parent must be single threaded (it is: the loader tests that use this start no thread). The child inherits the loaded shaders.
    inline SIsolatedRun runIsolated(CHarness &h, CShader *shader) {
        SIsolatedRun out;
        int fds[2];
        if (pipe(fds) != 0)
            return out;
        fflush(nullptr);
        const pid_t pid = fork();
        if (pid < 0) {
            close(fds[0]);
            close(fds[1]);
            return out;
        }
        if (pid == 0) {
            close(fds[0]);
            const SHarnessResult r = runWithAttributes(h, bindInstance(h, shader));
            const size_t n = r.ci.size();
            bool good = write(fds[1], &n, sizeof(n)) == (ssize_t)sizeof(n);
            good = good && write(fds[1], r.ci.data(), n * sizeof(float)) == (ssize_t)(n * sizeof(float));
            good = good && write(fds[1], r.oi.data(), n * sizeof(float)) == (ssize_t)(n * sizeof(float));
            close(fds[1]);
            _exit(good ? 0 : 3);
        }
        close(fds[1]);
        size_t n = 0;
        bool good = read(fds[0], &n, sizeof(n)) == (ssize_t)sizeof(n) && n <= (1u << 24);
        if (good) {
            out.result.ci.resize(n);
            out.result.oi.resize(n);
            for (std::vector<float> *v : {&out.result.ci, &out.result.oi}) {
                size_t got = 0;
                while (got < n * sizeof(float)) {
                    const ssize_t k = read(fds[0], reinterpret_cast<char *>(v->data()) + got, n * sizeof(float) - got);
                    if (k <= 0)
                        break;
                    got += (size_t)k;
                }
                good = good && got == n * sizeof(float);
            }
        }
        close(fds[0]);
        int status = 0;
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status))
            out.signal = WTERMSIG(status);
        out.ok = good && WIFEXITED(status) && WEXITSTATUS(status) == 0;
        return out;
    }

} // namespace loadertest

#endif
