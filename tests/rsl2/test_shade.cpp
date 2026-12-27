// Shade_Rsl2 (spec 044, Story 5, FR-019, SC-006, tasks.md T156 and T157): libRSLShade runs the objects of RSL 2.0 shaders. The public API only (RSLShade.h and RSLCompile.hpp),
// as Shade_CompileAndRun does; the session is destroyed before the program ends and no RiBegin is ever made (O-11).
//
//   compile    consumer_sum.sl2 (a pushed resizable array) compiles to memory in each format the build has, with the language stamp "2.0" (compile-time metadata); the
//              .rslo begins `#!version 2.1.0` and `#!format 2.0`, and an RSL 1 control (a fixed array, no layer-1 construct) `#!version 2.0.0` with no `#!format` line and no
//              stamp (the .slo's version node, 2.3.0, is Rsl2_Stamp's: this program links no LLVM); the compiled bytes equal the object the build made with oshader
//   evaluate   the object loads from the buffer, the instance evaluates the batch of the parity tests, and Ci is the hand-computed (2.5, 0.5, 0.5) at every point of a grid and
//              of a point set, Oi = Os (n = 4: s = 0.25 + 0.5 + 0.75 + 1 = 2.5, arraylength 4 / 8 = 0.5, a[3] * 0.5 = 0.5); n = 2 gives (0.75, 0.25, 0.25)
//   engine     the library's result equals the engine's own, bit for bit: the engine oracle (rslshade_engine_oracle, the engine driven directly as a hider drives it) runs the
//              same shaders from the build's shader directories
//   errors     consumer_sum_err reads a[5] of a length-2 array twice, pops an empty array and gives (0, 0.75, 0.5): the two run-time errors arrive as two records, once each
//              (array index 5 is outside [0, 2); pop of an empty array), and a second evaluation of the instance reports nothing more (once per shader and kind); the engine
//              oracle gives the same pixels
//   struct     struct_resize_defaults (mode 2: structs with member arrays, a resizable array of structs) compiled from its source loads and evaluates to the hand-computed
//              (0.5, 0.4375, 0.625), equal to the engine's
//
// Usage: rsl2_test_shade --shaders=<dir[:dir]> --sources=<dir of .sl2> --includes=<dir> --oracle-exe=<engine_oracle> --work=<scratch dir>
#include <algorithm>
#include <cstdlib>
#include <filesystem>

