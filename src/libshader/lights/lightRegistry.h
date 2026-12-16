/**
 * Project: openRender
 *
 * File: lightRegistry.h
 *
 * Description:
 *   The light-kind registry (spec 041, contracts/light-abi.md "Registry"). registerLightKind() applies four checks in order: a table with a name;
 *   the version through checkPluginVersion's in-process overload (the one version check, gotcha 27: an unsupported MAJOR is refused, a newer MINOR
 *   loads with one warning); the table-size rule (header.structSize must reach the end of evalEmission); and the name and alias rules of
 *   common/kindRegistry.h (a collision refuses the whole table, its aliases included). A refusal reports one diagnostic and registers nothing.
 *
 *   The ten built-in kinds register on the first use of the registry, through the call graph (registerBuiltinLights() calls the ten table getters
 *   below): there is no static registrar, so a static link needs no anchor (gotcha 38). A kind outside Shading's built-in list registers with
 *   OR_REGISTER_LIGHT (lightAbi.hpp); its table is taken after the built-ins, in append order.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef LIGHTREGISTRY_H
#define LIGHTREGISTRY_H

#include <cstddef>
#include <mutex>

#include "common/kindRegistry.h"
#include "common/pluginAbi.h"
#include "lightAbi.h"

class CShaderGroupRefTarget;

namespace openrender::shading {

    // The plug-in family the version check applies to: interface "light", MAJOR 1 (1.0.0) supported.
    extern const SPluginFamily kLightFamily;

    class CLightRegistry {
        public:
            CLightRegistry();

            // false, after one diagnostic, when the table is refused; nothing of a refused table is registered and the first registration stays.
            // `origin` names the registration in the diagnostics.
            bool add(const OrLightKindTable *table, const char *origin);

            // Exact and case sensitive; a name and an alias both resolve. nullptr when nothing matches.
            const OrLightKindTable *find(const char *nameOrAlias) const;

            // Enumeration for diagnostics and tests, in registration order
            int size() const;
            const OrLightKindTable *at(int i) const;

        private:
            mutable std::mutex mutex_;
            TKindNameTable<OrLightKindTable, OrLightAlias> names_;
    };

    // The process registry: the ten built-ins, then the static registrars, built once (std::call_once).
    CLightRegistry &lightRegistry();

    bool registerLightKind(const OrLightKindTable *table, const char *origin);

    // The optional evalDirect slot (light ABI 1.1.0): present when the table's structSize covers it and it is not null (a delta kind leaves it null)
    inline bool lightKindHasEvalDirect(const OrLightKindTable *table) {
        return table != nullptr && table->header.structSize >= offsetof(OrLightKindTable, evalDirect) + sizeof(table->evalDirect) && table->evalDirect != nullptr;
    }
    const OrLightKindTable *findLightKind(const char *name);

    // Registers the ten built-in kinds (the call graph of the first use of lightRegistry())
    void registerBuiltinLights(CLightRegistry &registry);

    // The ten built-in tables, each defined in its kind's own source file
    const OrLightKindTable *pointLightTable();       // analyticLights.cpp
    const OrLightKindTable *spotLightTable();        // analyticLights.cpp
    const OrLightKindTable *distantLightTable();     // analyticLights.cpp
    const OrLightKindTable *rectLightTable();        // analyticLights.cpp
    const OrLightKindTable *sphereLightTable();      // analyticLights.cpp
    const OrLightKindTable *environmentLightTable(); // analyticLights.cpp
    const OrLightKindTable *meshLightTable();        // meshLight.cpp
    const OrLightKindTable *classicLightTable();     // classicLight.cpp
    const OrLightKindTable *boundAreaLightTable();   // classicLight.cpp
    const OrLightKindTable *rsl2LightTable();        // classicLight.cpp

    // The identity a `mesh` instance emits from (its `emitters` parameter: the bound light whose emitter set it samples), nullptr for another kind (meshLight.cpp)
    const CShaderGroupRefTarget *meshEmittersOf(const OrLightInstance *instance);

} // namespace openrender::shading

#endif
