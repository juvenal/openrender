/**
 * tests/link/shade_renderer_colink.cpp
 *
 * Link_ShadeRendererCoLink (spec 052, FR-034, O-11, N-1; tasks.md T149). One program linked with libRIBRender AND libRSLShade, used in the one legal order
 * (the library's header and the guide state it: destroy every session before RiBegin):
 *
 *   colink:    library session 1 (run, then every handle released and the session destroyed); a small render to a file display;
 *              library session 2; the render again.
 *   renderer:  the render alone (no library call), to renderer.tif
 *   library:   one library session alone
 *
 * argv: <colink|renderer|library> <the anchor .rslo>. The runner compares: the two renders of colink equal the render of renderer, byte for byte, and the
 * sessions' printed results equal library's. After each session is destroyed the program reads the engine's own object counters (CStats: attributes, transforms,
 * options, shaders, shader instances, parameters, textures: the property CStats::reset() at RiBegin and CStats::check() at RiEnd need) directly and they must equal
 * what they were before the session. It prints one "counters" line per check; a mismatch fails.
 */
#include <sys/stat.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "RSLShade.h"
#include "common/diagnostics.h"
#include "common/stats.h"
#include "ri.h"

namespace {

    class CSink : public CDiagnosticSink {
        public:
            int errors = 0;
            void report(EErrorCode, EDiagnosticSeverity severity, const char *message) override {
                fprintf(stderr, "  diagnostic: %s", message);
                if (severity >= DIAGNOSTIC_ERROR)
                    ++errors;
            }
    };

    struct SCounters {
            int attributes, xforms, options, shaders, instances, parameters, textures;
            bool operator==(const SCounters &o) const {
                return attributes == o.attributes && xforms == o.xforms && options == o.options && shaders == o.shaders && instances == o.instances && parameters == o.parameters &&
                       textures == o.textures;
            }
    };

    SCounters snapshot() {
        return {(int)stats.numAttributes, (int)stats.numXforms, (int)stats.numOptions, (int)stats.numShaders, (int)stats.numShaderInstances, (int)stats.numParameters, (int)stats.numTextures};
    }

    void print(const char *label, const SCounters &c) {
        printf("counters %s: attributes %d, xforms %d, options %d, shaders %d, instances %d, parameters %d, textures %d\n", label, c.attributes, c.xforms, c.options, c.shaders, c.instances,
               c.parameters, c.textures);
    }

    // The renderer: one frame of the #24 scene to `image`
    bool render(const std::string &image) {
        const char *scene = "colink.rib";
        remove(image.c_str());
        FILE *f = fopen(scene, "w");
        if (f == nullptr)
            return false;
        fprintf(f,
                "Display \"%s\" \"file\" \"rgba\"\n"
                "Format 32 32 1\n"
                "PixelSamples 1 1\n"
                "Projection \"perspective\" \"fov\" 30\n"
                "Translate 0 0 4\n"
                "WorldBegin\n"
                "  LightSource \"distantlight\" 1\n"
                "  Surface \"matte\"\n"
                "  Sphere 1 -1 1 360\n"
                "WorldEnd\n",
                image.c_str());
        fclose(f);
        CSink sink;
        CDiagnosticSink *previous = installDiagnosticSink(&sink);
        RiBegin(RI_NULL);
        RiReadArchive((RtToken)scene, NULL, NULL);
        RiEnd();
        installDiagnosticSink(previous);
        struct stat st;
        const bool ok = stat(image.c_str(), &st) == 0 && st.st_size > 0 && sink.errors == 0;
        printf("render %s: %s\n", image.c_str(), ok ? "written" : "FAILED");
        return ok;
    }

    // One library session: load the anchor, bind, run six points, print, release every handle and destroy the session
    bool session(const char *label, const char *shaderPath) {
        OrRslsSessionDesc desc;
        memset(&desc, 0, sizeof desc);
        desc.structSize = sizeof desc;
        desc.apiVersion = OR_RSLS_API_VERSION;
        OrRslsSession *s = nullptr;
        if (orRslsSessionCreate(&desc, &s, nullptr) != OR_STATUS_OK)
            return false;
        FILE *f = fopen(shaderPath, "rb");
        if (f == nullptr)
            return false;
        std::vector<unsigned char> bytes;
        unsigned char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0)
            bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
        OrRslsShader *sh = nullptr;
        OrRslsInstance *in = nullptr;
        bool ok = orRslsShaderLoadMemory(s, "rsls_anchor", bytes.data(), bytes.size(), OR_RSLS_FORMAT_AUTO, &sh, nullptr) == OR_STATUS_OK &&
                  orRslsInstanceCreate(sh, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) == OR_STATUS_OK;
        float P[18], Cs[18], Os[18], Ci[18], Oi[18];
        for (int i = 0; i < 6; ++i) {
            P[3 * i] = (float)i;
            P[3 * i + 1] = 1.0f;
            P[3 * i + 2] = 2.0f;
            Cs[3 * i] = 0.1f * (float)i;
            Cs[3 * i + 1] = 0.2f;
            Cs[3 * i + 2] = 0.3f;
            Os[3 * i] = Os[3 * i + 1] = Os[3 * i + 2] = 1.0f;
        }
        if (ok) {
            OrRslsBatch b;
            memset(&b, 0, sizeof b);
            b.structSize = sizeof b;
            b.shape = OR_RSLS_SHAPE_POINTS;
            b.numPoints = 6;
            b.P.data = P;
            b.P.stride = 3;
            b.Cs.data = Cs;
            b.Cs.stride = 3;
            b.Os.data = Os;
            b.Os.stride = 3;
            OrRslsOutputs out;
            memset(&out, 0, sizeof out);
            out.structSize = sizeof out;
            out.Ci = Ci;
            out.Oi = Oi;
            OrRslsEvaluation what;
            memset(&what, 0, sizeof what);
            what.structSize = sizeof what;
            what.surface = in;
            ok = orRslsEvaluate(s, &what, &b, &out, nullptr) == OR_STATUS_OK;
        }
        orRslsInstanceRelease(in);
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(s);
        if (!ok)
            return false;
        printf("library %s:", label);
        for (int i = 0; i < 18; ++i)
            printf(" %.9g", (double)Ci[i]);
        printf("\n");
        return true;
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    const char *shader = argc > 2 ? argv[2] : "";
    bool ok = true;
    if (mode == "renderer") {
        ok = render("renderer.tif");
    }
    else if (mode == "library") {
        const SCounters before = snapshot();
        ok = session("result", shader);
        const SCounters after = snapshot();
        print("library-only before", before);
        print("library-only after", after);
        ok = ok && before == after;
    }
    else if (mode == "colink") {
        for (int round = 1; round <= 2 && ok; ++round) {
            const SCounters before = snapshot();
            ok = session("result", shader);
            const SCounters after = snapshot();
            print(round == 1 ? "session 1 before" : "session 2 before", before);
            print(round == 1 ? "session 1 after" : "session 2 after", after);
            if (!(before == after)) {
                fprintf(stderr, "FAIL: the engine's object counters after session %d differ from what they were before it\n", round);
                ok = false;
            }
            ok = ok && render(round == 1 ? "colink-1.tif" : "colink-2.tif");
        }
    }
    else {
        fprintf(stderr, "usage: shade_renderer_colink <colink|renderer|library> <the anchor .rslo>\n");
        return 2;
    }
    return ok ? 0 : 1;
}
