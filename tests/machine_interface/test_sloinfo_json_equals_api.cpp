// Sloinfo_JsonEqualsApi (spec 067, T027; FR-021 to FR-023, SC-007, D14).
//
// `sloinfo --json` prints what the shader-metadata API says and nothing else. For each of the 138 shaders (the shipped directory and the test
// probes' directory), in each format the build has, this program runs sloinfo ONCE per format with every file of the format as arguments (one
// process, one array), reads the array and compares each printed object, member by member, with describeShaderFile(path, nullptr, nullptr) read
// in this process: the status, the format, the type, the name, the versions, usedParameters and hasJitEntry, and for each parameter its name,
// type, typeName, storage, arraySize, output, space and the default (defaultFloats, defaultStrings or defaultText). A field the format does not
// record is absent and no other field is present (FR-023): the set of member names is compared as well as the values. It validates every
// object with mi_schema against sloinfo.schema.json, and checks that copies of a found object without `name`, without `parameters` and, for a
// .slo, without `hasJitEntry` are refused by the schema (D14).
//
// This program links libRSLInfo (the API side) and the driver; it never links the renderer or libRSLRuntime.
//
//   argv[1]  the sloinfo program
//   argv[2]  the schema checker (mi_schema)
//   argv[3]  DEVNOTES_DETAILS/machine-interface/sloinfo.schema.json
//   argv[4]  the formats to check: "rslo" or "rslo,slo"
//   argv[5]  the build tree's shipped shaders directory
//   argv[6]  the build tree's test-probe shaders directory
//
// It runs in its own working directory (build/tests/machine_interface/work/<test name>) and writes its scratch files there.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "libshader/include/openrender/ShaderMetadata.h"
#include "mi_driver.h"
#include "mi_json.h"

using namespace openrender::shading;
namespace fs = std::filesystem;

namespace {

    constexpr size_t kShaderCount = 138; // 59 shipped and 79 test probes: the count the other 138-shader checks use

    int g_failed = 0, g_passed = 0;
#define EXPECT(cond)                                                               \
    do {                                                                           \
        if (cond)                                                                  \
            ++g_passed;                                                            \
        else {                                                                     \
            ++g_failed;                                                            \
            std::fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
        }                                                                          \
    } while (0)

    using mi::SJson;

    const char *typeWord(EVariableType type) {
        switch (type) {
            case TYPE_FLOAT:
                return "float";
            case TYPE_COLOR:
                return "color";
            case TYPE_POINT:
                return "point";
            case TYPE_VECTOR:
                return "vector";
            case TYPE_NORMAL:
                return "normal";
            case TYPE_MATRIX:
                return "matrix";
            case TYPE_STRING:
                return "string";
            default:
                return "?";
        }
    }

    // The member names of an object, in the order printed; a name twice is a defect, and shows as a count that does not match the set
    std::set<std::string> memberNames(const SJson &object, bool &duplicates) {
        std::set<std::string> names;
        for (const auto &member : object.members)
            names.insert(member.first);
        duplicates = names.size() != object.members.size();
        return names;
    }

    bool isString(const SJson *v, const std::string &text) { return v != nullptr && v->kind == SJson::EKind::String && v->text == text; }
    bool isInteger(const SJson *v, long long number) { return v != nullptr && v->kind == SJson::EKind::Number && v->integral && v->text == std::to_string(number); }
    bool isBool(const SJson *v, bool flag) { return v != nullptr && v->kind == SJson::EKind::Boolean && v->flag == flag; }

    // A float reads back to the very float (a value that is not finite is one of three strings)
    bool sameFloat(const SJson &v, float expected) {
        if (v.kind == SJson::EKind::String) {
            if (std::isnan(expected))
                return v.text == "NaN";
            if (std::isinf(expected))
                return v.text == (expected > 0 ? "Infinity" : "-Infinity");
            return false;
        }
        if (v.kind != SJson::EKind::Number || !std::isfinite(expected))
            return false;
        const float read = std::strtof(v.text.c_str(), nullptr);
        return std::memcmp(&read, &expected, sizeof(float)) == 0;
    }

