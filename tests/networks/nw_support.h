/*
 * Spec 034 (Pattern and Bxdf shader networks), tests/networks: what the in-process tests of the renderer core share.
 *
 * A Session is one renderer session (RiBegin(RI_NULL) .. RiEnd), with the diagnostics captured and RIB text read in through the archive reader. A Run
 * is the unit of every refusal test: a baseline Surface is bound, one statement is read, and the run reports what that statement did to the
 * diagnostics, to the Surface binding (the pointer, so "unchanged" means the same instance) and to the instance keys (the key the next Surface takes,
 * compared with the key it takes in a control run that read nothing: a statement that took a key, or left one pending, moves it).
 */
#ifndef TESTS_NETWORKS_NW_SUPPORT_H
#define TESTS_NETWORKS_NW_SUPPORT_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

#include "attributes.h"
#include "common/sampling.h"
#include "renderer.h"
#include "rendererContext.h"
#include "ri.h"
#include "shaderRefs.h"

namespace nwt {

    inline int &failures() {
        static int n = 0;
        return n;
    }
#define NW_CHECK(cond)                                                                    \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++nwt::failures();                                                            \
        }                                                                                 \
    } while (0)

    struct Diag {
            int code, severity;
            std::string message;
    };
    inline std::vector<Diag> &diags() {
        static std::vector<Diag> d;
        return d;
    }
    inline void capture(RtInt code, RtInt severity, const char *message) {
        diags().push_back({code, severity, message});
    }
    inline bool has(const std::vector<Diag> &d, const std::string &fragment) {
        for (const Diag &x : d)
            if (x.message.find(fragment) != std::string::npos)
                return true;
        return false;
    }
    inline int countCode(const std::vector<Diag> &d, int code) {
        int n = 0;
        for (const Diag &x : d)
            n += x.code == code ? 1 : 0;
        return n;
    }
    inline void dump(const char *what, const std::vector<Diag> &d) {
        for (const Diag &x : d)
            std::fprintf(stderr, "  [%s] code=%d severity=%d %s", what, x.code, x.severity, x.message.c_str());
    }

    inline CAttributes *attrs() {
        return CRenderer::context->getAttributes(FALSE);
    }
    inline CShaderInstance *instanceOf(const ShaderGroupRef &ref) {
        return shaderInstanceOf(ref.get());
    }
    // The node defined under `handle` in the current scope, or nullptr
    inline CShaderInstance *node(const char *handle) {
        const ShaderGroupRef *ref = attrs()->patterns.lookup(handle);
        return ref != nullptr ? patternNodeOf(*ref) : nullptr;
    }
    inline uint64_t ordinalKey(uint64_t ordinal) {
        return openrender::sampling::detail::mix(0x0D1AC0ull, ordinal);
    }

    // The ordinal a key was made from, or -1. A session numbers its shader instances from 0 at RiWorldBegin, and the world's default surface and default light
    // (bound by RiWorldBegin itself) take the first two ordinals, so a test compares ordinals relative to one another, never to an absolute number
    inline int ordinalOf(uint64_t key) {
        for (int k = 0; k < 64; ++k)
            if (ordinalKey(static_cast<uint64_t>(k)) == key)
                return k;
        return -1;
    }

    // One renderer session. `inWorld`: WorldBegin is called at once (otherwise the test calls world() itself)
    class Session {
        public:
            explicit Session(bool inWorld = true) : inWorld(false) {
                diags().clear();
                RiBegin(RI_NULL);
                RiErrorHandler(capture);
                RiFormat(8, 8, 1);
                if (inWorld)
                    world();
            }
            ~Session() {
                if (inWorld)
                    RiWorldEnd();
                RiEnd();
                unlink("nw_scene.rib");
            }
            void world() {
                RiWorldBegin();
                inWorld = true;
            }
            // Reads RIB text through the archive reader (every statement goes through the parser, the Scene Interface and the core)
            void rib(const std::string &text) {
                std::ofstream f("nw_scene.rib");
                f << text;
                f.close();
                RiReadArchive(const_cast<RtString>("nw_scene.rib"), nullptr, RI_NULL);
            }

        private:
            bool inWorld;
    };

    // What a statement did (see the file comment)
    struct Run {
            std::vector<Diag> diag; // what it reported
            const void *surfaceBefore = nullptr, *surfaceAfter = nullptr;
            const void *displacementBefore = nullptr, *displacementAfter = nullptr;
            const void *bxdfBefore = nullptr, *bxdfAfter = nullptr;
            uint64_t nextKey = 0;       // the key the next Surface took
            bool bound = false;         // a statement of the run bound a Surface: surfaceAfter != surfaceBefore
            int nodes = 0;              // the number of nodes the scope holds after the statement
            bool handleDefined = false; // `probe` names a node after the statement
    };

    // Runs: `prelude` (nodes, declarations), a baseline Surface and Displacement, `statement`, then a probe Surface. `probe` is a handle to look up.
    inline Run run(const std::string &prelude, const std::string &statement, const char *probe = nullptr, bool inWorld = true) {
        Run r;
        Session s(inWorld);
        s.rib(prelude);
        RiSurface("nw_surface_f", RI_NULL);
        RiDisplacement("nw_displace", RI_NULL);
        r.surfaceBefore = attrs()->surface().get();
        r.displacementBefore = attrs()->displacement().get();
        r.bxdfBefore = attrs()->bxdf().get();
        diags().clear();
        s.rib(statement);
        r.diag = diags();
        r.surfaceAfter = attrs()->surface().get();
        r.displacementAfter = attrs()->displacement().get();
        r.bxdfAfter = attrs()->bxdf().get();
        r.nodes = attrs()->patterns.size();
        r.handleDefined = probe != nullptr && node(probe) != nullptr;
        RiSurface("nw_surface_c", RI_NULL);
        CShaderInstance *next = instanceOf(attrs()->surface());
        r.nextKey = next != nullptr ? next->instanceKey : 0;
        return r;
    }

    // The three assertions every refusal makes: the diagnostic names `fragment` with `code` (-1: any), the binding is unchanged and the keys are those of
    // a run that read nothing
    inline void expectRefused(const char *what, const std::string &prelude, const std::string &statement, const std::string &fragment, int code, const char *probe = nullptr, bool inWorld = true) {
        const Run control = run(prelude, "", probe, inWorld);
        const Run r = run(prelude, statement, probe, inWorld);
        const bool named = has(r.diag, fragment);
        const bool coded = code < 0 || countCode(r.diag, code) >= 1;
        if (!named || !coded || r.diag.empty()) {
            std::fprintf(stderr, "%s: expected a diagnostic with \"%s\" (code %d); got:\n", what, fragment.c_str(), code);
            dump(what, r.diag);
        }
        NW_CHECK(named);
        NW_CHECK(coded);
        NW_CHECK(r.surfaceBefore == r.surfaceAfter);           // the Surface binding is unchanged
        NW_CHECK(r.displacementBefore == r.displacementAfter); // so is the Displacement
        NW_CHECK(r.bxdfBefore == r.bxdfAfter);                 // and the Bxdf
        NW_CHECK(r.nextKey == control.nextKey);                // the key sequence of the following statements is unchanged
        NW_CHECK(r.nodes == control.nodes);                    // no node was defined
        NW_CHECK(!r.handleDefined);
    }

    // ---- whole frames (Phase 4): one session that reads a complete frame (the statements, WorldBegin, WorldEnd) through the archive reader ----------------

    // The text of one frame: the options, a 32 x 32 orthographic camera over the unit square at z = 2, and `world` between WorldBegin and WorldEnd. `hider` is
    // "reyes", "zbuffer", "raytrace" or "raytrace-hits" (the raytrace hider shading each camera hit per hit, the derivative-vertices path); `format` is
    // "rslo", "slo" or "" (the scene's own choice)
    inline std::string frameText(const std::string &hider, const std::string &display, const std::string &world, const std::string &format = "rslo",
                                 const std::string &beforeWorld = "") {
        std::string t = "version 3.03\n";
        if (!format.empty())
            t += "Option \"shaderformat\" \"default\" [\"" + format + "\"]\n";
        if (hider == "raytrace-hits")
            t += "Option \"shadingrate\" \"string camerahits\" [\"hits\"]\nHider \"raytrace\" \"jitter\" [0]\n";
        else if (hider == "raytrace")
            t += "Option \"shadingrate\" \"string camerahits\" [\"cells\"]\nHider \"raytrace\" \"jitter\" [0]\n";
        else
            t += "Hider \"" + hider + "\" \"jitter\" [0]\n";
        t += "Display \"" + display + "\" \"file\" \"rgba\"\nFormat 32 32 1\nPixelSamples 1 1\nPixelFilter \"box\" 1 1\nShadingRate 0.25\n";
        t += "Quantize \"rgba\" 0 0 0 0\nProjection \"orthographic\"\nScreenWindow 0 1 0 1\nClipping 0.1 100\n" + beforeWorld;
        t += "WorldBegin\n" + world + "WorldEnd\n";
        return t;
    }

    // Renders `text` (a complete frame) with `threads` render threads in a session of its own; the diagnostics are captured
    inline void renderFrame(const std::string &text, int threads = 1) {
        diags().clear();
        {
            std::ofstream f("nw_frame.rib");
            f << text;
        }
        RiBegin(RI_NULL);
        RiErrorHandler(capture);
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        RiReadArchive(const_cast<RtString>("nw_frame.rib"), nullptr, RI_NULL);
        RiEnd();
        unlink("nw_frame.rib");
    }

    // The bytes of a file ("" when it does not exist)
    inline std::string fileBytes(const char *path) {
        std::ifstream f(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }

    inline const char *kUnitPatch() {
        return "  Patch \"bilinear\" \"P\" [0 0 2  1 0 2  0 1 2  1 1 2]\n";
    }

} // namespace nwt

#endif
