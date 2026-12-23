// Spec 043 Phase 2: the tests of the compiler C API that run against the public interface only (RSLCompile.h), linked against
// libRSLCompile (the shared library) or libRSLCompile_static. One program, one mode per ctest entry:
//
//   version        Compiler_ApiVersion        FR-005, SC-009: the library's version, a caller with version 0, 2.0.0 and 1.1.0
//   structsize     Compiler_ApiStructSize     FR-006: a smaller structSize is accepted and read no further (a guard page), 0 is refused
//   capabilities   Compiler_Capabilities      FR-009, SC-010: the bits match the build; .slo and format 3 refused where they cannot be made
//   diagnostics    Compiler_Diagnostics       FR-017, FR-018: records, in source order, equal to today's lines, and an empty stderr
//   cap            Compiler_DiagnosticCap     FR-018: the stored list is capped, the callback sees every record, a 4 KiB message is whole
//   shadeop        Compiler_ShadeopMessagesCaptured   FR-017, O-10: a DSO scan's message is a record, nothing reaches the process
//   preprocess     Compiler_PreprocessErrorsFail      FR-032, O-21: every preprocessor error fails the compile (path half)
//   noexit         Compiler_NoExitCorpus      FR-019, SC-006: no input ends the process; the next compile still works
//
// Usage: test_api <mode> <fixture dir> [more arguments of the mode]
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "RSLCompile.h"

namespace {

