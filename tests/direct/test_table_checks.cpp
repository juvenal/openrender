/*
 * Spec 042, Phase 2 (T028), Direct_TableChecks (contracts/integrator-abi-2.1.md, "The table"): the size floor and the dispatch of work.
 *
 *   a table that ends at `finish` (a 2.0.0 table)   registers and is never given work (integratorCanRender is false, the hider takes the classic path)
 *   a table with render == NULL and the 2.1.0 size  is never given work
 *   a table smaller than the header                 is refused (030's rule, unchanged)
 *   a newer MINOR                                   loads with one warning
 *   a render that returns anything but OR_STATUS_OK the caller writes black with opacity Os for the batch and reports one CODE_BUG per frame
 *   classic                                         is registered with the 2.1.0 size and render = NULL; its configure/prepare/finish counts equal 030's
 *
 * tests/unit/registry is read-only (T043a is the one pre-approved edit of integrator_doubles.cpp). Red on the Phase 1 tree: does not compile
 * (OrIntegratorTable::render, transport/renderDispatch.h).
 */
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

#include "common/diagnostics.h"
#include "transport/classicIntegrator.h"
#include "transport/integratorRegistry.h"
#include "transport/renderDispatch.h"
#include "transportDoubles.h"

using namespace directtest;

namespace {

    OrIntegratorInstance *createNothing(void) { return nullptr; }
    void destroyNothing(OrIntegratorInstance *) {}
    OrStatus configureNothing(OrIntegratorInstance *, const OrIntegratorSettings *, int *) { return OR_STATUS_OK; }
    OrStatus prepareNothing(OrIntegratorInstance *, const OrTransportHost *, const OrIntegratorFrame *) { return OR_STATUS_OK; }
    void finishNothing(OrIntegratorInstance *, const OrTransportHost *) {}

    int renderCalls = 0;
    OrStatus renderFails(OrIntegratorInstance *, const OrTransportHost *, const OrRenderWork *) {
        ++renderCalls;
        return OR_STATUS_ERROR;
    }
    OrStatus renderWritesNothingOk(OrIntegratorInstance *, const OrTransportHost *, const OrRenderWork *) {
        ++renderCalls;
        return OR_STATUS_OK;
    }

    OrIntegratorTable makeTable(const char *name, uint32_t structSize, uint32_t version, OrStatus (*render)(OrIntegratorInstance *, const OrTransportHost *, const OrRenderWork *)) {
        OrIntegratorTable t;
        std::memset(&t, 0, sizeof(t)); // a 2.0.0 table's bytes past `finish` are not read
        t.header.structSize = structSize;
        t.header.abiVersion = version;
        t.name = name;
        t.create = createNothing;
        t.destroy = destroyNothing;
        t.configure = configureNothing;
        t.prepare = prepareNothing;
        t.finish = finishNothing;
        t.render = render;
        return t;
    }

    constexpr uint32_t kEndsAtFinish = (uint32_t)offsetof(OrIntegratorTable, render); // the 2.0.0 size: the floor

    void sectionRegistration() {
        CaptureSink sink;
        CIntegratorRegistry local;
        // a 2.0.0 table registers
        const OrIntegratorTable old = makeTable("old", kEndsAtFinish, OR_ABI_VERSION(2, 0, 0), renderFails);
        DR_CHECK(local.add(&old, "test 2.0.0"));
        DR_CHECK_INT(sink.total(), 0);
        // and is never given work, even though a render pointer sits (as garbage) behind its size
        DR_CHECK(!integratorCanRender(local.find("old").table));
        // a 2.1.0 table with no render
        const OrIntegratorTable none = makeTable("none", sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION, nullptr);
        DR_CHECK(local.add(&none, "test no render"));
        DR_CHECK(!integratorCanRender(local.find("none").table));
        // a 2.1.0 table with render may be given work
        const OrIntegratorTable full = makeTable("full", sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION, renderWritesNothingOk);
        DR_CHECK(local.add(&full, "test full"));
        DR_CHECK(integratorCanRender(local.find("full").table));
        DR_CHECK(!integratorCanRender(nullptr));
        // smaller than the header: refused, one diagnostic
        sink.clear();
        const OrIntegratorTable tiny = makeTable("tiny", (uint32_t)sizeof(OrTableHeader) - 1, OR_INTEGRATOR_ABI_VERSION, nullptr);
        DR_CHECK(!local.add(&tiny, "test tiny"));
        DR_CHECK(sink.total() >= 1);
        // smaller than finish's end but not smaller than the header: refused too (the floor is `finish`, 030's rule)
        sink.clear();
        const OrIntegratorTable short2 = makeTable("short", kEndsAtFinish - 8, OR_ABI_VERSION(2, 0, 0), nullptr);
        DR_CHECK(!local.add(&short2, "test short"));
        // a newer MINOR loads with exactly one warning (one MINOR above the host's, at every step: OR_ABI_VERSION(0, 1, 0) adds 1 << 8, MINOR is 8 bits)
        sink.clear();
        const OrIntegratorTable newer = makeTable("newer", sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION + OR_ABI_VERSION(0, 1, 0), renderWritesNothingOk);
        DR_CHECK(local.add(&newer, "test newer"));
        DR_CHECK_INT(sink.countOfSeverity(DIAGNOSTIC_WARNING), 1);
    }

