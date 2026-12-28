/**
 * tests/rsl2/test_formats_info.cpp
 *
 * Spec 044, Phase 3: the readers of libRSLInfo (the inspection parser rsloGet, the metadata readers, sloinfo). The program links libRSLInfo and never
 * libRSLRuntime (gotcha 42); the engine's loaders are test_formats.cpp, libRSLShade's test_formats_shade.cpp.
 *
 *   info          Rsl2_FormatVersions_Info   rsloGet over the objects of test_formats.cpp: l0_ok, l1_ok and l1_nomarker load; l1_format3, v20_format and v20_resizable are
 *                 refused with the pinned text (this parser reports to stdout, as rsloerror does today); an object of a newer MINOR (2.9.0, the
 *                 l0_ok body) loads with exactly one "newer than" line on stderr and nothing on stdout (the shared verdict, 2026-12-23; GitHub #442)
 *   metadata      Rsl2_MetadataLanguage      ShaderMetadata::languageVersion is "2.0" for the hand-written l1_ok.rslo and for an l1_ok.slo and "" for
 *                 the 2.0.0 object, a plain .slo and a shipped shader; `sloinfo` prints a language line, `\tlanguage "2.0"`, right after the header line
 *                 and only when the field is set (so the 138 recorded outputs do not change, Sloinfo_Output137)
 *   compiletime   a compile that is made to use a layer-1 construct (the observer seam) gives compile-time metadata equal to the reader's view of the
 *                 object it wrote, in both formats, with languageVersion "2.0"; an RSL 1 compile gives ""
 *
 * Red on the tree before T044 and T046: the parser refuses the 2.1.0 object by its minor, languageVersion is "" for every object and sloinfo prints no
 * language line.
 */

#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../support/scopedTempDir.h"
#include "compile_support.h"
#include "format_support.h"
#include "libshader/include/openrender/ShaderMetadata.h"
#ifdef RSL2_HAVE_JIT
#include "slo_builder.h"
#endif

using namespace rsl2fmt;
using openrender::shading::EMetadataStatus;
using openrender::shading::ShaderMetadata;

// The inspection parser of libRSLInfo (src/libshader/runtime/rslo.h declares them with its own TYPE_* enumerators, which collide with common/rendererc.h's
// that ShaderMetadata.h includes: gotcha 42's note, the metadata reader renames them around the include; this program only needs the two functions)
struct TRSLObjectShader;
extern "C" {
TRSLObjectShader *rsloGet(const char *, const char *);
void rsloDelete(TRSLObjectShader *);
}

namespace {

    // stdout and stderr to files for a scope
    class CCapture {
        public:
            explicit CCapture(const std::string &dir) : outPath_(dir + "/cap_out.txt"), errPath_(dir + "/cap_err.txt") {
                fflush(stdout);
                fflush(stderr);
                savedOut_ = dup(1);
                savedErr_ = dup(2);
                redirect(1, outPath_);
                redirect(2, errPath_);
            }
            ~CCapture() { restore(); }
            std::string finish() {
                restore();
                return readFile(outPath_) + readFile(errPath_);
            }
            // after finish(): the two streams apart
            std::string out() const { return readFile(outPath_); }
            std::string err() const { return readFile(errPath_); }

        private:
            static void redirect(int fd, const std::string &path) {
                const int f = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(f, fd);
                close(f);
            }
            void restore() {
                if (savedOut_ < 0)
                    return;
                fflush(stdout);
                fflush(stderr);
                dup2(savedOut_, 1);
                dup2(savedErr_, 2);
                close(savedOut_);
                close(savedErr_);
                savedOut_ = savedErr_ = -1;
            }
            std::string outPath_, errPath_;
            int savedOut_ = -1, savedErr_ = -1;
    };

    // ---- info -------------------------------------------------------------------------------------------------------------------------------

    void infoRefused(const std::string &dir, const char *file, const std::string &text) {
        std::string output;
        TRSLObjectShader *s = nullptr;
        {
            CCapture capture(dir);
            s = rsloGet(objectPath(file).c_str(), nullptr);
            output = capture.finish();
        }
        RSL2_EXPECT_MSG(s == nullptr, file << " must be refused");
        RSL2_EXPECT_MSG(contains(output, text), file << ": the refusal must say \"" << text << "\", it says: " << output);
        if (s != nullptr)
            rsloDelete(s);
    }

