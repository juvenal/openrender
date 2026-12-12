/*
 * Spec 041, Phase 11 (T124), LightVisibility_ExactNeverSilent (labels light_service, shading): every row of contracts/visibility.md with answers built by hand and a tracer double, on a context
 * with no hider and no shading state (a StandaloneService with a world bound of [-10, 10]^3). An entry is the part of an OrDirectAnswer that visibility() reads: the status, the class, the flags,
 * the light point and wi. `visibility(ref, answer, requested, out)` gives one result per ENTRY, from the reference point of the point the entry belongs to.
 *
 *   PROBED     an entry that is a sample of a C++ kind (status OK, class DELTA_POSITION or AREA, flags 0): exactly one probe; transmittance 0 against a blocking tracer and 1 against a clear one, in
 *              every channel; quality EXACT and valid for an EXACT and for an APPROXIMATE request. The ray: from the reference point; dir the unit vector to the light point; t + tmin = the distance
 *              (the bias is the receiver's trace bias, 0 with no state); flags ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE; time the reference point's; depth 1; no excluded light.
 *   WORLD      DELTA_DIRECTION and INFINITE entries: the ray ends at the world bound's exit along wi (from (0,0,0) along +z: 10; from (2,0,0) along +x: 8).
 *   OWN        a TRACES_OWN_VISIBILITY entry (a classic light with visibility evidence, and "a light double that can only answer approximately"): NO probe; transmittance 1; quality APPROXIMATE;
 *              valid FALSE for an EXACT request and true for an APPROXIMATE one.
 *   NOTRACER   with no tracer on the context: no probe, transmittance 1, APPROXIMATE, valid false for EXACT, true for APPROXIMATE (never EXACT with transmittance 1).
 *   NONE       a NO_SAMPLE or UNSUPPORTED entry and an entry of class AMBIENT or CONE: no probe, transmittance 0, EXACT, valid for both requests (an entry with no contribution is exact).
 *   MIXED      two points with entries of every row: the results are in entry order, each probe starts at its own point, and the probe count is the number of probed entries.
 *   NEVERSILENT  over every row and both requests: a result that is APPROXIMATE with an EXACT request has valid == false; EXACT quality is only ever reported with a probe made or no contribution.
 *   DEPTH      the depth rule with the services double of tests/shading_contract (default services answering MaxRayDepth): at the limit, with services that do not answer MaxRayDepth and with no
 *              services at all (the limit cannot be read, so a refused probe could not be told from a clear one): APPROXIMATE, transmittance 1, no probe, valid false against EXACT; one level below
 *              the limit: probed. (LightVisibility_MaxDepth has the same rule with a real hider.)
 *
 * Red on the Phase 10 tree: visibility() is a stub that answers every entry approximately.
 */
#include <cmath>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

#include "ray.h"
#include "attributes.h"
#include "libshader/shading/tracer.h"
#include "serviceTestSupport.h"
#include "shading_contract/contract_services.h"

using namespace lighttest;
using namespace lighttest::service;
using openrender::shading::ITracer;

namespace {

    // a tracer double: records every probe, blocks or not
    class RecordingTracer : public ITracer {
        public:
            bool block = false;
            int probes = 0;
            std::vector<CRay> rays;
            std::vector<const CShaderGroupRefTarget *> excluded;
            void traceRay(CShadingContext &, CRay *) override {}
            void traceBundle(CShadingContext &, CRayBundle *) override {}
            bool occluded(CShadingContext &, CRay *ray, const CShaderGroupRefTarget *excludeLight) override {
                ++probes;
                rays.push_back(*ray);
                excluded.push_back(excludeLight);
                return block;
            }
    };

    struct Entry {
            uint8_t status = OR_LIGHT_STATUS_OK, lightClass = OR_LIGHT_DELTA_POSITION;
            uint32_t flags = 0;
            float P[3] = {0, 0, 2};  // the light point
            float wi[3] = {0, 0, 1}; // toward the light
            float distance = 2.0f;
    };