    void sectionFailure() {
        CaptureSink sink;
        const OrIntegratorTable failing = makeTable("failing", sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION, renderFails);
        ServicesDouble services;
        const OrTransportHost host = services.host();
        SRenderFailureReport report;
        for (int batch = 0; batch < 3; ++batch) {
            WorkBuilder w(4);
            w.Os.assign(12, 0.5f);
            FilmDouble film(4);
            const OrTransportFilm ft = film.table();
            const OrRenderWork &work = w.build(&ft);
            renderCalls = 0;
            DR_CHECK(integratorRender(&failing, nullptr, &host, &work, report) != OR_STATUS_OK);
            DR_CHECK_INT(renderCalls, 1);
            // black with opacity Os, every sample written once
            DR_CHECK(film.everySampleOnce());
            for (int i = 0; i < 4; ++i)
                for (int k = 0; k < 3; ++k) {
                    DR_CHECK(film.radiance(i)[k] == 0.0f);
                    DR_CHECK_BITS(film.opacity(i)[k], 0.5f);
                }
        }
        DR_CHECK_INT(sink.total(), 1); // one CODE_BUG per frame, not per batch
        DR_CHECK(sink.first().code == CODE_BUG);
        // a render that returns OK is left alone
        const OrIntegratorTable fine = makeTable("fine", sizeof(OrIntegratorTable), OR_INTEGRATOR_ABI_VERSION, renderWritesNothingOk);
        WorkBuilder w(2);
        FilmDouble film(2);
        const OrTransportFilm ft = film.table();
        const OrRenderWork &work = w.build(&ft);
        SRenderFailureReport again;
        DR_CHECK(integratorRender(&fine, nullptr, &host, &work, again) == OR_STATUS_OK);
        DR_CHECK_INT(film.calls(), 0); // the dispatcher writes nothing of its own
        // an integrator that cannot render is never called
        const OrIntegratorTable cannot = makeTable("cannot", kEndsAtFinish, OR_ABI_VERSION(2, 0, 0), renderFails);
        renderCalls = 0;
        DR_CHECK(integratorRender(&cannot, nullptr, &host, &work, again) != OR_STATUS_OK || film.calls() > 0);
        DR_CHECK_INT(renderCalls, 0);
    }

    void sectionClassic() {
        const OrIntegratorTable *classic = orIntegratorTableClassic();
        DR_CHECK_INT(classic->header.structSize, sizeof(OrIntegratorTable)); // built with the 2.1.0 size
        DR_CHECK(classic->header.abiVersion == OR_INTEGRATOR_ABI_VERSION);
        DR_CHECK(classic->render == nullptr);
        DR_CHECK(!integratorCanRender(classic));
        // one rendered frame calls configure, prepare and finish once each, as 030's registry tests count
        const SClassicLifecycleCounts before = transportClassicLifecycleCounts();
        SessionOptions o;
        o.hider = "raytrace";
        o.size = 8;
        o.closureMode = "";
        o.rib = "FrameBegin 1\nIntegrator \"classic\"\nProjection \"orthographic\"\nWorldBegin\nPolygon \"P\" [-4 4 1  4 4 1  4 -4 1  -4 -4 1]\nWorldEnd\nFrameEnd\n";
        const SessionResult r = runSession(o);
        DR_CHECK_INT(r.errors, 0);
        const SClassicLifecycleCounts after = transportClassicLifecycleCounts();
        DR_CHECK_INT(after.configure, before.configure + 1);
        DR_CHECK_INT(after.prepare, before.prepare + 1);
        DR_CHECK_INT(after.finish, before.finish + 1);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "all";
    if (which == "all" || which == "registration")
        sectionRegistration();
    if (which == "all" || which == "failure")
        sectionFailure();
    if (which == "all" || which == "classic")
        sectionClassic();
    return DR_RESULT("Direct_TableChecks");
}
