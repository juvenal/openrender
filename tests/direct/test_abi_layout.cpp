/*
 * Spec 042, Phase 2 (T027), Direct_AbiLayout (modelled on LightAbi_Layout and Bxdf_Layout): the sizes and offsets of the integrator interface (2.1.0's; spec 064 stepped it to 2.2.0 and pinned the new members in FilmAbi_C17).
 *
 *   direct_layout_c17.c   integratorAbi.h, film.h and transportServices.h compile as strict C17 and pin the version and the position of `render`
 *   this file             pins the LP64 sizes and offsets of OrIntegratorTable, OrRenderWork, OrTransportFilm, OrTransportHost, OrIntegratorFrame and
 *                         OrTransportServices, prints them (the figures of spec 064's test), checks that the three headers name no C++ type and that the
 *                         version-history comment table has the 2.1.0 and 2.2.0 rows; asserts the constants it can (OrRenderWork.n is 1 to maxGridSize, documented;
 *                         OrTransportFilm.writeSamples requires first + n <= work->n: the harness film double asserts the rest)
 *
 * Red on the Phase 1 tree: does not compile (film.h, transportServices.h, `render`).
 */
#include <cstddef>
#include <cstdio>
#include <string>

#include "directHarness.h"
#include "transport/film.h"
#include "transport/integratorAbi.h"
#include "transport/transportServices.h"

extern "C" int directLayoutC17(void);

using namespace directtest;

namespace {

    bool containsAll(const std::string &text, std::initializer_list<const char *> needles, const char *file) {
        bool ok = true;
        for (const char *n : needles)
            if (text.find(n) == std::string::npos) {
                std::printf("FAIL: %s does not contain \"%s\"\n", file, n);
                ok = false;
            }
        return ok;
    }

} // namespace

int main() {
    DR_CHECK_INT(directLayoutC17(), 0);
    DR_CHECK(OR_INTEGRATOR_ABI_VERSION == OR_ABI_VERSION(2, 2, 0));

#if defined(__LP64__) || defined(_LP64)
    std::printf("sizeof OrIntegratorTable %zu render@%zu | OrRenderWork %zu | OrTransportFilm %zu | OrTransportHost %zu | OrIntegratorFrame %zu | OrTransportServices %zu\n",
                sizeof(OrIntegratorTable), offsetof(OrIntegratorTable, render), sizeof(OrRenderWork), sizeof(OrTransportFilm), sizeof(OrTransportHost), sizeof(OrIntegratorFrame),
                sizeof(OrTransportServices));
    static_assert(offsetof(OrIntegratorTable, finish) + 8 == offsetof(OrIntegratorTable, render), "render after finish");
    static_assert(sizeof(OrIntegratorTable) == offsetof(OrIntegratorTable, render) + 8, "OrIntegratorTable ends at render");
    static_assert(offsetof(OrTransportFilm, context) == 8 && offsetof(OrTransportFilm, writeSamples) == 16 && offsetof(OrTransportFilm, writeSamples) + 8 == offsetof(OrTransportFilm, layout),
                  "OrTransportFilm 2.1.0 extent: structSize, context, writeSamples (24 bytes; the 2.2.0 members follow, pinned by FilmAbi_C17)");
    static_assert(sizeof(OrTransportHost) == 24 && offsetof(OrTransportHost, services) == 8 && offsetof(OrTransportHost, call) == 16, "OrTransportHost: structSize, services, call");
    static_assert(offsetof(OrRenderWork, n) == 4, "OrRenderWork: structSize, n");
    static_assert(offsetof(OrIntegratorFrame, hiderName) == 8, "OrIntegratorFrame: structSize, hiderName");
    static_assert(offsetof(OrTransportServices, openSamplePoints) == 8, "OrTransportServices: structSize, then the table");
#endif

    // The two work scopes, and the documented bound of n
    DR_CHECK(OR_WORK_IN_STATE == 0 && OR_WORK_OPEN_SCOPE == 1);
    const std::string abi = readSourceFile("src/ri/transport/integratorAbi.h");
    const std::string film = readSourceFile("src/ri/transport/film.h");
    const std::string services = readSourceFile("src/ri/transport/transportServices.h");
    DR_CHECK(!abi.empty() && !film.empty() && !services.empty());
    // the version-history table has the 2.1.0 row (the guide check of T138 compares it)
    containsAll(abi, {"| 2.1.0 | Spec 042.", "`render` slot after `finish`", "`light-sampling`, `ray-occlusion` and `surface-closures`"}, "integratorAbi.h");
    containsAll(abi, {"| 2.2.0 | Spec 064.", "`OrFilmLayout`, `OrFilmFilter` and `OrFilmDeepOutput`"}, "integratorAbi.h");
    containsAll(abi, {"1 to maxGridSize"}, "integratorAbi.h");
    containsAll(film, {"first + n <= work->n"}, "film.h");
    // no C++ type in the three headers
    for (const std::string *text : {&abi, &film, &services})
        for (const char *banned : {"std::", "#include <vector>", "#include <string>", "class ", "template", "namespace ", "bool "})
            if (text->find(banned) != std::string::npos) {
                std::printf("FAIL: a transport header names a C++ construct: \"%s\"\n", banned);
                DR_CHECK(false);
            }
    // only the headers the contract names are included
    DR_CHECK(abi.find("#include <") == std::string::npos || abi.find("#include <stdint.h>") != std::string::npos);
    DR_CHECK(abi.find("closureAbi.h") == std::string::npos && abi.find("lightAbi.h") == std::string::npos);
    DR_CHECK(services.find("closureAbi.h") != std::string::npos && services.find("lightAbi.h") != std::string::npos);
    return DR_RESULT("Direct_AbiLayout");
}
