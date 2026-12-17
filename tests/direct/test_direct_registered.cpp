/*
 * Spec 042, Phase 2 (T029): `direct` is registered and refused on every hider.
 *
 *   Registered        Direct_Registered: the name `direct`, no alias, resolvable with the exact case only; `required` is light-sampling, ray-occlusion and
 *                     surface-closures at OR_CAP_VERSION; lightSamples defaults to 1 and a value below 1 makes configure refuse the parameter; any other
 *                     parameter is the existing "not defined" error; create, configure, prepare, finish, destroy equal one frame's; render is not called
 *                     without a hider that hands work
 *   Capabilities      Direct_Capabilities: the three names are defined at 1.0.0 in capability.h and the vocabulary list; photon never provides them
 *   PairRefused <h>   Direct_PairRefused_{reyes,zbuffer,raytrace,photon}: an in-process frame with the hider and Integrator "direct": one CODE_LIMIT error
 *                     naming the missing capabilities, no output, RiLastError set, no hider built. T077 edited the raytrace row (the hider provides the three
 *                     capabilities now: the frame renders, no error); T108 flipped the reyes and zbuffer rows the same way; the photon row never changes.
 *
 * Red on the Phase 1 tree: does not compile (OR_CAP_LIGHT_SAMPLING, directIntegrator.h) and, once it compiles, `direct` is unknown.
 */
#include <cstdio>
#include <cstring>
#include <string>

#include "common/diagnostics.h"
#include "directHarness.h"
#include "ri.h"
#include "transport/capability.h"
#include "transport/directIntegrator.h"
#include "transport/integratorRegistry.h"

using namespace directtest;

namespace {

    bool hasRequired(const OrIntegratorTable *t, const char *name) {
        for (int i = 0; i < t->numRequired; ++i)
            if (std::strcmp(t->required[i].name, name) == 0 && t->required[i].version == OR_CAP_VERSION)
                return true;
        return false;
    }

    void sectionRegistered() {
        CIntegratorRegistry &registry = integratorRegistry();
        const CIntegratorRegistry::SLookup found = registry.find("direct");
        DR_CHECK(found.table != nullptr && found.alias == nullptr);
        DR_CHECK(found.table == orIntegratorTableDirect());
        DR_CHECK(registry.find("Direct").table == nullptr); // exact, case-sensitive
        const OrIntegratorTable *t = orIntegratorTableDirect();
        DR_CHECK(t->numAliases == 0);
        DR_CHECK_INT(t->numRequired, 3);
        DR_CHECK(hasRequired(t, OR_CAP_LIGHT_SAMPLING) && hasRequired(t, OR_CAP_RAY_OCCLUSION) && hasRequired(t, OR_CAP_SURFACE_CLOSURES));
        DR_CHECK_INT(t->numOptional, 0);
        DR_CHECK(t->header.structSize == sizeof(OrIntegratorTable) && t->header.abiVersion == OR_INTEGRATOR_ABI_VERSION);
        DR_CHECK(t->render != nullptr);

        // lightsamples: the default 1 (no parameter), 3 accepted, below 1 refused, another name not accepted
        auto configure = [&](const char *name, int value, int *accepted) {
            OrIntegratorInstance *inst = t->create();
            OrIntegratorParameter p = {name, TYPE_INTEGER, 1, &value};
            OrIntegratorSettings s = {};
            s.structSize = sizeof(s);
            s.hiderName = "raytrace";
            s.parameters = &p;
            s.numParameters = 1;
            *accepted = -1;
            const OrStatus st = t->configure(inst, &s, accepted);
            t->destroy(inst);
            return st;
        };
        int accepted = -1;
        DR_CHECK(configure("lightsamples", 3, &accepted) == OR_STATUS_OK && accepted == 1);
        DR_CHECK(configure("lightsamples", 1, &accepted) == OR_STATUS_OK && accepted == 1);
        {
            CaptureSink sink;
            DR_CHECK(configure("lightsamples", 0, &accepted) != OR_STATUS_OK || accepted == 0); // below 1: the parameter is refused
            DR_CHECK(configure("lightsamples", -2, &accepted) != OR_STATUS_OK || accepted == 0);
        }
        DR_CHECK(configure("bogus", 1, &accepted) == OR_STATUS_OK && accepted == 0); // the host reports "does not define parameter"

        // one lifecycle, and render is not called by a frame
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.closureMode = "";
        o.rib = "FrameBegin 1\nIntegrator \"direct\" \"int lightsamples\" [0]\nProjection \"orthographic\"\nWorldBegin\nWorldEnd\nFrameEnd\n";
        const SessionResult r = runSession(o);
        DR_CHECK(r.errors >= 1); // below 1: refused with the existing error
        const SDirectLifecycleCounts c = transportDirectLifecycleCounts();
        DR_CHECK_INT(c.render, 0);
    }

