/**
 * src/libshader/tests/test_loader_init_no_texture.cpp
 *
 * Loader_InitNoTexture (spec 052, Phase 4; coordinator's deadlock check on E3, FR-026).
 *
 * ShadingSystem::bind's step 7 runs the bind-time init of a shader (the evaluation of its parameter defaults) while it holds the
 * arena lock, and Texturing's synthesis of an unbaked image takes the same non-recursive lock. Before E3 they were two mutexes.
 * If a parameter default could reach a synthesis, bind would deadlock against itself. This test proves it cannot, for the
 * constructs that name a texture: the default of a parameter is `texture()`, `environment()`, `shadow()`, `textureinfo()` or
 * `texture3d()` of a file name (directly, and through a function), in an .rslo and in an .slo, adopted into a ShadingSystem and
 * bound against services that stand for the renderer (a world block). The checks:
 *
 *   - every bind returns, within a watchdog (a deadlock is a FAIL naming the shader, and the process ends);
 *   - the arena lock is taken once by the bind and never again while it is held (the observer sees one acquire, one release, and a
 *     depth of 1);
 *   - the init asked the services for no texture system, no 3D texture, no cache and no photon map (the services double records
 *     every call): a lookup reaches a synthesis only through textureSystem(), so none was reachable;
 *   - the control: asking the same services for the texture system IS recorded, so the check above can fail.
 *
 * The interpreter's init has no texture, environment or shadow code (the macros of rsloInit.cpp are empty for them) and the JIT's
 * init functions call op_texture* with no active context, which returns at once; this test pins both.
 *
 *   argv: none
 */
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "common/memory.h"
#include "contract_harness.h"
#include "contract_services.h"
#include "contract_test.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shadingSystem.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/sloLoader.h"
#include "libshader/shading/textureCalls.h"
#include "loader_support.h"
#include "test_support.h"

CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length);

namespace {

    using namespace openrender::shading;

    // ---- the observer of the arena lock ----------------------------------------------------------------------------
    std::atomic<int> g_acquires{0};
    std::atomic<int> g_releases{0};
    std::atomic<int> g_depth{0};
    std::atomic<int> g_maxDepth{0};

    void observe(bool acquired, std::thread::id) {
        if (acquired) {
            ++g_acquires;
            const int d = ++g_depth;
            int seen = g_maxDepth.load();
            while (d > seen && !g_maxDepth.compare_exchange_weak(seen, d)) {
            }
        }
        else {
            ++g_releases;
            --g_depth;
        }
    }

    // ---- the watchdog: a bind that does not return ends the process with a message ----------------------------------------
    std::atomic<bool> g_armed{false};
    std::string g_what;

    void watchdog() {
        for (int i = 0; i < 600; ++i) { // 60 s
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!g_armed.load())
                return;
        }
        fprintf(stderr, "FAIL: %s did not return in 60 s (a deadlock between the bind's arena lock and a texture synthesis?)\n", g_what.c_str());
        _exit(3);
    }

    // The source of one probe shader: a parameter whose default names a file
    struct SProbe {
            const char *name;
            const char *source;
            bool sloBinds; // false: the .slo of this shader crashes at bind for a reason of its own (below), so the .slo half is not run
    };

    // dl_t3d: a texture3d() default in an .slo crashes the bind on the starting tree as well (the JIT init function reads the derivative
    // globals of the call through the global operand table, which the init leaves null: sloBackend.cpp's `stuffInit[SL_GLOBAL_OPERAND] = nullptr`);
    // it is a defect of its own, not a lock question (the crash is in the generated code, before any service is asked), so the .slo of it is not
    // bound here and the .rslo is. The emitter, rslOps.cpp and sloBackend.cpp are byte for byte what the starting tree had.
    const SProbe kProbes[] = {
        {"dl_tex", "surface dl_tex(varying float g = float texture(\"tiny_rgb8.png\", 0.5, 0.5)) { Ci = g; Oi = 1; }\n", true},
        {"dl_env", "surface dl_env(varying color g = environment(\"tiny_rgb8.png\", vector(0, 0, 1))) { Ci = g; Oi = 1; }\n", true},
        {"dl_info", "surface dl_info(uniform float res[2] = {0, 0}; uniform float ok = textureinfo(\"tiny_rgb8.png\", \"resolution\", res)) { Ci = ok; Oi = 1; }\n", true},
        {"dl_fn", "float lut(string n) { return float texture(n, 0.5, 0.5); }\nsurface dl_fn(varying float g = lut(\"tiny_rgb8.png\")) { Ci = g; Oi = 1; }\n", true},
        {"dl_shadow", "surface dl_shadow(varying float g = shadow(\"tiny_rgb8.png\", point(0, 0, 0))) { Ci = g; Oi = 1; }\n", true},
        {"dl_t3d", "surface dl_t3d(varying float g = texture3d(\"tiny.ptc\", point(0, 0, 0), normal(0, 0, 1), \"channel\", \"a\")) { Ci = g; Oi = 1; }\n", false},
    };

    // Source to object bytes through the compiler library's memory entry
    std::vector<unsigned char> compileObject(const std::string &source, const std::string &name, OrRslcFormat format) {
        openrender::rslc::Session session = openrender::rslc::Session::create();
        openrender::rslc::Options options;
        options.format = format;
        openrender::rslc::Result result = session.compileMemory(source, name + ".sl", &options);
        if (result.status() != OR_STATUS_OK) {
            for (const auto &d : result.diagnostics())
                fprintf(stderr, "compile(%s): %s\n", name.c_str(), d.text.c_str());
            return {};
        }
        const std::vector<std::byte> bytes = result.objectCopy();
        std::vector<unsigned char> out(bytes.size());
        memcpy(out.data(), bytes.data(), bytes.size());
        return out;
    }

    // The services of a renderer in a world block: the contract double, which records every call
    int count(const CContractServices &svc, const char *method) {
        int n = 0;
        for (const std::string &c : svc.calls)
            if (c == method)
                ++n;
        return n;
    }

} // namespace