    int info() {
        ScopedTempDir dir("rsl2_formats_info");
        for (const char *file : {"l0_ok.rslo", "l1_ok.rslo", "l1_nomarker.rslo"}) {
            std::string output;
            TRSLObjectShader *s = nullptr;
            {
                CCapture capture(dir.path());
                s = rsloGet(objectPath(file).c_str(), nullptr);
                output = capture.finish();
            }
            RSL2_EXPECT_MSG(s != nullptr, file << " must load: " << output);
            if (s != nullptr)
                rsloDelete(s);
        }
        // a newer MINOR of the same MAJOR loads, with one line that says so (mutation: the parser refuses it and this fails)
        {
            std::string body = readFile(objectPath("l0_ok.rslo"));
            const size_t eol = body.find('\n');
            RSL2_EXPECT_MSG(body.compare(0, 9, "#!version") == 0 && eol != std::string::npos, "l0_ok.rslo does not start with a #!version line");
            if (eol != std::string::npos) {
                const std::string path = dir.path() + "/newer_minor.rslo";
                writeFile(path, "#!version 2.9.0" + body.substr(eol));
                std::string output, out, err;
                TRSLObjectShader *s = nullptr;
                {
                    CCapture capture(dir.path());
                    s = rsloGet(path.c_str(), nullptr);
                    output = capture.finish();
                    out = capture.out();
                    err = capture.err();
                }
                RSL2_EXPECT_MSG(s != nullptr, "a 2.9.0 .rslo must load: " << output);
                auto count = [](const std::string &text) {
                    size_t n = 0;
                    for (size_t at = text.find("newer than"); at != std::string::npos; at = text.find("newer than", at + 1))
                        ++n;
                    return n;
                };
                // the one line is on stderr and stdout stays empty (GitHub #442: a caller prints the metadata on stdout)
                RSL2_EXPECT_MSG(count(err) == 1, "a 2.9.0 .rslo must give one \"newer than\" line on stderr, it gives " << count(err) << ": " << err);
                RSL2_EXPECT_MSG(out.empty(), "a 2.9.0 .rslo must write nothing on stdout, it writes: " << out);
                if (s != nullptr)
                    rsloDelete(s);
            }
        }
        infoRefused(dir.path(), "l1_format3.rslo", rsloFormatUnknown("3.0"));
        infoRefused(dir.path(), "v20_format.rslo", rsloFormatTooOld("2.0.0"));
        infoRefused(dir.path(), "v20_resizable.rslo", rsloResizableTooOld("2.0.0"));
        return failures() != 0 ? 1 : 0;
    }

    // ---- metadata ---------------------------------------------------------------------------------------------------------------------------

    // `sloinfo <path>` to a string
    std::string sloinfoOf(const std::string &dir, const std::string &path) {
        const char *bin = std::getenv("SLOINFO_BIN");
        if (bin == nullptr)
            return "<SLOINFO_BIN is not set>";
        const std::string out = dir + "/sloinfo_out.txt";
        const std::string cmd = std::string("\"") + bin + "\" \"" + path + "\" > \"" + out + "\" 2>&1";
        if (std::system(cmd.c_str()) != 0)
            return "<sloinfo failed>\n" + readFile(out);
        return readFile(out);
    }

    // Line `index` of `text` (0-based), without its newline; "<none>" when there is no such line
    std::string lineOf(const std::string &text, size_t index) {
        size_t start = 0;
        for (size_t i = 0; i < index; ++i) {
            start = text.find('\n', start);
            if (start == std::string::npos)
                return "<none>";
            ++start;
        }
        const size_t end = text.find('\n', start);
        return text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }

    bool hasLanguageLine(const std::string &text) {
        return contains(text, "\n\tlanguage ");
    }

    void expectLanguage(const std::string &dir, const std::string &path, const char *format, const std::string &expected, const char *what) {
        const ShaderMetadata m = openrender::shading::describeShaderFile(path.c_str(), format, nullptr);
        RSL2_EXPECT_MSG(m.status == EMetadataStatus::Found, what << ": the reader did not find " << path);
        RSL2_EXPECT_MSG(m.languageVersion == expected, what << ": languageVersion \"" << m.languageVersion << "\", expected \"" << expected << "\"");
        const std::string text = sloinfoOf(dir, path);
        if (expected.empty()) {
            RSL2_EXPECT_MSG(!hasLanguageLine(text), what << ": sloinfo prints a language line for an RSL 1 object:\n"
                                                         << text);
        }
        else {
            RSL2_EXPECT_MSG(lineOf(text, 1) == "\tlanguage \"" + expected + "\"", what << ": the line after the header is \"" << lineOf(text, 1) << "\":\n"
                                                                                       << text);
        }
    }