    int failures = 0;
#define EXPECT(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            OrRslcStream stream;
            std::string sourceName, message, text;
            uint32_t line;
    };

    struct SCallbackLog {
            std::vector<SRecord> records;
            size_t calls = 0;
    };

    void callback(void *user, const OrRslcDiagnostic *d) {
        auto *log = static_cast<SCallbackLog *>(user);
        ++log->calls;
        log->records.push_back({d->severity, d->category, d->stream, d->sourceName, d->message, d->text, d->line});
    }

    OrRslcSession *makeSession(SCallbackLog *log, const OrRslcOptions *defaults = nullptr) {
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLC_API_VERSION;
        desc.defaults = defaults;
        desc.callback = log != nullptr ? callback : nullptr;
        desc.callbackUser = log;
        OrRslcSession *s = nullptr;
        const OrStatus st = orRslcSessionCreate(&desc, &s);
        EXPECT(st == OR_STATUS_OK && s != nullptr);
        return s;
    }

    struct SCompile {
            OrStatus status = OR_STATUS_ERROR;
            OrRslcResult *result = nullptr;
            ~SCompile() { orRslcResultRelease(result); }
    };

    OrStatus compileFile(OrRslcSession *session, const OrRslcOptions *options, const std::string &in, const std::string &outPath, OrRslcResult **result) {
        OrRslcInput input{};
        input.structSize = sizeof(input);
        input.kind = OR_RSLC_INPUT_PATH;
        input.path = in.c_str();
        OrRslcOutput output{};
        output.structSize = sizeof(output);
        output.kind = OR_RSLC_OUTPUT_PATH;
        output.path = outPath.c_str();
        return orRslcCompile(session, options, &input, &output, result);
    }

    // memory input, memory output (Phase 3): the source's bytes under a logical name
    OrStatus compileMemory(OrRslcSession *session, const OrRslcOptions *options, const std::string &name, const std::string &bytes, OrRslcResult **result) {
        OrRslcInput input{};
        input.structSize = sizeof(input);
        input.kind = OR_RSLC_INPUT_MEMORY;
        input.data = bytes.data();
        input.size = bytes.size();
        input.name = name.c_str();
        return orRslcCompile(session, options, &input, nullptr, result);
    }

    bool fileExists(const std::string &p) {
        struct stat st{};
        return stat(p.c_str(), &st) == 0;
    }

    // True when the directory of `path` holds a leftover temporary of the atomic write: "<name>.tmp-<pid>-<n>" (api/memoryStreams.cpp).
    bool hasTemporaryOf(const std::string &path) {
        const size_t slash = path.rfind('/');
        const std::string dir = slash == std::string::npos ? "." : path.substr(0, slash);
        const std::string prefix = (slash == std::string::npos ? path : path.substr(slash + 1)) + ".tmp-";
        bool found = false;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d))
                if (strncmp(e->d_name, prefix.c_str(), prefix.size()) == 0)
                    found = true;
            closedir(d);
        }
        return found;
    }

    std::string readFile(const std::string &p) {
        std::ifstream f(p, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // ---- version ----------------------------------------------------------------------------------------------------------------

    void modeVersion() {
        EXPECT(orRslcApiVersion() == OR_ABI_VERSION(1, 0, 0));
        EXPECT(OR_RSLC_API_VERSION == OR_ABI_VERSION(1, 0, 0));

        SCallbackLog log;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.callback = callback;
        desc.callbackUser = &log;
        OrRslcSession *s = nullptr;

        desc.apiVersion = 0; // not a version
        EXPECT(orRslcSessionCreate(&desc, &s) == OR_STATUS_BAD_ARGUMENT && s == nullptr);

        desc.apiVersion = OR_ABI_VERSION(2, 0, 0); // another MAJOR: refused, and the record names both versions
        log = SCallbackLog();
        EXPECT(orRslcSessionCreate(&desc, &s) == OR_STATUS_VERSION && s == nullptr);
        EXPECT(log.records.size() == 1);
        if (!log.records.empty()) {
            EXPECT(log.records[0].severity == OR_RSLC_SEVERITY_ERROR && log.records[0].category == OR_RSLC_CATEGORY_USAGE);
            EXPECT(log.records[0].text.find("2.0.0") != std::string::npos);
            EXPECT(log.records[0].text.find("1.0.0") != std::string::npos);
        }

        desc.apiVersion = OR_ABI_VERSION(1, 1, 0); // a newer MINOR: accepted, with one warning record
        log = SCallbackLog();
        EXPECT(orRslcSessionCreate(&desc, &s) == OR_STATUS_OK && s != nullptr);
        EXPECT(log.records.size() == 1);
        if (!log.records.empty()) {
            EXPECT(log.records[0].severity == OR_RSLC_SEVERITY_WARNING);
            EXPECT(log.records[0].text.find("1.1.0") != std::string::npos);
        }
        orRslcSessionDestroy(s);
        s = nullptr;

        desc.apiVersion = OR_RSLC_API_VERSION; // the library's own: accepted, silently
        log = SCallbackLog();
        EXPECT(orRslcSessionCreate(&desc, &s) == OR_STATUS_OK && s != nullptr);
        EXPECT(log.records.empty());
        orRslcSessionDestroy(s);

        EXPECT(orRslcSessionCreate(nullptr, &s) == OR_STATUS_BAD_ARGUMENT);
        EXPECT(orRslcSessionCreate(&desc, nullptr) == OR_STATUS_BAD_ARGUMENT);
        orRslcSessionDestroy(nullptr); // a no-op
    }

    // ---- struct sizes -----------------------------------------------------------------------------------------------------------

    // A buffer whose end is the end of a readable page and whose next page cannot be touched: a library that reads a byte past what
    // the caller said it owns faults.
    struct SGuarded {
            unsigned char *base = nullptr;
            size_t page = 0;
            unsigned char *at = nullptr;
            explicit SGuarded(size_t bytes) {
                page = (size_t)sysconf(_SC_PAGESIZE);
                base = (unsigned char *)mmap(nullptr, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
                mprotect(base + page, page, PROT_NONE);
                at = base + page - bytes;
                std::memset(at, 0, bytes);
            }
            ~SGuarded() { munmap(base, 2 * page); }
    };

    void modeStructSize() {
        // a session desc of 8 bytes (structSize and apiVersion only): accepted, nothing after it is read
        {
            SGuarded g(8);
            auto *d = reinterpret_cast<OrRslcSessionDesc *>(g.at);
            d->structSize = 8;
            d->apiVersion = OR_RSLC_API_VERSION;
            OrRslcSession *s = nullptr;
            EXPECT(orRslcSessionCreate(d, &s) == OR_STATUS_OK && s != nullptr);
            orRslcSessionDestroy(s);
        }
        // a larger structSize than the library knows: accepted (a newer caller)
        {
            std::vector<unsigned char> big(sizeof(OrRslcSessionDesc) + 64, 0);
            auto *d = reinterpret_cast<OrRslcSessionDesc *>(big.data());
            d->structSize = (uint32_t)big.size();
            d->apiVersion = OR_RSLC_API_VERSION;
            OrRslcSession *s = nullptr;
            EXPECT(orRslcSessionCreate(d, &s) == OR_STATUS_OK && s != nullptr);
            orRslcSessionDestroy(s);
        }
        // structSize 0 is refused everywhere
        {
            OrRslcSessionDesc d{};
            d.apiVersion = OR_RSLC_API_VERSION;
            OrRslcSession *s = nullptr;
            EXPECT(orRslcSessionCreate(&d, &s) == OR_STATUS_BAD_ARGUMENT);
            OrRslcCapabilities c{};
            EXPECT(orRslcCapabilities(&c) == OR_STATUS_BAD_ARGUMENT);
        }
        // capabilities: the library fills min(structSize, sizeof) bytes and no more
        {
            SGuarded g(8);
            auto *c = reinterpret_cast<OrRslcCapabilities *>(g.at);
            c->structSize = 8;
            EXPECT(orRslcCapabilities(c) == OR_STATUS_OK);
            EXPECT(c->apiVersion == OR_RSLC_API_VERSION);
        }
        // options, input, output of 8 bytes: accepted (defaults), and the refusals
        SCallbackLog log;
        OrRslcSession *s = makeSession(&log);
        const std::string fixture = "fixtures";
        (void)fixture;
        {
            SGuarded g(8);
            auto *o = reinterpret_cast<OrRslcOptions *>(g.at);
            o->structSize = 8;
            OrRslcResult *r = nullptr;
            OrRslcInput input{};
            input.structSize = sizeof(input);
            input.kind = OR_RSLC_INPUT_PATH;
            input.path = "no-such-file.sl";
            OrRslcOutput output{};
            output.structSize = sizeof(output);
            output.kind = OR_RSLC_OUTPUT_PATH;
            output.path = "structsize-out.rslo";
            const OrStatus st = orRslcCompile(s, o, &input, &output, &r);
            EXPECT(st == OR_STATUS_ERROR); // the options were read (all defaults); the file does not exist
            EXPECT(r != nullptr);
            orRslcResultRelease(r);
        }
        {
            OrRslcOptions o{};
            OrRslcResult *r = nullptr;
            OrRslcInput input{};
            input.structSize = sizeof(input);
            input.kind = OR_RSLC_INPUT_PATH;
            input.path = "no-such-file.sl";
            OrRslcOutput output{};
            output.structSize = sizeof(output);
            output.kind = OR_RSLC_OUTPUT_PATH;
            output.path = "structsize-out.rslo";
            o.structSize = 0;
            EXPECT(orRslcCompile(s, &o, &input, &output, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslcResultRelease(r);
            r = nullptr;
            o.structSize = sizeof(o);
            int marker = 0;
            o.reserved0 = &marker; // must be NULL
            EXPECT(orRslcCompile(s, &o, &input, &output, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslcResultRelease(r);
            r = nullptr;
            o.reserved0 = nullptr;
            o.flags = 0x80000000u; // a flag bit this version does not know
            EXPECT(orRslcCompile(s, &o, &input, &output, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslcResultRelease(r);
            r = nullptr;
            o.flags = 0;
            input.structSize = 0;
            EXPECT(orRslcCompile(s, &o, &input, &output, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslcResultRelease(r);
            r = nullptr;
            input.structSize = sizeof(input);
            output.structSize = 0;
            EXPECT(orRslcCompile(s, &o, &input, &output, &r) == OR_STATUS_BAD_ARGUMENT);
            orRslcResultRelease(r);
            EXPECT(orRslcCompile(s, &o, &input, &output, nullptr) == OR_STATUS_BAD_ARGUMENT); // no result to fill
        }
        orRslcSessionDestroy(s);
    }

    // ---- capabilities -----------------------------------------------------------------------------------------------------------

    void modeCapabilities(bool expectLlvm, const char *fixtureDir) {
        OrRslcCapabilities c{};
        c.structSize = sizeof(c);
        EXPECT(orRslcCapabilities(&c) == OR_STATUS_OK);
        EXPECT(c.apiVersion == OR_RSLC_API_VERSION);
        EXPECT((c.formats & (1u << OR_RSLC_FORMAT_RSLO)) != 0);
        EXPECT(((c.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0) == expectLlvm);
        EXPECT((c.formats & (1u << 3)) == 0); // 3 is reserved
        EXPECT(c.hasLLVM == (expectLlvm ? 1 : 0));
        EXPECT((c.compilableLanguages & (1u << OR_RSLC_LANGUAGE_RSL1)) != 0);
        EXPECT((c.compilableLanguages & (1u << OR_RSLC_LANGUAGE_RSL2)) == 0); // the bit is set in Phase 11 of spec 044, when layer 1 compiles; until then RSL 2.0 is detected, and a
                                                                              // forced -std=rsl2 compiles an RSL 1 source (FR-020) without the bit
        EXPECT((c.detectableLanguages & (1u << OR_RSLC_LANGUAGE_RSL1)) != 0);
        EXPECT((c.detectableLanguages & (1u << OR_RSLC_LANGUAGE_RSL2)) != 0);

        // the formats this image cannot produce: UNSUPPORTED, with a record naming the format
        const std::string clean = std::string(fixtureDir) + "/diag/clean.sl";
        if (!expectLlvm) {
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcOptions o{};
            o.structSize = sizeof(o);
            o.format = OR_RSLC_FORMAT_SLO;
            OrRslcResult *r = nullptr;
            EXPECT(compileFile(s, &o, clean, "capabilities-out.slo", &r) == OR_STATUS_UNSUPPORTED);
            EXPECT(!log.records.empty() && log.records[0].text.find(".slo") != std::string::npos);
            EXPECT(!fileExists("capabilities-out.slo"));
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
        {
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcOptions o{};
            o.structSize = sizeof(o);
            o.format = (OrRslcFormat)3;
            OrRslcResult *r = nullptr;
            EXPECT(compileFile(s, &o, clean, "capabilities-out.oso", &r) == OR_STATUS_UNSUPPORTED);
            EXPECT(!log.records.empty() && log.records[0].text.find("3") != std::string::npos);
            EXPECT(!fileExists("capabilities-out.oso"));
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
        {
            // RSL 2.0 forced on an RSL 1 source: compiles (FR-020), and stamps nothing
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcOptions o{};
            o.structSize = sizeof(o);
            o.language = OR_RSLC_LANGUAGE_RSL2;
            OrRslcResult *r = nullptr;
            EXPECT(compileFile(s, &o, clean, "capabilities-out.rslo", &r) == OR_STATUS_OK);
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
    }

    // ---- diagnostics ------------------------------------------------------------------------------------------------------------

    // stderr is redirected to a file for the duration of a compile: the library must write nothing there
    struct SStderrCapture {
            int saved = -1;
            std::string path;
            explicit SStderrCapture(const std::string &p) : path(p) {
                fflush(stderr);
                saved = dup(2);
                int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(fd, 2);
                close(fd);
            }
            std::string finish() {
                fflush(stderr);
                dup2(saved, 2);
                close(saved);
                saved = -1;
                return readFile(path);
            }
    };
    struct SStdoutCapture {
            int saved = -1;
            std::string path;
            explicit SStdoutCapture(const std::string &p) : path(p) {
                fflush(stdout);
                saved = dup(1);
                int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(fd, 1);
                close(fd);
            }
            std::string finish() {
                fflush(stdout);
                dup2(saved, 1);
                close(saved);
                saved = -1;
                return readFile(path);
            }
    };

    void modeDiagnostics(bool expectLlvm, const char *fixtureDir) {
        const std::string two = std::string(fixtureDir) + "/diag/two_records.sl";
        {
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            SStderrCapture err("diagnostics-stderr.txt");
            SStdoutCapture out("diagnostics-stdout.txt");
            OrRslcResult *r = nullptr;
            const OrStatus st = compileFile(s, nullptr, two, "diagnostics-out.rslo", &r);
            const std::string e = err.finish(), o = out.finish();
            EXPECT(st == OR_STATUS_ERROR);
            EXPECT(e.empty());
            EXPECT(o.empty());
            EXPECT(!fileExists("diagnostics-out.rslo"));
            // two records, in source order, equal to the lines the command line prints
            const std::string warn = two + "(4) Warning: Shader was not expecting a return statement";
            std::vector<SRecord> mine;
            for (const SRecord &rec : log.records)
                if (rec.category != OR_RSLC_CATEGORY_IO)
                    mine.push_back(rec);
            EXPECT_MSG(mine.size() >= 2, "records: %zu", mine.size());
            if (mine.size() >= 2) {
                EXPECT_MSG(mine[0].text == warn, "first record: '%s'", mine[0].text.c_str());
                EXPECT(mine[0].severity == OR_RSLC_SEVERITY_WARNING && mine[0].category == OR_RSLC_CATEGORY_SEMANTIC);
                EXPECT(mine[0].line == 4 && mine[0].sourceName == two && mine[0].stream == OR_RSLC_STREAM_STDERR);
                EXPECT(mine[0].message == "Shader was not expecting a return statement");
                EXPECT_MSG(mine[1].text.rfind(two + "(12) Error: ", 0) == 0, "second record: '%s'", mine[1].text.c_str());
                EXPECT(mine[1].severity == OR_RSLC_SEVERITY_ERROR && mine[1].line == 12);
            }
            // the stored list equals what the callback saw
            const size_t n = orRslcResultDiagnosticCount(r);
            EXPECT(n == log.records.size());
            for (size_t i = 0; i < n && i < log.records.size(); ++i) {
                OrRslcDiagnostic d{};
                d.structSize = sizeof(d);
                EXPECT(orRslcResultDiagnostic(r, i, &d) == OR_STATUS_OK);
                EXPECT(log.records[i].text == d.text);
                char buffer[512];
                size_t needed = 0;
                EXPECT(orRslcFormatDiagnostic(&d, buffer, sizeof(buffer), &needed) == OR_STATUS_OK);
                EXPECT(needed == strlen(d.text) + 1 && std::string(buffer) == d.text);
            }
            uint32_t errors = 0, warnings = 0, dropped = 0;
            orRslcResultCounts(r, &errors, &warnings, &dropped);
            EXPECT(errors >= 1 && warnings == 1 && dropped == 0);
            EXPECT(orRslcResultShaderType(r) == OR_RSLC_SHADER_SURFACE);
            EXPECT(std::string(orRslcResultShaderName(r)) == "two_records");
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
        // one shader per format: the result's fields
        const std::string clean = std::string(fixtureDir) + "/diag/clean.sl";
        for (OrRslcFormat format : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
            if (format == OR_RSLC_FORMAT_SLO && !expectLlvm)
                continue;
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcOptions o{};
            o.structSize = sizeof(o);
            o.format = format;
            OrRslcResult *r = nullptr;
            const std::string outPath = std::string("diagnostics-clean") + (format == OR_RSLC_FORMAT_SLO ? ".slo" : ".rslo");
            EXPECT(compileFile(s, &o, clean, outPath, &r) == OR_STATUS_OK);
            EXPECT(fileExists(outPath));
            EXPECT(!hasTemporaryOf(outPath));
            EXPECT(std::string(orRslcResultShaderName(r)) == "cleandiag");
            EXPECT(orRslcResultShaderType(r) == OR_RSLC_SHADER_SURFACE);
            EXPECT(orRslcResultFormat(r) == format);
            EXPECT(orRslcResultLanguage(r) == OR_RSLC_LANGUAGE_RSL1);
            uint32_t errors = 1, warnings = 1, dropped = 1;
            orRslcResultCounts(r, &errors, &warnings, &dropped);
            EXPECT(errors == 0 && warnings == 0 && dropped == 0);
            EXPECT(orRslcResultHasJitEntry(r) == (format == OR_RSLC_FORMAT_SLO ? 1 : 0));
            EXPECT(orRslcResultPreprocessErrors(r) == 0);
            EXPECT(orRslcResultAborted(r) == OR_RSLC_ABORT_NONE);
            EXPECT(log.records.empty());
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
    }

    void modeCap() {
        // 2,500 statements with one error each (an undeclared symbol): 2,500 errors; the cap keeps 100, drops the rest, and the callback sees all of them
        {
            std::ofstream f("cap-source.sl");
            f << "surface capsurface()\n{\n";
            for (int i = 0; i < 2500; ++i)
                f << "    Ci = undefinedsymbol;\n";
            f << "}\n";
        }
        {
            SCallbackLog log;
            OrRslcOptions defaults{};
            defaults.structSize = sizeof(defaults);
            defaults.maxStoredDiagnostics = 100;
            OrRslcSession *s = makeSession(&log, &defaults);
            OrRslcResult *r = nullptr;
            EXPECT(compileFile(s, nullptr, "cap-source.sl", "cap-out.rslo", &r) == OR_STATUS_ERROR);
            uint32_t errors = 0, warnings = 0, dropped = 0;
            orRslcResultCounts(r, &errors, &warnings, &dropped);
            EXPECT_MSG(errors == 2500, "errors %u", errors);
            EXPECT(orRslcResultDiagnosticCount(r) == 100);
            EXPECT_MSG(dropped == log.calls - 100, "dropped %u, callback saw %zu", dropped, log.calls);
            EXPECT_MSG(log.calls == errors, "callback saw %zu of %u errors", log.calls, errors);
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
        // a message of 4 KiB is kept whole (the front end used to truncate at 1 KiB)
        {
            std::string name(4200, 'q');
            {
                std::ofstream f("cap-long.sl");
                f << "surface longname()\n{\n    Ci = " << name << ";\n}\n";
            }
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcResult *r = nullptr;
            EXPECT(compileFile(s, nullptr, "cap-long.sl", "cap-long.rslo", &r) == OR_STATUS_ERROR);
            bool whole = false;
            for (const SRecord &rec : log.records)
                if (rec.text.size() > 4096 && rec.text.find(name) != std::string::npos)
                    whole = true;
            EXPECT(whole);
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
    }

    // ---- shadeop messages ------------------------------------------------------------------------------------------------------

    void modeShadeop(const char *fixtureDir, const char *moduleDir) {
        const std::string source = std::string(fixtureDir) + "/diag/uses_shadeop.sl";
        SCallbackLog log;
        OrRslcSession *s = makeSession(&log);
        const char *dirs[] = {moduleDir};
        OrRslcOptions o{};
        o.structSize = sizeof(o);
        o.shadeopDirs = dirs;
        o.numShadeopDirs = 1;
        SStderrCapture err("shadeop-stderr.txt");
        SStdoutCapture out("shadeop-stdout.txt");
        OrRslcResult *r = nullptr;
        const OrStatus st = compileFile(s, &o, source, "shadeop-out.rslo", &r);
        const std::string e = err.finish(), so = out.finish();
        (void)st;
        EXPECT_MSG(e.empty(), "stderr: %s", e.c_str());
        EXPECT_MSG(so.empty(), "stdout: %s", so.c_str());
        bool seen = false;
        for (const SRecord &rec : log.records)
            if (rec.category == OR_RSLC_CATEGORY_IO && rec.text.find("interface version") != std::string::npos)
                seen = true;
        EXPECT(seen);
        orRslcResultRelease(r);
        orRslcSessionDestroy(s);
    }

    // ---- preprocessor errors ----------------------------------------------------------------------------------------------------

    // The expected stderr lines of one fixture in the reference file: the "### label: exit N" block's stderr section, without the
    // progress lines ("Compiling x", "... compiled y").
    std::map<std::string, std::vector<std::string>> readReference(const std::string &path) {
        std::map<std::string, std::vector<std::string>> out;
        std::ifstream f(path);
        std::string line, label;
        bool inStderr = false;
        while (std::getline(f, line)) {
            if (line.rfind("### ", 0) == 0) {
                label = line.substr(4, line.find(": exit") - 4);
                inStderr = false;
                out[label];
            }
            else if (line == "--- stderr")
                inStderr = true;
            else if (line.rfind("---", 0) == 0)
                inStderr = false;
            else if (inStderr && line.rfind("Compiling ", 0) != 0 && line.rfind("... compiled ", 0) != 0)
                out[label].push_back(line);
        }
        return out;
    }

    void modePreprocess(const char *reference) {
        const auto expected = readReference(reference);
        EXPECT(!expected.empty());
        const char *failing[] = {"error-directive", "missing-include", "invalid-directive", "unterminated-if", "invalid-redefinition",
                                 "missing-include-and-parse-error", "error-and-syntax-error", "error-and-class-shader"};
        // pass 0: path input and output; pass 1 (Phase 3): the same sources as memory input and memory output, under the same logical name
        for (int pass = 0; pass < 2; ++pass)
            for (const char *name : failing) {
                const std::string source = std::string(name) + ".sl";
                SCallbackLog log;
                OrRslcSession *s = makeSession(&log);
                OrRslcResult *r = nullptr;
                const std::string out = std::string("pp-") + name + ".rslo";
                remove(out.c_str());
                const bool memory = pass == 1;
                const OrStatus st = memory ? compileMemory(s, nullptr, source, readFile(source), &r) : compileFile(s, nullptr, source, out, &r);
                EXPECT_MSG(st == OR_STATUS_ERROR, "%s: status %d", name, (int)st);
                EXPECT_MSG(orRslcResultPreprocessErrors(r) > 0, "%s", name);
                EXPECT_MSG(!fileExists(out), "%s wrote an output file", name);
                EXPECT_MSG(!hasTemporaryOf(out), "%s left a temporary", name);
                if (memory) {
                    const void *data = nullptr;
                    size_t size = 0;
                    EXPECT_MSG(orRslcResultObject(r, &data, &size) != OR_STATUS_OK || size == 0, "%s: a failing memory compile produced an object", name);
                }
                auto it = expected.find(name);
                EXPECT_MSG(it != expected.end(), "%s has no reference", name);
                if (it != expected.end()) {
                    std::vector<std::string> want = it->second;
                    // The one line master prints wrongly: macOS lacked the file name of an "Unterminated #if" (a defect 043 fixes);
                    // the expectation is hand-written, with the name, on both platforms.
                    for (std::string &line : want)
                        if (line.find("Error: Unterminated #if") != std::string::npos)
                            line = source + "(9) Error: Unterminated #if";
                    std::vector<std::string> got;
                    for (const SRecord &rec : log.records)
                        got.push_back(rec.text);
                    EXPECT_MSG(got == want, "%s: %zu records, %zu expected lines (first got '%s')", name, got.size(), want.size(), got.empty() ? "" : got[0].c_str());
                    if (got != want) {
                        for (const std::string &g : got)
                            fprintf(stderr, "  got:  %s\n", g.c_str());
                        for (const std::string &w : want)
                            fprintf(stderr, "  want: %s\n", w.c_str());
                    }
                }
                orRslcResultRelease(r);
                orRslcSessionDestroy(s);
            }
        // only warnings: compiles; the two warnings are records
        {
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcResult *r = nullptr;
            remove("pp-warnings-only.rslo");
            EXPECT(compileFile(s, nullptr, "warnings-only.sl", "pp-warnings-only.rslo", &r) == OR_STATUS_OK);
            EXPECT(fileExists("pp-warnings-only.rslo"));
            EXPECT(orRslcResultPreprocessErrors(r) == 0);
            std::vector<std::string> got, want = expected.at("warnings-only");
            for (const SRecord &rec : log.records)
                got.push_back(rec.text);
            EXPECT(got == want);
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
        // skipped groups (O-24): nothing inside them is reported; the object is written (hand-written expectation)
        {
            SCallbackLog log;
            OrRslcSession *s = makeSession(&log);
            OrRslcResult *r = nullptr;
            remove("pp-skipped-group.rslo");
            EXPECT(compileFile(s, nullptr, "skipped-group.sl", "pp-skipped-group.rslo", &r) == OR_STATUS_OK);
            EXPECT(fileExists("pp-skipped-group.rslo"));
            EXPECT(log.records.empty());
            orRslcResultRelease(r);
            orRslcSessionDestroy(s);
        }
    }

    // ---- no exit ----------------------------------------------------------------------------------------------------------------

    void modeNoExit(const char *badDir, const char *fixtureDir) {
        // every file of corpus.txt, and the ones this program generates: a failure status, at least one record, no output file, the process
        // alive, and the next compile in the same session succeeds
        std::vector<std::pair<std::string, std::string>> inputs; // path, label
        {
            std::ifstream list(std::string(badDir) + "/corpus.txt");
            std::string line;
            while (std::getline(list, line))
                if (!line.empty() && line[0] != '#')
                    inputs.push_back({std::string(badDir) + "/" + line, line});
        }
        auto generate = [&](const std::string &name, const std::string &bytes) {
            std::ofstream f(name, std::ios::binary);
            f.write(bytes.data(), (std::streamsize)bytes.size());
            inputs.push_back({name, "generated " + name});
        };
        generate("gen-zero-bytes.sl", std::string());
        generate("gen-embedded-nul.sl", std::string("surface t() { Ci = 1;\0 Oi = 1; }\n", 33));
        {
            std::string big;
            big.reserve(10u << 20);
            while (big.size() < (10u << 20))
                big += "// a long comment line that is not a shader\n";
            generate("gen-ten-megabytes.sl", big);
        }
        generate("gen-deep-parentheses.sl", "surface t() { Ci = " + std::string(20000, '(') + "1" + std::string(20000, ')') + "; Oi = 1; }\n");
        {
            std::string garbage(4096, '\0');
            unsigned x = 12345;
            for (char &c : garbage) {
                x = x * 1103515245u + 12345u;
                c = (char)((x >> 16) & 0xFF);
            }
            generate("gen-binary-garbage.sl", garbage);
        }
        EXPECT_MSG(inputs.size() >= 25, "%zu inputs", inputs.size());
        SCallbackLog log;
        OrRslcSession *s = makeSession(&log);
        const std::string clean = std::string(fixtureDir) + "/diag/clean.sl";
        for (size_t i = 0; i < inputs.size(); ++i) {
            log.records.clear();
            const std::string out = "noexit-" + std::to_string(i) + ".rslo";
            fprintf(stderr, "noexit [%zu] %s\n", i, inputs[i].second.c_str()); // a crash is attributed by the last line printed
            remove(out.c_str());                                               // a file of an earlier run is not this compile's output
            OrRslcResult *r = nullptr;
            const OrStatus st = compileFile(s, nullptr, inputs[i].first, out, &r);
            EXPECT_MSG(st != OR_STATUS_OK, "%s compiled", inputs[i].second.c_str());
            EXPECT_MSG(r != nullptr, "%s: no result", inputs[i].second.c_str());
            EXPECT_MSG(!log.records.empty(), "%s: no record", inputs[i].second.c_str());
            EXPECT_MSG(!fileExists(out), "%s: an output file exists", inputs[i].second.c_str());
            orRslcResultRelease(r);

            OrRslcResult *next = nullptr;
            EXPECT_MSG(compileFile(s, nullptr, clean, "noexit-next.rslo", &next) == OR_STATUS_OK, "the compile after %s failed", inputs[i].second.c_str());
            orRslcResultRelease(next);
        }
        orRslcSessionDestroy(s);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: test_api <mode> <fixture dir> [...]\n");
        return 2;
    }
    const std::string mode = argv[1];
    const char *fixtures = argv[2];
#ifdef RSLC_TEST_HAVE_LLVM
    const bool llvm = true;
#else
    const bool llvm = false;
#endif
    if (mode == "version")
        modeVersion();
    else if (mode == "structsize")
        modeStructSize();
    else if (mode == "capabilities")
        modeCapabilities(llvm, fixtures);
    else if (mode == "capabilities-static")
        modeCapabilities(false, fixtures);
    else if (mode == "diagnostics")
        modeDiagnostics(llvm, fixtures);
    else if (mode == "cap")
        modeCap();
    else if (mode == "shadeop" && argc >= 4)
        modeShadeop(fixtures, argv[3]);
    else if (mode == "preprocess" && argc >= 4)
        modePreprocess(argv[3]);
    else if (mode == "noexit" && argc >= 4)
        modeNoExit(argv[3], fixtures);
    else {
        fprintf(stderr, "test_api: unknown mode or missing argument\n");
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "test_api %s: %d failure(s)\n", mode.c_str(), failures);
        return 1;
    }
    printf("test_api %s: ok\n", mode.c_str());
    return 0;
}
