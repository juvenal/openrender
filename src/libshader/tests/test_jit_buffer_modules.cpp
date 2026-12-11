/**
 * src/libshader/tests/test_jit_buffer_modules.cpp
 *
 * Jit_BufferModules (spec 052, tasks T035, engine changes E4 and E7, E1 for the scopes, FR-016, FR-026).
 *
 * The JIT engine keeps a compiled shader under its bare name: one dylib, one entry, one slot array of DSO operand
 * pointers per name. A shader editor loads the same logical name again and again with changed bytes, and several sessions
 * load the same name with their own operand tables, so E4 gives every load from a buffer a module of its own:
 *
 *     CSloModule *CLLVMJitEngine::compileShaderFromBuffer(logicalName, bytes, length)   its own JITDylib; entry, _init and the slot
 *                                                                                       array looked up there; no name-keyed cache read or written
 *     int         CLLVMJitEngine::bindShadeops(CSloModule &, resolve, failedName*, failedPrototype*)   binds that module's own slots
 *     void        CLLVMJitEngine::releaseModule(CSloModule *)
 *
 * The members of CSloModule this test reads (T046 defines them): `entry` and `initEntry` (TShaderJitEntry), `shadeopSlots`
 * (std::vector<std::pair<std::string, std::string>>, name and prototype per slot) and `shadeopArray` (void **, the module's
 * own slot array, one pointer per slot). It also uses the loader's buffer entry (E7), which binds the slots with
 * libshader::lookupDSO under the services of the calling thread (E1), and one more accessor of the engine,
 * `size_t liveModuleCount() const` (the buffer modules not yet released), which T046 adds for this test and Jit_ReleaseModule.
 *
 * What it pins:
 *   - two byte sets of one logical name give two modules: different entries, and no name-keyed record is made (the engine's
 *     cached metadata and init-entry lookups know nothing of the name);
 *   - each module has its own slot array: two loads under two services doubles (two scopes, E1) that answer a DSO lookup
 *     with different operand pointers leave each module's slot holding its own double's pointer, and rebinding one
 *     module's slots changes nothing in the other's;
 *   - each module runs its own code: the same name, two different constants in the source, loaded from buffer under the
 *     loader, give two descriptions whose Ci is each its own constant, while both are alive;
 *   - release removes a module (liveModuleCount) and leaves the other running.
 *
 * Red on the starting tree: compileShaderFromBuffer, releaseModule, liveModuleCount, the module-keyed bindShadeops,
 * CSloModule and parseSloShaderBuffer do not exist (a build failure). JIT builds only; registered behind
 * OPENRENDER_052_RED_TESTS until E4 and E7 land.
 *
 *   argv[1] the directory of the shadeop fixture module (tests/plugins/shadeop, the `probe_add` operand)
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "common/memory.h"
#include "contract_forwarder.h"
#include "contract_harness.h"
#include "contract_services.h"
#include "contract_test.h"
#include "libshader/shading/llvmJit.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/sloLoader.h"
#include "loader_harness.h"
#include "loader_support.h"

namespace {

    // A services double that answers every DSO lookup with a pointer of its own (never dereferenced: the slot array only stores it)
    class CDsoServices : public CContractForwarder {
        public:
            CDsoServices(CRendererServices *inner, const void *operandPointer) : CContractForwarder(inner), operand(operandPointer) {}
            CDSO *getDSO(const char *name, const char *prototype) override {
                lookups.push_back(std::string(name) + "|" + prototype);
                return reinterpret_cast<CDSO *>(const_cast<void *>(operand));
            }
            const void *operand;
            std::vector<std::string> lookups;
    };

    const char *kDsoSource = "surface bm_same()\n{\n    float v = probe_add(0.25, 0.5);\n    Ci = color(v, v, v);\n    Oi = color(1, 1, 1);\n}\n";
    const char *kDsoSourceB = "surface bm_same()\n{\n    float v = probe_add(0.5, 0.5) + 1.0;\n    Ci = color(v, v, v);\n    Oi = color(1, 1, 1);\n}\n";

    std::string constantSource(float r, float g, float b) {
        char text[256];
        snprintf(text, sizeof(text), "surface bm_code()\n{\n    Ci = color(%g, %g, %g);\n    Oi = color(1, 1, 1);\n}\n", r, g, b);
        return text;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <shadeop fixture module directory>\n", argv[0]);
        return 2;
    }
    const std::vector<std::string> shadeopDirs = {argv[1]};

    CContractServices base;
    loadertest::registerStandardSpaces(base);
    CHarness h(base, 4);
    CLLVMJitEngine &jit = CLLVMJitEngine::getInstance();

    // ---- two byte sets of one logical name: two modules, no name-keyed record --------------------------------------
    const std::vector<unsigned char> bytesA = loadertest::compileSlo(kDsoSource, "bm_same.sl", shadeopDirs);
    const std::vector<unsigned char> bytesB = loadertest::compileSlo(kDsoSourceB, "bm_same.sl", shadeopDirs);
    CT_EXPECT(!bytesA.empty() && !bytesB.empty());
    CT_EXPECT(bytesA != bytesB);
    if (bytesA.empty() || bytesB.empty())
        return contract_test::finish();

    const size_t liveBefore = jit.liveModuleCount();
    CSloModule *ma = jit.compileShaderFromBuffer("bm_same", bytesA.data(), bytesA.size());
    CSloModule *mb = jit.compileShaderFromBuffer("bm_same", bytesB.data(), bytesB.size());
    CT_EXPECT(ma != nullptr && mb != nullptr && ma != mb);
    if (ma == nullptr || mb == nullptr)
        return contract_test::finish();
    CT_EXPECT(jit.liveModuleCount() == liveBefore + 2);
    CT_EXPECT(ma->entry != nullptr && mb->entry != nullptr);
    CT_EXPECT(ma->entry != mb->entry); // each module has its own compiled code

    // the name-keyed cache was neither read nor written: the engine does not know the name
    SLOShaderInfo info;
    CT_EXPECT(!jit.getCachedMetadata("bm_same", info));
    CT_EXPECT(jit.lookupInitEntry("bm_same") == nullptr);

    // ---- each module has its own slot names and its own slot array -------------------------------------------------
    CT_EXPECT(ma->shadeopSlots.size() == 1 && mb->shadeopSlots.size() == 1);
    CT_EXPECT(ma->shadeopSlots.size() == 1 && ma->shadeopSlots[0].first == "probe_add");
    CT_EXPECT(ma->shadeopArray != nullptr && mb->shadeopArray != nullptr);
    CT_EXPECT(ma->shadeopArray != mb->shadeopArray);

    int operandA = 0, operandB = 0, operandC = 0;
    CT_EXPECT(jit.bindShadeops(*ma, [&](const std::string &, const std::string &) -> void * { return &operandA; }) == -1);
    CT_EXPECT(jit.bindShadeops(*mb, [&](const std::string &, const std::string &) -> void * { return &operandB; }) == -1);
    CT_EXPECT(ma->shadeopArray[0] == &operandA);
    CT_EXPECT(mb->shadeopArray[0] == &operandB);
    // rebinding one leaves the other alone
    CT_EXPECT(jit.bindShadeops(*ma, [&](const std::string &, const std::string &) -> void * { return &operandC; }) == -1);
    CT_EXPECT(ma->shadeopArray[0] == &operandC);
    CT_EXPECT(mb->shadeopArray[0] == &operandB);
    // an operand that cannot be resolved is reported with its name and prototype, and the slot is not written
    std::string failedName, failedPrototype;
    CT_EXPECT(jit.bindShadeops(*mb, [&](const std::string &, const std::string &) -> void * { return nullptr; }, &failedName, &failedPrototype) == 0);
    CT_EXPECT(failedName == "probe_add");
    CT_EXPECT(!failedPrototype.empty());
    CT_EXPECT(mb->shadeopArray[0] == &operandB);

    // ---- the same through the loader, in two scopes of E1: the operands each double answered ----------------------------------
    {
        int dsoA = 0, dsoB = 0;
        CDsoServices servicesA(&base, &dsoA), servicesB(&base, &dsoB);
        CSloModule *loadedA = nullptr, *loadedB = nullptr;
        CShader *shaderA = nullptr, *shaderB = nullptr;
        {
            CShadingContext::installThreadServices(&servicesA);
            shaderA = parseSloShaderBuffer("bm_same", bytesA.data(), bytesA.size(), &loadedA);
            CShadingContext::installThreadServices(nullptr);
        }
        {
            CShadingContext::installThreadServices(&servicesB);
            shaderB = parseSloShaderBuffer("bm_same", bytesB.data(), bytesB.size(), &loadedB);
            CShadingContext::installThreadServices(nullptr);
        }
        CT_EXPECT(shaderA != nullptr && shaderB != nullptr);
        CT_EXPECT(loadedA != nullptr && loadedB != nullptr && loadedA != loadedB);
        CT_EXPECT(servicesA.lookups.size() == 1 && servicesB.lookups.size() == 1); // each scope's double was asked once, for its own module
        if (loadedA != nullptr && loadedB != nullptr) {
            CT_EXPECT(loadedA->shadeopArray[0] == &dsoA); // the module loaded under double A holds A's operand ...
            CT_EXPECT(loadedB->shadeopArray[0] == &dsoB); // ... and B's holds B's: the two loads of one name did not share slots
            jit.releaseModule(loadedA);
            jit.releaseModule(loadedB);
        }
    }

    // ---- each module runs its own code ------------------------------------------------------------------------------
    {
        const std::vector<unsigned char> codeA = loadertest::compileSlo(constantSource(0.125f, 0.25f, 0.5f), "bm_code.sl");
        const std::vector<unsigned char> codeB = loadertest::compileSlo(constantSource(0.75f, 0.5f, 0.25f), "bm_code.sl");
        CT_EXPECT(!codeA.empty() && !codeB.empty());
        CSloModule *moduleA = nullptr, *moduleB = nullptr;
        CShader *shaderA = parseSloShaderBuffer("bm_code", codeA.data(), codeA.size(), &moduleA);
        CShader *shaderB = parseSloShaderBuffer("bm_code", codeB.data(), codeB.size(), &moduleB);
        CT_EXPECT(shaderA != nullptr && shaderB != nullptr);
        if (shaderA != nullptr && shaderB != nullptr) {
            // both descriptions are alive at once; run B, then A, then B again, each in a child process of its own (the bare harness
            // shades once per context): no run leaks into the next, and each gives its own module's constants
            const loadertest::SIsolatedRun rb = loadertest::runIsolated(h, shaderB);
            const loadertest::SIsolatedRun ra = loadertest::runIsolated(h, shaderA);
            const loadertest::SIsolatedRun rb2 = loadertest::runIsolated(h, shaderB);
            CT_EXPECT(ra.ok && rb.ok && rb2.ok);
            if (ra.ok && rb.ok && rb2.ok) {
                for (int i = 0; i < h.numPoints; i++) {
                    CT_EXPECT_NEAR(ra.result.ciAt(i, 0), 0.125f);
                    CT_EXPECT_NEAR(ra.result.ciAt(i, 1), 0.25f);
                    CT_EXPECT_NEAR(ra.result.ciAt(i, 2), 0.5f);
                    CT_EXPECT_NEAR(rb.result.ciAt(i, 0), 0.75f);
                    CT_EXPECT_NEAR(rb.result.ciAt(i, 1), 0.5f);
                    CT_EXPECT_NEAR(rb.result.ciAt(i, 2), 0.25f);
                    CT_EXPECT_NEAR(rb2.result.ciAt(i, 0), 0.75f);
                }
            }
        }
        // the engine's name-keyed cache knows neither
        CT_EXPECT(!jit.getCachedMetadata("bm_code", info));
        if (moduleA != nullptr)
            jit.releaseModule(moduleA);
        if (moduleB != nullptr)
            jit.releaseModule(moduleB);
    }

    // ---- release: one module goes, the other stays -------------------------------------------------------------------
    jit.releaseModule(ma);
    CT_EXPECT(jit.liveModuleCount() == liveBefore + 1);
    CT_EXPECT(mb->entry != nullptr && mb->shadeopArray[0] == &operandB); // the other module is untouched
    jit.releaseModule(mb);
    CT_EXPECT(jit.liveModuleCount() == liveBefore);

    return contract_test::finish();
}
