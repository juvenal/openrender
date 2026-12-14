/**
 * src/libshader/tests/test_jit_release_module.cpp
 *
 * Jit_ReleaseModule (spec 052, tasks T036, engine change E4, FR-016, SC-007, research R21).
 *
 * LLJIT keeps every module it was given for the life of the process, so an editor that recompiles a shader on every
 * keystroke grows without bound. E4 gives each buffer load its own JITDylib and CLLVMJitEngine::releaseModule() removes
 * it (ExecutionSession::removeJITDylib), so a load-and-release loop is flat.
 *
 * 1,000 cycles of compileShaderFromBuffer / releaseModule of one shader (bytes compiled once through libRSLCompile's
 * memory entry), then the same through the loader's buffer entry (parseSloShaderBuffer, with the description freed):
 *
 *   - after every release the engine holds no live buffer module but the one kept alive across the loop
 *     (liveModuleCount: a released module's dylib, and with it its symbols, is gone), and that kept module is not
 *     disturbed by the loads and releases around it (same entry);
 *   - the memory the process is charged for grows by less than RSLS_REPEAT_GROWTH_KB between iteration 100 and iteration
 *     1,000. It is read as phys_footprint on macOS (resident_size shrinks when the system compresses or swaps pages out,
 *     which a loaded Mac does constantly, so a leak could pass) and as the resident set on Linux; both readings (the
 *     footprint and the resident set) must be non-zero at both points, or the test fails for want of a measurement. The bound
 *     is fixed here, before the test ever ran green (decision D3 of the tasks): 4,096 KB on each platform, taken from the
 *     compiler library's rule (spec 043). The measured figure is printed and recorded; the bound is never raised.
 *
 * Red on the starting tree: compileShaderFromBuffer, releaseModule, liveModuleCount, CSloModule and parseSloShaderBuffer
 * do not exist (a build failure). JIT builds only; seen red, and registered unconditionally since E4 and E7 landed.
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "common/memory.h"
#include "contract_test.h"
#include "libshader/shading/llvmJit.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/sloLoader.h"
#include "loader_support.h"

namespace {

    // The growth bound, KB. Fixed before the first run (D3); never raised.
    constexpr long RSLS_REPEAT_GROWTH_KB = 4096;
    constexpr int kCycles = 1000;

} // namespace

int main() {
    if (globalArena.top == nullptr)
        globalArena.init();
    CLLVMJitEngine &jit = CLLVMJitEngine::getInstance();

    const std::vector<unsigned char> bytes = loadertest::compileSlo("surface rm_probe()\n{\n    Ci = color(0.5, 0.25, 0.125);\n    Oi = color(1, 1, 1);\n}\n", "rm_probe.sl");
    CT_EXPECT(!bytes.empty());
    if (bytes.empty())
        return contract_test::finish();

    const size_t liveBefore = jit.liveModuleCount();

    // ---- a module that stays alive across the loop: the loop must not disturb it --------------------------------------
    CSloModule *keeper = jit.compileShaderFromBuffer("rm_probe", bytes.data(), bytes.size()); // the name of the entry in the bytes: a second module of the same name, alive across the loop;
    CT_EXPECT(keeper != nullptr);
    CT_EXPECT(jit.liveModuleCount() == liveBefore + 1);
    TShaderJitEntry keeperEntry = keeper != nullptr ? keeper->entry : nullptr;

    // ---- the engine loop --------------------------------------------------------------------------------------------
    size_t at100 = 0, at1000 = 0, resident100 = 0, resident1000 = 0;
    bool allEmpty = true;
    for (int i = 1; i <= kCycles; i++) {
        CSloModule *m = jit.compileShaderFromBuffer("rm_probe", bytes.data(), bytes.size());
        if (m == nullptr || m->entry == nullptr) {
            CT_EXPECT(false);
            break;
        }
        jit.releaseModule(m);
        if (jit.liveModuleCount() != liveBefore + 1)
            allEmpty = false;
        if (i % 100 == 0)
            printf("  engine cycle %d: footprint %zu KB\n", i, loadertest::footprintKB());
        if (i == 100) {
            at100 = loadertest::footprintKB();
            resident100 = loadertest::residentKB();
        }
        if (i == 1000) {
            at1000 = loadertest::footprintKB();
            resident1000 = loadertest::residentKB();
        }
    }
    CT_EXPECT(at100 > 0 && at1000 > 0 && resident100 > 0 && resident1000 > 0); // a reading that is not there is a failure, not a pass
    CT_EXPECT(allEmpty); // after every release the engine holds only the module kept alive
    const long growthEngine = (long)at1000 - (long)at100;
    printf("Jit_ReleaseModule (engine): footprint %zu KB at cycle 100, %zu KB at cycle 1000: growth %ld KB (bound %ld KB); resident %zu KB, %zu KB\n", at100, at1000, growthEngine, RSLS_REPEAT_GROWTH_KB, resident100, resident1000);
    CT_EXPECT(growthEngine < RSLS_REPEAT_GROWTH_KB);

    // ---- the loader loop: a description made from the buffer and its module, both released ---------------------------------
    at100 = at1000 = resident100 = resident1000 = 0;
    bool loaderOk = true;
    for (int i = 1; i <= kCycles; i++) {
        CSloModule *m = nullptr;
        CShader *shader = parseSloShaderBuffer("rm_probe", bytes.data(), bytes.size(), &m);
        if (shader == nullptr || m == nullptr) {
            loaderOk = false;
            break;
        }
        delete shader;
        jit.releaseModule(m);
        if (i == 100) {
            at100 = loadertest::footprintKB();
            resident100 = loadertest::residentKB();
        }
        if (i == 1000) {
            at1000 = loadertest::footprintKB();
            resident1000 = loadertest::residentKB();
        }
    }
    CT_EXPECT(at100 > 0 && at1000 > 0 && resident100 > 0 && resident1000 > 0);
    CT_EXPECT(loaderOk);
    CT_EXPECT(jit.liveModuleCount() == liveBefore + 1);
    const long growthLoader = (long)at1000 - (long)at100;
    printf("Jit_ReleaseModule (loader): footprint %zu KB at cycle 100, %zu KB at cycle 1000: growth %ld KB (bound %ld KB); resident %zu KB, %zu KB\n", at100, at1000, growthLoader, RSLS_REPEAT_GROWTH_KB, resident100, resident1000);
    CT_EXPECT(growthLoader < RSLS_REPEAT_GROWTH_KB);

    // ---- the kept module is the one it was, and its release empties the engine -------------------------
    CT_EXPECT(keeper != nullptr && keeper->entry == keeperEntry && keeper->entry != nullptr);
    if (keeper != nullptr)
        jit.releaseModule(keeper);
    CT_EXPECT(jit.liveModuleCount() == liveBefore);

    return contract_test::finish();
}
