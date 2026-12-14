// Spec 052 (libRSLShade) Phase 8, no ray service (US2; FR-011, FR-019; O-4; task T116). The library has no tracer: `trace()`, `transmission()` and
// the other ray builtins treat every ray as a miss, and the engine says so once per kind per process, as a record. The result equals what the
// engine gives with no tracer (the oracle, which drives it with a services double that has none), bit for bit, in both formats. A host table
// whose `reservedRays` member is set is refused at session creation (c-api.md: OR_STATUS_BAD_ARGUMENT, category USAGE, naming "reservedRays"; the
// capabilities do not offer OR_RSLS_FEATURE_RAYS). Note: tasks.md T116 says OR_STATUS_UNSUPPORTED naming the feature; Phase 5 fixed the table
// refusal as BAD_ARGUMENT (test_api.cpp, "rays are reserved"), so this test pins that and the FEATURE_RAYS bit's absence.
//
// Usage: rslshade_test_no_tracer --probes=<dir> --oracle-exe=<engine_oracle> --work=<scratch dir>
#include "probe_support.h"

using namespace rslsprobe;
using namespace rslshost;

namespace {

    std::string g_probes, g_oracle, g_work;

    bool oracleRays(uint8_t fmt, std::vector<float> &data) {
        const std::string out = g_work + "/oracle_trace_" + std::to_string(fmt) + ".bin";
        const std::string cmd = "\"" + g_oracle + "\" --shaders=\"" + g_probes + "\" --out=\"" + out + "\" --only=rsls_probe_trace --shapes=grid --paramsets=default --formats=" +
                                (fmt == 2 ? "slo" : "rslo") + " > \"" + out + ".log\" 2>&1";
        if (std::system(cmd.c_str()) != 0)
            return false;
        std::vector<rslsparity::SOracleEntry> entries;
        if (!rslsparity::readOracleFile(out, entries))
            return false;
        for (const rslsparity::SOracleEntry &e : entries)
            if (e.record.format == fmt && e.record.shape == 1 && e.record.paramSet == 0 && e.record.status == rslsparity::kOracleOk) {
                data = e.data;
                return true;
            }
        return false;
    }

    void rays() {
        size_t firstRunRecords = 0;
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT_MSG(oracleRays(fmt, engine), "the oracle gave no result" << f);
            CHost host; // a host with services, and no ray member: the library has none to give
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            SProbe p(session, probePath(g_probes, "rsls_probe_trace", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (p.instance != nullptr) {
                const SOut first = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
                EXPECT_MSG(first.status == OR_STATUS_OK, recordsText(first.records) << f);
                std::vector<float> got = first.ci;
                got.insert(got.end(), first.oi.begin(), first.oi.end());
                EXPECT_MSG(sameBits(got, engine), "the rays are not misses, as the engine's own run with no tracer has them" << f);
                const size_t n = countRecords(first.records, "provide no tracer");
                firstRunRecords += n;
                // one record per kind per process: a second run says nothing
                const SOut second = evaluateBoth(session, p.instance, nullptr, makeBatch(true));
                EXPECT_MSG(countRecords(second.records, "provide no tracer") == 0, "a ray warning was repeated in the same process" << f);
            }
            orRslsSessionDestroy(session);
        }
        // trace() and transmission() are two kinds: the process says each once, whichever format asked first
        EXPECT_MSG(firstRunRecords >= 1, "no record said that rays are misses");
    }

    void reserved() {
        OrRslsCapabilities caps;
        std::memset(&caps, 0, sizeof(caps));
        caps.structSize = sizeof(caps);
        EXPECT(orRslsCapabilities(&caps) == OR_STATUS_OK);
        EXPECT_MSG((caps.features & OR_RSLS_FEATURE_RAYS) == 0, "OR_RSLS_FEATURE_RAYS is offered");
        CHost host;
        OrRslsHostServices table = host.table();
        int marker = 0;
        table.reservedRays[0] = &marker;
        OrRslsSessionDesc desc = defaultDesc(nullptr);
        desc.host = &table;
        OrRslsSession *s = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsSessionCreate(&desc, &s, &r);
        const std::vector<rslstest::SRecord> records = takeRecords(r);
        EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT && s == nullptr, "a table with a ray member created a session (status " << (int)st << ")");
        EXPECT_MSG(countRecords(records, "reservedRays") >= 1, "no record names reservedRays");
        bool usage = false;
        for (const rslstest::SRecord &rec : records)
            usage = usage || rec.category == OR_RSLS_CAT_USAGE;
        EXPECT_MSG(usage, "the refusal is not a USAGE record");
        orRslsSessionDestroy(s);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    g_probes = argValue(argc, argv, "probes");
    g_oracle = argValue(argc, argv, "oracle-exe");
    g_work = argValue(argc, argv, "work");
    if (g_probes.empty() || g_oracle.empty() || g_work.empty()) {
        fprintf(failStream(), "usage: rslshade_test_no_tracer --probes=<dir> --oracle-exe=<exe> --work=<dir>\n");
        return 2;
    }
    rays();
    reserved();
    return finish("no_tracer");
}