    // An answer with the entries of one point each; `pointOf[e]` is the point entry e belongs to (entries of one point are adjacent)
    openrender::shading::OrDirectAnswer makeAnswer(const std::vector<Entry> &entries, const std::vector<int> &pointOf, int numPoints) {
        openrender::shading::OrDirectAnswer a;
        const size_t e = entries.size();
        a.numPoints = numPoints;
        a.first.assign((size_t)numPoints, 0);
        a.count.assign((size_t)numPoints, 0);
        for (size_t i = 0; i < e; ++i) {
            if (a.count[(size_t)pointOf[i]] == 0)
                a.first[(size_t)pointOf[i]] = (int)i;
            ++a.count[(size_t)pointOf[i]];
        }
        a.status.resize(e);
        a.lightClass.resize(e);
        a.measure.assign(e, OR_LIGHT_MEASURE_NONE);
        a.flags.resize(e);
        a.light.assign(e, openrender::shading::OrLightHandle{});
        a.wi.assign(3 * e, 0.0f);
        a.contribution.assign(3 * e, 1.0f);
        a.opacity.assign(3 * e, 1.0f);
        a.distance.resize(e);
        a.pdf.assign(e, 1.0f);
        a.pdfSelect.assign(e, 1.0f);
        a.point.assign(e, OrLightPoint{});
        a.ordinal.assign(e, 0);
        a.category.assign(e, 0);
        a.nonDiffuse.assign(e, 0.0f);
        a.nonSpecular.assign(e, 0.0f);
        for (size_t i = 0; i < e; ++i) {
            a.status[i] = entries[i].status;
            a.lightClass[i] = entries[i].lightClass;
            a.flags[i] = entries[i].flags;
            a.distance[i] = entries[i].distance;
            for (int k = 0; k < 3; ++k) {
                a.wi[3 * i + (size_t)k] = entries[i].wi[k];
                a.point[i].P[k] = entries[i].P[k];
            }
        }
        return a;
    }

    const OrVisibilityQuality kRequests[2] = {OR_VISIBILITY_EXACT, OR_VISIBILITY_APPROXIMATE};

    // The renderer's services answer MaxRayDepth (the double of tests/shading_contract installed as the default services): a context that probes must be able to read the limit it is under.
    // `answers` false: the services are there and do not answer (NotFound); `none`: no services at all.
    struct Rig {
            SeamSet seams;
            CContractServices services;
            StandaloneService s;
            RecordingTracer tracer;
            static CContractServices &prepare(CContractServices &svc, bool answers, bool none, float maxDepth) {
                if (answers)
                    svc.setFloat(openrender::shading::AttributeScope::Option, nullptr, "MaxRayDepth", maxDepth);
                CShadingContext::setDefaultServices(none ? nullptr : &svc);
                return svc;
            }
            explicit Rig(bool answers = true, bool none = false, float maxDepth = 10.0f) : s((prepare(services, answers, none, maxDepth), seams)) { s.context->setTracer(&tracer); }
            ~Rig() {
                s.context->setTracer(nullptr);
                CShadingContext::setDefaultServices(nullptr);
            }
    };

    // the invariants of "never silent" for one result: `probed` says a probe was made for it, `noContribution` that the entry has none
    void neverSilent(const std::string &what, const OrVisibilityResult &r, OrVisibilityQuality requested, bool probed, bool noContribution) {
        if (requested == OR_VISIBILITY_EXACT && r.quality == OR_VISIBILITY_APPROXIMATE)
            LT_CHECK_INT(r.valid, 0); // an EXACT request answered approximately says so
        if (r.quality == OR_VISIBILITY_EXACT && !probed && !noContribution)
            fail(__FILE__, __LINE__, what + ": EXACT with no probe and a contribution");
        if (requested == OR_VISIBILITY_APPROXIMATE)
            LT_CHECK_INT(r.valid, 1); // anything meets an approximate request
        if (r.quality == OR_VISIBILITY_EXACT)
            LT_CHECK_INT(r.valid, 1);
    }

