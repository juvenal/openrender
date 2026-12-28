/**
 * tests/rsl2/test_formats_shade.cpp
 *
 * Spec 044, Phase 3: Rsl2_FormatVersions through libRSLShade, the public API only (orRslsShaderLoadMemory). The same objects and modules as
 * test_formats.cpp (the engine's loaders): the library checks the .rslo format itself before it asks the engine (shade/api/load.cpp) and hands the
 * rest to the engine, so a refusal reaches the host as one record whose text is the engine's.
 *
 *   rslo   l0_ok (2.0.0) and l1_ok (2.1.0, #!format 2.0, resizable variables) load, and an evaluation of each over a 64-point batch gives the
 *          hand-computed Ci = (1, 0.5, 0.25) and Oi = Os at every point (the resizable slots do not disturb the other variables); l1_nomarker (2.1.0, no
 *          marker) loads and shades the same; l1_format3 (marker 3.0), v20_format and v20_resizable are refused with the pinned text
 *   slo    the same for the modules of slo_builder.h (JIT builds)
 *
 * Red on the tree before T043 and T044: the library refuses the 2.1.0 object by its minor.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../support/scopedTempDir.h"
#include "facade_support.h"
#include "format_support.h"

using namespace rsl2fmt;

namespace {

    std::string recordsOf(const std::vector<rslstest::SRecord> &records) {
        std::string all;
        for (const rslstest::SRecord &r : records)
            all += r.message + "\n";
        return all;
    }

    // Loads `bytes`, instantiates, evaluates: Ci and Oi against the hand-computed values
    void expectShades(OrRslsSession *session, const std::string &name, const std::string &bytes, OrRslsFormat format) {
        rslsface::SCall call;
        OrRslsShader *shader = rslsface::loadMemory(session, name, bytes.data(), bytes.size(), format, &call);
        RSL2_EXPECT_MSG(shader != nullptr, name << " must load: " << recordsOf(call.records));
        if (shader == nullptr)
            return;
        OrRslsInstance *instance = rslsface::instantiate(shader, OR_RSLS_ROLE_SURFACE, &call);
        RSL2_EXPECT_MSG(instance != nullptr, name << " must instantiate: " << recordsOf(call.records));
        if (instance != nullptr) {
            const rslsparity::SBatch batch = rslsparity::makeBatch(false);
            const rslsface::SRun run = rslsface::evaluate(session, instance, false, batch);
            RSL2_EXPECT_MSG(run.status == OR_STATUS_OK, name << " must evaluate: " << recordsOf(run.records));
            const size_t n = batch.numPoints;
            bool ok = run.status == OR_STATUS_OK && run.data.size() == 6 * n;
            for (size_t i = 0; ok && i < n; ++i) {
                ok = run.data[3 * i + 0] == 1.0f && run.data[3 * i + 1] == 0.5f && run.data[3 * i + 2] == 0.25f;
                for (int k = 0; ok && k < 3; ++k)
                    ok = run.data[3 * n + 3 * i + k] == batch.Os[3 * i + k];
            }
            RSL2_EXPECT_MSG(ok, name << ": Ci is not (1, 0.5, 0.25) or Oi is not Os at every point");
            orRslsInstanceRelease(instance);
        }
        orRslsShaderRelease(shader);
    }

    void expectRefused(OrRslsSession *session, const std::string &name, const std::string &bytes, OrRslsFormat format, const std::string &text) {
        rslsface::SCall call;
        OrRslsShader *shader = rslsface::loadMemory(session, name, bytes.data(), bytes.size(), format, &call);
        RSL2_EXPECT_MSG(shader == nullptr, name << " must be refused");
        RSL2_EXPECT_MSG(call.status != OR_STATUS_OK, name << ": status OK");
        RSL2_EXPECT_MSG(contains(recordsOf(call.records), text), name << ": the refusal must say \"" << text << "\", it says: " << recordsOf(call.records));
        if (shader != nullptr)
            orRslsShaderRelease(shader);
    }

    int rslo(OrRslsSession *session) {
        expectShades(session, "l0_ok", objectBytes("l0_ok.rslo"), OR_RSLS_FORMAT_RSLO);
        expectShades(session, "l1_ok", objectBytes("l1_ok.rslo"), OR_RSLS_FORMAT_RSLO);
        expectShades(session, "l1_nomarker", objectBytes("l1_nomarker.rslo"), OR_RSLS_FORMAT_RSLO);
        expectRefused(session, "l1_format3", objectBytes("l1_format3.rslo"), OR_RSLS_FORMAT_RSLO, rsloFormatUnknown("3.0"));
        expectRefused(session, "v20_format", objectBytes("v20_format.rslo"), OR_RSLS_FORMAT_RSLO, rsloFormatTooOld("2.0.0"));
        expectRefused(session, "v20_resizable", objectBytes("v20_resizable.rslo"), OR_RSLS_FORMAT_RSLO, rsloResizableTooOld("2.0.0"));
        return rslstest::finish("test_rsl2_formats_shade rslo") | (failures() != 0 ? 1 : 0);
    }

#ifdef RSL2_HAVE_JIT
    // The modules are made by a helper program (slo_make.cpp, which links the project's LLVM): this program links libRSLShade, which carries its own
    // hidden copy of LLVM, and a second one in the same process makes LLVM's pass registry initialise twice.
    int slo(OrRslsSession *session) {
        ScopedTempDir dir("rsl2_formats_shade_slo");
        const char *tool = std::getenv("RSL2_SLO_MAKE");
        RSL2_EXPECT_MSG(tool != nullptr, "RSL2_SLO_MAKE is not set");
        if (tool == nullptr)
            return 1;
        const std::string command = std::string("\"") + tool + "\" \"" + dir.path() + "\"";
        RSL2_EXPECT_MSG(std::system(command.c_str()) == 0, "the helper could not build the modules: " << command);
        const std::string pPlain = dir.path() + "/l0_ok.slo", pL1 = dir.path() + "/l1_ok.slo", pOld = dir.path() + "/v22_format.slo";
        expectShades(session, "l0_ok", readFile(pPlain), OR_RSLS_FORMAT_SLO);
        expectShades(session, "l1_ok", readFile(pL1), OR_RSLS_FORMAT_SLO);
        expectRefused(session, "v22_format", readFile(pOld), OR_RSLS_FORMAT_SLO, sloFormatTooOld("2.2.0"));
        expectShades(session, "l1_nomarker", readFile(dir.path() + "/l1_nomarker.slo"), OR_RSLS_FORMAT_SLO);
        expectRefused(session, "l1_format3", readFile(dir.path() + "/l1_format3.slo"), OR_RSLS_FORMAT_SLO, sloFormatUnknown("3.0"));
        return rslstest::finish("test_rsl2_formats_shade slo") | (failures() != 0 ? 1 : 0);
    }
#endif

} // namespace

int main(int argc, char **argv) {
    rslstest::initFailStream();
    if (argc != 2) {
        fprintf(stderr, "usage: test_rsl2_formats_shade rslo|slo\n");
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "slo") {
#ifndef RSL2_HAVE_JIT
        fprintf(stderr, "SKIP: no JIT in this build\n");
        return 77;
#endif
    }
    OrRslsSession *session = rslsface::makeSession();
    if (session == nullptr)
        return 1;
    int rc = 2;
    if (mode == "rslo")
        rc = rslo(session);
#ifdef RSL2_HAVE_JIT
    else if (mode == "slo")
        rc = slo(session);
#endif
    orRslsSessionDestroy(session);
    return rc;
}