#include "rslshade/compile_support.h"
#include "rslshade/facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SFormat {
            OrRslsFormat shade;
            OrRslcFormat compile;
            uint8_t oracle;
            const char *ext;
    };

    std::string objectFile(const std::string &dirs, const std::string &name, const char *ext) { return findShaderFile(dirs, name, ext); }

    bool equalBytes(const std::vector<unsigned char> &bytes, const std::string &file) {
        const std::string text = readText(file);
        return !file.empty() && text.size() == bytes.size() && std::memcmp(text.data(), bytes.data(), bytes.size()) == 0;
    }

    struct SCompiledObject {
            SCompiled compiled;
            std::optional<openrender::rslc::ShaderMetadata> metadata;
    };

    SCompiledObject compileSourceFile(const std::string &path, const std::string &includes, OrRslcFormat format) {
        SCompiledFile f = compileFileWithMetadata(path, {includes}, format);
        return {std::move(f.compiled), std::move(f.metadata)};
    }

    // Loads `bytes`, instantiates (the named floats set), evaluates `batch`
    SRun evaluateBytes(OrRslsSession *session, const std::string &name, const std::vector<unsigned char> &bytes, OrRslsFormat format, const SBatch &batch, const std::vector<std::pair<std::string, float>> &sets, std::vector<rslstest::SRecord> *loadRecords = nullptr, int repeat = 1, std::vector<std::vector<rslstest::SRecord>> *perRun = nullptr) {
        SRun none;
        SCall call;
        OrRslsShader *shader = loadMemory(session, name, bytes.data(), bytes.size(), format, &call);
        EXPECT_MSG(shader != nullptr, name << " must load from the buffer: " << recordsText(call.records));
        if (loadRecords != nullptr)
            *loadRecords = call.records;
        if (shader == nullptr)
            return none;
        OrRslsInstance *instance = instantiate(shader, OR_RSLS_ROLE_SURFACE, &call);
        EXPECT_MSG(instance != nullptr, name << " must instantiate: " << recordsText(call.records));
        SRun run;
        if (instance != nullptr) {
            applyParameters(instance, shader, false, sets);
            for (int i = 0; i < repeat; ++i) {
                run = evaluate(session, instance, false, batch);
                if (perRun != nullptr)
                    perRun->push_back(run.records);
            }
            orRslsInstanceRelease(instance);
        }
        orRslsShaderRelease(shader);
        return run;
    }

    // Ci equals `want` at every point, Oi equals Os
    void expectCi(const SRun &run, const SBatch &batch, const float want[3], const std::string &at, bool oiIsOs = true) {
        const size_t n = batch.numPoints;
        EXPECT_MSG(run.status == OR_STATUS_OK && run.data.size() == 6 * n, at << ": the evaluation failed: " << recordsText(run.records));
        if (run.status != OR_STATUS_OK || run.data.size() != 6 * n)
            return;
        size_t bad = 0;
        for (size_t i = 0; i < n; ++i) {
            for (int k = 0; k < 3; ++k) {
                if (run.data[3 * i + k] != want[k])
                    ++bad;
                if (run.data[3 * n + 3 * i + k] != (oiIsOs ? batch.Os[3 * i + k] : 1.0f))
                    ++bad;
            }
        }
        EXPECT_MSG(bad == 0, at << ": " << bad << " values differ from Ci = (" << want[0] << ", " << want[1] << ", " << want[2] << "), Oi = " << (oiIsOs ? "Os" : "1"));
    }

    const SOracleEntry *find(const std::vector<SOracleEntry> &e, uint8_t format, uint8_t shape) {
        for (const SOracleEntry &x : e)
            if (x.record.format == format && x.record.shape == shape && x.record.paramSet == 0)
                return &x;
        return nullptr;
    }

    // The engine oracle reads a shader's two objects from one directory: the build keeps the .slo apart (rsl2_shader SLO_DIR), so the pair is copied into a directory of the test's own
    std::string oracleDir(const std::string &dirs, const std::string &work, const std::string &name) {
        const std::string dir = work + "/oracle_shaders";
        std::filesystem::create_directories(dir);
        for (const char *ext : {"rslo", "slo"}) {
            const std::string from = findShaderFile(dirs, name, ext);
            if (!from.empty())
                std::filesystem::copy_file(from, dir + "/" + name + "." + ext, std::filesystem::copy_options::overwrite_existing);
        }
        return dir;
    }

    // The engine oracle for one shader and one set of named floats
    std::vector<SOracleEntry> oracleOf(const std::string &exe, const std::string &shaderDirs, const std::string &work, const std::string &name, const std::string &set, int number) {
        const std::string dirs = oracleDir(shaderDirs, work, name);
        const std::string out = work + "/oracle_" + name + "_" + std::to_string(number) + ".bin";
        const std::string cmd = "\"" + exe + "\" --shaders=\"" + dirs + "\" --out=\"" + out + "\" --only=" + name + " --paramsets=default" + (set.empty() ? "" : " --set=" + set) +
                                " > \"" + out + ".log\" 2>&1";
        EXPECT_MSG(std::system(cmd.c_str()) == 0, "the oracle failed: " << cmd);
        std::vector<SOracleEntry> entries;
        EXPECT_MSG(readOracleFile(out, entries), "no oracle file " << out);
        return entries;
    }

    size_t countOf(const std::vector<rslstest::SRecord> &records, const std::string &text) {
        size_t n = 0;
        for (const rslstest::SRecord &r : records)
            if (r.message.find(text) != std::string::npos)
                ++n;
        return n;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string dirs = argValue(argc, argv, "shaders"), sources = argValue(argc, argv, "sources"), includes = argValue(argc, argv, "includes"),
                      exe = argValue(argc, argv, "oracle-exe"), work = argValue(argc, argv, "work");
    if (dirs.empty() || sources.empty() || includes.empty() || exe.empty() || work.empty()) {
        fprintf(failStream(), "usage: rsl2_test_shade --shaders=<dirs> --sources=<dir> --includes=<dir> --oracle-exe=<exe> --work=<dir>\n");
        return 2;
    }
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    OrRslsCapabilities caps;
    caps.structSize = sizeof(caps);
    orRslsCapabilities(&caps);
    std::vector<SFormat> formats = {{OR_RSLS_FORMAT_RSLO, OR_RSLC_FORMAT_RSLO, 1, "rslo"}};
    if (caps.hasJit && hasSlo())
        formats.push_back({OR_RSLS_FORMAT_SLO, OR_RSLC_FORMAT_SLO, 2, "slo"});

    const SBatch grid = makeBatch(true), set = makeBatch(false);
    size_t checks = 0;
    for (const SFormat &f : formats) {
        const std::string at = std::string(".") + f.ext;

        // ---- compile: the stamp and the format the stamp needs ------------------------------------------------------------------------------
        SCompiledObject sum = compileSourceFile(sources + "/consumer_sum.sl2", includes, f.compile);
        EXPECT_MSG(sum.compiled.status == OR_STATUS_OK && sum.metadata.has_value(), "consumer_sum" << at << " does not compile: " << sum.compiled.diagnostics);
        if (sum.compiled.status != OR_STATUS_OK || !sum.metadata)
            continue;
        EXPECT_MSG(sum.metadata->languageVersion == "2.0", "consumer_sum" << at << ": languageVersion '" << sum.metadata->languageVersion << "'");
        if (f.oracle == 1) {
            const std::string head(sum.compiled.bytes.begin(), sum.compiled.bytes.begin() + std::min<size_t>(sum.compiled.bytes.size(), 40));
            EXPECT_MSG(head.rfind("#!version 2.1.0\n#!format 2.0\n", 0) == 0, "consumer_sum" << at << " begins: " << head);
        }
        EXPECT_MSG(equalBytes(sum.compiled.bytes, objectFile(dirs, "consumer_sum", f.ext)), "consumer_sum" << at << ": the compiled bytes differ from the object the build made with oshader");
        {
            // an RSL 1 object keeps the old version and no stamp (consumer_control.sl2: a fixed array, nothing of layer 1)
            SCompiledFile cf = compileFileWithMetadata(sources + "/consumer_control.sl2", {includes}, f.compile);
            EXPECT_MSG(cf.compiled.status == OR_STATUS_OK && cf.metadata.has_value(), "consumer_control" << at << ": " << cf.compiled.diagnostics);
            if (cf.metadata) {
                EXPECT_MSG(cf.metadata->languageVersion.empty(), "the RSL 1 control" << at << " carries the language stamp '" << cf.metadata->languageVersion << "'");
                if (f.oracle == 1) {
                    const std::string text(cf.compiled.bytes.begin(), cf.compiled.bytes.end());
                    EXPECT_MSG(text.compare(0, 16, "#!version 2.0.0\n") == 0 && text.find("#!format") == std::string::npos, "the RSL 1 control" << at << " begins: " << text.substr(0, 40));
                }
            }
        }

        // ---- evaluate: the hand-computed values, a grid and a point set --------------------------------------------------------------------------
        const float want4[3] = {2.5f, 0.5f, 0.5f}, want2[3] = {0.75f, 0.25f, 0.25f};
        const SRun g4 = evaluateBytes(session, "consumer_sum", sum.compiled.bytes, f.shade, grid, {});
        expectCi(g4, grid, want4, "consumer_sum" + at + " grid, n = 4");
        const SRun s4 = evaluateBytes(session, "consumer_sum", sum.compiled.bytes, f.shade, set, {});
        expectCi(s4, set, want4, "consumer_sum" + at + " point set, n = 4");
        const SRun g2 = evaluateBytes(session, "consumer_sum", sum.compiled.bytes, f.shade, grid, {{"n", 2.0f}});
        expectCi(g2, grid, want2, "consumer_sum" + at + " grid, n = 2");

        // ---- engine: the library equals the engine's own result, bit for bit ---------------------------------------------------------------------
        {
            const std::vector<SOracleEntry> o4 = oracleOf(exe, dirs, work, "consumer_sum", "", 0), o2 = oracleOf(exe, dirs, work, "consumer_sum", "n=2", 1);
            const SOracleEntry *e = find(o4, f.oracle, 1), *e2 = find(o2, f.oracle, 1), *es = find(o4, f.oracle, 2);
            EXPECT_MSG(e != nullptr && e->record.status == kOracleOk, "consumer_sum" << at << ": the oracle has no grid record");
            EXPECT_MSG(e2 != nullptr && e2->record.status == kOracleOk, "consumer_sum" << at << ": the oracle has no n = 2 record");
            EXPECT_MSG(es != nullptr && es->record.status == kOracleOk, "consumer_sum" << at << ": the oracle has no point-set record");
            if (e != nullptr)
                EXPECT_MSG(sameBits(g4.data, e->data), "consumer_sum" << at << " grid: the library differs from the engine oracle");
            if (e2 != nullptr)
                EXPECT_MSG(sameBits(g2.data, e2->data), "consumer_sum" << at << " grid, n = 2: the library differs from the engine oracle");
            if (es != nullptr)
                EXPECT_MSG(sameBits(s4.data, es->data), "consumer_sum" << at << " point set: the library differs from the engine oracle");
        }

        // ---- errors: two records, once each, and nothing more on a second evaluation ------------------------------------------------------------
        {
            SCompiledObject err = compileSourceFile(sources + "/consumer_sum_err.sl2", includes, f.compile);
            EXPECT_MSG(err.compiled.status == OR_STATUS_OK, "consumer_sum_err" << at << " does not compile: " << err.compiled.diagnostics);
            if (err.compiled.status == OR_STATUS_OK) {
                std::vector<std::vector<rslstest::SRecord>> perRun;
                const SRun r = evaluateBytes(session, "consumer_sum_err", err.compiled.bytes, f.shade, grid, {}, nullptr, 2, &perRun);
                const float wantErr[3] = {0.0f, 0.75f, 0.5f};
                expectCi(r, grid, wantErr, "consumer_sum_err" + at);
                EXPECT_MSG(perRun.size() == 2, "two evaluations expected");
                if (perRun.size() == 2) {
                    EXPECT_MSG(countOf(perRun[0], "array index 5 is outside [0, 2)") == 1, "consumer_sum_err" << at << ": first evaluation: " << recordsText(perRun[0]));
                    EXPECT_MSG(countOf(perRun[0], "pop of an empty array") == 1, "consumer_sum_err" << at << ": first evaluation: " << recordsText(perRun[0]));
                    EXPECT_MSG(perRun[0].size() == 2, "consumer_sum_err" << at << ": " << perRun[0].size() << " records, want exactly the two run-time errors: " << recordsText(perRun[0]));
                    EXPECT_MSG(perRun[1].empty(), "consumer_sum_err" << at << ": the second evaluation reported again: " << recordsText(perRun[1]));
                }
                const std::vector<SOracleEntry> oe = oracleOf(exe, dirs, work, "consumer_sum_err", "", 2);
                const SOracleEntry *e = find(oe, f.oracle, 1);
                EXPECT_MSG(e != nullptr && e->record.status == kOracleOk, "consumer_sum_err" << at << ": the oracle has no record");
                if (e != nullptr)
                    EXPECT_MSG(sameBits(r.data, e->data), "consumer_sum_err" << at << ": the library differs from the engine oracle");
            }
        }

        // ---- struct: a shader with structs, member arrays and a resizable array of structs ------------------------------------------------------------
        {
            SCompiledObject st = compileSourceFile(sources + "/struct_resize_defaults.sl2", includes, f.compile);
            EXPECT_MSG(st.compiled.status == OR_STATUS_OK, "struct_resize_defaults" << at << " does not compile: " << st.compiled.diagnostics);
            if (st.compiled.status == OR_STATUS_OK) {
                const float wantStruct[3] = {0.5f, 0.4375f, 0.625f};
                const SRun r = evaluateBytes(session, "struct_resize_defaults", st.compiled.bytes, f.shade, grid, {{"mode", 2.0f}});
                expectCi(r, grid, wantStruct, "struct_resize_defaults" + at + " mode 2", false);
                const std::vector<SOracleEntry> oe = oracleOf(exe, dirs, work, "struct_resize_defaults", "mode=2", 3);
                const SOracleEntry *e = find(oe, f.oracle, 1);
                EXPECT_MSG(e != nullptr && e->record.status == kOracleOk, "struct_resize_defaults" << at << ": the oracle has no record");
                if (e != nullptr)
                    EXPECT_MSG(sameBits(r.data, e->data), "struct_resize_defaults" << at << ": the library differs from the engine oracle");
            }
        }
        ++checks;
    }
    EXPECT(checks == formats.size());
    printf("Shade_Rsl2: %zu format(s) checked\n", checks);
    orRslsSessionDestroy(session);
    return finish("rsl2 shade");
}