    void probedRows() {
        for (const bool blocked : {true, false}) {
            for (const uint8_t cls : {(uint8_t)OR_LIGHT_DELTA_POSITION, (uint8_t)OR_LIGHT_AREA}) {
                for (const OrVisibilityQuality req : kRequests) {
                    Rig rig;
                    rig.tracer.block = blocked;
                    RefPoints ref({V3{0, 0, 0}}, 0.25f);
                    Entry e;
                    e.lightClass = cls;
                    const auto answer = makeAnswer({e}, {0}, 1);
                    OrVisibilityResult out[1];
                    rig.s.service->visibility(ref.batch, answer, req, out);
                    const std::string what = std::string("PROBED ") + (blocked ? "blocked " : "clear ") + (cls == OR_LIGHT_AREA ? "area " : "position ") + (req == OR_VISIBILITY_EXACT ? "EXACT" : "APPROXIMATE");
                    LT_CHECK_INT(rig.tracer.probes, 1);
                    LT_CHECK_INT(out[0].quality, OR_VISIBILITY_EXACT);
                    LT_CHECK_INT(out[0].valid, 1);
                    for (int c = 0; c < OR_LIGHT_MAX_CHANNELS; ++c)
                        LT_CHECK_BITS(out[0].transmittance[c], blocked ? 0.0f : 1.0f);
                    neverSilent(what, out[0], req, rig.tracer.probes > 0, false);
                    if (rig.tracer.probes == 1) {
                        const CRay &ray = rig.tracer.rays[0];
                        LT_CHECK_NEAR(ray.from[0], 0.0, 1e-6);
                        LT_CHECK_NEAR(ray.from[2], 0.0, 1e-6);
                        LT_CHECK_NEAR(ray.dir[2], 1.0, 1e-6);
                        LT_CHECK_NEAR(ray.t + ray.tmin, 2.0, 1e-4);
                        LT_CHECK_INT(ray.flags, ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE);
                        LT_CHECK_NEAR(ray.time, 0.25, 1e-7);
                        LT_CHECK_INT(ray.depth, 1);
                        LT_CHECK(rig.tracer.excluded[0] == nullptr);
                    }
                }
            }
        }
    }

    void worldRows() {
        struct Case {
                uint8_t cls;
                V3 from;
                float wi[3];
                double length;
        };
        const Case cases[] = {{OR_LIGHT_DELTA_DIRECTION, {0, 0, 0}, {0, 0, 1}, 10.0}, {OR_LIGHT_INFINITE, {2, 0, 0}, {1, 0, 0}, 8.0}, {OR_LIGHT_DELTA_DIRECTION, {0, 1, 0}, {0, -1, 0}, 11.0}};
        for (const Case &cs : cases) {
            Rig rig;
            rig.tracer.block = true;
            RefPoints ref({cs.from});
            Entry e;
            e.lightClass = cs.cls;
            for (int k = 0; k < 3; ++k)
                e.wi[k] = cs.wi[k];
            e.distance = std::numeric_limits<float>::infinity();
            const auto answer = makeAnswer({e}, {0}, 1);
            OrVisibilityResult out[1];
            rig.s.service->visibility(ref.batch, answer, OR_VISIBILITY_EXACT, out);
            LT_CHECK_INT(rig.tracer.probes, 1);
            LT_CHECK_INT(out[0].quality, OR_VISIBILITY_EXACT);
            LT_CHECK_INT(out[0].valid, 1);
            LT_CHECK_BITS(out[0].transmittance[0], 0.0f);
            if (rig.tracer.probes == 1) {
                const CRay &ray = rig.tracer.rays[0];
                LT_CHECK_NEAR(ray.t + ray.tmin, cs.length, 1e-3); // the world bound's exit along wi
                LT_CHECK_NEAR(ray.dir[0], cs.wi[0], 1e-6);
                LT_CHECK_NEAR(ray.dir[1], cs.wi[1], 1e-6);
                LT_CHECK_NEAR(ray.dir[2], cs.wi[2], 1e-6);
            }
        }
    }

