// Rsl2_MetadataEqualsReader (spec 044, FR-022, SC-006, tasks.md T156 and T157): the metadata the compiler reports at compile time equals, field for field and bit for bit,
// what spec 033's reader (describeShaderFile, libRSLInfo) finds in the object the same compile produced, for RSL 2.0 shaders that use structs, arrays of structs and
// resizable arrays, in each format the build offers (the comparison of Compiler_MetadataEqualsReader, spec 043, whose compare() this file copies: that test is an
// existing file and stays as it is). Besides the equality:
//
//   language   a layer-1 shader has languageVersion "2.0" on both sides, an RSL 1 control (an array local, no layer-1 construct) has "1.0" on both
//   locals     the locals stay unpublished (FR-022, Q5): the shaders hold struct and array locals and both sides list none
//   parameters a layer-1 shader's parameters are exactly the declared ones (a struct or a resizable local never becomes a parameter)
//
// One program linking libRSLCompile and libRSLInfo (FR-026 allows it: the parsers' prefixes differ), as Compiler_MetadataEqualsReader does.
//
// Usage: rsl2_test_metadata --sources=<dir of .sl2> --names=<a,b,c> --control=<name> --parameters=<name>=<p1,p2>+... --includes=<dir> --work=<scratch dir>
#include <sys/stat.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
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
            fprintf(stderr, "rsl2_test_metadata: --%s is required\n", key);
            exit(2);
        }
        return it->second;
    }

    std::vector<std::string> split(const std::string &s, char sep) {
        std::vector<std::string> out;
        std::stringstream ss(s);
        std::string item;
        while (std::getline(ss, item, sep))
            if (!item.empty())
                out.push_back(item);
        return out;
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
    const std::string sources = arg("sources"), includes = arg("includes"), work = arg("work"), control = arg("control");
    const std::vector<std::string> names = split(arg("names"), ',');
    // the declared parameters of each layer-1 shader: name=p1,p2;name=p1
    std::map<std::string, std::vector<std::string>> declared;
    for (const std::string &entry : split(arg("parameters"), '+')) {
        const size_t eq = entry.find('=');
        if (eq != std::string::npos)
            declared[entry.substr(0, eq)] = split(entry.substr(eq + 1), ',');
        if (eq != std::string::npos && entry.substr(eq + 1) == "-") // `-`: no parameter
            declared[entry.substr(0, eq)].clear();
    }
    mkdir(work.c_str(), 0777);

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

    std::vector<std::string> all = names;
    all.push_back(control);
    size_t compared = 0;
    for (OrRslcFormat f : formats) {
        const char *ext = f == OR_RSLC_FORMAT_SLO ? "slo" : "rslo";
        for (const std::string &n : all) {
            const bool isControl = n == control;
            const char *dirs[] = {includes.c_str(), sources.c_str()};
            OrRslcOptions opt{};
            opt.structSize = sizeof(opt);
            opt.includeDirs = dirs;
            opt.numIncludeDirs = 2;
            opt.format = f;
            // the control is RSL 1 source: `auto` leaves it RSL 1; the layer-1 shaders compile at the RSL 2.0 level as the build compiles them (-std=rsl2)
            opt.language = isControl ? OR_RSLC_LANGUAGE_AUTO : OR_RSLC_LANGUAGE_RSL2;
            const std::string source = sources + "/" + n + ".sl2", object = work + "/" + n + "." + ext;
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
            const std::string at = n + "." + ext;
            // the language stamp, on both sides
            const std::string wantLanguage = isControl ? "1.0" : "2.0";
            EXPECT_MSG(wantLanguage == m.languageVersion, "%s: compile-time languageVersion '%s', want '%s'", at.c_str(), m.languageVersion, wantLanguage.c_str());
            EXPECT_MSG(wantLanguage == ref.languageVersion, "%s: the reader's languageVersion '%s', want '%s'", at.c_str(), ref.languageVersion.c_str(), wantLanguage.c_str());
            // FR-022: the locals stay unpublished, whatever the shader declares inside
            EXPECT_MSG(m.numLocals == 0 && ref.locals.empty(), "%s: %zu locals at compile time and %zu in the reader (FR-022: none)", at.c_str(), m.numLocals, ref.locals.size());
            // the parameters are exactly the declared ones
            const auto d = declared.find(n);
            if (d != declared.end()) {
                EXPECT_MSG(m.numParameters == d->second.size(), "%s: %zu parameters, the source declares %zu", at.c_str(), m.numParameters, d->second.size());
                for (size_t i = 0; i < d->second.size() && i < m.numParameters; ++i) {
                    OrRslcParameter p{};
                    p.structSize = sizeof(p);
                    EXPECT_MSG(orRslcResultParameter(r, i, &p) == OR_STATUS_OK && d->second[i] == p.name, "%s: parameter %zu is not '%s'", at.c_str(), i, d->second[i].c_str());
                }
            }
            ++compared;
            orRslcResultRelease(r);
        }
    }
    orRslcSessionDestroy(session);
    printf("Rsl2_MetadataEqualsReader: %zu objects compared\n", compared);
    EXPECT_MSG(compared == all.size() * formats.size(), "%zu objects compared, %zu expected", compared, all.size() * formats.size());
    if (failures != 0) {
        fprintf(stderr, "rsl2_test_metadata: %d failure(s)\n", failures);
        return 1;
    }
    return 0;
}
