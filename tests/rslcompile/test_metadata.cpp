// Compiler_MetadataEqualsReader (spec 043, FR-022, SC-005, tasks.md T105): the metadata the library reports at compile time equals what
// spec 033's reader (describeShaderFile, libRSLInfo) finds in the object the same compile produced, field for field, for each of the 138 shipped
// shaders in each format the build offers. One program linking libRSLCompile and libRSLInfo (FR-026 allows it: the parsers' prefixes differ).
//
// The typed defaults are compared bit for bit; a failed compile has OR_RSLC_METADATA_NO_SHADER and nothing half filled.
//
// Usage: test_metadata --shaders=<dir> [--test-shaders=<dir>] --includes=<dir> --work=<scratch dir>
#include <sys/stat.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <map>
#include <string>
#include <vector>

#include "RSLCompile.h"
#include "libshader/include/openrender/ShaderMetadata.h"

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
            fprintf(stderr, "test_metadata: --%s is required\n", key);
            exit(2);
        }
        return it->second;
    }

    uint32_t bitsOf(float f) {
        uint32_t u;
        memcpy(&u, &f, sizeof(u));
        return u;
    }

    struct SSpan {
            std::string label;
            size_t errors = 0;
    };

    void compare(const std::string &label, const OrRslcShaderMetadata &m, OrRslcResult *result, const openrender::shading::ShaderMetadata &ref) {
        using openrender::shading::EMetadataStatus;
        EXPECT_MSG(ref.status == EMetadataStatus::Found, "%s: the reader did not find the object (status %d)", label.c_str(), (int)ref.status);
        if (ref.status != EMetadataStatus::Found)
            return;
        EXPECT_MSG(m.status == OR_RSLC_METADATA_FOUND, "%s: status %d", label.c_str(), (int)m.status);
        EXPECT_MSG(ref.format == m.format, "%s: format '%s' against '%s'", label.c_str(), m.format, ref.format.c_str());
        EXPECT_MSG(ref.typeName == m.typeName, "%s: typeName '%s' against '%s'", label.c_str(), m.typeName, ref.typeName.c_str());
        EXPECT_MSG(ref.name == m.name, "%s: name '%s' against '%s'", label.c_str(), m.name, ref.name.c_str());
        EXPECT_MSG(ref.formatVersion == m.formatVersion, "%s: formatVersion '%s' against '%s'", label.c_str(), m.formatVersion, ref.formatVersion.c_str());
        EXPECT_MSG(ref.languageVersion == m.languageVersion, "%s: languageVersion '%s' against '%s'", label.c_str(), m.languageVersion, ref.languageVersion.c_str());
        EXPECT_MSG(ref.usedParameters == m.usedParameters, "%s: usedParameters %d against %d", label.c_str(), m.usedParameters, ref.usedParameters);
        EXPECT_MSG((ref.hasJitEntry ? 1 : 0) == m.hasJitEntry, "%s: hasJitEntry %d against %d", label.c_str(), m.hasJitEntry, ref.hasJitEntry ? 1 : 0);
        EXPECT_MSG(ref.parameters.size() == m.numParameters, "%s: %zu parameters against %zu", label.c_str(), m.numParameters, ref.parameters.size());
        EXPECT_MSG(ref.locals.size() == m.numLocals, "%s: %zu locals against %zu", label.c_str(), m.numLocals, ref.locals.size());
        for (size_t i = 0; i < ref.parameters.size() && i < m.numParameters; ++i) {
            const openrender::shading::ShaderParameterMetadata &q = ref.parameters[i];
            OrRslcParameter p{};
            p.structSize = sizeof(p);
            EXPECT_MSG(orRslcResultParameter(result, i, &p) == OR_STATUS_OK, "%s: parameter %zu is not available", label.c_str(), i);
            const std::string at = label + " parameter " + q.name;
            EXPECT_MSG(q.name == p.name, "%s: name '%s' (index %zu)", at.c_str(), p.name, i);
            EXPECT_MSG((int)q.type == (int)p.type, "%s: type %d against %d", at.c_str(), (int)p.type, (int)q.type);
            EXPECT_MSG(q.typeName == p.typeName, "%s: typeName '%s' against '%s'", at.c_str(), p.typeName, q.typeName.c_str());
            EXPECT_MSG(q.storage == p.storage, "%s: storage '%s' against '%s'", at.c_str(), p.storage, q.storage.c_str());
            EXPECT_MSG(q.arraySize == p.arraySize, "%s: arraySize %d against %d", at.c_str(), p.arraySize, q.arraySize);
            EXPECT_MSG((q.output ? 1 : 0) == p.output, "%s: output %d against %d", at.c_str(), p.output, q.output ? 1 : 0);
            EXPECT_MSG(q.space == p.space, "%s: space '%s' against '%s'", at.c_str(), p.space, q.space.c_str());
            EXPECT_MSG((q.hasTypedDefault ? 1 : 0) == p.hasTypedDefault, "%s: hasTypedDefault %d against %d", at.c_str(), p.hasTypedDefault, q.hasTypedDefault ? 1 : 0);
            EXPECT_MSG(q.defaultText == p.defaultText, "%s: defaultText '%s' against '%s'", at.c_str(), p.defaultText, q.defaultText.c_str());
            EXPECT_MSG(q.defaultFloats.size() == p.numDefaultFloats, "%s: %zu default floats against %zu", at.c_str(), p.numDefaultFloats, q.defaultFloats.size());
            for (size_t k = 0; k < q.defaultFloats.size() && k < p.numDefaultFloats; ++k)
                EXPECT_MSG(bitsOf(q.defaultFloats[k]) == bitsOf(p.defaultFloats[k]), "%s: default float %zu: %.9g against %.9g", at.c_str(), k, p.defaultFloats[k], q.defaultFloats[k]);
            EXPECT_MSG(q.defaultStrings.size() == p.numDefaultStrings, "%s: %zu default strings against %zu", at.c_str(), p.numDefaultStrings, q.defaultStrings.size());
            for (size_t k = 0; k < q.defaultStrings.size() && k < p.numDefaultStrings; ++k)
                EXPECT_MSG(q.defaultStrings[k] == p.defaultStrings[k], "%s: default string %zu: '%s' against '%s'", at.c_str(), k, p.defaultStrings[k], q.defaultStrings[k].c_str());
        }
    }

} // namespace