    void compareParameter(const SJson &object, const ShaderParameterMetadata &p, const std::string &format, const std::string &where) {
        std::set<std::string> want = {"name", "type", "typeName", "storage", "arraySize", "output"};
        const bool numeric = p.type != TYPE_STRING;
        if (!p.space.empty())
            want.insert("space");
        if (p.hasTypedDefault)
            want.insert(numeric ? "defaultFloats" : "defaultStrings");
        if (format == "slo")
            want.insert("defaultText");

        bool duplicates = false;
        const std::set<std::string> got = memberNames(object, duplicates);
        EXPECT(object.kind == SJson::EKind::Object);
        EXPECT(!duplicates);
        if (got != want) {
            std::string list;
            for (const auto &name : got)
                list += " " + name;
            std::fprintf(stderr, "  %s: members are:%s\n", where.c_str(), list.c_str());
        }
        EXPECT(got == want);

        EXPECT(isString(object.find("name"), p.name));
        EXPECT(isString(object.find("type"), typeWord(p.type)));
        EXPECT(isString(object.find("typeName"), p.typeName));
        EXPECT(isString(object.find("storage"), p.storage));
        EXPECT(isInteger(object.find("arraySize"), p.arraySize));
        EXPECT(isBool(object.find("output"), p.output));
        if (!p.space.empty())
            EXPECT(isString(object.find("space"), p.space));
        if (p.hasTypedDefault && numeric) {
            const SJson *floats = object.find("defaultFloats");
            EXPECT(floats != nullptr && floats->kind == SJson::EKind::Array && floats->items.size() == p.defaultFloats.size());
            if (floats != nullptr && floats->items.size() == p.defaultFloats.size())
                for (size_t i = 0; i < p.defaultFloats.size(); i++)
                    EXPECT(sameFloat(floats->items[i], p.defaultFloats[i]));
        }
        if (p.hasTypedDefault && !numeric) {
            const SJson *strings = object.find("defaultStrings");
            EXPECT(strings != nullptr && strings->kind == SJson::EKind::Array && strings->items.size() == p.defaultStrings.size());
            if (strings != nullptr && strings->items.size() == p.defaultStrings.size())
                for (size_t i = 0; i < p.defaultStrings.size(); i++)
                    EXPECT(isString(&strings->items[i], p.defaultStrings[i]));
        }
        if (format == "slo")
            EXPECT(isString(object.find("defaultText"), p.defaultText));
    }

    void compareShader(const SJson &object, const std::string &path, const ShaderMetadata &m) {
        EXPECT(m.status == EMetadataStatus::Found); // the API itself reads every one of the 138 files
        if (m.status != EMetadataStatus::Found) {
            std::fprintf(stderr, "  the API does not find %s\n", path.c_str());
            return;
        }
        std::set<std::string> want = {"type", "schema", "file", "status", "format", "typeName", "name", "parameters"};
        if (!m.formatVersion.empty())
            want.insert("formatVersion");
        EXPECT(m.languageVersion == "1.0" || m.languageVersion == "2.0"); // every object states its level (GitHub #405)
        want.insert("languageVersion");
        if (m.usedParameters != -1)
            want.insert("usedParameters");
        if (m.format == "slo")
            want.insert("hasJitEntry");

        bool duplicates = false;
        const std::set<std::string> got = memberNames(object, duplicates);
        EXPECT(object.kind == SJson::EKind::Object);
        EXPECT(!duplicates);
        if (got != want) {
            std::string list;
            for (const auto &name : got)
                list += " " + name;
            std::fprintf(stderr, "  %s: members are:%s\n", path.c_str(), list.c_str());
        }
        EXPECT(got == want);

        EXPECT(isString(object.find("type"), "shader"));
        EXPECT(isString(object.find("schema"), "1.1.0"));
        EXPECT(isString(object.find("file"), path));
        EXPECT(isString(object.find("status"), "found"));
        EXPECT(isString(object.find("format"), m.format));
        EXPECT(isString(object.find("typeName"), m.typeName));
        EXPECT(isString(object.find("name"), m.name));
        if (!m.formatVersion.empty())
            EXPECT(isString(object.find("formatVersion"), m.formatVersion));
        EXPECT(isString(object.find("languageVersion"), m.languageVersion));
        if (m.usedParameters != -1)
            EXPECT(isInteger(object.find("usedParameters"), m.usedParameters));
        if (m.format == "slo")
            EXPECT(isBool(object.find("hasJitEntry"), m.hasJitEntry));
        EXPECT(object.find("locals") == nullptr); // the API does not use it and the contract does not publish it

        const SJson *parameters = object.find("parameters");
        EXPECT(parameters != nullptr && parameters->kind == SJson::EKind::Array && parameters->items.size() == m.parameters.size());
        if (parameters != nullptr && parameters->items.size() == m.parameters.size())
            for (size_t i = 0; i < m.parameters.size(); i++)
                compareParameter(parameters->items[i], m.parameters[i], m.format, path + " parameter " + m.parameters[i].name);
    }

    std::vector<std::string> shadersOf(const std::string &directory, const std::string &format) {
        std::vector<std::string> paths;
        for (const auto &entry : fs::directory_iterator(directory))
            if (entry.is_regular_file() && entry.path().extension() == "." + format)
                paths.push_back(directory + "/" + entry.path().filename().string());
        return paths;
    }

