// MachineInterface_Capabilities (spec 067, T041; FR-013 to FR-016, SC-006).
//
// collectCapabilities() answers from the registries and the build, never from a list of its own. This program registers a test-double hider,
// integrator, Bxdf and two shader formats (so a list kept by hand, or a list in registration order, cannot pass), asks for the report and
// compares every list of it with what the registries hold:
//
//   - hiders and integrators: name, aliases (with `deprecated`), provided, required and optional capabilities with their versions, in
//     registration order, one entry per registered table (the doubles included);
//   - Bxdfs: name and, for each parameter, the type, the default, `connectable`, and the minimum and maximum the table gives;
//   - shaderFormats: the order ShadingSystem tries the formats in when a scene states no preference (the default format first, then the
//     others by priority), recomputed here from the backend table, and the formats of the build (argument) among them;
//   - the interface versions against the header macros and kRendererServicesVersion;
//   - build against the CMake options of the tree (arguments);
//   - the search paths against a COptions object, and rcFile against ORENDERHOME;
//   - the directory the program runs in is the same before and after, no context is active before, during or after (RiGetContext is null, so
//     RiBegin was not called), and two calls give equal values.
//
//   argv[1]  jit=0|1      argv[2]  llvm=<major.minor>|none      argv[3]  oiio=<version>|none      argv[4]  openexr=<version>|none
//   argv[5]  formats=<comma list of the formats of the build's own backends, "rslo" or "rslo,slo">
//
// It runs in its own working directory (build/tests/machine_interface/work/<test name>) with ORENDERHOME and DISPLAYS set by the test.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "bxdfAbi.h"
#include "bxdfRegistry.h"
#include "capabilities.h"
#include "closureAbi.h"
#include "common/os.h"
#include "dlo.h"
#include "dsply.h"
#include "hiderAbi.hpp"
#include "hiderRegistry.h"
#include "implicit.h"
#include "lightAbi.h"
#include "options.h"
#include "rendererServices.h"
#include "ri.h"
#include "shadeop.h"
#include "shaderBackend.h"
#include "shadingSystem.h"
#include "transport/integratorAbi.hpp"
#include "transport/integratorRegistry.h"

namespace {

    int gChecks = 0;
    int gFailures = 0;

    void fail(const std::string &what, const std::string &got, const std::string &wanted) {
        ++gFailures;
        std::fprintf(stderr, "FAIL: %s: got [%s], wanted [%s]\n", what.c_str(), got.c_str(), wanted.c_str());
    }
    void expectEq(const std::string &what, const std::string &got, const std::string &wanted) {
        ++gChecks;
        if (got != wanted)
            fail(what, got, wanted);
    }
    void expectTrue(const std::string &what, bool flag) {
        ++gChecks;
        if (!flag) {
            ++gFailures;
            std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        }
    }

    std::string version(uint32_t v) {
        return std::to_string(OR_ABI_MAJOR(v)) + "." + std::to_string(OR_ABI_MINOR(v)) + "." + std::to_string(OR_ABI_PATCH(v));
    }

    // ---- the test doubles --------------------------------------------------------------------------------------------------------