int main() {
    CContractServices svc;
    CHarness h(svc, 4);
    sstest::CMapResolver resolver; // adopted names are found with no file
    sstest::CRecordingHost host;

    int bound = 0;
    const struct {
            const char *ext;
            OrRslcFormat format;
    } kFormats[] = {{"rslo", OR_RSLC_FORMAT_RSLO}, {"slo", OR_RSLC_FORMAT_SLO}};

    setArenaLockObserver(observe);
    for (const auto &fmt : kFormats) {
        for (const SProbe &probe : kProbes) {
            // an .slo's entry symbol is the shader's own name, so that is the logical name in both formats; each bind has a system of its own
            if (fmt.format == OR_RSLC_FORMAT_SLO && !probe.sloBinds) {
                fprintf(stderr, "skip %s.slo (see kProbes)\n", probe.name);
                continue;
            }
            const std::string logical = probe.name;
            const std::string label = logical + "." + fmt.ext;
            const std::vector<unsigned char> bytes = compileObject(probe.source, probe.name, fmt.format);
            CT_EXPECT(!bytes.empty());
            if (bytes.empty())
                continue;
            CShader *desc = nullptr;
            if (fmt.format == OR_RSLC_FORMAT_RSLO)
                desc = parseShaderBuffer(logical.c_str(), bytes.data(), bytes.size());
            else {
                CSloModule *module = nullptr;
                desc = parseSloShaderBuffer(logical.c_str(), bytes.data(), bytes.size(), &module);
            }
            CT_EXPECT(desc != nullptr);
            if (desc == nullptr)
                continue;

            ShadingSystem system;
            CT_EXPECT(system.adopt(desc));

            const size_t callsBefore = svc.calls.size();
            g_acquires = g_releases = g_depth = g_maxDepth = 0;
            g_what = label;
            g_armed = true;
            fprintf(stderr, "bind %s\n", label.c_str()); // the last line before a crash names the shader
            std::thread dog(watchdog);
            CShaderInstance *instance = system.bind({desc->name, SL_SURFACE, fmt.ext, nullptr, &resolver}, h.attributes, h.xform, host);
            g_armed = false;
            dog.join();

            CT_EXPECT(instance != nullptr);
            // the bind took the arena lock once, and nothing took it again while it was held
            if (g_acquires != 1 || g_releases != 1 || g_maxDepth != 1)
                fprintf(stderr, "FAIL: %s: arena lock acquires %d, releases %d, deepest hold %d (expected 1, 1, 1)\n", label.c_str(), g_acquires.load(),
                        g_releases.load(), g_maxDepth.load());
            CT_EXPECT(g_acquires == 1 && g_releases == 1 && g_maxDepth == 1);
            // the init asked for no texture system, no 3D texture, no cache and no photon map
            int asked = 0;
            for (size_t i = callsBefore; i < svc.calls.size(); ++i) {
                const std::string &c = svc.calls[i];
                if (c == "textureSystem" || c == "getTexture3d" || c == "getCache" || c == "getPhotonMap")
                    ++asked;
            }
            if (asked != 0)
                fprintf(stderr, "FAIL: %s: the init asked the services for a texture, cache or photon map %d times\n", label.c_str(), asked);
            CT_EXPECT(asked == 0);
            if (instance != nullptr) {
                ++bound;
                instance->detach();
            }
        }
    }
    setArenaLockObserver(nullptr);

    // the number of binds that ran: every probe in the .rslo format, and every probe that binds in the .slo format
    int expected = 0;
    for (const SProbe &probe : kProbes)
        expected += probe.sloBinds ? 2 : 1;
    CT_EXPECT(bound == expected);

    // the control: a lookup through the same services IS recorded, so "asked == 0" above could have failed
    const int before = count(svc, "textureSystem");
    libshader::textureSystemOf(h.context);
    CT_EXPECT(count(svc, "textureSystem") == before + 1);

    return contract_test::finish();
}