    int metadata() {
        ScopedTempDir dir("rsl2_formats_metadata");
        expectLanguage(dir.path(), objectPath("l1_ok.rslo"), "rslo", "2.0", "l1_ok.rslo");
        expectLanguage(dir.path(), objectPath("l0_ok.rslo"), "rslo", "", "l0_ok.rslo");
        const char *shipped = std::getenv("SHIPPED_SHADER_DIR");
        RSL2_EXPECT_MSG(shipped != nullptr, "SHIPPED_SHADER_DIR is not set");
        if (shipped != nullptr) {
            expectLanguage(dir.path(), std::string(shipped) + "/matte.rslo", "rslo", "", "shipped matte.rslo");
#ifdef RSL2_HAVE_JIT
            expectLanguage(dir.path(), std::string(shipped) + "/matte.slo", "slo", "", "shipped matte.slo");
#endif
        }
#ifdef RSL2_HAVE_JIT
        SSloSpec l1;
        l1.minor = 3;
        l1.formatNode = "2.0";
        l1.resizableVar = true;
        const std::string pL1 = buildSlo(dir.path(), "l1_ok", l1);
        SSloSpec plain;
        const std::string pPlain = buildSlo(dir.path(), "l0_ok", plain);
        RSL2_EXPECT_MSG(!pL1.empty() && !pPlain.empty(), "oshader --jit could not build the modules (OSHADER_BIN)");
        if (!pL1.empty() && !pPlain.empty()) {
            expectLanguage(dir.path(), pL1, "slo", "2.0", "l1_ok.slo");
            expectLanguage(dir.path(), pPlain, "slo", "", "plain .slo");
        }
#endif
        return failures() != 0 ? 1 : 0;
    }

    // ---- compiletime ------------------------------------------------------------------------------------------------------------------------

    void compareWithReader(const std::string &dir, const rsl2c::SOutcome &out, const char *format, const std::string &expectedLanguage, const char *what) {
        RSL2_EXPECT_MSG(out.status == OR_STATUS_OK && out.haveObject && out.haveMetadata, what << ": the compile gave no object or no metadata");
        if (!out.haveObject)
            return;
        const std::string path = dir + "/" + what + "." + format;
        writeFile(path, out.object);
        const ShaderMetadata m = openrender::shading::describeShaderFile(path.c_str(), format, nullptr);
        RSL2_EXPECT_MSG(m.status == EMetadataStatus::Found, what << ": the reader did not find the object");
        RSL2_EXPECT_MSG(out.metaLanguageVersion == m.languageVersion, what << ": compile-time \"" << out.metaLanguageVersion << "\", reader \"" << m.languageVersion << "\"");
        RSL2_EXPECT_MSG(out.metaLanguageVersion == expectedLanguage, what << ": languageVersion \"" << out.metaLanguageVersion << "\", expected \"" << expectedLanguage << "\"");
        RSL2_EXPECT_MSG(out.metaName == m.name, what << ": name \"" << out.metaName << "\" and \"" << m.name << "\"");
    }

    int compiletime() {
        ScopedTempDir dir("rsl2_formats_compiletime");
        const std::string source = "surface probe()\n{\n    Ci = color(1, 0.5, 0.25);\n    Oi = Os;\n}\n";
        compareWithReader(dir.path(), rsl2c::compileSource(source, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO), "rslo", "", "rsl1_rslo");
        compareWithReader(dir.path(), rsl2c::compileSource(source, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO, "probe.sl2", true), "rslo", "2.0", "stamped_rslo");
#ifdef RSL2_HAVE_JIT
        if (rsl2c::jitAvailable()) {
            compareWithReader(dir.path(), rsl2c::compileSource(source, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO), "slo", "", "rsl1_slo");
            compareWithReader(dir.path(), rsl2c::compileSource(source, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO, "probe.sl2", true), "slo", "2.0", "stamped_slo");
        }
#endif
        return failures() != 0 ? 1 : 0;
    }

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc != 2) {
        fprintf(stderr, "usage: test_rsl2_formats_info info|metadata|compiletime\n");
        return 2;
    }
    const std::string mode = argv[1];
    int rc = 2;
    if (mode == "info")
        rc = info();
    else if (mode == "metadata")
        rc = metadata();
    else if (mode == "compiletime")
        rc = compiletime();
    if (rc == 0)
        printf("test_rsl2_formats_info %s: ok\n", mode.c_str());
    return rc;
}
