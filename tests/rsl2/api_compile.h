// Spec 044, Phase 6: the library through its C API, the reading of a .rslo text and the EXPECT macros of the compile-time tests that are not in
// test_arrays_fixed.cpp (test_structs.cpp, test_malformed.cpp). The bodies are the ones of test_arrays_fixed.cpp (which keeps its own copy: an existing
// test is not edited); a test program includes this header once, inside its own translation unit.
#ifndef TESTS_RSL2_API_COMPILE_H
#define TESTS_RSL2_API_COMPILE_H

#include <dirent.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "RSLCompile.h"

namespace apic {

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

    std::string envOrDie(const char *name) {
        const char *v = std::getenv(name);
        if (v == nullptr) {
            fprintf(stderr, "api_compile: the environment variable %s is not set\n", name);
            exit(2);
        }
        return v;
    }

    bool contains(const std::string &h, const std::string &n) { return h.find(n) != std::string::npos; }

    // ---- the library through its C API ------------------------------------------------------------------------------------------

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            std::string source;
            uint32_t line;
            std::string message;
    };

    struct SResult {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<SRecord> records;
            std::string object;
            bool haveObject = false;
            size_t count(OrRslcSeverity s) const {
                size_t n = 0;
                for (const SRecord &r : records)
                    n += r.severity == s;
                return n;
            }
            std::string describe() const {
                std::string t = "status " + std::to_string((int)status);
                for (const SRecord &r : records)
                    t += "; " + r.source + "(" + std::to_string(r.line) + ") " + (r.severity == OR_RSLC_SEVERITY_ERROR ? "Error: " : "Warning: ") + r.message;
                return t;
            }
    };

    // One compile of a file (path) or of text (name), with the shader include directories of the environment (and, when given, the directories searched for
    // shadeop modules: Phase 7's Rsl2_Malformed_dso_struct).
    SResult compile(const std::string &pathOrName, const std::string *text, OrRslcLanguage language, OrRslcFormat format, const std::vector<std::string> &includes,
                    const std::vector<std::string> &shadeops = {}) {
        SResult out;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLC_API_VERSION;
        OrRslcSession *session = nullptr;
        if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
            fprintf(stderr, "FAIL: orRslcSessionCreate\n");
            ++failures;
            return out;
        }
        std::vector<const char *> inc;
        for (const std::string &s : includes)
            inc.push_back(s.c_str());
        OrRslcOptions options{};
        options.structSize = sizeof(options);
        options.language = language;
        options.format = format;
        options.includeDirs = inc.data();
        options.numIncludeDirs = inc.size();
        std::vector<const char *> dso;
        for (const std::string &s : shadeops)
            dso.push_back(s.c_str());
        options.shadeopDirs = dso.empty() ? nullptr : dso.data();
        options.numShadeopDirs = dso.size();
        OrRslcInput in{};
        in.structSize = sizeof(in);
        if (text != nullptr) {
            in.kind = OR_RSLC_INPUT_MEMORY;
            in.data = text->data();
            in.size = text->size();
            in.name = pathOrName.c_str();
        }
        else {
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = pathOrName.c_str();
        }
        OrRslcResult *result = nullptr;
        out.status = orRslcCompile(session, &options, &in, nullptr, &result);
        if (result != nullptr) {
            const size_t n = orRslcResultDiagnosticCount(result);
            for (size_t i = 0; i < n; ++i) {
                OrRslcDiagnostic d{};
                d.structSize = sizeof(d);
                if (orRslcResultDiagnostic(result, i, &d) == OR_STATUS_OK)
                    out.records.push_back({d.severity, d.category, d.sourceName != nullptr ? d.sourceName : "", d.line, d.message != nullptr ? d.message : ""});
            }
            const void *data = nullptr;
            size_t size = 0;
            if (orRslcResultObject(result, &data, &size) == OR_STATUS_OK && data != nullptr) {
                out.object.assign((const char *)data, size);
                out.haveObject = true;
            }
            orRslcResultRelease(result);
        }
        orRslcSessionDestroy(session);
        return out;
    }

    std::vector<std::string> includeDirs() { return {envOrDie("SHADER_INCLUDES"), envOrDie("SHIPPED_SRC_DIR")}; }

    SResult compileFile(const std::string &path, OrRslcLanguage language, OrRslcFormat format = OR_RSLC_FORMAT_RSLO) { return compile(path, nullptr, language, format, includeDirs()); }
    SResult compileText(const std::string &name, const std::string &text, OrRslcLanguage language) { return compile(name, &text, language, OR_RSLC_FORMAT_RSLO, includeDirs()); }

    std::string probeSource(const std::string &file) { return envOrDie("RSL2_SRC_DIR") + "/" + file; }

    // ---- reading a .rslo text ---------------------------------------------------------------------------------------------------

    struct SObject {
            std::vector<std::string> init, code;        // the instruction lines, trimmed
            std::map<std::string, std::string> storage; // variable name -> "uniform" or "varying"
    };

    SObject parse(const std::string &object) {
        SObject o;
        std::istringstream in(object);
        std::string line, section;
        while (std::getline(in, line)) {
            if (line.compare(0, 2, "#!") == 0) {
                if (line.compare(0, 7, "#!Init:") == 0)
                    section = "init";
                else if (line.compare(0, 7, "#!Code:") == 0)
                    section = "code";
                else if (line.compare(0, 12, "#!variables:") == 0)
                    section = "variables";
                else if (line.compare(0, 13, "#!parameters:") == 0)
                    section = "parameters";
                continue;
            }
            size_t b = line.find_first_not_of(" \t");
            if (b == std::string::npos)
                continue;
            const std::string t = line.substr(b);
            if (section == "init")
                o.init.push_back(t);
            else if (section == "code")
                o.code.push_back(t);
            else if (section == "variables" || section == "parameters") {
                std::istringstream ls(t);
                std::string storageWord, typeWord, name;
                ls >> storageWord >> typeWord >> name;
                const size_t br = name.find('[');
                if (br != std::string::npos)
                    name.resize(br);
                o.storage[name] = storageWord;
            }
        }
        return o;
    }

    std::string opcodeOf(const std::string &line) {
        const size_t e = line.find_first_of(" \t(");
        return e == std::string::npos ? line : line.substr(0, e);
    }

    size_t countOpcodes(const std::vector<std::string> &lines, const std::string &prefix) {
        size_t n = 0;
        for (const std::string &l : lines)
            n += opcodeOf(l).compare(0, prefix.size(), prefix) == 0;
        return n;
    }

    // the destination (first operand) of the k-th instruction whose opcode starts with `prefix`
    std::string destinationOf(const std::vector<std::string> &lines, const std::string &prefix, size_t k) {
        for (const std::string &l : lines)
            if (opcodeOf(l).compare(0, prefix.size(), prefix) == 0 && k-- == 0) {
                std::istringstream ls(l);
                std::string op, dest;
                ls >> op >> dest;
                return dest;
            }
        return "";
    }

    bool stamped(const std::string &object) { return contains(object, "#!format 2.0"); }

    size_t countMessagesContaining(const SResult &r, const std::string &needle) {
        size_t n = 0;
        for (const SRecord &rec : r.records)
            n += contains(rec.message, needle);
        return n;
    }

} // namespace apic

#endif