int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i)
        if (!strncmp(argv[i], "--", 2)) {
            const char *eq = strchr(argv[i], '=');
            if (eq != nullptr)
                args[std::string(argv[i] + 2, (size_t)(eq - argv[i] - 2))] = eq + 1;
        }
    const std::string shaders = arg("shaders"), includes = arg("includes"), work = arg("work");
    mkdir(work.c_str(), 0777);
    // the shipped library and the test-only shaders moved out of it (GitHub #290: --test-shaders, optional), 138 together
    std::vector<std::string> corpus = {shaders};
    if (args.find("test-shaders") != args.end())
        corpus.push_back(arg("test-shaders"));
    std::vector<std::string> names;
    std::map<std::string, std::string> dirOf;
    for (const std::string &dir : corpus)
        if (DIR *d = opendir(dir.c_str())) {
            while (dirent *e = readdir(d)) {
                const std::string n = e->d_name;
                if (n.size() > 3 && n.compare(n.size() - 3, 3, ".sl") == 0) {
                    names.push_back(n.substr(0, n.size() - 3));
                    dirOf[names.back()] = dir;
                }
            }
            closedir(d);
        }
    std::sort(names.begin(), names.end());
    if (names.size() != 138) {
        fprintf(stderr, "%zu shaders under %s and --test-shaders (expected 138)\n", names.size(), shaders.c_str());
        return 2;
    }

    OrRslcCapabilities caps{};
    caps.structSize = sizeof(caps);
    orRslcCapabilities(&caps);
    std::vector<OrRslcFormat> formats = {OR_RSLC_FORMAT_RSLO};
    if (caps.formats & (1u << OR_RSLC_FORMAT_SLO))
        formats.push_back(OR_RSLC_FORMAT_SLO);

    OrRslcSessionDesc desc{};
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLC_API_VERSION;
    OrRslcSession *session = nullptr;
    if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK)
        return 2;
    size_t compared = 0;
    for (OrRslcFormat f : formats) {
        const char *ext = f == OR_RSLC_FORMAT_SLO ? "slo" : "rslo";
        for (const std::string &n : names) {
            const std::string &dir = dirOf[n];
            const char *dirs[] = {includes.c_str(), dir.c_str()};
            OrRslcOptions opt{};
            opt.structSize = sizeof(opt);
            opt.includeDirs = dirs;
            opt.numIncludeDirs = 2;
            opt.format = f;
            const std::string source = dir + "/" + n + ".sl", object = work + "/" + n + "." + ext;
            OrRslcInput in{};
            in.structSize = sizeof(in);
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = source.c_str();
            OrRslcOutput out{};
            out.structSize = sizeof(out);
            out.kind = OR_RSLC_OUTPUT_PATH;
            out.path = object.c_str();
            OrRslcResult *r = nullptr;
            const OrStatus st = orRslcCompile(session, &opt, &in, &out, &r);
            EXPECT_MSG(st == OR_STATUS_OK && r != nullptr, "%s.%s: compile status %d", n.c_str(), ext, (int)st);
            if (st != OR_STATUS_OK || r == nullptr) {
                orRslcResultRelease(r);
                continue;
            }
            OrRslcShaderMetadata m{};
            m.structSize = sizeof(m);
            const OrStatus ms = orRslcResultMetadata(r, &m);
            EXPECT_MSG(ms == OR_STATUS_OK && m.status == OR_RSLC_METADATA_FOUND, "%s.%s: no metadata (call status %d, metadata status %d)", n.c_str(), ext, (int)ms, (int)m.status);
            if (ms != OR_STATUS_OK || m.status != OR_RSLC_METADATA_FOUND) {
                orRslcResultRelease(r);
                continue;
            }
            const openrender::shading::ShaderMetadata ref = openrender::shading::describeShaderFile(object.c_str(), ext, nullptr);
            compare(n + "." + ext, m, r, ref);
            ++compared;
            orRslcResultRelease(r);
        }
    }
    // the parameter forms the shipped shaders may not cover (fixtures/metadata)
    const char *dirs[] = {includes.c_str(), shaders.c_str()};
    if (args.count("extra") != 0) {
        for (OrRslcFormat f : formats) {
            const char *ext = f == OR_RSLC_FORMAT_SLO ? "slo" : "rslo";
            if (DIR *d = opendir(arg("extra").c_str())) {
                std::vector<std::string> sources;
                while (dirent *e = readdir(d)) {
                    const std::string n = e->d_name;
                    if (n.size() > 3 && n.compare(n.size() - 3, 3, ".sl") == 0)
                        sources.push_back(n);
                }
                closedir(d);
                std::sort(sources.begin(), sources.end());
                EXPECT_MSG(!sources.empty(), "no source under %s", arg("extra").c_str());
                for (const std::string &n : sources) {
                    OrRslcOptions opt{};
                    opt.structSize = sizeof(opt);
                    opt.includeDirs = dirs;
                    opt.numIncludeDirs = 2;
                    opt.format = f;
                    const std::string source = arg("extra") + "/" + n, object = work + "/extra-" + n + "." + ext;
                    OrRslcInput in{};
                    in.structSize = sizeof(in);
                    in.kind = OR_RSLC_INPUT_PATH;
                    in.path = source.c_str();
                    OrRslcOutput out{};
                    out.structSize = sizeof(out);
                    out.kind = OR_RSLC_OUTPUT_PATH;
                    out.path = object.c_str();
                    OrRslcResult *r = nullptr;
                    const OrStatus st = orRslcCompile(session, &opt, &in, &out, &r);
                    EXPECT_MSG(st == OR_STATUS_OK && r != nullptr, "%s.%s: compile status %d", n.c_str(), ext, (int)st);
                    if (st == OR_STATUS_OK && r != nullptr) {
                        OrRslcShaderMetadata m{};
                        m.structSize = sizeof(m);
                        EXPECT_MSG(orRslcResultMetadata(r, &m) == OR_STATUS_OK && m.status == OR_RSLC_METADATA_FOUND, "%s.%s: no metadata", n.c_str(), ext);
                        compare(n + "." + ext, m, r, openrender::shading::describeShaderFile(object.c_str(), ext, nullptr));
                        ++compared;
                    }
                    orRslcResultRelease(r);
                }
            }
        }
    }
    // a failed compile: no shader, nothing half filled
    {
        const std::string bad = work + "/bad.sl";
        FILE *f = fopen(bad.c_str(), "wb");
        const char *text = "surface broken( { Ci = ; }\n";
        fwrite(text, 1, strlen(text), f);
        fclose(f);
        OrRslcInput in{};
        in.structSize = sizeof(in);
        in.kind = OR_RSLC_INPUT_PATH;
        in.path = bad.c_str();
        OrRslcResult *r = nullptr;
        const OrStatus st = orRslcCompile(session, nullptr, &in, nullptr, &r);
        EXPECT_MSG(st == OR_STATUS_ERROR && r != nullptr, "the failing compile: status %d", (int)st);
        OrRslcShaderMetadata m{};
        m.structSize = sizeof(m);
        m.numParameters = 99;
        orRslcResultMetadata(r, &m);
        EXPECT_MSG(m.status == OR_RSLC_METADATA_NO_SHADER, "a failed compile: metadata status %d", (int)m.status);
        EXPECT_MSG(m.numParameters == 0 && m.numLocals == 0, "a failed compile: %zu parameters, %zu locals", m.numParameters, m.numLocals);
        EXPECT_MSG(m.name == nullptr || m.name[0] == '\0', "a failed compile: a name");
        OrRslcParameter p{};
        p.structSize = sizeof(p);
        EXPECT_MSG(orRslcResultParameter(r, 0, &p) != OR_STATUS_OK, "a failed compile: a parameter");
        orRslcResultRelease(r);
    }
    orRslcSessionDestroy(session);
    printf("Compiler_MetadataEqualsReader: %zu objects compared\n", compared);
    if (failures != 0) {
        fprintf(stderr, "test_metadata: %d failure(s)\n", failures);
        return 1;
    }
    return 0;
}
