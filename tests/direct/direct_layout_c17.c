/*
 * Spec 042, Phase 2 (T027): the integrator interface headers (2.1.0, moved to 2.2.0 by spec 064) as strict C17 (compiled with -std=c17 -pedantic -Werror by CMake). They include only
 * orplugin.h, capability.h, closureAbi.h and lightAbi.h and name no C++ type. The numbers are the layout of an LP64 build (the C++ half of the test
 * pins the same ones and prints them).
 */
#include <stddef.h>

#include "transport/capability.h"
#include "transport/film.h"
#include "transport/integratorAbi.h"
#include "transport/transportServices.h"

_Static_assert(OR_INTEGRATOR_ABI_VERSION == OR_ABI_VERSION(2, 2, 0), "integrator interface 2.2.0 (spec 064, additive over spec 042's 2.1.0, decision M5)");
_Static_assert(offsetof(OrIntegratorTable, render) > offsetof(OrIntegratorTable, finish), "render follows finish");
_Static_assert(offsetof(OrIntegratorTable, render) == offsetof(OrIntegratorTable, finish) + sizeof(void (*)(void)), "render is the member right after finish");
_Static_assert(sizeof(OrIntegratorTable) == offsetof(OrIntegratorTable, render) + sizeof(void (*)(void)), "render is the last member");
_Static_assert(OR_WORK_IN_STATE != OR_WORK_OPEN_SCOPE, "the two scopes of a batch differ");

int directLayoutC17(void);
int directLayoutC17(void) {
    OrRenderWork work = {0};
    OrTransportFilm film = {0};
    OrTransportHost host = {0};
    OrIntegratorFrame frame = {0};
    OrTransportServices services = {0};
    work.structSize = (uint32_t)sizeof(work);
    film.structSize = (uint32_t)sizeof(film);
    host.structSize = (uint32_t)sizeof(host);
    frame.structSize = (uint32_t)sizeof(frame);
    services.structSize = (uint32_t)sizeof(services);
    return (int)(work.n + film.structSize + host.structSize + frame.structSize + services.structSize) > 0 ? 0 : 1;
}