    void ownRows() {
        for (const OrVisibilityQuality req : kRequests) {
            Rig rig;
            rig.tracer.block = true; // would block, if it were asked
            RefPoints ref({V3{0, 0, 0}});
            Entry e;
            e.flags = OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY;
            const auto answer = makeAnswer({e}, {0}, 1);
            OrVisibilityResult out[1];
            rig.s.service->visibility(ref.batch, answer, req, out);
            LT_CHECK_INT(rig.tracer.probes, 0);
            LT_CHECK_INT(out[0].quality, OR_VISIBILITY_APPROXIMATE);
            LT_CHECK_INT(out[0].valid, req == OR_VISIBILITY_EXACT ? 0 : 1);
            for (int c = 0; c < OR_LIGHT_MAX_CHANNELS; ++c)
                LT_CHECK_BITS(out[0].transmittance[c], 1.0f);
            neverSilent("OWN", out[0], req, false, false);
        }
    }

    void noTracerRows() {
        for (const OrVisibilityQuality req : kRequests) {
            Rig rig;
            rig.s.context->setTracer(nullptr);
            RefPoints ref({V3{0, 0, 0}});
            Entry e;
            const auto answer = makeAnswer({e}, {0}, 1);
            OrVisibilityResult out[1];
            rig.s.service->visibility(ref.batch, answer, req, out);
            LT_CHECK_INT(out[0].quality, OR_VISIBILITY_APPROXIMATE);
            LT_CHECK_INT(out[0].valid, req == OR_VISIBILITY_EXACT ? 0 : 1);
            for (int c = 0; c < OR_LIGHT_MAX_CHANNELS; ++c)
                LT_CHECK_BITS(out[0].transmittance[c], 1.0f);
            neverSilent("NOTRACER", out[0], req, false, false);
        }
    }

    void noneRows() {
        struct Case {
                uint8_t status, cls;
        };
        const Case cases[] = {{OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_AREA}, {OR_LIGHT_STATUS_UNSUPPORTED, OR_LIGHT_AREA}, {OR_LIGHT_STATUS_OK, OR_LIGHT_AMBIENT}, {OR_LIGHT_STATUS_OK, OR_LIGHT_CONE}};
        for (const Case &cs : cases) {
            for (const OrVisibilityQuality req : kRequests) {
                Rig rig;
                rig.tracer.block = false;
                RefPoints ref({V3{0, 0, 0}});
                Entry e;
                e.status = cs.status;
                e.lightClass = cs.cls;
                const auto answer = makeAnswer({e}, {0}, 1);
                OrVisibilityResult out[1];
                rig.s.service->visibility(ref.batch, answer, req, out);
                LT_CHECK_INT(rig.tracer.probes, 0);
                LT_CHECK_INT(out[0].quality, OR_VISIBILITY_EXACT);
                LT_CHECK_INT(out[0].valid, 1);
                for (int c = 0; c < OR_LIGHT_MAX_CHANNELS; ++c)
                    LT_CHECK_BITS(out[0].transmittance[c], 0.0f); // no contribution: nothing to let through
                neverSilent("NONE", out[0], req, false, true);
            }
        }
    }

