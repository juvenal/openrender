/**
 * Project: openRender
 *
 * File: lightRegistry.cpp
 *
 * Description:
 *   The light-kind registry (spec 041). See lightRegistry.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "lightRegistry.h"

#include <cstddef>
#include <vector>

#include "common/diagnostics.h"
#include "lightAbi.hpp"

namespace openrender::shading {

    namespace {

        // The host's full version of each supported MAJOR (as bxdfRegistry.cpp does it), not the bare MAJOR number
        const uint32_t kSupportedMajors[] = {OR_LIGHT_ABI_VERSION};

        // The table must reach the end of its last entry point
        constexpr size_t kRequiredTableSize = offsetof(OrLightKindTable, evalEmission) + sizeof(((OrLightKindTable *)nullptr)->evalEmission);

    } // namespace

    const SPluginFamily kLightFamily = {"light", "orLightAbiVersion", OR_LIGHT_ABI_VERSION, kSupportedMajors, 1, true};

    CLightRegistry::CLightRegistry() : names_("Light") {}

    bool CLightRegistry::add(const OrLightKindTable *table, const char *origin) {
        const char *shown = origin != nullptr ? origin : "(unknown origin)";
        if (table == nullptr || table->name == nullptr || table->name[0] == '\0') {
            error(CODE_BADTOKEN, "Light registration without a name ignored (%s)\n", shown);
            return false;
        }
        // One version check (gotcha 27): the table's own version through the declared-version overload, then the size rule.
        const SPluginVersionVerdict verdict = checkPluginVersion(kLightFamily, table->header.abiVersion, shown);
        if (verdict.verdict == EPluginVerdict::Reject)
            return false;
        if (!checkPluginTable(kLightFamily, shown, &table->header, kRequiredTableSize, table->header.abiVersion))
            return false;
        std::lock_guard<std::mutex> lock(mutex_);
        return names_.add(table, table->name, table->aliases, table->numAliases, shown);
    }

    const OrLightKindTable *CLightRegistry::find(const char *nameOrAlias) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return names_.find(nameOrAlias).table;
    }

    int CLightRegistry::size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return names_.size();
    }

    const OrLightKindTable *CLightRegistry::at(int i) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return names_.at(i);
    }

    void registerBuiltinLights(CLightRegistry &registry) {
        for (const OrLightKindTable *table : {pointLightTable(), spotLightTable(), distantLightTable(), rectLightTable(), sphereLightTable(), meshLightTable(),
                                              environmentLightTable(), classicLightTable(), boundAreaLightTable(), rsl2LightTable()})
            registry.add(table, "built-in light");
    }

} // namespace openrender::shading

namespace {

    // The registrars that ran before, or after, the process registry was built. Defined here, once: a header-reached static would give every
    // shared-library consumer its own list (gotcha 22's class of defect).
    struct SPending {
            std::mutex mutex;
            std::vector<OrLightTableGetter> getters;
            openrender::shading::CLightRegistry *registry = nullptr; // set once the process registry is built
    };

    SPending &pending() {
        static SPending *p = new SPending; // never destroyed: static registrars may run, and be read, around exit
        return *p;
    }

} // namespace

void orLightAddPending(OrLightTableGetter getter) {
    SPending &p = pending();
    std::lock_guard<std::mutex> lock(p.mutex);
    if (p.registry != nullptr)
        p.registry->add(getter(), "static registration"); // the registry is already built: register at once
    else
        p.getters.push_back(getter);
}

namespace openrender::shading {

    CLightRegistry &lightRegistry() {
        static CLightRegistry *registry = new CLightRegistry;
        static std::once_flag once;
        std::call_once(once, [] {
            registerBuiltinLights(*registry);
            SPending &p = pending();
            std::lock_guard<std::mutex> lock(p.mutex);
            for (OrLightTableGetter getter : p.getters)
                registry->add(getter(), "static registration");
            p.getters.clear();
            p.registry = registry;
        });
        return *registry;
    }

    bool registerLightKind(const OrLightKindTable *table, const char *origin) {
        return lightRegistry().add(table, origin);
    }

    const OrLightKindTable *findLightKind(const char *name) {
        return lightRegistry().find(name);
    }

} // namespace openrender::shading