    void sectionCapabilities() {
        DR_CHECK(std::strcmp(OR_CAP_LIGHT_SAMPLING, "light-sampling") == 0);
        DR_CHECK(std::strcmp(OR_CAP_RAY_OCCLUSION, "ray-occlusion") == 0);
        DR_CHECK(std::strcmp(OR_CAP_SURFACE_CLOSURES, "surface-closures") == 0);
        DR_CHECK(OR_CAP_VERSION == OR_ABI_VERSION(1, 0, 0));
        const std::string header = readSourceFile("src/ri/transport/capability.h");
        DR_CHECK(header.find("OR_CAP_LIGHT_SAMPLING") != std::string::npos && header.find("OR_CAP_RAY_OCCLUSION") != std::string::npos &&
                 header.find("OR_CAP_SURFACE_CLOSURES") != std::string::npos);
        // photon's provides array never contains them (the hider's table is a source of the tree)
        const std::string photon = readSourceFile("src/ri/hiders/photon.cpp");
        DR_CHECK(!photon.empty());
        DR_CHECK(photon.find("OR_CAP_LIGHT_SAMPLING") == std::string::npos && photon.find("OR_CAP_RAY_OCCLUSION") == std::string::npos &&
                 photon.find("OR_CAP_SURFACE_CLOSURES") == std::string::npos);
    }

    // An in-process frame of `hider` with Integrator "direct": one CODE_LIMIT error naming what is missing, nothing rendered, RiLastError set
    void sectionPairRefused(const std::string &hider) {
        SessionOptions o;
        o.hider = hider;
        o.size = 8;
        o.closureMode = "";
        o.rib = "FrameBegin 1\nIntegrator \"direct\"\nProjection \"orthographic\"\nWorldBegin\nAttributeBegin\nBxdf \"diffuse\"\nPolygon \"P\" [-4 4 1  4 4 1  4 -4 1  -4 -4 1]\n"
                "AttributeEnd\nWorldEnd\nFrameEnd\n";
        RiLastError = RIE_NOERROR;
        const SessionResult r = runSession(o);
        if (hider != "photon") {
            // Spec 042, Phase 3 (T077) for raytrace and Phase 5 (T108) for reyes and zbuffer: the hider provides light-sampling, ray-occlusion and surface-closures, so the pair is accepted and the frame is rendered through the integrator
            DR_CHECK_INT(r.errors, 0);
            DR_CHECK(RiLastError == RIE_NOERROR);
            DR_CHECK(r.dataCalls > 0);
            DR_CHECK(transportDirectLifecycleCounts().render > 0);
            return;
        }
        DR_CHECK_INT(r.errors, 1);
        bool named = false;
        for (const std::string &t : r.errorTexts)
            named = named || (t.find("cannot run integrator \"direct\"") != std::string::npos && t.find("missing") != std::string::npos &&
                              (t.find(OR_CAP_LIGHT_SAMPLING) != std::string::npos || t.find(OR_CAP_RAY_OCCLUSION) != std::string::npos || t.find(OR_CAP_SURFACE_CLOSURES) != std::string::npos));
        DR_CHECK(named);
        DR_CHECK_INT(r.dataCalls, 0); // nothing was rendered, no hider was built
        const SDirectLifecycleCounts c = transportDirectLifecycleCounts();
        DR_CHECK_INT(c.render, 0);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Registered")
        sectionRegistered();
    else if (which == "Capabilities")
        sectionCapabilities();
    else if (which == "PairRefused" && argc > 2) {
        sectionPairRefused(argv[2]);
        return DR_RESULT(("Direct_PairRefused_" + std::string(argv[2])).c_str());
    }
    else {
        std::printf("usage: test_direct_registered <Registered|Capabilities|PairRefused hider>\n");
        return 2;
    }
    return DR_RESULT(("Direct_" + which).c_str());
}
