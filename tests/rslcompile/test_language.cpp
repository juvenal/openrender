// Spec 043 Phase 5, language level (FR-014, FR-015, SC-005, US5): the tests of RSL 2.0 detection and refusal against the public interface only
// (RSLCompile.h), linked against libRSLCompile. One program, one mode per ctest entry; every path comes in as --key=value.
//
//   detection    Compiler_Detection    the 138 shipped shaders and shaders/includes are RSL 1 (no false positive); each fixture of
//                                      fixtures/rsl2 is RSL 2.0 with the expected construct phrase, file and line (mapped through #line);
//                                      each near miss is RSL 1
//   refused      Compiler_Rsl2Refused  an RSL 2.0 source, in auto and forced RSL 2: UNSUPPORTED, no object, one record of category language (a struct source compiles since spec 044 Phase 6)
//                                      with the approved text; a preprocessor error makes it ERROR, never UNSUPPORTED
//   forcersl1    Compiler_ForceRsl1    forced RSL 1 on each fixture: the RSL 1 parser's own error, status ERROR, no object, no crash
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "RSLCompile.h"

namespace {

    int failures = 0;
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    std::map<std::string, std::string> args;
    std::string arg(const char *key) {
        auto it = args.find(key);
        if (it == args.end()) {
            fprintf(stderr, "test_language: --%s is required\n", key);
            exit(2);
        }
        return it->second;
    }