    void writeFile(const std::string &path, const std::string &text) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << text;
    }

    // mi_schema's exit status for one instance file: 0 valid, 1 invalid, 2 cannot decide (-1: it did not run)
    int checkAgainstSchema(const std::string &checker, const std::string &schema, const std::string &instance, std::string *stderrText = nullptr) {
        mi::SDriverOptions options;
        options.argv = {checker, schema, instance};
        options.timeLimit = 30;
        mi::CDriver driver(options);
        const mi::SDriverResult result = driver.run();
        if (stderrText != nullptr)
            *stderrText = result.stderrText;
        return result.started && result.exited ? result.status : -1;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc != 7) {
        std::fprintf(stderr, "usage: %s <sloinfo> <mi_schema> <sloinfo.schema.json> <rslo|rslo,slo> <shaders dir> <probe shaders dir>\n", argv[0]);
        return 2;
    }
    const std::string sloinfo = argv[1], checker = argv[2], schema = argv[3], formats = argv[4];
    const std::string shaderDirectories[2] = {argv[5], argv[6]};

    for (const char *formatName : {"rslo", "slo"}) {
        const std::string format = formatName;
        if (formats.find(format) == std::string::npos)
            continue;

        std::vector<std::string> files;
        for (const std::string &directory : shaderDirectories) {
            const std::vector<std::string> some = shadersOf(directory, format);
            files.insert(files.end(), some.begin(), some.end());
        }
        std::sort(files.begin(), files.end());
        EXPECT(files.size() >= kShaderCount); // fails when fewer than 138 would be compared
        std::printf("%s: %zu files\n", formatName, files.size());

        // One process for the whole format: one array
        mi::SDriverOptions options;
        options.argv = {sloinfo, "--json"};
        options.argv.insert(options.argv.end(), files.begin(), files.end());
        options.timeLimit = 60;
        mi::CDriver driver(options);
        const mi::SDriverResult run = driver.run();
        EXPECT(run.started && run.exited && run.status == 0);
        EXPECT(run.stderrText.empty()); // nothing on stderr for files that were found
        std::string text;
        for (const std::string &line : run.lines)
            text += line + "\n";
        EXPECT(!text.empty()); // a check that reads nothing fails

        SJson array;
        try {
            array = mi::parseJson(text);
        }
        catch (const std::exception &failure) {
            std::fprintf(stderr, "FAIL: sloinfo --json for %s does not print JSON: %s\n", formatName, failure.what());
            ++g_failed;
            continue;
        }
        EXPECT(array.kind == SJson::EKind::Array);
        EXPECT(array.items.size() == files.size());
        if (array.kind != SJson::EKind::Array || array.items.size() != files.size())
            continue;

        // Member by member against the API, read here; and every object against the schema
        std::string lines;
        for (size_t i = 0; i < files.size(); i++) {
            const ShaderMetadata m = describeShaderFile(files[i].c_str(), nullptr, nullptr);
            compareShader(array.items[i], files[i], m);
            lines += mi::dumpJson(array.items[i]) + "\n";
        }
        writeFile("objects-" + format + ".jsonl", lines);
        std::string problems;
        EXPECT(checkAgainstSchema(checker, schema, "objects-" + format + ".jsonl", &problems) == 0);
        if (!problems.empty())
            std::fprintf(stderr, "%s\n", problems.c_str());

        // D14: a found object must say what it is. Copies without one of the members are refused, and by the schema (status 1), not for
        // want of a decision (status 2).
        const SJson &found = array.items.front();
        EXPECT(isString(found.find("status"), "found"));
        const auto without = [&](const std::string &member) {
            SJson copy = found;
            for (auto at = copy.members.begin(); at != copy.members.end(); ++at)
                if (at->first == member) {
                    copy.members.erase(at);
                    break;
                }
            EXPECT(copy.members.size() + 1 == found.members.size()); // the member was there
            return copy;
        };
        const std::string name = "without-";
        for (const char *member : {"name", "parameters", "typeName", "format"}) {
            writeFile(name + member + "-" + format + ".json", mi::dumpJson(without(member)));
            EXPECT(checkAgainstSchema(checker, schema, name + member + "-" + format + ".json") == 1);
        }
        if (format == "slo") {
            writeFile(name + "hasJitEntry-slo.json", mi::dumpJson(without("hasJitEntry")));
            EXPECT(checkAgainstSchema(checker, schema, name + "hasJitEntry-slo.json") == 1);
        }
    }

    std::printf("\nResults: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed > 0 ? 1 : 0;
}
