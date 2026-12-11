// Spec 052 (libRSLShade) Shade_CompileAndRun (US1 scenario 1, SC-003; tasks T092): a program linked only against libRSLCompile and libRSLShade
// compiles RSL source to memory, loads the bytes, binds an instance, runs a 16 x 16 grid and the result equals the engine oracle's bit for bit,
// in each format the build has. No file is created: TMPDIR points at one empty ScopedTempDir directory and the working directory is another, and
// both are empty at the end.
//
// Usage: rslshade_test_compile_and_run --source=<rsls_surface_params.sl> --oracle=<file>
#include <dirent.h>

#include "compile_support.h"
#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    size_t entriesIn(const std::string &dir) {
        size_t n = 0;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d))
                if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
                    ++n;
            closedir(d);
        }
        else
            return (size_t)-1;
        return n;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string source = argValue(argc, argv, "source"), oracle = argValue(argc, argv, "oracle");
    if (source.empty() || oracle.empty()) {
        fprintf(failStream(), "usage: rslshade_test_compile_and_run --source=<file.sl> --oracle=<file>\n");
        return 2;
    }
    const std::string text = readText(source);
    EXPECT_MSG(!text.empty(), source << " is empty or unreadable");

    // the two scratch directories first (ScopedTempDir reads TMPDIR when it is constructed), then TMPDIR and the working directory on them
    ScopedTempDir tmp("rslshade_tmp");
    ScopedTempDir cwd("rslshade_cwd");
    if (!tmp.ok() || !cwd.ok()) {
        fprintf(failStream(), "no scratch directory\n");
        return 2;
    }
    setenv("TMPDIR", tmp.path().c_str(), 1);
    if (chdir(cwd.path().c_str()) != 0) {
        fprintf(failStream(), "cannot enter the scratch directory\n");
        return 2;
    }

    std::vector<SOracleEntry> entries;
    EXPECT_MSG(readOracleFile(oracle, entries), "the oracle file " << oracle << " cannot be read");
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
        if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
            continue;
        const uint8_t fmt = cf == OR_RSLC_FORMAT_SLO ? 2 : 1;
        const SCompiled compiled = compileSource(text, "rsls_surface_params", cf);
        EXPECT_MSG(compiled.status == OR_STATUS_OK && !compiled.bytes.empty(), "compile: " << compiled.diagnostics);
        if (compiled.bytes.empty())
            continue;
        SCall call;
        OrRslsShader *sh = loadMemory(session, "rsls_surface_params", compiled.bytes.data(), compiled.bytes.size(), formatOf(fmt), &call);
        EXPECT_MSG(sh != nullptr, "load: " << recordsText(call.records));
        if (sh == nullptr)
            continue;
        EXPECT(orRslsShaderType(sh) == OR_RSLS_TYPE_SURFACE && orRslsShaderFormat(sh) == formatOf(fmt));
        EXPECT(std::string(orRslsShaderName(sh)) == "rsls_surface_params");
        OrRslsInstance *in = instantiate(sh, OR_RSLS_ROLE_SURFACE, &call);
        EXPECT_MSG(in != nullptr, "instance: " << recordsText(call.records));
        if (in != nullptr) {
            const SBatch batch = makeBatch(true);
            const SRun run = evaluate(session, in, false, batch);
            EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records));
            bool found = false;
            for (const SOracleEntry &e : entries) {
                if (recordName(e.record) != "rsls_surface_params" || e.record.format != fmt || e.record.shape != 1 || e.record.paramSet != 0)
                    continue;
                found = true;
                EXPECT_MSG(e.record.status == kOracleOk, "the oracle's own run failed");
                EXPECT_MSG(sameBits(run.data, e.data), "the 16 x 16 grid differs from the engine's (" << (fmt == 2 ? "slo" : "rslo") << ")");
            }
            EXPECT_MSG(found, "the oracle file has no record of rsls_surface_params in format " << (int)fmt);
            orRslsInstanceRelease(in);
        }
        orRslsShaderRelease(sh);
    }
    orRslsSessionDestroy(session);

    // no file was created anywhere the library or the compiler could have put one
    EXPECT_MSG(entriesIn(tmp.path()) == 0, "TMPDIR holds " << entriesIn(tmp.path()) << " entries");
    EXPECT_MSG(entriesIn(cwd.path()) == 0, "the working directory holds " << entriesIn(cwd.path()) << " entries");
    return finish("compile and run");
}