    std::string readFile(const std::string &p, bool *ok = nullptr) {
        std::ifstream f(p, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        if (ok != nullptr)
            *ok = (bool)f;
        return ss.str();
    }

    std::vector<std::string> listDir(const std::string &dir, const char *suffix) {
        std::vector<std::string> names;
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d)) {
                const std::string n = e->d_name;
                const size_t k = strlen(suffix);
                if (n.size() > k && n.compare(n.size() - k, k, suffix) == 0)
                    names.push_back(n);
            }
            closedir(d);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            std::string sourceName, message, text;
            uint32_t line;
    };
    struct SLog {
            std::vector<SRecord> records;
    };
    void callback(void *user, const OrRslcDiagnostic *d) {
        static_cast<SLog *>(user)->records.push_back({d->severity, d->category, d->sourceName, d->message, d->text, d->line});
    }

    struct SRun {
            OrStatus status = OR_STATUS_ERROR;
            OrRslcLanguage level = OR_RSLC_LANGUAGE_AUTO; // what detect reported, or the result's language of a compile
            bool hasObject = false;
            uint32_t errors = 0;
            std::vector<SRecord> records;
    };

    // detect = true: orRslcDetectLanguage; false: a compile to memory
    SRun run(const std::string &path, OrRslcLanguage language, bool detect, bool memoryInput = false) {
        SLog log;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLC_API_VERSION;
        desc.callback = callback;
        desc.callbackUser = &log;
        OrRslcSession *s = nullptr;
        SRun r;
        if (orRslcSessionCreate(&desc, &s) != OR_STATUS_OK)
            return r;
        const std::string includes = arg("includes"), shaders = arg("shaders"), fixtures = arg("fixtures"), rsl2 = arg("rsl2");
        const char *inc[] = {rsl2.c_str(), fixtures.c_str(), includes.c_str(), shaders.c_str()};
        OrRslcOptions opt{};
        opt.structSize = sizeof(opt);
        opt.includeDirs = inc;
        opt.numIncludeDirs = 4;
        opt.language = language;
        std::string bytes;
        OrRslcInput in{};
        in.structSize = sizeof(in);
        if (memoryInput) {
            bytes = readFile(path);
            in.kind = OR_RSLC_INPUT_MEMORY;
            in.data = bytes.data();
            in.size = bytes.size();
            const size_t slash = path.rfind('/');
            static std::string name;
            name = slash == std::string::npos ? path : path.substr(slash + 1);
            in.name = name.c_str();
        }
        else {
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = path.c_str();
        }
        OrRslcResult *result = nullptr;
        if (detect) {
            OrRslcLanguage level = OR_RSLC_LANGUAGE_AUTO;
            r.status = orRslcDetectLanguage(s, &opt, &in, &level, &result);
            r.level = level;
        }
        else {
            r.status = orRslcCompile(s, &opt, &in, nullptr, &result);
            if (result != nullptr)
                r.level = orRslcResultLanguage(result);
        }
        if (result != nullptr) {
            uint32_t w = 0, d = 0;
            orRslcResultCounts(result, &r.errors, &w, &d);
            const void *data = nullptr;
            size_t size = 0;
            r.hasObject = orRslcResultObject(result, &data, &size) == OR_STATUS_OK && size > 0;
            orRslcResultRelease(result);
        }
        r.records = log.records;
        orRslcSessionDestroy(s);
        return r;
    }

    struct SFixture {
            const char *file, *phrase, *sourceSuffix;
            uint32_t line;
            const char *refusal; // what the compile is refused for, after "not supported by this library version yet: " (contracts/diagnostics.md section 1); null: this build compiles it
    };
    // the first construct of each fixture, as the detection names it, and the refusal text of the construct this build does not compile; the file is the one the line
    // belongs to. A class or a method is spec 045's, a struct or a resizable array spec 044's (planned for spec 044 until its phase builds it: a struct
    // definition compiles since Phase 6 and a resizable array of a basic type since Phase 9, so those entries have no refusal and "refused" checks that they compile)
    const SFixture rsl2Fixtures[] = {
        {"struct.sl", "a struct definition", "struct.sl", 4, nullptr},
        {"class.sl", "a class shader", "class.sl", 3, "a class shader (planned for spec 045)"},
        {"method.sl", "a shader method", "method.sl", 3, "a shader method (planned for spec 045)"},
        {"resizable.sl", "a resizable array", "resizable.sl", 4, nullptr},
        {"include-struct.sl", "a struct definition", "rsl2_header.h", 2, nullptr},
    };
    const char *nearMisses[] = {"nm-formal-array.sl", "nm-comment-string.sl", "nm-user-functions.sl", "nm-shader-name.sl"};

    bool endsWith(const std::string &s, const std::string &suffix) {
        return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    // ---- detection --------------------------------------------------------------------------------------------------------------

    void modeDetection() {
        // zero false positives over the shipped corpus
        size_t checked = 0;
        // the shipped library and the test-only shaders moved out of it (GitHub #290: --test-shaders, optional), 138 together
        std::vector<std::string> corpus = {arg("shaders")};
        if (args.find("test-shaders") != args.end())
            corpus.push_back(arg("test-shaders"));
        for (const std::string &dir : corpus)
            for (const std::string &n : listDir(dir, ".sl")) {
                SRun r = run(dir + "/" + n, OR_RSLC_LANGUAGE_AUTO, true);
                ++checked;
                EXPECT_MSG(r.status == OR_STATUS_OK && r.level == OR_RSLC_LANGUAGE_RSL1, "%s: status %d, level %d (a shipped shader is RSL 1)", n.c_str(), (int)r.status, (int)r.level);
            }
        EXPECT_MSG(checked == 138, "%zu shaders", checked);
        size_t headers = 0;
        for (const std::string &n : listDir(arg("includes"), ".slh")) {
            SRun r = run(arg("includes") + "/" + n, OR_RSLC_LANGUAGE_AUTO, true);
            ++headers;
            EXPECT_MSG(r.level == OR_RSLC_LANGUAGE_RSL1, "%s: level %d (a shipped header is RSL 1)", n.c_str(), (int)r.level);
        }
        EXPECT_MSG(headers > 0, "no header under %s", arg("includes").c_str());
        // each construct: RSL 2.0, the phrase, the file and the line
        for (const SFixture &f : rsl2Fixtures) {
            for (bool memory : {false, true}) {
                SRun r = run(arg("rsl2") + "/" + f.file, OR_RSLC_LANGUAGE_AUTO, true, memory);
                EXPECT_MSG(r.status == OR_STATUS_OK && r.level == OR_RSLC_LANGUAGE_RSL2, "%s%s: status %d, level %d", f.file, memory ? " (memory)" : "", (int)r.status, (int)r.level);
                const SRecord *info = nullptr;
                for (const SRecord &rec : r.records)
                    if (rec.category == OR_RSLC_CATEGORY_LANGUAGE)
                        info = &rec;
                EXPECT_MSG(info != nullptr, "%s: no language record", f.file);
                if (info != nullptr) {
                    EXPECT_MSG(info->message.find(f.phrase) != std::string::npos, "%s: message '%s' lacks '%s'", f.file, info->message.c_str(), f.phrase);
                    EXPECT_MSG(info->line == f.line, "%s: line %u, expected %u", f.file, info->line, f.line);
                    EXPECT_MSG(endsWith(info->sourceName, f.sourceSuffix), "%s: file '%s', expected ...%s", f.file, info->sourceName.c_str(), f.sourceSuffix);
                }
            }
        }
        for (const char *n : nearMisses) {
            SRun r = run(arg("rsl2") + "/" + n, OR_RSLC_LANGUAGE_AUTO, true);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.level == OR_RSLC_LANGUAGE_RSL1, "%s: status %d, level %d (a near miss is RSL 1)", n, (int)r.status, (int)r.level);
        }
        printf("Compiler_Detection: %zu shaders and %zu headers RSL 1; %zu fixtures RSL 2.0; %zu near misses RSL 1\n", checked, headers, sizeof(rsl2Fixtures) / sizeof(rsl2Fixtures[0]), sizeof(nearMisses) / sizeof(nearMisses[0]));
    }

    // ---- refused ----------------------------------------------------------------------------------------------------------------

    void modeRefused() {
        for (const SFixture &f : rsl2Fixtures) {
            for (OrRslcLanguage language : {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2}) {
                SRun r = run(arg("rsl2") + "/" + f.file, language, false);
                if (f.refusal == nullptr) { // a construct this build compiles: an object, the RSL 2.0 level, no language record
                    EXPECT_MSG(r.status == OR_STATUS_OK && r.hasObject && r.level == OR_RSLC_LANGUAGE_RSL2, "%s (language %d): status %d, object %d, level %d", f.file, (int)language, (int)r.status,
                               (int)r.hasObject, (int)r.level);
                    for (const SRecord &rec : r.records)
                        EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "%s (language %d): a language record '%s'", f.file, (int)language, rec.text.c_str());
                    continue;
                }
                EXPECT_MSG(r.status == OR_STATUS_UNSUPPORTED && !r.hasObject, "%s (language %d): status %d, object %d", f.file, (int)language, (int)r.status, (int)r.hasObject);
                EXPECT_MSG(r.level == OR_RSLC_LANGUAGE_RSL2, "%s: result level %d", f.file, (int)r.level);
                size_t languageRecords = 0;
                for (const SRecord &rec : r.records) {
                    if (rec.category != OR_RSLC_CATEGORY_LANGUAGE)
                        continue;
                    ++languageRecords;
                    EXPECT_MSG(rec.severity == OR_RSLC_SEVERITY_ERROR, "%s: severity %d", f.file, (int)rec.severity);
                    // the same record under auto and under a forced RSL 2.0 (FR-021): the construct names itself, the forced level has no text of its own any more
                    const std::string tail = "(" + std::to_string(f.line) + ") Error: not supported by this library version yet: " + f.refusal;
                    EXPECT_MSG(endsWith(rec.text, tail) && rec.text.find(f.sourceSuffix) != std::string::npos, "%s (language %d): text '%s'", f.file, (int)language, rec.text.c_str());
                }
                EXPECT_MSG(languageRecords == 1, "%s (language %d): %zu language records", f.file, (int)language, languageRecords);
            }
        }
        // forced RSL 2.0 on a plain RSL 1 source compiles, at the RSL 2.0 level, with no language record (FR-020: it stamps nothing; O-23's refusal is gone)
        {
            SRun r = run(arg("shaders") + "/plastic.sl", OR_RSLC_LANGUAGE_RSL2, false);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.hasObject && r.level == OR_RSLC_LANGUAGE_RSL2, "forced RSL 2.0 on plastic.sl: status %d, object %d, level %d", (int)r.status, (int)r.hasObject,
                       (int)r.level);
            for (const SRecord &rec : r.records)
                EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "forced RSL 2.0 on plastic.sl: a language record '%s'", rec.text.c_str());
        }
        // a preprocessor error wins: ERROR, never UNSUPPORTED, and no language record
        for (OrRslcLanguage language : {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2}) {
            for (const char *name : {"error-and-class-shader.sl", "error-directive.sl"}) {
                SRun r = run(arg("fixtures") + "/pp/" + name, language, false);
                const bool classShaderAuto = language == OR_RSLC_LANGUAGE_AUTO || std::string(name) != "error-and-class-shader.sl";
                (void)classShaderAuto;
                EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.hasObject, "%s (language %d): status %d (a preprocessor error is ERROR)", name, (int)language, (int)r.status);
                for (const SRecord &rec : r.records)
                    EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "%s (language %d): a language record '%s' next to a preprocessor error", name, (int)language, rec.text.c_str());
            }
        }
        // RSL 1 compiles as before and reports its level
        {
            SRun r = run(arg("shaders") + "/plastic.sl", OR_RSLC_LANGUAGE_AUTO, false);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.hasObject && r.level == OR_RSLC_LANGUAGE_RSL1, "plastic.sl: status %d, level %d", (int)r.status, (int)r.level);
        }
    }

    // ---- forced RSL 1 ------------------------------------------------------------------------------------------------------------

    void modeForceRsl1() {
        for (const SFixture &f : rsl2Fixtures) {
            SRun r = run(arg("rsl2") + "/" + f.file, OR_RSLC_LANGUAGE_RSL1, false);
            EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.hasObject, "%s: forced RSL 1: status %d, object %d (the RSL 1 parser must refuse it, never compile it)", f.file, (int)r.status, (int)r.hasObject);
            size_t own = 0;
            for (const SRecord &rec : r.records) {
                EXPECT_MSG(rec.category != OR_RSLC_CATEGORY_LANGUAGE, "%s: forced RSL 1 printed the language refusal '%s'", f.file, rec.text.c_str());
                if (rec.severity == OR_RSLC_SEVERITY_ERROR && (rec.category == OR_RSLC_CATEGORY_SYNTAX || rec.category == OR_RSLC_CATEGORY_SEMANTIC))
                    ++own;
            }
            EXPECT_MSG(own >= 1, "%s: no error record of the RSL 1 parser", f.file);
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: test_language <mode> [--key=value ...]\n");
        return 2;
    }
    const std::string mode = argv[1];
    for (int i = 2; i < argc; ++i)
        if (!strncmp(argv[i], "--", 2)) {
            const char *eq = strchr(argv[i], '=');
            if (eq != nullptr)
                args[std::string(argv[i] + 2, (size_t)(eq - argv[i] - 2))] = eq + 1;
        }
    if (mode == "detection")
        modeDetection();
    else if (mode == "refused")
        modeRefused();
    else if (mode == "forcersl1")
        modeForceRsl1();
    else {
        fprintf(stderr, "test_language: unknown mode '%s'\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "test_language %s: %d failure(s)\n", mode.c_str(), failures);
        return 1;
    }
    printf("test_language %s: ok\n", mode.c_str());
    return 0;
}