    // The depth rule (visibility.md "The depth rule"): the service reads the limit through the services and compares it with the context's ray depth BEFORE probing. At or past the limit
    // the hider refuses the probe and answers "unblocked", so an EXACT answer taken from it would be silently wrong: APPROXIMATE, transmittance 1, no probe. A limit the service cannot read
    // (services that do not answer MaxRayDepth, or no services at all) is the same: it cannot tell that the probe would be refused, and says so (the answer of a context with no tracer).
    // One level below the limit it probes.
    void depthRows() {
        struct Case {
                const char *name;
                bool answers, none;
                float maxDepth;
                bool probes;
        };
        const Case cases[] = {{"at the limit (MaxRayDepth 0, depth 0)", true, false, 0.0f, false},
                              {"one level below the limit (MaxRayDepth 1, depth 0)", true, false, 1.0f, true},
                              {"services that do not answer MaxRayDepth", false, false, 0.0f, false},
                              {"no services at all", true, true, 0.0f, false}};
        for (const Case &cs : cases) {
            for (const OrVisibilityQuality req : kRequests) {
                Rig rig(cs.answers, cs.none, cs.maxDepth);
                rig.tracer.block = true; // an opaque occluder in front of the sample: the probe, when made, is blocked
                RefPoints ref({V3{0, 0, 0}});
                Entry e;
                const auto answer = makeAnswer({e}, {0}, 1);
                OrVisibilityResult out[1];
                rig.s.service->visibility(ref.batch, answer, req, out);
                const std::string what = std::string("DEPTH ") + cs.name + (req == OR_VISIBILITY_EXACT ? " EXACT" : " APPROXIMATE");
                LT_CHECK_INT(rig.tracer.probes, cs.probes ? 1 : 0);
                if (cs.probes) {
                    LT_CHECK_INT(out[0].quality, OR_VISIBILITY_EXACT);
                    LT_CHECK_BITS(out[0].transmittance[0], 0.0f);
                }
                else {
                    LT_CHECK_INT(out[0].quality, OR_VISIBILITY_APPROXIMATE);
                    LT_CHECK_INT(out[0].valid, req == OR_VISIBILITY_EXACT ? 0 : 1);
                    LT_CHECK_BITS(out[0].transmittance[0], 1.0f);
                }
                neverSilent(what, out[0], req, rig.tracer.probes > 0, false);
            }
        }
    }

    void mixedRows() {
        for (const OrVisibilityQuality req : kRequests) {
            Rig rig;
            rig.tracer.block = true;
            RefPoints ref({V3{0, 0, 0}, V3{1, 0, 0}});
            Entry probe, own, none, probe2;
            own.flags = OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY;
            none.status = OR_LIGHT_STATUS_NO_SAMPLE;
            probe2.P[0] = 1.0f; // point 1's light point: straight above it
            probe2.P[1] = 0.0f;
            probe2.P[2] = 3.0f;
            probe2.wi[0] = 0.0f;
            probe2.distance = 3.0f;
            // point 0: probe, own, none; point 1: probe2, own
            const auto answer = makeAnswer({probe, own, none, probe2, own}, {0, 0, 0, 1, 1}, 2);
            OrVisibilityResult out[5];
            rig.s.service->visibility(ref.batch, answer, req, out);
            LT_CHECK_INT(rig.tracer.probes, 2);
            LT_CHECK_BITS(out[0].transmittance[0], 0.0f);
            LT_CHECK_INT(out[0].quality, OR_VISIBILITY_EXACT);
            LT_CHECK_INT(out[1].quality, OR_VISIBILITY_APPROXIMATE);
            LT_CHECK_BITS(out[1].transmittance[0], 1.0f);
            LT_CHECK_INT(out[2].quality, OR_VISIBILITY_EXACT);
            LT_CHECK_BITS(out[2].transmittance[0], 0.0f);
            LT_CHECK_INT(out[3].quality, OR_VISIBILITY_EXACT);
            LT_CHECK_BITS(out[3].transmittance[0], 0.0f);
            LT_CHECK_INT(out[4].quality, OR_VISIBILITY_APPROXIMATE);
            LT_CHECK_INT(out[4].valid, req == OR_VISIBILITY_EXACT ? 0 : 1);
            if (rig.tracer.probes == 2) {
                LT_CHECK_NEAR(rig.tracer.rays[0].from[0], 0.0, 1e-6); // the first probe starts at point 0
                LT_CHECK_NEAR(rig.tracer.rays[1].from[0], 1.0, 1e-6); // the second at point 1
                LT_CHECK_NEAR(rig.tracer.rays[1].t + rig.tracer.rays[1].tmin, 3.0, 1e-4);
            }
            for (int i = 0; i < 5; ++i)
                neverSilent("MIXED", out[i], req, i == 0 || i == 3, i == 2);
        }
    }

} // namespace

int main() {
    probedRows();
    worldRows();
    ownRows();
    noTracerRows();
    noneRows();
    depthRows();
    mixedRows();
    return LT_RESULT("LightVisibility_ExactNeverSilent");
}
