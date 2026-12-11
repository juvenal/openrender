/**
 * src/libshader/tests/test_loader_buffer_equals_path.cpp
 *
 * Loader_BufferEqualsPath (spec 052, tasks T034, engine changes E6 and E7, FR-016).
 *
 * The shading runtime library loads a shader from bytes the host holds, so the two loaders gain a buffer entry beside
 * their path entry:
 *
 *     CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length)                       (E6, rslo.y)
 *     CShader *parseSloShaderBuffer(const char *logicalName, const void *bytes, size_t length, CSloModule **module) (E7, sloLoader.cpp)
 *
 * and each shares one internal body with its path entry, so a shader loaded from its file and the same bytes loaded from
 * memory are one description. For every shipped shader (the directory is read at run time: no list is written here):
 *
 *   - .rslo: parseShader(path) and parseShaderBuffer(file's bytes) give descriptions with the same digest
 *     (loader_support.h describe(): the fields the engine reads, the parameter defaults, the frame layout and the entry points;
 *     the instruction stream has no stored length, so the code is compared by its output), and, for a surface, the same Ci and Oi bit for bit on 256 points through the standalone
 *     harness of tests/shading_contract (a plain CShadingContext, the services double, no renderer), for the surfaces that
 *     need no derivative grid; each run is a child process (loader_harness.h) so that a shader the bare harness cannot run
 *     is reported as such, and only a crash of the BUFFER route's run, or a difference, is a failure;
 *   - .slo (JIT builds): parseSloShader(path) and parseSloShaderBuffer(bytes) the same, the buffer route returning the
 *     module it made, which the caller releases (the release itself is Jit_ReleaseModule's).
 *
 * The two routes of one surface are also run twice each, to show that a difference could only come from the load: a run
 * that does not repeat on its own would make "equal" meaningless, and is reported.
 *
 * Red on the starting tree: parseShaderBuffer does not exist (a link failure) and neither does parseSloShaderBuffer
 * (a build failure); registered behind OPENRENDER_052_RED_TESTS until E6 and E7 land.
 *
 *   argv[1] the directory of the compiled shipped shaders (build/shaders)
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "common/memory.h"
#include "contract_harness.h"
#include "contract_services.h"
#include "contract_test.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/sloLoader.h"
#include "loader_harness.h"
#include "loader_support.h"

// The two .rslo entries of libshader_shading (rslo.y)
CShader *parseShader(const char *shaderName, const char *name);
CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length);

namespace {

    bool sameBits(const std::vector<float> &a, const std::vector<float> &b) {
        return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
    }

    // Compare one shader loaded by path (a) and from bytes (b): the description, then, for a surface, the output
    void compareLoads(CHarness &h, const std::string &label, CShader *a, CShader *b, int &compared, int &ran) {
        CT_EXPECT(a != nullptr);
        CT_EXPECT(b != nullptr);
        if (a == nullptr || b == nullptr) {
            fprintf(stderr, "  %s: a load failed (path %p, buffer %p)\n", label.c_str(), (void *)a, (void *)b);
            return;
        }
        const std::string da = loadertest::describe(*a);
        const std::string db = loadertest::describe(*b);
        if (da != db) {
            fprintf(stderr, "FAIL: %s: the two descriptions differ\n--- path ---\n%.1500s\n--- buffer ---\n%.1500s\n", label.c_str(), da.c_str(), db.c_str());
            contract_test::failed()++;
        }
        else {
            contract_test::passed()++;
        }
        compared++;

        // The run: a surface that needs no derivative grid (the 0-D points of this harness have none; the full grid is
        // Shade_EngineParity's). Each run is a child process of its own: the bare harness cannot shade twice on one context
        if (a->type != SL_SURFACE || b->type != SL_SURFACE || ((a->usedParameters | b->usedParameters) & PARAMETER_DERIVATIVE) != 0)
            return;
        const loadertest::SIsolatedRun ra = loadertest::runIsolated(h, a);
        if (!ra.ok) {
            // the harness cannot run this shader on the path route either: nothing to compare against
            fprintf(stderr, "  %s: the path route cannot run in this harness (signal %d): compared by description only\n", label.c_str(), ra.signal);
            return;
        }
        const loadertest::SIsolatedRun rb = loadertest::runIsolated(h, b);
        const loadertest::SIsolatedRun ra2 = loadertest::runIsolated(h, a);
        if (!ra2.ok || !sameBits(ra.result.ci, ra2.result.ci) || !sameBits(ra.result.oi, ra2.result.oi)) {
            fprintf(stderr, "FAIL: %s does not repeat by itself on the path route (two runs differ): the comparison would mean nothing\n", label.c_str());
            contract_test::failed()++;
            return;
        }
        if (!rb.ok) {
            fprintf(stderr, "FAIL: %s: the buffer route's run ended abnormally (signal %d) where the path route's did not\n", label.c_str(), rb.signal);
            contract_test::failed()++;
            return;
        }
        if (!sameBits(ra.result.ci, rb.result.ci) || !sameBits(ra.result.oi, rb.result.oi)) {
            fprintf(stderr, "FAIL: %s: Ci/Oi of the buffer route differ from the path route's\n", label.c_str());
            contract_test::failed()++;
        }
        else {
            contract_test::passed()++;
        }
        ran++;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <compiled shipped shaders>\n", argv[0]);
        return 2;
    }
    const std::string dir = argv[1];

    CContractServices svc;
    svc.maxGridSizeValue = 256; // 256 points: a 16 x 16 grid's worth
    loadertest::registerStandardSpaces(svc);
    CHarness h(svc, 256);

    int compared = 0, ranRslo = 0, ranSlo = 0;

    // ---- .rslo ----
    const std::vector<loadertest::SShaderFile> rslo = loadertest::listShaders(dir, ".rslo");
    CT_EXPECT(!rslo.empty());
    for (const auto &f : rslo) {
        const std::vector<unsigned char> bytes = loadertest::readFile(f.path);
        CT_EXPECT(!bytes.empty());
        CShader *byPath = parseShader(f.name.c_str(), f.path.c_str());
        CShader *byBuffer = parseShaderBuffer(f.name.c_str(), bytes.data(), bytes.size());
        compareLoads(h, f.name + ".rslo", byPath, byBuffer, compared, ranRslo);
    }
    const int rsloCompared = compared;

#ifdef OPENRENDER_HAVE_LLVM
    // ---- .slo ----
    const std::vector<loadertest::SShaderFile> slo = loadertest::listShaders(dir, ".slo");
    CT_EXPECT(!slo.empty());
    for (const auto &f : slo) {
        const std::vector<unsigned char> bytes = loadertest::readFile(f.path);
        CT_EXPECT(!bytes.empty());
        CShader *byPath = parseSloShader(f.name.c_str(), f.path.c_str());
        CSloModule *module = nullptr;
        CShader *byBuffer = parseSloShaderBuffer(f.name.c_str(), bytes.data(), bytes.size(), &module);
        CT_EXPECT(module != nullptr);
        compareLoads(h, f.name + ".slo", byPath, byBuffer, compared, ranSlo);
    }
#endif

    // A shader the harness cannot run is skipped, and a skip compares nothing: so the number of surfaces that really were run and compared is
    // asserted, per format. 20 per format is what the harness runs of the 59 shipped shaders (measured: the 24 surfaces that need derivatives
    // and the lights, displacements and imagers are not run in this harness; the shaders' own list is read from the directory, not from here).
    // A shipped surface that is added or changes its derivative use moves the figure on purpose: it is changed here with the shader.
    constexpr int kExpectedRunPerFormat = 20;
    CT_EXPECT(ranRslo > 0);
    CT_EXPECT(ranRslo == kExpectedRunPerFormat);
#ifdef OPENRENDER_HAVE_LLVM
    CT_EXPECT(ranSlo > 0);
    CT_EXPECT(ranSlo == kExpectedRunPerFormat);
#endif
    printf("Loader_BufferEqualsPath: %d shaders compared (%d .rslo), surfaces run on 256 points: %d .rslo, %d .slo\n", compared, rsloCompared, ranRslo, ranSlo);
    return contract_test::finish();
}
