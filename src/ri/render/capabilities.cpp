/**
 * Project: openRender
 *
 * File: capabilities.cpp
 *
 * Description:
 *   The capability report (spec 067, FR-013 to FR-016): collectCapabilities() reads the registries, the build and the display path. It names no
 *   hider, integrator, Bxdf or shader format of its own: a table a program registers before the call is in the answer. See capabilities.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "capabilities.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>

#include <dirent.h>

#include "common/global.h"
#include "common/os.h"
#include "config.h"
#include "display/dsply.h"
#include "displayHost.h"
#include "dlo.h"
#include "hiderAbi.h"
#include "hiderRegistry.h"
#include "implicit.h"
#include "libshader/closures/bxdfAbi.h"
#include "libshader/closures/bxdfRegistry.h"
#include "libshader/closures/closureAbi.h"
#include "libshader/lights/lightAbi.h"
#include "options.h"
#include "rendererServices.h"
#include "shadeop.h"
#include "shaderBackend.h"
#include "shadingSystem.h"
#include "transport/integratorAbi.h"
#include "transport/integratorRegistry.h"

#ifdef HAVE_OIIO
#include "orImageIO.h"
#endif
#ifdef HAVE_OPENEXR
#include <OpenEXRConfig.h>
#endif

namespace {

    std::string versionText(uint32_t version) {
        return std::to_string(OR_ABI_MAJOR(version)) + "." + std::to_string(OR_ABI_MINOR(version)) + "." + std::to_string(OR_ABI_PATCH(version));
    }

    // ---- the registries ----

    template <class TAlias>
    std::vector<SCapabilityAlias> aliasesOf(const TAlias *aliases, int count) {
        std::vector<SCapabilityAlias> out;
        for (int i = 0; i < count; ++i)
            out.push_back({aliases[i].name, aliases[i].deprecationWarning != nullptr});
        return out;
    }

    std::vector<SCapabilityVersion> capabilitiesOf(const OrCapability *list, int count) {
        std::vector<SCapabilityVersion> out;
        for (int i = 0; i < count; ++i)
            out.push_back({list[i].name, versionText(list[i].version)});
        return out;
    }

    void collectHiders(SCapabilities &caps) {
        const CHiderRegistry &registry = hiderRegistry();
        for (int i = 0; i < registry.size(); ++i) {
            const OrHiderTable *t = registry.at(i);
            SCapabilityHider h;
            h.name = t->name;
            h.aliases = aliasesOf(t->aliases, t->numAliases);
            h.provides = capabilitiesOf(t->provides, t->numProvides);
            caps.hiders.push_back(std::move(h));
        }
    }

    void collectIntegrators(SCapabilities &caps) {
        const CIntegratorRegistry &registry = integratorRegistry();
        for (int i = 0; i < registry.size(); ++i) {
            const OrIntegratorTable *t = registry.at(i);
            SCapabilityIntegrator g;
            g.name = t->name;
            g.aliases = aliasesOf(t->aliases, t->numAliases);
            g.required = capabilitiesOf(t->required, t->numRequired);
            g.optional = capabilitiesOf(t->optional, t->numOptional);
            caps.integrators.push_back(std::move(g));
        }
    }

    void collectBxdfs(SCapabilities &caps) {
        for (const OrBxdfTable *t : openrender::shading::registeredBxdfs()) {
            // the 1.1.0 members are read only when the table's size covers them
            const bool covers = t->header.structSize >= offsetof(OrBxdfTable, buildPoint) + sizeof(t->buildPoint);
            SCapabilityBxdf b;
            b.name = t->name;
            for (int p = 0; p < t->numParams; ++p) {
                const OrBxdfParam &in = t->params[p];
                SCapabilityParameter out;
                out.name = in.name;
                const bool numeric = in.type != OR_BXDF_STRING;
                switch (in.type) {
                    case OR_BXDF_FLOAT:
                        out.type = "float";
                        break;
                    case OR_BXDF_INT:
                        out.type = "int";
                        break;
                    case OR_BXDF_COLOR:
                        out.type = "color";
                        break;
                    default:
                        out.type = "string";
                        break;
                }
                const int channels = in.type == OR_BXDF_COLOR ? 3 : numeric ? 1
                                                                            : 0;
                for (int k = 0; k < channels; ++k)
                    out.defaultNumbers.push_back(in.defaultValue[k]);
                // an int or a string parameter is never connectable, whatever the table says
                out.connectable = covers && t->connectable != nullptr && t->connectable[p] != 0 && (in.type == OR_BXDF_FLOAT || in.type == OR_BXDF_COLOR);
                if (numeric) {
                    out.hasMin = true;
                    out.minValue = in.minValue;
                    out.hasMax = in.maxValue >= in.minValue; // a maximum below the minimum: no upper bound
                    out.maxValue = in.maxValue;
                }
                b.parameters.push_back(std::move(out));
            }
            caps.bxdfs.push_back(std::move(b));
        }
    }

    // The formats in the order ShadingSystem tries them when nothing states a preference: the default first, the others by priority.
    void collectShaderFormats(SCapabilities &caps) {
        std::vector<SShaderBackendEntry> entries = shaderBackendEntries();
        std::stable_sort(entries.begin(), entries.end(), [](const SShaderBackendEntry &a, const SShaderBackendEntry &b) { return a.priority < b.priority; });
        const char *preferred = openrender::shading::ShadingSystem::resolvePreference(nullptr, nullptr);
        for (const SShaderBackendEntry &e : entries)
            if (e.backend != nullptr && preferred != nullptr && e.key == preferred)
                caps.shaderFormats.push_back(e.key);
        for (const SShaderBackendEntry &e : entries)
            if (e.backend != nullptr && (preferred == nullptr || e.key != preferred))
                caps.shaderFormats.push_back(e.key);
    }

    // ---- the build and the interfaces ----

    void collectBuild(SCapabilityBuild &build) {
        // config.h writes 0 for the LLVM version of a build without the JIT
#if OPENRENDER_LLVM_VERSION_MAJOR > 0
        build.jit = true;
        build.llvm = std::to_string(OPENRENDER_LLVM_VERSION_MAJOR) + "." + std::to_string(OPENRENDER_LLVM_VERSION_MINOR);
#endif
#ifdef HAVE_OIIO
        build.oiio = orimageio::oiioVersion();
#endif
#ifdef HAVE_OPENEXR
        build.openexr = OPENEXR_VERSION_STRING;
#endif
    }

    void collectInterfaces(SCapabilityInterfaces &i) {
        i.display = versionText(OR_DISPLAY_ABI_VERSION);
        i.shadeop = versionText(SHADEOP_ABI_VERSION);
        i.dlo = versionText(DLO_ABI_VERSION);
        i.implicit = versionText(IMPLICIT_ABI_VERSION);
        const openrender::shading::InterfaceVersion &s = openrender::shading::kRendererServicesVersion;
        i.rendererServices = std::to_string(s.major) + "." + std::to_string(s.minor) + "." + std::to_string(s.patch);
        i.closure = versionText(OR_CLOSURE_ABI_VERSION);
        i.bxdf = versionText(OR_BXDF_ABI_VERSION);
        i.hider = versionText(OR_HIDER_ABI_VERSION);
        i.integrator = versionText(OR_INTEGRATOR_ABI_VERSION);
        i.light = versionText(OR_LIGHT_ABI_VERSION);
    }

    // ---- the search paths and the displays ----

    std::vector<std::string> directoriesOf(const TSearchpath *path) {
        std::vector<std::string> out;
        for (; path != nullptr; path = path->next)
            out.push_back(path->directory);
        return out;
    }

    // The names a render maps to the `file` driver or answers itself (rendererDisplay.cpp): never modules, never listed
    bool isMappedDisplayName(const std::string &name) {
        return name == "tsm" || name == "shadow" || name == "zfile" || name == "tiff" || name == "png";
    }

    // Whether the file starts like an executable image the loader could take: ELF, Mach-O (either byte order, 32 or 64 bit) or a universal file
    bool hasModuleMagic(const std::string &path) {
        FILE *f = fopen(path.c_str(), "rb");
        if (f == nullptr)
            return false;
        unsigned char m[4] = {0, 0, 0, 0};
        const size_t got = fread(m, 1, sizeof(m), f);
        fclose(f);
        if (got != sizeof(m))
            return false;
        const uint32_t be = ((uint32_t)m[0] << 24) | ((uint32_t)m[1] << 16) | ((uint32_t)m[2] << 8) | (uint32_t)m[3];
        return be == 0x7f454c46u                                                                   // ELF
               || be == 0xfeedfaceu || be == 0xfeedfacfu || be == 0xcefaedfeu || be == 0xcffaedfeu // Mach-O
               || be == 0xcafebabeu || be == 0xbebafecau;                                          // universal
    }

    int collectFile(const char *file, void *user) {
        static_cast<std::set<std::string> *>(user)->insert(file);
        return TRUE;
    }

    void scanDisplayDirectory(const std::string &directory, std::set<std::string> &seen, SCapabilities &caps) {
        DIR *d = opendir(directory.c_str());
        if (d == nullptr) {
            // a directory that does not exist is skipped in silence, as a render does (O4); one that exists and cannot be read is reported (D13)
            if (errno != ENOENT && errno != ENOTDIR)
                caps.unreadableDirectories.push_back(directory);
            return;
        }
        closedir(d);

        // an ordered set, not a vector that is sorted: sorting strings instantiates std::string::swap, and a weak copy of it in libRIBRender is an
        // import libRSLRuntime would take from it (Link_ShadingSelfContained)
        std::set<std::string> files;
        osEnumerate((directory + "*." + osModuleExtension).c_str(), collectFile, &files);

        const std::string suffix = std::string(".") + osModuleExtension;

        for (const std::string &file : files) {
            const size_t slash = file.rfind('/');
            std::string name = slash == std::string::npos ? file : file.substr(slash + 1);
            if (name.size() <= suffix.size())
                continue;
            name.resize(name.size() - suffix.size());
            if (isMappedDisplayName(name))
                continue;
            // the first file of a name wins, as in a render (locateFileEx)
            if (!seen.insert(name).second)
                continue;

            SCapabilityDisplay row;
            row.name = name;
            row.path = file;

            const SDisplayModuleProbe probe = probeDisplayModule(file.c_str());
            if (!probe.loaded) {
                if (!hasModuleMagic(file))
                    continue; // not a module at all: no row
                row.status = "load-failed";
                caps.displays.push_back(std::move(row));
                continue;
            }
            if (probe.isDisplay) {
                row.version = versionText(probe.version);
                row.versioned = probe.versioned;
                row.status = !probe.supported ? "unsupported" : probe.versioned ? "ok"
                                                                                : "unversioned";
                caps.displays.push_back(std::move(row));
            }
            // else: a module of another family (a shadeop or a procedural): no row
        }
    }

} // namespace

SCapabilityBuild collectBuildInfo() {
    SCapabilityBuild build;
    collectBuild(build);
    return build;
}

SCapabilities collectCapabilities() {
    SCapabilities caps;
    caps.version = openrender_version_string();
    collectBuild(caps.build);
    collectShaderFormats(caps);
    collectHiders(caps);
    collectIntegrators(caps);
    collectBxdfs(caps);
    collectInterfaces(caps.interfaces);

    // the defaults a render starts from, with the environment expanded: a COptions object holds them, no session is needed
    {
        COptions options;
        caps.searchPaths.shader = directoriesOf(options.shaderPath);
        caps.searchPaths.texture = directoriesOf(options.texturePath);
        caps.searchPaths.display = directoriesOf(options.displayPath);
        caps.searchPaths.procedural = directoriesOf(options.proceduralPath);
    }

    // the file a render would read at RiBegin; never read here (a scene or the file can change the paths: M4)
    if (const char *home = osEnvironment("ORENDERHOME")) {
        const std::string rc = std::string(home) + "/.orenderrc";
        if (osFileExists(rc.c_str()) == TRUE)
            caps.rcFile = rc;
    }

    std::set<std::string> seen;
    for (const std::string &directory : caps.searchPaths.display)
        scanDisplayDirectory(directory, seen, caps);

    return caps;
}
