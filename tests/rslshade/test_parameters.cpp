// Spec 052 (libRSLShade) Shade_ParametersEqualCompiler (FR-014, SC-005; tasks T095): for every shipped shader of the library's own shaders/
// directory, in each format the build has, the parameters the runtime library reports for the loaded object equal what libRSLCompile's
// compile-time metadata says of the compile that produced it: name, type, array size, output flag, space, default floats bit for bit and
// default strings. One program linked against libRSLCompile and libRSLShade (the two co-link: the compiler's parser prefix differs).
//
// A shader whose type the library does not run (volume, imager ...) is not loaded: it is counted, and the test requires that every shader
// of a supported type (surface, displacement, light) loaded.
//
// Usage: rslshade_test_parameters --sources=<shaders/ directory with the .sl> --includes=<shaders/includes>
#include <dirent.h>

#include <algorithm>

#include "compile_support.h"
#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    uint32_t bitsOf(float f) {
        uint32_t u;
        std::memcpy(&u, &f, sizeof(u));
        return u;
    }

    // The runtime's variable types and the compiler's, by name of the concept (the numbers differ, the names do not)
    bool sameType(OrRslsVarType r, OrRslcVariableType c) {
        switch (r) {
            case OR_RSLS_VAR_FLOAT:
                return c == OR_RSLC_TYPE_FLOAT;
            case OR_RSLS_VAR_COLOR:
                return c == OR_RSLC_TYPE_COLOR;
            case OR_RSLS_VAR_POINT:
                return c == OR_RSLC_TYPE_POINT;
            case OR_RSLS_VAR_VECTOR:
                return c == OR_RSLC_TYPE_VECTOR;
            case OR_RSLS_VAR_NORMAL:
                return c == OR_RSLC_TYPE_NORMAL;
            case OR_RSLS_VAR_MATRIX:
                return c == OR_RSLC_TYPE_MATRIX;
            case OR_RSLS_VAR_STRING:
                return c == OR_RSLC_TYPE_STRING;
        }
        return false;
    }

    bool supportedType(const std::string &t) { return t == "surface" || t == "displacement" || t == "light"; }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string sources = argValue(argc, argv, "sources"), includes = argValue(argc, argv, "includes");
    if (sources.empty() || includes.empty()) {
        fprintf(failStream(), "usage: rslshade_test_parameters --sources=<dir> --includes=<dir>\n");
        return 2;
    }
    std::vector<std::string> names;
    if (DIR *d = opendir(sources.c_str())) {
        while (dirent *e = readdir(d)) {
            const std::string n = e->d_name;
            if (n.size() > 3 && n.compare(n.size() - 3, 3, ".sl") == 0)
                names.push_back(n.substr(0, n.size() - 3));
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    EXPECT_MSG(names.size() == 59, names.size() << " shaders in " << sources << " (59 shipped expected)");

    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    size_t compared = 0, params = 0, unsupportedSkipped = 0;
    for (OrRslcFormat cf : {OR_RSLC_FORMAT_RSLO, OR_RSLC_FORMAT_SLO}) {
        if (cf == OR_RSLC_FORMAT_SLO && !hasSlo())
            continue;
        for (const std::string &name : names) {
            const std::string label = name + (cf == OR_RSLC_FORMAT_SLO ? ".slo" : ".rslo");
            const SCompiledFile c = compileFileWithMetadata(sources + "/" + name + ".sl", {includes}, cf);
            EXPECT_MSG(c.compiled.status == OR_STATUS_OK && c.metadata.has_value(), label << ": compile: " << c.compiled.diagnostics);
            if (!c.metadata.has_value())
                continue;
            const auto &m = *c.metadata;
            SCall call;
            OrRslsShader *sh = loadMemory(session, name, c.compiled.bytes.data(), c.compiled.bytes.size(), cf == OR_RSLC_FORMAT_SLO ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO, &call);
            if (!supportedType(m.typeName)) {
                ++unsupportedSkipped;
                orRslsShaderRelease(sh);
                continue;
            }
            EXPECT_MSG(sh != nullptr, label << " (" << m.typeName << ") did not load: " << recordsText(call.records));
            if (sh == nullptr)
                continue;
            ++compared;
            const size_t n = orRslsShaderParameterCount(sh);
            EXPECT_MSG(n == m.parameters.size(), label << ": " << n << " parameters against the compiler's " << m.parameters.size());
            for (size_t i = 0; i < n && i < m.parameters.size(); ++i) {
                OrRslsParameter p{};
                p.structSize = sizeof(p);
                EXPECT(orRslsShaderParameter(sh, i, &p) == OR_STATUS_OK);
                const auto &q = m.parameters[i];
                const std::string at = label + " parameter " + q.name;
                ++params;
                EXPECT_MSG(q.name == (p.name != nullptr ? p.name : ""), at << ": name '" << (p.name != nullptr ? p.name : "") << "'");
                EXPECT_MSG(sameType(p.type, q.type), at << ": type " << (int)p.type << " against the compiler's " << (int)q.type);
                // the runtime counts 0 for a scalar where the compiler counts 1
                EXPECT_MSG((int32_t)(p.arraySize == 0 ? 1 : p.arraySize) == q.arraySize, at << ": array size " << p.arraySize << " against " << q.arraySize);
                EXPECT_MSG((p.output != 0) == q.output, at << ": output " << p.output << " against " << q.output);
                EXPECT_MSG(q.space == (p.space != nullptr ? p.space : ""), at << ": space '" << (p.space != nullptr ? p.space : "") << "' against '" << q.space << "'");
                if (cf == OR_RSLC_FORMAT_RSLO) {
                    // the typed defaults exist for .rslo only (the compiler reports hasTypedDefault 1 there)
                    EXPECT_MSG(p.numFloats == q.defaultFloats.size(), at << ": " << p.numFloats << " default floats against " << q.defaultFloats.size());
                    for (size_t k = 0; k < q.defaultFloats.size() && k < p.numFloats; ++k)
                        EXPECT_MSG(bitsOf(p.defaultFloats[k]) == bitsOf(q.defaultFloats[k]), at << ": default float " << k << ": " << p.defaultFloats[k] << " against " << q.defaultFloats[k]);
                    EXPECT_MSG(p.numStrings == q.defaultStrings.size(), at << ": " << p.numStrings << " default strings against " << q.defaultStrings.size());
                    for (size_t k = 0; k < q.defaultStrings.size() && k < p.numStrings; ++k)
                        EXPECT_MSG(q.defaultStrings[k] == p.defaultStrings[k], at << ": default string " << k << ": '" << p.defaultStrings[k] << "' against '" << q.defaultStrings[k] << "'");
                }
            }
            orRslsShaderRelease(sh);
        }
    }
    printf("compared %zu shaders, %zu parameters; %zu of an unsupported type not loaded\n", compared, params, unsupportedSkipped);
    EXPECT(compared > 0 && params > 0);
    orRslsSessionDestroy(session);
    return finish("parameters equal the compiler's");
}
