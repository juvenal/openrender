// Spec 052 (libRSLShade) Phase 8, Shade_GlobalsMirror (R7, FR-012, task T114). The library carries its own copy of Graphics State's declarations
// (src/ri/state/declarations.cpp compiled into it: the same source as the renderer's table, compiled twice), so a field-by-field comparison of the
// two tables alone would pass whatever the table held. This test therefore has two anchors that are not the table:
//
//   order  the VARIABLE_* constants of src/common/rendererc.h, READ AT TEST TIME (the one place the order is written down): the library's global
//          number i must be the variable that constant i names (case-insensitively), and its `entry` must be i. The 29 standard globals, in that
//          order, and no other global
//   shape  the type and container of each, which must equal what `declare("<name>", "<type>", ...)` says in declarations.cpp, READ AT TEST TIME
//          and parsed with parseVariable (what the renderer's CRenderer::initDeclarations() forwards to)
//
// The anchors say so in the failure text. A white-box program: it links libRSLShade_internal, never a renderer.
//
// Usage: rslshade_test_globals_mirror --rendererc=<rendererc.h> --declarations=<declarations.cpp>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>

#include "common/variable.h"
#include "ri/state/declarations.h"
#include "rsls_test_support.h"

using namespace rslstest;

namespace {

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    std::string lower(std::string s) {
        for (char &c : s)
            c = (char)tolower((unsigned char)c);
        return s;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    std::string rendererc, declarations;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a.rfind("--rendererc=", 0) == 0)
            rendererc = a.substr(12);
        else if (a.rfind("--declarations=", 0) == 0)
            declarations = a.substr(15);
    }
    const std::string header = slurp(rendererc), source = slurp(declarations);
    if (header.empty() || source.empty()) {
        fprintf(failStream(), "the sources could not be read (an unreadable input is a failure, never a pass)\n");
        return 2;
    }

    // order: const unsigned int VARIABLE_<NAME> = <n>;
    std::vector<std::pair<std::string, int>> order;
    {
        const std::regex re("const unsigned int VARIABLE_([A-Z0-9]+) = ([0-9]+);");
        for (std::sregex_iterator it(header.begin(), header.end(), re), end; it != end; ++it)
            order.emplace_back((*it)[1].str(), std::stoi((*it)[2].str()));
    }
    EXPECT_MSG(order.size() == 29, "rendererc.h names " << order.size() << " VARIABLE_* constants, the renderer's standard globals are 29");
    for (size_t i = 0; i < order.size(); ++i)
        EXPECT_MSG(order[i].second == (int)i, "the anchor itself: VARIABLE_" << order[i].first << " is " << order[i].second << " in rendererc.h, not " << i);

    // shape: declare("name", "type", ...)
    std::map<std::string, std::string> declared;
    {
        const std::regex re("declare\\(\"([A-Za-z]+)\", \"([^\"]+)\"");
        for (std::sregex_iterator it(source.begin(), source.end(), re), end; it != end; ++it)
            if (declared.find((*it)[1].str()) == declared.end())
                declared[(*it)[1].str()] = (*it)[2].str();
    }
    EXPECT_MSG(declared.size() >= 29, "declarations.cpp lists " << declared.size() << " declare(\"name\", \"type\") lines of names");

    // a session makes the library acquire its declarations
    OrRslsSessionDesc desc = defaultDesc(nullptr);
    OrRslsSession *session = nullptr;
    EXPECT(orRslsSessionCreate(&desc, &session, nullptr) == OR_STATUS_OK && session != nullptr);
    EXPECT(CDeclarations::active());
    EXPECT_MSG(CDeclarations::numGlobals() == (int)order.size(), "the library has " << CDeclarations::numGlobals() << " globals, the renderer's order has " << order.size());
    for (size_t i = 0; i < order.size() && (int)i < CDeclarations::numGlobals(); ++i) {
        const CVariable *v = CDeclarations::global((int)i);
        EXPECT_MSG(v != nullptr, "global " << i << " is missing");
        if (v == nullptr)
            continue;
        EXPECT_MSG(lower(v->name) == lower(order[i].first), "ORDER (anchor: rendererc.h VARIABLE_*): global " << i << " is '" << v->name << "', VARIABLE_" << order[i].first << " says it is that name");
        EXPECT_MSG(v->entry == (int)i, "ORDER: global '" << v->name << "' has entry " << v->entry << ", expected " << i);
        // shape
        auto d = declared.end();
        for (auto it = declared.begin(); it != declared.end(); ++it)
            if (lower(it->first) == lower(order[i].first))
                d = it;
        EXPECT_MSG(d != declared.end(), "SHAPE: declarations.cpp has no declare() for " << order[i].first);
        if (d == declared.end())
            continue;
        CVariable expected;
        std::memset(&expected, 0, sizeof(expected));
        EXPECT_MSG(parseVariable(&expected, d->first.c_str(), d->second.c_str()) != FALSE, "SHAPE: '" << d->second << "' does not parse");
        EXPECT_MSG(v->type == expected.type && v->container == expected.container && v->numItems == expected.numItems && v->numFloats == expected.numFloats && v->storage == expected.storage,
                   "SHAPE: global '" << v->name << "' is type " << (int)v->type << " container " << (int)v->container << " but declarations.cpp says '" << d->second << "'");
    }
    orRslsSessionDestroy(session);
    return finish("globals_mirror");
}