    const OrCapability kHiderProvides[] = {{OR_CAP_RASTERIZATION, OR_ABI_VERSION(1, 2, 0)}, {OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};
    const OrHiderAlias kHiderAliases[] = {
        {"mi-th", nullptr, nullptr},
        {"mi-th-old", "Deprecated Hider \"mi-th-old\"; use \"mi-testhider\" instead", nullptr},
    };
    const OrHiderTable kHiderTable = {
        {sizeof(OrHiderTable), OR_HIDER_ABI_VERSION}, "mi-testhider", kHiderAliases, 2, kHiderProvides, 2, OR_HIDER_DISPATCH_BUCKETS, nullptr, nullptr, nullptr};
    const OrHiderTable *hiderGetter() {
        return &kHiderTable;
    }

    const OrCapability kIntegratorRequired[] = {{OR_CAP_RASTERIZATION, OR_ABI_VERSION(1, 0, 0)}, {OR_CAP_DISPLAY_OUTPUT, OR_ABI_VERSION(1, 0, 0)}};
    const OrCapability kIntegratorOptional[] = {{OR_CAP_ILLUMINATION_HOOK, OR_ABI_VERSION(1, 0, 0)}};
    const OrIntegratorAlias kIntegratorAliases[] = {{"mi-ti", nullptr}, {"mi-ti-old", "Deprecated Integrator \"mi-ti-old\"; use \"mi-testintegrator\" instead"}};
    const OrIntegratorTable kIntegratorTable = {{offsetof(OrIntegratorTable, render), OR_INTEGRATOR_ABI_VERSION},
                                                "mi-testintegrator",
                                                kIntegratorAliases,
                                                2,
                                                kIntegratorRequired,
                                                2,
                                                kIntegratorOptional,
                                                1,
                                                nullptr,
                                                nullptr,
                                                nullptr,
                                                nullptr,
                                                nullptr,
                                                nullptr};
    const OrIntegratorTable *integratorGetter() {
        return &kIntegratorTable;
    }

    // name, type, default, min, max (max < min: none), range rule, doc
    const OrBxdfParam kBxdfParams[] = {
        {"gain", OR_BXDF_FLOAT, {0.25f, 0.0f, 0.0f}, 0.0f, 4.0f, OR_BXDF_CLAMP, "a float with both limits"},
        {"count", OR_BXDF_INT, {3.0f, 0.0f, 0.0f}, 1.0f, -1.0f, OR_BXDF_CLAMP, "an int with a minimum only, and marked connectable although an int never is"},
        {"tint", OR_BXDF_COLOR, {0.125f, 0.25f, 0.5f}, 0.0f, 1.0f, OR_BXDF_CLAMP, "a colour, not connectable"},
        {"mode", OR_BXDF_STRING, {0.0f, 0.0f, 0.0f}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a string"},
    };
    const unsigned char kBxdfConnectable[] = {1, 1, 0, 1};
    OrBxdfData *bxdfCreate(const void *const *, const OrBxdfDiagnostics *) {
        return nullptr;
    }
    void bxdfDestroy(OrBxdfData *) {}
    const OrClosureNode *bxdfBuild(const OrBxdfData *, const OrBxdfPoint *, const OrClosureAllocator *) {
        return nullptr;
    }
    const OrClosureNode *bxdfBuildPoint(const OrBxdfData *, const void *const *, const OrBxdfPoint *, const OrClosureAllocator *) {
        return nullptr;
    }
    OrBxdfTable bxdfTable() {
        OrBxdfTable t;
        t.header.structSize = sizeof(OrBxdfTable);
        t.header.abiVersion = OR_BXDF_ABI_VERSION;
        t.name = "mi-testbxdf";
        t.params = kBxdfParams;
        t.numParams = 4;
        t.create = bxdfCreate;
        t.destroy = bxdfDestroy;
        t.build = bxdfBuild;
        t.connectable = kBxdfConnectable;
        t.buildPoint = bxdfBuildPoint;
        return t;
    }

    // Two shader formats whose registration order differs from their priority order: priority 20 is registered first, 5 second. The report
    // must give rslo (the default), mi-fmt-b (5), slo (10, when there is one), mi-fmt-a (20); the registration order would give slo, a, b.
    class CFormatDouble : public IShaderBackend {
        public:
            explicit CFormatDouble(const char *keyName) : name(keyName) {}
            const char *key() const override { return name; }
            const char *extension() const override { return name; }
            CShader *load(const char *, const char *) const override { return nullptr; }
            CShaderInstance *instantiate(CShader *, CAttributes *, CXform *) const override { return nullptr; }
            void initialise(CShaderInstance &) const override {}
            void execute(CShadingContext &, CShaderInstance &, float **) const override {}

        private:
            const char *name;
    };

    std::string joined(const std::vector<std::string> &items) {
        std::string out;
        for (size_t i = 0; i < items.size(); ++i)
            out += (i != 0 ? "," : "") + items[i];
        return out;
    }

    std::vector<std::string> split(const std::string &text) {
        std::vector<std::string> out;
        size_t at = 0;
        while (at <= text.size()) {
            const size_t comma = text.find(',', at);
            const size_t end = comma == std::string::npos ? text.size() : comma;
            if (end > at)
                out.push_back(text.substr(at, end - at));
            if (comma == std::string::npos)
                break;
            at = comma + 1;
        }
        return out;
    }

    // `name=value` from an argument; "none" is no value
    bool argument(const char *arg, const char *name, std::string &value) {
        const std::string prefix = std::string(name) + "=";
        if (std::strncmp(arg, prefix.c_str(), prefix.size()) != 0)
            return false;
        value = arg + prefix.size();
        return true;
    }

    std::vector<std::string> listing() {
        std::vector<std::string> names;
        for (const auto &entry : std::filesystem::directory_iterator(".")) {
            std::string text = entry.path().filename().string();
            if (entry.is_regular_file())
                text += ":" + std::to_string(entry.file_size());
            names.push_back(text);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    std::string optionalText(const std::optional<std::string> &value) {
        return value ? *value : "none";
    }

    std::vector<std::string> directories(const TSearchpath *path) {
        std::vector<std::string> out;
        for (; path != nullptr; path = path->next)
            out.push_back(path->directory);
        return out;
    }

    // ---- the checks --------------------------------------------------------------------------------------------------------------

    void checkNames(const std::string &label, const std::vector<SCapabilityAlias> &got, const OrHiderAlias *aliases, int count) {
        expectEq(label + " alias count", std::to_string(got.size()), std::to_string(count));
        for (size_t i = 0; i < got.size() && (int)i < count; ++i) {
            expectEq(label + " alias " + std::to_string(i) + " name", got[i].name, aliases[i].name);
            expectTrue(label + " alias " + got[i].name + " deprecated", got[i].deprecated == (aliases[i].deprecationWarning != nullptr));
        }
    }

    void checkVersions(const std::string &label, const std::vector<SCapabilityVersion> &got, const OrCapability *caps, int count) {
        expectEq(label + " count", std::to_string(got.size()), std::to_string(count));
        for (size_t i = 0; i < got.size() && (int)i < count; ++i) {
            expectEq(label + " " + std::to_string(i) + " name", got[i].name, caps[i].name);
            expectEq(label + " " + got[i].name + " version", got[i].version, version(caps[i].version));
        }
    }

    void checkHiders(const SCapabilities &caps) {
        CHiderRegistry &registry = hiderRegistry();
        expectEq("hider count", std::to_string(caps.hiders.size()), std::to_string(registry.size()));
        bool sawDouble = false;
        for (int i = 0; i < registry.size() && i < (int)caps.hiders.size(); ++i) {
            const OrHiderTable *t = registry.at(i);
            const SCapabilityHider &h = caps.hiders[(size_t)i];
            expectEq("hider " + std::to_string(i) + " name", h.name, t->name);
            checkNames(std::string("hider ") + t->name, h.aliases, t->aliases, t->numAliases);
            checkVersions(std::string("hider ") + t->name + " provides", h.provides, t->provides, t->numProvides);
            sawDouble = sawDouble || h.name == "mi-testhider";
        }
        expectTrue("the test-double hider is in the report", sawDouble);
        expectTrue("the four built-in hiders and the double", caps.hiders.size() >= 5);
    }

    void checkIntegrators(const SCapabilities &caps) {
        CIntegratorRegistry &registry = integratorRegistry();
        expectEq("integrator count", std::to_string(caps.integrators.size()), std::to_string(registry.size()));
        bool sawDouble = false;
        for (int i = 0; i < registry.size() && i < (int)caps.integrators.size(); ++i) {
            const OrIntegratorTable *t = registry.at(i);
            const SCapabilityIntegrator &g = caps.integrators[(size_t)i];
            expectEq("integrator " + std::to_string(i) + " name", g.name, t->name);
            expectEq(std::string("integrator ") + t->name + " alias count", std::to_string(g.aliases.size()), std::to_string(t->numAliases));
            for (size_t a = 0; a < g.aliases.size() && (int)a < t->numAliases; ++a) {
                expectEq(std::string("integrator ") + t->name + " alias name", g.aliases[a].name, t->aliases[a].name);
                expectTrue(std::string("integrator ") + t->name + " alias " + g.aliases[a].name + " deprecated", g.aliases[a].deprecated == (t->aliases[a].deprecationWarning != nullptr));
            }
            checkVersions(std::string("integrator ") + t->name + " requires", g.required, t->required, t->numRequired);
            checkVersions(std::string("integrator ") + t->name + " optional", g.optional, t->optional, t->numOptional);
            sawDouble = sawDouble || g.name == "mi-testintegrator";
        }
        expectTrue("the test-double integrator is in the report", sawDouble);
        expectTrue("classic and the double", caps.integrators.size() >= 2);
    }

    void checkBxdfs(const SCapabilities &caps) {
        using namespace openrender::shading;
        const std::vector<const OrBxdfTable *> tables = registeredBxdfs();
        expectEq("bxdf count", std::to_string(caps.bxdfs.size()), std::to_string(tables.size()));
        bool sawDouble = false;
        for (size_t i = 0; i < tables.size() && i < caps.bxdfs.size(); ++i) {
            const OrBxdfTable *t = tables[i];
            const SCapabilityBxdf &b = caps.bxdfs[i];
            expectEq("bxdf " + std::to_string(i) + " name", b.name, t->name);
            expectEq(std::string("bxdf ") + t->name + " parameter count", std::to_string(b.parameters.size()), std::to_string(t->numParams));
            const bool covers = t->header.structSize >= offsetof(OrBxdfTable, buildPoint) + sizeof(t->buildPoint);
            for (size_t p = 0; p < b.parameters.size() && (int)p < t->numParams; ++p) {
                const OrBxdfParam &want = t->params[p];
                const SCapabilityParameter &got = b.parameters[p];
                const std::string where = std::string("bxdf ") + t->name + " parameter " + want.name;
                expectEq(where + " name", got.name, want.name);
                const bool numeric = want.type != OR_BXDF_STRING;
                const char *type = want.type == OR_BXDF_FLOAT ? "float" : want.type == OR_BXDF_INT ? "int"
                                                                      : want.type == OR_BXDF_COLOR ? "color"
                                                                                                   : "string";
                expectEq(where + " type", got.type, type);
                const size_t channels = want.type == OR_BXDF_COLOR ? 3 : numeric ? 1
                                                                                 : 0;
                expectEq(where + " default count", std::to_string(got.defaultNumbers.size()), std::to_string(channels));
                for (size_t k = 0; k < got.defaultNumbers.size() && k < channels; ++k)
                    expectTrue(where + " default " + std::to_string(k), got.defaultNumbers[k] == want.defaultValue[k]);
                expectEq(where + " default string", got.defaultString, "");
                const bool connectable = covers && t->connectable != nullptr && t->connectable[p] != 0 && (want.type == OR_BXDF_FLOAT || want.type == OR_BXDF_COLOR);
                expectTrue(where + " connectable", got.connectable == connectable);
                expectTrue(where + " has a minimum", got.hasMin == numeric);
                if (numeric)
                    expectTrue(where + " minimum", got.minValue == want.minValue);
                const bool bounded = numeric && want.maxValue >= want.minValue;
                expectTrue(where + " has a maximum", got.hasMax == bounded);
                if (bounded)
                    expectTrue(where + " maximum", got.maxValue == want.maxValue);
            }
            sawDouble = sawDouble || b.name == "mi-testbxdf";
        }
        expectTrue("the test-double Bxdf is in the report", sawDouble);
        expectTrue("five built-in Bxdfs and the double", caps.bxdfs.size() >= 6);
    }

    void checkFormats(const SCapabilities &caps, const std::vector<std::string> &builtIn) {
        // The order ShadingSystem tries the formats in with no preference (shadingSystem.cpp): the default first, then the others by priority.
        std::vector<SShaderBackendEntry> entries = shaderBackendEntries();
        std::stable_sort(entries.begin(), entries.end(), [](const SShaderBackendEntry &a, const SShaderBackendEntry &b) { return a.priority < b.priority; });
        const char *preferred = openrender::shading::ShadingSystem::resolvePreference(nullptr, nullptr);
        std::vector<std::string> wanted;
        for (const SShaderBackendEntry &e : entries)
            if (e.key == preferred && e.backend != nullptr)
                wanted.push_back(e.key);
        for (const SShaderBackendEntry &e : entries)
            if (e.key != preferred && e.backend != nullptr)
                wanted.push_back(e.key);
        expectEq("shaderFormats", joined(caps.shaderFormats), joined(wanted));
        expectTrue("the default format is first", !caps.shaderFormats.empty() && caps.shaderFormats[0] == preferred);
        // the doubles are in priority order, not registration order: rslo, mi-fmt-b (5), [slo (10)], mi-fmt-a (20)
        const auto at = [&](const std::string &key) { return std::find(caps.shaderFormats.begin(), caps.shaderFormats.end(), key) - caps.shaderFormats.begin(); };
        expectTrue("mi-fmt-b (priority 5) comes before mi-fmt-a (priority 20)", at("mi-fmt-b") < at("mi-fmt-a"));
        // the build's own backends, as the CMake options of the tree say
        std::vector<std::string> own;
        for (const std::string &key : caps.shaderFormats)
            if (key != "mi-fmt-a" && key != "mi-fmt-b")
                own.push_back(key);
        expectEq("the formats of the build", joined(own), joined(builtIn));
    }

    void checkInterfaces(const SCapabilities &caps) {
        const SCapabilityInterfaces &i = caps.interfaces;
        expectEq("interface display", i.display, version(OR_DISPLAY_ABI_VERSION));
        expectEq("interface shadeop", i.shadeop, version(SHADEOP_ABI_VERSION));
        expectEq("interface dlo", i.dlo, version(DLO_ABI_VERSION));
        expectEq("interface implicit", i.implicit, version(IMPLICIT_ABI_VERSION));
        const openrender::shading::InterfaceVersion &s = openrender::shading::kRendererServicesVersion;
        expectEq("interface rendererServices", i.rendererServices, std::to_string(s.major) + "." + std::to_string(s.minor) + "." + std::to_string(s.patch));
        expectEq("interface closure", i.closure, version(OR_CLOSURE_ABI_VERSION));
        expectEq("interface bxdf", i.bxdf, version(OR_BXDF_ABI_VERSION));
        expectEq("interface hider", i.hider, version(OR_HIDER_ABI_VERSION));
        expectEq("interface integrator", i.integrator, version(OR_INTEGRATOR_ABI_VERSION));
        expectEq("interface light", i.light, version(OR_LIGHT_ABI_VERSION));
    }

} // namespace

OR_REGISTER_HIDER(hiderGetter)
OR_REGISTER_INTEGRATOR(integratorGetter)

int main(int argc, char **argv) {
    std::string jit, llvm, oiio, openexr, formats;
    for (int i = 1; i < argc; ++i)
        if (!argument(argv[i], "jit", jit) && !argument(argv[i], "llvm", llvm) && !argument(argv[i], "oiio", oiio) && !argument(argv[i], "openexr", openexr) &&
            !argument(argv[i], "formats", formats)) {
            std::fprintf(stderr, "unknown argument %s\n", argv[i]);
            return 2;
        }
    if (jit.empty() || llvm.empty() || oiio.empty() || openexr.empty() || formats.empty()) {
        std::fprintf(stderr, "usage: test_capabilities jit=0|1 llvm=<v>|none oiio=<v>|none openexr=<v>|none formats=<list>\n");
        return 2;
    }

    // what a program registers before the report is asked for
    const OrBxdfTable bxdf = bxdfTable();
    expectTrue("the test-double Bxdf registers", openrender::shading::registerBxdf(&bxdf, "MachineInterface_Capabilities"));
    static const CFormatDouble formatA("mi-fmt-a");
    static const CFormatDouble formatB("mi-fmt-b");
    registerShaderBackend(&formatA, 20);
    registerShaderBackend(&formatB, 5);

    const std::vector<std::string> before = listing();
    expectTrue("no context is active before the query", RiGetContext() == nullptr);

    const SCapabilities caps = collectCapabilities();

    expectTrue("no context is active after the query", RiGetContext() == nullptr);
    expectEq("the working directory is unchanged", joined(listing()), joined(before));
    const SCapabilities again = collectCapabilities();
    expectTrue("two calls give equal values", caps == again);

    // version and build
    expectTrue("version is not empty", !caps.version.empty());
    expectEq("build.jit", caps.build.jit ? "1" : "0", jit);
    expectEq("build.llvm", optionalText(caps.build.llvm), llvm);
    expectEq("build.oiio", optionalText(caps.build.oiio), oiio);
    expectEq("build.openexr", optionalText(caps.build.openexr), openexr);

    checkHiders(caps);
    checkIntegrators(caps);
    checkBxdfs(caps);
    checkFormats(caps, split(formats));
    checkInterfaces(caps);

    // search paths: the defaults, with the environment expanded: what a COptions object holds
    {
        COptions options;
        expectEq("searchPaths.shader", joined(caps.searchPaths.shader), joined(directories(options.shaderPath)));
        expectEq("searchPaths.texture", joined(caps.searchPaths.texture), joined(directories(options.texturePath)));
        expectEq("searchPaths.display", joined(caps.searchPaths.display), joined(directories(options.displayPath)));
        expectEq("searchPaths.procedural", joined(caps.searchPaths.procedural), joined(directories(options.proceduralPath)));
        expectTrue("the display path is not empty", !caps.searchPaths.display.empty());
    }

    // rcFile: $ORENDERHOME/.orenderrc when it exists
    {
        const char *home = osEnvironment("ORENDERHOME");
        std::string wanted;
        if (home != nullptr && std::filesystem::exists(std::string(home) + "/.orenderrc"))
            wanted = std::string(home) + "/.orenderrc";
        expectEq("rcFile", caps.rcFile, wanted);
    }

    // displays: the file driver of the build is on the display path of the test and loads
    {
        const SCapabilityDisplay *file = nullptr;
        std::set<std::string> names;
        for (const SCapabilityDisplay &d : caps.displays) {
            expectTrue("display " + d.name + " appears once", names.insert(d.name).second);
            expectTrue("display " + d.name + " has a path", !d.path.empty());
            if (d.name == "file")
                file = &d;
        }
        expectTrue("the file driver is listed", file != nullptr);
        if (file != nullptr) {
            expectEq("file driver status", file->status, "ok");
            expectEq("file driver version", file->version, version(OR_DISPLAY_ABI_VERSION));
            expectTrue("file driver is versioned", file->versioned);
        }
    }

    if (gFailures != 0) {
        std::fprintf(stderr, "%d of %d checks failed\n", gFailures, gChecks);
        return 1;
    }
    if (gChecks < 100) {
        std::fprintf(stderr, "only %d checks ran: a check that reads nothing fails\n", gChecks);
        return 1;
    }
    std::printf("%d checks passed\n", gChecks);
    return 0;
}
